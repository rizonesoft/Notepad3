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
static bool failModuleLookup;
static bool changeModuleDuringPlacement;
static std::wstring moduleText = L"C:\\Program Files\\Notepad3.exe";
static DWORD reportedError;
static int reportedErrors;
static LPCWSTR reportedContext;


bool StrIsNotEmpty(LPCWSTR text) {
    return text && *text;
}
bool Path_GetModuleFilePathText(std::wstring& output) {
    if (failModuleLookup) { return false; }
    output = moduleText;
    return true;
}
bool FileSave(FileSaveFlags) { ++saves; return saveResult; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
    if (changeModuleDuringPlacement) { moduleText = L"D:\\changed\\Notepad3.exe"; }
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

#include "TitleInfo.inc"
static std::wstring s_wchCachedFilePath;
#include "TitleInfoCleanup.inc"
static std::wstring RenderTitleInfo() {
    WCHAR szTitle[1024] = L"Notepad3";
    LPCWSTR const pszSep = L" - ";
#include "TitleInfoRender.inc"
    return szTitle;
}

#include "DirListDialog.inc"
static DirListDialog* favoriteDialog;
static DLITEM* favoriteItem;
static int favoriteSelectionType;
static int favoriteResult;
static int favoriteBeeps;
static UINT favoriteMask;
static bool favoriteCancel;
static int favoriteDialogOpens;
static bool openWithMode;
static bool resolveFailure;
static bool favoriteIsShortcut;
static bool favoriteResolveResult;
static int resolveCalls;
static std::wstring* mutateDuringDialog;
static std::wstring* mutateCurrentDuringDialog;
static std::wstring_view Path_DirectoryViewText(LPCWSTR text) {
    std::wstring_view const path(text);
    auto const pos = path.find_last_of(L"\\/");
    return path.substr(0, pos == std::wstring_view::npos ? path.size() : pos);
}
static void Path_GetDisplayNamePath(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR, bool) {
    StringCchCopyW(display, capacity, path);
}
static bool Path_ResolveShortcutText(std::wstring& path) {
    ++resolveCalls;
    if (favoriteIsShortcut) {
        if (favoriteResolveResult) { path = L"C:\\target.txt"; }
        return favoriteResolveResult;
    }
    return !resolveFailure;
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
    if (mutateDuringDialog) { mutateDuringDialog->assign(L"changed during dialog"); }
    if (mutateCurrentDuringDialog) { mutateCurrentDuringDialog->assign(L"D:\\changed\\document.txt"); }
    if (!favoriteCancel) {
        if (openWithMode) {
            StringCchCopyW(favoriteItem->pthFileName, PATHLONG_MAX_CCH, L"C:\\Tools\\editor.exe");
            favoriteResult = IDOK;
        } else {
            proc(hwnd, WM_COMMAND, IDOK, 0);
        }
    }
    return favoriteResult;
}
#include "FavoritesDlg.inc"
#include "OpenWithDlg.inc"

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

    CHECK(DialogNewWindow(nullptr, false, file.c_str(), nullptr));
    CHECK(launches == 1 && saves == 0);
    CHECK(launchedFile == L"C:\\Program Files\\Notepad3.exe");
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"C:\\Settings Folder\\Notepad3.ini\" -n -pos 10,20,800,600,96,0,110 \"C:\\Notes\\some file.txt\"");
    CHECK(launchedDirectory == L"C:\\Work" && launchedMask == (SEE_MASK_NOASYNC | SEE_MASK_NOZONECHECKS)
        && launchedShow == SW_SHOWNORMAL);

    launches = reportedErrors = 0;
    changeModuleDuringPlacement = true;
    CHECK(DialogNewWindow(nullptr, false, file.c_str(), nullptr));
    changeModuleDuringPlacement = false;
    CHECK(launches == 1 && launchedFile == L"C:\\Program Files\\Notepad3.exe");
    moduleText = L"C:\\Program Files\\Notepad3.exe";

    launches = reportedErrors = 0;
    failModuleLookup = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    failModuleLookup = false;
    CHECK(launches == 0 && reportedErrors == 1 && reportedError == ERROR_FILE_NOT_FOUND);

    launches = saves = 0;
    Flags.bStickyWindowPosition = true;
    Paths.IniFile.clear();

    launches = reportedErrors = 0;
    Paths.IniFile = L"\"already quoted.ini\"";
    file = L"\"already quoted.txt\"";
    CHECK(DialogNewWindow(nullptr, false, file.c_str(), nullptr));
    CHECK(launches == 1 && launchedArguments ==
        L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"already quoted.ini\" -n \"already quoted.txt\"");
    // a load-only redirecting INI is not passed: the new window follows the redirect itself
    loadOnlyIni = true;
    CHECK(DialogNewWindow(nullptr, false, file.c_str(), nullptr));
    CHECK(launches == 2 && launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"0\" -n \"already quoted.txt\"");
    loadOnlyIni = false;

    launches = saves = 0;
    Flags.bSingleFileInstance = true;
    Flags.bStickyWindowPosition = true;
    Flags.ShellUseSystemMRU = true;
    Paths.IniFile.clear();
    CHECK(DialogNewWindow(nullptr, true, nullptr, nullptr));
    CHECK(launches == 1 && saves == 1);
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns");

    launches = saves = 0;
    saveResult = false;
    CHECK(!DialogNewWindow(nullptr, true, file.c_str(), nullptr));
    CHECK(launches == 0 && saves == 1);

    launches = saves = 0;
    Flags.bStickyWindowPosition = false;
    WININFO position{ -1, -2, 100, 200, true, 80, 144 };
    CHECK(DialogNewWindow(nullptr, false, nullptr, &position));
    CHECK(launches == 1 && launchedArguments ==
        L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns -pos -1,-2,100,200,144,1,80");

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

    CHECK(RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(L"UTF-8");
    AppendAdditionalTitleInfo(L" - Forced");
    CHECK(RenderTitleInfo() == L"Notepad3 - UTF-8 - Forced");
    SetAdditionalTitleInfo(L"other");
    CHECK(RenderTitleInfo() == L"Notepad3 - other");
    SetAdditionalTitleInfo(L"UTF-8 \U0001F600");
    AppendAdditionalTitleInfo(nullptr);
    CHECK(RenderTitleInfo() == L"Notepad3 - UTF-8 \U0001F600");
    SetAdditionalTitleInfo(L"");
    CHECK(RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(nullptr);
    CHECK(RenderTitleInfo() == L"Notepad3");
    CleanupDlgResources();

    std::wstring favorite = L"C:\\original.txt";
    favoriteSelectionType = DLE_FILE;
    CHECK(FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\Favorites\\example.txt");
    CHECK(favoriteMask == (DLI_FILENAME | DLI_TYPE));
    favorite = L"C:\\original.txt";
    favoriteSelectionType = DLE_NONE;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\original.txt" && favoriteBeeps == 1);
    favoriteCancel = true;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\original.txt");

    favoriteCancel = false;
    favoriteSelectionType = DLE_FILE;

    openWithMode = true;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    std::wstring sourceFile = L"C:\\Work\\a document with a long filename.txt";
    mutateDuringDialog = &sourceFile;
    mutateCurrentDuringDialog = &Paths.CurrentFile;
    launches = reportedErrors = resolveCalls = 0;
    CHECK(OpenWithDlg(nullptr, sourceFile.c_str()));
    CHECK(launchedFile == L"C:\\Tools\\editor.exe");
    CHECK(launchedArguments == L"\"C:\\Work\\a document with a long filename.txt\"");
    CHECK(launchedDirectory == L"C:\\Work" && launches == 1 && resolveCalls == 2);
    mutateDuringDialog = nullptr;
    mutateCurrentDuringDialog = nullptr;
    CHECK(OpenWithDlg(nullptr, L"\"already quoted.txt\""));
    CHECK(launchedArguments == L"\"already quoted.txt\"");
    CHECK(OpenWithDlg(nullptr, nullptr) && launchedArguments == L"\"\"");
    favoriteCancel = true;
    launches = reportedErrors = 0;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedErrors == 0);
    favoriteCancel = false;
    resolveFailure = true;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedError == ERROR_GEN_FAILURE);
    resolveFailure = false;
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    CHECK(OpenWithDlg(nullptr, L"\"quoted.txt\"") && launchedDirectory == L"C:\\a-directory-long-enough-to-allocate");
    Paths.CurrentFile.clear();
    CHECK(OpenWithDlg(nullptr, L"\"quoted.txt\"") && launchedDirectory.empty());
    Paths.CurrentFile.clear();
    openWithMode = false;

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
