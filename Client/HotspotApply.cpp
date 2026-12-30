// HotspotApply.cpp
// Changes the hotspot name (SSID) and password.
// Checks the values first (name 1 to 32 bytes, password 8 to 63 characters).
// Errors come back in plain words.
#include "HotspotApply.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.NetworkOperators.h>
#include <windows.h>

using namespace winrt::Windows::Networking::Connectivity;
using namespace winrt::Windows::Networking::NetworkOperators;

// ApplyHotspotConfig: checks the new name and password, sends them to Windows, fills ErrorText on failure, calls CreateFromConnectionProfile, GetCurrentAccessPointConfiguration, ConfigureAccessPointAsync
bool ApplyHotspotConfig(ConnectionProfile const& Profile, std::wstring const& Ssid, std::wstring const& Password, std::string& ErrorText) {
    if (Ssid.empty()) {
        ErrorText = "Name is empty, type a hotspot name";
        return false;
    }
    int SsidBytes = WideCharToMultiByte(CP_UTF8, 0, Ssid.c_str(), static_cast<int>(Ssid.size()), nullptr, 0, nullptr, nullptr);
    if (SsidBytes > 32) {
        ErrorText = "Name is too long, max 32 bytes (yours is " + std::to_string(SsidBytes) + ")";
        return false;
    }
    if (Password.size() < 8 || Password.size() > 63) {
        ErrorText = "Password must be 8 to 63 characters (yours is " + std::to_string(Password.size()) + ")";
        return false;
    }
    try {
        NetworkOperatorTetheringManager Manager = NetworkOperatorTetheringManager::CreateFromConnectionProfile(Profile);
        NetworkOperatorTetheringAccessPointConfiguration Config = Manager.GetCurrentAccessPointConfiguration();
        Config.Ssid(winrt::hstring(Ssid));
        Config.Passphrase(winrt::hstring(Password));
        Manager.ConfigureAccessPointAsync(Config).get();
        return true;
    } catch (winrt::hresult_error const& Error) {
        ErrorText = "Apply failed, Windows error " + std::to_string(static_cast<int32_t>(Error.code())) + ": " + winrt::to_string(Error.message());
        return false;
    }
}