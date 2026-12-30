// StartupCheck.cpp
// Checks HKCU Run for a BiFrost entry pointing at this exe, (re)writes it if missing or wrong.
// Checks HKCU StartupApproved\Run, (re)writes it to "enabled" if missing or set to disabled.
// Uses only Windows-owned registry calls (advapi32), no admin needed, HKCU only.
#include "StartupCheck.h"
#include <windows.h>
#include <string>

namespace {
    const wchar_t* RunKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    const wchar_t* ApprovedKeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
    const wchar_t* ValueName = L"BiFrost";
    const BYTE EnabledBytes[12] = { 0x02, 0,0,0,0,0,0,0,0,0,0,0 };
}

bool StartedFromBoot = false;

namespace {

    // GetExePath: returns this exe's own full path
    std::wstring GetExePath() {
        wchar_t Path[MAX_PATH];
        DWORD Length = GetModuleFileNameW(nullptr, Path, MAX_PATH);
        return std::wstring(Path, Length);
    }

    // FixRunKey: writes the exe path into HKCU Run if missing or different; calls RegOpenKeyExW, RegQueryValueExW, RegSetValueExW
    void FixRunKey(const std::wstring& ExePath) {
        HKEY Key;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, RunKeyPath, 0, KEY_READ | KEY_WRITE, &Key) != ERROR_SUCCESS) return;
        wchar_t Existing[MAX_PATH] = {};
        DWORD Size = sizeof(Existing);
        DWORD Type;
        LONG Result = RegQueryValueExW(Key, ValueName, nullptr, &Type, reinterpret_cast<BYTE*>(Existing), &Size);
        std::wstring Wanted = L"\"" + ExePath + L"\" --boot";
        bool NeedsWrite = (Result != ERROR_SUCCESS) || (Wanted != Existing);
        if (NeedsWrite) {
            RegSetValueExW(Key, ValueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(Wanted.c_str()),
                static_cast<DWORD>((Wanted.size() + 1) * sizeof(wchar_t)));
        }
        RegCloseKey(Key);
    }

    // FixApprovedKey: writes the 12-byte enabled value if missing or currently disabled; calls RegOpenKeyExW, RegQueryValueExW, RegSetValueExW
    void FixApprovedKey() {
        HKEY Key;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, ApprovedKeyPath, 0, KEY_READ | KEY_WRITE, &Key) != ERROR_SUCCESS) return;
        BYTE Existing[12] = {};
        DWORD Size = sizeof(Existing);
        DWORD Type;
        LONG Result = RegQueryValueExW(Key, ValueName, nullptr, &Type, Existing, &Size);
        bool Disabled = (Result != ERROR_SUCCESS) || Size < 1 || Existing[0] != 0x02;
        if (Disabled) {
            RegSetValueExW(Key, ValueName, 0, REG_BINARY, EnabledBytes, sizeof(EnabledBytes));
        }
        RegCloseKey(Key);
    }
}

// EnsureStartup: fixes the Run key and the StartupApproved flag so BiFrost always starts on boot; calls GetExePath, FixRunKey, FixApprovedKey
void EnsureStartup() {
    std::wstring ExePath = GetExePath();
    FixRunKey(ExePath);
    FixApprovedKey();
}