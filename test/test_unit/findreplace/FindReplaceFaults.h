// Forced include of src\FindReplace.cpp: redirects its text conversion, diagnostic, clipboard and MRU calls to FindReplaceFakes.cpp.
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
