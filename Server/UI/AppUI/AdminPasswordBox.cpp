// AdminPasswordBox.cpp
// Kitchen for AdminPasswordBox.h: the admin password screen of the Server app.
// The box shows dots, not letters. Continue is blocked until 4 or more characters are typed.
// This file only builds and reads the screen, it never starts or stops anything.
#include "AdminPasswordBox.h"

static const int MinLength = 4;
static HWND Label = nullptr;
static HWND Box = nullptr;
static HWND Hint = nullptr;
static HWND ContinueButton = nullptr;

// MakePasswordScreen: builds the label, password box, hint and Continue button. Calls CreateWindowExW.
void MakePasswordScreen(HWND Window) {
    Label = CreateWindowExW(0, L"STATIC", L"Admin password", WS_CHILD | WS_VISIBLE, 16, 16, 340, 22, Window, nullptr, nullptr, nullptr);
    Box = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 16, 44, 340, 26, Window, (HMENU)IdPasswordBox, nullptr, nullptr);
    Hint = CreateWindowExW(0, L"STATIC", L"At least 4 characters", WS_CHILD | WS_VISIBLE, 16, 76, 340, 22, Window, nullptr, nullptr, nullptr);
    ContinueButton = CreateWindowExW(0, L"BUTTON", L"Continue", WS_CHILD | WS_VISIBLE | WS_DISABLED, 16, 110, 100, 32, Window, (HMENU)IdContinue, nullptr, nullptr);
}

// ShowPasswordScreen: shows or hides the whole password screen. Calls ShowWindow.
void ShowPasswordScreen(bool Visible) {
    int Mode = Visible ? SW_SHOW : SW_HIDE;
    ShowWindow(Label, Mode);
    ShowWindow(Box, Mode);
    ShowWindow(Hint, Mode);
    ShowWindow(ContinueButton, Mode);
}

// UpdateContinueButton: enables Continue only when the box holds 4 or more characters. Calls GetWindowTextLengthW, EnableWindow.
void UpdateContinueButton() {
    EnableWindow(ContinueButton, GetWindowTextLengthW(Box) >= MinLength);
}

// GetAdminPassword: returns the password typed in the box. Calls GetWindowTextLengthW, GetWindowTextW.
std::wstring GetAdminPassword() {
    int Length = GetWindowTextLengthW(Box);
    std::wstring Text(Length + 1, L'\0');
    GetWindowTextW(Box, &Text[0], Length + 1);
    Text.resize(Length);
    return Text;
}