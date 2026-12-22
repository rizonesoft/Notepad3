// Forced include of src\Notepad3.cpp in notepad3_app_tests. Its launches, waits, temp path, command line, loads, saves,
// encryption resets, file jobs, window placement, recent files, directories, top-level windows, message boxes, diagnostics, new windows, Open, Save,
// Run, recent-files and Favorites dialogs, the clipboard, the tray icon, foreground windows and locks, the default
// browser, timers, started threads, the pointer and monitor work areas go to AppFakes.cpp; its file reservations,
// allocations, reallocations, path conversions, URL conversions, environment expansions, module lookups, system
// messages, dropped-file reads, attribute queries, copies, listings, known folders, shortcut resolutions, events,
// directory change notifications, posted messages and screen-to-client conversions can be made to fail there, and
// its WM_COPYDATA messages and finished drops are recorded. Helpers.h's inline
// allocators call HeapAlloc, so they are renamed here: the linker keeps one copy of an inline function, and the other
// translation units' copies must stay the real ones.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "TargetVersion.h"
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <process.h>

LPWSTR WINAPI AppGetCommandLine();
BOOL WINAPI AppShellExecuteEx(SHELLEXECUTEINFOW* info);
DWORD WINAPI AppGetTempPath(DWORD capacity, LPWSTR buffer);
DWORD WINAPI AppWaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL all, DWORD timeout);
LPVOID WINAPI AppHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes);
LPVOID WINAPI AppHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes);
DWORD WINAPI AppFormatMessage(DWORD flags, LPCVOID source, DWORD id, DWORD language, LPWSTR buffer, DWORD size, va_list* args);
int WINAPI AppMessageBox(HWND hwnd, LPCWSTR text, LPCWSTR caption, UINT type);
LRESULT WINAPI AppSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
BOOL WINAPI AppEnumWindows(WNDENUMPROC callback, LPARAM context);
HRESULT WINAPI AppPathCreateFromUrl(LPCWSTR url, LPWSTR path, DWORD* length, DWORD flags);
HRESULT WINAPI AppUrlUnescape(LPWSTR url, LPWSTR output, DWORD* length, DWORD flags);
HRESULT WINAPI AppUrlCreateFromPath(LPCWSTR path, LPWSTR url, DWORD* length, DWORD flags);
HRESULT WINAPI AppAssocQueryString(ASSOCF flags, ASSOCSTR kind, LPCWSTR association, LPCWSTR extra, LPWSTR output, DWORD* length);
BOOL WINAPI AppLockSetForegroundWindow(UINT code);
UINT WINAPI AppDragQueryFile(HDROP drop, UINT index, LPWSTR file, UINT capacity);
void WINAPI AppDragFinish(HDROP drop);
BOOL WINAPI AppSetForegroundWindow(HWND hwnd);
BOOL WINAPI AppShellNotifyIcon(DWORD message, PNOTIFYICONDATAW data);
BOOL WINAPI AppCreateProcess(LPCWSTR application, LPWSTR command, LPSECURITY_ATTRIBUTES process, LPSECURITY_ATTRIBUTES thread,
                             BOOL inherit, DWORD flags, LPVOID environment, LPCWSTR directory, LPSTARTUPINFOW startup,
                             LPPROCESS_INFORMATION info);
uintptr_t __cdecl AppBeginThread(void* security, unsigned stackSize, _beginthreadex_proc_type proc, void* parameter,
                                 unsigned flags, unsigned* id);
HANDLE WINAPI AppCreateEvent(LPSECURITY_ATTRIBUTES attributes, BOOL manualReset, BOOL initialState, LPCWSTR name);
HANDLE WINAPI AppFindFirstChangeNotification(LPCWSTR directory, BOOL subtree, DWORD filter);
BOOL WINAPI AppFindNextChangeNotification(HANDLE notification);
BOOL WINAPI AppFindCloseChangeNotification(HANDLE notification);
UINT_PTR WINAPI AppSetTimer(HWND hwnd, UINT_PTR id, UINT interval, TIMERPROC proc);
BOOL WINAPI AppKillTimer(HWND hwnd, UINT_PTR id);
BOOL WINAPI AppPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
BOOL WINAPI AppGetCursorPos(LPPOINT point);
BOOL WINAPI AppScreenToClient(HWND hwnd, LPPOINT point);
BOOL WINAPI AppGetMonitorInfo(HMONITOR monitor, LPMONITORINFO info);

#define GetCommandLineW AppGetCommandLine
#define ShellExecuteExW AppShellExecuteEx
#define GetTempPathW AppGetTempPath
#define WaitForMultipleObjects AppWaitForMultipleObjects
#define Path_CreateFilePath AppCreateFilePath
#define IsLoadOnlyIniFile AppIsLoadOnlyIniFile
#define CanAccessPathWithPolicy AppCanAccessPathWithPolicy
#define SaveAllSettings AppSaveAllSettings
#define GetMyWindowPlacement AppGetMyWindowPlacement
#define EditSaveFile AppEditSaveFile
#define EditPrepareSave AppEditPrepareSave
#define CommitFile AppCommitFile
#define CanStartFileJob AppCanStartFileJob
#define StartFileJob AppStartFileJob
#define RunFileJob AppRunFileJob
#define WaitForFileJob AppWaitForFileJob
#define IsFileWriteRunning AppIsFileWriteRunning
#define IsWaitingForFileJob AppIsWaitingForFileJob
#define ResetEncryption AppResetEncryption
#define InfoBoxLng AppInfoBoxLng
#define InfoBoxLastError AppInfoBoxLastError
#define CreateThemedDialogParam AppCreateThemedDialogParam
#define AllocMem AppAllocMem
#define ReAllocMem AppReAllocMem
#define ReAllocGrowMem AppReAllocGrowMem
#define HeapAlloc AppHeapAlloc
#define HeapReAlloc AppHeapReAlloc
#define MRU_Count AppMRUCount
#define MRU_Enum AppMRUEnum
#define MRU_Delete AppMRUDelete
#define DiagLog AppDiagLog
#define FormatMessageW AppFormatMessage
#define MessageBoxW AppMessageBox
#define SendMessageW AppSendMessage
#define Path_GetAppDirectoryText AppGetAppDirectory
#define Path_GetCurrentDirectoryText AppGetCurrentDirectory
#define CreateProcessW AppCreateProcess
#define EnumWindows AppEnumWindows
#define PathCreateFromUrlW AppPathCreateFromUrl
#define UrlUnescapeW AppUrlUnescape
#define UrlCreateFromPathW AppUrlCreateFromPath
#define AssocQueryStringW AppAssocQueryString
#define LockSetForegroundWindow AppLockSetForegroundWindow
#define Path_ExpandEnvironment AppExpandEnvironment
#define Path_GetModuleFilePathText AppGetModuleFilePathText
#define DragQueryFileW AppDragQueryFile
#define DragFinish AppDragFinish
#define SetForegroundWindow AppSetForegroundWindow
#define Path_GetKnownFolderText AppGetKnownFolderText
#define Path_QueryAttributesPath AppQueryAttributesPath
#define Path_CopyFilePath AppCopyFilePath
#define Path_ListFilesText AppListFilesText
#define OpenFileDlg AppOpenFileDlg
#define FileOpenDlg AppFileOpenDlg
#define Path_CanonicalizeText AppCanonicalizeText
#define Path_RelativeToAppText AppRelativeToAppText
#define Path_AbsoluteFromAppText AppAbsoluteFromAppText
#define FileMRUDlg AppFileMRUDlg
#define FavoritesDlg AppFavoritesDlg
#define Path_ResolveShortcutText AppResolveShortcutText
#define DialogNewWindow AppDialogNewWindow
#define RunDlg AppRunDlg
#define SaveFileDlg AppSaveFileDlg
#define EditLoadFile AppEditLoadFile
#define SetClipboardText AppSetClipboardText
#define Shell_NotifyIconW AppShellNotifyIcon
#define _beginthreadex AppBeginThread
#undef CreateEvent
#define CreateEvent AppCreateEvent
#define FindFirstChangeNotificationW AppFindFirstChangeNotification
#define FindNextChangeNotification AppFindNextChangeNotification
#define FindCloseChangeNotification AppFindCloseChangeNotification
#define SetTimer AppSetTimer
#define KillTimer AppKillTimer
#undef PostMessage
#define PostMessage AppPostMessage
#define GetCursorPos AppGetCursorPos
#define ScreenToClient AppScreenToClient
#define GetMonitorInfoW AppGetMonitorInfo
