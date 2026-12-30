// ServerRunner.h
// The brain of the Server app: starts and stops the two helpers.
// Node runs Server.js on 127.0.0.1:8080 (and PingWorker.js on 8081). Funnel is switched on and off with tailscale commands.
// Node goes through ChildProcess, so closing the app kills it. StopAll turns Funnel off.
#pragma once
#include <windows.h>
#include <string>

// StartAll: starts node with the admin password, then the two Funnel commands; stops everything again if either fails. Calls CreateChildJob, SetEnvironmentVariableW, StartHiddenChild, RunAndWait.
bool StartAll(const std::wstring& ScriptFolder, const std::wstring& AdminPassword, std::wstring& Error);

// StopAll: turns Funnel off and kills node, both lights go red. Calls RunAndWait, StopChild.
void StopAll();

// IsNodeAlive: true while node is running. Calls IsChildAlive.
bool IsNodeAlive();

// IsFunnelAlive: true while Funnel is switched on by StartAll. Calls nothing.
bool IsFunnelAlive();