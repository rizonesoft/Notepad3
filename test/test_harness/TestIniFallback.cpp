#include <windows.h>
#include <shlobj.h>
#include <strsafe.h>
#include <cassert>
#include <cstdio>
#include <string>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
FLAGS_T Flags{};
PATHS_T Paths{};
CONSTANTS_T const Constants{};

static bool exists;
static bool createSuccess;
static bool checkSuccess;
static bool expandSuccess = true;
static bool relative;
static bool absoluteSuccess = true;
static bool realAbsolute;
static int creates, saves, warnings, diagnostics, errors;
static DWORD reportedError;
static std::wstring createdPath;
static LPCWSTR redirectValue = L"C:\\User\\Notepad3.ini";
static LPCWSTR secondRedirectValue;
static int redirectReads;
extern void TestSetCacheMode(int);

void DiagLog(const wchar_t*, ...) { ++diagnostics; }
static int moduleEnvCalls;
static bool moduleEnvNull;
static WCHAR moduleEnvValue[PATHLONG_MAX_CCH];
static int iniCheckCalls;
static BOOL WINAPI TestSetEnvironmentVariable(LPCWSTR name, LPCWSTR value)
{
    ++moduleEnvCalls;
    moduleEnvNull = !value;
    if (wcscmp(name, NOTEPAD3_MODULE_DIR_ENV_VAR) != 0) { return FALSE; }
    StringCchCopyW(moduleEnvValue, ARRAYSIZE(moduleEnvValue), value ? value : L"");
    return TRUE;
}
static bool TestCheck(std::wstring&) { ++iniCheckCalls; return checkSuccess; }
static void TestLoadRedirect(LPCWSTR) {}
static bool TestExpandText(std::wstring&) { return expandSuccess; }
static bool TestRelativeText(LPCWSTR) { return relative; }
static DWORD TestAbsoluteFromAppText(std::wstring& path, bool expand)
{
    if (realAbsolute) { return Path_AbsoluteFromAppText(path, expand); }
    return absoluteSuccess ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}
static DWORD TestCanonicalizeText(std::wstring&, LPCWSTR) { return ERROR_SUCCESS; }
static LPCWSTR normalizedValue;
static DWORD TestNormalizeText(std::wstring& path, LPCWSTR, bool, bool, bool)
{
    if (normalizedValue) { path = normalizedValue; }
    return ERROR_SUCCESS;
}
static size_t TestReadRedirect(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR output, size_t count)
{
    LPCWSTR value = (redirectReads++ && secondRedirectValue) ? secondRedirectValue : redirectValue;
    StringCchCopyW(output, count, value);
    return wcslen(output);
}
static DWORD createdSize; // the size CreateIniFile reports: 0 for a new or empty file
static bool TestCreateIni(LPCWSTR path, DWORD* size)
{
    ++creates;
    createdPath = path ? path : L"";
    if (size) { *size = createdSize; }
    return createSuccess;
}
static DWORD TestAttributes(LPCWSTR) { return exists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES; }
static DWORD queryError;
static bool realQuery;
static std::wstring firstQueriedPath;
static DWORD TestQuery(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (firstQueriedPath.empty()) { firstQueriedPath = path; }
    if (queryError) { return queryError; }
    if (realQuery) { return Path_QueryAttributesPath(path, data); }
    data->dwFileAttributes = TestAttributes(path);
    return ERROR_SUCCESS;
}
static bool TestSetAttributes(LPCWSTR, DWORD) { return true; }
static bool TestAccess(LPCWSTR, DWORD) { return true; }
static bool TestSave(bool) { ++saves; return true; }
static LONG messageAnswer = IDYES;
static LONG TestMessage(UINT, LPCWSTR, UINT, ...) { ++warnings; return messageAnswer; }
static int mutexInits, themeUpdates;
void InitIniFileSaveMutex() { ++mutexInits; }
static void Style_UpdateStdThemeFile() { ++themeUpdates; }
static bool TestYes(LONG answer) { return LOWORD(answer) == IDYES; }
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static bool cached;
static int cacheLoads, cacheSaves;
static bool TestIsCached() { return cached; }
static bool TestResetCache() { cached = false; return true; }
static bool TestLoadCache(LPCWSTR) { ++cacheLoads; cached = true; return true; }
static bool TestSaveCache(LPCWSTR) { ++cacheSaves; return true; }

#define _CheckAndSetIniFile TestCheck
#define _LoadRedirectDefaultDirectory TestLoadRedirect
#define IniFileGetString TestReadRedirect
#define Path_ExpandEnvStringsText TestExpandText
#define Path_IsRelativePath TestRelativeText
#define Path_AbsoluteFromAppText TestAbsoluteFromAppText
#define Path_CanonicalizeText TestCanonicalizeText
#define Path_NormalizeText TestNormalizeText
#define CreateIniFile TestCreateIni
#define Path_QueryAttributesPath TestQuery
#define Path_SetFileAttributesPath TestSetAttributes
#define CanAccessPath TestAccess
#define SaveAllSettings TestSave
#define InfoBoxLng TestMessage
#define IsYesOkay TestYes
#define InfoBoxLastError TestError
#define SetEnvironmentVariableW TestSetEnvironmentVariable
#define IsIniFileCached TestIsCached
#define ResetIniFileCache TestResetCache
#define LoadIniFileCache TestLoadCache
#define SaveIniFileCache TestSaveCache
#define IDS_MUI_CREATEINI_FAIL 1
#define IDS_MUI_INIFILE_READONLY 2
#define IDS_MUI_SAVEDSETTINGS 3
#define IDS_MUI_WRITEINI_FAIL 4
#define IDS_MUI_INIFILE_OVERWRITE 5
#define SAPPNAME "Notepad3"
#include "IniFallback.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void SetFallback(LPCWSTR text)
{
    Paths.IniFileDefault = text;
}
static LPCWSTR GetFallback()
{
    return Paths.IniFileDefault.c_str();
}

int main()
{
    Paths.ModuleDirectory = L"C:\\App";
    createdPath.reserve(512);

    TestSetCacheMode(1);
    CHECK(Path_GetAppDirectoryText(Paths.ModuleDirectory) && Paths.ModuleDirectory == L"D:\\first");
    Globals.CmdLnFlag_NoIniFile = true;
    Paths.IniFile.clear();
    CHECK(!FindIniFile() && moduleEnvCalls == 1 && !moduleEnvNull);
    CHECK(wcscmp(moduleEnvValue, L"D:\\first") == 0);
    CHECK(Paths.IniFile.empty());
    CHECK(iniCheckCalls == 0);
    Globals.CmdLnFlag_NoIniFile = false;
    Paths.IniFile = L"C:\\chosen.ini";
    checkSuccess = true;
    CHECK(FindIniFile() && iniCheckCalls == 1 && Paths.IniFile == L"C:\\chosen.ini");
    checkSuccess = false;
    Paths.IniFile.clear();
    CHECK(!FindIniFile() && iniCheckCalls == 3);
    CHECK(Paths.IniFile == L"D:\\first\\Notepad3.ini");
    // Without a module path the search ends and stores no name.
    Path_ReleaseCaches();
    TestSetCacheMode(3);
    Paths.IniFile.clear();
    CHECK(!FindIniFile() && iniCheckCalls == 3 && Paths.IniFile.empty());
    Path_ReleaseCaches();
    TestSetCacheMode(0);
    Paths.ModuleDirectory = L"C:\\App";

    // The resolved path is stored normalized.
    checkSuccess = true;
    normalizedValue = L"C:\\normalized\\Notepad3.ini";
    Paths.IniFile = L"C:\\a.ini";
    exists = true;
    CHECK(TestIniFile() && Paths.IniFile == L"C:\\normalized\\Notepad3.ini");
    Paths.IniFile = L"C:\\a.ini";
    CHECK(FindIniFile() && Paths.IniFile == L"C:\\normalized\\Notepad3.ini");
    normalizedValue = nullptr;
    checkSuccess = false;

    SetFallback(L"C:\\old.ini");
    Globals.CmdLnFlag_NoIniFile = true;
    Paths.IniFile = L"C:\\ignored.ini";
    CHECK(!TestIniFile() && Paths.IniFile.empty() && !*GetFallback());
    Globals.CmdLnFlag_NoIniFile = false;

    Paths.IniFile = L"C:\\missing.ini";
    exists = false;
    CHECK(!TestIniFile() && Paths.IniFile.empty());
    CHECK(wcscmp(GetFallback(), L"C:\\missing.ini") == 0);

    std::wstring admin(L"C:\\admin.ini");
    exists = true;
    createSuccess = false;
    creates = 0;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == 1 && createdPath == redirectValue);
    CHECK(wcscmp(GetFallback(), redirectValue) == 0);
    CHECK(admin == L"C:\\admin.ini");
    // The redirecting INI is load-only: "Save Settings Now" creates the target and saves there, never into it.
    Paths.IniFile = L"C:\\admin.ini";
    CHECK(_IsLoadOnlyIniFile(L"c:\\ADMIN.ini") && !_IsLoadOnlyIniFile(redirectValue));
    saves = 0;
    CmdSaveSettingsNow();
    CHECK(creates == 2 && saves == 0 && Paths.IniFile == L"C:\\admin.ini" && wcscmp(GetFallback(), redirectValue) == 0);
    createSuccess = true;
    // A target that has content by then is overwritten only on a Yes; a No keeps the session load-only.
    createdSize = 10;
    messageAnswer = IDNO;
    int const beforeOverwrite = warnings;
    CmdSaveSettingsNow();
    CHECK(creates == 3 && saves == 0 && warnings == beforeOverwrite + 1 && mutexInits == 0 && themeUpdates == 0);
    CHECK(Paths.IniFile == L"C:\\admin.ini" && wcscmp(GetFallback(), redirectValue) == 0 && !Globals.bCanSaveIniFile);
    createdSize = 0;
    messageAnswer = IDYES;
    CmdSaveSettingsNow();
    CHECK(creates == 4 && saves == 1 && createdPath == redirectValue && !*GetFallback());
    CHECK(Paths.IniFile == redirectValue && Globals.bIniFileFromScratch && !_IsLoadOnlyIniFile(redirectValue));
    // the switch moves the save mutex and the standard theme to the target; an empty target asks nothing
    // (the one box after the question is the "settings saved" information)
    CHECK(mutexInits == 1 && themeUpdates == 1 && warnings == beforeOverwrite + 2);

    // Without an INI the retained target is created the same way.
    Paths.IniFile.clear();
    SetFallback(redirectValue);
    CHECK(!_IsLoadOnlyIniFile(redirectValue));
    createSuccess = false;
    CmdSaveSettingsNow();
    CHECK(creates == 5 && Paths.IniFile.empty() && wcscmp(GetFallback(), redirectValue) == 0);
    createSuccess = true;
    Globals.bIniFileFromScratch = false;
    CmdSaveSettingsNow();
    CHECK(creates == 6 && createdPath == redirectValue && !*GetFallback());
    CHECK(Paths.IniFile == redirectValue && Globals.bIniFileFromScratch && mutexInits == 2 && themeUpdates == 2);

    admin = L"C:\\admin.ini";
    exists = true;
    createSuccess = false;
    std::wstring boundary(PATHLONG_MAX_CCH - 1, L'x');
    redirectValue = boundary.c_str();
    int const beforeBoundary = creates;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == beforeBoundary + 1 && createdPath == boundary);
    int const beforeRetry = creates;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 2));
    CHECK(creates == beforeRetry + 1 && admin == L"C:\\admin.ini"); // a failed creation is not attempted again
    SetFallback(L"C:\\existing-fallback.ini");
    std::wstring oversized(PATHLONG_MAX_CCH, L'x');
    redirectValue = oversized.c_str();
    int const beforeOversized = creates;
    int const beforeOversizedDiagnostics = diagnostics;
    bool const redirected = _HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1);
    CHECK(!redirected && creates == beforeOversized);
    CHECK(diagnostics == beforeOversizedDiagnostics + 1);
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);
    CHECK(admin == L"C:\\admin.ini");

    redirectValue = L"";
    int const beforeEmpty = diagnostics;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == beforeOversized && diagnostics == beforeEmpty);

    redirectValue = L"C:\\long-redirect-settings-directory\\Notepad3.ini";
    int const beforePreparation = creates;
    int const beforeDiagnostics = diagnostics;
    expandSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    expandSuccess = true;
    relative = true;
    absoluteSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    relative = false;
    absoluteSuccess = true;
    CHECK(creates == beforePreparation && diagnostics == beforeDiagnostics + 2);
    CHECK(admin == L"C:\\admin.ini");
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);

    checkSuccess = true;
    redirectReads = 0;
    secondRedirectValue = oversized.c_str();
    int const beforeChain = diagnostics;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 2));
    CHECK(admin == redirectValue);
    CHECK(creates == beforePreparation && diagnostics == beforeChain + 1);

    // A failed query keeps the INI instead of falling back, follows its redirect, and stops the save.
    exists = false;
    queryError = ERROR_ACCESS_DENIED;
    Paths.IniFile = L"C:\\locked\\Notepad3.ini";
    SetFallback(L"C:\\unchanged-fallback.ini");
    int const beforeQuery = diagnostics;
    CHECK(TestIniFile() && Paths.IniFile == L"C:\\locked\\Notepad3.ini");
    CHECK(wcscmp(GetFallback(), L"C:\\unchanged-fallback.ini") == 0 && diagnostics == beforeQuery + 1);
    admin = L"C:\\admin.ini";
    redirectReads = 0;
    secondRedirectValue = nullptr;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1) && redirectReads == 1 && admin == redirectValue);
    queryError = 0;
    admin = L"C:\\admin.ini";
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1) && redirectReads == 1);
    queryError = ERROR_ACCESS_DENIED;
    Globals.bCanSaveIniFile = false;
    SetFallback(L"");
    int const beforeSaves = saves;
    int const beforeSaveErrors = errors;
    CmdSaveSettingsNow();
    CHECK(saves == beforeSaves && errors == beforeSaveErrors + 1 && reportedError == ERROR_ACCESS_DENIED);
    queryError = 0;

    // CreateIniFile must not truncate an INI whose query fails.
    WCHAR tempDirectory[MAX_PATH];
    CHECK(GetTempPathW(ARRAYSIZE(tempDirectory), tempDirectory) > 0);
    std::wstring const iniPath = std::wstring(tempDirectory) + L"np3-create-ini-" + std::to_wstring(GetCurrentProcessId()) + L".ini";
    HANDLE const iniFile = CreateFileW(iniPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(iniFile != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    CHECK(WriteFile(iniFile, "keep", 4, &written, NULL) && written == 4);
    CloseHandle(iniFile);
    realQuery = true;
    DWORD size = 0;
    int const beforeCreateErrors = errors;
    queryError = ERROR_ACCESS_DENIED;
    CHECK(!TestRealCreateIni(iniPath.c_str(), &size) && errors == beforeCreateErrors + 1 && reportedError == ERROR_ACCESS_DENIED);
    queryError = 0;
    CHECK(TestRealCreateIni(iniPath.c_str(), &size) && size == 4);
    CHECK(DeleteFileW(iniPath.c_str()));
    CHECK(TestRealCreateIni(iniPath.c_str(), &size) && size == 0);
    CHECK(DeleteFileW(iniPath.c_str()));
    realQuery = false;

    // settings opener stack: nested opens share one cache; the outermost close saves once if any close asked to
    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    createSuccess = true;
    cached = false;
    cacheLoads = cacheSaves = 0;
    CHECK(OpenSettingsFile("outer") && OpenSettingsFile("inner") && cacheLoads == 1);
    CHECK(!CloseSettingsFile("inner", true) && cached && cacheSaves == 0);
    CHECK(CloseSettingsFile("outer", false) && !cached && cacheSaves == 1);
    CHECK(OpenSettingsFile("readonly") && !CloseSettingsFile("readonly", false) && !cached && cacheSaves == 1);
    // nesting deeper than the name slots still balances
    for (int depth = 0; depth < 12; ++depth) {
        CHECK(OpenSettingsFile("deep"));
    }
    for (int depth = 1; depth < 12; ++depth) {
        CHECK(!CloseSettingsFile("deep", true) && cached);
    }
    CHECK(CloseSettingsFile("deep", true) && !cached && cacheSaves == 2);
    CHECK(!CloseSettingsFile("unopened", true) && cacheSaves == 2);
    // a cache marked incomplete is not saved; the next load clears the mark
    CHECK(OpenSettingsFile("discard"));
    s_bIFCDiscard = true;
    CHECK(!CloseSettingsFile("discard", true) && !cached && cacheSaves == 2);
    CHECK(OpenSettingsFile("after") && CloseSettingsFile("after", true) && cacheSaves == 3);
    // without a save permission nothing is written, but the stack still balances
    createSuccess = false;
    CHECK(OpenSettingsFile("nosave") && !CloseSettingsFile("nosave", true) && cached && cacheSaves == 3);
    cached = false;

    // A relative INI path or redirect target is relative to the application directory.
    Path_ReleaseCaches();
    TestSetCacheMode(1);
    relative = true;
    realAbsolute = true;
    exists = true;
    std::wstring relativeIni(L"sub\\np3.ini");
    firstQueriedPath.clear();
    CHECK(TestRealCheckIni(relativeIni) && relativeIni == L"D:\\first\\sub\\np3.ini");
    CHECK(firstQueriedPath == L"D:\\first\\sub\\np3.ini");
    // A path that fails to expand is not looked up; the alternates are.
    expandSuccess = false;
    relativeIni = L"sub\\np3.ini";
    firstQueriedPath.clear();
    CHECK(TestRealCheckIni(relativeIni) && relativeIni != L"D:\\first\\sub\\np3.ini");
    CHECK(firstQueriedPath.ends_with(L"\\Rizonesoft\\Notepad3\\np3.ini"));
    expandSuccess = true;
    admin = L"C:\\admin.ini";
    redirectValue = L"sub\\np3.ini";
    redirectReads = 0;
    checkSuccess = false;
    createSuccess = true;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(createdPath == L"D:\\first\\sub\\np3.ini" && admin == createdPath);
    // Without an application directory the relative path is not looked up; the alternates are.
    Path_ReleaseCaches();
    TestSetCacheMode(3);
    relativeIni = L"sub\\np3.ini";
    firstQueriedPath.clear();
    CHECK(TestRealCheckIni(relativeIni) && relativeIni != L"sub\\np3.ini");
    CHECK(firstQueriedPath.size() > 25 && firstQueriedPath.ends_with(L"\\Rizonesoft\\Notepad3\\np3.ini"));
    Path_ReleaseCaches();
    TestSetCacheMode(0);
    relative = false;
    realAbsolute = false;
    std::printf("INI fallback characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
