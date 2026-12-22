// What notepad3_app_tests does not link: Scintilla and Lexilla, and dark mode, which stays off; and Notepad3.cpp's
// redirected calls (AppFaults.h).
#include "AppFakes.h"
#include "Dialogs.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "FileJob.h"
#include "PathLib.h"
#include "Scintilla.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "SciCall.h"
#include "DarkMode/DarkMode.h"
#include "crypto/crypto.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <optional>
#include <utility>

AppFakes app;

HWND AppCreateThemedDialogParam(HINSTANCE, LPCTSTR, HWND, ThemedDlgProc, LPARAM)
{
    ++app.modelessWarnings;
    return nullptr;
}

void Unexpected(const char* function)
{
    std::fprintf(stderr, "Unexpected application stub: %s\n", function);
    std::abort();
}

Fake<LRESULT(UINT, WPARAM, LPARAM)> scintilla("Scintilla_DirectFunction");

extern "C" LRESULT WINAPI Scintilla_DirectFunction(HANDLE, UINT message, WPARAM wParam, LPARAM lParam)
{
    return scintilla(message, wParam, lParam);
}

int Scintilla_RegisterClasses(void*) { Unexpected(__func__); }
int Scintilla_ReleaseResources() { Unexpected(__func__); }
int Scintilla_InputCodePage() { Unexpected(__func__); }
unsigned Scintilla_GetWindowDPI(void*) { return app.dpi; }
int Scintilla_GetSystemMetricsForDpi(int index, unsigned dpi) { return GetSystemMetricsForDpi(index, dpi); }
int Scintilla_AdjustWindowRectForDpi(LPWRECT rect, unsigned long style, unsigned long exStyle, unsigned)
{
    return AdjustWindowRectEx(reinterpret_cast<RECT*>(rect), style, FALSE, exStyle);
}
ILexer5* LEXILLA_CALL CreateLexer(const char*) { return nullptr; }
extern "C" ptrdiff_t WINAPI RegExFind(const char*, const char*, const bool, int*) { Unexpected(__func__); }

void SetDarkMode(bool) {}
void ReleaseDarkMode() {}
void InitListView(HWND) {}
void InitTreeView(HWND) {}
DWORD GetWindowsBuildNumber(LPDWORD major, LPDWORD minor)
{
    if (major) { *major = 10; }
    if (minor) { *minor = 0; }
    return 19045;
}
bool IsDarkModeSupported() { return false; }
bool CheckDarkModeEnabled() { return false; }
bool ShouldAppsUseDarkModeEx() { return false; }
bool AllowDarkModeForWindowEx(HWND, bool) { return false; }
void AllowDarkModeForButtons(HWND, bool, std::initializer_list<int>) {}
void RefreshTitleBarThemeColor(HWND) {}
bool IsColorSchemeChangeMessage(LPARAM) { return false; }

LPWSTR WINAPI AppGetCommandLine() { return app.commandLine.data(); }

BOOL WINAPI AppShellExecuteEx(SHELLEXECUTEINFOW* info)
{
    if (app.onLaunch) { app.onLaunch(*info); }
    {
        auto const text = [](LPCWSTR value) { return std::wstring(value ? value : L""); };
        std::optional<std::wstring> directory;
        if (info->lpDirectory) { directory = info->lpDirectory; }
        std::wstring const className = (info->fMask & SEE_MASK_CLASSNAME) ? text(info->lpClass) : std::wstring();
        app.launches.push_back({ text(info->lpVerb), text(info->lpFile), text(info->lpParameters), directory, info->fMask,
                                 className, info->nShow });
    } // freed before the error is set
    if (app.launchError != ERROR_SUCCESS) {
        SetLastError(app.launchError);
        return FALSE;
    }
    info->hInstApp = reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(33));
    if (info->fMask & SEE_MASK_NOCLOSEPROCESS) { info->hProcess = CreateEventW(nullptr, TRUE, FALSE, nullptr); }
    return TRUE;
}

DWORD WINAPI AppGetTempPath(DWORD capacity, LPWSTR buffer)
{
    if (app.tempPathError != ERROR_SUCCESS) {
        SetLastError(app.tempPathError);
        return 0;
    }
    if (app.tempPath.size() >= capacity) { return static_cast<DWORD>(app.tempPath.size() + 1); }
    REQUIRE(SUCCEEDED(StringCchCopyW(buffer, capacity, app.tempPath.c_str())));
    return static_cast<DWORD>(app.tempPath.size());
}

DWORD WINAPI AppWaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL, DWORD timeout)
{
    app.waitTimeouts.push_back(timeout);
    return app.onWait ? app.onWait(count, handles, timeout) : app.waitResult;
}

uintptr_t __cdecl AppBeginThread(void*, unsigned, _beginthreadex_proc_type proc, void* parameter, unsigned, unsigned*)
{
    if (app.threadStartFails) { return 0; }
    app.threads.push_back({ proc, parameter });
    return reinterpret_cast<uintptr_t>(CreateEventW(nullptr, TRUE, FALSE, nullptr)); // a handle the caller closes
}

HANDLE WINAPI AppCreateEvent(LPSECURITY_ATTRIBUTES attributes, BOOL manualReset, BOOL initialState, LPCWSTR name)
{
    HANDLE const event = static_cast<int>(app.events.size()) + 1 == app.failEventAt ? nullptr :
        CreateEventW(attributes, manualReset, initialState, name);
    app.events.push_back(event);
    return event;
}

HANDLE WINAPI AppFindFirstChangeNotification(LPCWSTR directory, BOOL, DWORD)
{
    app.watchedDirectories.emplace_back(directory);
    return app.directoryWatchFails ? INVALID_HANDLE_VALUE : CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

BOOL WINAPI AppFindNextChangeNotification(HANDLE) { return !app.rearmFails; }

BOOL WINAPI AppFindCloseChangeNotification(HANDLE notification) { return CloseHandle(notification); }

UINT_PTR WINAPI AppSetTimer(HWND, UINT_PTR id, UINT interval, TIMERPROC proc)
{
    app.timers[id] = { interval, proc };
    return id;
}

BOOL WINAPI AppKillTimer(HWND, UINT_PTR id) { return app.timers.erase(id) != 0; }

BOOL WINAPI AppPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (app.failPosts > 0) {
        --app.failPosts;
        return FALSE;
    }
    return PostMessageW(hwnd, message, wParam, lParam);
}

BOOL WINAPI AppGetCursorPos(LPPOINT point)
{
    ++app.cursorQueries;
    *point = app.cursor;
    return !app.cursorFails;
}

BOOL WINAPI AppScreenToClient(HWND hwnd, LPPOINT point)
{
    return !app.screenToClientFails && ScreenToClient(hwnd, point);
}

BOOL WINAPI AppGetMonitorInfo(HMONITOR monitor, LPMONITORINFO info)
{
    if (app.monitorInfoFails || !GetMonitorInfoW(monitor, info)) {
        return FALSE;
    }
    if (app.workArea) {
        info->rcWork = *app.workArea;
    }
    return TRUE;
}

void* operator new(size_t size, std::nothrow_t const&) noexcept
{
    if (std::exchange(app.nothrowAllocationFails, false)) { return nullptr; }
    try {
        return ::operator new(size);
    } catch (std::bad_alloc const&) {
        return nullptr;
    }
}

HANDLE AppCreateFilePath(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags,
                         HANDLE templateFile)
{
    if (app.createError != ERROR_SUCCESS) {
        SetLastError(app.createError);
        return INVALID_HANDLE_VALUE;
    }
    return Path_CreateFilePath(path, access, share, sa, disposition, flags, templateFile);
}

bool AppIsLoadOnlyIniFile() { return app.loadOnlyIni; }

bool AppCanAccessPathWithPolicy(LPCWSTR path, DWORD, bool loadOnly)
{
    app.iniChecks.emplace_back(path);
    if (app.onIniCheck) { app.onIniCheck(); }
    return app.iniWritable && !loadOnly;
}

bool AppSaveAllSettings(bool)
{
    ++app.settingsSaves;
    return true;
}

WININFO AppGetMyWindowPlacement(HWND, MONITORINFO*, const int, const bool)
{
    if (app.onPlacement) { app.onPlacement(); }
    return app.placement;
}

bool AppGetModuleFilePathText(std::wstring& output)
{
    if (app.moduleLookupFails) { return false; }
    return Path_GetModuleFilePathText(output);
}

DWORD AppExpandEnvironment(std::wstring& text)
{
    if (app.expandError != ERROR_SUCCESS) { return app.expandError; }
    return Path_ExpandEnvironment(text);
}

static DWORD QueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);

bool AppEditSaveFile(HWND, LPCWSTR path, EditFileIOStatus* status, FileSaveFlags flags, bool, HANDLE target)
{
    app.saves.push_back({ path, flags, target });
    if (app.onSave) { app.onSave(app.saves.back()); }
    if (app.saveError != ERROR_SUCCESS) {
        Globals.dwLastError = app.saveError;
        return false;
    }
    status->bEditedDuringSave = app.editedDuringSave;
    status->hasFileSnapshot = QueryAttributes(path, &status->fileSnapshot) == ERROR_SUCCESS &&
        status->fileSnapshot.dwFileAttributes != INVALID_FILE_ATTRIBUTES;
    if ((flags & FSF_EndSession) && !app.editedDuringSave) { SetSaveDone(); }
    return true;
}

bool AppEditPrepareSave(HWND, LPCWSTR path, EditFileIOStatus*, FileSaveFlags, bool, FileCommit& commit)
{
    commit.path = path;
    return true;
}

void AppCommitFile(FileCommit& commit, const std::atomic<bool>&)
{
    app.saves.push_back({ commit.path, FSF_AutoSave, commit.target });
    if (app.onSave) { app.onSave(app.saves.back()); }
    WIN32_FILE_ATTRIBUTE_DATA state;
    if (QueryAttributes(commit.path.c_str(), &state) == ERROR_SUCCESS && state.dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
        commit.changed = commit.expected && !SameFileWatchState(*commit.expected, state);
        commit.state = state;
    }
    commit.error = commit.changed ? static_cast<DWORD>(ERROR_FILE_INVALID) : app.saveError;
    commit.succeeded = commit.error == ERROR_SUCCESS;
}

bool AppCanStartFileJob(LPCWSTR) { return !app.heldFileJob; }

bool AppStartFileJob(LPCWSTR, FileJobWork work, bool writes)
{
    if (app.heldFileJob) { return false; }
    app.heldFileJob = std::move(work);
    app.heldFileJobWrites = writes;
    return true;
}

void RunHeldFileJob()
{
    REQUIRE(app.heldFileJob);
    std::exchange(app.heldFileJob, nullptr)(false);
}

bool AppWaitForFileJob()
{
    if (app.heldFileJob && !app.fileJobStuck) { RunHeldFileJob(); }
    return !app.heldFileJob;
}

bool AppWaitForFileJob(DWORD timeout) { return timeout ? AppWaitForFileJob() : !app.heldFileJob; }

bool AppRunFileJob(LPCWSTR, FileJobWork work, bool)
{
    if (!AppWaitForFileJob()) { return false; }
    work(false);
    return true;
}

bool AppIsFileWriteRunning() { return app.heldFileJob && app.heldFileJobWrites; }
bool AppIsWaitingForFileJob() { return app.waitingForFileJob; }

void AppResetEncryption()
{
    ++app.encryptionResets;
    ResetEncryption();
}

LONG AppInfoBoxLng(UINT, LPCWSTR, UINT uidMsg, ...)
{
    WCHAR format[512] = { L'\0' };
    REQUIRE(GetLngString(uidMsg, format, ARRAYSIZE(format)) > 0);
    WCHAR message[1024] = { L'\0' };
    va_list args;
    va_start(args, uidMsg);
    StringCchVPrintfW(message, ARRAYSIZE(message), format, args);
    va_end(args);
    app.messages.emplace_back(message);
    if (app.onInfoBox) { std::exchange(app.onInfoBox, nullptr)(); }
    return app.infoBoxAnswer;
}

DWORD AppInfoBoxLastError(LPCWSTR context, DWORD error)
{
    app.errors.push_back({ context ? context : L"", error });
    return error;
}

LPVOID WINAPI AppHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes)
{
    if (app.failAllocAt > 0 && --app.failAllocAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}

LPVOID WINAPI AppHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes)
{
    return app.failReAlloc ? nullptr : HeapReAlloc(heap, flags, memory, bytes);
}

int AppMRUCount(LPMRULIST) { return static_cast<int>(app.recentFiles.size()); }

std::wstring AppMRUEnum(LPMRULIST, int index)
{
    ++app.recentReads;
    return (index >= 0 && static_cast<size_t>(index) < app.recentFiles.size()) ? app.recentFiles[index] : std::wstring();
}

bool AppMRUDelete(LPMRULIST, int index)
{
    if (index < 0 || static_cast<size_t>(index) >= app.recentFiles.size()) { return false; }
    app.recentFiles.erase(app.recentFiles.begin() + index);
    return true;
}

void AppDiagLog(const wchar_t*, ...) { ++app.diagnostics; }

DWORD WINAPI AppFormatMessage(DWORD, LPCVOID, DWORD, DWORD, LPWSTR buffer, DWORD size, va_list*)
{
    if (!app.systemMessage) { return 0; }
    REQUIRE(SUCCEEDED(StringCchCopyW(buffer, size, app.systemMessage->c_str())));
    return static_cast<DWORD>(app.systemMessage->size());
}

int WINAPI AppMessageBox(HWND, LPCWSTR text, LPCWSTR, UINT)
{
    app.messageBoxes.emplace_back(text);
    return IDOK;
}

LRESULT WINAPI AppSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message != WM_COPYDATA) { return SendMessageW(hwnd, message, wParam, lParam); }
    auto const* const data = reinterpret_cast<COPYDATASTRUCT const*>(lParam);
    auto const* const bytes = static_cast<BYTE const*>(data->lpData);
    app.copyData.emplace_back(bytes, bytes + data->cbData);
    return TRUE;
}

bool AppGetAppDirectory(std::wstring& output)
{
    if (!app.appDirectory) { return false; }
    output = *app.appDirectory;
    return true;
}

bool AppGetCurrentDirectory(std::wstring& output)
{
    if (!app.currentDirectory) { return false; }
    output = *app.currentDirectory;
    return true;
}

BOOL WINAPI AppCreateProcess(LPCWSTR, LPWSTR command, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID,
                             LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
{
    if (app.failProcesses > 0) {
        --app.failProcesses;
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    app.processes.emplace_back(command);
    // signalled, so the launcher's wait returns at once
    info->hProcess = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    info->hThread = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    return TRUE;
}

namespace {

std::filesystem::path NewTemporaryDirectory(std::wstring const& prefix)
{
    GUID guid;
    REQUIRE(SUCCEEDED(CoCreateGuid(&guid)));
    WCHAR name[40];
    REQUIRE(StringFromGUID2(guid, name, ARRAYSIZE(name)) > 0);
    std::filesystem::path directory = std::filesystem::temp_directory_path() / (prefix + name);
    REQUIRE(std::filesystem::create_directory(directory));
    return directory;
}

}

TemporaryDirectory::TemporaryDirectory(std::wstring const& prefix) : path(NewTemporaryDirectory(prefix)) {}

TemporaryDirectory::~TemporaryDirectory()
{
    std::error_code ignored;
    std::filesystem::remove_all(path, ignored);
}

HRESULT WINAPI AppPathCreateFromUrl(LPCWSTR url, LPWSTR path, DWORD* length, DWORD flags)
{
    if (app.failUrlConversion) { return app.urlConversionError; }
    if (app.unterminatedUrlConversion) {
        std::fill_n(path, *length, L'x');
        return S_OK;
    }
    return PathCreateFromUrlW(url, path, length, flags);
}

HRESULT WINAPI AppUrlUnescape(LPWSTR url, LPWSTR output, DWORD* length, DWORD flags)
{
    if (app.failUrlConversion) { return app.urlConversionError; }
    return UrlUnescapeW(url, output, length, flags);
}

HRESULT WINAPI AppUrlCreateFromPath(LPCWSTR path, LPWSTR url, DWORD* length, DWORD flags)
{
    if (FAILED(app.fileUrlError)) { return app.fileUrlError; }
    return UrlCreateFromPathW(path, url, length, flags);
}

HRESULT WINAPI AppAssocQueryString(ASSOCF flags, ASSOCSTR kind, LPCWSTR association, LPCWSTR extra, LPWSTR output, DWORD* length)
{
    ++app.associationQueries;
    REQUIRE((flags & ASSOCF_IS_PROTOCOL));
    REQUIRE(kind == ASSOCSTR_PROGID);
    REQUIRE(std::wstring(association) == L"https");
    REQUIRE(extra == nullptr);
    if (FAILED(app.associationError) && (output || !app.associationFailsOnRead)) {
        if (output && *length) { output[0] = L'X'; } // a failed read may leave text behind
        return app.associationError;
    }
    auto const required = static_cast<DWORD>(app.browserClass.size() + 1);
    if (!output) {
        *length = required;
        return S_FALSE;
    }
    if (*length < required) {
        *length = required;
        return E_POINTER;
    }
    REQUIRE(SUCCEEDED(StringCchCopyW(output, *length, app.browserClass.c_str())));
    *length = required;
    return S_OK;
}

BOOL WINAPI AppEnumWindows(WNDENUMPROC callback, LPARAM context)
{
    ++app.windowEnumerations;
    for (HWND const hwnd : app.windows) {
        if (!callback(hwnd, context)) { return FALSE; }
    }
    return TRUE;
}

UINT WINAPI AppDragQueryFile(HDROP drop, UINT index, LPWSTR file, UINT capacity)
{
    if (file && app.failDropReadAt == index) { return 0; }
    return DragQueryFileW(drop, index, file, capacity);
}

void WINAPI AppDragFinish(HDROP drop)
{
    app.dropFinishes.push_back(app.errors.size());
    DragFinish(drop);
}

BOOL WINAPI AppSetForegroundWindow(HWND hwnd)
{
    app.foregroundWindows.push_back(hwnd);
    return TRUE;
}

BOOL WINAPI AppLockSetForegroundWindow(UINT code)
{
    app.foregroundLocks.push_back(code);
    return TRUE;
}

DWORD AppGetKnownFolderText(REFKNOWNFOLDERID folder, std::wstring& output)
{
    if (folder != FOLDERID_LocalAppData || (!app.localAppData && app.knownFolderError == ERROR_SUCCESS)) {
        return Path_GetKnownFolderText(folder, output);
    }
    if (app.knownFolderError != ERROR_SUCCESS) { return app.knownFolderError; }
    output = *app.localAppData;
    return ERROR_SUCCESS;
}

static DWORD QueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (app.queryError != ERROR_SUCCESS) { return app.queryError; }
    if (app.attributes) {
        *data = {};
        data->dwFileAttributes = *app.attributes;
        return ERROR_SUCCESS;
    }
    return Path_QueryAttributesPath(path, data);
}

DWORD AppQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    DWORD const result = QueryAttributes(path, data);
    if (app.onQuery) { std::exchange(app.onQuery, nullptr)(); }
    return result;
}

bool AppCopyFilePath(LPCWSTR source, LPCWSTR destination, bool failIfExists)
{
    if (app.copyError != ERROR_SUCCESS) {
        SetLastError(app.copyError);
        return false;
    }
    return Path_CopyFilePath(source, destination, failIfExists);
}

DWORD AppListFilesText(LPCWSTR directory, std::vector<std::wstring>& names)
{
    DWORD const error = Path_ListFilesText(directory, names);
    return app.listError != ERROR_SUCCESS ? app.listError : error;
}

bool AppOpenFileDlg(HWND, std::wstring& filePath, LPCWSTR initialDir)
{
    app.openDialogs.emplace_back(initialDir ? initialDir : L"");
    if (!app.openChoice) { return false; }
    filePath = *app.openChoice;
    return true;
}

bool AppFileOpenDlg(HWND hwnd, std::wstring& filePath, LPCWSTR initialDir, LPCWSTR, LPCWSTR, DWORD)
{
    REQUIRE(initialDir);
    return AppOpenFileDlg(hwnd, filePath, initialDir);
}

DWORD AppCanonicalizeText(std::wstring& path, LPCWSTR base)
{
    return app.canonicalizeError != ERROR_SUCCESS ? app.canonicalizeError : Path_CanonicalizeText(path, base);
}

DWORD AppRelativeToAppText(std::wstring& path, bool sourceIsFile, bool unexpandEnv, bool unexpandMyDocs)
{
    return app.relativeError != ERROR_SUCCESS ? app.relativeError : Path_RelativeToAppText(path, sourceIsFile, unexpandEnv, unexpandMyDocs);
}

DWORD AppAbsoluteFromAppText(std::wstring& path, bool expand)
{
    return app.absoluteError != ERROR_SUCCESS ? app.absoluteError : Path_AbsoluteFromAppText(path, expand);
}

bool AppEditLoadFile(HWND, LPCWSTR path, EditFileIOStatus* const status, FileLoadFlags flags, bool, // const as in Edit.h: MSVC mangles it
                     std::shared_ptr<FileRead> read)
{
    app.loads.emplace_back(path);
    app.loadFlags.push_back(flags);
    app.loadReads.push_back(read && read->data ? std::string(read->data.get(), read->size) : std::string());
    if (QueryAttributes(path, &status->fileSnapshot) != ERROR_SUCCESS) { status->fileSnapshot.dwFileAttributes = INVALID_FILE_ATTRIBUTES; }
    if (app.onLoad) { app.onLoad(*status); }
    return !app.loadFails;
}

bool AppFileMRUDlg(HWND, std::wstring& filePath)
{
    ++app.recentDialogs;
    if (!app.recentChoice) { return false; }
    filePath = *app.recentChoice;
    return true;
}

bool AppFavoritesDlg(HWND, std::wstring& path)
{
    ++app.favoritesDialogs;
    if (!app.favoriteChoice) { return false; }
    path = *app.favoriteChoice;
    return true;
}

bool AppResolveShortcutText(std::wstring& path)
{
    if (app.shortcutFails) { return false; }
    if (!app.shortcutTarget) { return Path_ResolveShortcutText(path); }
    path = *app.shortcutTarget;
    return true;
}

bool AppDialogNewWindow(HWND, bool, LPCWSTR filePath, WININFO*)
{
    app.newWindows.emplace_back(filePath ? filePath : L"");
    return !app.newWindowFails;
}

INT_PTR AppRunDlg(HWND, LPCWSTR lpstrDefault)
{
    REQUIRE(lpstrDefault);
    if (app.onRun) { app.onRun(); }
    app.runDialogs.emplace_back(lpstrDefault);
    return 0;
}

bool AppSaveFileDlg(HWND, std::wstring& filePath, const std::wstring& initialDir)
{
    app.saveDialogs.push_back(initialDir);
    if (!app.saveAs) { return false; }
    filePath = *app.saveAs;
    return true;
}

bool AppSetClipboardText(HWND, LPCWSTR pszTextW, size_t cchTextW)
{
    REQUIRE(pszTextW);
    REQUIRE(wcslen(pszTextW) == cchTextW);
    app.clipboard.emplace_back(pszTextW);
    return true;
}

BOOL WINAPI AppShellNotifyIcon(DWORD message, PNOTIFYICONDATAW data)
{
    if (message == NIM_DELETE) { return TRUE; }
    REQUIRE(message == NIM_MODIFY);
    app.trayTips.emplace_back(data->szTip);
    return TRUE;
}

namespace {

WCHAR const instanceClass[] = L"Notepad3InstanceTest";
WCHAR const fileNameClass[] = L"Notepad3InstanceTestFileName";

LRESULT CALLBACK FileNameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_GETTEXT && app.onFileNameRead) {
        std::exchange(app.onFileNameRead, nullptr)();
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

}

InstanceWindows::InstanceWindows() : previousClass(s_wchWndClass)
{
    WNDCLASSW instance{ 0, DefWindowProcW, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, instanceClass };
    WNDCLASSW fileName{ 0, FileNameProc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, fileNameClass };
    REQUIRE(RegisterClassW(&instance));
    REQUIRE(RegisterClassW(&fileName));
    REQUIRE(SUCCEEDED(StringCchCopyW(s_wchWndClass, ARRAYSIZE(s_wchWndClass), instanceClass)));
}

InstanceWindows::~InstanceWindows()
{
    for (HWND const hwnd : app.windows) { DestroyWindow(hwnd); }
    UnregisterClassW(fileNameClass, GetModuleHandleW(nullptr));
    UnregisterClassW(instanceClass, GetModuleHandleW(nullptr));
    StringCchCopyW(s_wchWndClass, ARRAYSIZE(s_wchWndClass), previousClass.c_str());
}

HWND InstanceWindows::Instance(std::wstring const& file, bool withFileName)
{
    HWND const hwnd = CreateWindowExW(0, instanceClass, L"", 0, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(hwnd);
    app.windows.push_back(hwnd);
    if (withFileName) {
        REQUIRE(CreateWindowExW(0, fileNameClass, file.c_str(), WS_CHILD, 0, 0, 0, 0, hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FILENAME)), GetModuleHandleW(nullptr), nullptr));
    }
    return hwnd;
}

namespace {

// The product globals as the program starts; each test case starts from them.
struct Globals0 {
    GLOBALS_T globals;
    PATHS_T paths;
    FLAGS_T flags;
    SETTINGS_T settings;
    SETTINGS2_T settings2;
};
std::optional<Globals0> initial;

class ClearFakes final : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;
    void testCasePartialStarting(const Catch::TestCaseInfo&, uint64_t) override
    {
        if (!initial) { initial = Globals0{ Globals, Paths, Flags, Settings, Settings2 }; }
        scintilla.Clear();
        app = AppFakes{};
        Globals.hndlProcessHeap = GetProcessHeap();
        Globals.hInstance = GetModuleHandleW(nullptr);
        Globals.hLngResContainer = Globals.hInstance;
    }
    void testCasePartialEnded(const Catch::TestCaseStats&, uint64_t) override
    {
        Globals = initial->globals;
        Paths = initial->paths;
        Flags = initial->flags;
        Settings = initial->settings;
        Settings2 = initial->settings2;
    }
};

}

CATCH_REGISTER_LISTENER(ClearFakes)
