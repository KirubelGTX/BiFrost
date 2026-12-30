// VersionStore.js
// Remembers the admin-set "should be" version number per device id, saved in Versions.json (inside ~/Music/BiFrost).
// Shape: { "device id": "version text" }. Missing id = no version set yet (empty text, meaning no update wanted).
const { ReadJsonFile, WriteJsonFile } = require("./DataFolder");
const FileName = "Versions.json";
const Versions = ReadJsonFile(FileName);
const CurrentFileName = "CurrentVersion.json";
const CurrentVersions = ReadJsonFile(CurrentFileName);

// GetVersion: returns the saved wanted version for a device id, empty text when none set yet. Calls nothing.
function GetVersion(Id) {
  return Versions[Id] || "";
}

// SetVersion: saves the wanted version number for a device id and writes Versions.json. Calls WriteJsonFile.
function SetVersion(Id, Version) {
  Versions[Id] = Version;
  WriteJsonFile(FileName, Versions);
}

// GetCurrentVersion: returns the last confirmed version a device id reported Done with, empty text when none yet. Calls nothing.
function GetCurrentVersion(Id) {
  return CurrentVersions[Id] || "";
}

// SetCurrentVersion: saves the confirmed version number for a device id and writes CurrentVersion.json. Calls WriteJsonFile.
function SetCurrentVersion(Id, Version) {
  CurrentVersions[Id] = Version;
  WriteJsonFile(CurrentFileName, CurrentVersions);
}

module.exports = { GetVersion, SetVersion, GetCurrentVersion, SetCurrentVersion };