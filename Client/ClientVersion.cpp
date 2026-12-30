// ClientVersion.cpp
// Kitchen for ClientVersion.h: opens UPDATE.map next to the exe and cuts line 1 down to the version text.
// Same text au.exe sends to /updatecheck, so the Server compares like with like.
#include "ClientVersion.h"
#include <windows.h>

// ReadOwnVersion: returns the text after "VERSION " on line 1 of UPDATE.map next to the exe, empty text when missing or broken. Calls GetModuleFileNameW, CreateFileW, ReadFile.
std::string ReadOwnVersion() {
    wchar_t Path[MAX_PATH] = {};
    DWORD Got = GetModuleFileNameW(nullptr, Path, MAX_PATH);
    if (Got == 0 || Got >= MAX_PATH) return "";
    std::wstring Full(Path, Got);
    Full = Full.substr(0, Full.find_last_of(L'\\') + 1) + L"UPDATE.map";
    HANDLE Handle = CreateFileW(Full.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return "";
    char Buffer[256] = {};
    DWORD Read = 0;
    ReadFile(Handle, Buffer, sizeof(Buffer) - 1, &Read, nullptr);
    CloseHandle(Handle);
    std::string Line(Buffer, Read);
    size_t End = Line.find_first_of("\r\n");
    if (End != std::string::npos) Line.resize(End);
    if (Line.compare(0, 8, "VERSION ") != 0) return "";
    return Line.substr(8);
}