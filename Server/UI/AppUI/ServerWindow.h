// ServerWindow.h
// The window of the Server app: two lights (Server, Funnel), Start and Stop buttons.
// Main.cpp calls RunServerWindow once and the window lives until the user closes it.
// Closing the window stops everything, so nothing is left running behind.
#pragma once
#include <windows.h>

// RunServerWindow: opens the window and runs it until closed. Calls RegisterClassW, CreateWindowExW, GetMessageW.
int RunServerWindow(HINSTANCE Instance, int ShowCommand);