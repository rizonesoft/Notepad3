// Forced into PathLib.cpp: its Win32 and shell calls go to the fakes, which pass through while their mode is 0.
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>

DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
void WINAPI TestPathOutputDebugStringW(LPCWSTR);
DWORD WINAPI TestSearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR*);
DWORD WINAPI TestFinalPathW(HANDLE, LPWSTR, DWORD, DWORD);
DWORD WINAPI TestLongPathW(LPCWSTR, LPWSTR, DWORD);
DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
DWORD WINAPI TestPathGetModuleFileNameW(HMODULE, LPWSTR, DWORD);
DWORD WINAPI TestPathGetCurrentDirectoryW(DWORD, LPWSTR);
HRESULT WINAPI TestPathGetKnownFolderPath(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*);
HRESULT WINAPI TestPathCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
DWORD WINAPI TestPathGetFileAttributesW(LPCWSTR);
BOOL WINAPI TestPathGetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
HRESULT WINAPI TestPathCreateItem(LPCWSTR, IBindCtx*, REFIID, void**);
FARPROC WINAPI TestPathGetProcAddress(HMODULE, LPCSTR);
DWORD WINAPI TestPathGetFullPathNameW(LPCWSTR, DWORD, LPWSTR, LPWSTR*);
BOOL WINAPI TestPathGetNewLinkInfoW(LPCWSTR, LPCWSTR, LPWSTR, BOOL*, UINT);
#define GetEnvironmentVariableW TestPathGetEnvironmentVariableW
#define OutputDebugStringW TestPathOutputDebugStringW
#define SearchPathW TestSearchPathW
#define GetFinalPathNameByHandleW TestFinalPathW
#define GetLongPathNameW TestLongPathW
#define ExpandEnvironmentStringsW TestExpandEnvironmentStringsW
#define GetModuleFileNameW TestPathGetModuleFileNameW
#define GetCurrentDirectoryW TestPathGetCurrentDirectoryW
#define SHGetKnownFolderPath TestPathGetKnownFolderPath
#define CoCreateInstance TestPathCoCreateInstance
#define GetFileAttributesW TestPathGetFileAttributesW
#define GetFileAttributesExW TestPathGetFileAttributesExW
#define SHCreateItemFromParsingName TestPathCreateItem
#define GetProcAddress TestPathGetProcAddress
#define GetFullPathNameW TestPathGetFullPathNameW
#define SHGetNewLinkInfoW TestPathGetNewLinkInfoW
