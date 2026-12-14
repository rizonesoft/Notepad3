#include <sdkddkver.h>
#if !defined(WINVER)
#define WINVER _WIN32_WINNT_WIN10
#endif
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#if !defined(NTDDI_VERSION)
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif
#if !defined(NOMINMAX)
#define NOMINMAX 1
#endif
#include <windows.h>
#include <shlobj.h>

// The application and the known folders come from the test, so the results do not depend on the machine.
DWORD WINAPI TestMpGetModuleFileNameW(HMODULE module, LPWSTR buffer, DWORD cch);
HRESULT WINAPI TestMpGetKnownFolderPath(REFKNOWNFOLDERID id, DWORD flags, HANDLE token, PWSTR* path);

#define GetModuleFileNameW TestMpGetModuleFileNameW
#define SHGetKnownFolderPath TestMpGetKnownFolderPath
