#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <new>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};

#include "RelaunchHelpers.inc"
static bool s_bIsProcessElevated;
static bool s_IsThisAnElevatedRelaunch;
static bool s_bIsRunAsAdmin;
static bool s_flagDisplayHelp;
static std::wstring commandLine;
static std::wstring launchedArguments;
static std::wstring launchedFile;
static bool shellSuccess;
static int launches;
static bool clobberLastErrorOnFree;
static bool releaseModuleDuringShell;

void* operator new(size_t size) {
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept {
    std::free(memory);
    if (clobberLastErrorOnFree) { SetLastError(ERROR_INVALID_HANDLE); }
}
void operator delete(void* memory, size_t) noexcept { operator delete(memory); }
static LPWSTR TestGetCommandLine() { return commandLine.data(); }
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    ++launches;
    if (releaseModuleDuringShell) { Path_ReleaseCaches(); }
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedFile = info->lpFile ? info->lpFile : L"";
    if (!shellSuccess) { SetLastError(ERROR_CANCELLED); }
    return shellSuccess;
}
static HWND TestGetForegroundWindow() { return nullptr; }
static HMONITOR TestMonitorFromWindow(HWND, DWORD) { return nullptr; }
#undef GetCommandLine
#define GetCommandLine TestGetCommandLine
#undef ShellExecuteExW
#define ShellExecuteExW TestShellExecuteExW
#undef GetForegroundWindow
#define GetForegroundWindow TestGetForegroundWindow
#undef MonitorFromWindow
#define MonitorFromWindow TestMonitorFromWindow
static bool loadOnlyIni;
static bool TestIsLoadOnlyIniFile() { return loadOnlyIni; }
#define IsLoadOnlyIniFile TestIsLoadOnlyIniFile
bool RelaunchElevated(LPCWSTR lpNewCmdLnArgs, HANDLE* phProcess = nullptr);
#include "RelaunchElevated.inc"

static bool snapshotSaveSuccess = true;
static bool snapshotLaunchSuccess = true;
static bool snapshotTempSuccess = true;
static bool snapshotReservationSuccess = true;
static int snapshotSaves;
static int snapshotLaunches;
static int saveDone;
static int deletedFiles;
static int deletedSnapshots;
static int snapshotReservations;
static std::wstring snapshotArgs;
static std::wstring snapshotPath;
static bool SaveAllSettings(bool) { return true; }
static bool IsAppClosing() { return false; }
static DocPos SciCall_GetCurrentPos() { return 12; }
static DocLn SciCall_LineFromPosition(DocPos) { return 2; }
static DocPos SciCall_GetColumn(DocPos) { return 4; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return { 1, 2, 300, 400, false, 100, 96 }; }
static int Encoding_GetCurrent() { return 0; }
static int Encoding_GetNameW(int, LPWSTR output, size_t capacity) {
    return SUCCEEDED(StringCchCopyW(output, capacity, L"UTF-8")) ? 5 : 0;
}
DEFINE_ENUM_FLAG_OPERATORS(FileSaveFlags)
static FileSaveFlags snapshotFlags;
static HANDLE snapshotTarget;
static bool FileIO(bool, LPCWSTR path, EditFileIOStatus*, FileLoadFlags, FileSaveFlags flags, bool, HANDLE target) {
    ++snapshotSaves;
    snapshotFlags = flags;
    snapshotTarget = target;
    snapshotPath = path ? path : L"";
    if (!snapshotSaveSuccess) { Globals.dwLastError = ERROR_WRITE_FAULT; }
    return snapshotSaveSuccess;
}
static HANDLE const childProcess = reinterpret_cast<HANDLE>(7);
static DWORD waitResult = WAIT_OBJECT_0; // the child's load confirmation
static DWORD waitTimeout;
static int waits;
static int infoBoxes;
static std::wstring infoBoxText;
static bool TestRelaunch(LPCWSTR args, HANDLE* process) {
    ++snapshotLaunches;
    snapshotArgs = args ? args : L"";
    if (!snapshotLaunchSuccess) { SetLastError(ERROR_CANCELLED); return false; }
    *process = childProcess;
    return true;
}
static DWORD WINAPI TestWaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL all, DWORD timeout) {
    ++waits;
    waitTimeout = timeout;
    return (count == 2 && handles[0] && handles[1] == childProcess && !all) ? waitResult : WAIT_FAILED;
}
static LONG InfoBoxLng(UINT, LPCWSTR, UINT, LPCWSTR text) { ++infoBoxes; infoBoxText = text; return IDOK; }
#define IDS_MUI_RELAUNCH_UNCONFIRMED 1
constexpr DWORD RELAUNCH_LOADED_TIMEOUT_MS = 30000;
static void SetSaveDone() { ++saveDone; }
static DWORD WINAPI TestGetTempPathW(DWORD size, LPWSTR output) {
    if (!snapshotTempSuccess) { SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
    StringCchCopyW(output, size, L"C:\\Temp\\");
    return 8;
}
static UINT WINAPI TestGetTempFileNameW(LPCWSTR, LPCWSTR, UINT, LPWSTR output) {
    StringCchCopyW(output, MAX_PATH, L"C:\\Temp\\NP3A123.tmp");
    return 1;
}
static BOOL WINAPI TestDeleteFileW(LPCWSTR) { ++deletedFiles; return TRUE; }
static HANDLE const snapshotHandle = reinterpret_cast<HANDLE>(1);
static DWORD snapshotShare;
static DWORD snapshotDisposition;
static int openSnapshotHandles;
static HANDLE TestSnapshotCreateFile(LPCWSTR, DWORD, DWORD share, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE) {
    ++snapshotReservations;
    snapshotShare = share;
    snapshotDisposition = disposition;
    if (!snapshotReservationSuccess) { SetLastError(ERROR_FILE_EXISTS); return INVALID_HANDLE_VALUE; }
    ++openSnapshotHandles;
    return snapshotHandle;
}
static int deletesWhileHeld;
static bool TestSnapshotDeleteFile(LPCWSTR) { ++deletedSnapshots; deletesWhileHeld += openSnapshotHandles; return true; }
static BOOL WINAPI TestCloseHandle(HANDLE handle) { if (handle == snapshotHandle) { --openSnapshotHandles; } return TRUE; }
#undef GetTempPathW
#undef GetTempFileNameW
#undef DeleteFileW
#define GetTempPathW TestGetTempPathW
#define GetTempFileNameW TestGetTempFileNameW
#define DeleteFileW TestDeleteFileW
#define RelaunchElevated TestRelaunch
#define WaitForMultipleObjects TestWaitForMultipleObjects
#define RELAUNCH_ELEVATED_BUF_ARG L"tmpfbuf="
#undef CloseHandle
#define Path_CreateFilePath TestSnapshotCreateFile
#define Path_DeleteFilePath TestSnapshotDeleteFile
#define CloseHandle TestCloseHandle
#include "DoElevatedRelaunch.inc"
#undef RelaunchElevated

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Flags.bDoRelaunchElevated = true;
    Paths.IniFile = L"C:\\Config\\settings.ini";
    commandLine = L"\"C:\\Program Files\\Notepad3.exe\" /u /n \"file.txt\"";
    shellSuccess = true;
    CHECK(RelaunchElevated(nullptr));
    CHECK(launches == 1 && launchedArguments == L"/f \"C:\\Config\\settings.ini\" /n \"file.txt\"");
    // a load-only redirecting INI is not passed: the elevated instance follows the redirect itself
    loadOnlyIni = true;
    CHECK(RelaunchElevated(nullptr) && launchedArguments == L"/n \"file.txt\"");
    loadOnlyIni = false;
    CHECK(!launchedFile.empty());
    CHECK(RelaunchElevated(L"/f \"C:\\other.ini\" -u /x"));
    CHECK(launchedArguments == L"/f \"C:\\other.ini\" /x");
    // only an unquoted argument is the switch: quoted text keeps its /u, -u and /f
    CHECK(RelaunchElevated(L"/f \"C:\\folder /u name.ini\""));
    CHECK(launchedArguments == L"/f \"C:\\folder /u name.ini\"");
    CHECK(RelaunchElevated(L"  -U   /n \"my -u /f file.txt\"  /U"));
    CHECK(launchedArguments == L"/f \"C:\\Config\\settings.ini\" /n \"my -u /f file.txt\"");
    CHECK(RelaunchElevated(L"/m \"a\\\" -u b\" -F x /update"));
    CHECK(launchedArguments == L"/m \"a\\\" -u b\" -F x /update");
    // an unquoted file name keeps its blanks
    CHECK(RelaunchElevated(L"/u C:\\Temp\\my  file.txt"));
    CHECK(launchedArguments == L"/f \"C:\\Config\\settings.ini\" C:\\Temp\\my  file.txt");
    // every form of the INI-file option keeps the active INI from being inserted
    CHECK(RelaunchElevated(L"/fx local.ini /x"));
    CHECK(launchedArguments == L"/fx local.ini /x");
    CHECK(RelaunchElevated(L"--F0 /x"));
    CHECK(launchedArguments == L"--F0 /x");
    std::wstring const expectedExecutable = launchedFile;
    releaseModuleDuringShell = true;
    CHECK(RelaunchElevated(L"/f x"));
    releaseModuleDuringShell = false;
    CHECK(launchedFile == expectedExecutable);
    CHECK(RelaunchElevated(L"/f x"));
    shellSuccess = false;
    clobberLastErrorOnFree = true;
    CHECK(!RelaunchElevated(L"/x"));
    CHECK(GetLastError() == ERROR_CANCELLED);
    clobberLastErrorOnFree = false;
    shellSuccess = true;
    std::wstring const longArguments(CMDLN_LENGTH_LIMIT + 1, L'x');
    int const beforeFailures = launches;
    CHECK(!RelaunchElevated(longArguments.c_str()));
    CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeFailures);
    Paths.IniFile.clear();
    int const beforeEmpty = launches;
    CHECK(!RelaunchElevated(L"/u") && launches == beforeEmpty);
    std::wstring const limitArguments(CMDLN_LENGTH_LIMIT, L'x');
    CHECK(RelaunchElevated(limitArguments.c_str()));
    CHECK(launchedArguments.size() == CMDLN_LENGTH_LIMIT);
    // the inserted INI argument counts against the limit
    Paths.IniFile = L"C:\\Config\\settings.ini";
    int const beforeTooLong = launches;
    CHECK(!RelaunchElevated(limitArguments.c_str()));
    CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeTooLong);
    Paths.IniFile.clear();
    s_bIsProcessElevated = true;
    int const previousLaunches = launches;
    CHECK(!RelaunchElevated(nullptr) && launches == previousLaunches);
    Path_ReleaseCaches();
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    EditFileIOStatus status{};
    CHECK(DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1);
    CHECK(snapshotFlags == (FSF_SaveCopy | FSF_AsIs)); // the snapshot is the document as it is
    // written through the reserving handle, which lets others only read until the child confirms
    CHECK(snapshotTarget == snapshotHandle && snapshotShare == FILE_SHARE_READ && snapshotDisposition == CREATE_NEW);
    CHECK(openSnapshotHandles == 0 && deletesWhileHeld == 0);
    CHECK(snapshotPath == L"C:\\Temp\\NP3A123.txt");
    CHECK(snapshotArgs == L"/QS /UTF-8 /pos 1,2,300,400,96,0 /g 3,5 /tmpfbuf=\"C:\\Temp\\NP3A123.txt\"  \"C:\\Work\\document.txt\"");
    // the child cannot delete the held snapshot: a confirmed load removes it and the guard here
    CHECK(waits == 1 && waitTimeout == RELAUNCH_LOADED_TIMEOUT_MS && deletedFiles == 1 && deletedSnapshots == 1);
    CHECK(snapshotArgs.find(L"/QS ") != std::wstring::npos);
    CHECK(snapshotArgs.find(L"/tmpfbuf=\"C:\\Temp\\NP3A123.txt\"") != std::wstring::npos);
    CHECK(snapshotArgs.find(L"\"C:\\Work\\document.txt\"") != std::wstring::npos);
    snapshotTempSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_PATH_NOT_FOUND);
    snapshotTempSuccess = true;
    snapshotReservationSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_FILE_EXISTS);
    CHECK(deletedFiles == 2 && deletedSnapshots == 1);
    snapshotReservationSuccess = true;
    snapshotSaveSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 2 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_WRITE_FAULT);
    CHECK(deletedFiles == 3 && deletedSnapshots == 2 && openSnapshotHandles == 0);
    snapshotSaveSuccess = true;
    snapshotLaunchSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2 && saveDone == 1 && Globals.dwLastError == ERROR_CANCELLED);
    CHECK(deletedFiles == 4 && deletedSnapshots == 3);
    snapshotLaunchSuccess = true;
    CHECK(!DoElevatedRelaunch(nullptr, true));
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2 && Globals.dwLastError == ERROR_INVALID_PARAMETER);
    Paths.CurrentFile = L"C:\\Work\\document.tmp";
    int const previousReservations = snapshotReservations;
    snapshotSaveSuccess = false;
    int const previousSnapshotDeletes = deletedSnapshots;
    int const previousGuardDeletes = deletedFiles;
    CHECK(!DoElevatedRelaunch(&status, true));
    // a snapshot named like its guard opens the guard GetTempFileNameW created
    CHECK(snapshotReservations == previousReservations + 1 && snapshotDisposition == OPEN_EXISTING);
    CHECK(snapshotPath == L"C:\\Temp\\NP3A123.tmp");
    CHECK(deletedSnapshots == previousSnapshotDeletes && deletedFiles == previousGuardDeletes + 1);
    snapshotSaveSuccess = true;
    CHECK(_RelaunchLoadedEventName(L"C:\\Temp\\NP3A123.txt") == L"Local\\Notepad3_Relaunch_NP3A123.txt");
    // The original path is passed even when its name occurs in the arguments.
    int const beforeSaves = saveDone;
    Paths.CurrentFile = L"C:\\Work\\Temp";
    CHECK(DoElevatedRelaunch(&status, false) && saveDone == beforeSaves + 1);
    CHECK(snapshotArgs.ends_with(L" \"C:\\Work\\Temp\""));
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    // A child that ends without confirming: the document stays unsaved and the files are removed.
    waitResult = WAIT_OBJECT_0 + 1;
    int const beforeExit = deletedFiles;
    CHECK(!DoElevatedRelaunch(&status, true) && Globals.dwLastError == ERROR_PROCESS_ABORTED);
    CHECK(saveDone == beforeSaves + 1 && deletedFiles == beforeExit + 1 && infoBoxes == 0);
    // No confirmation in time: reported with the snapshot path, which stays for the child.
    waitResult = WAIT_TIMEOUT;
    int const beforeTimeoutGuards = deletedFiles;
    int const beforeTimeoutSnapshots = deletedSnapshots;
    CHECK(!DoElevatedRelaunch(&status, true) && Globals.dwLastError == ERROR_TIMEOUT);
    CHECK(saveDone == beforeSaves + 1 && infoBoxes == 1 && infoBoxText == L"C:\\Temp\\NP3A123.txt");
    CHECK(deletedFiles == beforeTimeoutGuards && deletedSnapshots == beforeTimeoutSnapshots && openSnapshotHandles == 0);
    waitResult = WAIT_OBJECT_0;
    std::printf("Elevated relaunch checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
