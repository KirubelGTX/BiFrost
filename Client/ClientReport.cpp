// ClientReport.cpp
// Kitchen for ClientReport.h: builds the report JSON (hotspot parts + updater word), locks it with the PC password and POSTs it to /report.
// Key = password + the device id itself as salt (same as the Server). A hotspot part that fails becomes "Unknown" / empty.
#include "ClientReport.h"
#include "ClientCrypto.h"
#include "DeviceIdentity.h"
#include "HotspotCheck.h"
#include "HotspotState.h"
#include "HotspotConfig.h"
#include "UpdaterHealth.h"
#include "ClientVersion.h"
#include "UpdateWake.h"
#include <windows.h>
#include <winhttp.h>
#include <cstdio>

// StepError: builds a plain-words error for one failed step. Calls GetLastError, std::to_wstring.
static std::wstring StepError(const wchar_t* Step) {
    return std::wstring(Step) + L" failed, Windows error " + std::to_wstring(GetLastError());
}

// JsonText: escapes quotes, backslashes and control characters so a text is safe inside JSON quotes. Calls snprintf.
static std::string JsonText(const std::string& Text) {
    std::string Out;
    for (char C : Text) {
        if (C == '"') {
            Out += "\\\"";
        } else if (C == '\\') {
            Out += "\\\\";
        } else if (static_cast<unsigned char>(C) < 32) {
            char Code[8];
            snprintf(Code, sizeof(Code), "\\u%04x", static_cast<unsigned char>(C));
            Out += Code;
        } else {
            Out.push_back(C);
        }
    }
    return Out;
}

// ReadHotspotInfo: reads hotspot state, name and password, each part on its own, failed parts stay "Unknown" / empty. Calls CheckHotspotAllowed, ReadHotspotState, ReadHotspotConfig.
static void ReadHotspotInfo(std::string& State, std::string& Ssid, std::string& HotspotPassword) {
    State = "Unknown";
    Ssid.clear();
    HotspotPassword.clear();
    winrt::Windows::Networking::Connectivity::ConnectionProfile Profile{ nullptr };
    std::string Problem;
    if (!CheckHotspotAllowed(Profile, Problem)) return;
    std::string ReadState;
    if (ReadHotspotState(Profile, ReadState, Problem)) State = ReadState;
    std::string ReadSsid;
    std::string ReadPass;
    if (ReadHotspotConfig(Profile, ReadSsid, ReadPass, Problem)) {
        Ssid = ReadSsid;
        HotspotPassword = ReadPass;
    }
}

// BuildJson: builds the report text {"State":"..","Ssid":"..","Password":"..","Updater":"..","Version":".."}. Calls JsonText.
static std::string BuildJson(const std::string& State, const std::string& Ssid, const std::string& HotspotPassword, const std::string& Updater, const std::string& Version) {
    return "{\"State\":\"" + JsonText(State) + "\",\"Ssid\":\"" + JsonText(Ssid) + "\",\"Password\":\"" + JsonText(HotspotPassword) + "\",\"Updater\":\"" + JsonText(Updater) + "\",\"Version\":\"" + JsonText(Version) + "\"}";
}

// LockReport: makes the key from the PC password and the id bytes, locks the report text into hex. Calls FromHex, MakeKey, LockText.
static bool LockReport(const std::string& Id, const std::string& PcPassword, const std::string& Json, std::string& Data, std::wstring& Error) {
    Bytes Salt;
    Bytes Key;
    if (!FromHex(Id, Salt) || !MakeKey(PcPassword, Salt, Key)) { Error = L"Cannot make the report key"; return false; }
    if (!LockText(Key, Json, Data)) { Error = L"Cannot lock the report"; return false; }
    return true;
}

// PostReport: POSTs the JSON body to https://ServerHost/report, true only if status 200 and the reply holds Status OK, wakes au.exe when it also says Update. Calls WakeUpdater, WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSendRequest, WinHttpReceiveResponse, WinHttpReadData.
static bool PostReport(const std::wstring& ServerHost, const std::string& Body, std::wstring& Error) {
    HINTERNET Session = WinHttpOpen(L"BiFrostClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!Session) { Error = StepError(L"WinHttpOpen"); return false; }
    WinHttpSetTimeouts(Session, 5000, 5000, 5000, 5000);

    HINTERNET Connection = WinHttpConnect(Session, ServerHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!Connection) { Error = StepError(L"WinHttpConnect"); WinHttpCloseHandle(Session); return false; }

    HINTERNET Request = WinHttpOpenRequest(Connection, L"POST", L"/report", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!Request) {
        Error = StepError(L"WinHttpOpenRequest");
        WinHttpCloseHandle(Connection);
        WinHttpCloseHandle(Session);
        return false;
    }

    bool Ok = false;
    std::string Reply;
    const wchar_t* Headers = L"Content-Type: application/json";
    DWORD Size = static_cast<DWORD>(Body.size());

    if (!WinHttpSendRequest(Request, Headers, static_cast<DWORD>(-1L), (LPVOID)Body.data(), Size, Size, 0)) {
        Error = StepError(L"WinHttpSendRequest");
    } else if (!WinHttpReceiveResponse(Request, nullptr)) {
        Error = StepError(L"WinHttpReceiveResponse");
    } else {
        DWORD Status = 0;
        DWORD StatusSize = sizeof(Status);
        WinHttpQueryHeaders(Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &Status, &StatusSize, WINHTTP_NO_HEADER_INDEX);
        char Buffer[1024];
        DWORD Got = 0;
        while (WinHttpReadData(Request, Buffer, sizeof(Buffer), &Got) && Got > 0) Reply.append(Buffer, Got);
        if (Status != 200) {
            Error = L"The Server answered with status " + std::to_wstring(Status) + L": " + std::wstring(Reply.begin(), Reply.end());
        } else if (Reply.find("\"Status\":\"OK\"") != std::string::npos) {
            Ok = true;
            if (Reply.find("\"Update\":true") != std::string::npos) WakeUpdater();
        } else {
            Error = L"The Server answer was not OK";
        }
    }

    WinHttpCloseHandle(Request);
    WinHttpCloseHandle(Connection);
    WinHttpCloseHandle(Session);
    return Ok;
}

// SendReport: builds and locks the report, POSTs it to /report, true only if the Server says OK. Calls LoadIdentity, ReadPassword, ReadHotspotInfo, UpdaterWord, ReadOwnVersion, BuildJson, LockReport, PostReport.
bool SendReport(const std::wstring& ServerHost, std::wstring& Error) {
    std::string Id;
    std::string Name;
    if (!LoadIdentity(Id, Name, Error)) return false;
    std::string PcPassword;
    if (!ReadPassword(PcPassword, Error)) return false;

    std::string State;
    std::string Ssid;
    std::string HotspotPassword;
    ReadHotspotInfo(State, Ssid, HotspotPassword);

    std::string Data;
    if (!LockReport(Id, PcPassword, BuildJson(State, Ssid, HotspotPassword, UpdaterWord(), ReadOwnVersion()), Data, Error)) return false;
    std::string Body = "{\"Id\":\"" + Id + "\",\"Data\":\"" + Data + "\"}";
    return PostReport(ServerHost, Body, Error);
}