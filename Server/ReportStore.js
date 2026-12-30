// ReportStore.js
// Remembers the latest report of every PC: hotspot state, SSID, password, updater word and time, saved in Reports.json (inside ~/Music/BiFrost).
// Shape: { "device id": { "State": "On", "Ssid": "text", "Password": "text", "Updater": "healthy", "LastReport": "time" } }. All plain readable text.
// Loaded once at start, written on every report. A report younger than 30 seconds means the PC is online.
const { ReadJsonFile, WriteJsonFile } = require("./DataFolder");
const FileName = "Reports.json";
const Reports = ReadJsonFile(FileName);
const OnlineWithinMs = 30000;

// SaveReport: saves the latest report of one PC with the time and writes Reports.json. Calls Date.toISOString, WriteJsonFile.
function SaveReport(Id, State, Ssid, Password, Updater) {
  Reports[Id] = { State: State, Ssid: Ssid, Password: Password, Updater: Updater, LastReport: new Date().toISOString() };
  WriteJsonFile(FileName, Reports);
}

// IsReportFresh: true when this PC sent a report less than 30 seconds ago. Calls Object.prototype.hasOwnProperty, Date.parse, Date.now.
function IsReportFresh(Id) {
  if (!Object.prototype.hasOwnProperty.call(Reports, Id)) return false;
  return Date.now() - Date.parse(Reports[Id].LastReport) < OnlineWithinMs;
}

// GetReport: returns the latest saved report of this PC, null when it never sent one. Calls Object.prototype.hasOwnProperty.
function GetReport(Id) {
  if (!Object.prototype.hasOwnProperty.call(Reports, Id)) return null;
  return Reports[Id];
}

module.exports = { SaveReport, IsReportFresh, GetReport };