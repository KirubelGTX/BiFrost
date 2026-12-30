// UpdaterHealth.h
// Tells the report which updater word to send: healthy, restricted or absence, kept in updater_status.txt.
// Checks au.exe (one folder above the exe's folder) when the file has no word, then on every 10th call.
#pragma once
#include <string>

// UpdaterWord: returns the word from the file, checks au.exe first when the file has no word or on every 10th call. Calls ReadUpdaterStatus, CheckUpdater, SaveUpdaterStatus.
std::string UpdaterWord();