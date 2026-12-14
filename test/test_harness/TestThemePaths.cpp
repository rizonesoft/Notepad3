#include <windows.h>
#include <shlwapi.h>
#include <pathcch.h>
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Styles.h"
GLOBALS_T Globals{};
SETTINGS_T Settings{};
FLAGS_T Flags{};
PATHS_T Paths{};

#define IDM_THEMES_STD_CFG 37002

static int diagnostics, errors, resets, imports, exports;
static bool directoryExists = true;
static bool fileExists = true;
static bool failThemeListing;
static int cacheReads;
static int themeCount = 2;
static std::wstring imported, exported;
static DWORD creationDisposition;
static bool concurrentFileTruncated;
static bool exportSucceeds = true;
static int infoBoxes;

void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static DWORD TestFileAttributes(LPCWSTR path) {
    size_t const length = wcslen(path);
    if (length >= 7 && wcscmp(path + length - 7, L"\\themes") == 0) {
        return directoryExists ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
    }
    return fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
static std::wstring failQueryPath;
static DWORD reportedError;
static DWORD TestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (failQueryPath == path) { return ERROR_ACCESS_DENIED; }
    data->dwFileAttributes = TestFileAttributes(path);
    return ERROR_SUCCESS;
}
static std::wstring listedDirectory;
// a listing failure keeps the names listed before it, as Path_ListFilesText does
static DWORD TestListFiles(LPCWSTR directory, std::vector<std::wstring>& names) {
    listedDirectory = directory;
    if (themeCount >= 1) { names.emplace_back(L"First.ini"); }
    names.emplace_back(L"notes.txt");
    if (failThemeListing) { return ERROR_ACCESS_DENIED; }
    if (themeCount >= 2) { names.emplace_back(L"Second.ini"); }
    if (themeCount >= 3) { names.emplace_back(L"Third.INI"); } // the extension matches case-insensitively
    return ERROR_SUCCESS;
}
static void TestGetLngString(int, LPWSTR text, int capacity) { StringCchCopyW(text, capacity, L"Standard Config"); }
static bool TestCreateIniFile(LPCWSTR, DWORD*) { return true; }
static bool TestImport(LPCWSTR path) {
    ++imports;
    imported = *path ? path : L"factory";
    return true;
}
static bool TestExport(LPCWSTR path, bool) {
    ++exports;
    exported = path;
    return exportSucceeds;
}
static bool TestResetCache() { ++resets; return true; }
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static BOOL TestIsWindow(HWND) { return FALSE; }
static BOOL TestCheckMenu(HMENU, UINT, UINT, UINT, UINT) { return TRUE; }
static void TestResetLexer(HWND) {}
static void TestUpdateMargins(bool) {}
static void TestUpdateUI(HWND) {}
static int TestComparePaths(LPCWSTR, LPCWSTR, LPCWSTR, bool, bool) { return 1; }
static DWORD TestNormalizeText(std::wstring&, LPCWSTR, bool, bool, bool) { return ERROR_SUCCESS; }
static HANDLE TestCreateFileText(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE) {
    creationDisposition = disposition;
    concurrentFileTruncated = disposition == CREATE_ALWAYS;
    return reinterpret_cast<HANDLE>(1);
}
static BOOL TestCloseHandle(HANDLE) { return TRUE; }
static bool TestOpenSettings(LPCSTR) { return true; }
static bool TestCloseSettings(LPCSTR, bool) { return true; }
static bool TestLoadCache(LPCWSTR) { return true; }
static bool TestSaveCache(LPCWSTR) { return true; }
static bool TestStyleToIni(bool) { return true; }
static void TestFileExtToIni(bool) {}
static int TestInfoBox(UINT, LPCWSTR, UINT, ...) { ++infoBoxes; return 0; }
static void _ReadFromIniCache() { ++cacheReads; }

#define Path_GetFileAttributesPath TestFileAttributes
#define Path_QueryAttributesPath TestQueryAttributes
#define Path_ListFilesText TestListFiles
#define GetLngString TestGetLngString
#define CreateIniFile TestCreateIniFile
#define Style_ImportFromFile TestImport
#define Style_ExportToFile TestExport
#define ResetIniFileCache TestResetCache
#define InfoBoxLastError TestError
#define IsWindow TestIsWindow
#define CheckMenuRadioItem TestCheckMenu
#define Style_ResetCurrentLexer TestResetLexer
#define UpdateMargins TestUpdateMargins
#define UpdateUI TestUpdateUI
#define Path_StrgComparePathText TestComparePaths
#define Path_NormalizeText TestNormalizeText
#define Path_CreateFilePath TestCreateFileText
#define CloseHandle TestCloseHandle
#define OpenSettingsFile TestOpenSettings
#define CloseSettingsFile TestCloseSettings
#define LoadIniFileCache TestLoadCache
#define SaveIniFileCache TestSaveCache
#define Style_ToIniSection TestStyleToIni
#define Style_FileExtToIniSection TestFileExtToIni
#define InfoBoxLng TestInfoBox
#define IDS_MUI_SETTINGSNOTSAVED 1
#define IDS_MUI_EXPORT_FAIL 2
#include "ThemePaths.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main() {
    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";
    StringCchCopyW(Settings.CurrentThemeName, COUNTOF(Settings.CurrentThemeName), L"Second");
    _FillThemesMenuTable();
    CHECK(Theme_Files[0].styleFilePath == L"C:\\App\\Notepad3.ini");
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].styleFilePath == L"C:\\App\\themes\\Second.ini");
    CHECK(Globals.uCurrentThemeIndex == 2 && ThemesItems_MaxIndex() == 2);
    CHECK(listedDirectory == L"C:\\App\\themes");

    themeCount = 3;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 3 && Theme_Files[3].styleFilePath == L"C:\\App\\themes\\Third.INI");
    CHECK(wcscmp(Theme_Files[3].szName, L"Third") == 0);

    themeCount = 1;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 1 && Theme_Files[2].styleFilePath.empty());
    CHECK(Globals.uCurrentThemeIndex == 0);
    Paths.IniFile.clear();
    _FillThemesMenuTable();
    CHECK(Theme_Files[0].styleFilePath.empty());
    CHECK(Theme_Files[1].styleFilePath == L"C:\\Fallback\\themes\\First.ini");
    Paths.IniFileDefault.clear();
    int const beforeEmptyFallback = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == beforeEmptyFallback && ThemesItems_MaxIndex() == 0);
    Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";

    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    themeCount = 2;
    failThemeListing = true;
    int const oldLogs = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == oldLogs + 1 && ThemesItems_MaxIndex() == 1);
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].rid == 0 && Globals.uCurrentThemeIndex == 0);
    failThemeListing = false;
    directoryExists = false;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 0 && Theme_Files[1].styleFilePath.empty());
    directoryExists = true;
    failQueryPath = L"C:\\App\\themes";
    int const beforeDirectoryQuery = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == beforeDirectoryQuery + 1 && ThemesItems_MaxIndex() == 0);
    failQueryPath.clear();
    _FillThemesMenuTable();

    Settings.SaveSettings = true;
    Globals.uCurrentThemeIndex = 1;
    Style_SetThemeModified();
    // A failed query abandons the switch: of the selected theme after saving, of the current one before.
    failQueryPath = L"C:\\App\\themes\\Second.ini";
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 1 && reportedError == ERROR_ACCESS_DENIED && resets == 1 && imports == 0 && exports == 1 && Globals.uCurrentThemeIndex == 1);
    failQueryPath = L"C:\\App\\themes\\First.ini";
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 2 && reportedError == ERROR_ACCESS_DENIED && resets == 1 && exports == 1 && Globals.uCurrentThemeIndex == 1);
    failQueryPath.clear();
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(imported == L"C:\\App\\themes\\Second.ini" && exported == L"C:\\App\\themes\\First.ini");
    CHECK(Globals.uCurrentThemeIndex == 2 && resets == 2);

    int const oldExports = exports;
    exported.clear();
    Style_SaveSettings(false);
    CHECK(exports == oldExports + 1 && exported == L"C:\\App\\themes\\Second.ini");
    CHECK(Style_ImportTheme(1) && imported == L"C:\\App\\themes\\First.ini");
    CHECK(Style_ImportTheme(-1) && imported == L"factory");
    fileExists = false;
    int const oldImports = imports;
    CHECK(!Style_ImportTheme(1) && imports == oldImports);
    fileExists = true;
    failQueryPath = L"C:\\App\\themes\\First.ini";
    int const beforeImportQuery = errors;
    CHECK(!Style_ImportTheme(1) && imports == oldImports && errors == beforeImportQuery + 1 && reportedError == ERROR_ACCESS_DENIED);
    failQueryPath.clear();
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG - 1));
    CHECK(Globals.uCurrentThemeIndex == 0 && imported == L"factory");
    // a factory reset counts as a change: the settings file does not hold the reset styles
    int const beforeStandardExport = exports;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(exports == beforeStandardExport + 1 && exported == L"C:\\App\\Notepad3.ini");
    CHECK(Globals.uCurrentThemeIndex == 1);

    // unchanged styles are not exported on a switch; a failed export of changed styles is reported, and the switch goes on
    exportSucceeds = false;
    int const beforeFailedExport = infoBoxes;
    int const beforeUnchangedSwitch = exports;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(infoBoxes == beforeFailedExport && exports == beforeUnchangedSwitch && Globals.uCurrentThemeIndex == 2);
    Style_SetThemeModified();
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(infoBoxes == beforeFailedExport + 1 && exported == L"C:\\App\\themes\\Second.ini");
    CHECK(Globals.uCurrentThemeIndex == 1 && imported == L"C:\\App\\themes\\First.ini");
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2)); // the switch cleared the change
    CHECK(infoBoxes == beforeFailedExport + 1);
    Globals.uCurrentThemeIndex = 0;
    Style_SetThemeModified();
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(infoBoxes == beforeFailedExport + 2 && exported == L"C:\\App\\Notepad3.ini" && Globals.uCurrentThemeIndex == 1);
    CHECK(!Style_SaveSettings(false));
    Settings.SaveSettings = false;
    int const beforeUnsavedExports = exports;
    CHECK(Style_SaveSettings(false) && exports == beforeUnsavedExports);
    Settings.SaveSettings = true;
    exportSucceeds = true;
    Style_SetThemeModified();
    CHECK(Style_SaveSettings(false));
    exportSucceeds = false;
    int const beforeSavedSwitch = exports;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2) && exports == beforeSavedSwitch); // the save cleared the change
    exportSucceeds = true;

    LPCWSTR const exportPath = L"C:\\App\\themes\\new.ini";
    fileExists = false;
    CHECK(TestRealExport(exportPath, false));
    CHECK(creationDisposition == OPEN_ALWAYS && !concurrentFileTruncated);
    fileExists = true;
    creationDisposition = 0;
    CHECK(TestRealExport(exportPath, false) && creationDisposition == OPEN_ALWAYS && !concurrentFileTruncated);
    creationDisposition = 0;
    CHECK(!TestRealExport(L"", false) && creationDisposition == 0);

    CHECK(TestRealImport(L"") && cacheReads == 1);
    CHECK(TestRealImport(exportPath) && cacheReads == 2);

    ThemesItems_Release();
    std::printf("Theme path checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
