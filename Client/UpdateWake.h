// UpdateWake.h
// Wakes au.exe (one folder above the exe's folder) when the Server's report answer says there is an update.
// Does nothing when an au.exe already runs, so a waiting update is never started twice.
#pragma once

// WakeUpdater: starts au.exe with this exe's folder as its root unless it already runs. Calls OpenMutexW, GetModuleFileNameW, CreateProcessW.
void WakeUpdater();