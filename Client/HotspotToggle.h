// HotspotToggle.h
// Declares ToggleHotspot, which flips the hotspot: On becomes Off, Off becomes On.
#pragma once
#include <string>
#include <winrt/Windows.Networking.Connectivity.h>

// ToggleHotspot: reads the state, starts or stops the hotspot, fills ErrorText on failure, calls CreateFromConnectionProfile, StartTetheringAsync, StopTetheringAsync
bool ToggleHotspot(winrt::Windows::Networking::Connectivity::ConnectionProfile const& Profile, std::string& ErrorText);