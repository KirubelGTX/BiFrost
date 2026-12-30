// UpdateMap.cpp
// Kitchen for UpdateMap.h: splits UPDATE.map text into lines and reads each one (VERSION, PUC, UC, SAME, NEW).
#include "UpdateMap.h"
#include <windows.h>
#include <sstream>

// Widen: turns UTF-8 text into wide text. Calls MultiByteToWideChar.
static std::wstring Widen(const std::string& Text) {
    if (Text.empty()) return L"";
    int Size = MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), nullptr, 0);
    std::wstring Out(Size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), &Out[0], Size);
    return Out;
}

// Narrow: turns wide text into UTF-8 text. Calls WideCharToMultiByte.
static std::string Narrow(const std::wstring& Text) {
    if (Text.empty()) return "";
    int Size = WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), nullptr, 0, nullptr, nullptr);
    std::string Out(Size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), static_cast<int>(Text.size()), &Out[0], Size, nullptr, nullptr);
    return Out;
}

// SplitWord: pulls the first space-separated word off a line, shrinking Line to what is left. Calls std::string::find.
static std::string SplitWord(std::string& Line) {
    size_t Space = Line.find(' ');
    std::string Word = (Space == std::string::npos) ? Line : Line.substr(0, Space);
    Line = (Space == std::string::npos) ? "" : Line.substr(Space + 1);
    return Word;
}

// ParseMap: turns UPDATE.map text into an UpdateMap, false on a broken map. Calls SplitWord, Widen, std::getline.
bool ParseMap(const std::string& Text, UpdateMap& Map) {
    Map = UpdateMap();
    std::istringstream Stream(Text);
    std::string Line;
    int Number = 0;
    while (std::getline(Stream, Line)) {
        while (!Line.empty() && (Line.back() == '\r' || Line.back() == '\n')) Line.pop_back();
        Number++;
        if (Number > 3 && Line.empty()) continue;
        std::string Rest = Line;
        std::string Tag = SplitWord(Rest);
        if (Number <= 3) {
            const char* Need = (Number == 1) ? "VERSION" : (Number == 2) ? "PUC" : "UC";
            if (Tag != Need || Rest.empty()) return false;
            if (Number == 1) Map.Version = Rest;
            else if (Number == 2) Map.PucLine = Widen(Rest);
            else Map.UcLines.push_back(Widen(Rest));
            continue;
        }
        if (Tag == "SAME" || Tag == "NEW") {
            std::string PathText = SplitWord(Rest);
            std::string Hash = Rest;
            if (PathText.empty() || Hash.size() != 64) return false;
            MapFile File;
            File.Path = Widen(PathText);
            File.Sha256 = Hash;
            File.IsNew = (Tag == "NEW");
            Map.Files.push_back(File);
        } else {
            return false;
        }
    }
    return Number >= 3;
}

// ReadMapFile: reads UPDATE.map from disk and parses it, false when missing or broken. Calls CreateFileW, ReadFile, ParseMap.
bool ReadMapFile(const std::wstring& Path, UpdateMap& Map) {
    HANDLE Handle = CreateFileW(Path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (Handle == INVALID_HANDLE_VALUE) return false;
    std::string Text;
    char Buffer[4096];
    DWORD Got = 0;
    while (ReadFile(Handle, Buffer, sizeof(Buffer), &Got, nullptr) && Got > 0) Text.append(Buffer, Got);
    CloseHandle(Handle);
    return ParseMap(Text, Map);
}

// AddOldOnlyFiles: adds a SAME line (disk hash) for every old-map file the new map lacks, skips files missing on disk. Calls Narrow, HashFile, _wcsicmp.
void AddOldOnlyFiles(const UpdateMap& OldMap, const std::wstring& OldRoot, std::string (*HashFile)(const std::wstring&), UpdateMap& NewMap, std::string& NewMapText) {
    for (const MapFile& Old : OldMap.Files) {
        bool Found = false;
        for (const MapFile& Have : NewMap.Files) {
            if (_wcsicmp(Have.Path.c_str(), Old.Path.c_str()) == 0) { Found = true; break; }
        }
        if (Found) continue;
        std::string Hash = HashFile(OldRoot + L"\\" + Old.Path);
        if (Hash.empty()) continue;
        MapFile Added;
        Added.Path = Old.Path;
        Added.Sha256 = Hash;
        Added.IsNew = false;
        NewMap.Files.push_back(Added);
        if (!NewMapText.empty() && NewMapText.back() != '\n') NewMapText += "\n";
        NewMapText += "SAME " + Narrow(Old.Path) + " " + Hash + "\n";
    }
}

// NewToSame: turns every line starting with "NEW " into "SAME " so the saved map says the file now exists. Calls std::getline.
std::string NewToSame(const std::string& Text) {
    std::istringstream Stream(Text);
    std::string Line;
    std::string Out;
    while (std::getline(Stream, Line)) {
        if (Line.compare(0, 4, "NEW ") == 0) Line = "SAME " + Line.substr(4);
        Out += Line + "\n";
    }
    return Out;
}

// ReadLocalVersion: reads just line 1 ("VERSION x.x") of a local UPDATE.map, empty text when missing. Calls ReadMapFile.
std::string ReadLocalVersion(const std::wstring& Path) {
    UpdateMap Map;
    if (!ReadMapFile(Path, Map)) return "";
    return Map.Version;
}