// ClientJoin.h
// The join talk of the Client: after the first good ping it asks the Server to accept this PC.
// Runs in its own thread, so the ping is never paused. Plain JSON over HTTPS (/request, /answer) with WinHTTP.
// When the Server challenges, it opens the password popup, unlocks the word, reverses it and locks it back.
#pragma once
#include <string>

// StartJoin: starts the join thread unless one is running or this PC already joined. Calls std::thread.
void StartJoin(const std::wstring& ServerHost);

// StopJoin: stops the join thread (and its popup) and waits for it to end. Calls SetEvent, std::thread::join.
void StopJoin();

// GetJoinStatus: the latest join result in plain words for the window. Calls std::mutex lock.
std::wstring GetJoinStatus();



// CancelJoin: rings the stop bell so the handshake quits and writes the reason in the status. Calls SetEvent.
void CancelJoin();