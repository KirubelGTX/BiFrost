// HotspotApply.h
// Declares ApplyHotspotConfig, which changes the hotspot name (SSID) and password.
#pragma once
#include <string>
#include <winrt/Windows.Networking.Connectivity.h>

// ApplyHotspotConfig: checks the new name and password, sends them to Windows, fills ErrorText on failure, calls CreateFromConnectionProfile, GetCurrentAccessPointConfiguration, ConfigureAccessPointAsync
bool ApplyHotspotConfig(winrt::Windows::Networking::Connectivity::ConnectionProfile const& Profile, std::wstring const& Ssid, std::wstring const& Password, std::string& ErrorText);