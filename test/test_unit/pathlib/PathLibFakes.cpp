#define CINTERFACE
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <cstdlib>
#include <new>

#include "PathLib.h"
#include "PathLibFakes.h"
#include <catch_amalgamated.hpp>

static int envMode;
static int failNewAt;
static int diagnostics;
static int searchMode;
static int finalMode;
static int searchCalls;
static int finalCalls;
static int longPathMode;
static int longPathCalls;
static int expandMode;
static int expandReads;
static int persistenceMode;
static int cacheMode;
static int moduleCalls;
static int currentCalls;
static int shellMode;
static int shellSaves;
static int shellLoads;
static int shellLinkReleases;
static int shellPersistReleases;
static WCHAR shellSavePath[PATHLONG_MAX_CCH];
static WCHAR shellTarget[PATHLONG_MAX_CCH];
static WCHAR shellArguments[PATHLONG_MAX_CCH];
static bool shellSwitchModule;
static int linkInfoMode;
static WCHAR shellResult[PATHLONG_MAX_CCH];
static int shellPathCapacity;
static int attributeMode;
static int basicAttributeMode;
static WCHAR attributePath[PATHLONG_MAX_CCH + 16];
static IShellLinkWVtbl shellLinkVtbl{};
static IPersistFileVtbl shellPersistVtbl{};
static IShellLinkW shellLink{ &shellLinkVtbl };
static IPersistFile shellPersist{ &shellPersistVtbl };
static int browseMode;
static int browseShowCount;
static int browseDialogReleases;
static int browseItemReleases;
static WCHAR browseInitial[PATHLONG_MAX_CCH];
static WCHAR browseResult[PATHLONG_MAX_CCH];
static IFileOpenDialogVtbl browseVtbl{};
static IShellItemVtbl browseItemVtbl{};
static IFileOpenDialog browseDialog{ &browseVtbl };
static IShellItem browseItem{ &browseItemVtbl };

static ULONG STDMETHODCALLTYPE BrowseRelease(IFileOpenDialog*) { ++browseDialogReleases; return 0; }
static ULONG STDMETHODCALLTYPE BrowseItemRelease(IShellItem*) { ++browseItemReleases; return 0; }
static HRESULT STDMETHODCALLTYPE BrowseGetOptions(IFileOpenDialog*, FILEOPENDIALOGOPTIONS* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetOptions(IFileOpenDialog*, FILEOPENDIALOGOPTIONS) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetTitle(IFileOpenDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetFolder(IFileOpenDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseShow(IFileOpenDialog*, HWND) {
    ++browseShowCount;
    return browseMode == 2 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE BrowseGetResult(IFileOpenDialog*, IShellItem** item) {
    if (browseMode == 3) { return E_OUTOFMEMORY; }
    if (browseMode == 6) { *item = nullptr; return S_OK; }
    *item = &browseItem;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE BrowseGetDisplayName(IShellItem*, SIGDN, LPWSTR* output) {
    if (browseMode == 4) { *output = nullptr; return E_FAIL; }
    if (browseMode == 8) { *output = nullptr; return S_OK; }
    size_t const bytes = (wcslen(browseResult) + 1) * sizeof(WCHAR);
    *output = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, browseResult, bytes);
    return S_OK;
}
void TestSetBrowseMode(int mode) {
    browseMode = mode;
    browseShowCount = browseDialogReleases = browseItemReleases = 0;
    browseInitial[0] = L'\0';
    StringCchCopyW(browseResult, ARRAYSIZE(browseResult), L"D:\\selected\\directory-long-enough-to-allocate");
    browseVtbl.Release = BrowseRelease;
    browseVtbl.GetOptions = BrowseGetOptions;
    browseVtbl.SetOptions = BrowseSetOptions;
    browseVtbl.SetTitle = BrowseSetTitle;
    browseVtbl.SetFolder = BrowseSetFolder;
    browseVtbl.Show = BrowseShow;
    browseVtbl.GetResult = BrowseGetResult;
    browseItemVtbl.Release = BrowseItemRelease;
    browseItemVtbl.GetDisplayName = BrowseGetDisplayName;
}
int TestBrowseShows() { return browseShowCount; }
int TestBrowseDialogReleases() { return browseDialogReleases; }
int TestBrowseItemReleases() { return browseItemReleases; }
LPCWSTR TestBrowseInitial() { return browseInitial; }
HRESULT WINAPI TestPathCreateItem(LPCWSTR name, IBindCtx* bind, REFIID iid, void** result) {
    if (!browseMode) { return SHCreateItemFromParsingName(name, bind, iid, result); }
    StringCchCopyW(browseInitial, ARRAYSIZE(browseInitial), name);
    *result = &browseItem;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ShellQuery(IShellLinkW*, REFIID, void** out) {
    if (shellSwitchModule) {
        TestSetCacheMode(2);
        Path_ReleaseCaches();
    }
    *out = &shellPersist;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE ShellLinkRelease(IShellLinkW*) { ++shellLinkReleases; return 0; }
static ULONG STDMETHODCALLTYPE ShellPersistRelease(IPersistFile*) { ++shellPersistReleases; return 0; }
static HRESULT STDMETHODCALLTYPE ShellLoad(IPersistFile*, LPCOLESTR, DWORD) {
    ++shellLoads;
    return shellMode == 2 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE ShellGetPath(IShellLinkW*, LPWSTR out, int size, WIN32_FIND_DATAW*, DWORD) {
    shellPathCapacity = size;
    if (shellMode == 3 || (shellMode == 10 && shellLoads > 1)) { return E_FAIL; }
    if (shellMode == 7) { wmemset(out, L'x', static_cast<size_t>(size)); return S_OK; }
    return StringCchCopyW(out, static_cast<size_t>(size), shellMode == 4 ? L"" : shellResult);
}
static HRESULT STDMETHODCALLTYPE ShellSetPath(IShellLinkW*, LPCWSTR path) {
    if (path) { StringCchCopyW(shellTarget, ARRAYSIZE(shellTarget), path); }
    return shellMode == 5 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE ShellSetArguments(IShellLinkW*, LPCWSTR arguments) {
    if (arguments) { StringCchCopyW(shellArguments, ARRAYSIZE(shellArguments), arguments); }
    return shellMode == 12 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE ShellSetDescription(IShellLinkW*, LPCWSTR) { return shellMode == 13 ? E_FAIL : S_OK; }
static HRESULT STDMETHODCALLTYPE ShellSave(IPersistFile*, LPCOLESTR path, BOOL) {
    ++shellSaves;
    if (path) { StringCchCopyW(shellSavePath, ARRAYSIZE(shellSavePath), path); }
    return shellMode == 6 ? E_FAIL : S_OK;
}
void TestSetShellMode(int mode) {
    shellMode = mode;
    shellSaves = shellLoads = shellLinkReleases = shellPersistReleases = 0;
    shellPathCapacity = 0;
    shellSavePath[0] = shellTarget[0] = shellArguments[0] = L'\0';
    StringCchCopyW(shellResult, ARRAYSIZE(shellResult), L"C:\\target\\file.txt");
    shellLinkVtbl.QueryInterface = ShellQuery;
    shellLinkVtbl.Release = ShellLinkRelease;
    shellLinkVtbl.GetPath = ShellGetPath;
    shellLinkVtbl.SetPath = ShellSetPath;
    shellLinkVtbl.SetArguments = ShellSetArguments;
    shellLinkVtbl.SetDescription = ShellSetDescription;
    shellPersistVtbl.Release = ShellPersistRelease;
    shellPersistVtbl.Load = ShellLoad;
    shellPersistVtbl.Save = ShellSave;
}
int TestShellSaves() { return shellSaves; }
int TestShellLoads() { return shellLoads; }
int TestShellLinkReleases() { return shellLinkReleases; }
int TestShellPersistReleases() { return shellPersistReleases; }
int TestShellPathCapacity() { return shellPathCapacity; }
void TestShellSetResult(LPCWSTR path) { StringCchCopyW(shellResult, ARRAYSIZE(shellResult), path); }
LPCWSTR TestShellSavePath() { return shellSavePath; }
LPCWSTR TestShellTarget() { return shellTarget; }
LPCWSTR TestShellArguments() { return shellArguments; }
void TestShellSwitchModuleOnQuery(bool on) { shellSwitchModule = on; }
void TestSetLinkInfoMode(int mode) { linkInfoMode = mode; }
BOOL WINAPI TestPathGetNewLinkInfoW(LPCWSTR target, LPCWSTR folder, LPWSTR output, BOOL* mustCopy, UINT flags) {
    if (!linkInfoMode) { return SHGetNewLinkInfoW(target, folder, output, mustCopy, flags); }
    if (linkInfoMode == 2) { return FALSE; }
    if (linkInfoMode == 3) { wmemset(output, L'x', MAX_PATH); return TRUE; }
    if (linkInfoMode == 4) {
        wmemset(output, L'x', MAX_PATH - 1);
        output[MAX_PATH - 1] = L'\0';
        return TRUE;
    }
    return SUCCEEDED(StringCchPrintfW(output, MAX_PATH, L"%s\\test.lnk", folder));
}
HRESULT WINAPI TestPathCoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID* out) {
    if (browseMode && IsEqualGUID(clsid, CLSID_FileOpenDialog)) {
        *out = browseMode == 7 ? nullptr : &browseDialog;
        return S_OK;
    }
    if (!shellMode) { return CoCreateInstance(clsid, outer, context, iid, out); }
    *out = &shellLink;
    return S_OK;
}
DWORD WINAPI TestPathGetFileAttributesW(LPCWSTR path) {
    if (basicAttributeMode) {
        attributePath[0] = L'\0';
        if (path) { StringCchCopyW(attributePath, ARRAYSIZE(attributePath), path); }
        return path && basicAttributeMode == 1 ? FILE_ATTRIBUTE_HIDDEN : INVALID_FILE_ATTRIBUTES;
    }
    if (shellMode == 8) { return FILE_ATTRIBUTE_DIRECTORY; }
    if (shellMode == 9) { return FILE_ATTRIBUTE_NORMAL; }
    if (shellMode == 11) { SetLastError(ERROR_ACCESS_DENIED); return INVALID_FILE_ATTRIBUTES; }
    if (shellMode) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_FILE_ATTRIBUTES; }
    return GetFileAttributesW(path);
}
BOOL WINAPI TestPathGetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID data) {
    if (!attributeMode && shellMode) {
        DWORD const attributes = TestPathGetFileAttributesW(path);
        if (attributes == INVALID_FILE_ATTRIBUTES) { return FALSE; }
        *static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(data) = {};
        static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(data)->dwFileAttributes = attributes;
        return TRUE;
    }
    if (!attributeMode) { return GetFileAttributesExW(path, level, data); }
    attributePath[0] = L'\0';
    if (path) { StringCchCopyW(attributePath, ARRAYSIZE(attributePath), path); }
    if (!path || attributeMode == 2) { return FALSE; }
    static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(data)->nFileSizeLow = 17;
    return TRUE;
}
void TestSetAttributeMode(int mode) { attributeMode = mode; }
LPCWSTR TestAttributePath() { return attributePath; }
void TestSetBasicAttributeMode(int mode) { basicAttributeMode = mode; }

void TestSetEnvMode(int mode) { envMode = mode; }
void TestSetSearchMode(int mode) { searchMode = mode; searchCalls = 0; }
void TestSetFinalMode(int mode) { finalMode = mode; finalCalls = 0; }
int TestSearchCalls() { return searchCalls; }
int TestFinalCalls() { return finalCalls; }
void TestSetLongPathMode(int mode) { longPathMode = mode; longPathCalls = 0; }
int TestLongPathCalls() { return longPathCalls; }
void TestSetExpandMode(int mode) { expandMode = mode; expandReads = 0; }
int TestExpandReads() { return expandReads; }
void TestSetPersistenceMode(int mode) { persistenceMode = mode; }
void TestSetCacheMode(int mode) { cacheMode = mode; moduleCalls = currentCalls = 0; }
int TestModuleCalls() { return moduleCalls; }
int TestCurrentCalls() { return currentCalls; }
void TestFailNew(int at) { failNewAt = at; }
bool TestNewFailed() { return !failNewAt; }
int TestDiagnosticCount() { return diagnostics; }
void WINAPI TestPathOutputDebugStringW(LPCWSTR) { ++diagnostics; SetLastError(ERROR_INVALID_FUNCTION); }

DWORD WINAPI TestPathGetModuleFileNameW(HMODULE module, LPWSTR output, DWORD size)
{
    ++moduleCalls;
    if (cacheMode == 3) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (cacheMode == 4) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return size; }
    if (cacheMode == 7) {
        std::wstring const value = L"D:\\" + std::wstring(250, L'a') + L"\\..\\" + std::wstring(250, L'b') + L"\\Notepad3.exe";
        if (FAILED(StringCchCopyW(output, size, value.c_str()))) { return size; }
        return static_cast<DWORD>(value.size());
    }
    if (cacheMode == 1 || cacheMode == 2 || cacheMode == 5 || cacheMode == 6) {
        LPCWSTR const value = cacheMode == 1 ? L"D:\\first\\Notepad3.exe" :
            cacheMode == 2 ? L"E:\\second\\Notepad3.exe" :
            cacheMode == 5 ? L"D:\\Notepad3.exe" : L"\\\\server\\share\\Notepad3.exe";
        if (FAILED(StringCchCopyW(output, size, value))) { return size; }
        return static_cast<DWORD>(wcslen(value));
    }
    if (!persistenceMode) { return GetModuleFileNameW(module, output, size); }
    LPCWSTR const value = L"D:\\app\\Notepad3.exe";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestPathGetCurrentDirectoryW(DWORD size, LPWSTR output)
{
    ++currentCalls;
    if (cacheMode == 3) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (cacheMode == 4) { return size + 1; }
    if (cacheMode == 1 || cacheMode == 2) {
        LPCWSTR const value = cacheMode == 1 ? L"D:\\first\\working" : L"E:\\second\\working";
        if (FAILED(StringCchCopyW(output, size, value))) { return size + 1; }
        return static_cast<DWORD>(wcslen(value));
    }
    return GetCurrentDirectoryW(size, output);
}

HRESULT WINAPI TestPathGetKnownFolderPath(REFKNOWNFOLDERID folder, DWORD flags, HANDLE token, PWSTR* output)
{
    if (!persistenceMode) { return SHGetKnownFolderPath(folder, flags, token, output); }
    *output = nullptr;
    if (persistenceMode == 2) { return E_FAIL; }
    if (persistenceMode == 3) { return E_OUTOFMEMORY; }
    LPCWSTR value = nullptr;
    if (IsEqualGUID(folder, FOLDERID_Documents)) { value = L"D:\\users\\documents"; }
    else if (IsEqualGUID(folder, FOLDERID_Desktop)) { value = L"D:\\users\\desktop"; }
    else if (IsEqualGUID(folder, FOLDERID_Favorites)) { value = L"D:\\users\\favorites"; }
    else if (IsEqualGUID(folder, FOLDERID_ProgramFiles) || IsEqualGUID(folder, FOLDERID_ProgramFilesX86)) { value = L"C:\\Program Files"; }
    if (!value) { return E_FAIL; }
    size_t const bytes = (wcslen(value) + 1) * sizeof(wchar_t);
    *output = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, value, bytes);
    return S_OK;
}

DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR name, LPWSTR output, DWORD size)
{
    LPCWSTR value = nullptr;
    if (wcscmp(name, L"ALLUSERSPROFILE") == 0) { value = L"C:\\fixture"; }
    if (wcscmp(name, L"APPDATA") == 0) { value = L"D:\\fixture"; }
    if (!value) { return 0; }
    DWORD const length = static_cast<DWORD>(wcslen(value));
    if (!output) { return length + 1; }
    if (wcscmp(name, L"ALLUSERSPROFILE") == 0) {
        if (envMode == 1) { return size + 1; }
        if (envMode == 2) { return 0; }
    }
    if (size <= length) { return length + 1; }
    if (FAILED(StringCchCopyW(output, size, value))) { return 0; }
    return length;
}

DWORD WINAPI TestSearchPathW(LPCWSTR path, LPCWSTR file, LPCWSTR extension, DWORD size, LPWSTR output, LPWSTR* part)
{
    ++searchCalls;
    if (!searchMode) { return SearchPathW(path, file, extension, size, output, part); }
    if (searchMode == 2) { return size; }
    if (searchMode == 3) { return 0; }
    LPCWSTR const value = L"C:\\resolved\\needle.txt";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestFinalPathW(HANDLE file, LPWSTR output, DWORD size, DWORD flags)
{
    ++finalCalls;
    if (!finalMode) { return GetFinalPathNameByHandleW(file, output, size, flags); }
    if (finalMode == 2) { return size; }
    if (finalMode == 3) { return 0; }
    LPCWSTR const value = finalMode == 6 ? L"\\\\?\\UNC\\server\\share\\file.txt"
        : finalMode == 7 ? L"\\\\.\\UNC\\server\\share\\file.txt" : L"\\\\?\\C:\\resolved\\final.txt";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestLongPathW(LPCWSTR input, LPWSTR output, DWORD size)
{
    ++longPathCalls;
    if (!longPathMode) { return GetLongPathNameW(input, output, size); }
    if (!output && longPathMode == 2) { SetLastError(ERROR_FILE_NOT_FOUND); return 0; }
    LPCWSTR const value = longPathMode == 8 ? L"\\\\server\\share\\very-long-name.txt"
        : longPathMode == 9 ? L"a:" : L"c:\\fixture folder\\long-file-name.txt";
    DWORD const length = static_cast<DWORD>(wcslen(value));
    if (!output) { return length + 1; }
    if (longPathMode == 3) { output[0] = L'X'; return 0; }
    if (longPathMode == 4) { output[0] = L'X'; return size + 1; }
    if (FAILED(StringCchCopyW(output, size, value))) { return length + 1; }
    if (longPathMode == 7) { output[2] = L'\0'; }
    return length;
}

DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR input, LPWSTR output, DWORD size)
{
    if ((!output && expandMode == 1) || (output && expandMode == 2)) {
        SetLastError(ERROR_ACCESS_DENIED);
        if (output) { ++expandReads; }
        return 0;
    }
    if (output) {
        ++expandReads;
        if (expandMode == 4 || (expandMode == 3 && expandReads == 1)) { return size + 8; }
    }
    return ExpandEnvironmentStringsW(input, output, size);
}

// 0: the system's long-path opt-in, 1: opted in, 2: not opted in.
static int optInMode;
static bool failFullPath;
static BOOLEAN(WINAPI* realRtlAreLongPathsEnabled)(void);
static BOOLEAN WINAPI TestRtlAreLongPathsEnabled()
{
    if (optInMode) { return optInMode == 1; }
    return realRtlAreLongPathsEnabled && realRtlAreLongPathsEnabled();
}
FARPROC WINAPI TestPathGetProcAddress(HMODULE module, LPCSTR name)
{
    FARPROC const proc = GetProcAddress(module, name);
    if (proc && strcmp(name, "RtlAreLongPathsEnabled") == 0) {
        realRtlAreLongPathsEnabled = reinterpret_cast<BOOLEAN(WINAPI*)(void)>(proc);
        return reinterpret_cast<FARPROC>(TestRtlAreLongPathsEnabled);
    }
    return proc;
}
void TestSetOptInMode(int mode) { optInMode = mode; }
void TestFailFullPath(bool fail) { failFullPath = fail; }
DWORD WINAPI TestPathGetFullPathNameW(LPCWSTR path, DWORD size, LPWSTR output, LPWSTR* part)
{
    if (failFullPath) { SetLastError(ERROR_INVALID_NAME); return 0; }
    return GetFullPathNameW(path, size, output, part);
}

void* operator new(size_t size)
{
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

namespace {

class ResetPathLibFakes final : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;
    // Per run of the test case, so that each section starts from the same state.
    void testCasePartialStarting(const Catch::TestCaseInfo&, uint64_t) override
    {
        TestSetEnvMode(0);
        TestSetSearchMode(0);
        TestSetFinalMode(0);
        TestSetLongPathMode(0);
        TestSetExpandMode(0);
        TestSetPersistenceMode(0);
        TestSetCacheMode(0);
        TestFailNew(0);
        TestSetShellMode(0);
        TestShellSwitchModuleOnQuery(false);
        TestSetLinkInfoMode(0);
        TestSetAttributeMode(0);
        TestSetBasicAttributeMode(0);
        TestSetOptInMode(0);
        TestFailFullPath(false);
        TestSetBrowseMode(0);
        Path_ReleaseCaches();
    }
};

}

CATCH_REGISTER_LISTENER(ResetPathLibFakes)
