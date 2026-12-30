// ClientCrypto.h
// Lock and unlock helpers for the join talk, using only Windows' own BCrypt (no install, no admin).
// Key = PBKDF2-SHA256 (100000 rounds) of the password and the Server's salt. Lock = AES-256-GCM.
// A locked text is hex of: 12 byte iv, locked bytes, 16 byte tag. The Server does the same with node crypto.
#pragma once
#include <string>
#include <vector>

using Bytes = std::vector<unsigned char>;

// ToHex: turns bytes into lowercase hex text. Calls nothing.
std::string ToHex(const Bytes& Data);

// FromHex: turns hex text into bytes, false when the text is not clean hex. Calls nothing.
bool FromHex(const std::string& Hex, Bytes& Data);

// RandomBytes: fills Data with Count random bytes. Calls BCryptGenRandom.
bool RandomBytes(size_t Count, Bytes& Data);

// MakeKey: turns a password (UTF-8) and a salt into a 32 byte key. Calls BCryptOpenAlgorithmProvider, BCryptDeriveKeyPBKDF2.
bool MakeKey(const std::string& PasswordUtf8, const Bytes& Salt, Bytes& Key);

// LockText: locks a text with the key into hex (iv + locked bytes + tag). Calls BCryptEncrypt.
bool LockText(const Bytes& Key, const std::string& Text, std::string& Hex);

// UnlockText: unlocks hex made by LockText, false when the key or data is wrong. Calls BCryptDecrypt.
bool UnlockText(const Bytes& Key, const std::string& Hex, std::string& Text);