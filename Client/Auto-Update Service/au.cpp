// au.cpp
// The Client's auto-updater, lives outside the root folder it is given. Reads that root's UPDATE.map, asks
// the Server, builds root.new, runs PUC (up to 3 tries), swaps folders, runs UC. Exits on bad map, denial, 3 bad hashes or 20 min with no answer.
// A failed PUC or rename keeps the old folder and still runs UC. After UC it reports Done or Failed to the Server.
// "register <UPDATE.map>" adds a NEW line per file to a 3-line map, "--hc" prints "updater healthy v1.2".
#include "UpdateMap.h"
#include "../DeviceIdentity.h"
#include "../ClientCrypto.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <shlobj.h>
#include <fstream>
#include <thread>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <sstream>

#pragma comment(lib, "bcrypt.lib")

static const DWORD PollEveryMs = 2000;
static const int MaxTries = 3;
static const ULONGLONG GiveUpMs = 20 * 60 * 1000;

// MakeParents: makes every missing folder above a file path. Calls std::filesystem::create_directories.
static void MakeParents(const std::wstring& FilePath) {
    std::error_code Code;
    std::filesystem::create_directories(std::filesystem::path(FilePath).parent_path(), Code);
}

// ReadServerHost: reads ServerHost.txt inside the given folder. Calls CreateFileW, ReadFile.
static std::wstring ReadServerHost(const std::wstring& Folder) {
    HANDLE Handle = CreateFileW((Folder + L"\\ServerHost.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return L"";
    char Buffer[512] = {};
    DWORD Got = 0;
    ReadFile(Handle, Buffer, sizeof(Buffer) - 1, &Got, nullptr);
    CloseHandle(Handle);
    std::string Host(Buffer, Got);
    while (!Host.empty() && (Host.back() == '\r' || Host.back() == '\n' || Host.back() == ' ')) Host.pop_back();
    return std::wstring(Host.begin(), Host.end());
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

// PostJson: posts a JSON body to https://Host/Path, returns status code and fills Reply. Calls WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSendRequest, WinHttpReceiveResponse, WinHttpReadData.
static DWORD PostJson(const std::wstring& Host, const wchar_t* Path, const std::string& Body, std::string& Reply) {
    Reply.clear();
    HINTERNET Session = WinHttpOpen(L"BiFrostUpdate", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!Session) return 0;
    WinHttpSetTimeouts(Session, 5000, 5000, 15000, 15000);
    HINTERNET Connection = WinHttpConnect(Session, Host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET Request = Connection ? WinHttpOpenRequest(Connection, L"POST", Path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    DWORD Status = 0;
    if (Request && WinHttpSendRequest(Request, L"Content-Type: application/json", (DWORD)-1, (LPVOID)Body.data(), (DWORD)Body.size(), (DWORD)Body.size(), 0)
        && WinHttpReceiveResponse(Request, nullptr)) {
        DWORD Size = sizeof(Status);
        WinHttpQueryHeaders(Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &Status, &Size, WINHTTP_NO_HEADER_INDEX);
        char Buffer[8192];
        DWORD Got = 0;
        while (WinHttpReadData(Request, Buffer, sizeof(Buffer), &Got) && Got > 0) Reply.append(Buffer, Got);
    }
    if (Request) WinHttpCloseHandle(Request);
    if (Connection) WinHttpCloseHandle(Connection);
    WinHttpCloseHandle(Session);
    return Status;
}

// ReadText: pulls one text value out of a JSON reply. Calls std::string::find.
static std::string ReadText(const std::string& Reply, const std::string& Key) {
    size_t At = Reply.find("\"" + Key + "\"");
    size_t Colon = (At == std::string::npos) ? std::string::npos : Reply.find(':', At);
    size_t Open = (Colon == std::string::npos) ? std::string::npos : Reply.find('"', Colon);
    size_t Close = (Open == std::string::npos) ? std::string::npos : Reply.find('"', Open + 1);
    if (Close == std::string::npos) return "";
    return Reply.substr(Open + 1, Close - Open - 1);
}

// ToUtf8: turns wide text into UTF-8 text. Calls WideCharToMultiByte.
static std::string ToUtf8(const std::wstring& Text) {
    if (Text.empty()) return "";
    int Size = WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), nullptr, 0, nullptr, nullptr);
    std::string Out(Size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), &Out[0], Size, nullptr, nullptr);
    return Out;
}

// RequestFile: asks the Server for one file's locked bytes and writes it to Dest. Calls ToUtf8, LockText, PostJson, UnlockText, MakeParents, std::ofstream.
static bool RequestFile(const std::wstring& Host, const std::string& Id, const Bytes& Key, const std::wstring& RelPath, const std::wstring& Dest) {
    std::string PathUtf8 = ToUtf8(RelPath);
    std::string Locked;
    if (!LockText(Key, PathUtf8, Locked)) return false;
    std::string Reply;
    DWORD Status = PostJson(Host, L"/updatefile", "{\"Id\":\"" + Id + "\",\"Data\":\"" + Locked + "\"}", Reply);
    if (Status != 200) return false;
    std::string LockedBytes = ReadText(Reply, "Data");
    std::string FileBytes;
    if (!UnlockText(Key, LockedBytes, FileBytes)) return false;
    MakeParents(Dest);
    std::ofstream Out(Dest, std::ios::binary);
    if (!Out) return false;
    Out.write(FileBytes.data(), FileBytes.size());
    return true;
}

// CopyAndCheck: copies a "same" file from Old to New and checks its hash, up to 3 tries (download on mismatch). Calls MakeParents, Sha256File, CopyFileW, RequestFile.
static bool CopyAndCheck(const std::wstring& Host, const std::string& Id, const Bytes& Key, const MapFile& File, const std::wstring& OldRoot, const std::wstring& NewRoot) {
    std::wstring OldPath = OldRoot + L"\\" + File.Path;
    std::wstring NewPath = NewRoot + L"\\" + File.Path;
    MakeParents(NewPath);
    CopyFileW(OldPath.c_str(), NewPath.c_str(), FALSE);
    for (int Try = 1; Try <= MaxTries; Try++) {
        if (Sha256File(NewPath) == File.Sha256) return true;
        if (Try < MaxTries && !RequestFile(Host, Id, Key, File.Path, NewPath)) return false;
    }
    return false;
}

// DownloadAndCheck: downloads a "new" file into New and checks its hash, up to 3 tries. Calls RequestFile, Sha256File.
static bool DownloadAndCheck(const std::wstring& Host, const std::string& Id, const Bytes& Key, const MapFile& File, const std::wstring& NewRoot) {
    std::wstring NewPath = NewRoot + L"\\" + File.Path;
    for (int Try = 1; Try <= MaxTries; Try++) {
        if (!RequestFile(Host, Id, Key, File.Path, NewPath)) return false;
        if (Sha256File(NewPath) == File.Sha256) return true;
    }
    return false;
}

// DeleteFolder: removes a folder and everything in it. Calls SHFileOperationW.
static void DeleteFolder(const std::wstring& Folder) {
    std::wstring Path = Folder + L'\0';
    SHFILEOPSTRUCTW Op = {};
    Op.wFunc = FO_DELETE;
    Op.pFrom = Path.c_str();
    Op.fFlags = FOF_NO_UI;
    SHFileOperationW(&Op);
}

// RunPuc: runs the PUC command and waits, true only on exit code 0. Calls CreateProcessW, WaitForSingleObject, GetExitCodeProcess.
static bool RunPuc(const std::wstring& Line, const std::wstring& WorkFolder) {
    std::wstring Command = L"cmd.exe /C " + Line;
    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    PROCESS_INFORMATION Info = {};
    if (!CreateProcessW(nullptr, &Command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, WorkFolder.c_str(), &Startup, &Info)) return false;
    WaitForSingleObject(Info.hProcess, INFINITE);
    DWORD Code = 1;
    GetExitCodeProcess(Info.hProcess, &Code);
    CloseHandle(Info.hThread);
    CloseHandle(Info.hProcess);
    return Code == 0;
}

// RunPucTries: runs PUC up to 3 times, 300 ms apart, true on the first success. Calls RunPuc, std::this_thread::sleep_for.
static bool RunPucTries(const std::wstring& Line, const std::wstring& WorkFolder) {
    for (int Try = 1; Try <= MaxTries; Try++) {
        if (RunPuc(Line, WorkFolder)) return true;
        if (Try < MaxTries) std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    return false;
}

// RunUcLines: runs every UC command line (kill old, sleep, launch new), detached. Calls CreateProcessW.
static void RunUcLines(const std::vector<std::wstring>& Lines, const std::wstring& WorkFolder) {
    for (const std::wstring& Line : Lines) {
        std::wstring Command = L"cmd.exe /C " + Line;
        STARTUPINFOW Startup = {};
        Startup.cb = sizeof(Startup);
        PROCESS_INFORMATION Info = {};
        if (CreateProcessW(nullptr, &Command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, WorkFolder.c_str(), &Startup, &Info)) {
            CloseHandle(Info.hThread);
            CloseHandle(Info.hProcess);
        }
    }
}

// ReportResult: sends locked "Done x" or "Failed x" on /updatecheck, up to 3 tries. Calls LockText, PostJson, ReadText.
static void ReportResult(const std::wstring& Host, const std::string& Id, const Bytes& Key, const std::string& Text) {
    std::string Locked;
    if (!LockText(Key, Text, Locked)) return;
    for (int Try = 1; Try <= MaxTries; Try++) {
        std::string Reply;
        DWORD Status = PostJson(Host, L"/updatecheck", "{\"Id\":\"" + Id + "\",\"Data\":\"" + Locked + "\"}", Reply);
        if (Status == 200 && ReadText(Reply, "Status") == "Noted") return;
        std::this_thread::sleep_for(std::chrono::milliseconds(PollEveryMs));
    }
}

// RegisterMap: checks a 3-line UPDATE.map then adds a NEW line per file, 0 on success. Calls ParseMap, Sha256File, ToUtf8, std::filesystem.
static int RegisterMap(const std::wstring& Given) {
    std::error_code Code;
    std::filesystem::path MapPath = std::filesystem::absolute(Given, Code);
    if (Code || _wcsicmp(MapPath.filename().c_str(), L"UPDATE.map") != 0) { std::wcout << L"Rejected: file must be UPDATE.map\n"; return 1; }
    std::ifstream In(MapPath, std::ios::binary);
    if (!In) { std::wcout << L"Rejected: cannot open UPDATE.map\n"; return 1; }
    std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
    In.close();
    std::istringstream Stream(Text);
    std::string Line;
    std::string Output;
    int Lines = 0;
    while (std::getline(Stream, Line)) {
        if (!Line.empty() && Line.back() == '\r') Line.pop_back();
        Output += Line + "\n";
        Lines++;
    }
    if (Lines != 3) { std::wcout << L"Rejected: map must have exactly 3 lines, found " << Lines << L"\n"; return 1; }
    UpdateMap Map;
    if (!ParseMap(Text, Map)) { std::wcout << L"Rejected: lines must be VERSION, PUC, UC (UTF-8 without BOM)\n"; return 1; }
    std::filesystem::path Folder = MapPath.parent_path();
    std::filesystem::recursive_directory_iterator Walk(Folder, Code), End;
    int Count = 0;
    while (!Code && Walk != End) {
        std::wstring Relative = Walk->path().lexically_relative(Folder).wstring();
        bool IsFile = Walk->is_regular_file(Code);
        if (Code) break;
        if (IsFile && _wcsicmp(Relative.c_str(), L"UPDATE.map") != 0) {
            if (Relative.find(L' ') != std::wstring::npos) { std::wcout << L"Rejected: space in name: " << Relative << L"\n"; return 1; }
            std::string Hash = Sha256File(Walk->path().wstring());
            if (Hash.empty()) { std::wcout << L"Rejected: cannot hash: " << Relative << L"\n"; return 1; }
            Output += "NEW " + ToUtf8(Relative) + " " + Hash + "\n";
            Count++;
        }
        Walk.increment(Code);
    }
    if (Code) { std::wcout << L"Rejected: cannot read the whole folder\n"; return 1; }
    std::ofstream Out(MapPath, std::ios::binary | std::ios::trunc);
    Out << Output;
    Out.close();
    if (!Out) { std::wcout << L"Failed: cannot write UPDATE.map\n"; return 1; }
    std::wcout << L"Registered " << Count << L" files\n";
    return 0;
}

// MatchMaps: for every file listed in both maps with the same hash, turns its NEW line in the second map into SAME, 0 on success. Calls ReadMapFile, ParseMap, ToUtf8, std::getline, _stricmp.
static int MatchMaps(const std::wstring& FirstPath, const std::wstring& SecondPath) {
    UpdateMap First;
    if (!ReadMapFile(FirstPath, First)) { std::wcout << L"Rejected: cannot read or parse path1\n"; return 1; }
    std::ifstream In(SecondPath, std::ios::binary);
    if (!In) { std::wcout << L"Rejected: cannot open path2\n"; return 1; }
    std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
    In.close();
    UpdateMap Second;
    if (!ParseMap(Text, Second)) { std::wcout << L"Rejected: path2 is not a valid map\n"; return 1; }
    std::istringstream Stream(Text);
    std::string Line;
    std::string Output;
    int Number = 0;
    int Both = 0;
    int Changed = 0;
    while (std::getline(Stream, Line)) {
        if (!Line.empty() && Line.back() == '\r') Line.pop_back();
        Number++;
        bool IsNew = Line.compare(0, 4, "NEW ") == 0;
        if (Number > 3 && (IsNew || Line.compare(0, 5, "SAME ") == 0)) {
            std::string Rest = Line.substr(IsNew ? 4 : 5);
            size_t Space = Rest.find(' ');
            std::string PathText = (Space == std::string::npos) ? Rest : Rest.substr(0, Space);
            std::string Hash = (Space == std::string::npos) ? "" : Rest.substr(Space + 1);
            for (const MapFile& Other : First.Files) {
                if (_stricmp(ToUtf8(Other.Path).c_str(), PathText.c_str()) != 0) continue;
                Both++;
                if (IsNew && _stricmp(Other.Sha256.c_str(), Hash.c_str()) == 0) { Line = "SAME " + Rest; Changed++; }
                break;
            }
        }
        Output += Line + "\n";
    }
    if (Changed > 0) {
        std::ofstream Out(SecondPath, std::ios::binary | std::ios::trunc);
        Out << Output;
        Out.close();
        if (!Out) { std::wcout << L"Failed: cannot write path2\n"; return 1; }
    }
    std::wcout << L"In both maps: " << Both << L" files, NEW changed to SAME: " << Changed << L"\n";
    return 0;
}

// wmain: --hc health line, register mode, match mode or the whole update flow (Argv[1] = full root folder path). Calls std::wcout, RegisterMap, MatchMaps, CreateMutexW, SetDataRoot, LoadIdentity, ReadPassword, ReadServerHost, ReadLocalVersion, PostJson, ParseMap, ReadMapFile, AddOldOnlyFiles, NewToSame, RunPucTries, RunUcLines, ReportResult.
int wmain(int Argc, wchar_t* Argv[]) {
    if (Argc == 2 && std::wstring(Argv[1]) == L"--hc") {
        std::wcout << L"updater healthy v1.2\n";
        return 0;
    }
    if (Argc >= 2 && std::wstring(Argv[1]) == L"match") {
        if (Argc != 4) { std::wcout << L"Use: au.exe match \"path1\\UPDATE.map\" \"path2\\UPDATE.map\"\n"; return 1; }
        return MatchMaps(Argv[2], Argv[3]);
    }
    if (Argc >= 2 && std::wstring(Argv[1]) == L"register") {
        if (Argc != 3) { std::wcout << L"Use: au.exe register \"path\\UPDATE.map\"\n"; return 1; }
        return RegisterMap(Argv[2]);
    }
    HANDLE Only = CreateMutexW(nullptr, TRUE, L"Local\\BiFrostAutoUpdate");
    if (!Only || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    if (Argc < 2) return 0;
    std::wstring Root = Argv[1];
    while (!Root.empty() && (Root.back() == L'\\' || Root.back() == L'"')) Root.pop_back();
    if (GetFileAttributesW((Root + L"\\UPDATE.map").c_str()) == INVALID_FILE_ATTRIBUTES) return 0;
    std::wstring Parent = Root.substr(0, Root.find_last_of(L'\\'));
    if (!SetCurrentDirectoryW(Parent.c_str())) return 0;
    SetDataRoot(Root);

    std::string Id, Name;
    std::wstring Error;
    if (!LoadIdentity(Id, Name, Error)) return 0;
    std::string Password;
    if (!ReadPassword(Password, Error)) return 0;
    std::wstring Host = ReadServerHost(Root);
    if (Host.empty()) return 0;

    std::string LocalVersion = ReadLocalVersion(Root + L"\\UPDATE.map");
    if (LocalVersion.empty()) return 0;
    Bytes Salt, Key;
    if (!FromHex(Id, Salt) || !MakeKey(Password, Salt, Key)) return 0;
    std::string LockedVersion;
    if (!LockText(Key, LocalVersion, LockedVersion)) return 0;

    std::string NewMapText;
    ULONGLONG Start = GetTickCount64();
    for (;;) {
        if (GetTickCount64() - Start >= GiveUpMs) return 0;
        std::string Reply;
        DWORD Status = PostJson(Host, L"/updatecheck", "{\"Id\":\"" + Id + "\",\"Data\":\"" + LockedVersion + "\"}", Reply);
        if (Status >= 400 && Status < 500) return 0;
        std::string ReplyStatus = ReadText(Reply, "Status");
        if (ReplyStatus == "NoUpdate" || ReplyStatus == "Denied") return 0;
        if (ReplyStatus == "Accepted") {
            std::string LockedMap = ReadText(Reply, "Data");
            if (!UnlockText(Key, LockedMap, NewMapText)) return 0;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(PollEveryMs));
    }

    UpdateMap Map;
    if (!ParseMap(NewMapText, Map)) return 0;
    UpdateMap OldMap;
    if (ReadMapFile(Root + L"\\UPDATE.map", OldMap)) AddOldOnlyFiles(OldMap, Root, Sha256File, Map, NewMapText);

    std::wstring BaseName = Root.substr(Root.find_last_of(L'\\') + 1);
    std::wstring NewRoot = Parent + L"\\" + BaseName + L".new";
    std::wstring OldRoot = Parent + L"\\" + BaseName + L".old";
    DeleteFolder(NewRoot);
    CreateDirectoryW(NewRoot.c_str(), nullptr);

    for (const MapFile& File : Map.Files) {
        bool Ok = File.IsNew ? DownloadAndCheck(Host, Id, Key, File, NewRoot) : CopyAndCheck(Host, Id, Key, File, Root, NewRoot);
        if (!Ok) { DeleteFolder(NewRoot); return 0; }
    }

    std::ofstream MapOut(NewRoot + L"\\UPDATE.map", std::ios::binary);
    MapOut << NewToSame(NewMapText);
    MapOut.close();
    if (!MapOut) { DeleteFolder(NewRoot); return 0; }

    bool Swapped = false;
    if (RunPucTries(Map.PucLine, Parent)) {
        DeleteFolder(OldRoot);
        if (MoveFileW(Root.c_str(), OldRoot.c_str())) {
            if (MoveFileW(NewRoot.c_str(), Root.c_str())) Swapped = true;
            else MoveFileW(OldRoot.c_str(), Root.c_str());
        }
    }
    if (!Swapped) DeleteFolder(NewRoot);

    RunUcLines(Map.UcLines, Root);
    ReportResult(Host, Id, Key, std::string(Swapped ? "Done " : "Failed ") + Map.Version);
    return 0;
}