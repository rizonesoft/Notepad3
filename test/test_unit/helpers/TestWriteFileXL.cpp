#include <catch_amalgamated.hpp>
#include "HelpersFakes.h"
#include <string>

namespace {

struct WriteHooks {
    ~WriteHooks()
    {
        writeFileHook = nullptr;
        flushFileBuffersHook = nullptr;
    }
};

}

TEST_CASE("WriteFileXL handles short writes and flush failures", "[helpers][writefilexl]")
{
    WriteHooks hooks;
    const char data[] = "abcdef";
    std::string offered;
    int calls = 0;
    int flushes = 0;
    bool failWrite = false;
    bool failFlush = false;
    writeFileHook = [&](HANDLE, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped) -> BOOL {
        CHECK(overlapped == nullptr);
        offered += std::string(static_cast<const char*>(buffer), size);
        ++calls;
        if (failWrite && calls == 2) {
            *written = 0;
            SetLastError(ERROR_DISK_FULL);
            return FALSE;
        }
        *written = (calls == 1) ? 2 : size;
        return TRUE;
    };
    flushFileBuffersHook = [&](HANDLE) -> BOOL {
        ++flushes;
        if (failFlush) {
            SetLastError(ERROR_WRITE_FAULT);
            return FALSE;
        }
        return TRUE;
    };
    SECTION("A short write is resumed from the correct offset") {}
    SECTION("A later write fails") { failWrite = true; }
    SECTION("The flush fails after all bytes are written") { failFlush = true; }

    size_t written = 0;
    bool const result = WriteFileXL(nullptr, data, sizeof(data) - 1, &written);
    DWORD const error = GetLastError();
    CHECK(result == (!failWrite && !failFlush));
    CHECK(written == (failWrite ? size_t{ 2 } : size_t{ 6 }));
    CHECK(calls == 2);
    CHECK(flushes == 1);
    CHECK(offered == "abcdefcdef");
    if (failFlush) { CHECK(error == ERROR_WRITE_FAULT); }
}

TEST_CASE("WriteFileXL stops when a successful write makes no progress", "[helpers][writefilexl]")
{
    WriteHooks hooks;
    int calls = 0;
    int flushes = 0;
    writeFileHook = [&](HANDLE, LPCVOID, DWORD, LPDWORD written, LPOVERLAPPED) -> BOOL {
        ++calls;
        *written = 0;
        return TRUE;
    };
    flushFileBuffersHook = [&](HANDLE) -> BOOL { ++flushes; return TRUE; };
    size_t written = 1;
    CHECK_FALSE(WriteFileXL(nullptr, "data", 4, &written));
    CHECK(written == 0);
    CHECK(calls == 1);
    CHECK(flushes == 1);
}

TEST_CASE("WriteFileXL loses a write error when an injected successful flush changes it", "[helpers][writefilexl]")
{
    WriteHooks hooks;
    writeFileHook = [](HANDLE, LPCVOID, DWORD, LPDWORD written, LPOVERLAPPED) -> BOOL {
        *written = 0;
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    };
    flushFileBuffersHook = [](HANDLE) -> BOOL {
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    };
    size_t written = 1;
    bool const result = WriteFileXL(nullptr, "data", 4, &written);
    DWORD const error = GetLastError();
    CHECK_FALSE(result);
    CHECK(written == 0);
    CHECK(error == ERROR_SUCCESS);
}

TEST_CASE("WriteFileXLWithResult captures write and flush outcomes independently", "[helpers][writefilexl]")
{
    WriteHooks hooks;
    int calls = 0;
    bool failWrite = false;
    bool failFlush = false;
    bool noProgress = false;
    writeFileHook = [&](HANDLE, LPCVOID, DWORD size, LPDWORD written, LPOVERLAPPED) -> BOOL {
        ++calls;
        if (failWrite && calls == 2) {
            *written = 0;
            SetLastError(ERROR_DISK_FULL);
            return FALSE;
        }
        *written = noProgress ? 0 : (calls == 1 ? 2 : size);
        return TRUE;
    };
    flushFileBuffersHook = [&](HANDLE) -> BOOL {
        if (failFlush) {
            SetLastError(ERROR_WRITE_FAULT);
            return FALSE;
        }
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    };
    SECTION("All bytes written and flushed") {}
    SECTION("Write failure followed by successful flush") { failWrite = true; }
    SECTION("Write and flush both fail") { failWrite = true; failFlush = true; }
    SECTION("Flush fails after all bytes are written") { failFlush = true; }
    SECTION("Successful write makes no progress") { noProgress = true; }

    FileWriteXLResult const result = WriteFileXLWithResult(nullptr, "data", 4);
    CHECK(result.bytesWritten == (noProgress ? size_t{ 0 } : failWrite ? size_t{ 2 } : size_t{ 4 }));
    CHECK(result.writeSucceeded == !failWrite);
    CHECK(result.writeError == static_cast<DWORD>(failWrite ? ERROR_DISK_FULL : ERROR_SUCCESS));
    CHECK(result.flushSucceeded == !failFlush);
    CHECK(result.flushError == static_cast<DWORD>(failFlush ? ERROR_WRITE_FAULT : ERROR_SUCCESS));
    CHECK(result.Succeeded(4) == (!failWrite && !failFlush && !noProgress));
    CHECK(calls == (noProgress ? 1 : 2));
}
