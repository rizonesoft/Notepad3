#pragma once
// The fakes behind ConfigFaults.h and the INI layer Config.cpp reads and writes, reset before each run of a test case.
#include "Config/Config.h"
#include <cwchar>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct NoCaseLess {
    bool operator()(const std::wstring& a, const std::wstring& b) const { return _wcsicmp(a.c_str(), b.c_str()) < 0; }
};
using IniSectionData = std::map<std::wstring, std::wstring, NoCaseLess>;
using IniData = std::map<std::wstring, IniSectionData, NoCaseLess>;

struct ConfigFakes {
    // The INI files by path: IniFileGetString reads them, the cache loads from and saves to them.
    std::map<std::wstring, IniData, NoCaseLess> files;
    IniData cache;
    bool cached = false;
    int cacheLoads = 0;
    int cacheSaves = 0;
    bool failSetString = false;
    int diagnostics = 0;
    std::vector<std::wstring> recentDocs;
    // Config.cpp reaches the disk only under this directory: outside it every path is missing and cannot be created.
    std::wstring root;
    DWORD queryError = ERROR_SUCCESS; // every attribute query fails with it
    std::vector<std::wstring> queried;
    std::vector<std::wstring> refused; // the creations outside the root
    std::vector<UINT> messages;        // the message ids of InfoBoxLng
    LONG answer = IDYES;
    int themeUpdates = 0;
};
extern ConfigFakes config;

// A fresh directory under %TEMP% that becomes config.root, removed with its content at the end of the test case.
class TempRoot {
public:
    TempRoot();
    ~TempRoot();
    TempRoot(const TempRoot&) = delete;
    TempRoot& operator=(const TempRoot&) = delete;
    // The path of name in the directory; with content, the file is created holding it.
    std::wstring File(LPCWSTR name) const;
    std::wstring File(LPCWSTR name, const char* content) const;

private:
    std::filesystem::path path;
};

[[nodiscard]] DWORD ConfigTestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);
[[nodiscard]] HRESULT ConfigTestCreateDirectory(LPCWSTR path);
[[nodiscard]] HANDLE ConfigTestCreateFile(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                          DWORD creation, DWORD flagsAndAttributes, HANDLE templateFile);
