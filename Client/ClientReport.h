// ClientReport.h
// Sends one report (hotspot state, name, password) from the Client to the Server over HTTPS with WinHTTP.
// The three values are locked with this PC's password, only the device id travels plain.
#pragma once
#include <string>

// SendReport: builds and locks the report, POSTs it to /report, true only if the Server says OK. Calls LoadIdentity, ReadPassword, WinHttpOpen.
bool SendReport(const std::wstring& ServerHost, std::wstring& Error);