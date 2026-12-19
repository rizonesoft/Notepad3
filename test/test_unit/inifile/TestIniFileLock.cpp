#define NOMINMAX
#include "Config\IniFile.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

// While armed, the redirected calls of IniFile.cpp check their arguments and fail on request.
bool armed;
bool expectWrite;
DWORD openError;
DWORD lockError;
int openCalls;
int lockCalls;
int closeCalls;
bool handleOpen;
OVERLAPPED overlapped{};
HANDLE const file = reinterpret_cast<HANDLE>(1);
WCHAR const iniPath[] = L"C:\\settings with spaces\\Notepad3.ini";

struct Report {
    std::wstring operation;
    std::wstring path;
    std::wstring detail;
    DWORD error = ERROR_SUCCESS;
};
int reports;
Report report;

void Arm(bool write)
{
    armed = true;
    expectWrite = write;
    openError = lockError = ERROR_SUCCESS;
    openCalls = lockCalls = closeCalls = reports = 0;
    handleOpen = false;
    report = {};
}

}

HANDLE WINAPI TestCreateFile(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                             DWORD disposition, DWORD flags, HANDLE templateFile)
{
    if (!armed) { return CreateFileW(path, access, share, security, disposition, flags, templateFile); }
    ++openCalls;
    CHECK_FALSE(handleOpen);
    CHECK(std::wstring(path) == iniPath);
    CHECK(access == (expectWrite ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ));
    CHECK(disposition == (expectWrite ? DWORD{ OPEN_ALWAYS } : DWORD{ OPEN_EXISTING }));
    CHECK(share == (FILE_SHARE_READ | FILE_SHARE_WRITE));
    CHECK(flags == FILE_ATTRIBUTE_NORMAL);
    CHECK(security == nullptr);
    CHECK(templateFile == nullptr);
    if (openError) {
        SetLastError(openError);
        return INVALID_HANDLE_VALUE;
    }
    handleOpen = true;
    return file;
}

BOOL WINAPI TestLockFileEx(HANDLE handle, DWORD flags, DWORD reserved, DWORD low, DWORD high, LPOVERLAPPED ov)
{
    if (!armed) { return LockFileEx(handle, flags, reserved, low, high, ov); }
    ++lockCalls;
    CHECK(handleOpen);
    CHECK(handle == file);
    CHECK(ov == &overlapped);
    CHECK(flags == (expectWrite ? DWORD{ LOCKFILE_EXCLUSIVE_LOCK } : 0UL));
    CHECK(reserved == 0);
    CHECK(low == MAXDWORD);
    CHECK(high == 0);
    if (lockError) {
        SetLastError(lockError);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI TestCloseHandle(HANDLE handle)
{
    if (!armed) { return CloseHandle(handle); }
    ++closeCalls;
    CHECK(handleOpen);
    CHECK(handle == file);
    handleOpen = false;
    SetLastError(ERROR_INVALID_HANDLE);
    return TRUE;
}

// Config.cpp is not linked: the report's parts are the contract of IniFile.cpp.
void ReportIniFileError(LPCWSTR operation, LPCWSTR path, LPCWSTR detail, DWORD error)
{
    REQUIRE(armed);
    CHECK_FALSE(handleOpen);
    ++reports;
    report = { operation, path, detail, error };
}

namespace {

void CheckLock(bool write)
{
    Arm(write);
    auto const acquire = write ? AcquireWriteFileLock : AcquireReadFileLock;
    std::wstring const operation = write ? L"AcquireWriteFileLock" : L"AcquireReadFileLock";
    CHECK(acquire(nullptr, overlapped) == INVALID_HANDLE_VALUE);
    CHECK(acquire(L"", overlapped) == INVALID_HANDLE_VALUE);
    CHECK(openCalls == 0);
    CHECK(reports == 0);

    CHECK(acquire(iniPath, overlapped) == file);
    CHECK(openCalls == 1);
    CHECK(lockCalls == 1);
    CHECK(closeCalls == 0);
    CHECK(reports == 0);
    CHECK(handleOpen);
    TestCloseHandle(file);

    openError = ERROR_ACCESS_DENIED;
    CHECK(acquire(iniPath, overlapped) == INVALID_HANDLE_VALUE);
    CHECK(openCalls == 2);
    CHECK(lockCalls == 1);
    CHECK(reports == 1);
    CHECK(report.operation == operation);
    CHECK(report.path == iniPath);
    CHECK(report.detail == L"INVALID FILE HANDLE!");
    CHECK(report.error == ERROR_ACCESS_DENIED);

    openError = ERROR_SUCCESS;
    lockError = ERROR_LOCK_VIOLATION;
    CHECK(acquire(iniPath, overlapped) == INVALID_HANDLE_VALUE);
    CHECK(openCalls == 3);
    CHECK(lockCalls == 2);
    CHECK(closeCalls == 2);
    // Every failed write is shown, a failed read only once per process.
    CHECK(reports == (write ? 2 : 1));
    if (write) {
        CHECK(report.detail == L"NO EXCLUSIVE LOCK ACQUIRED!");
        CHECK(report.error == ERROR_LOCK_VIOLATION);
    }
}

}

// One test case: IniFile.cpp shows only the first failed read lock of a process.
TEST_CASE("The INI file locks open, lock and report failures, a failed read only once", "[inifile]")
{
    CheckLock(false);
    CheckLock(true);

    // Later read failures go to the debugger output only.
    Arm(false);
    lockError = ERROR_LOCK_VIOLATION;
    CHECK(AcquireReadFileLock(iniPath, overlapped) == INVALID_HANDLE_VALUE);
    CHECK(reports == 0);
    armed = false;
}
