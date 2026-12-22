#include <catch_amalgamated.hpp>
#include "AppFakes.h"
#include "DocumentSaveCoordinator.h"
#include "Helpers.h"
#include "PathLib.h"
#include <atomic>
#include <fstream>
#include <iterator>
#include <memory>

namespace {

struct WorkState {
    HANDLE entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::atomic<int> active{ 0 };
    std::atomic<int> executions{ 0 };
    std::atomic<int> destructions{ 0 };
    std::atomic<DWORD> threadId{ 0 };
    std::atomic<DWORD> waitResult{ WAIT_FAILED };

    ~WorkState()
    {
        if (entered) { CloseHandle(entered); }
        if (release) { CloseHandle(release); }
    }
};

struct BlockingWork : DocumentSaveWork {
    explicit BlockingWork(std::shared_ptr<WorkState> state) : state(std::move(state)) {}
    ~BlockingWork() override { ++state->destructions; }

    void Execute() noexcept override
    {
        ++state->active;
        ++state->executions;
        state->threadId = GetCurrentThreadId();
        SetEvent(state->entered);
        state->waitResult = WaitForSingleObject(state->release, 10000);
        --state->active;
        result = 42;
    }

    std::shared_ptr<WorkState> state;
    int result = 0;
};

struct ReadyBeforeExitWork : DocumentSaveWork {
    explicit ReadyBeforeExitWork(std::shared_ptr<WorkState> state) : state(std::move(state)) {}

    void Execute() noexcept override
    {
        result = 42;
        SetEvent(state->entered);
        state->waitResult = WaitForSingleObject(state->release, 10000);
    }

    std::shared_ptr<WorkState> state;
    int result = 0;
};

struct FileWriteResult {
    DWORD error = ERROR_IO_PENDING;
    size_t written = 0;
};

FileWriteResult BlockingFileWrite(WorkState& state, LPCWSTR path, std::string const& bytes, DWORD injectedError) noexcept
{
    ++state.active;
    ++state.executions;
    state.threadId = GetCurrentThreadId();
    SetEvent(state.entered);
    state.waitResult = WaitForSingleObject(state.release, 10000);
    FileWriteResult result;
    if (state.waitResult != WAIT_OBJECT_0) {
        result.error = ERROR_TIMEOUT;
    } else if (injectedError) {
        result.error = injectedError;
    } else {
        HANDLE const file = Path_CreateFilePath(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            result.error = GetLastError();
        } else {
            FileWriteXLResult const written = WriteFileXLWithResult(file, bytes.data(), bytes.size());
            result.written = written.bytesWritten;
            if (!written.Succeeded(bytes.size())) {
                result.error = written.writeError ? written.writeError :
                               written.flushError ? written.flushError : ERROR_WRITE_FAULT;
            } else {
                result.error = ERROR_SUCCESS;
            }
            CloseHandle(file);
        }
    }
    --state.active;
    return result;
}

struct FileWriteWork : DocumentSaveWork {
    using Write = FileWriteResult (*)(WorkState&, LPCWSTR, std::string const&, DWORD) noexcept;
    FileWriteWork(std::shared_ptr<WorkState> state, std::wstring path, std::string bytes, DWORD error, Write write)
        : state(std::move(state)), path(std::move(path)), bytes(std::move(bytes)), injectedError(error), write(write) {}

    void Execute() noexcept override { result = write(*state, path.c_str(), bytes, injectedError); }

    std::shared_ptr<WorkState> state;
    std::wstring path;
    std::string bytes;
    DWORD injectedError;
    Write write;
    FileWriteResult result;
};

std::string ReadFileContents(std::filesystem::path const& path)
{
    std::ifstream stream(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

struct WorkFixture {
    std::shared_ptr<WorkState> state = std::make_shared<WorkState>();
    HANDLE thread = nullptr;

    ~WorkFixture()
    {
        if (state->release) { SetEvent(state->release); }
        if (thread) {
            WaitForSingleObject(thread, 10000);
            CloseHandle(thread);
        }
    }

    template <typename Worker>
    bool Track(Worker const& worker)
    {
        if (DuplicateHandle(GetCurrentProcess(), worker.CompletionHandle(), GetCurrentProcess(), &thread,
                            0, FALSE, DUPLICATE_SAME_ACCESS)) {
            return true;
        }
        SetEvent(state->release);
        WaitForSingleObject(worker.CompletionHandle(), 10000);
        return false;
    }
};

uintptr_t FailThreadStart(DocumentSaveWorker::ThreadEntry, void*) noexcept
{
    errno = EAGAIN;
    return 0;
}

DWORD FailGateWait(HANDLE) noexcept
{
    SetLastError(ERROR_INVALID_HANDLE);
    return WAIT_FAILED;
}

}

TEST_CASE("A blocked save worker retains its slot and returns its owned result", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveWorker worker;
    std::unique_ptr<DocumentSaveWork> first = std::make_unique<BlockingWork>(fixture.state);
    REQUIRE(worker.Start(first).status == DocumentSaveWorkerStart::Started);
    REQUIRE_FALSE(first);
    REQUIRE(fixture.Track(worker));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);

    std::unique_ptr<DocumentSaveWork> second = std::make_unique<BlockingWork>(fixture.state);
    std::unique_ptr<DocumentSaveWork> completed;
    CHECK(worker.TakeCompleted(completed) == DocumentSaveWorkerTake::Pending);
    CHECK(worker.Start(second).status == DocumentSaveWorkerStart::Busy);
    CHECK(second);
    CHECK(fixture.state->active == 1);
    CHECK(fixture.state->executions == 1);
    CHECK(fixture.state->threadId != GetCurrentThreadId());

    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(worker.TakeCompleted(completed) == DocumentSaveWorkerTake::Completed);
    REQUIRE(completed);
    CHECK(static_cast<BlockingWork*>(completed.get())->result == 42);
    CHECK(fixture.state->waitResult == WAIT_OBJECT_0);
    CHECK(fixture.state->active == 0);
    CHECK(worker.TakeCompleted(completed) == DocumentSaveWorkerTake::Empty);
    CloseHandle(fixture.thread);
    fixture.thread = nullptr;
    REQUIRE(worker.Start(second).status == DocumentSaveWorkerStart::Started);
    REQUIRE(fixture.Track(worker));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(worker.TakeCompleted(completed) == DocumentSaveWorkerTake::Completed);
    CHECK(fixture.state->executions == 2);
}

TEST_CASE("A destroyed save worker leaves a blocked operation owned until it ends", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    {
        DocumentSaveWorker worker;
        std::unique_ptr<DocumentSaveWork> work = std::make_unique<BlockingWork>(fixture.state);
        REQUIRE(worker.Start(work).status == DocumentSaveWorkerStart::Started);
        REQUIRE(fixture.Track(worker));
        REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    }
    CHECK(fixture.state->active == 1);
    CHECK(fixture.state->destructions == 0);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    CHECK(fixture.state->active == 0);
    CHECK(fixture.state->destructions == 1);
}

TEST_CASE("An owned completion handle survives its coordinator", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    auto coordinator = std::make_unique<DocumentSaveCoordinator>(gate);
    HANDLE const missing = coordinator->DuplicateCompletionHandle();
    DWORD const missingError = GetLastError();
    CHECK(missing == nullptr);
    CHECK(missingError == ERROR_INVALID_HANDLE);
    REQUIRE(coordinator->Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(coordinator->StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(*coordinator));
    auto const completionHandle = MakeHandlePtr(coordinator->DuplicateCompletionHandle());
    REQUIRE(completionHandle);
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(completionHandle.get(), 0) == WAIT_TIMEOUT);
    coordinator.reset();

    DocumentSaveCoordinator next(gate);
    REQUIRE(next.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
    CHECK(next.StartNext(factory).status == DocumentSaveStart::Busy);
    CHECK(fixture.state->destructions == 0);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(completionHandle.get(), 5000) == WAIT_OBJECT_0);
    CHECK(fixture.state->destructions == 1);
}

TEST_CASE("A ready result is not a completed worker thread", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) ReadyBeforeExitWork(fixture.state));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    auto const completionHandle = MakeHandlePtr(coordinator.DuplicateCompletionHandle());
    REQUIRE(completionHandle);
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);

    DocumentSaveCompletion completion;
    CHECK(WaitForSingleObject(completionHandle.get(), 0) == WAIT_TIMEOUT);
    CHECK(coordinator.Collect(completion) == DocumentSaveCollect::Pending);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(completionHandle.get(), 5000) == WAIT_OBJECT_0);
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    CHECK(static_cast<ReadyBeforeExitWork*>(completion.work.get())->result == 42);
    REQUIRE(coordinator.Acknowledge(completion.ticket, true));
    CHECK(WaitForSingleObject(completionHandle.get(), 0) == WAIT_OBJECT_0);
    HANDLE const missing = coordinator.DuplicateCompletionHandle();
    DWORD const missingError = GetLastError();
    CHECK(missing == nullptr);
    CHECK(missingError == ERROR_INVALID_HANDLE);
}

TEST_CASE("A shared save gate retains a blocked write across coordinator destruction", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    auto first = std::make_unique<DocumentSaveCoordinator>(gate);
    auto second = std::make_unique<DocumentSaveCoordinator>(gate);
    int snapshots = 0;
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++snapshots;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(first->Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(first->StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(*first));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    REQUIRE(second->Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);

    SECTION("The first owner remains alive")
    {
        CHECK(second->StartNext(factory).status == DocumentSaveStart::Busy);
        CHECK(snapshots == 1);
        REQUIRE(SetEvent(fixture.state->release));
        REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
        CHECK(second->StartNext(factory).status == DocumentSaveStart::Busy);
        DocumentSaveCompletion completion;
        REQUIRE(first->Collect(completion) == DocumentSaveCollect::Completed);
        CHECK(second->StartNext(factory).status == DocumentSaveStart::Busy);
        REQUIRE(first->Acknowledge(completion.ticket, true));
    }
    SECTION("The first owner is destroyed while blocked")
    {
        first.reset();
        CHECK(fixture.state->destructions == 0);
        CHECK(second->StartNext(factory).status == DocumentSaveStart::Busy);
        CHECK(snapshots == 1);
        REQUIRE(SetEvent(fixture.state->release));
        REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
        CHECK(fixture.state->destructions == 1);
    }

    CloseHandle(fixture.thread);
    fixture.thread = nullptr;
    REQUIRE(second->StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(*second));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(second->Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(second->Acknowledge(completion.ticket, true));
    CHECK(snapshots == 2);
    CHECK(fixture.state->executions == 2);
}

TEST_CASE("A stale coordinator ticket cannot acknowledge a later coordinator", "[notepad3][documentsave]")
{
    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    DocumentSaveTicket oldTicket{};
    {
        WorkFixture firstWork;
        DocumentSaveCoordinator first(gate);
        auto const factory = [&](DocumentSaveTicket ticket) noexcept -> std::unique_ptr<DocumentSaveWork> {
            oldTicket = ticket;
            return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(firstWork.state));
        };
        REQUIRE(first.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        REQUIRE(first.StartNext(factory).status == DocumentSaveStart::Started);
        REQUIRE(firstWork.Track(first));
        REQUIRE(SetEvent(firstWork.state->release));
        REQUIRE(WaitForSingleObject(firstWork.thread, 5000) == WAIT_OBJECT_0);
        DocumentSaveCompletion completion;
        REQUIRE(first.Collect(completion) == DocumentSaveCollect::Completed);
        REQUIRE(first.Acknowledge(completion.ticket, true));
    }

    WorkFixture secondWork;
    DocumentSaveCoordinator second(gate);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(secondWork.state));
    };
    auto const nextDocument = GENERATE(std::uint64_t{ 1 }, std::uint64_t{ 2 });
    REQUIRE(second.Request(DocumentSaveKind::Explicit, nextDocument) == DocumentSaveRequest::Queued);
    REQUIRE(second.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(secondWork.Track(second));
    REQUIRE(SetEvent(secondWork.state->release));
    REQUIRE(WaitForSingleObject(secondWork.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(second.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.ticket.document == nextDocument);
    REQUIRE(completion.ticket.serial == oldTicket.serial);
    CHECK_FALSE(second.CanApply(oldTicket));
    CHECK_FALSE(second.Acknowledge(oldTicket, true));
    CHECK(second.CanApply(completion.ticket));
    CHECK(second.Acknowledge(completion.ticket, true));
}

TEST_CASE("A shared save gate protects reentrant preparation and releases failed reservations", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    DocumentSaveCoordinator first(gate);
    DocumentSaveCoordinator second(gate);
    REQUIRE(first.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(second.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
    int snapshots = 0;
    auto const secondFactory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++snapshots;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    DocumentSaveStart nested = DocumentSaveStart::Started;
    auto const firstFactory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        nested = second.StartNext(secondFactory).status;
        return {};
    };
    CHECK(first.StartNext(firstFactory).status == DocumentSaveStart::PrepareFailed);
    CHECK(nested == DocumentSaveStart::Busy);
    CHECK(snapshots == 0);
    REQUIRE(second.StartNext(secondFactory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(second));
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(second.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(second.Acknowledge(completion.ticket, true));
    CHECK(snapshots == 1);
}

TEST_CASE("A failed worker start releases a shared save gate", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    auto const gate = std::make_shared<DocumentSaveWriteGate>();
    DocumentSaveCoordinator first(gate, &FailThreadStart);
    DocumentSaveCoordinator second(gate);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(first.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    DocumentSaveStartResult const failed = first.StartNext(factory);
    CHECK(failed.status == DocumentSaveStart::WorkerFailed);
    CHECK(failed.workerStatus == DocumentSaveWorkerStart::ThreadFailure);
    REQUIRE(second.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
    REQUIRE(second.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(second));
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(second.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(second.Acknowledge(completion.ticket, true));
}

TEST_CASE("A failed shared-gate wait preserves the pending save", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    auto const gate = std::make_shared<DocumentSaveWriteGate>(&FailGateWait);
    auto first = std::make_unique<DocumentSaveCoordinator>(gate);
    DocumentSaveCoordinator second(gate);
    int snapshots = 0;
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++snapshots;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(first->Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(first->StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(*first));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    first.reset();
    REQUIRE(second.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
    DocumentSaveStartResult const failed = second.StartNext(factory);
    CHECK(failed.status == DocumentSaveStart::WorkerFailed);
    CHECK(failed.workerStatus == DocumentSaveWorkerStart::GateWaitFailure);
    CHECK(failed.waitError == ERROR_INVALID_HANDLE);
    CHECK(snapshots == 1);
    CHECK(second.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Coalesced);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
}

TEST_CASE("A failed worker start returns the owned work for retry", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    std::unique_ptr<DocumentSaveWork> work = std::make_unique<BlockingWork>(fixture.state);
    DocumentSaveWorker failing(&FailThreadStart);
    auto const failure = failing.Start(work);
    CHECK(failure.status == DocumentSaveWorkerStart::ThreadFailure);
    CHECK(failure.error == EAGAIN);
    REQUIRE(work);
    CHECK(fixture.state->executions == 0);
    CHECK(fixture.state->destructions == 0);

    DocumentSaveWorker worker;
    REQUIRE(worker.Start(work).status == DocumentSaveWorkerStart::Started);
    REQUIRE(fixture.Track(worker));
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    std::unique_ptr<DocumentSaveWork> completed;
    REQUIRE(worker.TakeCompleted(completed) == DocumentSaveWorkerTake::Completed);
    CHECK(fixture.state->executions == 1);
}

TEST_CASE("The save coordinator waits for the real worker and completion acknowledgment", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    DocumentSaveTicket prepared{};
    auto const factory = [&](DocumentSaveTicket ticket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        prepared = ticket;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    CHECK(prepared.kind == DocumentSaveKind::Explicit);
    CHECK(prepared.document == 1);
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::Busy);
    CHECK_FALSE(coordinator.Acknowledge(prepared, true));

    DocumentSaveCompletion completion;
    CHECK(coordinator.Collect(completion) == DocumentSaveCollect::Pending);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(completion.ticket.serial == prepared.serial);
    REQUIRE(completion.work);
    CHECK(static_cast<BlockingWork*>(completion.work.get())->result == 42);
    CHECK(coordinator.CanApply(prepared));
    auto stale = prepared;
    ++stale.serial;
    CHECK_FALSE(coordinator.CanApply(stale));
    CHECK_FALSE(coordinator.Acknowledge(stale, true));
    stale = prepared;
    ++stale.document;
    CHECK_FALSE(coordinator.CanApply(stale));
    CHECK_FALSE(coordinator.Acknowledge(stale, true));
    stale = prepared;
    stale.kind = DocumentSaveKind::Automatic;
    CHECK_FALSE(coordinator.CanApply(stale));
    CHECK_FALSE(coordinator.Acknowledge(stale, true));
    CHECK(coordinator.Collect(completion) == DocumentSaveCollect::AwaitingAcknowledgment);
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::Busy);
    REQUIRE(coordinator.Acknowledge(prepared, true));

    CloseHandle(fixture.thread);
    fixture.thread = nullptr;
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK(coordinator.Acknowledge(completion.ticket, true));
    CHECK(fixture.state->executions == 2);
}

TEST_CASE("The save coordinator marks discarded results stale without releasing a blocked write", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    REQUIRE(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    coordinator.DiscardDocument(1);
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Busy);
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Busy);
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Busy);
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::Busy);
    CHECK(fixture.state->active == 1);

    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK_FALSE(coordinator.CanApply(completion.ticket));
    REQUIRE(coordinator.Acknowledge(completion.ticket, false));
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
}

TEST_CASE("A document discarded while preparing a save is not sent to a worker", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    DocumentSaveRequest nestedRequest = DocumentSaveRequest::Queued;
    auto const factory = [&](DocumentSaveTicket ticket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        coordinator.DiscardDocument(ticket.document);
        nestedRequest = coordinator.Request(DocumentSaveKind::Explicit, 2);
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::Discarded);
    CHECK(nestedRequest == DocumentSaveRequest::Busy);
    CHECK(fixture.state->executions == 0);
    CHECK(coordinator.CompletionHandle() == nullptr);
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
}

TEST_CASE("A document discarded after collection cannot apply its completion", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(coordinator.CanApply(completion.ticket));
    coordinator.DiscardDocument(1);
    CHECK_FALSE(coordinator.CanApply(completion.ticket));
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Busy);
    REQUIRE(coordinator.Acknowledge(completion.ticket, true));
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Queued);
}

TEST_CASE("A failed save snapshot is not sent to a worker", "[notepad3][documentsave]")
{
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> { return {}; };
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::PrepareFailed);
    CHECK(coordinator.CompletionHandle() == nullptr);
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
}

TEST_CASE("A save coordinator treats worker-start failure as a failed save", "[notepad3][documentsave]")
{
    WorkFixture fixture;
    DocumentSaveCoordinator coordinator(&FailThreadStart);
    REQUIRE(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingWork(fixture.state));
    };
    DocumentSaveStartResult const result = coordinator.StartNext(factory);
    CHECK(result.status == DocumentSaveStart::WorkerFailed);
    CHECK(result.workerStatus == DocumentSaveWorkerStart::ThreadFailure);
    CHECK(result.error == EAGAIN);
    CHECK(fixture.state->executions == 0);
    CHECK(fixture.state->destructions == 1);
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
    CHECK(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
}

TEST_CASE("A blocked injectable file write serializes and resnapshots a later save", "[notepad3][documentsave]")
{
    TemporaryDirectory const directory(L"np3-save-worker-");
    std::filesystem::path const file = directory.path / L"document.txt";
    {
        std::ofstream stream(file, std::ios::binary);
        REQUIRE(stream);
        stream << "original";
        stream.flush();
        REQUIRE(stream.good());
    }
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    std::wstring path = file.wstring();
    std::string bytes("first\0snapshot", 14);
    std::string const firstBytes = bytes;
    int snapshots = 0;
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++snapshots;
        return std::unique_ptr<DocumentSaveWork>(
            new (std::nothrow) FileWriteWork(fixture.state, path, bytes, ERROR_SUCCESS, &BlockingFileWrite));
    };

    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    bytes = "edited while blocked";
    path = (directory.path / L"." / L"document.txt").wstring();
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    CHECK(coordinator.StartNext(factory).status == DocumentSaveStart::Busy);
    CHECK(snapshots == 1);
    CHECK(fixture.state->executions == 1);
    CHECK(fixture.state->active == 1);
    CHECK(ReadFileContents(file) == "original");

    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& first = static_cast<FileWriteWork const&>(*completion.work);
    CHECK(first.result.error == ERROR_SUCCESS);
    CHECK(first.result.written == firstBytes.size());
    CHECK(first.state->threadId != GetCurrentThreadId());
    CHECK(ReadFileContents(file) == firstBytes);
    REQUIRE(coordinator.Acknowledge(completion.ticket, true));

    CloseHandle(fixture.thread);
    fixture.thread = nullptr;
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& second = static_cast<FileWriteWork const&>(*completion.work);
    CHECK(second.result.error == ERROR_SUCCESS);
    CHECK(second.result.written == bytes.size());
    CHECK(snapshots == 2);
    CHECK(fixture.state->executions == 2);
    CHECK(fixture.state->active == 0);
    CHECK(ReadFileContents(file) == bytes);
    CHECK(coordinator.Acknowledge(completion.ticket, true));
}

TEST_CASE("An injected file-write failure reaches the coordinator without changing the file", "[notepad3][documentsave]")
{
    TemporaryDirectory const directory(L"np3-save-worker-");
    std::filesystem::path const file = directory.path / L"document.txt";
    {
        std::ofstream stream(file, std::ios::binary);
        REQUIRE(stream);
        stream << "original";
        stream.flush();
        REQUIRE(stream.good());
    }
    WorkFixture fixture;
    REQUIRE((fixture.state->entered && fixture.state->release));
    DocumentSaveCoordinator coordinator;
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(
            new (std::nothrow) FileWriteWork(fixture.state, file.wstring(), "replacement", ERROR_DISK_FULL, &BlockingFileWrite));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(fixture.Track(coordinator));
    REQUIRE(WaitForSingleObject(fixture.state->entered, 5000) == WAIT_OBJECT_0);
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    REQUIRE(SetEvent(fixture.state->release));
    REQUIRE(WaitForSingleObject(fixture.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& work = static_cast<FileWriteWork const&>(*completion.work);
    CHECK(work.result.error == ERROR_DISK_FULL);
    CHECK(work.result.written == 0);
    CHECK(ReadFileContents(file) == "original");
    REQUIRE(coordinator.Acknowledge(completion.ticket, false));
    CHECK(coordinator.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
}
