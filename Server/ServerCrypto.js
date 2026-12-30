// ServerCrypto.js
// Lock and unlock helpers for the join talk, the report, the line and the admin web page, built-in node crypto only.
// Key = PBKDF2-SHA256 (100000 rounds) of the password and a random salt. Lock = AES-256-GCM.
// A locked text is hex of: 12 byte iv, locked bytes, 16 byte tag. The Client does the same with Windows BCrypt.
const crypto = require("crypto");
const Rounds = 100000;

// MakeKey: turns a password and a salt (hex) into a 32 byte key. Calls crypto.pbkdf2Sync.
function MakeKey(Password, SaltHex) {
  return crypto.pbkdf2Sync(Password, Buffer.from(SaltHex, "hex"), Rounds, 32, "sha256");
}

// LockText: locks a text with the key and returns hex of iv + locked bytes + tag. Calls crypto.randomBytes, crypto.createCipheriv.
function LockText(Key, Text) {
  const Iv = crypto.randomBytes(12);
  const Cipher = crypto.createCipheriv("aes-256-gcm", Key, Iv);
  const Locked = Buffer.concat([Cipher.update(Text, "utf8"), Cipher.final()]);
  return Buffer.concat([Iv, Locked, Cipher.getAuthTag()]).toString("hex");
}

// UnlockText: unlocks hex made by LockText, returns the text or null when the key or data is wrong. Calls crypto.createDecipheriv.
function UnlockText(Key, Hex) {
  try {
    const All = Buffer.from(Hex, "hex");
    if (All.length < 28) return null;
    const Decipher = crypto.createDecipheriv("aes-256-gcm", Key, All.subarray(0, 12));
    Decipher.setAuthTag(All.subarray(All.length - 16));
    return Buffer.concat([Decipher.update(All.subarray(12, All.length - 16)), Decipher.final()]).toString("utf8");
  } catch (E) {
    return null;
  }
}

// RandomWord: returns 8 random lowercase letters for the challenge. Calls crypto.randomInt.
function RandomWord() {
  let Word = "";
  for (let I = 0; I < 8; I++) Word += String.fromCharCode(97 + crypto.randomInt(26));
  return Word;
}

module.exports = { MakeKey, LockText, UnlockText, RandomWord };