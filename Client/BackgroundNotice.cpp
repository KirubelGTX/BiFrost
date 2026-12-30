// BackgroundNotice.cpp
// Hides the window, shows the "running in background" tray balloon, then removes the tray icon after 6 seconds.
// Uses its own timer on the window, so the window file only calls HideToBackground.
// Needs shell32 (Windows-owned).
#include "BackgroundNotice.h"
#include <shellapi.h>
#include <cwchar>

namespace {
    const UINT_PTR IdNoticeTimer = 6;
    const UINT NoticeMs = 500;
    const UINT NoticeIconId = 1;
    const UINT_PTR IdBootHideTimer = 7;
    const UINT BootHideMs = 500;

    // RemoveNoticeIcon: timer callback that stops the timer and deletes the tray icon; calls KillTimer, Shell_NotifyIconW
    void CALLBACK RemoveNoticeIcon(HWND Window, UINT, UINT_PTR TimerId, DWORD) {
        KillTimer(Window, TimerId);
        NOTIFYICONDATAW Data = {};
        Data.cbSize = sizeof(Data);
        Data.hWnd = Window;
        Data.uID = NoticeIconId;
        Shell_NotifyIconW(NIM_DELETE, &Data);
    }

    // BootHideFired: timer callback that stops the timer and calls HideToBackground; calls KillTimer, HideToBackground
    void CALLBACK BootHideFired(HWND Window, UINT, UINT_PTR TimerId, DWORD) {
        KillTimer(Window, TimerId);
        HideToBackground(Window);
    }
}

// HideToBackground: hides the window, adds the tray icon with the balloon text, starts the 6 s removal timer; calls ShowWindow, Shell_NotifyIconW, SetTimer
void HideToBackground(HWND Window) {
    ShowWindow(Window, SW_HIDE);
    NOTIFYICONDATAW Data = {};
    Data.cbSize = sizeof(Data);
    Data.hWnd = Window;
    Data.uID = NoticeIconId;
    Data.uFlags = NIF_ICON | NIF_TIP | NIF_INFO;
    Data.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wcscpy_s(Data.szTip, L"BiFrost");
    wcscpy_s(Data.szInfoTitle, L"BiFrost");
    wcscpy_s(Data.szInfo, L"MC");
    Data.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_ADD, &Data);
    SetTimer(Window, IdNoticeTimer, NoticeMs, RemoveNoticeIcon);
}

// BootMode: starts a 25s one-shot timer that hides the window and shows the notice; calls SetTimer
void BootMode(HWND Window) {
    SetTimer(Window, IdBootHideTimer, BootHideMs, BootHideFired);
}