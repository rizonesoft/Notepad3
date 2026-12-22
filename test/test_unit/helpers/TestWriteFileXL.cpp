#include <catch_amalgamated.hpp>
#include "DocumentSaveCoordinator.h"
#include "HelpersFakes.h"
#include <atomic>
#include <string>

namespace {

struct WriteHooks {
    ~WriteHooks()
    {
        writeFileHook = nullptr;
        flushFileBuffersHook = nullptr;
    }
};

struct BlockedWriteState {
    HANDLE entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::atomic<DWORD> waitResult{ WAIT_FAILED };
    std::atomic<DWORD> threadId{ 0 };
    bool blockFlush = false;

    ~BlockedWriteState()
    {
        if (entered) { CloseHandle(entered); }
        if (release) { CloseHandle(release); }
    }

    void Block() noexcept
    {
        threadId = GetCurrentThreadId();
        SetEvent(entered);
        waitResult = WaitForSingleObject(release, 10000);
    }
};

struct BlockedWriteWork : DocumentSaveWork {
    void Execute() noexcept override { result = WriteFileXLWithResult(nullptr, "data", 4); }
    FileWriteXLResult result{};
};

struct BlockedWriteCleanup {
    std::shared_ptr<BlockedWriteState> state;
    HANDLE thread = nullptr;

    ~BlockedWriteCleanup()
    {
        if (state->release) { SetEvent(state->release); }
        if (thread) {
            WaitForSingleObject(thread, 15000);
            CloseHandle(thread);
        }
    }

    bool Track(DocumentSaveCoordinator const& coordinator) noexcept
    {
        if (DuplicateHandle(GetCurrentProcess(), coordinator.CompletionHandle(), GetCurrentProcess(), &thread,
                            0, FALSE, DUPLICATE_SAME_ACCESS)) {
            return true;
        }
        SetEvent(state->release);
        WaitForSingleObject(coordinator.CompletionHandle(), 15000);
        return false;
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

TEST_CASE("A coordinator retains its write slot while the byte writer is blocked", "[helpers][writefilexl][documentsave]")
{
    WriteHooks hooks;
    auto const state = std::make_shared<BlockedWriteState>();
    BlockedWriteCleanup cleanup{ state };
    REQUIRE((state->entered && state->release));
    SECTION("WriteFile fails after being released") {}
    SECTION("FlushFileBuffers fails after being released") { state->blockFlush = true; }
    writeFileHook = [state](HANDLE, LPCVOID, DWORD size, LPDWORD written, LPOVERLAPPED) -> BOOL {
        if (!state->blockFlush) {
            state->Block();
            *written = 0;
            SetLastError(ERROR_DISK_FULL);
            return FALSE;
        }
        *written = size;
        return TRUE;
    };
    flushFileBuffersHook = [state](HANDLE) -> BOOL {
        if (state->blockFlush) {
            state->Block();
            SetLastError(ERROR_WRITE_FAULT);
            return FALSE;
        }
        SetLastError(ERROR_SUCCESS);
        return TRUE;
    };

    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    DocumentSaveCoordinator first(gate);
    DocumentSaveCoordinator second(gate);
    auto const factory = [](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockedWriteWork);
    };
    REQUIRE(first.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(first.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(cleanup.Track(first));
    REQUIRE(WaitForSingleObject(state->entered, 5000) == WAIT_OBJECT_0);
    CHECK(state->threadId != GetCurrentThreadId());
    CHECK(first.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    REQUIRE(second.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
    CHECK(second.StartNext(factory).status == DocumentSaveStart::Busy);
    DocumentSaveCompletion completion;
    CHECK(first.Collect(completion) == DocumentSaveCollect::Pending);

    REQUIRE(SetEvent(state->release));
    REQUIRE(WaitForSingleObject(cleanup.thread, 5000) == WAIT_OBJECT_0);
    CHECK(state->waitResult == WAIT_OBJECT_0);
    CHECK(second.StartNext(factory).status == DocumentSaveStart::Busy);
    REQUIRE(first.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& result = static_cast<BlockedWriteWork const&>(*completion.work).result;
    CHECK_FALSE(result.Succeeded(4));
    CHECK(result.bytesWritten == (state->blockFlush ? size_t{ 4 } : size_t{ 0 }));
    CHECK(result.writeError == static_cast<DWORD>(state->blockFlush ? ERROR_SUCCESS : ERROR_DISK_FULL));
    CHECK(result.flushError == static_cast<DWORD>(state->blockFlush ? ERROR_WRITE_FAULT : ERROR_SUCCESS));
    CHECK(second.StartNext(factory).status == DocumentSaveStart::Busy);
    REQUIRE(first.Acknowledge(completion.ticket, result.Succeeded(4)));
    CHECK(first.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
    CloseHandle(cleanup.thread);
    cleanup.thread = nullptr;
    REQUIRE(second.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(cleanup.Track(second));
    REQUIRE(WaitForSingleObject(cleanup.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(second.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(second.Acknowledge(completion.ticket, false));
}
