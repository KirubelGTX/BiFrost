// CredentialStore.js
// Remembers every accepted PC: its device id, name and password, saved in Credentials.json (inside ~/Music/BiFrost).
// Shape: { "device id": { "Name": "PCNAME", "Password": "text" } }. The password is plain readable text.
// Loaded once at start, written on every change.
const { ReadJsonFile, WriteJsonFile } = require("./DataFolder");
const FileName = "Credentials.json";
const Devices = ReadJsonFile(FileName);

// HasDevice: true when this device id was accepted before. Calls Object.prototype.hasOwnProperty.
function HasDevice(Id) {
  return Object.prototype.hasOwnProperty.call(Devices, Id);
}

// SaveDevice: saves an accepted PC and writes Credentials.json. Calls WriteJsonFile.
function SaveDevice(Id, Name, Password) {
  Devices[Id] = { Name: Name, Password: Password };
  WriteJsonFile(FileName, Devices);
}

// GetPassword: returns the saved password of this device id, null when it is unknown. Calls HasDevice.
function GetPassword(Id) {
  if (!HasDevice(Id)) return null;
  return Devices[Id].Password;
}

module.exports = { HasDevice, SaveDevice, GetPassword };