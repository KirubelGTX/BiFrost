// ClientPingLoop.h
// Runs the ping in the background: every 10 seconds it sends an empty knock, then starts the join, the report and the line.
// The Server address is read from ServerHost.txt next to the exe, nothing is hardcoded.
// The window can ask for the latest result in plain words, so nothing is hidden.
#pragma once
#include <string>

// IsServerAlive: true when the latest ping got a reply. Calls std::atomic load.
bool IsServerAlive();

// StartPingLoop: starts the background ping thread, does nothing if already running. Calls std::thread.
void StartPingLoop();

// StopPingLoop: tells the thread to stop and waits for it to end. Calls std::thread::join.
void StopPingLoop();

// GetPingStatus: returns the latest ping result as plain text for the window. Calls std::mutex lock.
std::wstring GetPingStatus();