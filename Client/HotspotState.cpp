// HotspotState.cpp
// Reads the hotspot state (On, Off, InTransition, Unknown).
// Only READS, never changes the hotspot. Errors come back in plain words.
#include "HotspotState.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.NetworkOperators.h>

using namespace winrt::Windows::Networking::Connectivity;
using namespace winrt::Windows::Networking::NetworkOperators;

// ReadHotspotState: reads the hotspot state into StateText, fills ErrorText on failure, calls CreateFromConnectionProfile, TetheringOperationalState
bool ReadHotspotState(ConnectionProfile const& Profile, std::string& StateText, std::string& ErrorText) {
    try {
        NetworkOperatorTetheringManager Manager = NetworkOperatorTetheringManager::CreateFromConnectionProfile(Profile);
        switch (Manager.TetheringOperationalState()) {
            case TetheringOperationalState::On: StateText = "On"; break;
            case TetheringOperationalState::Off: StateText = "Off"; break;
            case TetheringOperationalState::InTransition: StateText = "InTransition"; break;
            default: StateText = "Unknown"; break;
        }
        return true;
    } catch (winrt::hresult_error const& Error) {
        ErrorText = "Windows error " + std::to_string(static_cast<int32_t>(Error.code())) + ": " + winrt::to_string(Error.message());
        return false;
    }
}