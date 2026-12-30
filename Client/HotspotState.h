// HotspotState.h
// Declares ReadHotspotState, which reads if the hotspot is On or Off.
#pragma once
#include <string>
#include <winrt/Windows.Networking.Connectivity.h>

// ReadHotspotState: reads the hotspot state into StateText, fills ErrorText on failure, calls CreateFromConnectionProfile, TetheringOperationalState
bool ReadHotspotState(winrt::Windows::Networking::Connectivity::ConnectionProfile const& Profile, std::string& StateText, std::string& ErrorText);