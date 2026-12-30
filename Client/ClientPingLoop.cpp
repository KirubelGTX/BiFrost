// ClientPingLoop.cpp
// Kitchen for ClientPingLoop.h: the background pinger, right at start then every 10 seconds it sends an empty knock (SendPing).
// Server name is read from ServerHost.txt next to the exe. The latest results are kept in plain words for the window.
// A good knock starts the join, the report and the line (ClientJoin, ClientReport, ClientLine), a failed knock cancels the join and the line.
#include "ClientPingLoop.h"
#include "ClientPing.h"
#include "ClientJoin.h"
#include "ClientReport.h"
#include "ClientLine.h"
#include <windows.h>
#include <thread>
#include <mutex>
#include <atomic>

static std::thread PingThread;
static std::mutex StatusLock;
static std::wstring StatusText = L"Ping has not run yet.";
static std::wstring ReportText = L"Report has not run yet.";
static HANDLE StopEvent = nullptr;
static std::atomic<bool> LastPingOk{ false };
static const DWORD PingEveryMs = 10000;

// SetStatus: saves the latest result text for the window. Calls std::mutex lock.
static void SetStatus(const std::wstring& Text) {
    std::lock_guard<std::mutex> Guard(StatusLock);
    StatusText = Text;
}

// SetReport: saves the latest report result text for the window. Calls std::mutex lock.
static void SetReport(const std::wstring& Text) {
    std::lock_guard<std::mutex> Guard(StatusLock);
    ReportText = Text;
}

// Widen: turns plain ASCII text into wide text. Calls nothing.
static std::wstring Widen(const std::string& Text) {
    return std::wstring(Text.begin(), Text.end());
}

// ReadServerHost: reads ServerHost.txt next to the exe, fills Error if missing or empty. Calls GetModuleFileNameW, CreateFileW, ReadFile.
static std::wstring ReadServerHost(std::wstring& Error) {
    wchar_t Path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, Path, MAX_PATH);
    std::wstring File = Path;
    size_t Slash = File.find_last_of(L'\\');
    File = File.substr(0, Slash + 1) + L"ServerHost.txt";

    HANDLE Handle = CreateFileW(File.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) { Error = L"Cannot open ServerHost.txt next to the exe: " + File; return L""; }
    char Buffer[512] = {};
    DWORD Got = 0;
    ReadFile(Handle, Buffer, sizeof(Buffer) - 1, &Got, nullptr);
    CloseHandle(Handle);

    std::string Raw(Buffer, Got);
    if (Raw.size() >= 3 && static_cast<unsigned char>(Raw[0]) == 0xEF && static_cast<unsigned char>(Raw[1]) == 0xBB && static_cast<unsigned char>(Raw[2]) == 0xBF) Raw.erase(0, 3);
    std::string Host;
    for (char C : Raw) {
        if (C == '\r' || C == '\n' || C == ' ' || C == '\t') { if (!Host.empty()) break; else continue; }
        Host.push_back(C);
    }
    if (Host.empty()) { Error = L"ServerHost.txt is empty. Put the Server name in it, like yourname.tailxxxx.ts.net"; return L""; }
    return std::wstring(Host.begin(), Host.end());
}

// PingOnce: sends one empty knock, saves the result text, then starts or cancels the join and the line. Calls ReadServerHost, SendPing, SetStatus, StartJoin, StartLine, SendReport, SetReport, CancelJoin, CancelLine.
static void PingOnce() {
    std::wstring Error;
    std::wstring Host = ReadServerHost(Error);
    if (Host.empty()) { LastPingOk = false; SetStatus(L"Ping not sent. " + Error); return; }

    LastPingOk = SendPing(Host, Error);
    if (LastPingOk) {
        SYSTEMTIME Now;
        GetLocalTime(&Now);
        wchar_t Clock[16];
        swprintf_s(Clock, L"%02d:%02d:%02d", Now.wHour, Now.wMinute, Now.wSecond);
        SetStatus(L"Last ping OK at " + std::wstring(Clock) + L". Server said: alive");
        StartJoin(Host);
        StartLine(Host);
        std::wstring ReportError;
        if (SendReport(Host, ReportError)) {
            SYSTEMTIME ReportNow;
            GetLocalTime(&ReportNow);
            wchar_t ReportClock[16];
            swprintf_s(ReportClock, L"%02d:%02d:%02d", ReportNow.wHour, ReportNow.wMinute, ReportNow.wSecond);
            SetReport(L"Report OK at " + std::wstring(ReportClock));
        } else {
            SetReport(L"Report FAILED. " + ReportError);
        }
    } else {
        SetStatus(L"Last ping FAILED. " + Error);
        CancelJoin();
        CancelLine();
    }
}

// PingThreadMain: pings now, then every 10 seconds until the stop event fires. Calls PingOnce, WaitForSingleObject.
static void PingThreadMain() {
    do {
        PingOnce();
    } while (WaitForSingleObject(StopEvent, PingEveryMs) == WAIT_TIMEOUT);
}

// StartPingLoop: starts the background ping thread, does nothing if already running. Calls CreateEventW, std::thread.
void StartPingLoop() {
    if (PingThread.joinable()) return;
    StopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    PingThread = std::thread(PingThreadMain);
}

// StopPingLoop: tells the thread to stop and waits for it to end. Calls SetEvent, std::thread::join, StopJoin, StopLine, CloseHandle.
void StopPingLoop() {
    if (!PingThread.joinable()) return;
    SetEvent(StopEvent);
    PingThread.join();
    StopJoin();
    StopLine();
    CloseHandle(StopEvent);
    StopEvent = nullptr;
}

// IsServerAlive: true when the latest ping got a reply. Calls std::atomic load.
bool IsServerAlive() {
    return LastPingOk.load();
}

// GetPingStatus: returns the latest ping, join, report and line results as plain text for the window. Calls std::mutex lock, GetJoinStatus, GetLineStatus.
std::wstring GetPingStatus() {
    std::lock_guard<std::mutex> Guard(StatusLock);
    return StatusText + L" | Join: " + GetJoinStatus() + L" | Report: " + ReportText + L" | Line: " + GetLineStatus();
}