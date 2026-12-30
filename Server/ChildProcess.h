// ChildProcess.h
// Starts and stops the helper programs (node, tailscale) for the Server app.
// All helpers live in one Windows "kill together" job, so closing the app kills them all.
// Helpers start with no console window. Nothing runs hidden outside this app.
#pragma once
#include <windows.h>
#include <string>

// CreateChildJob: makes the kill-together job, call once at app start. Calls CreateJobObjectW.
bool CreateChildJob(std::wstring& Error);

// StartHiddenChild: runs a command with no window and adds it to the job. Calls CreateProcessW.
HANDLE StartHiddenChild(const std::wstring& CommandLine, const std::wstring& WorkFolder, std::wstring& Error);

// IsChildAlive: true while the helper is still running. Calls WaitForSingleObject.
bool IsChildAlive(HANDLE Child);

// RunAndWait: runs one command with no window, waits for it to end, true only on exit code 0. Calls CreateProcessW.
bool RunAndWait(const std::wstring& CommandLine, const std::wstring& WorkFolder, std::wstring& Error);

// StopChild: kills one helper and releases its handle. Calls TerminateProcess.
void StopChild(HANDLE Child);

// CloseChildJob: closes the job, which kills every helper still alive. Calls CloseHandle.
void CloseChildJob();