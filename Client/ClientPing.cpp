// ClientPing.cpp
// Kitchen for ClientPing.h: sends one empty knock to the Server with Windows' own WinHTTP.
// Does an empty GET on /ping over HTTPS (port 443) and checks the reply says "alive".
// Short timeouts, so a dead Server never hangs the Client. Errors come back in plain words.
// No admin, no open ports, outgoing only.
#include "ClientPing.h"
#include <windows.h>
#include <winhttp.h>

// StepError: builds a plain-words error for one failed step. Calls GetLastError, std::to_wstring.
static std::wstring StepError(const wchar_t* Step) {
    return std::wstring(Step) + L" failed, Windows error " + std::to_wstring(GetLastError());
}

// SendPing: empty GET knock on https://ServerHost/ping, true only if status 200 and the reply is "alive". Calls WinHttpOpen, WinHttpConnect, WinHttpOpenRequest, WinHttpSendRequest, WinHttpReceiveResponse, WinHttpReadData.
bool SendPing(const std::wstring& ServerHost, std::wstring& Error) {
    HINTERNET Session = WinHttpOpen(L"BiFrostClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!Session) { Error = StepError(L"WinHttpOpen"); return false; }
    WinHttpSetTimeouts(Session, 5000, 5000, 5000, 5000);

    HINTERNET Connection = WinHttpConnect(Session, ServerHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!Connection) { Error = StepError(L"WinHttpConnect"); WinHttpCloseHandle(Session); return false; }

    HINTERNET Request = WinHttpOpenRequest(Connection, L"GET", L"/ping", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!Request) {
        Error = StepError(L"WinHttpOpenRequest");
        WinHttpCloseHandle(Connection);
        WinHttpCloseHandle(Session);
        return false;
    }

    bool Ok = false;
    std::string Reply;

    if (!WinHttpSendRequest(Request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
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
            Error = L"The Server answered with status " + std::to_wstring(Status);
        } else {
            if (Reply == "alive") Ok = true;
            else Error = L"The Server answer was not alive";
        }
    }

    WinHttpCloseHandle(Request);
    WinHttpCloseHandle(Connection);
    WinHttpCloseHandle(Session);
    return Ok;
}