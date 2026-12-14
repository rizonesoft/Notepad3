#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN 1
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN 1
#endif
#include <windows.h>

int WINAPI TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength);
void WINAPI TestOutputDebugStringW(LPCWSTR message);
DWORD TestQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);
int WINAPI TestMessageBoxW(HWND owner, LPCWSTR text, LPCWSTR caption, UINT type);
VOID WINAPI TestRaiseFailFastException(PEXCEPTION_RECORD record, PCONTEXT context, DWORD flags);

#define MultiByteToWideChar TestMultiByteToWideChar
#define OutputDebugStringW TestOutputDebugStringW
#define Path_QueryAttributesPath TestQueryAttributesPath
#define MessageBoxW TestMessageBoxW
#define RaiseFailFastException TestRaiseFailFastException
