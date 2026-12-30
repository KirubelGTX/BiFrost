// HotspotConfig.h
// Declares ReadHotspotConfig, which reads the hotspot name (SSID) and password.
#pragma once
#include <string>
#include <winrt/Windows.Networking.Connectivity.h>

// ReadHotspotConfig: reads SSID and password into Ssid and Password, fills ErrorText on failure, calls CreateFromConnectionProfile, GetCurrentAccessPointConfiguration
bool ReadHotspotConfig(winrt::Windows::Networking::Connectivity::ConnectionProfile const& Profile, std::string& Ssid, std::string& Password, std::string& ErrorText);