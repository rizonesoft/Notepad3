#include "ConfigFakes.h"
#include "Fakes.h"
#include <catch_amalgamated.hpp>
#include <fstream>

ConfigFakes config;

// The INI layer, IniFile.cpp in the product: sections and keys ignore case, values are text.

static const std::wstring* Lookup(const IniData& data, LPCWSTR section, LPCWSTR key)
{
    auto const s = data.find(section);
    if (s == data.end()) { return nullptr; }
    auto const k = s->second.find(key);
    return k == s->second.end() ? nullptr : &k->second;
}

static size_t CopyOut(const std::wstring* value, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    if (capacity == 0) { return 0; }
    StringCchCopyW(output, capacity, value ? value->c_str() : fallback);
    return wcslen(output);
}

static size_t Assign(const std::wstring* value, LPCWSTR fallback, std::wstring& output)
{
    std::wstring result(value ? *value : std::wstring(fallback ? fallback : L"")); // fallback may point into output
    output.swap(result);
    return output.size();
}

static bool Store(LPCWSTR section, LPCWSTR key, std::wstring value)
{
    if (config.failSetString) { return false; }
    config.cache[section][key] = std::move(value);
    return true;
}

bool LoadIniFileCache(LPCWSTR iniPath)
{
    ++config.cacheLoads;
    for (auto const& [section, keys] : config.files[iniPath]) {
        for (auto const& [key, value] : keys) { config.cache[section][key] = value; }
    }
    config.cached = true;
    return true;
}
bool SaveIniFileCache(LPCWSTR iniPath)
{
    ++config.cacheSaves;
    config.files[iniPath] = config.cache;
    return true;
}
bool IsIniFileCached() { return config.cached; }
bool ResetIniFileCache()
{
    config.cache.clear();
    config.cached = false;
    return true;
}

size_t IniSectionGetString(LPCWSTR section, LPCWSTR key, LPCWSTR fallback, LPWSTR output, const size_t capacity)
{
    return CopyOut(Lookup(config.cache, section, key), fallback, output, capacity);
}
size_t IniSectionGetString(LPCWSTR section, LPCWSTR key, LPCWSTR fallback, std::wstring& value)
{
    return Assign(Lookup(config.cache, section, key), fallback, value);
}
LPCWSTR IniSectionGetValue(LPCWSTR section, LPCWSTR key, LPCWSTR fallback)
{
    const std::wstring* const value = Lookup(config.cache, section, key);
    return value ? value->c_str() : fallback;
}
size_t IniSectionGetStringNoQuotes(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, const size_t) { Unexpected(__func__); }
long long IniSectionGetLongLong(LPCWSTR section, LPCWSTR key, long long fallback)
{
    const std::wstring* const value = Lookup(config.cache, section, key);
    return value ? _wcstoi64(value->c_str(), nullptr, 10) : fallback;
}
int IniSectionGetInt(LPCWSTR section, LPCWSTR key, int fallback)
{
    return static_cast<int>(IniSectionGetLongLong(section, key, fallback));
}
long IniSectionGetLong(LPCWSTR section, LPCWSTR key, long fallback)
{
    return static_cast<long>(IniSectionGetLongLong(section, key, fallback));
}
bool IniSectionGetBool(LPCWSTR section, LPCWSTR key, bool fallback)
{
    const std::wstring* const value = Lookup(config.cache, section, key);
    return value ? (*value == L"true" || *value == L"1") : fallback;
}

bool IniSectionSetString(LPCWSTR section, LPCWSTR key, LPCWSTR value)
{
    if (!key) {
        if (config.failSetString) { return false; }
        config.cache[section];
        return true;
    }
    return Store(section, key, value ? value : L"");
}
bool IniSectionSetLongLong(LPCWSTR section, LPCWSTR key, long long value) { return Store(section, key, std::to_wstring(value)); }
bool IniSectionSetInt(LPCWSTR section, LPCWSTR key, int value) { return Store(section, key, std::to_wstring(value)); }
bool IniSectionSetLong(LPCWSTR section, LPCWSTR key, long value) { return Store(section, key, std::to_wstring(value)); }
bool IniSectionSetBool(LPCWSTR section, LPCWSTR key, bool value) { return Store(section, key, value ? L"true" : L"false"); }

bool IniSectionDelete(LPCWSTR section, LPCWSTR key, bool removeEmpty)
{
    auto const s = config.cache.find(section);
    if (s == config.cache.end()) { return false; }
    if (!key) {
        config.cache.erase(s);
        return true;
    }
    bool const deleted = s->second.erase(key) > 0;
    if (removeEmpty && s->second.empty()) { config.cache.erase(s); }
    return deleted;
}
bool IniSectionClear(LPCWSTR section, bool removeEmpty)
{
    if (removeEmpty) {
        config.cache.erase(section);
    } else {
        config.cache[section].clear();
    }
    return true;
}

size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR section, LPCWSTR key, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    return CopyOut(Lookup(config.files[iniPath], section, key), fallback, output, capacity);
}

// The disk, inside the root only.

static bool UnderRoot(LPCWSTR path)
{
    size_t const length = config.root.size();
    return length && path && _wcsnicmp(path, config.root.c_str(), length) == 0 && (path[length] == L'\\' || path[length] == L'\0');
}

DWORD ConfigTestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    config.queried.emplace_back(path);
    *data = {};
    if (config.queryError != ERROR_SUCCESS) { return config.queryError; }
    if (UnderRoot(path)) { return Path_QueryAttributesPath(path, data); }
    data->dwFileAttributes = INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}

HRESULT ConfigTestCreateDirectory(LPCWSTR path)
{
    if (UnderRoot(path)) { return Path_CreateDirectoryExPath(path); }
    config.refused.emplace_back(path);
    return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
}

HANDLE ConfigTestCreateFile(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                            DWORD creation, DWORD flagsAndAttributes, HANDLE templateFile)
{
    if (UnderRoot(path)) { return Path_CreateFilePath(path, access, share, sa, creation, flagsAndAttributes, templateFile); }
    config.refused.emplace_back(path);
    SetLastError(ERROR_ACCESS_DENIED);
    return INVALID_HANDLE_VALUE;
}

void WINAPI ConfigTestAddToRecentDocs(UINT, LPCVOID path)
{
    config.recentDocs.emplace_back(path ? static_cast<LPCWSTR>(path) : L"<null>");
}

TempRoot::TempRoot()
{
    static int created = 0;
    path = std::filesystem::temp_directory_path() /
           (L"np3-config-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(++created));
    std::filesystem::create_directories(path);
    // Config.cpp compares and stores the long form of a path.
    WCHAR longPath[MAX_PATH];
    DWORD const length = GetLongPathNameW(path.c_str(), longPath, ARRAYSIZE(longPath));
    REQUIRE((length > 0 && length < ARRAYSIZE(longPath)));
    path = longPath;
    config.root = path.wstring();
}

TempRoot::~TempRoot()
{
    config.root.clear();
    std::error_code ignored;
    std::filesystem::remove_all(path, ignored);
}

std::wstring TempRoot::File(LPCWSTR name) const { return (path / name).wstring(); }

std::wstring TempRoot::File(LPCWSTR name, const char* content) const
{
    std::filesystem::path const file = path / name;
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << content;
    return file.wstring();
}

namespace {

class ResetConfigFakes final : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;
    // Per run of the test case, so that each section starts from the same state.
    void testCasePartialStarting(const Catch::TestCaseInfo&, uint64_t) override
    {
        config = ConfigFakes{};
        HANDLE const heap = Globals.hndlProcessHeap;
        Globals = GLOBALS_T{};
        Globals.hndlProcessHeap = heap;
        Paths = PATHS_T{};
        Settings = SETTINGS_T{};
        Defaults = SETTINGS_T{};
        Settings2 = SETTINGS2_T{};
        Flags = FLAGS_T{};
        CloseIniFileSaveMutex();
        SetEnvironmentVariableW(NOTEPAD3_MODULE_DIR_ENV_VAR, nullptr);
    }
};

}

CATCH_REGISTER_LISTENER(ResetConfigFakes)
