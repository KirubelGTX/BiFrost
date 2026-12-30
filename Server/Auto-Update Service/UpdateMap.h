// UpdateMap.h
// Reads the UPDATE.map text format: line 1 "VERSION x.x", line 2 "PUC command" (before the swap),
// line 3 "UC command" (after the swap), then one "SAME path sha256" or "NEW path sha256" line per file.
#pragma once
#include <string>
#include <vector>

struct MapFile {
    std::wstring Path;
    std::string Sha256;
    bool IsNew;
};

struct UpdateMap {
    std::string Version;
    std::vector<MapFile> Files;
    std::wstring PucLine;
    std::vector<std::wstring> UcLines;
};

// ParseMap: turns UPDATE.map text into an UpdateMap, false on a broken map. Calls nothing.
bool ParseMap(const std::string& Text, UpdateMap& Map);

// ReadMapFile: reads UPDATE.map from disk and parses it, false when missing or broken. Calls CreateFileW, ReadFile, ParseMap.
bool ReadMapFile(const std::wstring& Path, UpdateMap& Map);

// ReadLocalVersion: reads just line 1 ("VERSION x.x") of a local UPDATE.map, empty text when missing. Calls ReadMapFile.
std::string ReadLocalVersion(const std::wstring& Path);