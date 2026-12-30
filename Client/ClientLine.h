// ClientLine.h
// The permanent WebSocket line from this PC to the Server (/line), built on Windows' own WinHTTP.
// It says a locked hello, then waits for locked On/Off orders, runs them and sends back a locked Succeed or Failed.
// The ping loop starts it after a good ping and cancels it after a failed ping.
#pragma once
#include <string>

// StartLine: starts the line thread, does nothing if it already runs. Calls std::thread.
void StartLine(const std::wstring& ServerHost);

// CancelLine: closes the open line so the thread ends (the next good ping starts it again). Calls WinHttpCloseHandle.
void CancelLine();

// StopLine: cancels the line and waits for its thread to end. Calls CancelLine, std::thread::join.
void StopLine();

// GetLineStatus: returns the latest line result in plain words for the window. Calls std::mutex lock.
std::wstring GetLineStatus();