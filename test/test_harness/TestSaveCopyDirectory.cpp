#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include "..\..\language\common_res.h"

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};

static int logs;
void DiagLog(const wchar_t*, ...) { ++logs; }

#include "SaveCopyDirectory.inc"

static int saves;
static bool saveResult;
static LPCWSTR savedFile;
static bool clearFileAfterSave;
static int launches;
static WCHAR launchedFile[1024];
static WCHAR launchedDirectory[1024];
static bool nullFile;
static bool nullDirectory;
static bool changeDuringLaunch;
static int errors;
static DWORD reportedError;
static bool FileSave(FileSaveFlags flags)
{
    ++saves;
    if (flags != FSF_Ask) { std::abort(); }
    if (clearFileAfterSave) {
        Paths.CurrentFile.clear();
    } else if (savedFile) {
        Paths.CurrentFile = savedFile;
    }
    return saveResult;
}
DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info)
{
    ++launches;
    nullFile = !info->lpFile;
    nullDirectory = !info->lpDirectory;
    if (changeDuringLaunch) { Paths.CurrentFile = L"D:\\changed-during-launch\\replacement.txt"; }
    StringCchCopyW(launchedFile, ARRAYSIZE(launchedFile), info->lpFile ? info->lpFile : L"");
    StringCchCopyW(launchedDirectory, ARRAYSIZE(launchedDirectory), info->lpDirectory ? info->lpDirectory : L"");
    return TRUE;
}
#define ShellExecuteExW TestShellExecuteExW
#include "FileLaunchCommand.inc"
#undef ShellExecuteExW

static int runDialogs;
static bool runNull;
static bool changeDuringRun;
static WCHAR runDefault[1024];
static INT_PTR RunDlg(HWND, LPCWSTR text)
{
    ++runDialogs;
    runNull = !text;
    if (changeDuringRun) { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; }
    StringCchCopyW(runDefault, ARRAYSIZE(runDefault), text ? text : L"");
    return 0;
}
#include "FileRunCommand.inc"

static WCHAR clipboardText[1024];
static int clipboardCalls;
static bool mutateAfterCopy;
static WCHAR trayText[128];
static int trayUpdates;
static bool modified;
static bool changed;
static bool deleted;
static WCHAR s_wchTitleExcerpt[128];
static bool TestClipboardText(HWND, LPCWSTR text, size_t length)
{
    ++clipboardCalls;
    if (!text || wcslen(text) != length) { std::abort(); }
    StringCchCopyW(clipboardText, ARRAYSIZE(clipboardText), text);
    if (mutateAfterCopy) { Paths.CurrentFile = L"D:\\changed\\other.txt"; }
    return true;
}
static void GetLngString(int id, LPWSTR output, size_t capacity)
{
    StringCchCopyW(output, capacity, id == IDS_MUI_UNTITLED ? L"Untitled" : L"[%s]");
}
static WCHAR savePrompt[XHUGE_BUFFER];
#include "SavePrompt.inc"

static int tempCalls;
static std::wstring atomicPath;
static bool tempSucceeds;
static bool mutateDuringTemp;
static WCHAR tempDirectory[1024];
static UINT WINAPI TestGetTempFileNameW(LPCWSTR directory, LPCWSTR prefix, UINT unique, LPWSTR output)
{
    ++tempCalls;
    if (wcscmp(prefix, L"NP3") != 0 || unique != 0) { std::abort(); }
    if (mutateDuringTemp) { atomicPath = L"D:\\changed\\replacement.txt"; }
    StringCchCopyW(tempDirectory, COUNTOF(tempDirectory), directory);
    if (tempSucceeds) { StringCchCopyW(output, MAX_PATH_EXPLICIT + 1, L"C:\\temp.tmp"); }
    return tempSucceeds ? 1 : 0;
}
#define GetTempFileNameW TestGetTempFileNameW
#include "AtomicDirectory.inc"
#undef GetTempFileNameW

static bool IsSaveNeeded() { return modified; }
static bool IsFileChangedFlagSet() { return changed; }
static bool IsFileDeletedFlagSet() { return deleted; }
static BOOL TestIsWindow(HWND) { return TRUE; }
static void _ReportEditFailure(bool) {}
static BOOL TestNotifyIcon(DWORD, NOTIFYICONDATAW* data)
{
    ++trayUpdates;
    StringCchCopyW(trayText, ARRAYSIZE(trayText), data->szTip);
    return TRUE;
}
#define SetClipboardText TestClipboardText
#define IsWindow TestIsWindow
#undef Shell_NotifyIcon
#define Shell_NotifyIcon TestNotifyIcon
#include "CurrentFileDisplay.inc"
#undef SetClipboardText
#undef IsWindow
#undef Shell_NotifyIcon

static int editLoads;
static int editSaves;
static std::wstring editPath;
static int openDialogs;
static LPCWSTR openDialogChoice;
[[maybe_unused]] static bool EditLoadFile(HWND, LPCWSTR path, EditFileIOStatus*, FileLoadFlags, bool)
{
    ++editLoads;
    editPath = path;
    return true;
}
[[maybe_unused]] static bool EditSaveFile(HWND, LPCWSTR path, EditFileIOStatus*, FileSaveFlags, bool, HANDLE)
{
    ++editSaves;
    editPath = path;
    return true;
}
[[maybe_unused]] static void UpdateDocumentReadOnlyState() {}
[[maybe_unused]] static bool MRU_FindPath(LPMRULIST, LPCWSTR, int*) { return false; }
[[maybe_unused]] static bool IsFileVarLogFile() { return false; }
[[maybe_unused]] static DocPos SciCall_GetCurrentPos() { return 0; }
[[maybe_unused]] static DocPos SciCall_GetAnchor() { return 0; }
[[maybe_unused]] static std::wstring EditGetBookmarkList(HWND) { return {}; }
[[maybe_unused]] static bool OpenFileDlg(HWND, std::wstring& output, LPCWSTR initialDir)
{
    ++openDialogs;
    if (!openDialogChoice || *initialDir) { return false; }
    output = openDialogChoice;
    return true;
}
DEFINE_ENUM_FLAG_OPERATORS(FileLoadFlags) // as in Notepad3.cpp
static DWORD queryError;
static DWORD TestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (queryError) { *data = {}; return queryError; }
    return Path_QueryAttributesPath(path, data);
}
#define Path_QueryAttributesPath TestQueryAttributes
bool FileIO(bool, LPCWSTR, EditFileIOStatus*, FileLoadFlags, FileSaveFlags, bool, HANDLE = nullptr);
#include "FileLoadPath.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.CurrentFile = L"C:\\work\\document.txt";
    std::wstring file = L"C:\\copies\\copy.txt";

    saveResult = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && saves == 0 && !nullFile && !nullDirectory);
    CHECK(wcscmp(launchedFile, L"C:\\work\\document.txt") == 0);
    CHECK(wcscmp(launchedDirectory, L"C:\\work") == 0);
    Paths.CurrentFile = L"C:\\file.txt";
    launches = 0;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && wcscmp(launchedDirectory, L"C:\\") == 0);
    Paths.CurrentFile.clear();
    launches = 0;
    TestFileLaunch(nullptr);
    CHECK(launches == 0 && saves == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    launches = 0;
    Settings.SaveBeforeRunningTools = true;
    savedFile = L"D:\\saved\\renamed.txt";
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && saves == 1 && wcscmp(launchedFile, savedFile) == 0);
    CHECK(wcscmp(launchedDirectory, L"D:\\saved") == 0);
    launches = 0;
    saveResult = false;
    TestFileLaunch(nullptr);
    CHECK(launches == 0 && saves == 2);
    saveResult = true;
    savedFile = L"";
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && !nullFile && !nullDirectory && !*launchedFile && !*launchedDirectory);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    launches = 0;
    savedFile = nullptr;
    clearFileAfterSave = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && !nullFile && !nullDirectory && !*launchedFile && !*launchedDirectory);
    clearFileAfterSave = false;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    Settings.SaveBeforeRunningTools = false;

    launches = 0;
    changeDuringLaunch = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && wcscmp(launchedFile, L"C:\\work\\document.txt") == 0);
    CHECK(wcscmp(launchedDirectory, L"C:\\work") == 0);
    changeDuringLaunch = false;
    Paths.CurrentFile = L"C:\\work\\document.txt";

    struct RunCase { LPCWSTR input; LPCWSTR expected; } const runCases[] = {
        { L"C:\\simple.txt", L"C:\\simple.txt" },
        { L"C:\\folder\\file name.txt", L"\"C:\\folder\\file name.txt\"" },
        { L"C:\\folder\\file\tname.txt", L"C:\\folder\\file\tname.txt" },
        { L"\"already quoted", L"\"already quoted" },
        { L"C:\\\x03a9\\file name.txt", L"\"C:\\\x03a9\\file name.txt\"" },
        { L"", L"" },
    };
    for (auto const& test : runCases) {
        Paths.CurrentFile = test.input;
        TestFileRun(nullptr);
        CHECK(!runNull && wcscmp(runDefault, test.expected) == 0);
    }
    Paths.CurrentFile = L"C:\\before\\file name.txt";
    changeDuringRun = true;
    TestFileRun(nullptr);
    CHECK(wcscmp(runDefault, L"\"C:\\before\\file name.txt\"") == 0);
    changeDuringRun = false;
    Settings.SaveBeforeRunningTools = true;
    saveResult = false;
    int const beforeRun = runDialogs;
    TestFileRun(nullptr);
    CHECK(runDialogs == beforeRun);
    saveResult = true;
    savedFile = L"D:\\after save\\file.txt";
    TestFileRun(nullptr);
    CHECK(runDialogs == beforeRun + 1 && wcscmp(runDefault, L"\"D:\\after save\\file.txt\"") == 0);
    savedFile = nullptr;
    clearFileAfterSave = true;
    TestFileRun(nullptr);
    CHECK(!runNull && !*runDefault);
    clearFileAfterSave = false;
    Paths.CurrentFile.clear();
    Settings.SaveBeforeRunningTools = false;

    struct SaveDirectoryCase { LPCWSTR input; LPCWSTR directory; } const saveCases[] = {
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"file.txt", L"file.txt" },
    };
    tempSucceeds = true;
    for (auto const& test : saveCases) {
        Paths.CurrentFile = test.input;
        atomicPath = test.input;
        CHECK(TestSavePromptText());
        std::wstring const expected = std::wstring(L"[") + test.directory + L"]";
        CHECK(wcsstr(savePrompt, expected.c_str()) != nullptr);
        int const previousCalls = tempCalls;
        CHECK(TestAtomicDirectory(atomicPath.c_str()));
        CHECK(tempCalls == previousCalls + 1 && wcscmp(tempDirectory, test.directory) == 0);
    }
    tempSucceeds = false;
    CHECK(!TestAtomicDirectory(atomicPath.c_str()));
    Paths.CurrentFile.clear();
    atomicPath.clear();
    int const previousCalls = tempCalls;
    CHECK(!TestAtomicDirectory(atomicPath.c_str()) && tempCalls == previousCalls);
    CHECK(TestSavePromptText() && wcscmp(savePrompt, L"Untitled") == 0);

    LPCWSTR const longSavePath = L"C:\\long directory name for save\\long filename for save.txt";
    Paths.CurrentFile = longSavePath;
    atomicPath = longSavePath;
    tempSucceeds = true;
    mutateDuringTemp = true;
    CHECK(TestAtomicDirectory(atomicPath.c_str()));
    CHECK(wcscmp(tempDirectory, L"C:\\long directory name for save") == 0);
    mutateDuringTemp = false;

    Paths.CurrentFile = L"C:\\long directory name\\long filename.txt";
    TestFileRun(nullptr);
    CHECK(wcscmp(runDefault, L"\"C:\\long directory name\\long filename.txt\"") == 0);

    Paths.CurrentFile = L"C:\\work\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(clipboardCalls == 1 && wcscmp(clipboardText, L"document.txt") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(clipboardCalls == 2 && wcscmp(clipboardText, L"C:\\work") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_PATHNAME);
    CHECK(clipboardCalls == 3 && wcscmp(clipboardText, L"C:\\work\\document.txt") == 0);
    Paths.CurrentFile = L"C:\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"C:\\") == 0);
    Paths.CurrentFile = L"\\\\?\\C:\\folder\\\x03a9.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(wcscmp(clipboardText, L"\x03a9.txt") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"\\\\?\\C:\\folder") == 0);
    Paths.CurrentFile = L"\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(!*clipboardText);
    Paths.CurrentFile.clear();
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(wcscmp(clipboardText, L"Untitled") == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 1 && wcscmp(trayText, L"document.txt") == 0);
    modified = true;
    changed = true;
    StringCchCopyW(Settings2.FileChangedIndicator, ARRAYSIZE(Settings2.FileChangedIndicator), L"changed");
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 2 && wcscmp(trayText, L"* changed document.txt") == 0);
    modified = changed = false;
    Paths.CurrentFile.clear();
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 3 && wcscmp(trayText, L"Untitled") == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";

    mutateAfterCopy = true;
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"C:\\work") == 0);
    CHECK(wcscmp(Paths.CurrentFile.c_str(), L"D:\\changed\\other.txt") == 0);
    mutateAfterCopy = false;
    Paths.CurrentFile = L"C:\\work\\document.txt";

    std::wstring lastCopyDirectory;
    std::wstring dialogDirectory;
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, true);
    CHECK(dialogDirectory == L"C:\\work");
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, true);
    CHECK(dialogDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, false);
    CHECK(dialogDirectory == L"C:\\work");
    Paths.CurrentFile = L"C:\\";
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, false);
    CHECK(dialogDirectory == L"C:\\");
    Paths.CurrentFile = L"C:\\work\\document.txt";
    struct DirectoryCase { LPCWSTR input; LPCWSTR directory; } const directoryCases[] = {
        { L"C:\\file.txt", L"C:\\" }, { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" }, { L"file.txt", L"file.txt" },
        { L"file://D:\\folder\\file.txt", L"file://D:\\folder" }
    };
    for (DirectoryCase const& c : directoryCases) {
        CHECK(Path_DirectoryViewText(c.input) == c.directory);
    }

    file = L"C:\\file.txt";
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == L"C:\\");
    CHECK(file == L"C:\\file.txt");
    file = L"\\\\?\\C:\\folder\\file.txt";
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == L"\\\\?\\C:\\folder");
    file = L"\\\\server\\share\\file.txt";
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == L"\\\\server\\share");
    file = L"folder\\/file.txt";
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == L"folder\\");
    lastCopyDirectory = L"previous";
    _RememberSaveCopyDirectory(lastCopyDirectory, L"");
    CHECK(lastCopyDirectory.empty());

    std::wstring longFile = L"C:\\" + std::wstring(200, L'x') + L"\\file.txt";
    file = longFile;
    _RememberSaveCopyDirectory(lastCopyDirectory, file.c_str());
    CHECK(lastCopyDirectory == longFile.substr(0, longFile.size() - 9));
    CHECK(file == longFile);

    std::wstring overrideDirectory = L"previous";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"C:\\work");
    Paths.CurrentFile = L"C:\\file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"C:\\");
    Paths.CurrentFile = L"folder\\/file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"folder\\");
    Paths.CurrentFile = L"\\file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory.empty());
    overrideDirectory = L"previous";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, nullptr) == ERROR_INVALID_DATA);
    CHECK(overrideDirectory == L"previous");
    Paths.CurrentFile.clear();
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_INVALID_DATA);
    CHECK(overrideDirectory == L"previous");

    EditFileIOStatus status = {};
    CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
    CHECK(editLoads == 1 && editPath == L"C:\\work\\loaded.txt" && !Flags.bDocViewOnlyFromFileAttr);
    {
        // A failed query keeps the previous view-only state.
        int const logsBefore = logs;
        Flags.bDocViewOnlyFromFileAttr = true;
        queryError = ERROR_ACCESS_DENIED;
        CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
        CHECK(Flags.bDocViewOnlyFromFileAttr && logs == logsBefore + 1);
        queryError = 0;
        CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
        CHECK(!Flags.bDocViewOnlyFromFileAttr && editLoads == 3);
    }
    CHECK(FileIO(false, L"C:\\work\\saved.txt", &status, FLF_None, FSF_None, true));
    CHECK(editSaves == 1 && editPath == L"C:\\work\\saved.txt");
    {
        // A NULL path is a caller error, not an allocation failure.
        int const logsBefore = logs;
        CHECK(!FileIO(true, nullptr, &status, FLF_None, FSF_None, true) && editLoads == 3);
        CHECK(Globals.dwLastError == ERROR_INVALID_PARAMETER && logs == logsBefore + 1);
    }

    Paths.CurrentFile = L"C:\\work\\document.txt";
    saves = 0;
    saveResult = true;
    clearFileAfterSave = false;
    savedFile = L"C:\\saved\\renamed.txt";
    CHECK(FileReload(FLF_None, 0, 0));
    CHECK(saves == 1 && testLoadedPath == L"C:\\saved\\renamed.txt");
    savedFile = nullptr;
    // An untitled reload shows the Open dialog, no error.
    Paths.CurrentFile.clear();
    errors = 0;
    openDialogChoice = L"C:\\work\\chosen.txt";
    CHECK(FileReload(FLF_DontSave, 0, 0));
    CHECK(openDialogs == 1 && errors == 0 && testLoadedPath == L"C:\\work\\chosen.txt");
    openDialogChoice = nullptr;
    {
        int const logsBefore = logs;
        CHECK(!FileLoad(nullptr, FLF_None, 0, 0));
        CHECK(!FileLoad(L"C:\\other.txt", FLF_Reload, 0, 0));
        CHECK(saves == 1 && openDialogs == 1 && logs == logsBefore + 2);
    }
    CHECK(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(testLoadedPath == L"C:\\work\\next.txt" && openDialogs == 1);
    openDialogChoice = L"C:\\work\\chosen.txt";
    CHECK(FileLoad(L"", FLF_DontSave, 0, 0));
    CHECK(openDialogs == 2 && testLoadedPath == L"C:\\work\\chosen.txt");
    openDialogChoice = nullptr;
    saveResult = false;
    CHECK(!FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0) && saves == 2);
    saveResult = true;
    {
        // A failed query reports its error instead of offering to create the file; a reload skips it.
        WCHAR module[MAX_PATH];
        CHECK(GetModuleFileNameW(NULL, module, ARRAYSIZE(module)) > 0);
        bool missing = true;
        CHECK(TestCreateQuery(false, module, &missing) && !missing);
        CHECK(TestCreateQuery(false, L"C:\\missing\\np3-create.txt", &missing) && missing);
        errors = 0;
        queryError = ERROR_ACCESS_DENIED;
        CHECK(!TestCreateQuery(false, module, &missing) && errors == 1 && reportedError == ERROR_ACCESS_DENIED);
        CHECK(TestCreateQuery(true, module, &missing) && !missing && errors == 1);
        queryError = 0;
    }

    std::printf("Save Copy directory checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
