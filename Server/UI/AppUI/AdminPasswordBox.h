// AdminPasswordBox.h
// The admin password screen of the Server app: label, dotted box, hint, Continue button.
// Continue stays blocked until the password has at least 4 characters.
// ServerWindow.cpp builds it, shows or hides it, and reads the typed password from here.
#pragma once
#include <windows.h>
#include <string>

enum { IdPasswordBox = 10, IdContinue = 11 };

// MakePasswordScreen: builds the label, password box, hint and Continue button. Calls CreateWindowExW.
void MakePasswordScreen(HWND Window);

// ShowPasswordScreen: shows or hides the whole password screen. Calls ShowWindow.
void ShowPasswordScreen(bool Visible);

// UpdateContinueButton: enables Continue only when the box holds 4 or more characters. Calls GetWindowTextLengthW, EnableWindow.
void UpdateContinueButton();

// GetAdminPassword: returns the password typed in the box. Calls GetWindowTextLengthW, GetWindowTextW.
std::wstring GetAdminPassword();