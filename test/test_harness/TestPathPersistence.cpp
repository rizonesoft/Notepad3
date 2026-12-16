#include <cstdio>
#include <cwchar>
#include <memory>
#include <new>
#include <stdexcept>
#include <shlobj.h>
#include "Config\Config.h"
#include "Encoding.h"
#include "Helpers.h"

SETTINGS_T Settings = {};
SETTINGS_T Defaults = {};
SETTINGS2_T Settings2 = {};
FLAGS_T Flags = {};
PATHS_T Paths = {};
extern void TestSetPersistenceMode(int);
extern void TestSetExpandMode(int);

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static WCHAR savedValue[1024];
static int saves;
static int deletes;
static WCHAR savedKey[64];
static WCHAR deletedKey[64];
static LPCWSTR settingValue;
static LPCWSTR redirectValue;
static struct { LPCWSTR Settings2_Section = L"Settings2"; } testConstants;
#define Constants testConstants
size_t IniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    StringCchCopyW(output, capacity, redirectValue ? redirectValue : fallback);
    return wcslen(output);
}
LPCWSTR IniSectionGetValue(LPCWSTR, LPCWSTR, LPCWSTR fallback)
{
    return settingValue ? settingValue : fallback;
}
static std::wstring savedText; // the last value, whatever its length
static bool failSetString;
static bool s_bIFCDiscard; // MRU_Save() marks the cache it could not complete
bool IniSectionSetString(LPCWSTR, LPCWSTR key, LPCWSTR value)
{
    ++saves;
    savedText = value;
    StringCchCopyW(savedKey, ARRAYSIZE(savedKey), key);
    StringCchCopyW(savedValue, ARRAYSIZE(savedValue), value); // cut for the fixed buffer; savedText has it whole
    return !failSetString;
}
bool IniSectionDelete(LPCWSTR, LPCWSTR key, bool)
{
    ++deletes;
    return SUCCEEDED(StringCchCopyW(deletedKey, ARRAYSIZE(deletedKey), key));
}
static int diagnostics;
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static MRULIST base;
static MRULIST diskList;
static MRULIST savedList;
static int mergeSaves;
static void Clear(MRULIST& list) { list = MRULIST{}; }
static void CopyList(MRULIST& dst, const MRULIST& src) { dst = src; }
bool OpenSettingsFile(LPCSTR) { return true; }
bool CloseSettingsFile(LPCSTR, bool) { return true; }
LPMRULIST MRU_Create(LPCWSTR, int, int size) { base.iSize = size; return &base; }
bool MRU_Empty(LPMRULIST list, bool, bool)
{
    int const size = list->iSize;
    Clear(*list);
    list->iSize = size;
    return true;
}
size_t IniSectionGetString(LPCWSTR, LPCWSTR key, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    bool const bookmark = wcsncmp(key, L"BMRK", 4) == 0;
    int const index = _wtoi(key + (bookmark ? 4 : 0)) - 1;
    LPCWSTR value = fallback;
    if (index >= 0 && index < diskList.iSize) {
        if (bookmark) { value = diskList.bookMarks[index].c_str(); }
        else if (diskList.items[index]) { value = diskList.items[index]->c_str(); }
    }
    return SUCCEEDED(StringCchCopyW(output, capacity, value)) ? wcslen(value) : 0;
}
size_t IniSectionGetString(LPCWSTR, LPCWSTR key, LPCWSTR fallback, std::wstring& value)
{
    bool const bookmark = wcsncmp(key, L"BMRK", 4) == 0;
    int const index = _wtoi(key + (bookmark ? 4 : 0)) - 1;
    value = fallback;
    if (index >= 0 && index < diskList.iSize) {
        if (bookmark) { value = diskList.bookMarks[index]; }
        else if (diskList.items[index]) { value = *diskList.items[index]; }
    }
    return value.size();
}
bool IniSectionClear(LPCWSTR, bool) { return true; }
bool IniSectionSetInt(LPCWSTR, LPCWSTR, int) { return true; }
bool IniSectionSetLongLong(LPCWSTR, LPCWSTR, long long) { return true; }
int IniSectionGetInt(LPCWSTR, LPCWSTR key, int fallback)
{
    int const index = _wtoi(key + 3) - 1;
    if (index < 0 || index >= diskList.iSize) { return fallback; }
    return diskList.iEncoding[index];
}
long long IniSectionGetLongLong(LPCWSTR, LPCWSTR key, long long fallback)
{
    int const index = _wtoi(key + 3) - 1;
    if (index < 0 || index >= diskList.iSize) { return fallback; }
    return (wcsncmp(key, L"POS", 3) == 0) ? diskList.iCaretPos[index] : diskList.iSelAnchPos[index];
}
int Encoding_MapIniSetting(bool, int value) { return value; }
void MRU_Save(LPMRULIST list) { ++mergeSaves; CopyList(savedList, *list); }
bool MRU_Destroy(LPMRULIST list) { Clear(*list); return true; }

static int recentDocs;
static std::wstring recentPath;
static void TestAddToRecentDocs(UINT, LPCVOID path)
{
    ++recentDocs;
    recentPath = path ? static_cast<LPCWSTR>(path) : L"<null>";
}

#define SHAddToRecentDocs TestAddToRecentDocs
#include "Persistence.inc"
#undef SHAddToRecentDocs
static void SaveDirectorySettings()
{
    LPCWSTR const IniSecSettings = L"test";
#include "DirectorySettingsSave.inc"
}

int main()
{
    TestSetPersistenceMode(1);
    Settings.PreserveCaretPos = true;
    Paths.ModuleDirectory = L"D:\\app";
    std::wstring path = L"D:\\app\\first.txt";
    std::wstring setting = L"previous", defaultSetting = L"old-default";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"D:\\users\\desktop" && defaultSetting == L"D:\\users\\desktop");
    settingValue = L"\"child\\..\\folder\"";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting == L"D:\\app\\folder" && defaultSetting == L"D:\\users\\favorites");
    settingValue = L"";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting.empty() && defaultSetting == L"D:\\users\\favorites");
    setting = L"previous"; defaultSetting = L"old-default";
    TestSetPersistenceMode(2);
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"D:\\app" && defaultSetting == L"old-default");
    Paths.WorkingDirectory = L"E:\\working";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.WorkingDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting == L"E:\\working" && defaultSetting == L"old-default");
    setting = L"previous";
    TestSetPersistenceMode(3);
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");
    TestSetPersistenceMode(1);
    settingValue = L"relative\\folder";
    TestSetExpandMode(1);
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");
    TestSetExpandMode(0);
    std::wstring oversized(PATHLONG_MAX_CCH, L'x');
    settingValue = oversized.c_str();
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");

    SetEnvironmentVariableW(L"NP3_TOOL_TEST", L"D:\\Tools");
    struct { LPCWSTR input; LPCWSTR expected; } const toolCases[] = {
        { L"", L"" },
        { L"\"\"C:\\Program Files\\browser.exe\"\"", L"C:\\Program Files\\browser.exe" },
        { L"\"%NP3_TOOL_TEST%\\browser.exe\" /option", L"\"D:\\Tools\\browser.exe\" /option" },
        { L"'\"%CSIDL:DESKTOP%\\my browser.exe\" /a'", L"\"D:\\users\\desktop\\my browser.exe\" /a" },
        { L"minipath.exe /option", L"minipath.exe /option" },
        { L"%CSIDL:DESKTOP%\\browser.exe", L"D:\\users\\desktop\\browser.exe" },
        { L"'''quoted.exe'''", L"quoted.exe" }
    };
    for (const auto& c : toolCases) {
        settingValue = c.input;
        CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        CHECK(setting == c.expected);
    }
    SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
    TestSetPersistenceMode(2);
    settingValue = L"%CSIDL:DESKTOP%\\tool.exe";
    CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
    CHECK(setting == L"D:\\app\\tool.exe");
    setting = L"previous";
    TestSetPersistenceMode(3);
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    TestSetPersistenceMode(1);
    settingValue = oversized.c_str();
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    settingValue = L"long enough to require allocation for the tool setting";
    TestSetExpandMode(1);
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    TestSetExpandMode(0);
    std::wstring largeEnv(PATHLONG_MAX_CCH - 10, L'x');
    CHECK(SetEnvironmentVariableW(L"NP3_TOOL_TEST", largeEnv.c_str()));
    settingValue = L"%NP3_TOOL_TEST%\\browser.exe";
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
    settingValue = nullptr;
    std::wstring directorySetting = L"previous";
    CHECK(_PrepareDefaultDirectory(directorySetting, L"\"relative\\folder\"", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"relative\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"relative\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"\"child\\..\\folder\"", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting == L"D:\\app\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting.empty());
    directorySetting = L"previous";
    int const logsBeforeOversized = diagnostics;
    CHECK(!_PrepareDefaultDirectory(directorySetting, oversized.c_str(), L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"previous" && diagnostics == logsBeforeOversized + 1);
    TestSetExpandMode(1);
    CHECK(!_PrepareDefaultDirectory(directorySetting, L"child\\folder", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting == L"previous");
    CHECK(!_PrepareDefaultDirectory(directorySetting, L"%UNKNOWN%\\folder", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"previous");
    TestSetExpandMode(0);
    Settings2.DefaultDirectory = L"previous";
    redirectValue = L"\"first\\directory\"";
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory == L"first\\directory");
    struct { LPCWSTR input; LPCWSTR expected; } const redirectCases[] = {
        { L"\"'mixed quotes'\"", L"mixed quotes" },
        { L"%CSIDL:DESKTOP%\\folder", L"D:\\users\\desktop\\folder" }
    };
    for (const auto& c : redirectCases) {
        redirectValue = c.input;
        _LoadRedirectDefaultDirectory(path.c_str());
        CHECK(Settings2.DefaultDirectory == c.expected);
    }
    redirectValue = L"second\\directory";
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = L"";
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = nullptr;
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = L"\"\"";
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory.empty());
    Settings2.DefaultDirectory = L"second\\directory";
    redirectValue = oversized.c_str();
    _LoadRedirectDefaultDirectory(path.c_str());
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = nullptr;
    Settings.OpenWithDir = L"D:\\app\\other";
    Defaults.OpenWithDir = L"D:\\users\\desktop";
    Settings.FavoritesDir = Defaults.FavoritesDir = L"D:\\users\\favorites";
    SaveDirectorySettings();
    CHECK(saves == 1 && wcscmp(savedKey, L"OpenWithDir") == 0 && wcscmp(savedValue, L"other\\") == 0);
    CHECK(deletes == 2 && wcscmp(deletedKey, L"DefaultDirectoryOverride") == 0);
    Settings.OpenWithDir = Defaults.OpenWithDir;
    Settings.FavoritesDir = L"D:\\app\\favorites";
    SaveDirectorySettings();
    CHECK(saves == 2 && wcscmp(savedKey, L"Favorites") == 0 && wcscmp(savedValue, L"favorites\\") == 0);
    CHECK(deletes == 4 && wcscmp(deletedKey, L"DefaultDirectoryOverride") == 0);
    Settings.OpenWithDir = Defaults.OpenWithDir;
    Settings.FavoritesDir = Defaults.FavoritesDir;
    Settings.DefaultDirectoryOverride = L"child\\..\\folder";
    SaveDirectorySettings();
    CHECK(saves == 3 && wcscmp(savedKey, L"DefaultDirectoryOverride") == 0 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    Settings.DefaultDirectoryOverride.clear();
    saves = 0;
    CHECK(_SavePathSettingText(L"test", L"path", path.c_str(), true));
    CHECK(saves == 1 && wcscmp(savedValue, L"first.txt\\") == 0);
    CHECK(_SavePathSettingText(L"test", L"path", L"D:\\app\\first.txt", true));
    CHECK(saves == 2 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(3);
    CHECK(!_SavePathSettingText(L"test", L"path", path.c_str(), true));
    CHECK(saves == 2 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(1);
    path = L"child\\..\\folder";
    CHECK(_SavePathSettingText(L"test", L"path", path.c_str(), false));
    CHECK(saves == 3 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(1);
    CHECK(!_SavePathSettingText(L"test", L"path", path.c_str(), false));
    CHECK(saves == 3 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(0);
    path = L"D:\\app\\first.txt";

    MRULIST list = {};
    list.iSize = 3;
    bool already = true;
    CHECK(MRU_AddPathChecked(&list, path.c_str(), false, false, 1, 10, 11, L"first", &already));
    CHECK(!already && *list.items[0] == L"D:\\app\\first.txt");
    path = L"D:\\app\\second.txt";
    CHECK(MRU_AddPathChecked(&list, path.c_str(), false, false, 2, 20, 21, L"second", &already));
    CHECK(!already && list.bookMarks[1] == L"first");
    path = L"D:\\app\\first.txt";
    CHECK(MRU_AddPathChecked(&list, path.c_str(), false, false, 3, 30, 31, list.bookMarks[1].c_str(), &already));
    CHECK(already && list.bookMarks[0] == L"first");
    CHECK(*list.items[1] == L"D:\\app\\second.txt");
    TestSetPersistenceMode(3);
    CHECK(!MRU_AddPathChecked(&list, path.c_str(), true, true, 4, 40, 41, list.bookMarks[0].c_str(), &already));
    TestSetPersistenceMode(1);
    CHECK(list.iCaretPos[0] == 30 && list.bookMarks[0] == L"first" && *list.items[1] == L"D:\\app\\second.txt");
    int index = -1;
    CHECK(!MRU_AddPathChecked(&list, NULL, false, false, 5, 50, 51, NULL, &already));
    CHECK(!already && list.iCaretPos[0] == 30 && *list.items[0] == L"D:\\app\\first.txt");
    CHECK(!MRU_FindPath(&list, NULL, &index));
    CHECK(MRU_FindPath(&list, L"D:\\app\\second.txt", &index) && index == 1);
    // Ordinal, as the file system compares: case folds beyond ASCII, a soft hyphen is not ignored.
    CHECK(MRU_FindPath(&list, L"D:\\APP\\SECOND.TXT", &index) && index == 1);
    CHECK(!MRU_FindPath(&list, L"D:\\app\\sec\u00ADond.txt", &index));

    Flags.ShellUseSystemMRU = true;
    AddFilePathToRecentDocs(L"D:\\app\\sub\\..\\first.txt");
    CHECK(recentDocs == 1 && recentPath == L"D:\\app\\first.txt");
    AddFilePathToRecentDocs(L"");
    AddFilePathToRecentDocs(NULL);
    CHECK(recentDocs == 1);
    Flags.ShellUseSystemMRU = false;

    CopyList(diskList, list);
    list.iCaretPos[0] = 50;
    list.bDirty[0] = false;
    list.iCaretPos[1] = 60;
    list.bDirty[1] = true;
    CHECK(MRU_MergeSave(&list, true, false, false));
    CHECK(*savedList.items[0] == L"D:\\app\\first.txt");
    CHECK(savedList.iCaretPos[0] == 30 && savedList.iCaretPos[1] == 60);
    CHECK(savedList.bookMarks[0] == L"first");
    if constexpr (sizeof(DocPos) > sizeof(int)) {
        DocPos const beyond2GB = static_cast<DocPos>(static_cast<long long>(INT_MAX) + 5);
        CopyList(diskList, list);
        diskList.iCaretPos[0] = beyond2GB; // a caret beyond 2 GB survives the load
        list.bDirty[0] = false;
        CHECK(MRU_MergeSave(&list, true, false, false));
        CHECK(savedList.iCaretPos[0] == beyond2GB);
    }
    CopyList(diskList, list);
    MRULIST incoming = {};
    incoming.iSize = 3;
    incoming.items[0] = L"%CSIDL:DESKTOP%\\failed.txt";
    incoming.bDirty[0] = true;
    TestSetPersistenceMode(3);
    CHECK(MRU_MergeSave(&incoming, true, true, true));
    CHECK(*savedList.items[0] == L"D:\\app\\first.txt");
    CHECK(*savedList.items[1] == L"D:\\app\\second.txt");
    TestSetPersistenceMode(1);

    // a path longer than any fixed INI line buffer round-trips whole, quotes included
    std::wstring const longPath = L"D:\\" + std::wstring(5000, L'x') + L".txt";
    MRULIST longList = {};
    longList.iSize = 1;
    longList.items[0] = longPath;
    TestMruSave(&longList);
    CHECK(savedText == L"\"" + longPath + L"\"" && !s_bIFCDiscard);
    // a row that cannot be stored marks the cache, so that the cleared section is not written
    failSetString = true;
    int const beforeFailedRow = diagnostics;
    TestMruSave(&longList);
    failSetString = false;
    CHECK(s_bIFCDiscard && diagnostics == beforeFailedRow + 1);
    Clear(diskList);
    diskList.iSize = 1;
    diskList.items[0] = savedText;
    MRULIST loaded = {};
    loaded.iSize = 1;
    CHECK(MRU_Load(&loaded, false) && loaded.items[0] && *loaded.items[0] == longPath);

    // A case-sensitive list, as the find and replace histories are; an empty replace text is an entry.
    MRULIST history = {};
    history.iSize = 3;
    CHECK(MRU_Add(&history, L"abc", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"ABC", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"abc", 0, -1, -1, nullptr));
    CHECK(*history.items[0] == L"abc" && *history.items[1] == L"ABC" && history.items[2]->empty());
    CHECK(MRU_Add(&history, L"", 0, -1, -1, nullptr));
    CHECK(history.items[0]->empty() && *history.items[1] == L"abc" && *history.items[2] == L"ABC");
    CHECK(MRU_Add(&history, history.items[2]->c_str(), 0, -1, -1, nullptr));
    CHECK(*history.items[0] == L"ABC" && history.items[1]->empty() && *history.items[2] == L"abc");
    Clear(incoming);
    Clear(list);
    Clear(diskList);
    Clear(savedList);
    std::printf("Persistence checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
