// ReportLogic.js
// The brain of a report: a Client sends its id plus hotspot info and its updater word locked with its own password.
// The key is made from the saved password and the device id itself (the id is the salt).
// Anything unknown, broken or wrongly locked is rejected and nothing is saved.
// Returns { Code, Data } like JoinLogic.js, so this file never touches http.
const { GetPassword } = require("./CredentialStore");
const { MakeKey, UnlockText } = require("./ServerCrypto");
const { SaveReport } = require("./ReportStore");
const { GetVersion, GetCurrentVersion, SetCurrentVersion } = require("./VersionStore");
const IdPattern = /^[0-9a-f]{32}$/;

// Answer: builds the { Code, Data } pair Server.js sends. Calls nothing.
function Answer(Code, Data) {
  return { Code: Code, Data: Data };
}

// Report: unlocks a Client report (POST /report) and saves it, or rejects it. Answers Update true when the Client version differs from the wanted one. Calls GetPassword, MakeKey, UnlockText, SaveReport, GetVersion, GetCurrentVersion, SetCurrentVersion.
function Report(Body) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id) || typeof Body.Data !== "string") {
    return Answer(400, { Error: "Bad report" });
  }
  const Password = GetPassword(Body.Id);
  if (Password === null) return Answer(404, { Error: "Unknown PC" });
  const Text = UnlockText(MakeKey(Password, Body.Id), Body.Data);
  if (Text === null) return Answer(401, { Error: "Wrong lock" });
  let Info;
  try {
    Info = JSON.parse(Text);
  } catch (E) {
    return Answer(400, { Error: "Bad report" });
  }
  if (!Info || typeof Info.State !== "string" || typeof Info.Ssid !== "string" || typeof Info.Password !== "string") {
    return Answer(400, { Error: "Bad report" });
  }
  const Updater = ["healthy", "restricted", "absence"].includes(Info.Updater) ? Info.Updater : "unknown";
  SaveReport(Body.Id, Info.State, Info.Ssid, Info.Password, Updater);
  if (typeof Info.Version === "string" && Info.Version !== "" && Info.Version !== GetCurrentVersion(Body.Id)) SetCurrentVersion(Body.Id, Info.Version);
  const Wanted = GetVersion(Body.Id);
  const Mismatch = typeof Info.Version === "string" && Info.Version !== "" && Wanted !== "" && Info.Version !== Wanted;
  return Answer(200, Mismatch ? { Status: "OK", Update: true } : { Status: "OK" });
}

module.exports = { Report };