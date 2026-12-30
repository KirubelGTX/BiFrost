// DeviceIdentity.h
// The Client's own files in a cdata folder (next to the exe, or in the SetDataRoot folder): device_id.txt, device_name.txt, device_password.txt, updater_status.txt.
// The id is a random token made once. The name is this PC's Windows name, saved once and never changes after.
// The password file is written only after the Server accepted this PC.
#pragma once
#include <string>

// SetDataRoot: chooses which folder holds cdata, call before the others. Calls nothing.
void SetDataRoot(const std::wstring& Root);

// LoadIdentity: loads or makes device_id.txt and device_name.txt, Error in plain words on failure. Calls GetEnvironmentVariableW, CreateFileW.
bool LoadIdentity(std::string& Id, std::string& Name, std::wstring& Error);

// SavePassword: writes device_password.txt after the Server accepted this PC. Calls CreateFileW, WriteFile.
bool SavePassword(const std::string& PasswordUtf8, std::wstring& Error);

// ReadPassword: reads device_password.txt, false with Error in plain words when this PC is not registered yet. Calls CreateFileW, ReadFile.
bool ReadPassword(std::string& PasswordUtf8, std::wstring& Error);

// ReadUpdaterStatus: reads updater_status.txt, empty text when missing. Calls CreateFileW, ReadFile.
std::string ReadUpdaterStatus();

// SaveUpdaterStatus: writes updater_status.txt (healthy, restricted or absence). Calls CreateFileW, WriteFile.
bool SaveUpdaterStatus(const std::string& Word);