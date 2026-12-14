#include <windows.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <tuple>

#pragma comment(lib, "shlwapi.lib")

// Exercise the production Path_CreateDirectoryExPath and its three result-checking callers
// (extracted from the sources) against the real file system. Only PathLib helpers and UI
// hooks are stubbed; fs::create_directories is forwarded to the real function unless a Win32
// status is injected for failures that cannot be reproduced reliably.

#define PTHAPI __stdcall
#define COUNTOF(ar) ARRAYSIZE(ar)
#define MAX_PATH_EXPLICIT MAX_PATH
#define IS_VALID_HANDLE(HNDL) ((HNDL) && ((HNDL) != INVALID_HANDLE_VALUE))

static int g_inject = -1; // >= 0: status of every fs::create_directories call, without touching the file system
static int g_createFileCalls = 0;
static int g_infoBoxCalls = 0;
static DWORD g_openError = 0;
static DWORD g_reportedError = 0;
static WCHAR g_reportedMessage[1024] = {};
static HANDLE g_wrapperFile = INVALID_HANDLE_VALUE;
static DWORD g_wrapperError = ERROR_ACCESS_DENIED;
static std::wstring g_snapshotDir;

// Qualified lookup finds these overloads before the using-directive's.
namespace fs {
using namespace std::filesystem;
static bool create_directories(const path& p, std::error_code& ec)
{
    if (g_inject >= 0) {
        ec.assign(g_inject, std::system_category());
        return g_inject == ERROR_SUCCESS;
    }
    return std::filesystem::create_directories(p, ec);
}
static bool create_directories(const path& p) { return std::filesystem::create_directories(p); }
}

static void Path_AppendText(std::wstring& path, LPCWSTR more) {
    if (!path.empty() && path.back() != L'\\') {
        path += L'\\';
    }
    path += more;
}
static LPCWSTR Path_FindFileNamePath(LPCWSTR path) {
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? separator + 1 : path;
}
static DWORD Path_GetFileAttributesPath(LPCWSTR path) { return GetFileAttributesW(path); }
static DWORD Path_QueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (GetFileAttributesExW(path, GetFileExInfoStandard, data)) { return ERROR_SUCCESS; }
    DWORD const error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) { return error; }
    data->dwFileAttributes = INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}
static bool IsExistingDirectory(DWORD attr) {
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}
// Forces the prefixed temporary copy regardless of the system's long-path opt-in.
static bool g_forceLongPathPrefix = false;
static bool _LongPathPrefix(LPCWSTR path, std::wstring& prefixed, size_t = MAX_PATH_EXPLICIT) {
    if (!g_forceLongPathPrefix) {
        return false;
    }
    prefixed.assign(L"\\\\?\\").append(path);
    return true;
}
static bool StrIsEmptyW(LPCWSTR s) { return !s || !*s; }
static bool _PathIsSeparator(wchar_t ch) { return ch == L'\\' || ch == L'/'; }
#include "PathLibIsRelative.inc"
static void InfoBoxLastError(LPCWSTR message, DWORD error) {
    ++g_infoBoxCalls;
    g_reportedError = error ? error : GetLastError();
    StringCchCopyW(g_reportedMessage, ARRAYSIZE(g_reportedMessage), message);
}
static bool CanAccessPath(LPCWSTR, DWORD) { return true; }
static bool _GetDropSnapshotDir(std::wstring& directory) { directory = g_snapshotDir; return true; }
#include "PathLibCallWithLongPath.inc"
#include "PathLibFilesystemPath.inc"

static HANDLE WINAPI TestWrapperCreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) {
    SetLastError(g_wrapperError);
    return g_wrapperFile;
}
static BOOL WINAPI TestWrapperMoveFileExW(LPCWSTR, LPCWSTR, DWORD) {
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}
#define Path_CreateFilePath TestPathCreateFileWrapper
#define CreateFileW TestWrapperCreateFileW
#include "PathLibCreateFile.inc"
#undef CreateFileW
#undef Path_CreateFilePath

#define Path_MoveFileExPath TestPathMoveFileExWrapper
#define MoveFileExW TestWrapperMoveFileExW
#include "PathLibMoveFile.inc"
#undef MoveFileExW
#undef Path_MoveFileExPath

#include "PathLibCreateDirectory.inc"
#include "ReportIniFileError.inc"
static bool StrIsEmpty(LPCWSTR s) { return !s || !*s; }
static bool IsExistingFile(DWORD attr) {
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring_view Path_DirectoryViewText(LPCWSTR path) {
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? std::wstring_view(path, static_cast<size_t>(separator - path)) : std::wstring_view();
}
static HANDLE Path_CreateFilePath(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                  DWORD creation, DWORD attrs, HANDLE tmpl) {
    ++g_createFileCalls;
    if (g_openError) {
        SetLastError(g_openError);
        return INVALID_HANDLE_VALUE;
    }
    return CreateFileW(path, access, share, sa, creation, attrs, tmpl);
}
static void Path_GetDisplayNamePath(LPWSTR buf, DWORD cch, LPCWSTR path, LPCWSTR, bool) {
    StringCchCopyW(buf, cch, path);
    SetLastError(ERROR_INVALID_PARAMETER);
}
#include "CreateIniFile.inc"
#include "BuildSnapshotPath.inc"

static bool RecreateDirectory(const std::wstring& directory)
{
    bool bDirCreated = false;
#include "RecreateDirectory.inc"
    return bDirCreated;
}

int wmain()
{
    WCHAR tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);
    fs::path const root = fs::path(tmp) / (L"np3-createdir-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    fs::create_directories(root);

    int failures = 0;
    auto check = [&](const char* name, bool ok) {
        if (!ok) {
            std::cerr << "FAIL: " << name << '\n';
            ++failures;
        }
    };

    fs::path const existingDir = root / L"existing";
    fs::path const conflictFile = root / L"conflict";
    fs::create_directories(existingDir);
    { HANDLE h = CreateFileW(conflictFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); CloseHandle(h); }

    HRESULT const hrExists = HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
    HRESULT const hrFileExists = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);

    // ---- Path_CreateDirectoryExPath contract ----
    auto create = [&](const std::wstring& path, int inject = -1) {
        g_inject = inject;
        HRESULT const hr = Path_CreateDirectoryExPath(path.c_str());
        g_inject = -1;
        return hr;
    };
    fs::path const newDir = root / L"new" / L"nested";
    check("created: S_OK", create(newDir.wstring()) == S_OK);
    check("created: directory exists", fs::is_directory(newDir));
    check("trailing separator: S_OK", create((root / L"trailing" / L"dir").wstring() + L"\\") == S_OK);
    check("trailing separator: existing directory", create((root / L"trailing" / L"dir").wstring() + L"\\") == hrExists);
    std::wstring longDir = root.wstring();
    while (longDir.size() < 300) { longDir += L"\\long-component-name"; }
    g_forceLongPathPrefix = true;
    check("long path: S_OK", create(longDir) == S_OK);
    g_forceLongPathPrefix = false;
    DWORD const longAttributes = GetFileAttributesW((L"\\\\?\\" + longDir).c_str());
    check("long path: directory exists", IsExistingDirectory(longAttributes));
    check("existing directory: ERROR_ALREADY_EXISTS", create(existingDir.wstring()) == hrExists);
    check("conflicting file: ERROR_FILE_EXISTS, failure", create(conflictFile.wstring()) == hrFileExists && FAILED(hrFileExists));
    check("path below a file: ERROR_FILE_EXISTS", create((conflictFile / L"sub").wstring()) == hrFileExists);
    check("relative path: failure", create(L"relative\\path") == HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
    check("root-relative path: failure", create(L"\\relative\\path") == HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
    check("drive-relative path: failure", create(L"C:relative\\path") == HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
    check("illegal characters: failure", FAILED(create((root / L"a?b").wstring())));
    check("injected access denied", create(existingDir.wstring(), ERROR_ACCESS_DENIED) == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
    check("injected path not found", create(existingDir.wstring(), ERROR_PATH_NOT_FOUND) == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND));
    check("injected FILE_EXISTS on a directory", create(existingDir.wstring(), ERROR_FILE_EXISTS) == hrExists);
    check("injected FILE_EXISTS on a file", create(conflictFile.wstring(), ERROR_FILE_EXISTS) == hrFileExists);
    check("injected ALREADY_EXISTS on a file", create(conflictFile.wstring(), ERROR_ALREADY_EXISTS) == hrFileExists);

    g_forceLongPathPrefix = true;
    HANDLE const failedFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("Path_CreateFilePath preserves open error across temporary path cleanup",
          failedFile == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED);
    g_wrapperFile = reinterpret_cast<HANDLE>(1);
    g_wrapperError = ERROR_ALREADY_EXISTS;
    HANDLE const existingFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, OPEN_ALWAYS, 0, nullptr);
    check("Path_CreateFilePath preserves existing-file success status",
          existingFile == g_wrapperFile && GetLastError() == ERROR_ALREADY_EXISTS);
    g_wrapperError = ERROR_SUCCESS;
    HANDLE const newFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("Path_CreateFilePath preserves new-file success status",
          newFile == g_wrapperFile && GetLastError() == ERROR_SUCCESS);
    bool const moved = TestPathMoveFileExWrapper(L"C:\\source.ini", L"C:\\test.ini", 0);
    check("Path_MoveFileExPath preserves move error across temporary path cleanup",
          !moved && GetLastError() == ERROR_ACCESS_DENIED);
    g_forceLongPathPrefix = false;

    // ---- caller: _BuildSnapshotPath (Notepad3.cpp) ----
    auto snapshot = [&](const std::wstring& dir, int inject = -1) {
        g_snapshotDir = dir;
        g_inject = inject;
        std::wstring snap;
        bool const ok = _BuildSnapshotPath(L"C:\\x\\orig.txt", 0, snap);
        g_inject = -1;
        return ok && snap.find(L"orig.txt") != std::wstring::npos;
    };
    check("snapshot: new directory accepted", snapshot((root / L"snap-new").wstring()));
    check("snapshot: existing directory accepted", snapshot(existingDir.wstring()));
    check("snapshot: conflicting file rejected", !snapshot(conflictFile.wstring()));
    check("snapshot: path below a file rejected", !snapshot((conflictFile / L"sub").wstring()));
    check("snapshot: access denied rejected", !snapshot((root / L"snap-denied").wstring(), ERROR_ACCESS_DENIED));

    // ---- caller: CreateIniFile (Config.cpp) ----
    auto iniFile = [&](const fs::path& dir, int inject = -1) {
        g_inject = inject;
        g_createFileCalls = 0;
        g_infoBoxCalls = 0;
        std::wstring const ini = (dir / L"Notepad3.ini").wstring();
        DWORD size = 123;
        bool const ok = CreateIniFile(ini.c_str(), &size);
        g_inject = -1;
        return std::make_tuple(ok, size);
    };
    {
        auto [ok, size] = iniFile(root / L"ini-new");
        check("ini: new directory accepted", ok && size == 0 && fs::exists(root / L"ini-new" / L"Notepad3.ini"));
        auto [ok2, size2] = iniFile(existingDir);
        check("ini: existing directory accepted", ok2 && g_createFileCalls == 1);
        auto [ok3, size3] = iniFile(conflictFile);
        check("ini: conflicting file rejected before file creation", !ok3 && size3 == 0 && g_createFileCalls == 0 && g_infoBoxCalls == 0);
        auto [ok4, size4] = iniFile(root / L"ini-denied", ERROR_ACCESS_DENIED);
        check("ini: access denied rejected before file creation", !ok4 && size4 == 0 && g_createFileCalls == 0 && g_infoBoxCalls == 0);
    }

    auto checkOpenFailure = [&](const fs::path& path, bool existing) {
        std::wstring const ini = path.wstring();
        DWORD size = 123;
        g_openError = ERROR_ACCESS_DENIED;
        g_infoBoxCalls = 0;
        g_reportedError = 0;
        bool const ok = CreateIniFile(ini.c_str(), &size);
        g_openError = 0;
        std::wstring const expected = L"CreateIniFile(" + ini + L"): " +
            (existing ? L"FAILED TO READ FILESIZE!" : L"FAILED TO CREATE INITIAL INI FILE!");
        check("ini: failed open preserves outcome and original error",
              ok == existing && size == (existing ? INVALID_FILE_SIZE : 0) &&
              g_infoBoxCalls == 1 && g_reportedError == ERROR_ACCESS_DENIED &&
              expected == g_reportedMessage);
    };
    checkOpenFailure(existingDir / L"missing.ini", false);
    checkOpenFailure(existingDir / L"Notepad3.ini", true);

    // ---- caller: directory recreation (Notepad3.cpp) ----
    auto recreate = [&](const std::wstring& dir, int inject = -1) {
        g_inject = inject;
        bool const ok = RecreateDirectory(dir);
        g_inject = -1;
        return ok;
    };
    check("recreate: new directory accepted", recreate((root / L"re-new").wstring()));
    check("recreate: existing directory accepted", recreate(existingDir.wstring()));
    check("recreate: conflicting file rejected", !recreate(conflictFile.wstring()));
    check("recreate: access denied rejected", !recreate((root / L"re-denied").wstring(), ERROR_ACCESS_DENIED));

    std::error_code ec;
    fs::remove_all(L"\\\\?\\" + root.wstring(), ec);
    if (failures) {
        return 1;
    }
    std::cout << "All create-directory cases passed.\n";
    return 0;
}
