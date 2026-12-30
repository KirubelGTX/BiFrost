// AdminLock.js
// Locks and unlocks every admin web message with AES-256-GCM (uses ServerCrypto.js).
// Key = password + fixed salt, made once at Server start. Browser makes the same key.
// A message must be fresh (under 15 s) and its random number must be new, else REJECTED.
const { MakeKey, LockText, UnlockText } = require("./ServerCrypto");
const FixedSalt = Buffer.from("BiFrost-Admin-Salt-v1-k7Q2xZ", "utf8").toString("hex");
const FreshMs = 15000;
const Seen = new Map();
const AdminPassword = process.env.BiFrostAdminPassword || "";
const Key = AdminPassword.length > 0 ? MakeKey(AdminPassword, FixedSalt) : null;

// ForgetOld: removes random numbers older than 15 s from the memory. Calls Seen.delete.
function ForgetOld(Now) {
  Seen.forEach(function (Time, Number) {
    if (Now - Time > FreshMs) Seen.delete(Number);
  });
}

// OpenMessage: unlocks one browser message and returns { Ok, Reason, Data } (Data = { Route, Body }). Calls UnlockText, ForgetOld, JSON.parse.
function OpenMessage(Hex) {
  if (!Key) return { Ok: false, Reason: "Locked" };
  const Text = UnlockText(Key, String(Hex));
  if (Text === null) return { Ok: false, Reason: "Locked" };
  let Message;
  try { Message = JSON.parse(Text); } catch (E) { return { Ok: false, Reason: "Locked" }; }
  if (!Message || typeof Message.Time !== "number" || typeof Message.Number !== "string" || Message.Number.length < 8) return { Ok: false, Reason: "Locked" };
  const Now = Date.now();
  if (Math.abs(Now - Message.Time) > FreshMs) return { Ok: false, Reason: "Rejected: too old" };
  ForgetOld(Now);
  if (Seen.has(Message.Number)) return { Ok: false, Reason: "Rejected: used before" };
  Seen.set(Message.Number, Now);
  return { Ok: true, Data: { Route: Message.Route, Body: Message.Body } };
}

// LockReply: locks a reply object as { Code, Data } for the browser. Calls LockText, JSON.stringify.
function LockReply(Code, Data) {
  return LockText(Key, JSON.stringify({ Code: Code, Data: Data }));
}

module.exports = { OpenMessage, LockReply };