// BackgroundNotice.h
// Hides the BiFrost window and shows a tray balloon saying it keeps running in background.
// The tray icon removes itself after 6 seconds.
#pragma once
#include <windows.h>

void HideToBackground(HWND Window);
void BootMode(HWND Window);