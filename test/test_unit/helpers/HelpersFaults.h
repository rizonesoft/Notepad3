// Forced include of src\Helpers.cpp: redirects its system and PathLib calls to the fakes in HelpersFakes.cpp.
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
// Declares SHGetPropertyStoreForWindow before the redirect, so the SDK declaration keeps its name.
#include <shellapi.h>
#include <string>

int WINAPI TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength);
void WINAPI TestOutputDebugStringW(LPCWSTR message);
DWORD TestQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);
bool TestGetModuleFilePathText(std::wstring& output);
int WINAPI TestMessageBoxW(HWND owner, LPCWSTR text, LPCWSTR caption, UINT type);
VOID WINAPI TestRaiseFailFastException(PEXCEPTION_RECORD record, PCONTEXT context, DWORD flags);
HRESULT TestGetPropertyStore(HWND hwnd, REFIID riid, void** output);
BOOL WINAPI TestWriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped);
BOOL WINAPI TestFlushFileBuffers(HANDLE file);

#define MultiByteToWideChar TestMultiByteToWideChar
#define OutputDebugStringW TestOutputDebugStringW
#define Path_QueryAttributesPath TestQueryAttributesPath
#define Path_GetModuleFilePathText TestGetModuleFilePathText
#define MessageBoxW TestMessageBoxW
#define RaiseFailFastException TestRaiseFailFastException
#define SHGetPropertyStoreForWindow TestGetPropertyStore
#define WriteFile TestWriteFile
#define FlushFileBuffers TestFlushFileBuffers
