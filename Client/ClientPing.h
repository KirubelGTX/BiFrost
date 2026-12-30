// ClientPing.h
// Sends one plain empty knock (ping) from the Client to the Server over HTTPS, using only Windows' own WinHTTP.
// The knock carries nothing: no PC name, no hotspot. The Server answers "alive".
// No admin, no open ports, outgoing only.
#pragma once
#include <string>

// SendPing: empty GET knock on https://ServerHost/ping, true only if status 200 and the reply is "alive". Calls WinHttpOpen, WinHttpConnect, WinHttpSendRequest.
bool SendPing(const std::wstring& ServerHost, std::wstring& Error);