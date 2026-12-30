// aus.cpp
// The Server-side auto-update helper. Asks the admin for the new version's folder, checks every file
// in UPDATE.map against its sha256, then reports accepted/denied to Server.js and serves files on request.
// Launched by Server.js with a device id argument; stays open to retry a bad check, serve files and show the Client's result.
#include "UpdateMap.h"
#include "../../Client/ClientCrypto.h"
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <fstream>
#include <iostream>
#include <string>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "winhttp.lib")

static std::string DeviceId;
static Bytes UpdateKey;
static std::wstring VersionFolder;

// SetRed: switches the console text to red, used right before an error line. Calls GetStdHandle, SetConsoleTextAttribute.
static void SetRed() {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_INTENSITY);
}

// SetGreen: switches the console text to green, used for success. Calls GetStdHandle, SetConsoleTextAttribute.
static void SetGreen() {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_GREEN | FOREGROUND_INTENSITY);
}

// SetPlain: switches the console text back to normal. Calls GetStdHandle, SetConsoleTextAttribute.
static void SetPlain() {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

// Sha256File: hashes a file on disk, empty text on failure. Calls BCryptOpenAlgorithmProvider, BCryptHashData, CreateFileW.
static std::string Sha256File(const std::wstring& Path) {
    HANDLE Handle = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return "";
    BCRYPT_ALG_HANDLE Alg = nullptr;
    BCryptOpenAlgorithmProvider(&Alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    BCRYPT_HASH_HANDLE Hash = nullptr;
    BCryptCreateHash(Alg, &Hash, nullptr, 0, nullptr, 0, 0);
    char Buffer[8192];
    DWORD Got = 0;
    while (ReadFile(Handle, Buffer, sizeof(Buffer), &Got, nullptr) && Got > 0)
        BCryptHashData(Hash, (PUCHAR)Buffer, Got, 0);
    CloseHandle(Handle);
    unsigned char Digest[32];
    BCryptFinishHash(Hash, Digest, sizeof(Digest), 0);
    BCryptDestroyHash(Hash);
    BCryptCloseAlgorithmProvider(Alg, 0);
    Bytes Raw(Digest, Digest + 32);
    return ToHex(Raw);
}

// ReadFileBytes: reads a whole file into a string of raw bytes, empty on failure. Calls std::ifstream.
static std::string ReadFileBytes(const std::wstring& Path) {
    std::ifstream In(Path, std::ios::binary);
    if (!In) return "";
    return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
}

// ReadCredentialPassword: finds this device id's saved password in ~/Music/BiFrost/Credentials.json. Calls GetEnvironmentVariableW, CreateFileW, ReadFile.
static std::string ReadCredentialPassword(const std::string& Id) {
    wchar_t Home[MAX_PATH] = {};
    GetEnvironmentVariableW(L"USERPROFILE", Home, MAX_PATH);
    std::wstring Path = std::wstring(Home) + L"\\Music\\BiFrost\\Credentials.json";
    HANDLE Handle = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return "";
    std::string Text;
    char Buffer[8192];
    DWORD Got = 0;
    while (ReadFile(Handle, Buffer, sizeof(Buffer), &Got, nullptr) && Got > 0) Text.append(Buffer, Got);
    CloseHandle(Handle);
    size_t At = Text.find("\"" + Id + "\"");
    if (At == std::string::npos) return "";
    size_t PassKey = Text.find("\"Password\"", At);
    size_t Colon = Text.find(':', PassKey);
    size_t Open = Text.find('"', Colon);
    size_t Close = Text.find('"', Open + 1);
    if (Close == std::string::npos) return "";
    return Text.substr(Open + 1, Close - Open - 1);
}

// PostUpdateReady: tells Server.js the result (POST 127.0.0.1:8080/updateready). Calls WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSendRequest.
static void PostUpdateReady(bool Accepted, const std::string& LockedMap) {
    std::string Body = "{\"Id\":\"" + DeviceId + "\",\"Accepted\":" + (Accepted ? "true" : "false") + ",\"Data\":\"" + LockedMap + "\"}";
    HINTERNET Session = WinHttpOpen(L"BiFrostAus", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
    HINTERNET Connection = Session ? WinHttpConnect(Session, L"127.0.0.1", 8080, 0) : nullptr;
    HINTERNET Request = Connection ? WinHttpOpenRequest(Connection, L"POST", L"/updateready", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0) : nullptr;
    if (Request) WinHttpSendRequest(Request, L"Content-Type: application/json", (DWORD)-1, (LPVOID)Body.data(), (DWORD)Body.size(), (DWORD)Body.size(), 0);
    if (Request) WinHttpReceiveResponse(Request, nullptr);
    if (Request) WinHttpCloseHandle(Request);
    if (Connection) WinHttpCloseHandle(Connection);
    if (Session) WinHttpCloseHandle(Session);
}

// CheckFolder: checks every file in UPDATE.map under Folder, true only if all exist with a matching hash. Calls ReadMapFile, Sha256File, SetRed, SetPlain.
static bool CheckFolder(const std::wstring& Folder, UpdateMap& Map) {
    if (!ReadMapFile(Folder + L"\\UPDATE.map", Map)) {
        SetRed(); std::wcout << L"No UPDATE.map in that folder.\n"; SetPlain();
        return false;
    }
    for (const MapFile& File : Map.Files) {
        std::wstring FullPath = Folder + L"\\" + File.Path;
        std::string Hash = Sha256File(FullPath);
        if (Hash.empty()) {
            SetRed(); std::wcout << L"Missing file: " << File.Path << L"\n"; SetPlain();
            return false;
        }
        if (Hash != File.Sha256) {
            SetRed(); std::wcout << L"Hash mismatch: " << File.Path << L"\n"; SetPlain();
            return false;
        }
    }
    return true;
}

// MapToText: rereads UPDATE.map's raw text so it can be locked and sent whole. Calls std::ifstream.
static std::string MapToText(const std::wstring& Folder) {
    std::ifstream In(Folder + L"\\UPDATE.map", std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
}

// ServeFiles: tiny one-route HTTP server on 127.0.0.1:8082, answers POST /file with the locked bytes of a locked path, shows the result on POST /done. Calls SetGreen, SetRed, SetPlain, WSAStartup, socket, bind, listen, accept, recv, send.
static void ServeFiles(const std::wstring& Folder) {
    WSADATA Wsa;
    WSAStartup(MAKEWORD(2, 2), &Wsa);
    SOCKET Listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in Addr = {};
    Addr.sin_family = AF_INET;
    Addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    Addr.sin_port = htons(8082);
    bind(Listener, (sockaddr*)&Addr, sizeof(Addr));
    listen(Listener, 8);
    for (;;) {
        SOCKET Client = accept(Listener, nullptr, nullptr);
        if (Client == INVALID_SOCKET) continue;
        std::string Request;
        char Buffer[4096];
        int Got;
        while ((Got = recv(Client, Buffer, sizeof(Buffer), 0)) > 0) {
            Request.append(Buffer, Got);
            if (Request.find("\r\n\r\n") != std::string::npos) break;
        }
        size_t HeaderEnd = Request.find("\r\n\r\n");
        std::string Body = (HeaderEnd == std::string::npos) ? "" : Request.substr(HeaderEnd + 4);
        size_t LenAt = Request.find("Content-Length:");
        if (LenAt != std::string::npos) {
            int Len = atoi(Request.c_str() + LenAt + 16);
            while ((int)Body.size() < Len) {
                Got = recv(Client, Buffer, sizeof(Buffer), 0);
                if (Got <= 0) break;
                Body.append(Buffer, Got);
            }
        }
        size_t At = Body.find("\"Data\"");
        size_t Colon = Body.find(':', At);
        size_t Open = Body.find('"', Colon);
        size_t Close = Body.find('"', Open + 1);
        std::string LockedPath = (Close != std::string::npos) ? Body.substr(Open + 1, Close - Open - 1) : "";
        std::string ReplyJson;
        int Status = 400;
        std::string RelPathUtf8;
        bool Opened = !LockedPath.empty() && UnlockText(UpdateKey, LockedPath, RelPathUtf8);
        if (Opened && Request.rfind("POST /done ", 0) == 0) {
            bool Good = RelPathUtf8.rfind("Done ", 0) == 0;
            std::string Version = RelPathUtf8.substr(RelPathUtf8.find(' ') + 1);
            if (Good) SetGreen(); else SetRed();
            std::wcout << (Good ? L"SUCCESS: updated to version " : L"FAILED: could not swap to version ") << std::wstring(Version.begin(), Version.end()) << L"\n";
            SetPlain();
            ReplyJson = "{\"Ok\":true}";
            Status = 200;
        } else if (Opened) {
            std::wstring RelPath(RelPathUtf8.begin(), RelPathUtf8.end());
            std::string FileBytes = ReadFileBytes(Folder + L"\\" + RelPath);
            std::string LockedBytes;
            if (!FileBytes.empty() && LockText(UpdateKey, FileBytes, LockedBytes)) {
                ReplyJson = "{\"Data\":\"" + LockedBytes + "\"}";
                Status = 200;
            } else {
                ReplyJson = "{\"Error\":\"Cannot read that file\"}";
                Status = 404;
            }
        } else {
            ReplyJson = "{\"Error\":\"Bad request\"}";
        }
        std::string Response = "HTTP/1.1 " + std::to_string(Status) + " X\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(ReplyJson.size()) + "\r\n\r\n" + ReplyJson;
        send(Client, Response.c_str(), (int)Response.size(), 0);
        closesocket(Client);
    }
}

// main: aus.exe's whole flow, see the file header. Calls ReadCredentialPassword, CheckFolder, MapToText, LockText, PostUpdateReady, ServeFiles.
int main(int Argc, char* Argv[]) {
    if (Argc < 2) { std::wcout << L"No device id given.\n"; return 1; }
    DeviceId = Argv[1];
    std::string Password = ReadCredentialPassword(DeviceId);
    if (Password.empty()) { SetRed(); std::wcout << L"Unknown device id, cannot find its password.\n"; SetPlain(); return 1; }
    Bytes Salt, Key;
    FromHex(DeviceId, Salt);
    MakeKey(Password, Salt, Key);
    UpdateKey = Key;

    UpdateMap Map;
    for (;;) {
        std::wcout << L"Full path to the new version folder (has UPDATE.map): ";
        std::wstring Typed;
        std::getline(std::wcin, Typed);
        if (CheckFolder(Typed, Map)) { VersionFolder = Typed; break; }
        PostUpdateReady(false, "");
        std::wcout << L"Denied sent. Fix the folder and try again.\n";
    }

    std::wcout << L"Confirm device id to send to [" << std::wstring(DeviceId.begin(), DeviceId.end()) << L"]: ";
    std::wstring Confirm;
    std::getline(std::wcin, Confirm);
    if (!Confirm.empty()) DeviceId = std::string(Confirm.begin(), Confirm.end());

    std::string LockedMap;
    LockText(UpdateKey, MapToText(VersionFolder), LockedMap);
    PostUpdateReady(true, LockedMap);
    std::wcout << L"Accepted sent. Serving files on 127.0.0.1:8082...\n";

    ServeFiles(VersionFolder);
    return 0;
}