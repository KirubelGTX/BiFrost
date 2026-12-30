// LineSocket.js
// The WebSocket door /line on the main web server (built-in node parts only).
// Does the handshake, reads PC frames (masked, split, long), sends text frames, pings every 25 s, closes silent lines.
// Whole texts go to LineLogic.js. This file knows nothing about locks or orders.
const crypto = require("crypto");
const { OnLineMessage, OnLineGone } = require("./LineLogic");
const MaxText = 50000;
const HelloMs = 10000;
const PingMs = 25000;

// MakeAcceptKey: builds the handshake answer key from the PC's key. Calls crypto.createHash.
function MakeAcceptKey(ClientKey) {
  return crypto.createHash("sha1").update(ClientKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64");
}

// MakeFrame: wraps bytes into one unmasked WebSocket frame (server to PC). Calls Buffer.
function MakeFrame(Opcode, Body) {
  let Head;
  if (Body.length < 126) {
    Head = Buffer.from([0x80 | Opcode, Body.length]);
  } else if (Body.length < 65536) {
    Head = Buffer.alloc(4);
    Head[0] = 0x80 | Opcode;
    Head[1] = 126;
    Head.writeUInt16BE(Body.length, 2);
  } else {
    Head = Buffer.alloc(10);
    Head[0] = 0x80 | Opcode;
    Head[1] = 127;
    Head.writeUInt32BE(0, 2);
    Head.writeUInt32BE(Body.length, 6);
  }
  return Buffer.concat([Head, Body]);
}

// ReadFrame: reads one masked frame from the front of Data, null when not complete yet, { Bad } when broken. Calls Buffer.
function ReadFrame(Data) {
  if (Data.length < 2) return null;
  const Fin = (Data[0] & 0x80) !== 0;
  const Opcode = Data[0] & 0x0f;
  const Masked = (Data[1] & 0x80) !== 0;
  let Length = Data[1] & 0x7f;
  let Offset = 2;
  if (Length === 126) {
    if (Data.length < 4) return null;
    Length = Data.readUInt16BE(2);
    Offset = 4;
  } else if (Length === 127) {
    if (Data.length < 10) return null;
    if (Data.readUInt32BE(2) !== 0) return { Bad: true };
    Length = Data.readUInt32BE(6);
    Offset = 10;
  }
  if (!Masked || Length > MaxText) return { Bad: true };
  if (Data.length < Offset + 4 + Length) return null;
  const Mask = Data.subarray(Offset, Offset + 4);
  const Payload = Buffer.alloc(Length);
  for (let I = 0; I < Length; I++) Payload[I] = Data[Offset + 4 + I] ^ Mask[I % 4];
  return { Fin: Fin, Opcode: Opcode, Payload: Payload, Used: Offset + 4 + Length };
}

// HandleUpgrade: accepts a PC line on /line, feeds whole texts to LineLogic, closes a line with no hello in 10 s, pings every 25 s and drops a dead line. Calls MakeAcceptKey, MakeFrame, ReadFrame, OnLineMessage, OnLineGone, setTimeout, setInterval.
function HandleUpgrade(Req, Socket) {
  const Key = Req.headers["sec-websocket-key"];
  if (Req.url !== "/line" || typeof Key !== "string") return Socket.destroy();
  Socket.write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + MakeAcceptKey(Key) + "\r\n\r\n");
  let Pending = Buffer.alloc(0);
  let Parts = [];
  let Alive = true;
  const Line = {
    Id: null,
    Send: function (Text) { Socket.write(MakeFrame(1, Buffer.from(Text, "utf8"))); },
    Close: function () { Socket.write(MakeFrame(8, Buffer.alloc(0)), function () { Socket.destroy(); }); }
  };
  Socket.on("data", function (Chunk) {
    Alive = true;
    Pending = Buffer.concat([Pending, Chunk]);
    while (true) {
      const Frame = ReadFrame(Pending);
      if (Frame === null) return;
      if (Frame.Bad) return Socket.destroy();
      Pending = Pending.subarray(Frame.Used);
      if (Frame.Opcode === 8) return Line.Close();
      if (Frame.Opcode === 9) { Socket.write(MakeFrame(10, Frame.Payload)); continue; }
      if (Frame.Opcode === 10) continue;
      if (Frame.Opcode !== 0 && Frame.Opcode !== 1) return Socket.destroy();
      Parts.push(Frame.Payload);
      if (Buffer.concat(Parts).length > MaxText) return Socket.destroy();
      if (Frame.Fin) {
        const Text = Buffer.concat(Parts).toString("utf8");
        Parts = [];
        OnLineMessage(Line, Text);
      }
    }
  });
  const HelloTimer = setTimeout(function () { if (Line.Id === null) Line.Close(); }, HelloMs);
  const PingTimer = setInterval(function () {
    if (!Alive) return Socket.destroy();
    Alive = false;
    Socket.write(MakeFrame(9, Buffer.alloc(0)));
  }, PingMs);
  Socket.on("error", function () {});
  Socket.on("close", function () {
    clearTimeout(HelloTimer);
    clearInterval(PingTimer);
    OnLineGone(Line);
  });
}

module.exports = { HandleUpgrade };