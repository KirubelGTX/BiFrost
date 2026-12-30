// ZbfLink.cpp
// Kills any stray Zbf.exe, launches a fresh one with this process's own PID, then watches it forever.
// If the watched Zbf dies, repeats: kill any stray, launch fresh, watch again.
// Needs tlhelp32 (process snapshot, part of kernel32) to find Zbf.exe by name.
#include "ZbfLink.h"
#include <windows.h>
#include <tlhelp32.h>
#include <string>

namespace {
    // GetOwnFolder: returns the folder this exe sits in, with a trailing backslash
    std::wstring GetOwnFolder() {
        wchar_t Path[MAX_PATH];
        DWORD Length = GetModuleFileNameW(nullptr, Path, MAX_PATH);
        std::wstring Full(Path, Length);
        size_t Slash = Full.find_last_of(L'\\');
        return Full.substr(0, Slash + 1);
    }

    // KillStrayZbf: finds any running Zbf.exe by name and terminates it; calls CreateToolhelp32Snapshot, Process32FirstW, Process32NextW, TerminateProcess
    void KillStrayZbf() {
        HANDLE Snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (Snapshot == INVALID_HANDLE_VALUE) return;
        PROCESSENTRY32W Entry = { sizeof(Entry) };
        if (Process32FirstW(Snapshot, &Entry)) {
            do {
                if (_wcsicmp(Entry.szExeFile, L"Zbf.exe") == 0) {
                    HANDLE Proc = OpenProcess(PROCESS_TERMINATE, FALSE, Entry.th32ProcessID);
                    if (Proc) { TerminateProcess(Proc, 0); CloseHandle(Proc); }
                }
            } while (Process32NextW(Snapshot, &Entry));
        }
        CloseHandle(Snapshot);
    }

    // LaunchFreshZbf: starts Zbf.exe next to this exe, passing this process's own PID, returns its handle or nullptr; calls GetOwnFolder, CreateProcessW
    HANDLE LaunchFreshZbf() {
        std::wstring Writable = L"\"" + GetOwnFolder() + L"Zbf.exe\" " + std::to_wstring(GetCurrentProcessId());
        STARTUPINFOW StartInfo = { sizeof(StartInfo) };
        PROCESS_INFORMATION ProcInfo = {};
        if (!CreateProcessW(nullptr, &Writable[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &StartInfo, &ProcInfo)) return nullptr;
        CloseHandle(ProcInfo.hThread);
        return ProcInfo.hProcess;
    }

    // WatchLoop: launches Zbf, waits for it to die, kills any stray, launches fresh, repeats forever; calls LaunchFreshZbf, WaitForSingleObject, KillStrayZbf
    DWORD WINAPI WatchLoop(LPVOID) {
        HANDLE Handle = LaunchFreshZbf();
        while (true) {
            if (Handle) {
                WaitForSingleObject(Handle, INFINITE);
                CloseHandle(Handle);
            }
            KillStrayZbf();
            Handle = LaunchFreshZbf();
            if (!Handle) Sleep(2000);
        }
    }
}

// LaunchZbfGuard: kills any stray Zbf.exe, then starts the forever-watch thread which launches a fresh one; calls KillStrayZbf, CreateThread
void LaunchZbfGuard() {
    KillStrayZbf();
    CreateThread(nullptr, 0, WatchLoop, nullptr, 0, nullptr);
}