// LineLogic.js
// The brain of the PC lines: who is on a line, sending an order, waiting for the answer (10 s).
// Every message is { Id, Data } locked like /report (key = PC password + device id as salt).
// First message of a line must be a good locked hello. Answers only count for the exact PC and tag we wait for.
const crypto = require("crypto");
const { GetPassword } = require("./CredentialStore");
const { MakeKey, LockText, UnlockText } = require("./ServerCrypto");
const IdPattern = /^[0-9a-f]{32}$/;
const WaitMs = 10000;
const Lines = new Map();
const Waiting = new Map();

// AcceptHello: marks the line as this PC and closes an older line of the same PC. Calls Line.Close.
function AcceptHello(Line, Id) {
  const Old = Lines.get(Id);
  Line.Id = Id;
  Lines.set(Id, Line);
  if (Old && Old !== Line) Old.Close();
}

// TakeAnswer: finishes the waiting order when the PC and tag match, else ignores it. Calls clearTimeout, Wait.Done.
function TakeAnswer(Id, Info) {
  const Wait = Waiting.get(Id);
  if (!Wait || Info.Tag !== Wait.Tag) return;
  if (Info.Result !== "Succeed" && Info.Result !== "Failed") return;
  clearTimeout(Wait.Timer);
  Waiting.delete(Id);
  Wait.Done({ Code: 200, Data: { Result: Info.Result } });
}

// OnLineMessage: unlocks one PC message and runs it (Hello or Answer), closes the line when anything is wrong. Calls GetPassword, MakeKey, UnlockText, AcceptHello, TakeAnswer.
function OnLineMessage(Line, Text) {
  let Body;
  try { Body = JSON.parse(Text); } catch (E) { return Line.Close(); }
  if (!Body || typeof Body.Id !== "string" || !IdPattern.test(Body.Id) || typeof Body.Data !== "string") return Line.Close();
  if (Line.Id !== null && Line.Id !== Body.Id) return Line.Close();
  const Password = GetPassword(Body.Id);
  if (Password === null) return Line.Close();
  const Plain = UnlockText(MakeKey(Password, Body.Id), Body.Data);
  if (Plain === null) return Line.Close();
  let Info;
  try { Info = JSON.parse(Plain); } catch (E) { return Line.Close(); }
  if (!Info || typeof Info.Type !== "string") return Line.Close();
  if (Info.Type === "Hello") return AcceptHello(Line, Body.Id);
  if (Info.Type === "Answer" && Line.Id !== null) return TakeAnswer(Body.Id, Info);
  Line.Close();
}

// OnLineGone: forgets a line that closed (only if it is still the PC's current line). Calls Lines.delete.
function OnLineGone(Line) {
  if (Line.Id !== null && Lines.get(Line.Id) === Line) Lines.delete(Line.Id);
}

// SendOrder: locks On/Off with a random tag, sends it on the PC's line, answers Done({ Code, Data }) on Succeed, Failed or 10 s silence. Calls GetPassword, LockText, MakeKey, Line.Send.
function SendOrder(Id, Want, Done) {
  if (typeof Id !== "string" || !IdPattern.test(Id) || (Want !== "On" && Want !== "Off")) {
    return Done({ Code: 400, Data: { Error: "Bad order" } });
  }
  const Line = Lines.get(Id);
  const Password = GetPassword(Id);
  if (!Line || Password === null) return Done({ Code: 200, Data: { Result: "Failed", Reason: "PC not on the line" } });
  if (Waiting.has(Id)) return Done({ Code: 200, Data: { Result: "Failed", Reason: "Busy" } });
  const Tag = crypto.randomBytes(8).toString("hex");
  const Timer = setTimeout(function () {
    Waiting.delete(Id);
    Done({ Code: 200, Data: { Result: "Failed", Reason: "No answer in 10 seconds" } });
  }, WaitMs);
  Waiting.set(Id, { Tag: Tag, Done: Done, Timer: Timer });
  const Plain = JSON.stringify({ Type: "Order", Tag: Tag, Want: Want });
  Line.Send(JSON.stringify({ Id: Id, Data: LockText(MakeKey(Password, Id), Plain) }));
}

module.exports = { OnLineMessage, OnLineGone, SendOrder };