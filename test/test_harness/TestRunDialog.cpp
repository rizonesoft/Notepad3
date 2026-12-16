#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cassert>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <climits>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\VersionEx.h"

SETTINGS_T Settings{};
GLOBALS_T Globals{};
PATHS_T Paths{};
SETTINGS2_T Settings2{};

#include "RunHelpers.inc"
#include "RunFilter.inc"
static std::wstring runCommand;
static std::wstring browseInitial;
static std::wstring browseSelected;
static bool browseSuccess;
static int browses;
static bool failFilter;
static bool failSetText;
static std::wstring launchedFile;
static std::wstring launchedArguments;
static std::wstring launchedDirectory;
static bool launchedDirectoryNull;
static ULONG launchedMask;
static bool shellSuccess;
static bool changeCurrentDuringShell;
static bool releaseModuleDuringShell;
static int launches;
static int closed;
static int refocused;
static int diagnostics;
static int failExpansionAt;
static bool failKnownFolder;
static bool fallbackKnownFolder;
static bool browserKnownFolder;
static bool growExpansion;
static int failCurrentDirectory;
static bool failModuleFileName;
static int toolErrors;
static DWORD toolError;
static int browserWarnings;
static int exploreCommands;
static int adminSearchMode;
static int adminSearchCalls;
static bool grepExecutableExists;
static bool grepAppdataExists;
static int grepExecutableChecks;
static bool browserExistsOverride;
static bool browserExistsResult;
static std::wstring browserCandidate;
static std::wstring grepExecutable;
static std::wstring grepDirectory;
static std::wstring grepPreparedOptions;
static struct {
    LPCWSTR FileBrowserMiniPath = L"minipath.exe";
    LPCWSTR FileSearchGrepWin = L"grepWin.exe";
    struct { LPCWSTR NoAdminTool = L"NoAdminTool"; } SuppressKey;
} testConstants;
#define Constants testConstants

DWORD WINAPI TestRunExpandEnvironmentStringsW(LPCWSTR input, LPWSTR output, DWORD size) {
    if (failExpansionAt && --failExpansionAt == 0) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    if (growExpansion && output) {
        growExpansion = false;
        return size + 1;
    }
    return ExpandEnvironmentStringsW(input, output, size);
}
HRESULT WINAPI TestRunGetKnownFolderPath(REFKNOWNFOLDERID folder, DWORD flags, HANDLE token, PWSTR* output) {
    if (failKnownFolder) {
        *output = nullptr;
        return E_OUTOFMEMORY;
    }
    if (fallbackKnownFolder) {
        *output = nullptr;
        return E_FAIL;
    }
    if (browserKnownFolder) {
        LPCWSTR const value = L"D:\\Desktop";
        size_t const bytes = (wcslen(value) + 1) * sizeof(WCHAR);
        *output = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
        if (!*output) { return E_OUTOFMEMORY; }
        CopyMemory(*output, value, bytes);
        return S_OK;
    }
    return SHGetKnownFolderPath(folder, flags, token, output);
}
DWORD WINAPI TestRunGetCurrentDirectoryW(DWORD size, LPWSTR output) {
    if (failCurrentDirectory) {
        SetLastError(failCurrentDirectory == 1 ? ERROR_OUTOFMEMORY : ERROR_PATH_NOT_FOUND);
        return 0;
    }
    return GetCurrentDirectoryW(size, output);
}
DWORD WINAPI TestRunGetModuleFileNameW(HMODULE module, LPWSTR output, DWORD size) {
    if (failModuleFileName) {
        SetLastError(ERROR_OUTOFMEMORY);
        return 0;
    }
    return GetModuleFileNameW(module, output, size);
}
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static UINT TestGetDlgItemText(HWND, int, LPWSTR output, int capacity) {
    StringCchCopyW(output, capacity, runCommand.c_str());
    return static_cast<UINT>(wcslen(output));
}
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    ++launches;
    if (changeCurrentDuringShell) { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; }
    if (releaseModuleDuringShell) { Path_ReleaseCaches(); }
    launchedFile = info->lpFile ? info->lpFile : L"";
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedDirectoryNull = info->lpDirectory == nullptr;
    launchedDirectory = info->lpDirectory ? info->lpDirectory : L"";
    launchedMask = info->fMask;
    info->hInstApp = reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(shellSuccess ? 33 : 0));
    if (!shellSuccess) { SetLastError(ERROR_NO_ASSOCIATION); }
    return shellSuccess;
}
static BOOL TestEndDialog(HWND, INT_PTR) { ++closed; return TRUE; }
static BOOL TestPostMessage(HWND, UINT, WPARAM, LPARAM) { ++refocused; return TRUE; }
static HWND TestGetDlgItem(HWND, int) { return nullptr; }
static int TestGetWindowTextLength(HWND) { return static_cast<int>(runCommand.size()); }
static BOOL TestSetDlgItemText(HWND, int, LPCWSTR text) {
    if (failSetText) { return FALSE; }
    runCommand = text;
    return TRUE;
}
static int GetLngString(UINT, LPWSTR output, int size) {
    if (failFilter) { return 0; }
    return SUCCEEDED(StringCchCopyW(output, size, L"Programs|*.exe|All|*.*|")) ? 25 : 0;
}
static bool FileOpenDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR, DWORD) {
    if (!initial) { std::abort(); }
    ++browses;
    browseInitial = path;
    if (wcscmp(filter, L"Programs") != 0 || wcscmp(filter + 9, L"*.exe") != 0) {
        std::abort();
    }
    if (browseSuccess) { path = browseSelected; }
    return browseSuccess;
}

#undef GetDlgItemText
#undef ShellExecuteExW
#undef EndDialog
#undef PostMessage
#undef GetDlgItem
#undef GetWindowTextLength
#undef SetDlgItemText
#define GetDlgItemText TestGetDlgItemText
#define ShellExecuteExW TestShellExecuteExW
#define EndDialog TestEndDialog
#define PostMessage TestPostMessage
#define GetDlgItem TestGetDlgItem
#define GetWindowTextLength TestGetWindowTextLength
#define SetDlgItemText TestSetDlgItemText
#define IDC_COMMANDLINE 1
#define IDC_SEARCHEXE 2
#define IDS_MUI_FILTER_EXE 3
static void ExecuteRunCommand() {
    HWND hwnd = nullptr;
    switch (IDOK) {
#include "RunExecute.inc"
    }
}
static void BrowseRunCommand() {
    HWND hwnd = nullptr;
    switch (IDC_SEARCHEXE) {
#include "RunBrowse.inc"
    }
}

#include "GrepWinArgs.inc"
static int modulePathCalls;
static std::wstring grepModulePath = L"C:\\Notepad3\\Notepad3.exe";
static bool grepModuleMissing;
static bool TestGrepModulePathText(std::wstring& output) {
    ++modulePathCalls;
    if (grepModuleMissing) { return false; }
    output = grepModulePath;
    return true;
}
#define Path_GetModuleFilePathText TestGrepModulePathText
#include "GrepWinHelpers.inc"
static DWORD InfoBoxLastError(LPCWSTR, DWORD);
static std::wstring languageSetting;
static std::wstring writtenLanguage;
static bool languageSettingPresent;
static int languageDeletes, languageWrites, languageResets;
static size_t TestLanguageGet(LPCWSTR, LPCWSTR, LPCWSTR fallback, LPWSTR output, size_t count) {
    LPCWSTR const value = languageSettingPresent ? languageSetting.c_str() : fallback;
    size_t const length = wcslen(value);
    size_t copied = length < count - 1 ? length : count - 1;
    if (copied && value[copied - 1] >= 0xD800 && value[copied - 1] <= 0xDBFF) { --copied; }
    memcpy(output, value, copied * sizeof(WCHAR));
    output[copied] = L'\0';
    return copied;
}
static bool TestLanguageDelete(LPCWSTR, LPCWSTR, bool) { ++languageDeletes; return true; }
static bool languageSetFails;
static bool TestLanguageSet(LPCWSTR, LPCWSTR, LPCWSTR value) { ++languageWrites; writtenLanguage = value; return !languageSetFails; }
static bool TestLanguageReset() { ++languageResets; return true; }
static struct { LPCWSTR localename; } grepWinLangFileName[] = { { L"de-DE" } }, grepWinLangFileNamePortableApps[] = { { L"de-DE" } };
#define IniSectionGetString TestLanguageGet
#define IniSectionDelete TestLanguageDelete
#define IniSectionSetString TestLanguageSet
#define ResetIniFileCache TestLanguageReset
#include "GrepWinLanguage.inc"
static DWORD TestGrepLanguage(bool known, bool portable) {
    return _UpdateGrepWinLanguage(L"global", known ? L"de-DE" : nullptr, L"C:\\grepWin", portable);
}
static bool TestGrepLanguageCaller(bool known, bool portable) {
    LPCWSTR const globalSection = L"global";
    std::wstring const grepWinDir = L"C:\\grepWin";
    bool const bIsPortableApps = portable;
    int const lngIdx = known ? 0 : -1;
    bool continued = false;
    [&]() {
#include "GrepWinLanguageCall.inc"
        continued = true;
    }();
    return continued;
}
static bool TestGrepEditorModule(std::wstring& result) {
    bool continued = false;
    [&]() {
#include "GrepWinEditorModule.inc"
        result.swap(editorcmd);
        continued = true;
    }();
    return continued;
}
#undef ResetIniFileCache
#undef IniSectionGetString
#undef IniSectionDelete
#undef IniSectionSetString
#undef Path_GetModuleFilePathText
static void TestGrepOptions(std::wstring& options) {
#include "GrepWinOptions.inc"
}
static int TestGrepInfoBox(UINT, LPCWSTR, UINT) { return 0; }
#define InfoBoxLng TestGrepInfoBox
#define IDS_MUI_ERR_GREPWIN_PORTAPPS 4
#define IDS_MUI_ERR_GREPWIN 5
static void TestGrepLaunch(bool iniWritten = false) {
    HWND hwnd = nullptr;
    bool bIsPortableApps = false;
    LPCWSTR searchPattern = L"pattern";
    std::wstring options = L"/custom";
    static const std::wstring grepWinIniPath = L"C:\\grepWin\\grepwin.ini";
    static const std::wstring exe = L"C:\\grepWin\\grepWin.exe";
    static const std::wstring grepWinDir = L"C:\\grepWin";
#include "GrepWinLaunch.inc"
}
#undef InfoBoxLng
static std::wstring TestGrepArguments(bool bIsPortableApps, bool iniWritten, LPCWSTR searchPattern) {
    std::wstring result;
    _PrepareGrepWinArguments(bIsPortableApps, iniWritten, L"/custom", searchPattern,
        L"C:\\grepWin\\grepwin.ini", L"C:\\Search Folder", result);
    return result;
}

static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++toolErrors; toolError = error; return error; }
static int InfoBoxLng(UINT, LPCWSTR, UINT, ...) { ++browserWarnings; return IDCANCEL; }
static DWORD folderBrowseResult;
static int folderBrowseCalls;
static std::wstring folderBrowseInitial;
static DWORD TestBrowseDirectoryText(HWND, LPCWSTR, std::wstring& directory)
{
    ++folderBrowseCalls;
    folderBrowseInitial = directory;
    if (folderBrowseResult == ERROR_SUCCESS) { directory = L"D:\\chosen"; }
    return folderBrowseResult;
}
#define IDS_MUI_FAVORITES 6
#define IDS_MUI_LOADFILE 7
#define Path_BrowseDirectoryText TestBrowseDirectoryText
#include "BackupFolder.inc"
#undef Path_BrowseDirectoryText
static bool IsYesOkay(INT_PTR answer) { return LOWORD(answer) == IDOK || LOWORD(answer) == IDYES; }
static void TestSendWMCommand(HWND, int) { ++exploreCommands; }
#undef SendWMCommand
#define SendWMCommand TestSendWMCommand
static DWORD TestAdminSearchPath(LPCWSTR, LPCWSTR, LPCWSTR, DWORD capacity, LPWSTR output, LPWSTR*) {
    ++adminSearchCalls;
    if (adminSearchMode == 1) { return 0; }
    if (adminSearchMode == 2) { return capacity + 1; }
    StringCchCopyW(output, capacity, L"C:\\Tools\\admin.exe");
    return static_cast<DWORD>(wcslen(output));
}
#define IDS_MUI_ERR_BROWSE 6
#define IDS_MUI_ERR_ADMINEXE 7
#define IDM_FILE_EXPLORE_DIR 8
#define SearchPathW TestAdminSearchPath
static DWORD TestBrowserAttributes(LPCWSTR path) {
    if (!browserExistsOverride) { return Path_GetFileAttributesPath(path); }
    browserCandidate = path;
    return browserExistsResult ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
#define Path_GetFileAttributesPath TestBrowserAttributes
#include "DialogFileBrowse.inc"
#undef Path_GetFileAttributesPath
static bool failAppDirectory;
static bool TestAppDirectoryText(std::wstring& output) {
    return !failAppDirectory && Path_GetAppDirectoryText(output);
}
static bool adminFallbackExists;
static DWORD TestAdminAttributes(LPCWSTR) { return adminFallbackExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES; }
#define Path_GetAppDirectoryText TestAppDirectoryText
#define Path_GetFileAttributesPath TestAdminAttributes
#include "DialogAdminExe.inc"
#undef Path_GetFileAttributesPath
#undef Path_GetAppDirectoryText
#undef SearchPathW
static int grepQueryFailAt;
static DWORD TestGrepExecutableAttributes(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (++grepExecutableChecks == grepQueryFailAt) { return ERROR_ACCESS_DENIED; }
    bool const exists = grepExecutableChecks == 1 ? grepExecutableExists : grepAppdataExists;
    data->dwFileAttributes = exists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}
#define Path_QueryAttributesPath TestGrepExecutableAttributes
static void TestGrepPrepare() {
    grepExecutableChecks = 0;
#include "GrepWinPrepare.inc"
    grepExecutable = exe;
    grepDirectory = grepWinDir;
    grepPreparedOptions = options;
}
static std::wstring grepIniPath;
static bool grepPortable;
#define InfoBoxLng TestGrepInfoBox
static void TestGrepIni(LPCWSTR executable) {
    std::wstring exe = executable;
    std::wstring grepWinDir(Path_DirectoryViewText(exe.c_str()));
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    attributes.dwFileAttributes = grepExecutableExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    grepIniPath.clear();
    grepPortable = false;
#include "GrepWinIni.inc"
        grepIniPath = grepWinIniPath;
        grepPortable = bIsPortableApps;
    }
}
#undef InfoBoxLng
#undef Path_QueryAttributesPath

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.ModuleDirectory = L"C:\\Notepad3";
    Paths.WorkingDirectory = L"C:\\Work";
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
    folderBrowseResult = ERROR_SUCCESS;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 1 && folderBrowseInitial == L"C:\\Work" && browserWarnings == 1 && toolErrors == 0);
    CHECK(Paths.WorkingDirectory == L"C:\\Work");
    folderBrowseResult = ERROR_CANCELLED;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 2 && browserWarnings == 1 && toolErrors == 0);
    folderBrowseResult = ERROR_ACCESS_DENIED;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 3 && toolErrors == 1 && toolError == ERROR_ACCESS_DENIED);
    browserWarnings = toolErrors = 0;
    shellSuccess = true;
    Settings2.FileBrowserPath = L"\"C:\\Tools\\browser.exe\" /flag";
    DialogFileBrowse(nullptr);
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\browser.exe");
    CHECK(launchedArguments == L"/flag \"C:\\Docs\\current file.txt\"" && toolErrors == 0);
    Paths.CurrentFile = L"\"already quoted";
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"already quoted");
    Paths.CurrentFile = L"C:\\plain.txt";
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"C:\\plain.txt\"");
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
    changeCurrentDuringShell = true;
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"C:\\Docs\\current file.txt\"");
    changeCurrentDuringShell = false;
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
    launches = 1;
    Settings2.FileBrowserPath = L"explorer.exe";
    DialogFileBrowse(nullptr);
    CHECK(exploreCommands == 1 && launches == 1);
    Settings2.FileBrowserPath.clear();
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && launchedFile == L"minipath.exe");
    Settings2.FileBrowserPath.assign(PATHLONG_MAX_CCH, L'x');
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_INSUFFICIENT_BUFFER);
    Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe";
    Settings2.FileBrowserPath = L"browser.exe";
    DialogFileBrowse(nullptr);
    CHECK(launches == 3);
    launches = 2;
    Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe " + std::wstring(PATHLONG_MAX_CCH - 26, L'x');
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_INSUFFICIENT_BUFFER);
    int const browserStart = launches;
    browserExistsOverride = true;
    browserExistsResult = false;
    Settings2.FileBrowserPath = L"folder\\..\\browser.exe /arg";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 1 && launchedFile == L"folder\\..\\browser.exe");
    CHECK(browserCandidate == L"C:\\Notepad3\\browser.exe" && launchedArguments == L"/arg \"C:\\Docs\\current file.txt\"");
    browserExistsResult = true;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 2 && launchedFile == L"C:\\Notepad3\\browser.exe");
    CHECK(SetEnvironmentVariableW(L"NP3_BROWSER_TEST", L"D:\\Program Files"));
    Settings2.FileBrowserPath = L"\"%NP3_BROWSER_TEST%\\browser.exe\" /env";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 3 && launchedFile == L"D:\\Program Files\\browser.exe");
    CHECK(launchedArguments == L"/env \"C:\\Docs\\current file.txt\"");
    CHECK(SetEnvironmentVariableW(L"NP3_BROWSER_TEST", nullptr));
    failExpansionAt = 1;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 3 && toolError == ERROR_INVALID_DATA && !failExpansionAt);
    browserKnownFolder = true;
    Settings2.FileBrowserPath = L"%CSIDL:DESKTOP%\\browser.exe";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 4 && launchedFile == L"D:\\Desktop\\browser.exe");
    failKnownFolder = true;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 4 && toolError == ERROR_INVALID_DATA);
    failKnownFolder = browserKnownFolder = false;
    browserExistsOverride = false;
    launches = toolErrors = 0;
    Settings2.AdministrationTool = L"admin.exe";
    int const adminBoxes = browserWarnings;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\admin.exe" && adminSearchCalls == 1 && browserWarnings == adminBoxes);
    adminSearchMode = 2;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 1 && toolError == ERROR_INSUFFICIENT_BUFFER && browserWarnings == adminBoxes);
    adminSearchMode = 1;
    adminFallbackExists = true;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 2 && launchedFile.find(L"admin.exe") != std::wstring::npos && browserWarnings == adminBoxes);
    // a missing tool or a failed launch offers the website (Cancel here)
    adminFallbackExists = false;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 2 && browserWarnings == adminBoxes + 1);
    adminSearchMode = 0;
    shellSuccess = false;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 3 && browserWarnings == adminBoxes + 2);
    shellSuccess = true;
    adminSearchMode = 1;
    failAppDirectory = true;
    toolErrors = 0;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 3 && toolErrors == 1 && toolError == ERROR_PATH_NOT_FOUND);
    failAppDirectory = false;
    launches = 2;
    int const searchesBefore = adminSearchCalls;
    DialogAdminExe(nullptr, false);
    CHECK(launches == 3 && adminSearchCalls == searchesBefore);
    // a failed update-check launch is reported
    shellSuccess = false;
    toolErrors = 0;
    DialogAdminExe(nullptr, false);
    CHECK(launches == 4 && toolErrors == 1 && toolError == ERROR_NO_ASSOCIATION);
    shellSuccess = true;
    launches = 3;
    Settings2.AdministrationTool.clear();
    DialogAdminExe(nullptr, true);
    CHECK(launches == 3);
    adminSearchMode = 0;
    Settings2.GrepWinPath = L"\"C:\\Tools\\grepWin.exe\" /custom";
    grepExecutableExists = true;
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\Tools\\grepWin.exe" && grepDirectory == L"C:\\Tools" && grepPreparedOptions == L"/custom");
    Settings2.GrepWinPath.clear();
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\Notepad3\\grepWin\\grepWin.exe" && grepDirectory == L"C:\\Notepad3\\grepWin");
    Settings2.GrepWinPath = L"C:\\grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\grepWin.exe" && grepDirectory == L"C:\\");
    Settings2.GrepWinPath = L"grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"grepWin.exe" && grepDirectory == L"grepWin.exe");
    Settings2.GrepWinPath = L"\\\\server\\share\\grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"\\\\server\\share\\grepWin.exe" && grepDirectory == L"\\\\server\\share");
    Settings2.GrepWinPath = L"C:\\missing\\grepWin.exe /custom";
    grepExecutableExists = false;
    browserKnownFolder = true;
    grepAppdataExists = true;
    TestGrepPrepare();
    CHECK(grepExecutable == L"D:\\Desktop\\Rizonesoft\\Notepad3\\grepWin\\grepWin.exe");
    CHECK(grepDirectory == L"D:\\Desktop\\Rizonesoft\\Notepad3\\grepWin" && grepPreparedOptions == L"/custom");
    grepAppdataExists = false;
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\missing\\grepWin.exe" && grepPreparedOptions == L"/custom");
    // With neither candidate present, a failed query of either one is reported, not read as a missing executable.
    for (int failAt = 1; failAt <= 2; ++failAt) {
        toolErrors = 0;
        grepQueryFailAt = failAt;
        TestGrepPrepare();
        CHECK(toolErrors == 1 && toolError == ERROR_ACCESS_DENIED);
    }
    grepQueryFailAt = 0;
    browserKnownFolder = false;
    grepExecutableExists = true;
    Settings2.GrepWinPath.assign(PATHLONG_MAX_CCH, L'x');
    toolErrors = 0;
    TestGrepPrepare();
    CHECK(toolErrors == 1 && toolError == ERROR_INSUFFICIENT_BUFFER);
    Settings2.GrepWinPath = L"C:\\a-directory-long-enough-to-allocate\\grepWin.exe";
    toolErrors = 0;
    grepExecutableExists = false;
    failKnownFolder = true;
    TestGrepPrepare();
    CHECK(toolErrors == 1 && toolError == ERROR_OUTOFMEMORY);
    failKnownFolder = false;
    browserKnownFolder = false;
    grepExecutableExists = true;
    TestGrepIni(L"C:\\grepWin\\grepWin.exe");
    CHECK(!grepPortable && grepIniPath == L"C:\\grepWin\\grepwin.ini");
    TestGrepIni(L"C:\\Apps\\GREPWINPORTABLE.EXE");
    CHECK(grepPortable && grepIniPath == L"C:\\Apps\\Data\\settings\\grepwin.ini");
    TestGrepIni(L"grepWin.exe");
    CHECK(!grepPortable && grepIniPath == L"grepWin.exe\\grepwin.ini");
    // without the executable no INI path is prepared
    grepExecutableExists = false;
    TestGrepIni(L"C:\\grepWin\\grepWin.exe");
    CHECK(grepIniPath.empty());
    grepExecutableExists = true;
    Paths.CurrentFile.clear();
    launches = browserWarnings = toolErrors = 0;
    std::wstring language = L"language.ini";
    CHECK(_PrepareGrepWinLanguagePath(language, L"C:\\grepWin", false) == ERROR_SUCCESS && language == L"C:\\grepWin\\language.ini");
    language = L"language.ini";
    CHECK(_PrepareGrepWinLanguagePath(language, L"C:\\grepWin", true) == ERROR_SUCCESS && language == L"C:\\grepWin\\App\\GrepWin\\language.ini");
    languageSettingPresent = false;
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(true, false) == ERROR_SUCCESS);
    CHECK(languageWrites == 1 && writtenLanguage == L"C:\\grepWin\\de-DE" && languageDeletes == 0);
    languageSetFails = true;
    CHECK(TestGrepLanguage(true, false) == ERROR_WRITE_FAULT);
    languageSetFails = false;
    languageSettingPresent = true;
    languageSetting = L"language.ini";
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(true, true) == ERROR_SUCCESS);
    CHECK(languageWrites == 1 && writtenLanguage == L"C:\\grepWin\\App\\GrepWin\\language.ini" && languageDeletes == 0);
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageWrites == 0 && languageDeletes == 0);
    languageSetting.clear();
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageDeletes == 1 && languageWrites == 0);
    languageDeletes = 0;
    CHECK(TestGrepLanguage(true, false) == ERROR_SUCCESS && languageDeletes == 1 && languageWrites == 0);
    languageSetting.assign(PATHLONG_MAX_CCH - 2, L'x');
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageWrites == 0 && languageDeletes == 0);
    languageSetting.push_back(L'x');
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    languageSetting.push_back(static_cast<WCHAR>(0xD800));
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    languageSetting.assign(PATHLONG_MAX_CCH + 10, L'x');
    languageSetting[PATHLONG_MAX_CCH - 1] = static_cast<WCHAR>(0xD800);
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    CHECK(languageWrites == 0 && languageDeletes == 0);
    CHECK(!TestGrepLanguageCaller(false, false));
    CHECK(toolErrors == 1 && toolError == ERROR_INSUFFICIENT_BUFFER && languageResets == 1);
    languageSetting = L"language.ini";
    languageWrites = 0;
    CHECK(TestGrepLanguageCaller(true, false) && languageWrites == 1);
    toolErrors = 0;
    std::wstring editorcmd = L"previous";
    std::wstring longModule(400, L'a');
    grepModulePath = longModule;
    CHECK(_PrepareGrepWinEditorCommand(editorcmd));
    CHECK(editorcmd == longModule + L" /g %line% /mr \"%pattern%\" - %path%");
    editorcmd = L"previous";
    grepModuleMissing = true;
    CHECK(!_PrepareGrepWinEditorCommand(editorcmd) && editorcmd == L"previous");
    grepModuleMissing = false;
    grepModulePath = L"C:\\Notepad3\\Notepad3.exe";
    modulePathCalls = 0;
    CHECK(TestGrepEditorModule(editorcmd) && modulePathCalls == 1 &&
          editorcmd == L"C:\\Notepad3\\Notepad3.exe /g %line% /mr \"%pattern%\" - %path%");
    grepModuleMissing = true;
    toolErrors = 0;
    int const resetsBefore = languageResets;
    CHECK(!TestGrepEditorModule(editorcmd) && modulePathCalls == 2 &&
          editorcmd == L"C:\\Notepad3\\Notepad3.exe /g %line% /mr \"%pattern%\" - %path%");
    CHECK(toolErrors == 1 && toolError == ERROR_PATH_NOT_FOUND && languageResets == resetsBefore + 1);
    grepModuleMissing = false;
    toolErrors = 0;
    CHECK(TestGrepArguments(false, true, L"ignored") == L"/portable /content /custom /searchini:\"C:\\grepWin\\grepwin.ini\" /name:\"np3cmds\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(false, false, L"a\"b\\") == L"/portable /content /custom /searchfor:\"a\\\"b\\\\\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, true, L"a\"b\\") == L"/content /custom /searchfor:\"a\\\"b\\\\\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, false, L"") == L"/content /custom /searchfor:\"\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, false, nullptr) == TestGrepArguments(true, false, L""));
    for (LPCWSTR pattern : { L"", L"space and \"quotes\"", L"C:\\folder\\", L"before\\\"after",
                             L"plain", L"\\", L"\\\\\"", L"\\a\\", L"\"\"\\\\", L"\u03a9\U0001f600" }) {
        std::wstring const arguments = TestGrepArguments(true, false, pattern);
        std::wstring const command = L"runner " + arguments;
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(command.c_str(), &argc);
        CHECK(argv && argc == 5);
        if (argv) {
            if (argc == 5) { CHECK(std::wstring(argv[3]) == std::wstring(L"/searchfor:") + pattern); }
            LocalFree(argv);
        }
    }
    std::wstring grepOptions = L"/custom";
    TestGrepOptions(grepOptions);
    CHECK(grepOptions == L"/custom /i:yes /n:no /wholewords:no /regex:no");
    Paths.WorkingDirectory = L"C:\\Search Folder";
    toolErrors = 0;
    launches = diagnostics = 0;
    shellSuccess = true;
    TestGrepLaunch();
    CHECK(launches == 1 && toolErrors == 0);
    CHECK(launchedFile == L"C:\\grepWin\\grepWin.exe");
    CHECK(!launchedDirectoryNull && launchedDirectory == L"C:\\grepWin");
    CHECK(launchedArguments.find(L"/searchpath:\"C:\\Search Folder\"") != std::wstring::npos);
    // The INI names the pattern only when this call wrote it; otherwise the pattern is an argument.
    CHECK(launchedArguments.find(L"/searchfor:\"pattern\"") != std::wstring::npos);
    TestGrepLaunch(true);
    CHECK(launchedArguments.find(L"/searchini:\"C:\\grepWin\\grepwin.ini\"") != std::wstring::npos);
    CHECK(launchedArguments.find(L"/searchfor:") == std::wstring::npos);
    Paths.CurrentFile = L"D:\\current folder\\file.txt";
    launches = toolErrors = 0;
    TestGrepLaunch();
    CHECK(launches == 1 && toolErrors == 0);
    CHECK(launchedArguments.find(L"/searchpath:\"D:\\current folder\"") != std::wstring::npos);
    Paths.CurrentFile = L"D:\\file.txt";
    TestGrepLaunch();
    // No search path ends in a backslash, which would escape the closing quote; a drive root is "X:\.".
    CHECK(launchedArguments.find(L"/searchpath:\"D:\\.\"") != std::wstring::npos);
    {
        std::wstring const command = L"runner " + launchedArguments;
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(command.c_str(), &argc);
        CHECK(argv && argc == 6);
        if (argv) {
            if (argc == 6) { CHECK(std::wstring(argv[5]) == L"/searchpath:D:\\."); }
            LocalFree(argv);
        }
    }
    Paths.CurrentFile.clear();
    Paths.WorkingDirectory = L"C:\\dir\\";
    TestGrepLaunch();
    CHECK(launchedArguments.find(L"/searchpath:\"C:\\dir\"") != std::wstring::npos);
    Paths.WorkingDirectory = L"\\\\server\\share\\";
    TestGrepLaunch();
    CHECK(launchedArguments.find(L"/searchpath:\"\\\\server\\share\"") != std::wstring::npos);
    Paths.CurrentFile = L"file.txt";
    TestGrepLaunch();
    CHECK(launchedArguments.find(L"/searchpath:\"file.txt\"") != std::wstring::npos);
    Paths.CurrentFile.clear();
    Paths.WorkingDirectory.clear();
    TestGrepLaunch();
    CHECK(launchedArguments.find(L"/searchpath:\"\"") != std::wstring::npos);
    Paths.WorkingDirectory.assign(L"C:\\dir\0ignored", 14);
    TestGrepLaunch();
    CHECK(launchedArguments.find(L"/searchpath:\"C:\\dir\"") != std::wstring::npos);
    Paths.WorkingDirectory = L"C:\\Search Folder";
    launches = diagnostics = 0;
    browseSuccess = true;
    browseSelected = L"C:\\Program Files\\chosen.exe";
    runCommand = L"\"C:\\Old Folder\\old.exe\" /argument";
    BrowseRunCommand();
    CHECK(browses == 1 && browseInitial == L"C:\\Old Folder\\old.exe");
    CHECK(runCommand == L"\"C:\\Program Files\\chosen.exe\" /argument");
    browseSuccess = false;
    runCommand = L"notepad.exe /unchanged";
    BrowseRunCommand();
    CHECK(browses == 2 && runCommand == L"notepad.exe /unchanged");
    browseSuccess = true;
    SetEnvironmentVariableW(L"NP3_RUN_BROWSE", L"C:\\Tools");
    runCommand = L"%NP3_RUN_BROWSE%\\old.exe /test";
    BrowseRunCommand();
    CHECK(browseInitial == L"C:\\Tools\\old.exe" && runCommand == L"\"C:\\Program Files\\chosen.exe\" /test");
    SetEnvironmentVariableW(L"NP3_RUN_BROWSE", nullptr);
    runCommand = L"%CSIDL:DESKTOP%\\old.exe /test";
    BrowseRunCommand();
    CHECK(browseInitial == L"%CSIDL:DESKTOP%\\old.exe");

    runCommand = L"notepad.exe /test";
    for (int failure = 1; failure <= 2; ++failure) {
        int const previousBrowses = browses;
        int const previousDiagnostics = diagnostics;
        failExpansionAt = failure;
        BrowseRunCommand();
        CHECK(!failExpansionAt && browses == previousBrowses && diagnostics == previousDiagnostics + 1);
        CHECK(runCommand == L"notepad.exe /test");
    }
    int previousBrowses = browses;
    int previousDiagnostics = diagnostics;
    failFilter = true;
    BrowseRunCommand();
    failFilter = false;
    CHECK(browses == previousBrowses && diagnostics == previousDiagnostics + 1);

    runCommand.assign(CMDLN_LENGTH_LIMIT + 1, L'x');
    previousDiagnostics = diagnostics;
    BrowseRunCommand();
    CHECK(browses == previousBrowses && diagnostics == previousDiagnostics + 1);
    CHECK(runCommand.size() == CMDLN_LENGTH_LIMIT + 1);
    runCommand = L"old.exe " + std::wstring(CMDLN_LENGTH_LIMIT - 8, L'x');
    std::wstring const original = runCommand;
    previousDiagnostics = diagnostics;
    BrowseRunCommand();
    CHECK(browses == previousBrowses + 1 && diagnostics == previousDiagnostics + 1 && runCommand == original);
    previousBrowses = browses;
    previousDiagnostics = diagnostics;
    runCommand = L"notepad.exe /test";
    failSetText = true;
    BrowseRunCommand();
    failSetText = false;
    CHECK(browses == previousBrowses + 1 && diagnostics == previousDiagnostics + 1 && runCommand == L"notepad.exe /test");

    refocused = 0;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    shellSuccess = true;
    runCommand = L"notepad.exe /a";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && refocused == 0);
    CHECK(launchedFile == L"notepad.exe" && launchedArguments == L"/a" && launchedDirectory == L"C:\\Work");
    CHECK(launchedMask == SEE_MASK_DEFAULT);

    launches = closed = refocused = 0;
    shellSuccess = false;
    runCommand = L"notepad.exe /a";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 0 && refocused == 1);

    launches = closed = refocused = 0;
    runCommand = L"Notepad3 /test";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 0 && refocused == 1);
    CHECK(launchedArguments == L"/test" && (launchedMask & SEE_MASK_NOZONECHECKS));

    launches = closed = refocused = 0;
    shellSuccess = true;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && refocused == 0);

    launches = closed = refocused = 0;
    shellSuccess = true;
    runCommand = L"\"C:\\Program Files\\app.exe\" /argument";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
    CHECK(launchedFile == L"C:\\Program Files\\app.exe" && launchedArguments == L"/argument");

    launches = closed = refocused = 0;
    SetEnvironmentVariableW(L"NP3_RUN_TEST", L"C:\\Tools");
    runCommand = L"%NP3_RUN_TEST%\\app.exe /test";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\app.exe" && launchedArguments == L"/test");
    SetEnvironmentVariableW(L"NP3_RUN_TEST", L"C:\\Program Files");
    launches = closed = refocused = 0;
    runCommand = L"\"%NP3_RUN_TEST%\\app.exe\" /argument";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"C:\\Program Files\\app.exe" && launchedArguments == L"/argument");
    SetEnvironmentVariableW(L"NP3_RUN_TEST", nullptr);

    struct DirectoryCase { LPCWSTR file; LPCWSTR directory; bool isNull; };
    for (DirectoryCase const& entry : {
        DirectoryCase{ L"C:\\Work\\document.txt", L"C:\\Work", false },
        DirectoryCase{ L"C:\\document.txt", L"C:\\", false },
        DirectoryCase{ L"C:", L"C:\\", false },
        DirectoryCase{ L"1:\\document.txt", L"1:\\", false },
        DirectoryCase{ L"filename.txt", L"filename.txt", false },
        DirectoryCase{ L"\\", L"", false },
        DirectoryCase{ L"", L"", true }
    }) {
        Paths.CurrentFile = entry.file;
        launches = closed = 0;
        runCommand = L"notepad.exe";
        ExecuteRunCommand();
        CHECK(launches == 1 && closed == 1 && launchedDirectory == entry.directory && launchedDirectoryNull == entry.isNull);
    }

    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    changeCurrentDuringShell = true;
    launches = closed = 0;
    ExecuteRunCommand();
    changeCurrentDuringShell = false;
    CHECK(launches == 1 && closed == 1 && launchedDirectory == L"C:\\a-directory-long-enough-to-allocate");

    Paths.CurrentFile.clear();
    launches = closed = 0;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && launchedDirectoryNull);

    Paths.CurrentFile = L"C:\\document.txt";
    launches = closed = 0;
    runCommand = L"notepad.exe";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && launchedDirectory == L"C:\\");

    for (LPCWSTR invalid : { L"\"\" /argument", L"''", L" \t " }) {
        launches = closed = diagnostics = 0;
        runCommand = invalid;
        ExecuteRunCommand();
        CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    }

    launches = closed = refocused = 0;
    runCommand = L"'notepad.exe'";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"notepad.exe");

    launches = closed = refocused = 0;
    runCommand = L"notepad.exe /retry";
    growExpansion = true;
    ExecuteRunCommand();
    CHECK(!growExpansion && launches == 1 && launchedArguments == L"/retry");

    std::wstring longArgument(9000, L'x');
    SetEnvironmentVariableW(L"NP3_RUN_TEST", longArgument.c_str());
    launches = closed = refocused = 0;
    runCommand = L"notepad.exe %NP3_RUN_TEST%";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedArguments == longArgument);
    SetEnvironmentVariableW(L"NP3_RUN_TEST", nullptr);

    launches = closed = diagnostics = 0;
    runCommand.assign(CMDLN_LENGTH_LIMIT + 1, L'x');
    ExecuteRunCommand();
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);

    launches = closed = diagnostics = 0;
    runCommand = L"Notepad3 /test";
    launches = closed = diagnostics = 0;
    Path_ReleaseCaches();
    failModuleFileName = true;
    ExecuteRunCommand();
    failModuleFileName = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
    std::wstring const expectedModule = launchedFile;
    launches = closed = diagnostics = 0;
    releaseModuleDuringShell = true;
    ExecuteRunCommand();
    releaseModuleDuringShell = false;
    CHECK(launches == 1 && closed == 1 && launchedFile == expectedModule);
    launches = closed = diagnostics = 0;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    runCommand = L"notepad.exe /test";

    for (int failure = 1; failure <= 2; ++failure) {
        launches = closed = diagnostics = 0;
        failExpansionAt = failure;
        ExecuteRunCommand();
        CHECK(failExpansionAt == 0 && launches == 0 && closed == 0 && diagnostics == 1);
    }

    launches = closed = diagnostics = 0;
    runCommand = L"%CSIDL:DESKTOP%\\app.exe";
    failKnownFolder = true;
    ExecuteRunCommand();
    failKnownFolder = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);

    std::wstring unchanged = L"%CSIDL:DESKTOP%\\app.exe";
    failKnownFolder = true;
    CHECK(Path_ExpandCommandLine(unchanged) == ERROR_OUTOFMEMORY);
    failKnownFolder = false;
    CHECK(unchanged == L"%CSIDL:DESKTOP%\\app.exe");

    PWSTR desktop = nullptr;
    HRESULT const desktopResult = SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_NO_ALIAS, nullptr, &desktop);
    if (SUCCEEDED(desktopResult) && desktop) {
        std::wstring resolved = L"%CSIDL:DESKTOP%\\app.exe %CSIDL:DESKTOP%";
        CHECK(Path_ExpandCommandLine(resolved) == ERROR_SUCCESS);
        CHECK(resolved == std::wstring(desktop) + L"\\app.exe " + desktop);
    }
    CoTaskMemFree(desktop);

    WCHAR currentDirectory[PATHLONG_MAX_CCH];
    DWORD const directoryLength = GetCurrentDirectoryW(PATHLONG_MAX_CCH, currentDirectory);
    CHECK(directoryLength && directoryLength < PATHLONG_MAX_CCH);
    fallbackKnownFolder = true;
    std::wstring fallback = L"%CSIDL:MYDOCUMENTS%\\app.exe";
    CHECK(Path_ExpandCommandLine(fallback) == ERROR_SUCCESS);
    CHECK(fallback == std::wstring(currentDirectory) + L"\\app.exe");
    fallback = L"%CSIDL:DESKTOP%\\app.exe";
    CHECK(Path_ExpandCommandLine(fallback) == ERROR_SUCCESS);
    WCHAR module[PATHLONG_MAX_CCH];
    DWORD const moduleLength = GetModuleFileNameW(nullptr, module, PATHLONG_MAX_CCH);
    CHECK(moduleLength && moduleLength < PATHLONG_MAX_CCH);
    std::wstring moduleDirectory(module);
    moduleDirectory.resize(moduleDirectory.find_last_of(L"\\/"));
    CHECK(fallback == moduleDirectory + L"\\app.exe");

    launches = closed = diagnostics = 0;
    runCommand = L"%CSIDL:MYDOCUMENTS%\\app.exe";
    // the folder fallbacks read the PathLib directory caches; empty them so the faults are reached
    Path_ReleaseCaches();
    failCurrentDirectory = 1;
    ExecuteRunCommand();
    failCurrentDirectory = 0;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    launches = closed = diagnostics = 0;
    Path_ReleaseCaches();
    failCurrentDirectory = 2;
    failModuleFileName = true;
    ExecuteRunCommand();
    failCurrentDirectory = 0;
    failModuleFileName = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    fallbackKnownFolder = false;

    std::printf("Run dialog checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
