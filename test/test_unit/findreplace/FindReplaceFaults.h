// Forced include of src\FindReplace.cpp: redirects its text conversion, diagnostic, clipboard and MRU calls to FindReplaceFakes.cpp,
// its dialog text calls to ones that fail on request, and ShowWindow, which keeps the dialog hidden.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

int WINAPI FindReplaceMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength);
int WINAPI FindReplaceWideCharToMultiByte(UINT codePage, DWORD flags, LPCWCH input, int inputLength,
                                          LPSTR output, int outputLength, LPCCH defaultChar, LPBOOL usedDefault);

#define MultiByteToWideChar FindReplaceMultiByteToWideChar
#define WideCharToMultiByte FindReplaceWideCharToMultiByte
#define DiagLog FindReplaceDiagLog
#define EditGetClipboardW FindReplaceGetClipboardW
#define EditGetClipboardText FindReplaceGetClipboardText
#define MRU_Enum FindReplaceMRUEnum
int WINAPI FindReplaceGetWindowTextLengthW(HWND hwnd);
int WINAPI FindReplaceGetWindowTextW(HWND hwnd, LPWSTR text, int capacity);
BOOL WINAPI FindReplaceSetWindowTextW(HWND hwnd, LPCWSTR text);
BOOL WINAPI FindReplaceShowWindow(HWND hwnd, int show);
#define GetWindowTextLengthW FindReplaceGetWindowTextLengthW
#define GetWindowTextW FindReplaceGetWindowTextW
#define SetWindowTextW FindReplaceSetWindowTextW
#define ShowWindow FindReplaceShowWindow
