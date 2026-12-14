#include <windows.h>
#include <shlobj.h>

extern DWORD WINAPI TestRunExpandEnvironmentStringsW(LPCWSTR, LPWSTR, DWORD);
extern HRESULT WINAPI TestRunGetKnownFolderPath(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR*);
extern DWORD WINAPI TestRunGetCurrentDirectoryW(DWORD, LPWSTR);
extern DWORD WINAPI TestRunGetModuleFileNameW(HMODULE, LPWSTR, DWORD);

#define ExpandEnvironmentStringsW TestRunExpandEnvironmentStringsW
#define SHGetKnownFolderPath TestRunGetKnownFolderPath
#define GetCurrentDirectoryW TestRunGetCurrentDirectoryW
#define GetModuleFileNameW TestRunGetModuleFileNameW
