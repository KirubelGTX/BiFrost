// UpdateLogic.js
// The brain of the auto-update: checks a Client's version against the admin-set one for that device id,
// pushes an update request, launches aus.exe on accept, and proxies single-file requests through to aus.exe.
// Everything exchanged with the Client is locked like /report: key = PC password + device id as salt.
const path = require("path");
const http = require("http");
const { exec } = require("child_process");
const { GetPassword } = require("./CredentialStore");
const { GetVersion, SetVersion, SetCurrentVersion } = require("./VersionStore");
const { MakeKey, UnlockText } = require("./ServerCrypto");
const { PushUpdateRequest, GetRequest } = require("./JoinLogic");
const IdPattern = /^[0-9a-f]{32}$/;
const AusPort = 8082;
const Results = new Map();
const Launched = new Map();
const ForgetMs = 20 * 60 * 1000;

// Answer: builds the { Code, Data } pair Server.js sends. Calls nothing.
function Answer(Code, Data) {
  return { Code: Code, Data: Data };
}

// LaunchAus: opens aus.exe in its own console window for the admin, passing the device id. Calls exec.
function LaunchAus(Id) {
  Launched.set(Id, Date.now());
  const AusPath = path.join(__dirname, "..", "build", "Server", "Auto-Update Service", "aus.exe");
  exec("start \"BiFrost Update\" \"" + AusPath + "\" " + Id);
}

// PushDone: forwards a locked update result to aus.exe (localhost /done). Calls http.request.
function PushDone(Id, Data) {
  const Req = http.request({ host: "127.0.0.1", port: AusPort, path: "/done", method: "POST" }, function (Res) { Res.resume(); });
  Req.on("error", function () {});
  Req.end(JSON.stringify({ Id: Id, Data: Data }));
}

// UpdateCheck: a Client asks about its version or reports a result (POST /updatecheck): NoUpdate, Pending, Denied, Accepted or Noted. Calls GetPassword, MakeKey, UnlockText, PushDone, GetVersion, PushUpdateRequest, GetRequest.
function UpdateCheck(Body) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id) || typeof Body.Data !== "string") {
    return Answer(400, { Error: "Bad request" });
  }
  const Password = GetPassword(Body.Id);
  if (Password === null) return Answer(404, { Error: "Unknown PC" });
  const Key = MakeKey(Password, Body.Id);
  const Version = UnlockText(Key, Body.Data);
  if (Version === null) return Answer(401, { Error: "Wrong lock" });
  if (Version.startsWith("Done ") || Version.startsWith("Failed ")) {
    if (Version.startsWith("Done ")) SetCurrentVersion(Body.Id, Version.slice(5));
    Launched.delete(Body.Id);
    Results.delete(Body.Id);
    PushDone(Body.Id, Body.Data);
    return Answer(200, { Status: "Noted" });
  }
  const Wanted = GetVersion(Body.Id);
  if (Wanted === "" || Version === Wanted) return Answer(200, { Status: "NoUpdate" });
  if (Launched.has(Body.Id) && Date.now() - Launched.get(Body.Id) > ForgetMs) {
    Launched.delete(Body.Id);
    Results.delete(Body.Id);
  }
  if (Results.has(Body.Id)) {
    const Result = Results.get(Body.Id);
    Results.delete(Body.Id);
    Launched.delete(Body.Id);
    if (Result.Accepted) return Answer(200, { Status: "Accepted", Data: Result.Data });
    return Answer(200, { Status: "Denied" });
  }
  if (Launched.has(Body.Id)) return Answer(200, { Status: "Pending" });
  const R = GetRequest(Body.Id);
  if (R && R.State === "Denied") {
    R.LastAsk = 0;
    return Answer(200, { Status: "Denied" });
  }
  PushUpdateRequest(Body.Id);
  return Answer(200, { Status: "Pending" });
}

// UpdateReady: aus.exe reports its result (POST /updateready, localhost only). Calls Results.set.
function UpdateReady(Body) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id)) return Answer(400, { Error: "Bad Id" });
  Results.set(Body.Id, { Accepted: Body.Accepted === true, Data: typeof Body.Data === "string" ? Body.Data : "" });
  return Answer(200, { Ok: true });
}

// UpdateFile: a Client asks for one update file by locked path (POST /updatefile), forwarded to aus.exe. Calls http.request.
function UpdateFile(Body, Done) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id) || typeof Body.Data !== "string") {
    return Done(Answer(400, { Error: "Bad request" }));
  }
  const Req = http.request({ host: "127.0.0.1", port: AusPort, path: "/file", method: "POST" }, function (Res) {
    let Text = "";
    Res.on("data", function (Chunk) { Text += Chunk; });
    Res.on("end", function () {
      try { Done(Answer(Res.statusCode, JSON.parse(Text))); }
      catch (E) { Done(Answer(502, { Error: "Bad reply from aus.exe" })); }
    });
  });
  Req.on("error", function () { Done(Answer(502, { Error: "aus.exe is not running" })); });
  Req.end(JSON.stringify({ Id: Body.Id, Data: Body.Data }));
}

// SetDeviceVersion: the admin sets the wanted version for one device id (POST /setversion). Calls SetVersion.
function SetDeviceVersion(Body) {
  if (typeof Body.Id !== "string" || !IdPattern.test(Body.Id)) return Answer(400, { Error: "Bad Id" });
  if (typeof Body.Version !== "string" || Body.Version.length < 1) return Answer(400, { Error: "Bad Version" });
  SetVersion(Body.Id, Body.Version);
  return Answer(200, { Ok: true });
}

module.exports = { UpdateCheck, UpdateReady, UpdateFile, SetDeviceVersion, LaunchAus };