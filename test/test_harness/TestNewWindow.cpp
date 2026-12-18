#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <new>
#include <stdexcept>
#include "..\..\src\TypeDefs.h"
DEFINE_ENUM_FLAG_OPERATORS(FileLoadFlags)
#include "..\..\src\Dlapi.h"

#define COUNTOF(value) _countof(value)
constexpr size_t PATHLONG_MAX_CCH = 0x8000;
PATHS_T Paths{};
SETTINGS2_T Settings2{};
SETTINGS_T Settings{};
FLAGS_T Flags{};
GLOBALS_T Globals{};
static int launches;
static int saves;
static bool saveResult;
static bool launchResult = true;
static int closes;
static int registeredSnapshots;
static std::wstring launchedFile;
static std::wstring launchedArguments;
static std::wstring launchedDirectory;
static ULONG launchedMask;
static int launchedShow;
static DWORD reportedError;
static int reportedErrors;
static LPCWSTR reportedContext;


bool StrIsNotEmpty(LPCWSTR text) {
    return text && *text;
}
bool Path_GetModuleFilePathText(std::wstring& output) {
    output = L"C:\\Program Files\\Notepad3.exe";
    return true;
}
bool FileSave(FileSaveFlags) { ++saves; return saveResult; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
    return { 10, 20, 800, 600, false, 110, 96 };
}
BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    ++launches;
    launchedFile = info->lpFile;
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedDirectory = info->lpDirectory ? info->lpDirectory : L"";
    launchedMask = info->fMask;
    launchedShow = info->nShow;
    return launchResult ? TRUE : FALSE;
}
DWORD InfoBoxLastError(LPCWSTR context, DWORD error) {
    ++reportedErrors;
    reportedError = error;
    reportedContext = context;
    return error;
}
static bool loadOnlyIni;
static bool TestIsLoadOnlyIniFile() { return loadOnlyIni; }
#define IsLoadOnlyIniFile TestIsLoadOnlyIniFile
#define ShellExecuteExW TestShellExecuteExW
#include "NewWindow.inc"

#include "DirListDialog.inc"
static DirListDialog* favoriteDialog;
static DLITEM* favoriteItem;
static int favoriteSelectionType;
static int favoriteResult;
static int favoriteBeeps;
static UINT favoriteMask;
static bool favoriteCancel;
static int favoriteDialogOpens;
static bool favoriteIsShortcut;
static bool favoriteResolveResult;
static int resolveCalls;
static bool Path_ResolveShortcutText(std::wstring& path) {
    ++resolveCalls;
    if (favoriteIsShortcut) {
        if (favoriteResolveResult) { path = L"C:\\target.txt"; }
        return favoriteResolveResult;
    }
    return true;
}
static LONG_PTR TestFavoriteGetWindowLongPtr(HWND, int) {
    return reinterpret_cast<LONG_PTR>(favoriteDialog);
}
int DirList_GetItem(HWND, int, LPDLITEM item) {
    favoriteMask = item->mask;
    if (favoriteSelectionType != DLE_NONE) {
        StringCchCopyW(item->pthFileName, PATHLONG_MAX_CCH, L"C:\\Favorites\\example.txt");
        item->ntype = favoriteSelectionType;
    }
    return favoriteSelectionType == DLE_NONE ? -1 : 0;
}
static void SimpleBeep() { ++favoriteBeeps; }
static BOOL TestFavoriteEndDialog(HWND, INT_PTR result) {
    favoriteResult = static_cast<int>(result);
    return TRUE;
}
#undef GetWindowLongPtr
#define GetWindowLongPtr TestFavoriteGetWindowLongPtr
#define EndDialog TestFavoriteEndDialog
static INT_PTR CALLBACK DirListDlgProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM) {
    auto* const data = reinterpret_cast<DirListDialog*>(GetWindowLongPtr(hwnd, DWLP_USER));
    HWND hwndLV = nullptr;
    if (message == WM_COMMAND) {
        switch (LOWORD(wParam)) {
#include "FavoritesSelect.inc"
        }
    }
    return FALSE;
}
#undef GetWindowLongPtr
#undef EndDialog
static bool IsYesOkay(INT_PTR answer) {
    return LOWORD(answer) == IDOK || LOWORD(answer) == IDYES;
}
#define IDD_MUI_FAVORITES 1
#define IDD_MUI_OPENWITH 2
#define IDC_OPENWITHDIR 3
#define IDC_GETOPENWITHDIR 4
#define IDC_OPENWITHDESCR 5
#define IDS_MUI_OPENWITH 6
#define IDC_FAVORITESDIR 7
#define IDC_GETFAVORITESDIR 8
#define IDC_FAVORITESDESCR 9
#define IDS_MUI_FAVORITES 10
static INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCWSTR, HWND hwnd, DLGPROC proc, LPARAM parameter) {
    ++favoriteDialogOpens;
    favoriteDialog = reinterpret_cast<DirListDialog*>(parameter);
    favoriteItem = favoriteDialog->item;
    favoriteResult = IDCANCEL;
    if (!favoriteCancel) {
        proc(hwnd, WM_COMMAND, IDOK, 0);
    }
    return favoriteResult;
}
#include "FavoritesDlg.inc"

#define IDM_FILE_OPENFAV 11
static bool favoriteIsDirectory;
static bool favoriteBrowseResult;
static int favoriteLoads;
static int favoriteBrowseCalls;
static std::wstring loadedFavorite;
static DWORD Path_GetFileAttributesPath(LPCWSTR) { return favoriteIsDirectory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL; }
static bool IsExistingDirectory(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring browsedFavorite;
static void FileLoad(LPCWSTR path, FileLoadFlags, int, int) {
    ++favoriteLoads;
    loadedFavorite = path ? path : L"";
}
static bool _OpenFileInDirectory(LPCWSTR directory, FileLoadFlags flags) {
    ++favoriteBrowseCalls;
    browsedFavorite = directory;
    if (favoriteBrowseResult) { FileLoad(L"C:\\chosen.txt", flags, 0, 0); }
    return favoriteBrowseResult;
}
static void RunFavoriteCommand(HWND hwnd) {
    switch (IDM_FILE_OPENFAV) {
#include "FavoritesCommand.inc"
    }
}

static bool StrIsEmpty(LPCWSTR text) { return !text || !*text; }
static bool TrimSpcW(LPWSTR text) {
    return text && *text && StrTrimW(text, L" \t\v");
}
#include "RunHelpers.inc"
static LPCWSTR runText;
static bool runEnabled;
static int runTextCapacity;
static HWND TestRunGetDlgItem(HWND, int) { return nullptr; }
static int TestRunGetWindowTextLength(HWND) { return static_cast<int>(wcslen(runText)); }
#undef GetDlgItem
#undef GetWindowTextLength
#define GetDlgItem TestRunGetDlgItem
#define GetWindowTextLength TestRunGetWindowTextLength
static UINT TestRunGetDlgItemText(HWND, int, LPWSTR buffer, int capacity) {
    runTextCapacity = capacity;
    StringCchCopyW(buffer, capacity, runText);
    return static_cast<UINT>(wcslen(buffer));
}
static void DialogEnableControl(HWND, int, bool enabled) { runEnabled = enabled; }
#undef GetDlgItemText
#define GetDlgItemText TestRunGetDlgItemText
#define IDC_COMMANDLINE 1
static void ValidateRunCommandLine(HWND hwnd) {
    switch (IDC_COMMANDLINE) {
#include "RunCommandLine.inc"
    }
}
#undef GetDlgItemText

void CloseApplication() { ++closes; }
void RunNewWindowReload() {
#include "NewWindowReload.inc"
}
bool _RegisterDropForDispatch(LPCWSTR, bool) { ++registeredSnapshots; return true; }
void RunDroppedFile(LPCWSTR effective, int& spawned) {
    struct { bool snapshot = false; } entry;
    HWND hwnd = nullptr;
    bool sameFile = false;
    WININFO wi{ 10, 20, 800, 600, false, 110, 96 };
#include "NewWindowDrop.inc"
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    std::wstring file = L"C:\\Notes\\some file.txt";
    Paths.IniFile = L"C:\\Settings Folder\\Notepad3.ini";
    Paths.WorkingDirectory = L"C:\\Work";
    Paths.CurrentFile = file;
    StringCchCopyW(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID), L"NP3.Test");
    saveResult = true;

    Flags.bStickyWindowPosition = true;

    launches = saves = closes = 0;
    saveResult = false;
    RunNewWindowReload();
    CHECK(launches == 0 && closes == 0 && saves == 1);

    launches = saves = closes = 0;
    saveResult = true;
    launchResult = false;
    RunNewWindowReload();
    CHECK(launches == 1 && closes == 0 && saves == 1);

    launches = saves = closes = 0;
    launchResult = true;
    RunNewWindowReload();
    CHECK(launches == 1 && closes == 1 && saves == 1);

    launches = registeredSnapshots = 0;
    int spawned = 0;
    launchResult = false;
    RunDroppedFile(file.c_str(), spawned);
    CHECK(launches == 1 && spawned == 0 && registeredSnapshots == 1);
    launchResult = true;
    RunDroppedFile(file.c_str(), spawned);
    CHECK(launches == 2 && spawned == 1 && registeredSnapshots == 1);

    favoriteSelectionType = DLE_FILE;
    favoriteLoads = favoriteBrowseCalls = reportedErrors = 0;
    favoriteIsDirectory = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 1 && loadedFavorite == L"C:\\Favorites\\example.txt");
    favoriteIsDirectory = true;
    favoriteBrowseResult = true;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteBrowseCalls == 1 && favoriteLoads == 2 && loadedFavorite == L"C:\\chosen.txt");
    CHECK(browsedFavorite == L"C:\\Favorites\\example.txt");
    favoriteBrowseResult = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteBrowseCalls == 2 && favoriteLoads == 2);
    favoriteIsDirectory = false;
    favoriteIsShortcut = true;
    favoriteResolveResult = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 2 && reportedErrors == 1 && reportedError == ERROR_GEN_FAILURE);
    favoriteResolveResult = true;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 3 && loadedFavorite == L"C:\\target.txt");
    favoriteIsShortcut = false;

    runText = L"";
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L" \t ";
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L"\"\" --argument";
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L"\"C:\\Program Files\\app.exe\" /argument";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    runText = L"notepad.exe file.txt";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    std::wstring longRunText(CMDLN_LENGTH_LIMIT, L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled && runTextCapacity == CMDLN_LENGTH_LIMIT + 1);
    longRunText.push_back(L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    longRunText.assign(CMDLN_LENGTH_LIMIT, L' ');
    longRunText.push_back(L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L"notepad.exe";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);

    std::printf("New window checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
