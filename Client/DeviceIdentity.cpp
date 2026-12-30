// DeviceIdentity.cpp
// Kitchen for DeviceIdentity.h: reads and writes the four small text files in the chosen cdata folder.
// device_id.txt = 32 hex letters from Windows' random generator. device_name.txt = the Windows computer name.
// Existing files are kept as they are, so id and name never change after the first run.
#include "DeviceIdentity.h"
#include "ClientCrypto.h"
#include <windows.h>

static std::wstring DataRoot;

// SetDataRoot: chooses which folder holds cdata. Calls nothing.
void SetDataRoot(const std::wstring& Root) {
    DataRoot = Root;
}

// DataFolder: returns the chosen root (or the exe's folder) + \cdata and makes it if missing, empty text + Error on failure. Calls GetModuleFileNameW, CreateDirectoryW.
static std::wstring DataFolder(std::wstring& Error) {
    std::wstring Base = DataRoot;
    if (Base.empty()) {
        wchar_t ExePath[MAX_PATH] = {};
        DWORD Got = GetModuleFileNameW(nullptr, ExePath, MAX_PATH);
        if (Got == 0 || Got >= MAX_PATH) { Error = L"Cannot find the exe path"; return L""; }
        std::wstring Path(ExePath);
        size_t Slash = Path.find_last_of(L'\\');
        Base = (Slash == std::wstring::npos) ? L"." : Path.substr(0, Slash);
    }
    std::wstring Folder = Base + L"\\cdata";
    if (!CreateDirectoryW(Folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        Error = L"Cannot make the folder " + Folder;
        return L"";
    }
    return Folder;
}

// ReadTextFile: reads a small text file without trailing spaces or line breaks, empty text if missing. Calls CreateFileW, ReadFile.
static std::string ReadTextFile(const std::wstring& Path) {
    HANDLE Handle = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return "";
    char Buffer[256] = {};
    DWORD Got = 0;
    ReadFile(Handle, Buffer, sizeof(Buffer) - 1, &Got, nullptr);
    CloseHandle(Handle);
    std::string Text(Buffer, Got);
    while (!Text.empty() && (Text.back() == '\r' || Text.back() == '\n' || Text.back() == ' ')) Text.pop_back();
    return Text;
}

// WriteTextFile: writes a text file, replacing the old one. Calls CreateFileW, WriteFile.
static bool WriteTextFile(const std::wstring& Path, const std::string& Text) {
    HANDLE Handle = CreateFileW(Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return false;
    DWORD Wrote = 0;
    bool Ok = WriteFile(Handle, Text.data(), static_cast<DWORD>(Text.size()), &Wrote, nullptr) && Wrote == Text.size();
    CloseHandle(Handle);
    return Ok;
}

// IsIdText: true when the text is exactly 32 lowercase hex letters. Calls nothing.
static bool IsIdText(const std::string& Text) {
    if (Text.size() != 32) return false;
    for (char C : Text) {
        if (!((C >= '0' && C <= '9') || (C >= 'a' && C <= 'f'))) return false;
    }
    return true;
}

// ComputerName: this PC's Windows computer name as plain safe text. Calls GetComputerNameW.
static std::string ComputerName() {
    wchar_t Buffer[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD Size = MAX_COMPUTERNAME_LENGTH + 1;
    if (!GetComputerNameW(Buffer, &Size)) return "UnknownPC";
    std::string Name;
    for (DWORD I = 0; I < Size; I++) {
        wchar_t C = Buffer[I];
        if (C == L'"' || C == L'\\' || C < 32 || C > 126) C = L'_';
        Name.push_back(static_cast<char>(C));
    }
    return Name.empty() ? "UnknownPC" : Name;
}

// LoadIdentity: loads or makes device_id.txt and device_name.txt, Error in plain words on failure. Calls DataFolder, ReadTextFile, RandomBytes, ToHex, WriteTextFile, ComputerName.
bool LoadIdentity(std::string& Id, std::string& Name, std::wstring& Error) {
    std::wstring Folder = DataFolder(Error);
    if (Folder.empty()) return false;
    Id = ReadTextFile(Folder + L"\\device_id.txt");
    if (!IsIdText(Id)) {
        Bytes Raw;
        if (!RandomBytes(16, Raw)) { Error = L"Windows could not make a random id"; return false; }
        Id = ToHex(Raw);
        if (!WriteTextFile(Folder + L"\\device_id.txt", Id)) { Error = L"Cannot write device_id.txt in " + Folder; return false; }
    }
    Name = ReadTextFile(Folder + L"\\device_name.txt");
    if (Name.empty()) {
        Name = ComputerName();
        if (!WriteTextFile(Folder + L"\\device_name.txt", Name)) { Error = L"Cannot write device_name.txt in " + Folder; return false; }
    }
    return true;
}

// ReadPassword: reads device_password.txt, false with Error in plain words when this PC is not registered yet. Calls DataFolder, ReadTextFile.
bool ReadPassword(std::string& PasswordUtf8, std::wstring& Error) {
    std::wstring Folder = DataFolder(Error);
    if (Folder.empty()) return false;
    PasswordUtf8 = ReadTextFile(Folder + L"\\device_password.txt");
    if (PasswordUtf8.empty()) { Error = L"This PC is not registered yet (no device_password.txt)"; return false; }
    return true;
}

// ReadUpdaterStatus: reads updater_status.txt, empty text when missing. Calls DataFolder, ReadTextFile.
std::string ReadUpdaterStatus() {
    std::wstring Error;
    std::wstring Folder = DataFolder(Error);
    if (Folder.empty()) return "";
    return ReadTextFile(Folder + L"\\updater_status.txt");
}

// SaveUpdaterStatus: writes updater_status.txt (healthy, restricted or absence). Calls DataFolder, WriteTextFile.
bool SaveUpdaterStatus(const std::string& Word) {
    std::wstring Error;
    std::wstring Folder = DataFolder(Error);
    if (Folder.empty()) return false;
    return WriteTextFile(Folder + L"\\updater_status.txt", Word);
}

// SavePassword: writes device_password.txt after the Server accepted this PC. Calls DataFolder, WriteTextFile.
bool SavePassword(const std::string& PasswordUtf8, std::wstring& Error) {
    std::wstring Folder = DataFolder(Error);
    if (Folder.empty()) return false;
    if (!WriteTextFile(Folder + L"\\device_password.txt", PasswordUtf8)) { Error = L"Cannot write device_password.txt in " + Folder; return false; }
    return true;
}