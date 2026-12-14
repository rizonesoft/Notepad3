#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>

extern DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
extern void WINAPI TestPathOutputDebugStringW(LPCWSTR);
extern DWORD WINAPI TestSearchPathW(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPWSTR, LPWSTR*);
extern DWORD WINAPI TestFinalPathW(HANDLE, LPWSTR, DWORD, DWORD);
extern DWORD WINAPI TestLongPathW(LPCWSTR, LPWSTR, DWORD);
extern DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
extern DWORD WINAPI TestPathGetModuleFileNameW(HMODULE, LPWSTR, DWORD);
extern DWORD WINAPI TestPathGetCurrentDirectoryW(DWORD, LPWSTR);
extern HRESULT WINAPI TestPathGetKnownFolderPath(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*);
extern HRESULT WINAPI TestPathCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
extern DWORD WINAPI TestPathGetFileAttributesW(LPCWSTR);
extern BOOL WINAPI TestPathGetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
extern HRESULT WINAPI TestPathCreateItem(LPCWSTR, IBindCtx*, REFIID, void**);
extern FARPROC WINAPI TestPathGetProcAddress(HMODULE, LPCSTR);
extern DWORD WINAPI TestPathGetFullPathNameW(LPCWSTR, DWORD, LPWSTR, LPWSTR*);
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
