// HotspotCheck.h
// Declares CheckHotspotAllowed, the always-first hotspot permission check.
#pragma once
#include <string>
#include <winrt/Windows.Networking.Connectivity.h>

// CheckHotspotAllowed: checks internet profile then tethering capability, fills ErrorText on failure, calls GetInternetConnectionProfile, GetTetheringCapabilityFromConnectionProfile
bool CheckHotspotAllowed(winrt::Windows::Networking::Connectivity::ConnectionProfile& Profile, std::string& ErrorText);