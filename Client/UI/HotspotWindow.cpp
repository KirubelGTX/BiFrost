// HotspotWindow.cpp
// Win32 window for BiFrost. Shows hotspot status, and lets you see and edit name (SSID) and password.
// Buttons: Refresh, Turn On / Turn Off, Apply (saves name + password), Copy error. Update check runs by timer every 1 hour.
// If anything fails, shows the error in a read-only box plus a Copy button.
// Reads once at start and again on every Refresh, toggle or Apply.
// Also starts the background pinger and shows its latest result in a box at the bottom.
#include "../HotspotCheck.h"
#include "../HotspotState.h"
#include "../HotspotConfig.h"
#include "../HotspotToggle.h"
#include "../HotspotApply.h"
#include "../ClientPingLoop.h"
#include "../BackgroundNotice.h"
#include "../StartupCheck.h"
#include <windows.h>
#include <string>

using winrt::Windows::Networking::Connectivity::ConnectionProfile;

namespace {
    const int IdRefresh = 1;
    const int IdCopy = 2;
    const int IdToggle = 3;
    const int IdApply = 4;
    const int IdPingTimer = 5;
    const int IdUpdateTimer = 7;
    const UINT UpdateEveryMs = 10 * 60 * 1000;

    HWND StateLabel = nullptr;
    HWND SsidCaption = nullptr;
    HWND PasswordCaption = nullptr;
    HWND SsidEdit = nullptr;
    HWND PasswordEdit = nullptr;
    HWND ErrorBox = nullptr;
    HWND RefreshButton = nullptr;
    HWND ToggleButton = nullptr;
    HWND ApplyButton = nullptr;
    HWND CopyButton = nullptr;
    HWND PingBox = nullptr;
    std::wstring UpdateText = L"Not checked yet";
    std::string CurrentError;

    // Utf8ToWide: turns a UTF-8 string into a wide string
    std::wstring Utf8ToWide(const std::string& Text) {
        if (Text.empty()) return L"";
        int Size = MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), -1, nullptr, 0);
        std::wstring Result(Size, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), -1, &Result[0], Size);
        Result.resize(Size - 1);
        return Result;
    }

    // ReadEdit: returns the text typed in an edit box
    std::wstring ReadEdit(HWND Edit) {
        int Length = GetWindowTextLengthW(Edit);
        std::wstring Text(Length + 1, L'\0');
        GetWindowTextW(Edit, &Text[0], Length + 1);
        Text.resize(Length);
        return Text;
    }

    // ShowError: remembers the error, fills the error box, shows it and the Copy button
    void ShowError(const std::string& ErrorText) {
        CurrentError = ErrorText;
        SetWindowTextW(ErrorBox, Utf8ToWide(ErrorText).c_str());
        ShowWindow(ErrorBox, SW_SHOW);
        ShowWindow(CopyButton, SW_SHOW);
    }

    // HideError: clears the error and hides the error box and the Copy button
    void HideError() {
        CurrentError.clear();
        ShowWindow(ErrorBox, SW_HIDE);
        ShowWindow(CopyButton, SW_HIDE);
    }

    // RefreshState: runs check, state read, name/password read, updates label, toggle button, Apply button, error box, and the edit boxes if FillEdits; calls ShowError, HideError
    void RefreshState(bool FillEdits) {
        ConnectionProfile Profile{ nullptr };
        std::string StateText;
        std::string Ssid;
        std::string Password;
        std::string ErrorText;
        bool Allowed = CheckHotspotAllowed(Profile, ErrorText);
        bool StateOk = Allowed && ReadHotspotState(Profile, StateText, ErrorText);
        bool ConfigOk = StateOk && ReadHotspotConfig(Profile, Ssid, Password, ErrorText);

        std::string StateLine = StateOk ? "Hotspot: " + StateText : "Hotspot: unknown";
        SetWindowTextW(StateLabel, Utf8ToWide(StateLine).c_str());
        if (FillEdits) {
            SetWindowTextW(SsidEdit, Utf8ToWide(ConfigOk ? Ssid : "").c_str());
            SetWindowTextW(PasswordEdit, Utf8ToWide(ConfigOk ? Password : "").c_str());
        }

        bool CanToggle = StateOk && (StateText == "On" || StateText == "Off");
        SetWindowTextW(ToggleButton, StateText == "On" ? L"Turn Off" : L"Turn On");
        EnableWindow(ToggleButton, CanToggle ? TRUE : FALSE);
        EnableWindow(SsidEdit, ConfigOk ? TRUE : FALSE);
        EnableWindow(PasswordEdit, ConfigOk ? TRUE : FALSE);
        EnableWindow(ApplyButton, ConfigOk ? TRUE : FALSE);

        if (ConfigOk) HideError();
        else ShowError(ErrorText);
    }

    // ToggleState: flips the hotspot, refreshes the window, then shows the toggle error if there was one; calls CheckHotspotAllowed, ToggleHotspot, RefreshState, ShowError
    void ToggleState() {
        ConnectionProfile Profile{ nullptr };
        std::string ErrorText;
        bool Ok = CheckHotspotAllowed(Profile, ErrorText) && ToggleHotspot(Profile, ErrorText);
        RefreshState(true);
        if (!Ok) ShowError(ErrorText);
    }

    // ApplyConfig: sends the typed name and password to Windows, on success reloads the boxes, on failure keeps the typed text and shows the error; calls CheckHotspotAllowed, ApplyHotspotConfig, RefreshState, ShowError
    void ApplyConfig() {
        ConnectionProfile Profile{ nullptr };
        std::string ErrorText;
        std::wstring Ssid = ReadEdit(SsidEdit);
        std::wstring Password = ReadEdit(PasswordEdit);
        bool Ok = CheckHotspotAllowed(Profile, ErrorText) && ApplyHotspotConfig(Profile, Ssid, Password, ErrorText);
        RefreshState(Ok);
        if (!Ok) ShowError(ErrorText);
    }

    // CopyError: puts the current error text on the clipboard
    void CopyError(HWND Window) {
        std::wstring Wide = Utf8ToWide(CurrentError);
        size_t Bytes = (Wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL Memory = GlobalAlloc(GMEM_MOVEABLE, Bytes);
        if (!Memory) return;
        memcpy(GlobalLock(Memory), Wide.c_str(), Bytes);
        GlobalUnlock(Memory);
        if (OpenClipboard(Window)) {
            EmptyClipboard();
            if (!SetClipboardData(CF_UNICODETEXT, Memory)) GlobalFree(Memory);
            CloseClipboard();
        } else {
            GlobalFree(Memory);
        }
    }

    // CheckUpdate: launches au.exe (one folder up) with this folder, only if the server is alive and no au runs; calls IsServerAlive, OpenMutexW, GetModuleFileNameW, CreateProcessW
    void CheckUpdate() {
        if (!IsServerAlive()) { UpdateText = L"Server not reachable"; return; }
        HANDLE Running = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\BiFrostAutoUpdate");
        if (Running) { CloseHandle(Running); UpdateText = L"Already running"; return; }
        wchar_t Path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, Path, MAX_PATH);
        std::wstring Root = Path;
        Root = Root.substr(0, Root.find_last_of(L'\\'));
        std::wstring Parent = Root.substr(0, Root.find_last_of(L'\\'));
        std::wstring Au = Parent + L"\\au.exe";
        std::wstring Command = L"\"" + Au + L"\" \"" + Root + L"\"";
        STARTUPINFOW Startup = {};
        Startup.cb = sizeof(Startup);
        PROCESS_INFORMATION Info = {};
        if (!CreateProcessW(Au.c_str(), &Command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, Parent.c_str(), &Startup, &Info)) {
            UpdateText = L"Cannot start " + Au;
            return;
        }
        CloseHandle(Info.hThread);
        CloseHandle(Info.hProcess);
        UpdateText = L"au.exe started";
    }

    // CreateControls: makes the labels, edit boxes, error box and buttons, sets the font
    void CreateControls(HWND Window) {
        HINSTANCE Instance = GetModuleHandleW(nullptr);
        StateLabel = CreateWindowExW(0, L"STATIC", L"Hotspot: ...", WS_CHILD | WS_VISIBLE,
            20, 20, 320, 24, Window, nullptr, Instance, nullptr);
        SsidCaption = CreateWindowExW(0, L"STATIC", L"Name:", WS_CHILD | WS_VISIBLE,
            20, 54, 70, 22, Window, nullptr, Instance, nullptr);
        SsidEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            95, 50, 245, 24, Window, nullptr, Instance, nullptr);
        PasswordCaption = CreateWindowExW(0, L"STATIC", L"Password:", WS_CHILD | WS_VISIBLE,
            20, 88, 70, 22, Window, nullptr, Instance, nullptr);
        PasswordEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
            95, 84, 245, 24, Window, nullptr, Instance, nullptr);
        ErrorBox = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
            20, 120, 320, 60, Window, nullptr, Instance, nullptr);
        RefreshButton = CreateWindowExW(0, L"BUTTON", L"Refresh", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            20, 195, 100, 30, Window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdRefresh)), Instance, nullptr);
        ToggleButton = CreateWindowExW(0, L"BUTTON", L"Turn On", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            130, 195, 100, 30, Window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdToggle)), Instance, nullptr);
        ApplyButton = CreateWindowExW(0, L"BUTTON", L"Apply", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            240, 195, 100, 30, Window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdApply)), Instance, nullptr);
        CopyButton = CreateWindowExW(0, L"BUTTON", L"Copy error", WS_CHILD | BS_PUSHBUTTON,
            20, 232, 100, 30, Window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdCopy)), Instance, nullptr);
        PingBox = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
            20, 272, 320, 60, Window, nullptr, Instance, nullptr);
        HGDIOBJ Font = GetStockObject(DEFAULT_GUI_FONT);
        HWND Controls[] = { StateLabel, SsidCaption, SsidEdit, PasswordCaption, PasswordEdit, ErrorBox, RefreshButton, ToggleButton, ApplyButton, CopyButton, PingBox };
        for (HWND Control : Controls) SendMessageW(Control, WM_SETFONT, reinterpret_cast<WPARAM>(Font), TRUE);
    }

    // ShowPingStatus: copies the latest ping result into the ping box only if it changed; calls GetPingStatus, ReadEdit, SetWindowTextW
    void ShowPingStatus() {
        std::wstring Latest = L"Update: " + UpdateText + L" | " + GetPingStatus();
        if (ReadEdit(PingBox) != Latest) SetWindowTextW(PingBox, Latest.c_str());
    }

    // WindowProc: handles create (first read, starts the pinger), timer, button clicks and close (X hides to background); calls StartPingLoop, ShowPingStatus, CheckUpdate, HideToBackground, StopPingLoop
    LRESULT CALLBACK WindowProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) {
        switch (Message) {
            case WM_CREATE:
                CreateControls(Window);
                StartPingLoop();
                SetTimer(Window, IdPingTimer, 1000, nullptr);
                SetTimer(Window, IdUpdateTimer, UpdateEveryMs, nullptr);
                if (StartedFromBoot) BootMode(Window);
                ShowPingStatus();
                RefreshState(true);
                return 0;
            case WM_COMMAND:
                if (LOWORD(WParam) == IdRefresh) RefreshState(true);
                if (LOWORD(WParam) == IdToggle) ToggleState();
                if (LOWORD(WParam) == IdApply) ApplyConfig();
                if (LOWORD(WParam) == IdCopy) CopyError(Window);
                return 0;
            case WM_TIMER:
                if (WParam == IdPingTimer) ShowPingStatus();
                if (WParam == IdUpdateTimer) CheckUpdate();
                return 0;
            case WM_CLOSE:
                HideToBackground(Window);
                return 0;
            case WM_DESTROY:
                KillTimer(Window, IdPingTimer);
                KillTimer(Window, IdUpdateTimer);
                StopPingLoop();
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(Window, Message, WParam, LParam);
    }
}

// RunHotspotWindow: registers the window class, shows the window, runs the message loop
int RunHotspotWindow(HINSTANCE Instance, int ShowCommand) {
    WNDCLASSW Class = {};
    Class.lpfnWndProc = WindowProc;
    Class.hInstance = Instance;
    Class.lpszClassName = L"BiFrostWindow";
    Class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    Class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&Class);

    DWORD Style = WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX;
    HWND Window = CreateWindowExW(0, Class.lpszClassName, L"BiFrost", Style,
        CW_USEDEFAULT, CW_USEDEFAULT, 380, 400, nullptr, nullptr, Instance, nullptr);
    if (!Window) return 1;
    ShowWindow(Window, ShowCommand);

    MSG Message;
    while (GetMessageW(&Message, nullptr, 0, 0) > 0) {
        TranslateMessage(&Message);
        DispatchMessageW(&Message);
    }
    return static_cast<int>(Message.wParam);
}