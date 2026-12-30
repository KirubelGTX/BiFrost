// JoinLogic.js
// The brain of a new PC joining (ask, accept or decline, password proof) and of moving a saved PC to a free spot.
// Requests live in memory only. A request dies after 2 minutes without the Client asking again.
// A known device id just gets OK. 3 wrong tries end the request and leave a note for the owner.
// Every function returns { Code, Data } (or plain Data for lists), so this file never touches http.
const crypto = require("crypto");
const { Layout, Layout2, IsSpot } = require("./RoomLayout");
const { GetSpots, IsSpotTaken, SaveSpot, ReleaseSpot, MoveSpot } = require("./SpotStore");
const { HasDevice, SaveDevice } = require("./CredentialStore");
const { MakeKey, LockText, UnlockText, RandomWord } = require("./ServerCrypto");
const { IsReportFresh, GetReport } = require("./ReportStore");
const { GetVersion, GetCurrentVersion } = require("./VersionStore");
const SilenceMs = 120000;
const MaxWrong = 3;
const MaxNotes = 5;
const IdPattern = /^[0-9a-f]{32}$/;
const Requests = new Map();
const Notes = [];

// Answer: builds the { Code, Data } pair Server.js sends. Calls nothing.
function Answer(Code, Data) {
  return { Code: Code, Data: Data };
}

// DropStale: forgets requests whose Client has been silent for 2 minutes. Calls Requests.delete.
function DropStale() {
  const Now = Date.now();
  Requests.forEach(function (R, Id) {
    if (Now - R.LastAsk > SilenceMs) Requests.delete(Id);
  });
}

// PushUpdateRequest: adds (or refreshes) an update-kind request for a mismatched version, Pending until the owner answers. Calls DropStale, Requests.get, Requests.set.
function PushUpdateRequest(Id) {
  DropStale();
  let R = Requests.get(Id);
  if (!R) {
    R = { Id: Id, Name: Id, Kind: "Update", State: "Pending", Spot: "", Password: "", Salt: "", Word: "", Key: null, Wrong: 0, LastAsk: 0 };
    Requests.set(Id, R);
  }
  R.LastAsk = Date.now();
  return R;
}

// GetRequest: returns the raw request object for a device id, or undefined. Calls DropStale, Requests.get.
function GetRequest(Id) {
  DropStale();
  return Requests.get(Id);
}

// HeldSpots: the spots reserved by accepted requests still waiting for the password. Calls Requests.values.
function HeldSpots() {
  return [...Requests.values()].filter(function (R) { return R.State === "Challenging"; }).map(function (R) { return R.Spot; });
}

// EndRequest: erases a failed request, leaves a note for the owner, tells the Client Failed. Calls Requests.delete, Notes.push.
function EndRequest(R) {
  Requests.delete(R.Id);
  Notes.push("PC " + R.Name + " failed the password");
  if (Notes.length > MaxNotes) Notes.shift();
  return Answer(200, { Status: "Failed" });
}

// AskJoin: a Client asks to join (POST /request): OK, Waiting, Denied or Challenge. Calls DropStale, HasDevice, LockText.
function AskJoin(Body) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id)) return Answer(400, { Error: "Bad Id" });
  if (typeof Body.Name !== "string" || Body.Name.length < 1 || Body.Name.length > 40) return Answer(400, { Error: "Bad Name" });
  DropStale();
  if (HasDevice(Body.Id)) return Answer(200, { Status: "OK" });
  let R = Requests.get(Body.Id);
  if (!R) {
    R = { Id: Body.Id, Name: Body.Name, Kind: "Join", State: "Pending", Spot: "", Password: "", Salt: "", Word: "", Key: null, Wrong: 0, LastAsk: 0 };
    Requests.set(Body.Id, R);
  }
  R.LastAsk = Date.now();
  if (R.State === "Denied") {
    Requests.delete(R.Id);
    return Answer(200, { Status: "Denied" });
  }
  if (R.State === "Challenging") return Answer(200, { Status: "Challenge", Salt: R.Salt, Data: LockText(R.Key, R.Word) });
  return Answer(200, { Status: "Waiting" });
}

// AcceptJoin: the owner accepts a waiting PC onto a free spot with a password, or an update-kind PC straight away (POST /accept). Calls DropStale, IsSpot, IsSpotTaken, HeldSpots, MakeKey, RandomWord.
function AcceptJoin(Body) {
  DropStale();
  const R = Requests.get(Body.Id);
  if (!R || R.State !== "Pending") return Answer(404, { Error: "No such request" });
  if (R.Kind === "Update") {
    Requests.delete(R.Id);
    return Answer(200, { Ok: true, Kind: "Update" });
  }
  if (typeof Body.Spot !== "string" || !IsSpot(Body.Spot)) return Answer(400, { Error: "Bad spot" });
  if (IsSpotTaken(Body.Spot) || HeldSpots().includes(Body.Spot)) return Answer(409, { Error: "Spot is busy" });
  if (typeof Body.Password !== "string" || Body.Password.length < 4) return Answer(400, { Error: "Password needs 4 characters" });
  R.State = "Challenging";
  R.Spot = Body.Spot;
  R.Password = Body.Password;
  R.Salt = crypto.randomBytes(16).toString("hex");
  R.Word = RandomWord();
  R.Key = MakeKey(R.Password, R.Salt);
  R.Wrong = 0;
  return Answer(200, { Ok: true });
}

// DeclineJoin: the owner declines a waiting PC (POST /decline), the Client hears Denied once. Calls DropStale.
function DeclineJoin(Body) {
  DropStale();
  const R = Requests.get(Body.Id);
  if (!R || R.State !== "Pending") return Answer(404, { Error: "No such request" });
  R.State = "Denied";
  return Answer(200, { Ok: true });
}

// AnswerJoin: a Client sends back the reversed word locked with the password (POST /answer). Calls DropStale, UnlockText, SaveSpot, SaveDevice, EndRequest.
function AnswerJoin(Body) {
  DropStale();
  const R = Requests.get(Body.Id);
  if (!R || R.State !== "Challenging") return Answer(404, { Status: "NoRequest" });
  R.LastAsk = Date.now();
  if (Body.Failed === true) return EndRequest(R);
  const Text = typeof Body.Data === "string" ? UnlockText(R.Key, Body.Data) : null;
  if (Text !== null && Text === R.Word.split("").reverse().join("")) {
    SaveSpot(R.Spot, R.Id, R.Name);
    SaveDevice(R.Id, R.Name, R.Password);
    Requests.delete(R.Id);
    return Answer(200, { Status: "Accepted" });
  }
  R.Wrong++;
  if (R.Wrong >= MaxWrong) return EndRequest(R);
  return Answer(200, { Status: "Wrong" });
}

// ListRequests: the waiting PCs and the failure notes for the web page. Calls DropStale.
function ListRequests() {
  DropStale();
  const Waiting = [...Requests.values()].filter(function (R) { return R.State === "Pending"; });
  return { Requests: Waiting.map(function (R) { return { Id: R.Id, Name: R.Name, Kind: R.Kind }; }), Notes: Notes.slice() };
}

// ListSpots: both room layouts, saved names with device id, online flag, latest hotspot report, updater word and held spots for the web page. Calls DropStale, GetSpots, GetReport, IsReportFresh, GetVersion, GetCurrentVersion, HeldSpots.
function ListSpots() {
  DropStale();
  const Saved = GetSpots();
  const Spots = {};
  Object.keys(Saved).forEach(function (SpotId) {
    const Info = GetReport(Saved[SpotId].Id);
    Spots[SpotId] = {
      Id: Saved[SpotId].Id,
      Name: Saved[SpotId].Name,
      Online: IsReportFresh(Saved[SpotId].Id),
      State: Info ? Info.State : "",
      Ssid: Info ? Info.Ssid : "",
      Password: Info ? Info.Password : "",
      LastReport: Info ? Info.LastReport : "",
      Updater: Info && Info.Updater ? Info.Updater : "unknown",
      Version: GetVersion(Saved[SpotId].Id),
      CurrentVersion: GetCurrentVersion(Saved[SpotId].Id)
    };
  });
  return { Layout: Layout, Layout2: Layout2, Spots: Spots, Held: HeldSpots() };
}

// ReleaseJoin: the owner frees a saved spot (POST /release). Calls IsSpot, ReleaseSpot.
function ReleaseJoin(Body) {
  if (typeof Body.Spot !== "string" || !IsSpot(Body.Spot)) return Answer(400, { Error: "Bad spot" });
  ReleaseSpot(Body.Spot);
  return Answer(200, { Ok: true });
}

// MoveJoin: the owner moves a saved PC to a free spot (POST /api /move), both spots must be real, the target not taken or held. Calls IsSpot, DropStale, IsSpotTaken, HeldSpots, MoveSpot.
function MoveJoin(Body) {
  if (typeof Body.From !== "string" || !IsSpot(Body.From) || typeof Body.To !== "string" || !IsSpot(Body.To)) return Answer(400, { Error: "Bad spot" });
  DropStale();
  if (!IsSpotTaken(Body.From)) return Answer(404, { Error: "No PC on that spot" });
  if (IsSpotTaken(Body.To) || HeldSpots().includes(Body.To)) return Answer(409, { Error: "Spot is busy" });
  MoveSpot(Body.From, Body.To);
  return Answer(200, { Ok: true });
}

module.exports = { AskJoin, AcceptJoin, DeclineJoin, AnswerJoin, ListRequests, ListSpots, ReleaseJoin, MoveJoin, PushUpdateRequest, GetRequest };