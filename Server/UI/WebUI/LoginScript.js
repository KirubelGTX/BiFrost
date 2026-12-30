// LoginScript.js
// Browser code of the login page: the AES-256-GCM lock (same recipe as AdminLock.js) and the login steps.
// Sent inside the login page, the key stays in memory after login. Not run by the Server.
var FixedSalt = "BiFrost-Admin-Salt-v1-k7Q2xZ";
var Key = null;

// ToHex: turns bytes into hex text. Calls nothing.
function ToHex(Bytes) {
  var Out = "";
  for (var I = 0; I < Bytes.length; I++) Out += (Bytes[I] < 16 ? "0" : "") + Bytes[I].toString(16);
  return Out;
}

// FromHex: turns hex text into bytes. Calls parseInt.
function FromHex(Hex) {
  var Out = new Uint8Array(Hex.length / 2);
  for (var I = 0; I < Out.length; I++) Out[I] = parseInt(Hex.substr(I * 2, 2), 16);
  return Out;
}

// MakeKey: turns the typed password and the fixed salt into the AES key (PBKDF2-SHA256, 100000 rounds, same as the Server). Calls crypto.subtle.importKey, crypto.subtle.deriveKey.
function MakeKey(Password) {
  var Enc = new TextEncoder();
  return crypto.subtle.importKey("raw", Enc.encode(Password), "PBKDF2", false, ["deriveKey"]).then(function (Base) {
    return crypto.subtle.deriveKey({ name: "PBKDF2", salt: Enc.encode(FixedSalt), iterations: 100000, hash: "SHA-256" }, Base, { name: "AES-GCM", length: 256 }, false, ["encrypt", "decrypt"]);
  });
}

// LockMessage: locks { Route, Body, Time, Number } into hex of iv + locked bytes + tag. Calls crypto.getRandomValues, crypto.subtle.encrypt.
function LockMessage(Route, Body) {
  var Iv = crypto.getRandomValues(new Uint8Array(12));
  var Once = ToHex(crypto.getRandomValues(new Uint8Array(16)));
  var Text = JSON.stringify({ Route: Route, Body: Body, Time: Date.now(), Number: Once });
  return crypto.subtle.encrypt({ name: "AES-GCM", iv: Iv }, Key, new TextEncoder().encode(Text)).then(function (Locked) {
    return ToHex(Iv) + ToHex(new Uint8Array(Locked));
  });
}

// UnlockReply: unlocks the hex reply into { Code, Data }, or null when the lock is wrong. Calls FromHex, crypto.subtle.decrypt, JSON.parse.
function UnlockReply(Hex) {
  var All = FromHex(Hex);
  return crypto.subtle.decrypt({ name: "AES-GCM", iv: All.slice(0, 12) }, Key, All.slice(12)).then(function (Plain) {
    return JSON.parse(new TextDecoder().decode(Plain));
  }).catch(function () { return null; });
}

// CallApi: sends one locked message to /api and gives Done(Code, Data): 401 = wrong lock, 409 = rejected, 0 = no answer, the rest come from inside the locked reply. Calls LockMessage, fetch, UnlockReply.
function CallApi(Route, Body, Done) {
  LockMessage(Route, Body).then(function (Hex) {
    return fetch("/api", { method: "POST", body: Hex });
  }).then(function (R) {
    if (R.status !== 200) return R.json().then(function (Plain) { return { Code: R.status, Data: Plain }; });
    return R.text().then(UnlockReply).then(function (Reply) { return Reply || { Code: 401, Data: { Error: "Locked" } }; });
  }).then(function (Reply) {
    Done(Reply.Code, Reply.Data);
  }, function () {
    Done(0, { Error: "No answer from the Server" });
  });
}

// ShowPage: swaps the login page for the unlocked main page in this same window, so the key stays alive. Calls DOMParser, createElement.
function ShowPage(Html) {
  var Doc = new DOMParser().parseFromString(Html, "text/html");
  var Codes = [];
  Doc.querySelectorAll("script").forEach(function (S) { Codes.push(S.textContent); S.remove(); });
  document.title = Doc.title;
  document.head.querySelectorAll("style").forEach(function (S) { S.remove(); });
  Doc.querySelectorAll("style").forEach(function (S) {
    var Style = document.createElement("style");
    Style.textContent = S.textContent;
    document.head.appendChild(Style);
  });
  document.body.textContent = "";
  while (Doc.body.firstChild) document.body.appendChild(Doc.body.firstChild);
  Codes.forEach(function (Code) {
    var Tag = document.createElement("script");
    Tag.textContent = Code;
    document.body.appendChild(Tag);
  });
}

// Login: makes the key from the typed password, asks "/page" locked, shows the page on success. Calls MakeKey, CallApi, ShowPage.
function Login() {
  var Message = document.getElementById("LoginMessage");
  if (!window.crypto || !crypto.subtle) { Message.textContent = "This address is not secure, use https or localhost"; return; }
  Message.textContent = "";
  MakeKey(document.getElementById("Password").value).then(function (NewKey) {
    Key = NewKey;
    CallApi("/page", null, function (Code, Data) {
      if (Code === 200 && Data && Data.Html) return ShowPage(Data.Html);
      Key = null;
      if (Code === 401) Message.textContent = "Wrong password";
      else if (Code === 409) Message.textContent = "Server rejected the request (" + (Data && Data.Error) + ")";
      else Message.textContent = "Server said: " + (Data && Data.Error ? Data.Error : "no answer");
    });
  }, function () { Message.textContent = "Wrong password"; });
}