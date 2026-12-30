// ServerAddress.cpp
// Kitchen for ServerAddress.h: finds the addresses where the owner opens the Server web page.
// Public address: runs "tailscale status --json" (no window) and reads this PC's own DNSName.
// Nothing is hardcoded, so a renamed PC or tailnet shows up right away.
// If Tailscale cannot answer, the error comes back in plain words.
#include "ServerAddress.h"
#include <windows.h>

static const int LocalPort = 8080;

// RunAndRead: runs a command with no window and collects everything it prints. Calls CreatePipe, CreateProcessW, ReadFile, WaitForSingleObject.
static bool RunAndRead(const std::wstring& CommandLine, std::string& Output, std::wstring& Error) {
    SECURITY_ATTRIBUTES Security = { sizeof(Security), nullptr, TRUE };
    HANDLE ReadEnd = nullptr;
    HANDLE WriteEnd = nullptr;
    if (!CreatePipe(&ReadEnd, &WriteEnd, &Security, 0)) {
        Error = L"CreatePipe failed, Windows error " + std::to_wstring(GetLastError());
        return false;
    }
    SetHandleInformation(ReadEnd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    Startup.dwFlags = STARTF_USESTDHANDLES;
    Startup.hStdOutput = WriteEnd;
    Startup.hStdError = WriteEnd;
    Startup.hStdInput = nullptr;
    PROCESS_INFORMATION Info = {};
    std::wstring Command = CommandLine;
    BOOL Started = CreateProcessW(nullptr, &Command[0], nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, nullptr, &Startup, &Info);
    CloseHandle(WriteEnd);
    if (!Started) {
        Error = L"Could not run tailscale, Windows error " + std::to_wstring(GetLastError());
        CloseHandle(ReadEnd);
        return false;
    }

    char Buffer[4096];
    DWORD Got = 0;
    while (ReadFile(ReadEnd, Buffer, sizeof(Buffer), &Got, nullptr) && Got > 0) Output.append(Buffer, Got);
    WaitForSingleObject(Info.hProcess, 5000);
    CloseHandle(ReadEnd);
    CloseHandle(Info.hThread);
    CloseHandle(Info.hProcess);
    return true;
}

// GetLocalAddress: returns the local web address of the Server. Calls std::to_wstring.
std::wstring GetLocalAddress() {
    return L"http://127.0.0.1:" + std::to_wstring(LocalPort);
}

// GetPublicAddress: asks tailscale for this PC's public name and returns the https address. Calls RunAndRead.
std::wstring GetPublicAddress(std::wstring& Error) {
    std::string Output;
    if (!RunAndRead(L"tailscale status --json", Output, Error)) return L"";

    size_t SelfPos = Output.find("\"Self\"");
    if (SelfPos == std::string::npos) { Error = L"Tailscale did not answer with this PC's info. Is Tailscale logged in?"; return L""; }
    size_t Key = Output.find("\"DNSName\"", SelfPos);
    size_t Colon = (Key == std::string::npos) ? std::string::npos : Output.find(':', Key);
    size_t Open = (Colon == std::string::npos) ? std::string::npos : Output.find('"', Colon);
    size_t Close = (Open == std::string::npos) ? std::string::npos : Output.find('"', Open + 1);
    if (Close == std::string::npos) { Error = L"Could not find this PC's public name in the Tailscale answer."; return L""; }

    std::string Name = Output.substr(Open + 1, Close - Open - 1);
    while (!Name.empty() && Name.back() == '.') Name.pop_back();
    if (Name.empty()) { Error = L"Tailscale gave an empty public name. Is MagicDNS turned on?"; return L""; }
    return L"https://" + std::wstring(Name.begin(), Name.end()) + L"/";
}