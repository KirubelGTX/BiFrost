// DataFolder.js
// The one folder where BiFrost keeps its saved files: ~/Music/BiFrost (outside the project folder).
// Makes the folder if it is missing. Files are plain readable JSON, you can open them anytime.
// A missing file starts empty. A broken file stops the Server on purpose, so nothing is wiped silently.
const fs = require("fs");
const os = require("os");
const path = require("path");

// DataFilePath: full path of a saved file inside ~/Music/BiFrost, making the folder first. Calls fs.mkdirSync, path.join.
function DataFilePath(FileName) {
  const Folder = path.join(os.homedir(), "Music", "BiFrost");
  fs.mkdirSync(Folder, { recursive: true });
  return path.join(Folder, FileName);
}

// ReadJsonFile: loads a saved JSON file, empty object when it does not exist yet. Calls DataFilePath, fs.existsSync, fs.readFileSync.
function ReadJsonFile(FileName) {
  const File = DataFilePath(FileName);
  if (!fs.existsSync(File)) return {};
  return JSON.parse(fs.readFileSync(File, "utf8"));
}

// WriteJsonFile: saves an object as readable JSON. Calls DataFilePath, fs.writeFileSync.
function WriteJsonFile(FileName, Data) {
  fs.writeFileSync(DataFilePath(FileName), JSON.stringify(Data, null, 2));
}

module.exports = { ReadJsonFile, WriteJsonFile };