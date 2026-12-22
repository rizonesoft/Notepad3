#pragma once
// What notepad3_app_tests records and fakes for Notepad3.cpp (see AppFaults.h). Every run of a test case (each section
// and generated value) starts with these defaults, and the product globals are restored after it.
#include "Fakes.h"
#include <shellapi.h>
#include <process.h>
#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct AppFakes {
    // GetCommandLine's text.
    std::wstring commandLine;
    // Every ShellExecuteExW launch, recorded after onLaunch ran; it fails with launchError. A launch asking for its
    // process gets a fresh event as one.
    struct Launch { std::wstring verb, file, parameters; std::optional<std::wstring> directory; ULONG mask; std::wstring className; int show; };
    std::vector<Launch> launches;
    DWORD launchError = ERROR_SUCCESS;
    std::function<void(SHELLEXECUTEINFOW const&)> onLaunch;
    // GetTempPathW's directory, unless it fails with tempPathError.
    std::wstring tempPath;
    DWORD tempPathError = ERROR_SUCCESS;
    // WaitForMultipleObjects' result, or onWait's, and the timeouts it was given.
    DWORD waitResult = WAIT_OBJECT_0;
    std::vector<DWORD> waitTimeouts;
    std::function<DWORD(DWORD count, HANDLE const* handles, DWORD timeout)> onWait;
    // The threads _beginthreadex was asked to start, which do not run; it fails if threadStartFails.
    struct Thread { _beginthreadex_proc_type proc; void* parameter; };
    std::vector<Thread> threads;
    bool threadStartFails = false;
    int modelessWarnings = 0;
    // The events CreateEvent made; the one at failEventAt, counted from 1, fails.
    std::vector<HANDLE> events;
    int failEventAt = 0;
    // The directories FindFirstChangeNotificationW watches, each with an unsignalled event; it fails if
    // directoryWatchFails, FindNextChangeNotification if rearmFails.
    std::vector<std::wstring> watchedDirectories;
    bool directoryWatchFails = false;
    bool rearmFails = false;
    // The timers set and not killed, by ID; none runs.
    struct Timer { UINT interval; TIMERPROC proc; };
    std::map<UINT_PTR, Timer> timers;
    // The next failPosts PostMessage calls fail; the others post.
    int failPosts = 0;
    // The next nothrow allocation of the program fails.
    bool nothrowAllocationFails = false;
    // Path_CreateFilePath fails with createError, else it creates the file.
    DWORD createError = ERROR_SUCCESS;
    // EditSaveFile's calls; it fails with saveError, and onSave runs during it.
    struct Save { std::wstring path; FileSaveFlags flags; HANDLE target; };
    std::vector<Save> saves;
    DWORD saveError = ERROR_SUCCESS;
    std::function<void(Save const&)> onSave;
    // A started file job is held until a wait or RunHeldFileJob runs it; with fileJobStuck a wait gives it up. A job that
    // is run and waited for in one call runs at once. waitingForFileJob: a wait's dialog dispatches messages.
    std::function<void(const std::atomic<bool>&)> heldFileJob;
    bool heldFileJobWrites = false;
    bool fileJobStuck = false;
    bool waitingForFileJob = false;
    // EditSaveFile reports an edit during the write.
    bool editedDuringSave = false;
    int encryptionResets = 0;
    bool loadOnlyIni = false;
    bool iniWritable = false;
    std::vector<std::wstring> iniChecks;
    std::function<void()> onIniCheck;
    int settingsSaves = 0;
    // GetMyWindowPlacement's result; onPlacement runs during it.
    WININFO placement = { 1, 2, 300, 400, false, 100, 96 };
    std::function<void()> onPlacement;
    // Path_GetModuleFilePathText fails, else it looks up this program.
    bool moduleLookupFails = false;
    // The allocation of Notepad3.cpp that fails, counted from 1; 0 for none. Its reallocations fail with failReAlloc.
    int failAllocAt = 0;
    bool failReAlloc = false;
    // The recent files list, and how often it was read.
    std::vector<std::wstring> recentFiles;
    int recentReads = 0;
    // The program and current directories; a lookup fails without one.
    std::optional<std::wstring> appDirectory = L"C:\\Program Files\\Notepad3";
    std::optional<std::wstring> currentDirectory = L"C:\\Work";
    // FormatMessageW's text for any error, or its failure without one.
    std::optional<std::wstring> systemMessage = L"System message";
    // CreateProcessW's command lines; the first failProcesses fail with ERROR_ACCESS_DENIED.
    std::vector<std::wstring> processes;
    int failProcesses = 0;
    // The top-level windows EnumWindows walks, and how often it was called.
    std::vector<HWND> windows;
    int windowEnumerations = 0;
    // Runs once, when the file-name control of an InstanceWindows instance is next read.
    std::function<void()> onFileNameRead;
    // PathCreateFromUrlW and UrlUnescapeW fail with urlConversionError, or PathCreateFromUrlW fills its whole buffer
    // without a terminator; UrlCreateFromPathW fails with fileUrlError.
    bool failUrlConversion = false;
    HRESULT urlConversionError = E_FAIL;
    HRESULT fileUrlError = S_OK;
    // Path_ExpandEnvironment fails with expandError.
    DWORD expandError = ERROR_SUCCESS;
    // The https protocol's ProgID that AssocQueryStringW reports, and how often it was asked; its queries fail with
    // associationError, only the one reading the ProgID if associationFailsOnRead.
    std::wstring browserClass = L"NP3.TestBrowser";
    int associationQueries = 0;
    HRESULT associationError = S_OK;
    bool associationFailsOnRead = false;
    bool unterminatedUrlConversion = false;
    // DragQueryFileW reads a real drop, except the name at failDropReadAt, which it copies none of. DragFinish frees
    // the drop and records how many errors were reported by then.
    std::optional<UINT> failDropReadAt;
    std::vector<size_t> dropFinishes;
    // Path_QueryAttributesPath fails with queryError, or reports attributes without looking; onQuery runs once, after
    // the next query. Path_CopyFilePath fails with copyError; Path_ListFilesText lists the files and fails with
    // listError.
    DWORD queryError = ERROR_SUCCESS;
    std::optional<DWORD> attributes;
    std::function<void()> onQuery;
    DWORD copyError = ERROR_SUCCESS;
    DWORD listError = ERROR_SUCCESS;
    // The local application data folder, unless its lookup fails with knownFolderError.
    std::optional<std::wstring> localAppData;
    DWORD knownFolderError = ERROR_SUCCESS;
    // The files of new windows, which succeed unless newWindowFails; the Open dialogs' directories; the windows
    // brought to the foreground.
    std::vector<std::wstring> newWindows;
    bool newWindowFails = false;
    std::vector<std::wstring> openDialogs;
    std::vector<HWND> foregroundWindows;
    std::vector<UINT> foregroundLocks;
    // The Run dialogs' default command lines, recorded after onRun ran.
    std::vector<std::wstring> runDialogs;
    std::function<void()> onRun;
    // The Save dialogs' initial directories; a dialog chooses saveAs, or is cancelled without one.
    std::vector<std::wstring> saveDialogs;
    std::optional<std::wstring> saveAs;
    // The Open dialogs, also of a bitmap, choose openChoice, or are cancelled without one.
    std::optional<std::wstring> openChoice;
    // Path_CanonicalizeText, Path_RelativeToAppText and Path_AbsoluteFromAppText fail with these.
    DWORD canonicalizeError = ERROR_SUCCESS;
    DWORD relativeError = ERROR_SUCCESS;
    DWORD absoluteError = ERROR_SUCCESS;
    // EditLoadFile's paths, flags and given data; a load fails with loadFails, after onLoad set its status.
    std::vector<std::wstring> loads;
    std::vector<FileLoadFlags> loadFlags;
    std::vector<std::string> loadReads; // the data a background reload read
    bool loadFails = false;
    std::function<void(EditFileIOStatus&)> onLoad;
    // The recent-files dialogs; one chooses recentChoice, or is cancelled without one.
    int recentDialogs = 0;
    std::optional<std::wstring> recentChoice;
    // The Favorites dialogs; one chooses favoriteChoice, or is cancelled without one.
    int favoritesDialogs = 0;
    std::optional<std::wstring> favoriteChoice;
    // Path_ResolveShortcutText resolves to shortcutTarget, fails if shortcutFails, else resolves for real.
    std::optional<std::wstring> shortcutTarget;
    bool shortcutFails = false;
    // The clipboard texts and the tray icon tips.
    std::vector<std::wstring> clipboard;
    std::vector<std::wstring> trayTips;
    // InfoBoxLng's answer.
    LONG infoBoxAnswer = IDOK;
    std::function<void()> onInfoBox;
    // The data of every WM_COPYDATA message, which is not sent.
    std::vector<std::vector<BYTE>> copyData;
    int diagnostics = 0;
    // MessageBoxW's texts.
    std::vector<std::wstring> messageBoxes;
    // InfoBoxLng's texts, formatted from AppStrings.rc, and InfoBoxLastError's reports.
    std::vector<std::wstring> messages;
    struct Error { std::wstring context; DWORD error; };
    std::vector<Error> errors;
    // The pointer GetCursorPos reports, unless cursorFails; cursorQueries counts its calls. ScreenToClient fails if
    // screenToClientFails. GetMonitorInfoW reports workArea as the work area while it is set, or fails if
    // monitorInfoFails. Scintilla_GetWindowDPI reports dpi.
    POINT cursor = {};
    bool cursorFails = false;
    int cursorQueries = 0;
    bool screenToClientFails = false;
    std::optional<RECT> workArea;
    bool monitorInfoFails = false;
    UINT dpi = USER_DEFAULT_SCREEN_DPI;
};

extern AppFakes app;

void RunHeldFileJob();

// A new directory in the temporary folder, removed with its files: a GUID names it, because a crashed run leaves its
// directory and process IDs are reused.
class TemporaryDirectory {
public:
    explicit TemporaryDirectory(std::wstring const& prefix);
    ~TemporaryDirectory();
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    std::filesystem::path const path;
};

// Other instances as hidden windows of the main window class, each with its file in the file-name control;
// EnumWindows walks only these.
class InstanceWindows {
public:
    InstanceWindows();
    ~InstanceWindows();
    InstanceWindows(const InstanceWindows&) = delete;
    InstanceWindows& operator=(const InstanceWindows&) = delete;

    // An instance holding a file; without one it has no file-name control.
    HWND Instance(std::wstring const& file, bool withFileName = true);

private:
    std::wstring const previousClass;
};
