// HotspotCheck.cpp
// Runs the always-first check: is there an internet profile,
// and does Windows allow hotspot control for a normal no-admin app.
// Never touches the hotspot. Errors come back in plain words.
#include "HotspotCheck.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.NetworkOperators.h>

using namespace winrt::Windows::Networking::Connectivity;
using namespace winrt::Windows::Networking::NetworkOperators;

// CapabilityName: turns a tethering capability code into its plain name, calls nothing
static const char* CapabilityName(TetheringCapability Capability) {
    switch (Capability) {
        case TetheringCapability::Enabled: return "Enabled";
        case TetheringCapability::DisabledByGroupPolicy: return "DisabledByGroupPolicy";
        case TetheringCapability::DisabledByHardwareLimitation: return "DisabledByHardwareLimitation";
        case TetheringCapability::DisabledByOperator: return "DisabledByOperator";
        case TetheringCapability::DisabledBySku: return "DisabledBySku";
        case TetheringCapability::DisabledByRequiredAppNotInstalled: return "DisabledByRequiredAppNotInstalled";
        case TetheringCapability::DisabledDueToUnknownCause: return "DisabledDueToUnknownCause";
        case TetheringCapability::DisabledBySystemCapability: return "DisabledBySystemCapability";
        default: return "UnknownCode";
    }
}

// CheckHotspotAllowed: checks internet profile then tethering capability, fills ErrorText on failure, calls GetInternetConnectionProfile, GetTetheringCapabilityFromConnectionProfile, CapabilityName
bool CheckHotspotAllowed(ConnectionProfile& Profile, std::string& ErrorText) {
    try {
        Profile = NetworkInformation::GetInternetConnectionProfile();
        if (!Profile) {
            ErrorText = "Check 1 failed: no internet connection profile found";
            return false;
        }
        TetheringCapability Capability = NetworkOperatorTetheringManager::GetTetheringCapabilityFromConnectionProfile(Profile);
        if (Capability != TetheringCapability::Enabled) {
            ErrorText = std::string("Check 2 failed: hotspot control not allowed, reason: ") + CapabilityName(Capability);
            return false;
        }
        return true;
    } catch (winrt::hresult_error const& Error) {
        ErrorText = "Windows error " + std::to_string(static_cast<int32_t>(Error.code())) + ": " + winrt::to_string(Error.message());
        return false;
    }
}