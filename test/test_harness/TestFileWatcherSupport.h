#pragma once

#include <windows.h>
#include <assert.h>
#include <atomic>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <wchar.h>

static bool failNothrowNew;
void* operator new(size_t size) {
    if (void* p = malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void* operator new(size_t size, const std::nothrow_t&) noexcept {
    if (failNothrowNew) {
        failNothrowNew = false;
        return nullptr;
    }
    return malloc(size ? size : 1);
}
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

#define IS_VALID_HANDLE(h) ((h) && (h) != INVALID_HANDLE_VALUE)
#define WM_FILECHANGEDNOTIFY (WM_USER + 2)
#define WM_FILEWATCHFAILED (WM_USER + 3)
#define ID_WATCHTIMER 1
#define ID_ATOMICSAVETIMER 2
#define ID_LOGROTATETIMER 3
#define LOG_ROTATE_MAX_RETRIES 20
#define MIN_FC_POLL_INTERVAL 100
#define IDM_VIEW_CHASING_DOCTAIL 4
#define IDS_MUI_FILECHANGENOTIFY2 5
enum class FILE_WATCHING_MODE : int { FWM_INDICATORSILENT = 1, FWM_MSGBOX = 2 };
enum class FILE_WATCHING_METHOD { FWMTH_BOTH = 0, FWMTH_POLL = 1, FWMTH_PUSH = 2 };
enum { FSF_SaveAlways = 1 };

static struct { HWND hwndMain = reinterpret_cast<HWND>(1); } Globals;
static struct {
    LONG64 FileCheckInterval = 500;
    FILE_WATCHING_MODE FileWatchingMode = FILE_WATCHING_MODE::FWM_INDICATORSILENT;
    bool MonitoringLog = false;
    int LogRotateRetryCount = 0;
} FileWatching;
static struct { FILE_WATCHING_METHOD FileWatchingMethod = FILE_WATCHING_METHOD::FWMTH_PUSH; } Settings2;
static struct { std::wstring CurrentFile = L"C:\\directory\\owned"; } Paths;

[[maybe_unused]] static std::wstring_view Path_DirectoryViewText(LPCWSTR path) {
    std::wstring_view const text(path);
    size_t const slash = text.rfind(L'\\');
    return slash == std::wstring_view::npos ? text : text.substr(0, slash);
}
static bool IsExistingFile(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}
static LONG64 GetTicks_ms() { return (LONG64)GetTickCount64(); }
static bool IsAppClosing() { return false; }
static void CALLBACK WatchTimerProc(HWND, UINT, UINT_PTR, DWORD) {}

static DWORD TestQueryAttributes(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA*);
static HANDLE TestFindFirst(LPCWSTR, BOOL, DWORD);
static BOOL TestFindNext(HANDLE);
static BOOL TestPostMessage(HWND, UINT, WPARAM, LPARAM);
static UINT_PTR TestSetTimer(HWND, UINT_PTR, UINT, TIMERPROC);
static BOOL TestKillTimer(HWND, UINT_PTR);
static DWORD TestWaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD);
static uintptr_t TestBeginThread(void*, unsigned, unsigned (__stdcall*)(void*), void*, unsigned, unsigned*);
static HANDLE TestCreateEvent(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR);
static void DiagLog(const wchar_t*, ...);
static void FatalTerminateHandler() noexcept;
static void ResetFileObservationData(bool);
static void InstallFileWatching(bool);
static void PostWMCommand(HWND, int);
static bool IsYesOkay(LONG);
static LONG InfoBoxLng(UINT, LPCWSTR, UINT);
static bool FileSave(int);
static void SetSaveNeeded(bool);

#define Path_QueryAttributesPath TestQueryAttributes
#define _beginthreadex TestBeginThread
#undef CreateEvent
#define CreateEvent TestCreateEvent
#define FindFirstChangeNotificationW TestFindFirst
#define FindNextChangeNotification TestFindNext
#define FindCloseChangeNotification CloseHandle
#define SetTimer TestSetTimer
#define KillTimer TestKillTimer
#define WaitForMultipleObjects TestWaitForMultipleObjects
#undef PostMessage
#define PostMessage TestPostMessage
