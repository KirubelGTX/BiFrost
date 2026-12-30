// ClientVersion.h
// Reads the Client's own version from line 1 of the UPDATE.map next to the exe.
// No map or a broken first line gives empty text, so the Server just skips the update check.
#pragma once
#include <string>

// ReadOwnVersion: returns the text after "VERSION " on line 1 of UPDATE.map next to the exe, empty text when missing or broken. Calls GetModuleFileNameW, CreateFileW, ReadFile.
std::string ReadOwnVersion();