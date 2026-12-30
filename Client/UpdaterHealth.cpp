// UpdaterHealth.cpp
// Kitchen for UpdaterHealth.h: finds au.exe one folder above the exe's folder, runs it with --hc and judges the answer.
// absence = au.exe not there. healthy = it prints "updater healthy v...". restricted = blocked, silent or no answer in 3 s.
#include "UpdaterHealth.h"
#include "DeviceIdentity.h"
#include <windows.h>

static const int CheckEvery = 10;
static const DWORD WaitMs = 3000;

// AuPath: full path of au.exe one folder above the exe's folder, empty text on failure. Calls GetModuleFileNameW.
static std::wstring AuPath() {
    wchar_t ExePath[MAX_PATH] = {};
    DWORD Got = GetModuleFileNameW(nullptr, ExePath, MAX_PATH);
    if (Got == 0 || Got >= MAX_PATH) return L"";
    std::wstring Path(ExePath);
    size_t Last = Path.find_last_of(L'\\');
    if (Last == std::wstring::npos || Last == 0) return L"";
    size_t Prev = Path.find_last_of(L'\\', Last - 1);
    if (Prev == std::wstring::npos) return L"";
    return Path.substr(0, Prev) + L"\\au.exe";
}

// RunHc: runs au.exe --hc hidden, waits 3 s, returns what it printed, empty text when blocked or silent. Calls CreatePipe, CreateProcessW, WaitForSingleObject, ReadFile.
static std::string RunHc(const std::wstring& Au) {
    SECURITY_ATTRIBUTES Security = { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
    HANDLE ReadEnd = nullptr;
    HANDLE WriteEnd = nullptr;
    if (!CreatePipe(&ReadEnd, &WriteEnd, &Security, 0)) return "";
    SetHandleInformation(ReadEnd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    Startup.dwFlags = STARTF_USESTDHANDLES;
    Startup.hStdOutput = WriteEnd;
    Startup.hStdError = WriteEnd;
    std::wstring Command = L"\"" + Au + L"\" --hc";
    PROCESS_INFORMATION Info = {};
    BOOL Made = CreateProcessW(nullptr, &Command[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &Startup, &Info);
    CloseHandle(WriteEnd);
    if (!Made) { CloseHandle(ReadEnd); return ""; }
    bool TimedOut = WaitForSingleObject(Info.hProcess, WaitMs) != WAIT_OBJECT_0;
    if (TimedOut) TerminateProcess(Info.hProcess, 1);
    char Buffer[256] = {};
    DWORD Got = 0;
    if (!TimedOut) ReadFile(ReadEnd, Buffer, sizeof(Buffer) - 1, &Got, nullptr);
    CloseHandle(ReadEnd);
    CloseHandle(Info.hThread);
    CloseHandle(Info.hProcess);
    return std::string(Buffer, Got);
}

// CheckUpdater: looks at au.exe right now and returns absence, healthy or restricted. Calls AuPath, GetFileAttributesW, RunHc.
static std::string CheckUpdater() {
    std::wstring Au = AuPath();
    if (Au.empty() || GetFileAttributesW(Au.c_str()) == INVALID_FILE_ATTRIBUTES) return "absence";
    std::string Printed = RunHc(Au);
    return Printed.rfind("updater healthy v", 0) == 0 ? "healthy" : "restricted";
}

// UpdaterWord: returns the word from the file, checks au.exe first when the file has no word or on every 10th call. Calls ReadUpdaterStatus, CheckUpdater, SaveUpdaterStatus.
std::string UpdaterWord() {
    static int Calls = 0;
    std::string Word = ReadUpdaterStatus();
    bool Known = Word == "healthy" || Word == "restricted" || Word == "absence";
    if (!Known || Calls % CheckEvery == 0) {
        Word = CheckUpdater();
        SaveUpdaterStatus(Word);
    }
    Calls++;
    return Word;
}