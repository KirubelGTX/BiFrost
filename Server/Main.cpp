// Main.cpp
// Entry point of the BiFrost Server app (Windows window program).
// Opens the Server window and runs it until the user closes it.
// Closing the window stops node and Funnel, so nothing is left running behind.
#include <windows.h>
#include "UI/AppUI/ServerWindow.h"

// wWinMain: program start, hands control to the window. Calls RunServerWindow.
int WINAPI wWinMain(HINSTANCE Instance, HINSTANCE, PWSTR, int ShowCommand) {
    return RunServerWindow(Instance, ShowCommand);
}