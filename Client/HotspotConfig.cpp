// HotspotConfig.cpp
// Reads the current hotspot name (SSID) and password.
// Only READS, never changes the hotspot. Errors come back in plain words.
#include "HotspotConfig.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.NetworkOperators.h>

using namespace winrt::Windows::Networking::Connectivity;
using namespace winrt::Windows::Networking::NetworkOperators;

// ReadHotspotConfig: reads SSID and password into Ssid and Password, fills ErrorText on failure, calls CreateFromConnectionProfile, GetCurrentAccessPointConfiguration
bool ReadHotspotConfig(ConnectionProfile const& Profile, std::string& Ssid, std::string& Password, std::string& ErrorText) {
    try {
        NetworkOperatorTetheringManager Manager = NetworkOperatorTetheringManager::CreateFromConnectionProfile(Profile);
        NetworkOperatorTetheringAccessPointConfiguration Config = Manager.GetCurrentAccessPointConfiguration();
        Ssid = winrt::to_string(Config.Ssid());
        Password = winrt::to_string(Config.Passphrase());
        return true;
    } catch (winrt::hresult_error const& Error) {
        ErrorText = "Name/password read failed, Windows error " + std::to_string(static_cast<int32_t>(Error.code())) + ": " + winrt::to_string(Error.message());
        return false;
    }
}