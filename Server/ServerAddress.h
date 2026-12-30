// ServerAddress.h
// Finds the addresses where the owner can open the Server web page.
// Local address is fixed (127.0.0.1:8080). Public address comes from Tailscale itself,
// so it always matches the real PC name, nothing is hardcoded.
#pragma once
#include <string>

// GetLocalAddress: returns the local web address of the Server. Calls nothing.
std::wstring GetLocalAddress();

// GetPublicAddress: asks tailscale for this PC's public name and returns the https address. Calls RunAndRead.
std::wstring GetPublicAddress(std::wstring& Error);