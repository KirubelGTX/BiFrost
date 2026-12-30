// RequestsView.js
// The big room boxes (home screen), the Room 1 and Room 2 maps, the Requests slide-in panel and the live spot popup (hotspot report + On/Off switch) of the web page.
// Accept flow and right-click Move run on one Mode (Idle, Picking, Password, Waiting, Moving). Not Idle = requests are greyed out.
// Names from Clients go through textContent, so a nasty name cannot inject code.
const Fs = require("fs");
const Path = require("path");
// RequestsStyle: the CSS text read from RequestsStyle.css once at Server start. Calls fs.readFileSync.
const RequestsStyle = Fs.readFileSync(Path.join(__dirname, "RequestsStyle.css"), "utf8");
// RequestsHtml: the panel div read from RequestsHtml.html once at Server start. Calls fs.readFileSync.
const RequestsHtml = Fs.readFileSync(Path.join(__dirname, "RequestsHtml.html"), "utf8");

const RequestsScript = `
var Stage = "";
var LastMap = "";
var LastList = "";
var Asking = null;
var Picked = null;
var Mode = "Idle";
var SpotView = null;
var RoomOpen = "";
var Moving = null;

// El: makes one element with optional text and class. Calls createElement.
function El(Tag, Text, Class) {
  var E = document.createElement(Tag);
  if (Text) E.textContent = Text;
  if (Class) E.className = Class;
  return E;
}

// Btn: makes a button that runs Action when clicked. Calls El.
function Btn(Text, Action, Class) {
  var B = El("button", Text, Class || "BtnPlain");
  B.onclick = Action;
  return B;
}

// DrawMainMap: asks /spots, draws the room boxes (home) or the open room map with a Back button, refreshes the open spot popup, syncs Mode with Held (Idle and Waiting), then puts the banner back. Calls AdminCall, getElementById, DrawRooms, Btn, DrawSpot, UpdateOpenSpot, ShowBanner.
function DrawMainMap() {
  AdminCall("/spots", null, function (Ok, Data) {
    var Area = document.getElementById("MapArea");
    if (!Area) return;
    if (!Ok || !Data || !Data.Layout) {
      Area.textContent = "Could not load map. Server said: " + (Data && Data.Error ? Data.Error : "Unknown error");
      return;
    }
    var Seen = JSON.stringify([RoomOpen, Data.Layout, Data.Spots, Data.Held], function (K, V) { return K === "LastReport" ? undefined : V; });
    if (Seen !== LastMap || !Area.querySelector(".Map, .Rooms")) {
      LastMap = Seen;
      Area.textContent = "";
      if (RoomOpen === "") DrawRooms(Area);
      else {
      var Head = El("h3", RoomOpen === "R2" ? "Room 2" : "Room 1", "");
      Head.style.cssText = "font-size:13px;font-weight:500;color:#8a90a0;margin:0 0 10px;text-transform:uppercase;letter-spacing:1px;";
      Area.appendChild(Btn("← Back", function () { RoomOpen = ""; DrawMainMap(); }));
      Area.appendChild(Head);
      var Grid = El("div", "", RoomOpen === "R2" ? "Map2" : "Map");
      (RoomOpen === "R2" ? Data.Layout2 : Data.Layout).forEach(function (S) { DrawSpot(Grid, S, Data); });
      Area.appendChild(Grid);
      }
    }
    UpdateOpenSpot(Data);
    if (Mode === "Idle" && Data.Held.length > 0) Mode = "Waiting";
    if (Mode === "Waiting" && Data.Held.length === 0) Mode = "Idle";
    ShowBanner();
  });
}

// DrawRooms: draws the 5 big room boxes, Rooms 1 and 2 open their maps, Rooms 3-5 are locked. Calls El, DrawMainMap.
function DrawRooms(Area) {
  var Row = El("div", "", "Rooms");
  for (var N = 1; N <= 5; N++) {
    var Open = N <= 2;
    var Box = El("div", "", Open ? "Room" : "Room RoomLocked");
    Box.appendChild(El("div", "Room " + N));
    if (!Open) Box.appendChild(El("div", "🔒"));
    if (Open) Box.onclick = (function (Num) { return function () { RoomOpen = "R" + Num; DrawMainMap(); }; })(N);
    Row.appendChild(Box);
  }
  Area.appendChild(Row);
}

// DrawSpot: draws one spot box (free, held, online, offline), its click and right-click handlers. Calls El, AddTooltip, ShowSpotInfo, ShowMoveMenu, DrawPassword, DoMove.
function DrawSpot(Grid, S, Data) {
  var Saved = Data.Spots[S.Id];
  var Held = Data.Held.indexOf(S.Id) >= 0;
  var Look = "Spot" + (S.Span ? " Wide" : (S.Tall ? " Tall" : ""));
  if (Saved) Look += Saved.Online ? " SpotOn" : " SpotOff";
  else if (Held) Look += " SpotHeld";
  else Look += " SpotFree";
  var Box = El("div", "", Look);
  Box.style.gridRow = S.Row;
  Box.style.gridColumn = RoomOpen === "R2" ? (S.Span ? S.Col + " / span " + S.Span : (S.Col >= 5 ? S.Col + 1 : S.Col)) : (S.Col >= 3 ? (S.Col + 1) : S.Col);
  Box.appendChild(El("div", S.Id, "SpotId"));
  if (Saved) {
    var NameLine = El("div", "", "SpotName");
    var Dot = El("span", "", "Dot " + (Saved.Online ? "DotOn" : "DotOff"));
    NameLine.appendChild(Dot);
    NameLine.appendChild(document.createTextNode(Saved.Name));
    Box.appendChild(NameLine);
    Box.onclick = function (E) { if (Mode !== "Moving") ShowSpotInfo(S.Id, Saved, E); };
    Box.oncontextmenu = function (E) { E.preventDefault(); if (Mode === "Idle" || Mode === "Waiting") ShowMoveMenu(S.Id, Saved, E); };
  } else if (Held) {
    Box.appendChild(El("div", "waiting...", "SpotName"));
  } else {
    Box.appendChild(El("div", "free", "SpotName"));
    Box.onmouseenter = function (E) { AddTooltip("Free spot", E); };
    Box.onmouseleave = RemoveTooltip;
    Box.onclick = function () {
      if (Mode === "Picking" && Picked) DrawPassword(S.Id);
      if (Mode === "Moving" && Moving) DoMove(S.Id);
    };
  }
  Grid.appendChild(Box);
}

// ShowMoveMenu: shows a small right-click menu with one item Move next to the mouse, any click removes it. Calls RemoveMoveMenu, El, StartMove.
function ShowMoveMenu(SpotId, Saved, E) {
  RemoveMoveMenu();
  var M = El("div", "", "CtxMenu");
  M.id = "CtxMenu";
  M.style.left = E.clientX + "px";
  M.style.top = E.clientY + "px";
  var Item = El("div", "Move", "CtxItem");
  Item.onclick = function () { StartMove(SpotId, Saved); };
  M.appendChild(Item);
  document.body.appendChild(M);
  setTimeout(function () { document.addEventListener("click", RemoveMoveMenu, { once: true }); }, 0);
}

// RemoveMoveMenu: removes the right-click menu if shown. Calls getElementById.
function RemoveMoveMenu() {
  var M = document.getElementById("CtxMenu");
  if (M) M.remove();
}

// StartMove: sets Mode to Moving for this PC, closes its popup, shows the banner. Calls RemoveModal, ShowBanner.
function StartMove(SpotId, Saved) {
  Moving = { From: SpotId, Name: Saved.Name };
  Mode = "Moving";
  RemoveModal();
  ShowBanner();
}

// DoMove: sends the move to the chosen free spot, on success back to Idle and redraws, on error shows the reason in the banner. Calls AdminCall, ShowBanner, DrawMainMap, getElementById, El.
function DoMove(To) {
  AdminCall("/move", { From: Moving.From, To: To }, function (Ok, Data) {
    if (!Ok) {
      var Area = document.getElementById("MapArea");
      var Old = document.getElementById("AcceptBanner");
      if (Old) Old.remove();
      var B = El("div", "Move failed: " + (Data.Error || "Error"), "Note");
      B.id = "AcceptBanner";
      if (Area) Area.prepend(B);
      return;
    }
    Moving = null;
    Mode = "Idle";
    ShowBanner();
    DrawMainMap();
  });
}

// CancelMove: leaves Moving mode and removes the banner. Calls ShowBanner.
function CancelMove() {
  Moving = null;
  Mode = "Idle";
  ShowBanner();
}

// ShowBanner: puts the banner for the current Mode at the top of the map, removes it when Idle. Calls getElementById, El.
function ShowBanner() {
  var Old = document.getElementById("AcceptBanner");
  if (Old) Old.remove();
  var Area = document.getElementById("MapArea");
  if (Mode === "Idle" || !Area) return;
  var Name = Picked ? Picked.Name : "";
  var Text = "A PC is answering the password, please wait";
  if (Mode === "Picking") Text = (RoomOpen === "" ? "Open a room, then click a free spot to place " : "Click a free spot on the map to place ") + Name;
  if (Mode === "Password") Text = "Typing the password for " + Name;
  if (Mode === "Moving") Text = "Click a free spot in any room to move " + Moving.Name + " (use Back or the room boxes to switch rooms)";
  var B = El("div", Text, "Note");
  B.id = "AcceptBanner";
  if (Mode === "Moving") B.appendChild(Btn("Cancel", CancelMove));
  Area.prepend(B);
}

// AddTooltip: shows a small tooltip near the mouse. Calls createElement, appendChild.
function AddTooltip(Text, E) {
  RemoveTooltip();
  var T = El("div", Text, "Tooltip");
  T.id = "Tooltip";
  T.style.left = (E.clientX + 12) + "px";
  T.style.top = (E.clientY + 12) + "px";
  document.body.appendChild(T);
}

// RemoveTooltip: removes the tooltip if one is shown. Calls getElementById.
function RemoveTooltip() {
  var T = document.getElementById("Tooltip");
  if (T) T.remove();
}

// ShowSpotInfo: opens the live spot popup (refreshed with the map) with the hotspot report, the On/Off switch and a remove button. Calls El, Btn, AdminCall, RemoveModal, UpdateSpotView, DrawMainMap.
function ShowSpotInfo(SpotId, Saved, E) {
  RemoveModal();
  var Back = El("div", "", "Modal");
  Back.onclick = function (Ev) { if (Ev.target === Back) RemoveModal(); };
  Back.id = "SpotModal";
  var Box = El("div", "", "ModalBox");
  var V = { SpotId: SpotId, Id: Saved.Id, Saved: Saved, Seen: "", Forced: "", ForcedReport: "", Loading: false, Shown: false, Pass: "" };
  V.Title = El("h3");
  V.OnlineLine = El("div", "", "Small");
  V.StateLine = El("div", "", "Small");
  V.ReportLine = El("div", "", "Small");
  V.SsidLine = El("div", "", "Small");
  V.UpdaterLine = El("div", "", "Small");
  V.PassLine = El("div", "", "Small");
  V.PassText = El("span");
  V.PassLine.appendChild(V.PassText);
  V.PassLine.appendChild(Btn("Show", function (Ev) {
    V.Shown = !V.Shown;
    V.PassText.textContent = "Hotspot password: " + (V.Shown ? V.Pass : "••••••");
    Ev.target.textContent = V.Shown ? "Hide" : "Show";
  }));
  V.VersionLine = El("div", "", "Small");
  V.VersionText = El("span");
  V.VersionLine.appendChild(V.VersionText);
  V.VersionLine.appendChild(Btn("✎", function () {
    DrawVersionEdit(V);
  }));
  var SwitchRow = El("div", "", "SwitchRow");
  var Wrap = El("label", "", "Switch");
  V.Check = El("input");
  V.Check.type = "checkbox";
  V.Check.onchange = function () { SendSpotOrder(V.Check.checked ? "On" : "Off"); };
  Wrap.appendChild(V.Check);
  Wrap.appendChild(El("span", "", "Slider"));
  V.ResultLine = El("span", "", "Small");
  SwitchRow.appendChild(V.StateLine);
  SwitchRow.appendChild(Wrap);
  SwitchRow.appendChild(V.ResultLine);
  [V.Title, V.OnlineLine, SwitchRow, V.ReportLine, V.SsidLine, V.PassLine, V.UpdaterLine, V.VersionLine].forEach(function (Part) { Box.appendChild(Part); });
  var Row = El("div", "", "");
  Row.appendChild(Btn("Remove from spot", function () {
    AdminCall("/release", { Spot: SpotId }, function (Ok) {
      if (!Ok) return;
      RemoveModal();
      DrawMainMap();
    });
  }, "BtnDanger"));
  Row.appendChild(Btn("Close", RemoveModal));
  Box.appendChild(Row);
  Back.appendChild(Box);
  document.body.appendChild(Back);
  SpotView = V;
  UpdateSpotView(Saved);
}

// SpotLook: the hotspot state the popup shows, the ordered one right after a Succeed until a newer report arrives. Calls nothing.
function SpotLook(Saved) {
  if (SpotView.Forced !== "" && Saved.LastReport === SpotView.ForcedReport) return SpotView.Forced;
  SpotView.Forced = "";
  return Saved.State;
}

// UpdateSpotView: fills the open popup from fresh spot data (version shows updated or pending), the switch is alive only when online, not loading and the state is On or Off. Calls SpotLook.
function UpdateSpotView(Saved) {
  var V = SpotView;
  V.Saved = Saved;
  V.Seen = Saved.LastReport;
  var Look = SpotLook(Saved);
  var HasReport = !!Saved.LastReport;
  V.Pass = Saved.Password;
  V.Title.textContent = Saved.Name + " — " + V.SpotId;
  V.OnlineLine.textContent = Saved.Online ? "Online" : "Offline";
  V.StateLine.textContent = HasReport ? "Hotspot: " + Look : "no report yet";
  V.ReportLine.textContent = HasReport ? "Last report: " + new Date(Saved.LastReport).toLocaleString() : "";
  V.SsidLine.textContent = HasReport ? "Hotspot name: " + Saved.Ssid : "";
  V.PassText.textContent = "Hotspot password: " + (V.Shown ? V.Pass : "••••••");
  var Status = !Saved.Version || !Saved.CurrentVersion ? "" : (Saved.Version === Saved.CurrentVersion ? " - updated" : " - pending (PC has " + Saved.CurrentVersion + ")");
  V.VersionText.textContent = "Version: " + (Saved.Version || "(none set)") + Status;
  V.UpdaterLine.textContent = "Updater status: " + (Saved.Updater || "unknown");
  V.PassLine.style.display = HasReport ? "" : "none";
  V.ReportLine.style.display = HasReport ? "" : "none";
  V.SsidLine.style.display = HasReport ? "" : "none";
  V.Check.disabled = V.Loading || !Saved.Online || (Look !== "On" && Look !== "Off");
  if (!V.Loading) V.Check.checked = Look === "On";
}

// DrawVersionEdit: swaps the version line for a text input + Save button, posts the new value on Save. Calls El, Btn, AdminCall, UpdateSpotView.
function DrawVersionEdit(V) {
  V.VersionLine.textContent = "";
  var Input = El("input");
  Input.type = "text";
  Input.value = V.Saved.Version || "";
  var SaveBtn = Btn("Save", function () {
    AdminCall("/setversion", { Id: V.Id, Version: Input.value }, function (Ok) {
      if (!Ok) return;
      V.Saved.Version = Input.value;
      V.VersionLine.textContent = "";
      V.VersionLine.appendChild(V.VersionText);
      V.VersionLine.appendChild(Btn("✎", function () { DrawVersionEdit(V); }));
      V.VersionText.textContent = "Version: " + (V.Saved.Version || "(none set)");
    });
  }, "BtnGreen");
  V.VersionLine.appendChild(Input);
  V.VersionLine.appendChild(SaveBtn);
}

// SendSpotOrder: sends On or Off for this popup's PC, shows Loading until Succeed, Failed or 10 s, then the result. Calls AdminCall, UpdateSpotView.
function SendSpotOrder(Want) {
  var V = SpotView;
  V.Loading = true;
  V.Check.disabled = true;
  V.ResultLine.textContent = "Loading...";
  AdminCall("/order", { Id: V.Id, Want: Want }, function (Ok, Data) {
    if (SpotView !== V) return;
    V.Loading = false;
    var Good = Ok && Data && Data.Result === "Succeed";
    if (Good) { V.Forced = Want; V.ForcedReport = V.Seen; }
    V.ResultLine.textContent = Good ? "Succeed" : "Failed: " + ((Data && (Data.Reason || Data.Error)) || "no reason");
    UpdateSpotView(V.Saved);
  });
}

// UpdateOpenSpot: refreshes the open spot popup from the map data, closes it when its spot is gone or another PC took it. Calls RemoveModal, UpdateSpotView.
function UpdateOpenSpot(Data) {
  if (!SpotView) return;
  var Saved = Data.Spots[SpotView.SpotId];
  if (!Saved || Saved.Id !== SpotView.Id) return RemoveModal();
  UpdateSpotView(Saved);
}

// RemoveModal: closes the spot popup and forgets its live data. Calls getElementById.
function RemoveModal() {
  SpotView = null;
  var M = document.getElementById("SpotModal");
  if (M) M.remove();
}

// OpenRequests: opens the Requests slide-in panel on the list. Calls getElementById, ShowList.
function OpenRequests() {
  document.getElementById("RequestsPanel").classList.add("Open");
  ShowList();
}

// ClosePanel: closes the Requests panel and cancels Picking. Calls getElementById, ShowBanner.
function ClosePanel() {
  var P = document.getElementById("RequestsPanel");
  if (P) P.classList.remove("Open");
  if (Mode === "Picking") Mode = "Idle";
  Picked = null;
  ShowBanner();
}

// ShowList: leaves the Accept screen and forces a fresh list. Calls DrawRequests.
function ShowList() {
  Asking = null;
  LastList = "";
  DrawRequests();
}

// PanelBox: empties the Requests panel, adds a close X and returns the inner area. Calls getElementById, El.
function PanelBox() {
  var P = document.getElementById("RequestsPanel");
  P.textContent = "";
  var X = El("div", "×", "Close");
  X.onclick = ClosePanel;
  P.appendChild(X);
  return P;
}

// DrawRequests: asks /requests, updates the badge, redraws the open panel only on change or when the asked request is gone. Calls AdminCall, UpdateBadge, PanelBox, El, DrawAsk.
function DrawRequests() {
  AdminCall("/requests", null, function (Ok, Data) {
    if (!Ok) return;
    UpdateBadge(Data.Requests.length);
    if (!document.getElementById("RequestsPanel").classList.contains("Open")) return;
    if (Asking !== null && Data.Requests.some(function (R) { return R.Id === Asking; })) return;
    var Seen = JSON.stringify([Data, Mode]);
    if (Asking === null && Seen === LastList) return;
    Asking = null;
    LastList = Seen;
    var P = PanelBox();
    P.appendChild(El("h3", "Requests"));
    Data.Notes.forEach(function (N) { P.appendChild(El("div", N, "Note")); });
    if (Data.Requests.length === 0) P.appendChild(El("div", "No request available.", "Small"));
    Data.Requests.forEach(function (R) {
      var Row = El("div", (R.Kind === "Update" ? "Update request: " : "") + R.Name, Mode === "Idle" ? "ReqRow" : "ReqRow ReqBlocked");
      if (Mode === "Idle") Row.onclick = function () { DrawAsk(R); };
      P.appendChild(Row);
    });
  });
}

// UpdateBadge: shows the waiting count on the Requests button. Calls getElementById.
function UpdateBadge(N) {
  var B = document.getElementById("ReqBadge");
  if (!B) return;
  if (N > 0) { B.style.display = ""; B.textContent = N; }
  else B.style.display = "none";
}

// DrawAsk: shows Accept and Decline for one waiting PC (update requests accept right away, no spot), both greyed out unless Mode is Idle. Calls PanelBox, El, Btn, AdminCall, ShowList, EnterAcceptMode.
function DrawAsk(R) {
  Picked = R;
  Asking = R.Id;
  var P = PanelBox();
  var IsUpdate = R.Kind === "Update";
  P.appendChild(El("h3", "Accept the " + (IsUpdate ? "update " : "") + "request from " + R.Name + "?"));
  var AcceptBtn = Btn("Accept", IsUpdate ? function () {
    AdminCall("/accept", { Id: R.Id }, function (Ok, Data) {
      if (Ok) return ShowList();
      P.appendChild(El("div", Data.Error || "Error", "Note"));
    });
  } : EnterAcceptMode, "BtnGreen");
  AcceptBtn.disabled = Mode !== "Idle";
  P.appendChild(AcceptBtn);
  var DeclineBtn = Btn("Decline", function () {
    AdminCall("/decline", { Id: R.Id }, function () { ShowList(); });
  }, "BtnDanger");
  DeclineBtn.disabled = Mode !== "Idle";
  P.appendChild(DeclineBtn);
  P.appendChild(Btn("Back", ShowList));
}

// EnterAcceptMode: hides the panel and sets Mode to Picking so a free spot click will accept. Calls getElementById, ShowBanner.
function EnterAcceptMode() {
  Mode = "Picking";
  Asking = null;
  document.getElementById("RequestsPanel").classList.remove("Open");
  ShowBanner();
}

// DrawPassword: sets Mode to Password, asks for this PC's password, sends the accept, then sets Mode to Waiting. Calls El, Btn, AdminCall, ShowBanner, DrawMainMap, DrawRequests.
function DrawPassword(SpotId) {
  Mode = "Password";
  ShowBanner();
  RemoveModal();
  var Back = El("div", "", "Modal");
  var Box = El("div", "", "ModalBox");
  Back.id = "SpotModal";
  Box.appendChild(El("h3", Picked.Name + " goes to " + SpotId));
  var Input = El("input");
  Input.type = "password";
  Input.placeholder = "Password for this PC (4+ chars)";
  var Message = El("div", "", "Note");
  Box.appendChild(Input);
  var Row = El("div", "", "");
  Row.appendChild(Btn("Confirm", function () {
    if (Input.value.length < 4) { Message.textContent = "At least 4 characters"; return; }
    var Typed = Input.value;
    AdminCall("/accept", { Id: Picked.Id, Spot: SpotId, Password: Typed }, function (Ok, Data) {
      if (!Ok) { Message.textContent = Data.Error || "Error"; return; }
      Mode = "Waiting";
      Picked = null;
      ShowBanner();
      RemoveModal();
      DrawMainMap();
      DrawRequests();
    });
  }, "BtnGreen"));
  Row.appendChild(Btn("Cancel", function () {
    Mode = "Idle";
    Picked = null;
    ShowBanner();
    RemoveModal();
  }));
  Box.appendChild(Row);
  Box.appendChild(Message);
  Back.appendChild(Box);
  document.body.appendChild(Back);
  Input.focus();
}

// AdminCall: sends one locked call to the one door /api (CallApi in LoginScript.js) and gives Ok + Data to Done, a wrong lock (401) goes back to login, a rejected message (409) says so. Calls CallApi, LockPage.
function AdminCall(Url, Body, Done) {
  CallApi(Url, Body, function (Code, Data) {
    if (Code === 401) return LockPage();
    if (Code === 409) Data = { Error: "Server rejected the request (" + Data.Error + ")" };
    Done(Code >= 200 && Code < 300, Data);
  });
}
`;

module.exports = { RequestsStyle, RequestsHtml, RequestsScript };