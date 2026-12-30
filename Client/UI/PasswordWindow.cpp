// PasswordWindow.cpp
// Kitchen for PasswordWindow.h: the password popup (message, dotted box, OK, Cancel, Show/Hide).
// Enter = OK, Esc = Cancel. Closing the popup counts as Cancel.
// One popup at a time, so its few shared values are plain file-level variables.
#include "PasswordWindow.h"

enum { IdPasswordText = 3, IdShowButton = 4 };
static bool Finished = false;
static bool Accepted = false;
static std::wstring* Result = nullptr;
static HWND BoxHandle = nullptr;
static HWND ShowHandle = nullptr;
static WPARAM HiddenChar = 0;
static bool IsShown = false;

// PasswordProc: handles OK, Cancel, Show/Hide and close of the popup. Calls GetWindowTextLengthW, GetWindowTextW, SendMessageW, SetWindowTextW, DestroyWindow, DefWindowProcW.
static LRESULT CALLBACK PasswordProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) {
    bool IsOk = Message == WM_COMMAND && LOWORD(WParam) == IDOK;
    bool IsCancel = Message == WM_CLOSE || (Message == WM_COMMAND && LOWORD(WParam) == IDCANCEL);
    if (IsOk) {
        int Length = GetWindowTextLengthW(BoxHandle);
        std::wstring Text(Length + 1, L'\0');
        GetWindowTextW(BoxHandle, &Text[0], Length + 1);
        Text.resize(Length);
        *Result = Text;
        Accepted = true;
    }
    if (Message == WM_COMMAND && LOWORD(WParam) == IdShowButton) {
        IsShown = !IsShown;
        SendMessageW(BoxHandle, EM_SETPASSWORDCHAR, IsShown ? 0 : HiddenChar, 0);
        SetWindowTextW(ShowHandle, IsShown ? L"Hide" : L"Show");
        InvalidateRect(BoxHandle, nullptr, TRUE);
        SetFocus(BoxHandle);
        return 0;
    }
    if (IsOk || IsCancel) {
        Finished = true;
        DestroyWindow(Window);
        return 0;
    }
    return DefWindowProcW(Window, Message, WParam, LParam);
}

// AskPassword: shows the popup and waits, true when OK was pressed (Password filled). Calls RegisterClassW, CreateWindowExW, MsgWaitForMultipleObjects, IsDialogMessageW.
bool AskPassword(const std::wstring& Message, std::wstring& Password, HANDLE StopEvent) {
    HINSTANCE Instance = GetModuleHandleW(nullptr);
    WNDCLASSW Class = {};
    Class.lpfnWndProc = PasswordProc;
    Class.hInstance = Instance;
    Class.lpszClassName = L"BiFrostPassword";
    Class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    Class.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    RegisterClassW(&Class);

    Result = &Password;
    Finished = false;
    Accepted = false;
    HWND Window = CreateWindowExW(WS_EX_TOPMOST, L"BiFrostPassword", L"BiFrost password", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 380, 200, nullptr, nullptr, Instance, nullptr);
    if (!Window) return false;
    CreateWindowExW(0, L"STATIC", Message.c_str(), WS_CHILD | WS_VISIBLE, 16, 12, 330, 44, Window, nullptr, Instance, nullptr);
    BoxHandle = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
        16, 62, 330, 26, Window, reinterpret_cast<HMENU>(IdPasswordText), Instance, nullptr);
    CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 16, 102, 100, 30, Window, reinterpret_cast<HMENU>(IDOK), Instance, nullptr);
    CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 126, 102, 100, 30, Window, reinterpret_cast<HMENU>(IDCANCEL), Instance, nullptr);
    ShowHandle = CreateWindowExW(0, L"BUTTON", L"Show", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 236, 102, 100, 30, Window, reinterpret_cast<HMENU>(IdShowButton), Instance, nullptr);
    HiddenChar = SendMessageW(BoxHandle, EM_GETPASSWORDCHAR, 0, 0);
    IsShown = false;
    SetForegroundWindow(Window);
    SetFocus(BoxHandle);

    while (!Finished) {
        DWORD Woke = MsgWaitForMultipleObjects(1, &StopEvent, FALSE, INFINITE, QS_ALLINPUT);
        if (Woke == WAIT_OBJECT_0) { DestroyWindow(Window); break; }
        MSG Msg;
        while (PeekMessageW(&Msg, nullptr, 0, 0, PM_REMOVE)) {
            if (!IsDialogMessageW(Window, &Msg)) {
                TranslateMessage(&Msg);
                DispatchMessageW(&Msg);
            }
        }
    }
    return Accepted;
}