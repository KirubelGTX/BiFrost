// Main.cpp
// BiFrost entry point. Starts WinRT, then opens the hotspot window.
// Only READS, never touches the hotspot.
#include <windows.h>
#include <cwchar>
#include <winrt/Windows.Foundation.h>
#include "UI/HotspotWindow.h"
#include "StartupCheck.h"
#include "ZbfLink.h"
#include "StartupCheck.h"
#include "ZbfLink.h"

// wWinMain: starts WinRT, runs the window, calls init_apartment, RunHotspotWindow
int WINAPI wWinMain(HINSTANCE Instance, HINSTANCE, PWSTR CommandLine, int ShowCommand) {
    winrt::init_apartment();
    EnsureStartup();
    LaunchZbfGuard();
    StartedFromBoot = CommandLine && wcsstr(CommandLine, L"--boot") != nullptr;
    return RunHotspotWindow(Instance, ShowCommand);
}