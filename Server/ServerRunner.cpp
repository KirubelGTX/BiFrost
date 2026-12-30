// ServerRunner.cpp
// Kitchen for ServerRunner.h: starts and stops the two helpers.
// Helper 1: node runs Server.js from the Server folder (listens on 127.0.0.1:8080). It gets the admin password in BiFrostAdminPassword.
// Funnel: two "tailscale funnel --bg" commands run and finish. /ping goes to 8081 (PingWorker.js), / goes to 8080 (Server.js).
// Node is in the kill-together job. Funnel lives on inside Tailscale, so StopAll runs the two "off" commands.
// If node or tailscale cannot start, the error comes back in plain words.
#include "ServerRunner.h"
#include "ChildProcess.h"

static HANDLE NodeChild = nullptr;
static bool FunnelOn = false;
static bool JobMade = false;

// StopAll: turns Funnel off (two off commands) and kills node, both lights go red. Calls RunAndWait, StopChild.
void StopAll() {
    std::wstring Ignored;
    RunAndWait(L"tailscale funnel --https=443 --set-path=/ping off", L"", Ignored);
    RunAndWait(L"tailscale funnel --https=443 off", L"", Ignored);
    FunnelOn = false;
    StopChild(NodeChild);
    NodeChild = nullptr;
}

// StartAll: starts node with the admin password, then the two Funnel commands; stops everything again if either fails. Calls CreateChildJob, SetEnvironmentVariableW, StartHiddenChild, RunAndWait, StopAll.
bool StartAll(const std::wstring& ScriptFolder, const std::wstring& AdminPassword, std::wstring& Error) {
    if (!JobMade) {
        if (!CreateChildJob(Error)) return false;
        JobMade = true;
    }
    StopAll();
    std::wstring NodeCommand = L"node \"" + ScriptFolder + L"\\Server.js\"";
    SetEnvironmentVariableW(L"BiFrostAdminPassword", AdminPassword.c_str());
    NodeChild = StartHiddenChild(NodeCommand, ScriptFolder, Error);
    SetEnvironmentVariableW(L"BiFrostAdminPassword", nullptr);
    if (!NodeChild) { Error = L"Could not start node. " + Error; return false; }
    if (!RunAndWait(L"tailscale funnel --bg --https=443 --set-path=/ping 8081", ScriptFolder, Error)
        || !RunAndWait(L"tailscale funnel --bg --https=443 8080", ScriptFolder, Error)) {
        Error = L"Could not start Funnel. " + Error;
        StopAll();
        return false;
    }
    FunnelOn = true;
    return true;
}

// IsNodeAlive: true while node is running. Calls IsChildAlive.
bool IsNodeAlive() {
    return IsChildAlive(NodeChild);
}

// IsFunnelAlive: true after StartAll turned Funnel on, until StopAll turns it off. Calls nothing.
bool IsFunnelAlive() {
    return FunnelOn;
}