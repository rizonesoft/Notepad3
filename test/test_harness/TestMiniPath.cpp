#define NOMINMAX 1
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <strsafe.h>
#include <pathcch.h>
#include <cstdio>
#include <string>
#include <string_view>
#include "Dlapi.h"
#include "Dialogs.h"
#include "minipath.h"
#include "Config.h"
#include "..\..\src\PathLib.h"

static int failures;
static int messageBoxes;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
#define CHECK_STR(actual, expected) CheckStr(__LINE__, (actual), (expected))

static void CheckStr(int line, std::wstring_view actual, std::wstring_view expected)
{
    if (actual != expected) {
        std::fwprintf(stderr, L"line %d: got \"%.*ls\", expected \"%.*ls\"\n", line,
                      static_cast<int>(actual.size()), actual.data(), static_cast<int>(expected.size()), expected.data());
        ++failures;
    }
}

// ---- MiniPath globals and the functions of units the harness does not compile ----

HINSTANCE g_hInstance = nullptr;
HMODULE g_hLngResContainer = nullptr;
WCHAR g_UsedLngLocaleName[LOCALE_NAME_MAX_LENGTH] = L"";
std::wstring g_wchIniFile;
std::wstring g_wchIniFile2;
std::wstring g_wchNP3IniFile;
SETTINGS_T Settings;
SETTINGS_T Defaults;
SETTINGS2_T Settings2;
int flagNoReuseWindow = 0;
int flagPortableMyDocs = 0;
int flagNoFadeHidden = 0;
int flagToolbarLook = 0;
int flagPosParam = 0;
HWND hwndMain = nullptr;
std::wstring lpFilterArg;

int DirList_GetItem(HWND, int, LPDLITEM) { return -1; }
LANGID GetLangIdByLocaleName(LPCWSTR) { return 0; }
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer)
{
    if (cchBuffer > 0) { *pszPrefLocaleName_out = L'\0'; }
    return false;
}
DWORD MsgBoxLastError(LPCWSTR, DWORD) { ++messageBoxes; return 0; }

// ---- Fakes for TestMiniPathFaults.h ----

static std::wstring s_module;
static std::wstring s_programs;  // on another drive, so application-relative paths stay relative
static std::wstring s_documents;
static std::wstring s_appData;
static std::wstring s_profile;
static std::wstring s_desktop;
static std::wstring s_favorites;

DWORD WINAPI TestMpGetModuleFileNameW(HMODULE, LPWSTR buffer, DWORD cch)
{
    if (s_module.size() >= cch) { return 0; }
    StringCchCopyW(buffer, cch, s_module.c_str());
    return static_cast<DWORD>(s_module.size());
}

static int s_writeFailures;  // each cuts a write to half its bytes and fails it
static int s_resizeFailures; // each fails a SetEndOfFile() before the size changes

BOOL WINAPI TestMpWriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped)
{
    if (s_writeFailures > 0) {
        --s_writeFailures;
        WriteFile(file, buffer, size / 2, written, overlapped);
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    return WriteFile(file, buffer, size, written, overlapped);
}

BOOL WINAPI TestMpSetEndOfFile(HANDLE file)
{
    if (s_resizeFailures > 0) {
        --s_resizeFailures;
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    return SetEndOfFile(file);
}

HRESULT WINAPI TestMpGetKnownFolderPath(REFKNOWNFOLDERID id, DWORD, HANDLE, PWSTR* path)
{
    *path = nullptr;
    std::wstring const* value = nullptr;
    if (id == FOLDERID_Documents) { value = &s_documents; }
    else if (id == FOLDERID_RoamingAppData) { value = &s_appData; }
    else if (id == FOLDERID_Profile) { value = &s_profile; }
    else if (id == FOLDERID_Desktop) { value = &s_desktop; }
    else if (id == FOLDERID_Favorites) { value = &s_favorites; }
    else if (id == FOLDERID_ProgramFiles || id == FOLDERID_ProgramFilesX86) { value = &s_programs; }
    if (!value || value->empty()) { return E_FAIL; }
    size_t const bytes = (value->size() + 1) * sizeof(wchar_t);
    *path = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
    if (!*path) { return E_OUTOFMEMORY; }
    CopyMemory(*path, value->c_str(), bytes);
    return S_OK;
}

// ---- Helpers ----

static std::wstring s_base;  // per-run root below the test executable
static std::wstring s_app;   // directory of the faked module

static void SetApp(std::wstring const& dir, LPCWSTR exeName = L"minipath.exe")
{
    s_app = dir;
    s_module = dir + L"\\" + exeName;
    Path_ReleaseCaches();
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
}

static void MakeDir(std::wstring const& dir) { SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); }

static bool Exists(std::wstring const& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

static void WriteText(std::wstring const& path, char const* text)
{
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { std::fwprintf(stderr, L"cannot write %ls\n", path.c_str()); ++failures; return; }
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
    CloseHandle(file);
}

static std::string ReadText(std::wstring const& path)
{
    std::string text;
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { return text; }
    char buffer[4096];
    DWORD read = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read) { text.append(buffer, read); }
    CloseHandle(file);
    return text;
}

static std::wstring IniGet(std::wstring const& file, LPCWSTR section, LPCWSTR key)
{
    std::wstring value;
    IniFileGetString(file.c_str(), section, key, L"<none>", value);
    return value;
}

static void TestStringHelpers()
{
    std::wstring arg1;
    std::wstring arg2;
    CHECK(ExtractFirstArgument(L"  \"C:\\a b\\x.exe\"  -p 1 ", arg1, arg2));
    CHECK_STR(arg1, L"C:\\a b\\x.exe");
    CHECK_STR(arg2, L"-p 1");
    CHECK(ExtractFirstArgument(L"x.exe arg", arg1, arg2));
    CHECK_STR(arg1, L"x.exe");
    CHECK_STR(arg2, L"arg");
    CHECK(ExtractFirstArgument(L"x.exe", arg1, arg2));
    CHECK_STR(arg2, L"");
    CHECK(!ExtractFirstArgument(L"", arg1, arg2));
    CHECK(ExtractFirstArgument(L"   ", arg1, arg2));
    CHECK_STR(arg1, L"");
    std::wstring inPlace = L"a b c";
    CHECK(ExtractFirstArgument(inPlace.c_str(), arg1, inPlace));
    CHECK_STR(arg1, L"a");
    CHECK_STR(inPlace, L"b c");

    std::wstring const longArg(300, L'x');
    CHECK(ExtractFirstArgument((L"\"" + longArg + L"\"  -p ").c_str(), arg1, arg2));
    CHECK_STR(arg1, longArg);
    CHECK_STR(arg2, L"-p");

    WCHAR file[MAX_PATH] = L"C:\\a\\b.txt";
    CHECK(GetFilenameStr(file) == file + 5);
    WCHAR bare[MAX_PATH] = L"b.txt";
    CHECK(GetFilenameStr(bare) == bare);

    WCHAR filter[MAX_PATH] = L"a\nb\n";
    PrepareFilterStr(filter);
    CHECK(filter[0] == L'a' && filter[1] == L'\0' && filter[2] == L'b' && filter[3] == L'\0');

    WCHAR trim[MAX_PATH] = L"  a b \t ";
    CHECK(TrimStringW(trim));
    CHECK_STR(trim, L"a b \t");
    WCHAR empty[MAX_PATH] = L"";
    CHECK(!TrimStringW(empty));

    WCHAR tabs[MAX_PATH] = L"a\tb\t";
    StrTab2Space(tabs);
    CHECK_STR(tabs, L"a b ");
}

static void TestLinks()
{
    std::wstring const dir = s_base + L"\\links";
    MakeDir(dir + L"\\target dir");
    WriteText(dir + L"\\target.txt", "x");
    CHECK(!PathIsLnkFile(L""));
    CHECK(!PathIsLnkFile((dir + L"\\target.txt").c_str()));
    CHECK(!PathIsLnkFile((dir + L"\\missing.lnk").c_str()));

    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target.txt").c_str()));
    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target dir").c_str()));
    WIN32_FIND_DATAW data;
    HANDLE const find = FindFirstFileW((dir + L"\\*.lnk").c_str(), &data);
    CHECK(find != INVALID_HANDLE_VALUE);
    int links = 0;
    if (find != INVALID_HANDLE_VALUE) {
        do {
            std::wstring const link = dir + L"\\" + data.cFileName;
            ++links;
            CHECK(PathIsLnkFile(link.c_str()));
            std::wstring target;
            CHECK(PathGetLnkPath(link.c_str(), target));
            std::wstring directory = L"unchanged";
            bool const toDirectory = PathIsLnkToDirectory(link.c_str(), directory);
            if (target.ends_with(L"target dir")) {
                CHECK_STR(target, dir + L"\\target dir");
                CHECK(toDirectory);
                CHECK_STR(directory, dir + L"\\target dir");
            } else {
                CHECK_STR(target, dir + L"\\target.txt");
                CHECK(!toDirectory);
                CHECK_STR(directory, L"unchanged");
            }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    CHECK(links == 2);

    // a second link to the same target gets a free name in the folder
    std::wstring const next = NewLinkFileName(dir.c_str(), (dir + L"\\target.txt").c_str());
    CHECK(next.starts_with(dir + L"\\"));
    CHECK(next.ends_with(L".lnk"));
    CHECK(GetFileAttributesW(next.c_str()) == INVALID_FILE_ATTRIBUTES);

    std::wstring const list = FileOpList(L"C:\\a");
    CHECK(list.size() == 5 && list[4] == L'\0' && wcslen(list.c_str()) == 4);
}

static void TestSearchPathEx()
{
    std::wstring const current = s_base + L"\\cur";
    std::wstring const favorites = s_base + L"\\fav";
    MakeDir(current);
    MakeDir(favorites);
    WriteText(current + L"\\a.txt", "a");
    WriteText(favorites + L"\\b.txt", "b");
    Settings.szCurDir = current;
    Settings.tchFavoritesDir = favorites;

    std::wstring found;
    CHECK(SearchPathEx(L"a.txt", found));
    CHECK_STR(found, current + L"\\a.txt");
    CHECK(SearchPathEx(L"b.txt", found));
    CHECK_STR(found, favorites + L"\\b.txt");
    CHECK(!SearchPathEx(L"missing.txt", found));
    CHECK_STR(found, favorites + L"\\b.txt");
    CHECK(SearchPathEx(L"..", found));
    CHECK_STR(found, s_base);

    Settings.szCurDir = s_base.substr(0, 3);
    CHECK(SearchPathEx(L"..", found));
    CHECK_STR(found, L"*.*");

    CHECK_STR(GetDefaultFavoritesDir(), s_documents);
    std::wstring const documents = s_documents;
    s_documents.clear();
    WCHAR windows[MAX_PATH];
    CHECK(GetWindowsDirectoryW(windows, COUNTOF(windows)) > 0);
    CHECK_STR(GetDefaultFavoritesDir(), windows);
    s_documents = documents;
}

// ---- History and MRU ----

static void TestHistory()
{
    HISTORY history;
    CHECK(History_Init(&history));
    CHECK(!History_CanBack(&history));
    CHECK(History_Add(&history, L"C:\\a"));
    CHECK(History_Add(&history, L"C:\\b"));
    CHECK(!History_Add(&history, L"c:\\B"));
    CHECK(History_Add(&history, L"C:\\c"));

    std::wstring item;
    CHECK(History_Back(&history, item));
    CHECK_STR(item, L"C:\\b");
    CHECK(History_CanForward(&history));
    CHECK(History_Back(&history, item));
    CHECK_STR(item, L"C:\\a");
    CHECK(!History_Back(&history, item));
    CHECK(History_Forward(&history, item));
    CHECK_STR(item, L"C:\\b");

    // Adding after going back drops the forward entries.
    CHECK(History_Add(&history, L"C:\\d"));
    CHECK(!History_CanForward(&history));
    CHECK(History_Back(&history, item));
    CHECK_STR(item, L"C:\\b");

    // A full history drops the oldest entry.
    CHECK(History_Init(&history));
    for (int i = 0; i < HISTORY_ITEMS + 1; ++i) {
        CHECK(History_Add(&history, (L"C:\\" + std::to_wstring(i)).c_str()));
    }
    CHECK(history.iCurItem == HISTORY_ITEMS - 1);
    CHECK_STR(history.psz[0], L"C:\\1");
    CHECK_STR(history.psz[HISTORY_ITEMS - 1], L"C:\\" + std::to_wstring(HISTORY_ITEMS));
    CHECK(!History_Add(nullptr, L"C:\\x"));
}

static void TestMru()
{
    LPMRULIST mru = MRU_Create(L"Test MRU", MRU_NOCASE, 3);
    CHECK(mru && mru->iSize == 3);
    MRU_Add(mru, L"C:\\a");
    MRU_Add(mru, L"C:\\b");
    MRU_Add(mru, L"c:\\A");
    CHECK(MRU_Count(mru) == 2);
    CHECK_STR(MRU_Enum(mru, 0), L"c:\\A");
    CHECK_STR(MRU_Enum(mru, 1), L"C:\\b");
    MRU_Add(mru, L"C:\\c");
    MRU_Add(mru, L"C:\\d");
    CHECK(MRU_Count(mru) == 3);
    CHECK_STR(MRU_Enum(mru, 2), L"c:\\A");
    CHECK_STR(MRU_Enum(mru, 3), L"");
    CHECK(MRU_Delete(mru, 0));
    CHECK_STR(MRU_Enum(mru, 0), L"C:\\c");
    CHECK(MRU_Count(mru) == 2);
    CHECK(!MRU_Delete(mru, 3));
    MRU_Destroy(mru);

    LPMRULIST const exact = MRU_Create(L"Test MRU", 0, MRU_MAXITEMS + 5);
    CHECK(exact->iSize == MRU_MAXITEMS);
    MRU_Add(exact, L"C:\\a");
    MRU_Add(exact, L"c:\\A");
    CHECK(MRU_Count(exact) == 2);
    MRU_Destroy(exact);

    // Saved values are quoted; loading strips the quotes and skips empty entries.
    std::wstring const ini = s_base + L"\\mru.ini";
    WriteText(ini, "[Copy/Move MRU]\r\n01=\"C:\\old\"\r\n02=\r\n03=C:\\unquoted\r\n");
    g_wchIniFile = ini;
    MRU_AddOneItem(L"Copy/Move MRU", L"C:\\new dir");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"01"), L"\"C:\\new dir\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"02"), L"\"C:\\old\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"03"), L"\"C:\\unquoted\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"04"), L"<none>");
    LPMRULIST const loaded = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(loaded));
    CHECK(MRU_Count(loaded) == 3);
    CHECK_STR(MRU_Enum(loaded, 0), L"C:\\new dir");
    MRU_Destroy(loaded);
    MRU_AddOneItem(L"Copy/Move MRU", L"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"01"), L"\"C:\\new dir\"");

    // a long path round-trips whole; a lone quote is kept as it is
    std::wstring const longItem = L"C:\\" + std::wstring(2000, L'x');
    MRU_AddOneItem(L"Copy/Move MRU", longItem.c_str());
    LPMRULIST const reloaded = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(reloaded));
    CHECK_STR(MRU_Enum(reloaded, 0), longItem);
    MRU_Destroy(reloaded);
    WriteText(ini, "[Copy/Move MRU]\r\n01=\"\r\n");
    LPMRULIST const quote = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(quote));
    CHECK_STR(MRU_Enum(quote, 0), L"\"");
    MRU_Destroy(quote);
    g_wchIniFile.clear();
    CHECK(!IsIniFileCached());
}

// ---- INI access ----

static void TestIniCache()
{
    std::wstring const ini = s_base + L"\\cache.ini";
    CHECK(!LoadIniFileCache(L""));
    CHECK(!LoadIniFileCache((s_base + L"\\missing.ini").c_str()));
    CHECK(!IsIniFileCached());
    CHECK(!SaveIniFileCache(ini.c_str()));
    CHECK(!Exists(ini));

    WriteText(ini, "[S]\r\ntext=value\r\nnumber=42\r\nflag=true\r\n[Other]\r\nk=v\r\n");
    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IsIniFileCached());
    WCHAR value[MAX_PATH];
    CHECK(IniSectionGetString(L"S", L"text", L"def", value, COUNTOF(value)) == 5);
    CHECK_STR(value, L"value");
    CHECK(IniSectionGetString(L"S", L"missing", L"def", value, COUNTOF(value)) == 3);
    CHECK(IniSectionGetInt(L"S", L"number", 0) == 42);
    CHECK(IniSectionGetInt(L"S", L"missing", -7) == -7);
    CHECK(IniSectionGetBool(L"S", L"flag", false));
    CHECK(IniSectionGetString(L"S", L"text", L"", value, 3) == 2);
    CHECK_STR(value, L"va");

    // The string form reads the whole value; its default may point into the result.
    std::wstring const longValue(PATHLONG_MAX_CCH + 10, L'v');
    CHECK(IniSectionSetString(L"S", L"long", longValue.c_str()));
    std::wstring read;
    CHECK(IniSectionGetString(L"S", L"long", L"", read) == longValue.size());
    read = L"own";
    CHECK(IniSectionGetString(L"S", L"missing", read.c_str(), read) == 3);
    CHECK_STR(read, L"own");
    CHECK(IniSectionDelete(L"S", L"long", false));

    CHECK(IniSectionSetString(L"S", L"path", L"C:\\a b"));
    CHECK(IniSectionSetInt(L"S", L"int", -5));
    CHECK(IniSectionSetBool(L"S", L"bool", false));
    CHECK(IniSectionDelete(L"S", L"text", false));
    CHECK(IniSectionClear(L"Other", false));
    CHECK(SaveIniFileCache(ini.c_str()));
    CHECK(ResetIniFileCache());
    CHECK(!IsIniFileCached());

    std::string const text = ReadText(ini);
    CHECK(text.starts_with("\xEF\xBB\xBF"));
    CHECK(text.find("[Other]") != std::string::npos);
    CHECK(text.find("k=") == std::string::npos);
    CHECK_STR(IniGet(ini, L"S", L"path"), L"C:\\a b");
    CHECK_STR(IniGet(ini, L"S", L"int"), L"-5");
    CHECK_STR(IniGet(ini, L"S", L"bool"), L"false");
    CHECK_STR(IniGet(ini, L"S", L"text"), L"<none>");

    {
        IniCacheSaveGuard const guard(ini.c_str());
        CHECK(LoadIniFileCache(ini.c_str()));
        CHECK(IniSectionSetString(L"S", L"guarded", L"1"));
    }
    CHECK_STR(IniGet(ini, L"S", L"guarded"), L"1");
    CHECK(!IsIniFileCached());
    {
        IniCacheResetGuard const guard;
        CHECK(LoadIniFileCache(ini.c_str()));
    }
    CHECK(!IsIniFileCached());
}

// A failed save leaves the INI with its previous content, whether the file would grow or shrink.
static void TestIniSaveFailure()
{
    std::wstring const ini = s_base + L"\\savefail.ini";
    std::string const before = "[S]\r\nk=v\r\n";
    std::wstring const longValue(4000, L'x');

    WriteText(ini, before.c_str());
    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IniSectionSetString(L"S", L"long", longValue.c_str()));
    s_resizeFailures = 1; // the new size cannot be reserved
    SetLastError(ERROR_SUCCESS);
    CHECK(!SaveIniFileCache(ini.c_str()));
    CHECK(GetLastError() == ERROR_DISK_FULL);
    CHECK(s_resizeFailures == 0 && ReadText(ini) == before);
    s_writeFailures = 1; // the write stops halfway
    SetLastError(ERROR_SUCCESS);
    CHECK(!SaveIniFileCache(ini.c_str()));
    CHECK(GetLastError() == ERROR_DISK_FULL);
    CHECK(s_writeFailures == 0 && ReadText(ini) == before);
    CHECK(SaveIniFileCache(ini.c_str()));
    CHECK(ResetIniFileCache());
    std::string const grown = ReadText(ini);
    CHECK(grown.size() > 4000);
    CHECK_STR(IniGet(ini, L"S", L"long"), longValue);

    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IniSectionDelete(L"S", L"long", false));
    s_writeFailures = 1;
    CHECK(!SaveIniFileCache(ini.c_str()));
    CHECK(ReadText(ini) == grown);
    CHECK(ResetIniFileCache());

    int const boxes = messageBoxes;
    s_writeFailures = 1;
    CHECK(!IniFileSetString(ini.c_str(), L"S", L"k", L"changed"));
    CHECK(ReadText(ini) == grown);
    CHECK(messageBoxes == boxes + 1);
    s_resizeFailures = 1;
    CHECK(!IniFileSetString(ini.c_str(), L"S", L"added", longValue.c_str()));
    CHECK(ReadText(ini) == grown);
    CHECK(messageBoxes == boxes + 1); // later failed updates of the session go to the debugger output only
    CHECK(IniFileSetString(ini.c_str(), L"S", L"k", L"changed"));
    CHECK_STR(IniGet(ini, L"S", L"k"), L"changed");
    CHECK(s_writeFailures == 0 && s_resizeFailures == 0);
}

static void CALLBACK CollectKey(LPCWSTR key, LPCWSTR value);
static std::wstring s_collected;
static void CALLBACK CollectKey(LPCWSTR key, LPCWSTR value) { s_collected += std::wstring(key) + L"=" + value + L";"; }

static void TestIniFileAccess()
{
    std::wstring const ini = s_base + L"\\file.ini";
    WCHAR value[MAX_PATH];
    CHECK(IniFileGetString(L"", L"S", L"k", L"def", value, COUNTOF(value)) == 3);
    int const boxes = messageBoxes;
    CHECK(IniFileGetString(ini.c_str(), L"S", L"k", L"def", value, COUNTOF(value)) == 3);
    CHECK(messageBoxes == boxes + 1);  // a missing file reports an error
    CHECK(!IniFileSetString(L"", L"S", L"k", L"v"));

    CHECK(IniFileSetString(ini.c_str(), L"S", L"b", L"2"));
    CHECK(IniFileSetString(ini.c_str(), L"S", L"a", L"1"));
    CHECK(IniFileSetLong(ini.c_str(), L"S", L"n", 7));
    CHECK(IniFileSetBool(ini.c_str(), L"S", L"f", true));
    CHECK(IniFileGetLong(ini.c_str(), L"S", L"n", 0) == 7);
    CHECK_STR(IniGet(ini, L"S", L"f"), L"true");
    CHECK(IniFileGetLong(L"", L"S", L"n", 3) == 3);
    CHECK(IniFileDelete(ini.c_str(), L"S", L"f", false));
    CHECK_STR(IniGet(ini, L"S", L"f"), L"<none>");
    std::wstring const longPath = L"C:\\" + std::wstring(400, L'p');
    CHECK(IniFileSetString(ini.c_str(), L"S", L"long", longPath.c_str()));
    std::wstring read;
    CHECK(IniFileGetString(ini.c_str(), L"S", L"long", L"", read) == longPath.size());
    CHECK_STR(read, longPath);
    CHECK(IniFileGetString(L"", L"S", L"long", L"def", read) == 3);
    CHECK(IniFileDelete(ini.c_str(), L"S", L"long", false));
    s_collected.clear();
    CHECK(IniFileIterateSection(ini.c_str(), L"S", CollectKey));
    CHECK_STR(s_collected, L"b=2;a=1;n=7;");
    CHECK(ReadText(ini).starts_with("\xEF\xBB\xBF"));
}

// ---- INI file discovery ----

static void TestCheckIniFile()
{
    SetApp(s_base + L"\\find1");
    WriteText(s_app + L"\\minipath.ini", "[Settings]\r\n");
    MakeDir(s_appData + L"\\Rizonesoft\\Notepad3");
    MakeDir(s_profile);
    WriteText(s_appData + L"\\Rizonesoft\\Notepad3\\only_appdata.ini", "");
    WriteText(s_profile + L"\\only_home.ini", "");

    std::wstring file = L"minipath.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\minipath.ini");
    file = L"only_appdata.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_appData + L"\\Rizonesoft\\Notepad3\\only_appdata.ini");
    file = L"only_home.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_profile + L"\\only_home.ini");
    file = L"nowhere.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 0);
    CHECK_STR(file, L"nowhere.ini");
    SetEnvironmentVariableW(L"MPTEST_APP", s_app.c_str());
    file = L"%MPTEST_APP%\\minipath.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\minipath.ini");
    file = s_app + L"\\absent.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 0);

    // Redirection: an existing target replaces the file; a missing one is created with a [minipath] section.
    WriteText(s_app + L"\\redirect.ini", "");
    WriteText(s_app + L"\\admin.ini", "[minipath]\r\nminipath.ini=redirect.ini\r\n");
    file = s_app + L"\\admin.ini";
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\redirect.ini");
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 0);
    CHECK_STR(file, s_app + L"\\redirect.ini");
    WriteText(s_app + L"\\admin.ini", "[minipath]\r\nminipath.ini=created\\new.ini\r\n");
    file = s_app + L"\\admin.ini";
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\created\\new.ini");
    CHECK(ReadText(s_app + L"\\created\\new.ini").find("[minipath]") != std::string::npos);
}

static void TestFindIniFile()
{
    SetApp(s_base + L"\\find2");
    WriteText(s_app + L"\\minipath.ini", "");
    WriteText(s_app + L"\\Notepad3.ini", "");
    g_wchIniFile.clear();
    CHECK(FindIniFile() == 1);
    CHECK_STR(g_wchIniFile, s_app + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, s_app + L"\\Notepad3.ini");

    SetApp(s_base + L"\\find3");
    g_wchIniFile.clear();
    CHECK(FindIniFile() == 0);
    CHECK_STR(g_wchIniFile, s_app + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, s_app + L"\\Notepad3.ini");

    g_wchIniFile = L"*?";
    CHECK(FindIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"*?");

    // A relative /f path resolves against the working directory, even when the file exists beside the program.
    std::wstring previous;
    CHECK(Path_GetCurrentDirectoryText(previous));
    std::wstring const launch = s_base + L"\\launch";
    SHCreateDirectoryExW(nullptr, launch.c_str(), nullptr);
    CHECK(SetCurrentDirectoryW(launch.c_str()));
    Path_ReleaseCaches();
    SHCreateDirectoryExW(nullptr, (s_app + L"\\rel").c_str(), nullptr);
    WriteText(s_app + L"\\rel\\x.ini", "");
    g_wchIniFile = L"rel\\x.ini";
    CHECK(FindIniFile() == 1);
    CHECK_STR(g_wchIniFile, launch + L"\\rel\\x.ini");

    // A path given with /f is not cut at MAX_PATH.
    std::wstring const longName(300, L'n');
    g_wchIniFile = L"rel\\" + longName + L".ini";
    CHECK(FindIniFile() == 1);
    CHECK(g_wchIniFile.ends_with(launch + L"\\rel\\" + longName + L".ini"));
    CHECK(SetCurrentDirectoryW(previous.c_str()));
    Path_ReleaseCaches();
}

static void TestTestIniFile()
{
    g_wchIniFile = L"*?";
    g_wchIniFile2 = L"x";
    CHECK(TestIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"");
    CHECK_STR(g_wchIniFile2, L"");

    // A directory gets the module's INI name, then minipath.ini.
    SetApp(s_base + L"\\find4", L"mp64.exe");
    std::wstring const dir = s_base + L"\\inidir";
    MakeDir(dir);
    WriteText(dir + L"\\minipath.ini", "");
    g_wchIniFile = dir;
    g_wchNP3IniFile.clear();
    CHECK(TestIniFile() == 1);
    CHECK_STR(g_wchIniFile, dir + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, L"");

    // Notepad3's directory gets Notepad3.ini.
    WriteText(dir + L"\\Notepad3.ini", "");
    g_wchNP3IniFile = dir + L"\\";
    CHECK(TestIniFile() == 1);
    CHECK_STR(g_wchNP3IniFile, dir + L"\\Notepad3.ini");

    std::wstring const empty = s_base + L"\\emptydir\\";
    MakeDir(empty);
    g_wchIniFile = empty;
    CHECK(TestIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"");
    CHECK_STR(g_wchIniFile2, empty + L"mp64.ini");
}

// ---- Settings ----

static void LoadFrom(std::wstring const& ini, std::wstring const& np3Ini)
{
    g_wchIniFile = ini;
    g_wchNP3IniFile = np3Ini;
    Settings = SETTINGS_T{};
    Defaults = SETTINGS_T{};
    InitDefaultSettings();
    LoadSettings();
}

static void TestSettings()
{
    SetApp(s_base + L"\\settings");
    std::wstring const ini = s_app + L"\\minipath.ini";
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\nQuikview.exe=qv\\viewer.exe\r\nQuikviewParams=-x\r\n"
                   "OpenWithDir=%MPTEST_DIR%\\ow\r\nFileFilter=*.txt\r\n[Toolbar Images]\r\nBitmapDefault=tb.bmp\r\n");
    LoadFrom(ini, L"");
    CHECK_STR(Settings.tchFavoritesDir, s_app + L"\\fav");
    CHECK(!Settings.bNP3sFavoritesSettings);
    CHECK_STR(Settings.szQuickview, s_app + L"\\qv\\viewer.exe");
    CHECK(!Settings.bHasQuickview);
    CHECK_STR(Settings.szQuickviewParams, L"-x");
    CHECK_STR(Settings.tchOpenWithDir, s_base + L"\\env\\ow");
    CHECK_STR(Settings.tchFilter, L"*.txt");
    CHECK_STR(Settings.tchToolbarBitmap, L"tb.bmp");
    CHECK(!IsIniFileCached());

    // Saving makes the paths application-relative again (directories end in a separator) and keeps the Quick View
    // path and parameters apart.
    SaveSettings(false);
    CHECK(!IsIniFileCached());  // the save guard resets the cache
    CHECK_STR(IniGet(ini, L"Settings", L"Favorites"), L"fav\\");
    CHECK_STR(IniGet(ini, L"Settings", L"Quikview.exe"), L"qv\\viewer.exe");
    CHECK_STR(IniGet(ini, L"Settings", L"QuikviewParams"), L"-x");
    CHECK_STR(IniGet(ini, L"Settings", L"OpenWithDir"), L"..\\env\\ow\\");
    CHECK_STR(IniGet(ini, L"Settings", L"FileFilter"), L"*.txt");
    CHECK_STR(IniGet(ini, L"Settings", L"SaveSettings"), L"<none>");
    LoadFrom(ini, L"");
    CHECK_STR(Settings.szQuickview, s_app + L"\\qv\\viewer.exe");
    CHECK_STR(Settings.szQuickviewParams, L"-x");
    // Empty parameters delete their key only.
    Settings.szQuickviewParams.clear();
    SaveSettings(false);
    CHECK_STR(IniGet(ini, L"Settings", L"Quikview.exe"), L"qv\\viewer.exe");
    CHECK_STR(IniGet(ini, L"Settings", L"QuikviewParams"), L"<none>");

    // Values over MAX_PATH load and save whole.
    std::wstring const longDir = L"Q:\\" + std::wstring(300, L'l');
    WriteText(ini, ("[Settings]\r\nFavorites=Q:\\" + std::string(300, 'l') + "\r\n").c_str());
    LoadFrom(ini, L"");
    CHECK(Settings.tchFavoritesDir.ends_with(longDir.substr(2)));
    SaveSettings(false);
    CHECK(IniGet(ini, L"Settings", L"Favorites").ends_with(longDir.substr(2)));

    // Missing values: known folders and the system viewer.
    WriteText(ini, "[Settings]\r\n");
    LoadFrom(ini, L"");
    CHECK_STR(Settings.tchFavoritesDir, s_documents);
    WCHAR viewer[MAX_PATH];
    GetSystemDirectoryW(viewer, COUNTOF(viewer));
    CHECK_STR(Settings.szQuickview, std::wstring(viewer) + L"\\Viewers\\Quikview.exe");
    CHECK_STR(SystemQuickviewPath(), Settings.szQuickview);
    CHECK_STR(Settings.tchOpenWithDir, s_desktop);
    CHECK_STR(Settings.tchFilter, L"*.*");

    // Notepad3's INI supplies missing favorites and Open With directories.
    std::wstring const np3Ini = s_app + L"\\Notepad3.ini";
    WriteText(np3Ini, "[Settings]\r\nFavorites=Q:\\np3fav\r\nOpenWithDir=np3ow\r\n");
    LoadFrom(ini, np3Ini);
    CHECK(Settings.bNP3sFavoritesSettings);
    CHECK_STR(Settings.tchFavoritesDir, L"Q:\\np3fav");
    CHECK_STR(Settings.tchOpenWithDir, s_app + L"\\np3ow");
    int const boxes = messageBoxes;
    LoadFrom(ini, s_app + L"\\absent.ini");
    CHECK(messageBoxes == boxes); // the session's first failed read was shown above
    CHECK_STR(Settings.tchFavoritesDir, s_documents);

    // Without SaveSettings only that flag (and the MRU directory) is written.
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\n");
    LoadFrom(ini, L"");
    Settings.bSaveSettings = false;
    Settings.iStartupDir = 1;
    Settings.szCurDir = L"C:\\cur";
    Settings.tchFavoritesDir = L"C:\\changed";
    SaveSettings(false);
    CHECK_STR(IniGet(ini, L"Settings", L"SaveSettings"), L"false");
    CHECK_STR(IniGet(ini, L"Settings", L"MRUDirectory"), L"C:\\cur");
    CHECK_STR(IniGet(ini, L"Settings", L"Favorites"), L".\\fav");

    g_wchIniFile.clear();
    SaveSettings(true);  // no INI file: nothing to do
}

int wmain()
{
    WCHAR exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, COUNTOF(exe));
    PathRemoveFileSpecW(exe);
    s_base = std::wstring(exe) + L"\\mp";
    s_base[0] = static_cast<wchar_t>(towupper(s_base[0]));
    s_documents = s_base + L"\\docs";
    s_appData = s_base + L"\\appdata";
    s_profile = s_base + L"\\home";
    s_desktop = s_base + L"\\desktop";
    s_favorites = s_base + L"\\favorites";
    s_programs = std::wstring(1, s_base[0] == L'W' ? L'V' : L'W') + L":\\Program Files";
    MakeDir(s_base);
    SetEnvironmentVariableW(L"MPTEST_DIR", (s_base + L"\\env").c_str());

    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) { return 2; }
    TestStringHelpers();
    TestLinks();
    TestSearchPathEx();
    TestHistory();
    TestMru();
    TestIniCache();
    TestIniSaveFailure();
    TestIniFileAccess();
    TestCheckIniFile();
    TestFindIniFile();
    TestTestIniFile();
    TestSettings();
    CoUninitialize();

    std::printf("MiniPath checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
