// ServerWindow.cpp
// The Server app window: starts on an admin password screen, then shows two status lines (Server, Funnel), Start and Stop buttons, an error box.
// The status lines refresh every second from IsNodeAlive and IsFunnelAlive (green = running, red = stopped).
// Start and Stop only call ServerRunner. This file never starts a process itself.
// Closing the window calls StopAll, then the kill-together job cleans up anything left.
#include "ServerWindow.h"
#include "../../ServerRunner.h"
#include "../../ServerAddress.h"
#include "AdminPasswordBox.h"

#ifndef SERVER_FOLDER
#error SERVER_FOLDER must be set by CMake (the folder that holds Server.js)
#endif

enum { IdStart = 1, IdStop = 2, IdTimer = 3 };
static HWND NodeLine = nullptr;
static HWND FunnelLine = nullptr;
static HWND ErrorBox = nullptr;
static HWND AddressBox = nullptr;
static HWND StartButton = nullptr;
static HWND StopButton = nullptr;

// RefreshLights: updates both status lines from the real helper state. Calls IsNodeAlive, IsFunnelAlive, SetWindowTextW.
static void RefreshLights() {
    SetWindowTextW(NodeLine, IsNodeAlive() ? L"Server (node): RUNNING" : L"Server (node): STOPPED");
    SetWindowTextW(FunnelLine, IsFunnelAlive() ? L"Funnel (public address): RUNNING" : L"Funnel (public address): STOPPED");
    InvalidateRect(NodeLine, nullptr, TRUE);
    InvalidateRect(FunnelLine, nullptr, TRUE);
}

// ShowAddresses: fills the address box with the local and public web addresses. Calls GetLocalAddress, GetPublicAddress, SetWindowTextW.
static void ShowAddresses() {
    std::wstring Error;
    std::wstring Public = GetPublicAddress(Error);
    std::wstring Text = L"Local: " + GetLocalAddress() + L"\r\nPublic: " + (Public.empty() ? L"(unknown) " + Error : Public);
    SetWindowTextW(AddressBox, Text.c_str());
}

// ShowServerScreen: shows or hides the two status lines, Start, Stop, address box and error box. Calls ShowWindow.
static void ShowServerScreen(bool Visible) {
    int Mode = Visible ? SW_SHOW : SW_HIDE;
    ShowWindow(NodeLine, Mode);
    ShowWindow(FunnelLine, Mode);
    ShowWindow(StartButton, Mode);
    ShowWindow(StopButton, Mode);
    ShowWindow(AddressBox, Mode);
    ShowWindow(ErrorBox, Mode);
}

// OnContinue: hides the password screen and shows the Server screen. Calls ShowPasswordScreen, ShowServerScreen.
static void OnContinue() {
    ShowPasswordScreen(false);
    ShowServerScreen(true);
}

// OnStart: starts node with the admin password and Funnel, shows the error in plain words if it fails. Calls GetAdminPassword, StartAll, SetWindowTextW, ShowAddresses, RefreshLights.
static void OnStart() {
    std::wstring Error;
    if (StartAll(SERVER_FOLDER, GetAdminPassword(), Error)) SetWindowTextW(ErrorBox, L"");
    else SetWindowTextW(ErrorBox, Error.c_str());
    ShowAddresses();
    RefreshLights();
}

// OnStop: stops node and Funnel and clears the error box. Calls StopAll, SetWindowTextW, RefreshLights.
static void OnStop() {
    StopAll();
    SetWindowTextW(ErrorBox, L"");
    RefreshLights();
}

// MakeControls: builds the Server screen controls and the password screen, then hides the Server screen. Calls CreateWindowExW, MakePasswordScreen, ShowServerScreen.
static void MakeControls(HWND Window) {
    NodeLine = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 16, 16, 340, 22, Window, nullptr, nullptr, nullptr);
    FunnelLine = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 16, 44, 340, 22, Window, nullptr, nullptr, nullptr);
    StartButton = CreateWindowExW(0, L"BUTTON", L"Start", WS_CHILD | WS_VISIBLE, 16, 80, 100, 32, Window, (HMENU)IdStart, nullptr, nullptr);
    StopButton = CreateWindowExW(0, L"BUTTON", L"Stop", WS_CHILD | WS_VISIBLE, 126, 80, 100, 32, Window, (HMENU)IdStop, nullptr, nullptr);
    ErrorBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        16, 196, 340, 60, Window, nullptr, nullptr, nullptr);
    AddressBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        16, 126, 340, 60, Window, nullptr, nullptr, nullptr);
    MakePasswordScreen(Window);
    ShowServerScreen(false);
}

// WindowProc: handles create, buttons, timer, status colors and close. Calls MakeControls, OnStart, OnStop, OnContinue, UpdateContinueButton, RefreshLights, StopAll.
static LRESULT CALLBACK WindowProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam) {
    switch (Message) {
    case WM_CREATE:
        MakeControls(Window);
        RefreshLights();
        ShowAddresses();
        SetTimer(Window, IdTimer, 1000, nullptr);
        return 0;
    case WM_TIMER:
        RefreshLights();
        return 0;
    case WM_COMMAND:
        if (LOWORD(WParam) == IdStart) OnStart();
        if (LOWORD(WParam) == IdStop) OnStop();
        if (LOWORD(WParam) == IdPasswordBox && HIWORD(WParam) == EN_CHANGE) UpdateContinueButton();
        if (LOWORD(WParam) == IdContinue) OnContinue();
        return 0;
    case WM_CTLCOLORSTATIC: {
        HWND Line = (HWND)LParam;
        if (Line == NodeLine || Line == FunnelLine) {
            bool Alive = (Line == NodeLine) ? IsNodeAlive() : IsFunnelAlive();
            SetTextColor((HDC)WParam, Alive ? RGB(0, 140, 0) : RGB(200, 0, 0));
            SetBkMode((HDC)WParam, TRANSPARENT);
            return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
        }
        break;
    }
    case WM_DESTROY:
        KillTimer(Window, IdTimer);
        StopAll();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(Window, Message, WParam, LParam);
}

// RunServerWindow: opens the window and runs it until closed. Calls RegisterClassW, CreateWindowExW, GetMessageW.
int RunServerWindow(HINSTANCE Instance, int ShowCommand) {
    WNDCLASSW Class = {};
    Class.lpfnWndProc = WindowProc;
    Class.hInstance = Instance;
    Class.lpszClassName = L"BiFrostServerWindow";
    Class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    Class.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    RegisterClassW(&Class);

    DWORD Style = WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX;
    HWND Window = CreateWindowExW(0, Class.lpszClassName, L"BiFrost Server", Style,
        CW_USEDEFAULT, CW_USEDEFAULT, 390, 340, nullptr, nullptr, Instance, nullptr);
    if (!Window) return 1;
    ShowWindow(Window, ShowCommand);

    MSG Message;
    while (GetMessageW(&Message, nullptr, 0, 0) > 0) {
        TranslateMessage(&Message);
        DispatchMessageW(&Message);
    }
    return static_cast<int>(Message.wParam);
}