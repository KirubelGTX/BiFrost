// SpotStore.js
// Remembers which PC sits on which spot (and moves it to a free spot), saved in Spots.json (inside ~/Music/BiFrost).
// Shape: { "R2C3": { "Name": "PCNAME", "Id": "device id" } }.
// Loaded once at start, written on every change.
const { ReadJsonFile, WriteJsonFile } = require("./DataFolder");
const FileName = "Spots.json";
const Spots = ReadJsonFile(FileName);

// GetSpots: returns all saved spots. Calls nothing.
function GetSpots() {
  return Spots;
}

// IsSpotTaken: true when a PC is already saved on that spot. Calls Object.prototype.hasOwnProperty.
function IsSpotTaken(SpotId) {
  return Object.prototype.hasOwnProperty.call(Spots, SpotId);
}

// SaveSpot: puts a PC on a spot and writes Spots.json. Calls WriteJsonFile.
function SaveSpot(SpotId, Id, Name) {
  Spots[SpotId] = { Name: Name, Id: Id };
  WriteJsonFile(FileName, Spots);
}

// ReleaseSpot: frees a spot and writes Spots.json. Calls delete, WriteJsonFile.
function ReleaseSpot(SpotId) {
  delete Spots[SpotId];
  WriteJsonFile(FileName, Spots);
}

// MoveSpot: moves a saved PC to a free spot with one write, true when done. Calls IsSpotTaken, WriteJsonFile.
function MoveSpot(FromId, ToId) {
  if (!IsSpotTaken(FromId) || IsSpotTaken(ToId)) return false;
  Spots[ToId] = Spots[FromId];
  delete Spots[FromId];
  WriteJsonFile(FileName, Spots);
  return true;
}

module.exports = { GetSpots, IsSpotTaken, SaveSpot, ReleaseSpot, MoveSpot };