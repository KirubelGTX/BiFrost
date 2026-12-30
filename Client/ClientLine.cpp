// ClientLine.cpp
// Kitchen for ClientLine.h: dials wss://ServerHost/line with WinHTTP, says a locked hello, then waits for orders.
// Every message is { Id, Data } locked like the report (key = PC password + device id as salt).
// An order: check the hotspot, flip it if needed, wait 2 s, check again, send a locked Succeed or Failed.
#include "ClientLine.h"
#include "ClientCrypto.h"
#include "DeviceIdentity.h"
#include "HotspotCheck.h"
#include "HotspotState.h"
#include "HotspotToggle.h"
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>

static std::thread LineThread;
static std::atomic<bool> LineRunning{ false };
static std::mutex LineLock;
static HINTERNET LineSession = nullptr;
static HINTERNET LineConnection = nullptr;
static HINTERNET LineSocket = nullptr;
static std::wstring LineText = L"Line has not run yet.";

// SetLineText: saves the latest line result text for the window. Calls std::mutex lock.
static void SetLineText(const std::wstring& Text) {
    std::lock_guard<std::mutex> Guard(LineLock);
    LineText = Text;
}

// CloseLineHandles: closes the socket, connection and session (safe from any thread, safe to call twice). Calls WinHttpCloseHandle.
static void CloseLineHandles() {
    std::lock_guard<std::mutex> Guard(LineLock);
    if (LineSocket) { WinHttpCloseHandle(LineSocket); LineSocket = nullptr; }
    if (LineConnection) { WinHttpCloseHandle(LineConnection); LineConnection = nullptr; }
    if (LineSession) { WinHttpCloseHandle(LineSession); LineSession = nullptr; }
}

// StepError: builds a plain-words error for one failed step. Calls GetLastError, std::to_wstring.
static std::wstring StepError(const wchar_t* Step) {
    return std::wstring(Step) + L" failed, Windows error " + std::to_wstring(GetLastError());
}

// Widen: turns plain ASCII text into wide text. Calls nothing.
static std::wstring Widen(const std::string& Text) {
    return std::wstring(Text.begin(), Text.end());
}

// ClockText: the local time as hh:mm:ss. Calls GetLocalTime, swprintf_s.
static std::wstring ClockText() {
    SYSTEMTIME Now;
    GetLocalTime(&Now);
    wchar_t Clock[16];
    swprintf_s(Clock, L"%02d:%02d:%02d", Now.wHour, Now.wMinute, Now.wSecond);
    return Clock;
}

// JsonField: returns the plain text value of "Name":"value" inside a small JSON text, empty when missing. Calls nothing.
static std::string JsonField(const std::string& Text, const std::string& Name) {
    std::string Key = "\"" + Name + "\":\"";
    size_t Start = Text.find(Key);
    if (Start == std::string::npos) return "";
    Start += Key.size();
    size_t End = Text.find('"', Start);
    if (End == std::string::npos) return "";
    return Text.substr(Start, End - Start);
}

// OpenLine: dials wss://ServerHost/line and upgrades it to a WebSocket, keeps the handles for CancelLine. Calls WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSetOption, WinHttpSendRequest, WinHttpReceiveResponse, WinHttpWebSocketCompleteUpgrade.
static bool OpenLine(const std::wstring& Host, HINTERNET& Socket, std::wstring& Error) {
    HINTERNET Session = WinHttpOpen(L"BiFrostClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!Session) { Error = StepError(L"WinHttpOpen"); return false; }
    WinHttpSetTimeouts(Session, 5000, 5000, 5000, 0);
    HINTERNET Connection = WinHttpConnect(Session, Host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!Connection) { Error = StepError(L"WinHttpConnect"); WinHttpCloseHandle(Session); return false; }
    HINTERNET Request = WinHttpOpenRequest(Connection, L"GET", L"/line", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!Request) {
        Error = StepError(L"WinHttpOpenRequest");
        WinHttpCloseHandle(Connection);
        WinHttpCloseHandle(Session);
        return false;
    }
    const wchar_t* Step = nullptr;
    Socket = nullptr;
    if (!WinHttpSetOption(Request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0)) Step = L"WinHttpSetOption";
    else if (!WinHttpSendRequest(Request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) Step = L"WinHttpSendRequest";
    else if (!WinHttpReceiveResponse(Request, nullptr)) Step = L"WinHttpReceiveResponse";
    else {
        Socket = WinHttpWebSocketCompleteUpgrade(Request, 0);
        if (!Socket) Step = L"WinHttpWebSocketCompleteUpgrade";
    }
    if (Step) Error = StepError(Step);
    WinHttpCloseHandle(Request);
    if (Step) {
        WinHttpCloseHandle(Connection);
        WinHttpCloseHandle(Session);
        return false;
    }
    std::lock_guard<std::mutex> Guard(LineLock);
    LineSession = Session;
    LineConnection = Connection;
    LineSocket = Socket;
    return true;
}

// SendText: sends one text message on the line. Calls WinHttpWebSocketSend.
static bool SendText(HINTERNET Socket, const std::string& Text) {
    return WinHttpWebSocketSend(Socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (PVOID)Text.data(), static_cast<DWORD>(Text.size())) == NO_ERROR;
}

// ReceiveText: waits for one whole text message, false when the line closed or broke. Calls WinHttpWebSocketReceive.
static bool ReceiveText(HINTERNET Socket, std::string& Text) {
    Text.clear();
    char Buffer[2048];
    while (true) {
        DWORD Got = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE Type;
        if (WinHttpWebSocketReceive(Socket, Buffer, sizeof(Buffer), &Got, &Type) != NO_ERROR) return false;
        if (Type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) return false;
        Text.append(Buffer, Got);
        if (Type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) return true;
        if (Text.size() > 50000) return false;
    }
}

// LockedBody: locks a plain JSON text and wraps it as {"Id":"..","Data":".."}. Calls LockText.
static bool LockedBody(const std::string& Id, const Bytes& Key, const std::string& Plain, std::string& Body) {
    std::string Data;
    if (!LockText(Key, Plain, Data)) return false;
    Body = "{\"Id\":\"" + Id + "\",\"Data\":\"" + Data + "\"}";
    return true;
}

// ApplyOrder: makes the hotspot "On" or "Off", already there = true at once, else flips, waits 2 s, checks again. Calls CheckHotspotAllowed, ReadHotspotState, ToggleHotspot, Sleep.
static bool ApplyOrder(const std::string& Want) {
    winrt::Windows::Networking::Connectivity::ConnectionProfile Profile{ nullptr };
    std::string Problem;
    std::string State;
    if (!CheckHotspotAllowed(Profile, Problem)) return false;
    if (!ReadHotspotState(Profile, State, Problem)) return false;
    if (State == Want) return true;
    if (State != "On" && State != "Off") return false;
    if (!ToggleHotspot(Profile, Problem)) return false;
    Sleep(2000);
    if (!ReadHotspotState(Profile, State, Problem)) return false;
    return State == Want;
}

// AnswerOrder: unlocks one Server message, runs the On/Off order inside, sends back a locked Succeed or Failed with the same tag. Calls JsonField, UnlockText, ApplyOrder, LockedBody, SendText, SetLineText.
static void AnswerOrder(HINTERNET Socket, const std::string& Id, const Bytes& Key, const std::string& Text) {
    std::string Plain;
    if (!UnlockText(Key, JsonField(Text, "Data"), Plain)) return;
    if (JsonField(Plain, "Type") != "Order") return;
    std::string Tag = JsonField(Plain, "Tag");
    std::string Want = JsonField(Plain, "Want");
    if (Tag.empty() || (Want != "On" && Want != "Off")) return;
    bool Good = ApplyOrder(Want);
    std::string Body;
    std::string Answer = "{\"Type\":\"Answer\",\"Tag\":\"" + Tag + "\",\"Result\":\"" + (Good ? "Succeed" : "Failed") + "\"}";
    if (LockedBody(Id, Key, Answer, Body)) SendText(Socket, Body);
    SetLineText(L"Order " + Widen(Want) + (Good ? L": Succeed at " : L": FAILED at ") + ClockText());
}

// RunLine: opens the line, says hello, answers orders until the line closes. Calls LoadIdentity, ReadPassword, FromHex, MakeKey, OpenLine, LockedBody, SendText, ReceiveText, AnswerOrder, CloseLineHandles, SetLineText.
static void RunLine(const std::wstring& Host) {
    std::wstring Error;
    std::string Id;
    std::string Name;
    std::string PcPassword;
    if (!LoadIdentity(Id, Name, Error) || !ReadPassword(PcPassword, Error)) { SetLineText(L"Line not opened. " + Error); return; }
    Bytes Salt;
    Bytes Key;
    if (!FromHex(Id, Salt) || !MakeKey(PcPassword, Salt, Key)) { SetLineText(L"Line not opened. Cannot make the line key"); return; }
    SetLineText(L"Line connecting...");
    HINTERNET Socket = nullptr;
    if (!OpenLine(Host, Socket, Error)) { SetLineText(L"Line FAILED to open. " + Error); return; }
    std::string Hello;
    if (!LockedBody(Id, Key, "{\"Type\":\"Hello\"}", Hello) || !SendText(Socket, Hello)) {
        CloseLineHandles();
        SetLineText(L"Line FAILED to say hello");
        return;
    }
    SetLineText(L"Line open at " + ClockText());
    std::string Text;
    while (ReceiveText(Socket, Text)) AnswerOrder(Socket, Id, Key, Text);
    CloseLineHandles();
    SetLineText(L"Line closed at " + ClockText() + L", the next good ping opens it again");
}

// LineMain: thread body, runs the line once and then marks the thread as finished. Calls RunLine.
static void LineMain(std::wstring Host) {
    RunLine(Host);
    LineRunning = false;
}

// StartLine: starts the line thread, does nothing if it already runs. Calls std::thread::join, std::thread.
void StartLine(const std::wstring& ServerHost) {
    if (LineRunning) return;
    if (LineThread.joinable()) LineThread.join();
    LineRunning = true;
    LineThread = std::thread(LineMain, ServerHost);
}

// CancelLine: closes the open line so the thread ends (the next good ping starts it again). Calls CloseLineHandles.
void CancelLine() {
    CloseLineHandles();
}

// StopLine: cancels the line and waits for its thread to end. Calls CancelLine, std::thread::join.
void StopLine() {
    CancelLine();
    if (LineThread.joinable()) LineThread.join();
}

// GetLineStatus: returns the latest line result in plain words for the window. Calls std::mutex lock.
std::wstring GetLineStatus() {
    std::lock_guard<std::mutex> Guard(LineLock);
    return LineText;
}