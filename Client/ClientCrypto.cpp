// ClientCrypto.cpp
// Kitchen for ClientCrypto.h: hex, random bytes, PBKDF2 key and AES-256-GCM with Windows BCrypt.
// Output layout matches the Server (ServerCrypto.js): iv (12), locked bytes, tag (16), all as hex.
// Nothing is stored here, every call opens and closes its own BCrypt handles.
#include "ClientCrypto.h"
#include <windows.h>
#include <bcrypt.h>

static const ULONGLONG Rounds = 100000;

// ToHex: turns bytes into lowercase hex text. Calls nothing.
std::string ToHex(const Bytes& Data) {
    static const char Digits[] = "0123456789abcdef";
    std::string Hex;
    for (unsigned char B : Data) {
        Hex.push_back(Digits[B >> 4]);
        Hex.push_back(Digits[B & 15]);
    }
    return Hex;
}

// FromHex: turns hex text into bytes, false when the text is not clean hex. Calls nothing.
bool FromHex(const std::string& Hex, Bytes& Data) {
    Data.clear();
    if (Hex.size() % 2 != 0) return false;
    for (size_t I = 0; I < Hex.size(); I += 2) {
        int Pair[2];
        for (int J = 0; J < 2; J++) {
            char C = Hex[I + J];
            if (C >= '0' && C <= '9') Pair[J] = C - '0';
            else if (C >= 'a' && C <= 'f') Pair[J] = C - 'a' + 10;
            else return false;
        }
        Data.push_back(static_cast<unsigned char>(Pair[0] * 16 + Pair[1]));
    }
    return true;
}

// RandomBytes: fills Data with Count random bytes. Calls BCryptGenRandom.
bool RandomBytes(size_t Count, Bytes& Data) {
    Data.assign(Count, 0);
    return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, Data.data(), static_cast<ULONG>(Count), BCRYPT_USE_SYSTEM_PREFERRED_RNG));
}

// MakeKey: turns a password (UTF-8) and a salt into a 32 byte key. Calls BCryptOpenAlgorithmProvider, BCryptDeriveKeyPBKDF2.
bool MakeKey(const std::string& PasswordUtf8, const Bytes& Salt, Bytes& Key) {
    BCRYPT_ALG_HANDLE Alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&Alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG))) return false;
    Key.assign(32, 0);
    NTSTATUS Status = BCryptDeriveKeyPBKDF2(Alg, (PUCHAR)PasswordUtf8.data(), static_cast<ULONG>(PasswordUtf8.size()),
        (PUCHAR)Salt.data(), static_cast<ULONG>(Salt.size()), Rounds, Key.data(), 32, 0);
    BCryptCloseAlgorithmProvider(Alg, 0);
    return BCRYPT_SUCCESS(Status);
}

// OpenAesGcm: opens AES in GCM mode with the key, caller closes both handles. Calls BCryptOpenAlgorithmProvider, BCryptSetProperty, BCryptGenerateSymmetricKey.
static bool OpenAesGcm(const Bytes& Key, BCRYPT_ALG_HANDLE& Alg, BCRYPT_KEY_HANDLE& KeyHandle) {
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&Alg, BCRYPT_AES_ALGORITHM, nullptr, 0))) return false;
    bool Ok = BCRYPT_SUCCESS(BCryptSetProperty(Alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof(BCRYPT_CHAIN_MODE_GCM), 0))
        && BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(Alg, &KeyHandle, nullptr, 0, (PUCHAR)Key.data(), static_cast<ULONG>(Key.size()), 0));
    if (!Ok) BCryptCloseAlgorithmProvider(Alg, 0);
    return Ok;
}

// LockText: locks a text with the key into hex (iv + locked bytes + tag). Calls OpenAesGcm, RandomBytes, BCryptEncrypt.
bool LockText(const Bytes& Key, const std::string& Text, std::string& Hex) {
    BCRYPT_ALG_HANDLE Alg = nullptr;
    BCRYPT_KEY_HANDLE KeyHandle = nullptr;
    if (!OpenAesGcm(Key, Alg, KeyHandle)) return false;
    Bytes Iv;
    Bytes Tag(16);
    Bytes Locked(Text.size());
    bool Ok = RandomBytes(12, Iv);
    if (Ok) {
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO Info;
        BCRYPT_INIT_AUTH_MODE_INFO(Info);
        Info.pbNonce = Iv.data();
        Info.cbNonce = 12;
        Info.pbTag = Tag.data();
        Info.cbTag = 16;
        ULONG Done = 0;
        Ok = BCRYPT_SUCCESS(BCryptEncrypt(KeyHandle, (PUCHAR)Text.data(), static_cast<ULONG>(Text.size()), &Info,
            nullptr, 0, Locked.data(), static_cast<ULONG>(Locked.size()), &Done, 0));
    }
    BCryptDestroyKey(KeyHandle);
    BCryptCloseAlgorithmProvider(Alg, 0);
    if (!Ok) return false;
    Bytes All = Iv;
    All.insert(All.end(), Locked.begin(), Locked.end());
    All.insert(All.end(), Tag.begin(), Tag.end());
    Hex = ToHex(All);
    return true;
}

// UnlockText: unlocks hex made by LockText, false when the key or data is wrong. Calls FromHex, OpenAesGcm, BCryptDecrypt.
bool UnlockText(const Bytes& Key, const std::string& Hex, std::string& Text) {
    Bytes All;
    if (!FromHex(Hex, All) || All.size() < 28) return false;
    Bytes Iv(All.begin(), All.begin() + 12);
    Bytes Tag(All.end() - 16, All.end());
    Bytes Locked(All.begin() + 12, All.end() - 16);
    Bytes Plain(Locked.size());
    BCRYPT_ALG_HANDLE Alg = nullptr;
    BCRYPT_KEY_HANDLE KeyHandle = nullptr;
    if (!OpenAesGcm(Key, Alg, KeyHandle)) return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO Info;
    BCRYPT_INIT_AUTH_MODE_INFO(Info);
    Info.pbNonce = Iv.data();
    Info.cbNonce = 12;
    Info.pbTag = Tag.data();
    Info.cbTag = 16;
    ULONG Done = 0;
    bool Ok = BCRYPT_SUCCESS(BCryptDecrypt(KeyHandle, Locked.data(), static_cast<ULONG>(Locked.size()), &Info,
        nullptr, 0, Plain.data(), static_cast<ULONG>(Plain.size()), &Done, 0));
    BCryptDestroyKey(KeyHandle);
    BCryptCloseAlgorithmProvider(Alg, 0);
    if (!Ok) return false;
    Text.assign(Plain.begin(), Plain.begin() + Done);
    return true;
}