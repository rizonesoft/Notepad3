// Forced include of src\Config\IniFile.cpp: redirects its file and lock calls to TestIniFileLock.cpp.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

HANDLE WINAPI TestCreateFile(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                             DWORD disposition, DWORD flags, HANDLE templateFile);
BOOL WINAPI TestLockFileEx(HANDLE handle, DWORD flags, DWORD reserved, DWORD low, DWORD high, LPOVERLAPPED overlapped);
BOOL WINAPI TestCloseHandle(HANDLE handle);

#undef CreateFile
#define CreateFile TestCreateFile
#define LockFileEx TestLockFileEx
#define CloseHandle TestCloseHandle
