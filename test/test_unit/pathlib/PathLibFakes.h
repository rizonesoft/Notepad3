#pragma once
// The fakes behind PathLibFaults.h. Each mode is 0, passing through to Win32, and the caches empty before each test case.
#include <windows.h>

// GetEnvironmentVariableW knows ALLUSERSPROFILE (C:\fixture) and APPDATA (D:\fixture) only.
// Mode 1: ALLUSERSPROFILE outgrows the buffer, 2: its read fails.
void TestSetEnvMode(int mode);
// SearchPathW, 1: C:\resolved\needle.txt, 2: outgrows the buffer, 3: not found.
void TestSetSearchMode(int mode);
int TestSearchCalls();
// GetFinalPathNameByHandleW, 1: \\?\C:\resolved\final.txt, 2: outgrows the buffer, 3: fails,
// 6: \\?\UNC\server\share\file.txt, 7: \\.\UNC\server\share\file.txt.
void TestSetFinalMode(int mode);
int TestFinalCalls();
// GetLongPathNameW, 1: c:\fixture folder\long-file-name.txt, 2: its size query fails, 3: the read fails,
// 4: the read outgrows the buffer, 7: the read is cut short, 8: \\server\share\very-long-name.txt, 9: a:.
void TestSetLongPathMode(int mode);
int TestLongPathCalls();
// ExpandEnvironmentStringsW, 1: the size query fails, 2: the read fails, 3: the first read outgrows the buffer,
// 4: every read does.
void TestSetExpandMode(int mode);
int TestExpandReads();
// SHGetKnownFolderPath and, without a cache mode, GetModuleFileNameW, 1: D:\users\documents, desktop and favorites,
// C:\Program Files, module D:\app\Notepad3.exe; 2: the folders fail, 3: they run out of memory.
void TestSetPersistenceMode(int mode);
// GetModuleFileNameW and GetCurrentDirectoryW, 1: D:\first\Notepad3.exe and D:\first\working,
// 2: E:\second\..., 3: both fail, 4: both outgrow the buffer, 5: D:\Notepad3.exe, 6: \\server\share\Notepad3.exe,
// 7: a module path of over 500 characters with a .. component.
void TestSetCacheMode(int mode);
int TestModuleCalls();
int TestCurrentCalls();
// The at-th allocation from now throws std::bad_alloc; TestNewFailed tells whether it did.
void TestFailNew(int at);
bool TestNewFailed();
// OutputDebugStringW calls, that is DiagLog lines.
int TestDiagnosticCount();

// CoCreateInstance hands out a fake IShellLinkW with C:\target\file.txt as its target. 2: Load fails, 3: GetPath fails,
// 4: the target is empty, 5: SetPath fails, 6: Save fails, 7: GetPath fills its buffer, 8: every path is a directory,
// 9: every path is a file, 10: GetPath fails after the first load, 11: the existence query fails,
// 12: SetArguments fails, 13: SetDescription fails. Any shell mode makes other paths missing.
void TestSetShellMode(int mode);
int TestShellSaves();
int TestShellLoads();
int TestShellLinkReleases();
int TestShellPersistReleases();
int TestShellPathCapacity();
void TestShellSetResult(LPCWSTR path);
LPCWSTR TestShellSavePath();
LPCWSTR TestShellTarget();
LPCWSTR TestShellArguments();
// QueryInterface switches the module to cache mode 2, releasing the caches.
void TestShellSwitchModuleOnQuery(bool on);
// SHGetNewLinkInfoW, 1: <folder>\test.lnk, 2: fails, 3: leaves its buffer unterminated, 4: MAX_PATH - 1 characters.
void TestSetLinkInfoMode(int mode);

// GetFileAttributesExW, 1: a 17-byte file, 2: fails; both record the path.
void TestSetAttributeMode(int mode);
LPCWSTR TestAttributePath();
// GetFileAttributesW, 1: hidden, 2: missing; both record the path.
void TestSetBasicAttributeMode(int mode);
// RtlAreLongPathsEnabled, 0: the system's, 1: opted in, 2: not opted in.
void TestSetOptInMode(int mode);
// GetFullPathNameW fails.
void TestFailFullPath(bool fail);

// The folder browser, 1: selects D:\selected\directory-long-enough-to-allocate, 2: is cancelled, 3: has no result,
// 4: has no display name, 6: a null result, 7: no dialog, 8: a null display name.
void TestSetBrowseMode(int mode);
int TestBrowseShows();
int TestBrowseDialogReleases();
int TestBrowseItemReleases();
LPCWSTR TestBrowseInitial();
