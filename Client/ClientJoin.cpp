// ClientJoin.cpp
// Kitchen for ClientJoin.h: asks /request every 2 seconds for up to 2 minutes, until OK, Denied or Challenge.
// On Challenge: popup asks the password (3 tries), unlocks the word, reverses it, locks it, posts it to /answer.
// Accepted: the password goes into device_password.txt. 3 wrong tries: /answer is told Failed.
// Own thread, own WinHTTP calls. Denied, timeout or failure: it asks again at the next good ping.
#include "ClientJoin.h"
#include "ClientCrypto.h"
#include "DeviceIdentity.h"
#include "UI/PasswordWindow.h"
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <mutex>
#include <thread>

static std::thread JoinThread;
static std::mutex JoinStatusLock;
static std::wstring JoinStatus = L"Join has not started.";
static HANDLE JoinStopEvent = nullptr;
static std::atomic<bool> JoinRunning(false);
static std::atomic<bool> JoinDone(false);
static const ULONGLONG GiveUpAfterMs = 120000;
static const DWORD AskEveryMs = 2000;

// SetJoinStatus: saves the latest join text for the window. Calls std::mutex lock.
static void SetJoinStatus(const std::wstring& Text) {
    std::lock_guard<std::mutex> Guard(JoinStatusLock);
    JoinStatus = Text;
}

// StepError: builds a plain-words error for one failed step. Calls GetLastError, std::to_wstring.
static std::wstring StepError(const wchar_t* Step) {
    return std::wstring(Step) + L" failed, Windows error " + std::to_wstring(GetLastError());
}

// ToUtf8: turns wide text into UTF-8 bytes (same bytes the Server uses for the password). Calls WideCharToMultiByte.
static std::string ToUtf8(const std::wstring& Text) {
    if (Text.empty()) return "";
    int Size = WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), nullptr, 0, nullptr, nullptr);
    std::string Out(Size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), &Out[0], Size, nullptr, nullptr);
    return Out;
}

// ReadText: pulls one text value (like Status) out of the Server's JSON reply. Calls std::string::find.
static std::string ReadText(const std::string& Reply, const std::string& Key) {
    size_t At = Reply.find("\"" + Key + "\"");
    size_t Colon = (At == std::string::npos) ? std::string::npos : Reply.find(':', At);
    size_t Open = (Colon == std::string::npos) ? std::string::npos : Reply.find('"', Colon);
    size_t Close = (Open == std::string::npos) ? std::string::npos : Reply.find('"', Open + 1);
    if (Close == std::string::npos) return "";
    return Reply.substr(Open + 1, Close - Open - 1);
}

// PostJson: posts a JSON body to https://Host/Path and returns the reply text, true only on status 200. Calls WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSendRequest, WinHttpReceiveResponse, WinHttpReadData.
static bool PostJson(const std::wstring& Host, const wchar_t* Path, const std::string& Body, std::string& Reply, std::wstring& Error) {
    Reply.clear();
    HINTERNET Session = WinHttpOpen(L"BiFrostClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!Session) { Error = StepError(L"WinHttpOpen"); return false; }
    WinHttpSetTimeouts(Session, 5000, 5000, 5000, 5000);
    HINTERNET Connection = WinHttpConnect(Session, Host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET Request = Connection ? WinHttpOpenRequest(Connection, L"POST", Path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool Ok = false;
    if (!Request) {
        Error = StepError(L"WinHttpConnect or WinHttpOpenRequest");
    } else if (!WinHttpSendRequest(Request, L"Content-Type: application/json", static_cast<DWORD>(-1), (LPVOID)Body.data(),
            static_cast<DWORD>(Body.size()), static_cast<DWORD>(Body.size()), 0)) {
        Error = StepError(L"WinHttpSendRequest");
    } else if (!WinHttpReceiveResponse(Request, nullptr)) {
        Error = StepError(L"WinHttpReceiveResponse");
    } else {
        DWORD Status = 0;
        DWORD StatusSize = sizeof(Status);
        WinHttpQueryHeaders(Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &Status, &StatusSize, WINHTTP_NO_HEADER_INDEX);
        char Buffer[2048];
        DWORD Got = 0;
        while (WinHttpReadData(Request, Buffer, sizeof(Buffer), &Got) && Got > 0) Reply.append(Buffer, Got);
        if (Status == 200) Ok = true;
        else Error = L"The Server answered with status " + std::to_wstring(Status);
    }
    if (Request) WinHttpCloseHandle(Request);
    if (Connection) WinHttpCloseHandle(Connection);
    WinHttpCloseHandle(Session);
    return Ok;
}

// RunChallenge: asks the password up to 3 times, answers the Server's challenge, or tells it Failed. Calls ReadText, FromHex, AskPassword, MakeKey, UnlockText, LockText, PostJson, SavePassword.
static void RunChallenge(const std::wstring& Host, const std::string& Id, const std::string& Reply) {
    Bytes Salt;
    std::string Data = ReadText(Reply, "Data");
    if (!FromHex(ReadText(Reply, "Salt"), Salt) || Data.empty()) { SetJoinStatus(L"The Server challenge was broken."); return; }
    std::wstring Note = L"The Server wants this PC's password.";
    for (int Try = 1; Try <= 3; Try++) {
        std::wstring Typed;
        if (!AskPassword(L"Try " + std::to_wstring(Try) + L" of 3. " + Note, Typed, JoinStopEvent)) {
            SetJoinStatus(L"Password popup closed, join stopped.");
            return;
        }
        std::string Password = ToUtf8(Typed);
        Bytes Key;
        std::string Word;
        if (!MakeKey(Password, Salt, Key) || !UnlockText(Key, Data, Word)) { Note = L"Wrong password."; continue; }
        std::string Back;
        std::string Sent;
        std::wstring Error;
        if (!LockText(Key, std::string(Word.rbegin(), Word.rend()), Back)) { SetJoinStatus(L"Windows could not lock the answer."); return; }
        bool Posted = PostJson(Host, L"/answer", "{\"Id\":\"" + Id + "\",\"Data\":\"" + Back + "\"}", Sent, Error);
        if (Posted && ReadText(Sent, "Status") == "Accepted") {
            if (!SavePassword(Password, Error)) { SetJoinStatus(L"Accepted, but the password was not saved. " + Error); return; }
            JoinDone = true;
            SetJoinStatus(L"Joined: the Server accepted this PC.");
        } else {
            SetJoinStatus(L"The Server did not accept the answer. " + Error);
        }
        return;
    }
    std::string Sent;
    std::wstring Error;
    PostJson(Host, L"/answer", "{\"Id\":\"" + Id + "\",\"Failed\":true}", Sent, Error);
    SetJoinStatus(L"3 wrong passwords, the Server was told. Will ask again later.");
}

// JoinThreadMain: asks /request every 2 s for up to 2 minutes and reacts to the Server's Status. Calls LoadIdentity, PostJson, ReadText, RunChallenge, WaitForSingleObject.
static void JoinThreadMain(std::wstring Host) {
    std::string Id;
    std::string Name;
    std::wstring Error;
    if (!LoadIdentity(Id, Name, Error)) {
        SetJoinStatus(L"Join stopped. " + Error);
        JoinRunning = false;
        return;
    }
    std::string Body = "{\"Name\":\"" + Name + "\",\"Id\":\"" + Id + "\"}";
    ULONGLONG Start = GetTickCount64();
    SetJoinStatus(L"Asking the Server to accept this PC...");
    while (GetTickCount64() - Start < GiveUpAfterMs) {
        std::string Reply;
        if (PostJson(Host, L"/request", Body, Reply, Error)) {
            std::string Status = ReadText(Reply, "Status");
            if (Status == "OK") { JoinDone = true; SetJoinStatus(L"Joined: the Server already knows this PC."); break; }
            if (Status == "Denied") { SetJoinStatus(L"The Server said no. Will ask again later."); break; }
            if (Status == "Challenge") { RunChallenge(Host, Id, Reply); break; }
            SetJoinStatus(L"Waiting for the owner to answer...");
        } else {
            SetJoinStatus(L"Join request failed. " + Error);
        }
        if (WaitForSingleObject(JoinStopEvent, AskEveryMs) != WAIT_TIMEOUT) break;
    }
    if (GetTickCount64() - Start >= GiveUpAfterMs) SetJoinStatus(L"No answer in 2 minutes. Will ask again later.");
    JoinRunning = false;
}

// StartJoin: starts the join thread unless one is running or this PC already joined. Calls CreateEventW, std::thread.
void StartJoin(const std::wstring& ServerHost) {
    if (JoinRunning || JoinDone) return;
    if (JoinThread.joinable()) JoinThread.join();
    if (!JoinStopEvent) JoinStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    ResetEvent(JoinStopEvent);
    JoinRunning = true;
    JoinThread = std::thread(JoinThreadMain, ServerHost);
}

// StopJoin: stops the join thread (and its popup) and waits for it to end. Calls SetEvent, std::thread::join, CloseHandle.
void StopJoin() {
    if (JoinStopEvent) SetEvent(JoinStopEvent);
    if (JoinThread.joinable()) JoinThread.join();
    if (JoinStopEvent) { CloseHandle(JoinStopEvent); JoinStopEvent = nullptr; }
}

// GetJoinStatus: the latest join result in plain words for the window. Calls std::mutex lock.
std::wstring GetJoinStatus() {
    std::lock_guard<std::mutex> Guard(JoinStatusLock);
    return JoinStatus;
}



// CancelJoin: rings the stop bell so the handshake quits and writes the reason in the status. Calls SetJoinStatus, SetEvent.
void CancelJoin() {
    if (!JoinRunning) return;
    SetJoinStatus(L"Server lost, handshake stopped.");
    if (JoinStopEvent) SetEvent(JoinStopEvent);
}