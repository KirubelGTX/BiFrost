// Zbf.cpp
// Zeus BiFrost: watches BiFrostClient.exe's PID (given as argv[1]), relaunches it with --boot if it dies.
// Then watches the new BiFrostClient's PID and loops, forever. No window, no console.
// Needs CommandLineToArgvW (shell32) to read its own argument.
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cstdlib>

namespace {
    // GetOwnFolder: returns the folder this exe sits in, with a trailing backslash
    std::wstring GetOwnFolder() {
        wchar_t Path[MAX_PATH];
        DWORD Length = GetModuleFileNameW(nullptr, Path, MAX_PATH);
        std::wstring Full(Path, Length);
        size_t Slash = Full.find_last_of(L'\\');
        return Full.substr(0, Slash + 1);
    }

    // RelaunchClient: starts BiFrostClient.exe --boot next to this exe, returns its new PID or 0; calls GetOwnFolder, CreateProcessW
    DWORD RelaunchClient() {
        std::wstring Writable = L"\"" + GetOwnFolder() + L"BiFrostClient.exe\" --boot";
        STARTUPINFOW StartInfo = { sizeof(StartInfo) };
        PROCESS_INFORMATION ProcInfo = {};
        if (!CreateProcessW(nullptr, &Writable[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &StartInfo, &ProcInfo)) return 0;
        CloseHandle(ProcInfo.hThread);
        CloseHandle(ProcInfo.hProcess);
        return ProcInfo.dwProcessId;
    }

    // WatchAndLoop: waits for the given PID to die, relaunches BiFrostClient, repeats forever; calls OpenProcess, WaitForSingleObject, RelaunchClient
    void WatchAndLoop(DWORD Pid) {
        while (true) {
            HANDLE Handle = OpenProcess(SYNCHRONIZE, FALSE, Pid);
            if (Handle) {
                WaitForSingleObject(Handle, INFINITE);
                CloseHandle(Handle);
            }
            Pid = RelaunchClient();
            if (Pid == 0) Sleep(2000);
        }
    }
}

// wWinMain: reads the starting PID from argv[1], starts the watch loop; calls CommandLineToArgvW, WatchAndLoop
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int ArgCount = 0;
    LPWSTR* Args = CommandLineToArgvW(GetCommandLineW(), &ArgCount);
    DWORD StartPid = (ArgCount > 1) ? static_cast<DWORD>(_wtoi(Args[1])) : 0;
    if (Args) LocalFree(Args);
    WatchAndLoop(StartPid);
    return 0;
}