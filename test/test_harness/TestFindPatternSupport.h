#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "TestFindReplaceSupport.h"
#include "FindReplace.h"
#include "../../language/common_res.h"

static bool failPatternHeap;
static LPVOID TestPatternAllocMem(size_t bytes, DWORD flags) {
    if (failPatternHeap) { failPatternHeap = false; return NULL; }
    return AllocMem(bytes, flags);
}
#define AllocMem TestPatternAllocMem

#ifndef TEST_FIND_PREPARE
static int failReplacementConversionAt;
static int TestReplacementWideCharToMultiByte(UINT codePage, DWORD flags, LPCWCH input, int inputLength,
                                              LPSTR output, int outputLength, LPCCH defaultChar, LPBOOL usedDefault) {
    if (failReplacementConversionAt && --failReplacementConversionAt == 0) { return 0; }
    return WideCharToMultiByte(codePage, flags, input, inputLength, output, outputLength, defaultChar, usedDefault);
}
static int TestPatternChangeHistory() { return 0; }
#define SciCall_GetChangeHistory TestPatternChangeHistory
static char* EditGetClipboardText(HWND, bool, int*, int*) {
    char* value = static_cast<char*>(AllocMem(10, HEAP_ZERO_MEMORY));
    if (value) { std::memcpy(value, "clipboard", 10); }
    return value;
}
#endif

GLOBALS_T Globals;
SETTINGS_T Settings;
PATHS_T Paths;
HANDLE g_hndlScintilla;

DWORD InfoBoxLastError(LPCWSTR, DWORD) { std::abort(); }
DWORD GetWindowsBuildNumber(LPDWORD, LPDWORD) { std::abort(); }
extern "C" LRESULT WINAPI Scintilla_DirectFunction(HANDLE, UINT, WPARAM, LPARAM) { std::abort(); }

static int diagnostics;
void TestPatternDiagLog(const wchar_t*, ...) { ++diagnostics; }
#define DiagLog TestPatternDiagLog

static int failConversionAt;
int TestPatternMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength) {
    if (failConversionAt && --failConversionAt == 0) { return 0; }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}
#define MultiByteToWideChar TestPatternMultiByteToWideChar

static LPCSTR selectionText = "";
static EDITFINDREPLACE selectionData = INIT_EFR_DATA;
static int prepared;
#define SciCall_IsSelectionEmpty TestPatternSelectionEmpty
#define SciCall_GetCurrentPos TestPatternCurrentPos
bool SciCall_IsSelectionEmpty() { return false; }
DocPos SciCall_GetCurrentPos() { return 0; }
size_t SciCall_GetSelText(const char* text) {
    size_t const len = std::strlen(selectionText);
    if (text) { std::memcpy(const_cast<char*>(text), selectionText, len + 1); }
    return len;
}
void EditSelectWordAtPos(DocPos, bool) { std::abort(); }
#ifndef TEST_FIND_PREPARE
LPEDITFINDREPLACE FindReplacePrepare() { ++prepared; return &selectionData; }
void ReleaseEFR(LPEDITFINDREPLACE) {}
#else
int g_flagMatchText;
#endif

static LPCWSTR clipboardText = L"";
static LPCWSTR mruText = L"";
static size_t clipboardCapacity;
static int clipboardReads;
static int mruReads;
void EditGetClipboardW(LPWSTR output, size_t capacity) {
    ++clipboardReads;
    clipboardCapacity = capacity;
    StringCchCopyW(output, capacity, clipboardText);
}
std::wstring MRU_Enum(LPMRULIST, int) {
    ++mruReads;
    return mruText;
}

static LPCWSTR dialogFind = L"";
static LPCWSTR dialogReplace = L"";
static bool dialogHasReplace;
static bool dialogMatchCase;
static bool dialogAllChecked;
static int dialogFailRead;
static bool dialogMissingFind;
static bool dialogShortRead;
static int dialogGrowingControl;
static int dialogLengthCalls;
static bool dialogSetTextFailure;
static wchar_t dialogSetText[8192];
static HWND TestSyncGetDlgItem(HWND, int id) {
    if (id == IDC_FINDTEXT && dialogMissingFind) { return NULL; }
    if (id == IDC_REPLACE && !dialogHasReplace) { return NULL; }
    if (id == IDC_REPLACETEXT && !dialogHasReplace) { return NULL; }
    return reinterpret_cast<HWND>(static_cast<INT_PTR>(id));
}
static bool TestSyncIsButtonChecked(HWND, int id) {
    return (id == IDC_FINDCASE && dialogMatchCase) || (id == IDC_ALL_OCCURRENCES && dialogAllChecked);
}
static bool TestSyncIsDialogControlEnabled(HWND, int) { return true; }
static BOOL TestSyncCheckDlgButton(HWND, int, UINT) { return TRUE; }
static LPCWSTR TestSyncText(HWND control) {
    return reinterpret_cast<INT_PTR>(control) == IDC_FINDTEXT ? dialogFind : dialogReplace;
}
static int TestSyncGetWindowTextLength(HWND control) {
    if (dialogGrowingControl == reinterpret_cast<INT_PTR>(control) && ++dialogLengthCalls > 1) {
        return static_cast<int>(wcslen(TestSyncText(control)) + 1);
    }
    return static_cast<int>(wcslen(TestSyncText(control)));
}
static int TestSyncGetWindowText(HWND control, LPWSTR output, int capacity) {
    if (dialogFailRead == reinterpret_cast<INT_PTR>(control)) {
        SetLastError(ERROR_INVALID_WINDOW_HANDLE);
        return 0;
    }
    if (dialogShortRead) {
        output[0] = L'\0';
        return 0;
    }
    StringCchCopyW(output, capacity, TestSyncText(control));
    return static_cast<int>(wcslen(output));
}
static BOOL TestSyncSetWindowText(HWND, LPCWSTR text) {
    if (dialogSetTextFailure) { return FALSE; }
    StringCchCopyW(dialogSetText, COUNTOF(dialogSetText), text);
    dialogFind = dialogSetText;
    return TRUE;
}
#define GetDlgItem TestSyncGetDlgItem
#define IsButtonChecked TestSyncIsButtonChecked
#define IsDialogControlEnabled TestSyncIsDialogControlEnabled
#define CheckDlgButton TestSyncCheckDlgButton
#define GetWindowTextLengthW TestSyncGetWindowTextLength
#define GetWindowTextW TestSyncGetWindowText
#define SetWindowTextW TestSyncSetWindowText
static BOOL TestSyncIsWindow(HWND hwnd) { return hwnd != NULL; }
#define IsWindow TestSyncIsWindow
#ifdef TEST_FIND_PREPARE
static void _PersistFindReplaceData(LPEDITFINDREPLACE working);
static LPEDITFINDREPLACE testWorkingForDestroy;
static int dialogSwitchCommands;
static int dialogDestroyCalls;
static int dialogCreateCalls;
static int dialogSavedPatterns;
static int dialogTextUpdates;
static int dialogMarkRequests;
static int dialogMarkerClears;
static int dialogVisibilityChanges;
static bool dialogMenuEnabled = true;
static int failWideConversionAt;
FOCUSEDVIEW_T FocusedView;
static bool _SetSearchFlags(HWND, LPEDITFINDREPLACE);
static void TestSyncMRUAdd(LPMRULIST, LPCWSTR, int, int, int, LPCWSTR) { ++dialogSavedPatterns; }
static void TestSyncComboBoxSetText(HWND hwnd, int, LPCWSTR text) {
    ++dialogTextUpdates;
    dialogFind = text;
    _SetSearchFlags(hwnd, testWorkingForDestroy);
}
static HWND TestSyncGetForegroundWindow() { return NULL; }
static BOOL TestSyncDestroyWindow(HWND) {
    ++dialogDestroyCalls;
    _PersistFindReplaceData(testWorkingForDestroy);
    Globals.hwndDlgFindReplace = NULL;
    return TRUE;
}
static void TestSyncSendWMCommand(HWND, int) { ++dialogSwitchCommands; }
static BOOL TestSyncSetForegroundWindow(HWND) { return TRUE; }
static BOOL TestSyncPostMessage(HWND, UINT, WPARAM, LPARAM) { return TRUE; }
static void EditFindReplaceDlg(bool, const FindReplaceDlgRestore*) { ++dialogCreateCalls; }
static void TestSyncEnableControl(HWND, int, bool) { ++dialogVisibilityChanges; }
static void TestSyncClearMarkers(HWND) { ++dialogMarkerClears; }
static void TestSyncToggleView(HWND) { ++dialogVisibilityChanges; }
static BOOL TestSyncInvalidateRect(HWND, const RECT*, BOOL) { return TRUE; }
static UINT TestSyncGetMenuState(HMENU, UINT, UINT) { return 0; }
static bool TestSyncIsCmdEnabled(HWND, UINT) { return dialogMenuEnabled; }
static int TestSyncWideCharToMultiByte(UINT codePage, DWORD flags, LPCWCH input, int inputLength,
                                       LPSTR output, int outputLength, LPCCH defaultChar, LPBOOL usedDefault) {
    if (failWideConversionAt && --failWideConversionAt == 0) { return 0; }
    return WideCharToMultiByte(codePage, flags, input, inputLength, output, outputLength, defaultChar, usedDefault);
}
static void _DelayMarkAll(int) { ++dialogMarkRequests; }
#define _MQ_STD 1
#define DialogEnableControl TestSyncEnableControl
#define EditClearAllOccurrenceMarkers TestSyncClearMarkers
#define EditToggleView TestSyncToggleView
#define InvalidateRect TestSyncInvalidateRect
#define GetMenuState TestSyncGetMenuState
#define IsCmdEnabled TestSyncIsCmdEnabled
#define WideCharToMultiByte TestSyncWideCharToMultiByte
#undef SendWMCommand
#undef PostMessage
#define GetForegroundWindow TestSyncGetForegroundWindow
#define DestroyWindow TestSyncDestroyWindow
#define SendWMCommand TestSyncSendWMCommand
#define SetForegroundWindow TestSyncSetForegroundWindow
#define PostMessage TestSyncPostMessage
#define MRU_Add TestSyncMRUAdd
#define ComboBox_SetTextW TestSyncComboBoxSetText
#endif
