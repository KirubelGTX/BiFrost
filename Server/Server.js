// Server.js
// Entry point of the BiFrost Server (built-in Node parts only). Listens on 127.0.0.1:8080 only. Admin password = env BiFrostAdminPassword (read by AdminLock.js). Ping is answered by PingWorker.js (port 8081).
// Open: POST /request, /answer (JoinLogic.js), /report (ReportLogic.js), /updatecheck, /updatefile, /updateready (localhost only), GET / (login page only), the /line WebSocket door (LineSocket.js, LineLogic.js).
// Locked: POST /api only. Every admin thing (page, requests, spots, accept, decline, release, move, order, setversion) goes inside it, locked with AES-256-GCM (AdminLock.js).
const http = require("http");
const path = require("path");
const { Worker } = require("worker_threads");
const { LoginHtml } = require("./UI/WebUI/LoginPage");
const { PageHtml } = require("./UI/WebUI/WebPage");
const { OpenMessage, LockReply } = require("./AdminLock");
const { AskJoin, AnswerJoin, AcceptJoin, DeclineJoin, ListRequests, ListSpots, ReleaseJoin, MoveJoin } = require("./JoinLogic");
const { Report } = require("./ReportLogic");
const { UpdateCheck, UpdateReady, UpdateFile, SetDeviceVersion, LaunchAus } = require("./UpdateLogic");
const { HandleUpgrade } = require("./LineSocket");
const { SendOrder } = require("./LineLogic");
const Port = 8080;
new Worker(path.join(__dirname, "PingWorker.js"));

// SendJson: writes a JSON reply with a status code. Calls Res.writeHead and Res.end.
function SendJson(Res, Code, Data) {
  Res.writeHead(Code, { "Content-Type": "application/json" });
  Res.end(JSON.stringify(Data));
}

// ReadBody: collects the request body (max 50000 chars) then calls Done(text). Calls Req.on.
function ReadBody(Req, Done) {
  let Text = "";
  Req.on("data", function (Chunk) {
    Text += Chunk;
    if (Text.length > 50000) Req.destroy();
  });
  Req.on("end", function () { Done(Text); });
}

// HandleJson: reads a JSON body, runs Work(Body) which answers { Code, Data }, sends it. Calls ReadBody, SendJson.
function HandleJson(Req, Res, Work) {
  ReadBody(Req, function (Text) {
    let Body;
    try { Body = JSON.parse(Text); } catch (E) { return SendJson(Res, 400, { Error: "Bad JSON" }); }
    if (!Body || typeof Body !== "object") return SendJson(Res, 400, { Error: "Bad JSON" });
    const Result = Work(Body);
    SendJson(Res, Result.Code, Result.Data);
  });
}

// Sync: wraps a plain Work(Body) that answers { Code, Data } into a route that answers through Done. Calls Work.
function Sync(Work) {
  return function (Body, Done) { Done(Work(Body)); };
}

// SendLocked: writes the locked reply { Code, Data } as hex text with HTTP 200. Calls LockReply, Res.writeHead, Res.end.
function SendLocked(Res, Code, Data) {
  Res.writeHead(200, { "Content-Type": "text/plain" });
  Res.end(LockReply(Code, Data));
}

// ApiRoutes: the locked admin routes, each gets (Body, Done) and answers Done({ Code, Data }). Calls PageHtml, ListRequests, ListSpots, DeclineJoin, ReleaseJoin, MoveJoin, SetDeviceVersion, AcceptJoin, LaunchAus, SendOrder.
const ApiRoutes = {
  "/page": function (Body, Done) { Done({ Code: 200, Data: { Html: PageHtml } }); },
  "/requests": function (Body, Done) { Done({ Code: 200, Data: ListRequests() }); },
  "/spots": function (Body, Done) { Done({ Code: 200, Data: ListSpots() }); },
  "/decline": Sync(DeclineJoin),
  "/release": Sync(ReleaseJoin),
  "/move": Sync(MoveJoin),
  "/setversion": Sync(SetDeviceVersion),
  "/accept": function (Body, Done) {
    const Result = AcceptJoin(Body);
    if (Result.Code === 200 && Result.Data.Kind === "Update") LaunchAus(Body.Id);
    Done(Result);
  },
  "/order": function (Body, Done) { SendOrder(Body.Id, Body.Want, Done); }
};

// HandleApi: the one admin door (POST /api), opens the locked message, runs its route, sends the locked reply. Calls ReadBody, OpenMessage, ApiRoutes, SendLocked, SendJson.
function HandleApi(Req, Res) {
  ReadBody(Req, function (Text) {
    const Opened = OpenMessage(Text);
    if (!Opened.Ok) return SendJson(Res, Opened.Reason === "Locked" ? 401 : 409, { Error: Opened.Reason });
    const Route = Opened.Data.Route;
    if (typeof Route !== "string" || !Object.prototype.hasOwnProperty.call(ApiRoutes, Route)) return SendLocked(Res, 404, { Error: "Not found" });
    const Body = Opened.Data.Body && typeof Opened.Data.Body === "object" ? Opened.Data.Body : {};
    ApiRoutes[Route](Body, function (Result) { SendLocked(Res, Result.Code, Result.Data); });
  });
}

// HandleUpdateFile: reads the body, asks UpdateFile to forward to aus.exe, sends its answer. Calls ReadBody, UpdateFile, SendJson.
function HandleUpdateFile(Req, Res) {
  ReadBody(Req, function (Text) {
    let Body;
    try { Body = JSON.parse(Text); } catch (E) { return SendJson(Res, 400, { Error: "Bad JSON" }); }
    if (!Body || typeof Body !== "object") return SendJson(Res, 400, { Error: "Bad JSON" });
    UpdateFile(Body, function (Result) { SendJson(Res, Result.Code, Result.Data); });
  });
}

// IsLocalhost: true when the request came from this same PC. Calls nothing.
function IsLocalhost(Req) {
  const From = Req.socket.remoteAddress;
  return From === "127.0.0.1" || From === "::1" || From === "::ffff:127.0.0.1";
}

// HandleUpdateReady: only accepted from 127.0.0.1 (aus.exe), else 404. Calls IsLocalhost, HandleJson, SendJson.
function HandleUpdateReady(Req, Res) {
  if (!IsLocalhost(Req)) return SendJson(Res, 404, { Error: "Not found" });
  HandleJson(Req, Res, UpdateReady);
}

// HandleRequest: routes each request to the right handler, admin things only through POST /api. Calls HandleApi, HandleJson, HandleUpdateFile, HandleUpdateReady, SendJson.
function HandleRequest(Req, Res) {
  if (Req.method === "POST" && Req.url === "/api") return HandleApi(Req, Res);
  if (Req.method === "POST" && Req.url === "/request") return HandleJson(Req, Res, AskJoin);
  if (Req.method === "POST" && Req.url === "/answer") return HandleJson(Req, Res, AnswerJoin);
  if (Req.method === "POST" && Req.url === "/report") return HandleJson(Req, Res, Report);
  if (Req.method === "POST" && Req.url === "/updatecheck") return HandleJson(Req, Res, UpdateCheck);
  if (Req.method === "POST" && Req.url === "/updatefile") return HandleUpdateFile(Req, Res);
  if (Req.method === "POST" && Req.url === "/updateready") return HandleUpdateReady(Req, Res);
  if (Req.method === "GET" && Req.url === "/") {
    Res.writeHead(200, { "Content-Type": "text/html; charset=utf-8" });
    return Res.end(LoginHtml);
  }
  SendJson(Res, 404, { Error: "Not found" });
}

const WebServer = http.createServer(HandleRequest);
WebServer.on("upgrade", HandleUpgrade);
WebServer.listen(Port, "127.0.0.1", function () {
  console.log("BiFrost Server running at http://127.0.0.1:" + Port);
});