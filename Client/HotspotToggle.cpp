// HotspotToggle.cpp
// Turns the hotspot On or Off by flipping its current state.
// Errors come back in plain words, with the Windows result name and message.
#include "HotspotToggle.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.NetworkOperators.h>

using namespace winrt::Windows::Networking::Connectivity;
using namespace winrt::Windows::Networking::NetworkOperators;

// StatusName: turns a tethering operation status into its plain name, calls nothing
static std::string StatusName(TetheringOperationStatus Status) {
    switch (Status) {
        case TetheringOperationStatus::Success: return "Success";
        case TetheringOperationStatus::Unknown: return "Unknown";
        case TetheringOperationStatus::MobileBroadbandDeviceOff: return "MobileBroadbandDeviceOff";
        case TetheringOperationStatus::WiFiDeviceOff: return "WiFiDeviceOff (turn Wi-Fi on)";
        case TetheringOperationStatus::EntitlementCheckTimeout: return "EntitlementCheckTimeout";
        case TetheringOperationStatus::EntitlementCheckFailure: return "EntitlementCheckFailure";
        case TetheringOperationStatus::OperationInProgress: return "OperationInProgress";
        case TetheringOperationStatus::BluetoothDeviceOff: return "BluetoothDeviceOff";
        case TetheringOperationStatus::NetworkLimitedConnectivity: return "NetworkLimitedConnectivity";
        default: return "Code " + std::to_string(static_cast<int>(Status));
    }
}

// ToggleHotspot: reads the state, starts or stops the hotspot, fills ErrorText on failure, calls CreateFromConnectionProfile, StartTetheringAsync, StopTetheringAsync, StatusName
bool ToggleHotspot(ConnectionProfile const& Profile, std::string& ErrorText) {
    try {
        NetworkOperatorTetheringManager Manager = NetworkOperatorTetheringManager::CreateFromConnectionProfile(Profile);
        TetheringOperationalState State = Manager.TetheringOperationalState();
        if (State != TetheringOperationalState::On && State != TetheringOperationalState::Off) {
            ErrorText = "Hotspot is changing or unknown, try again in a moment";
            return false;
        }
        auto Operation = (State == TetheringOperationalState::On) ? Manager.StopTetheringAsync() : Manager.StartTetheringAsync();
        NetworkOperatorTetheringOperationResult Result = Operation.get();
        if (Result.Status() != TetheringOperationStatus::Success) {
            ErrorText = std::string(State == TetheringOperationalState::On ? "Turn off" : "Turn on") + " failed: " + StatusName(Result.Status());
            std::string Extra = winrt::to_string(Result.AdditionalErrorMessage());
            if (!Extra.empty()) ErrorText += " - " + Extra;
            return false;
        }
        return true;
    } catch (winrt::hresult_error const& Error) {
        ErrorText = "Toggle failed, Windows error " + std::to_string(static_cast<int32_t>(Error.code())) + ": " + winrt::to_string(Error.message());
        return false;
    }
}