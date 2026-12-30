// UpdateWake.cpp
// Kitchen for UpdateWake.h: launches au.exe hidden, same way the Check update button does.
// The "Local\BiFrostAutoUpdate" mutex is held by a running au.exe, so seeing it means skip.
#include "UpdateWake.h"
#include <windows.h>
#include <string>

// WakeUpdater: starts au.exe with this exe's folder as its root unless it already runs. Calls OpenMutexW, GetModuleFileNameW, CreateProcessW.
void WakeUpdater() {
    HANDLE Running = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\BiFrostAutoUpdate");
    if (Running) { CloseHandle(Running); return; }
    wchar_t Path[MAX_PATH] = {};
    DWORD Got = GetModuleFileNameW(nullptr, Path, MAX_PATH);
    if (Got == 0 || Got >= MAX_PATH) return;
    std::wstring Root(Path, Got);
    Root = Root.substr(0, Root.find_last_of(L'\\'));
    std::wstring Parent = Root.substr(0, Root.find_last_of(L'\\'));
    std::wstring Au = Parent + L"\\au.exe";
    std::wstring Command = L"\"" + Au + L"\" \"" + Root + L"\"";
    STARTUPINFOW Startup = {};
    Startup.cb = sizeof(Startup);
    PROCESS_INFORMATION Info = {};
    if (!CreateProcessW(Au.c_str(), &Command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, Parent.c_str(), &Startup, &Info)) return;
    CloseHandle(Info.hThread);
    CloseHandle(Info.hProcess);
}