// PasswordWindow.h
// A small popup that asks for a password: a message, a dotted box, OK, Cancel and a Show/Hide button.
// It runs on the calling thread with its own message loop and closes at once when the stop event fires.
// It only returns what was typed, it never saves or sends anything.
#pragma once
#include <windows.h>
#include <string>

// AskPassword: shows the popup and waits, true when OK was pressed (Password filled). Calls RegisterClassW, CreateWindowExW, MsgWaitForMultipleObjects.
bool AskPassword(const std::wstring& Message, std::wstring& Password, HANDLE StopEvent);