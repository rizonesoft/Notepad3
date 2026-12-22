#pragma once

#include "TargetVersion.h"
#include <windows.h>
#include <process.h>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <exception>
#include <memory>
#include <new>

void FatalTerminateHandler() noexcept;

// The operation owns every input and result it needs; Execute must not access UI-owned state.
class DocumentSaveWork {
public:
    virtual ~DocumentSaveWork() = default;
    virtual void Execute() noexcept = 0;
};

enum class DocumentSaveWorkerStart { Started, Busy, Invalid, NoMemory, ThreadFailure, GateWaitFailure };
enum class DocumentSaveWorkerTake { Empty, Pending, Completed, WaitFailure };
enum class DocumentSaveGateReserve { Reserved, Busy, WaitFailure, Invalid };

struct DocumentSaveWorkerStartResult {
    DocumentSaveWorkerStart status;
    int error;
    DWORD waitError = ERROR_SUCCESS;
};

// Shared by UI owners on the same thread that may write documents in one process.
class DocumentSaveWriteGate {
public:
    using WaitThread = DWORD (*)(HANDLE) noexcept;
    explicit DocumentSaveWriteGate(WaitThread waitThread = &WaitDefaultThread) noexcept : waitThread_(waitThread) {}
    ~DocumentSaveWriteGate() noexcept { if (thread_) { CloseHandle(thread_); } }
    DocumentSaveWriteGate(const DocumentSaveWriteGate&) = delete;
    DocumentSaveWriteGate& operator=(const DocumentSaveWriteGate&) = delete;

private:
    friend class DocumentSaveWorker;

    DocumentSaveGateReserve Reserve() noexcept
    {
        if (reserved_ || owned_) { return DocumentSaveGateReserve::Busy; }
        if (thread_) {
            if (!waitThread_) { return DocumentSaveGateReserve::Invalid; }
            DWORD const wait = waitThread_(thread_);
            if (wait == WAIT_TIMEOUT) { return DocumentSaveGateReserve::Busy; }
            if (wait != WAIT_OBJECT_0) { return DocumentSaveGateReserve::WaitFailure; }
            CloseHandle(thread_);
            thread_ = nullptr;
        }
        reserved_ = true;
        return DocumentSaveGateReserve::Reserved;
    }

    void Attach(HANDLE thread) noexcept
    {
        reserved_ = false;
        owned_ = true;
        thread_ = thread;
    }

    void ReleaseReservation() noexcept { reserved_ = false; }
    void Abandon() noexcept { owned_ = false; }
    void ReleaseCompleted() noexcept
    {
        CloseHandle(thread_);
        thread_ = nullptr;
        owned_ = false;
    }

    static DWORD WaitDefaultThread(HANDLE thread) noexcept { return WaitForSingleObject(thread, 0); }

    WaitThread const waitThread_;
    HANDLE thread_ = nullptr;
    bool reserved_ = false;
    bool owned_ = false;
};

// UI-thread owner of one actual operation. Completion notification is the caller's responsibility.
class DocumentSaveWorker {
public:
    using ThreadEntry = unsigned (__stdcall *)(void*);
    // A zero return means no thread was started.
    using StartThread = uintptr_t (*)(ThreadEntry, void*) noexcept;

    explicit DocumentSaveWorker(StartThread startThread = &StartDefaultThread)
        : gate_(std::make_shared<DocumentSaveWriteGate>()), startThread_(startThread) {}
    explicit DocumentSaveWorker(std::shared_ptr<DocumentSaveWriteGate> gate, StartThread startThread = &StartDefaultThread) noexcept
        : gate_(std::move(gate)), startThread_(startThread) {}
    ~DocumentSaveWorker() noexcept
    {
        ReleaseReservation();
        if (thread_) { gate_->Abandon(); }
        Release(run_);
    }

    DocumentSaveWorker(const DocumentSaveWorker&) = delete;
    DocumentSaveWorker& operator=(const DocumentSaveWorker&) = delete;

    DocumentSaveGateReserve Reserve() noexcept
    {
        if (run_ || thread_ || reserved_) { return DocumentSaveGateReserve::Busy; }
        if (!gate_) { return DocumentSaveGateReserve::Invalid; }
        DocumentSaveGateReserve const result = gate_->Reserve();
        reserved_ = (result == DocumentSaveGateReserve::Reserved);
        return result;
    }

    void ReleaseReservation() noexcept
    {
        if (reserved_) {
            gate_->ReleaseReservation();
            reserved_ = false;
        }
    }

    // On failure, work remains owned by the caller.
    DocumentSaveWorkerStartResult Start(std::unique_ptr<DocumentSaveWork>& work) noexcept
    {
        if (run_ || thread_) { return { DocumentSaveWorkerStart::Busy, 0 }; }
        if (!work || !startThread_ || !gate_) {
            ReleaseReservation();
            return { DocumentSaveWorkerStart::Invalid, 0 };
        }
        if (!reserved_) {
            DocumentSaveGateReserve const result = Reserve();
            if (result == DocumentSaveGateReserve::WaitFailure) {
                return { DocumentSaveWorkerStart::GateWaitFailure, 0, GetLastError() };
            }
            if (result == DocumentSaveGateReserve::Invalid) { return { DocumentSaveWorkerStart::Invalid, 0 }; }
            if (result != DocumentSaveGateReserve::Reserved) { return { DocumentSaveWorkerStart::Busy, 0 }; }
        }
        auto* const run = new (std::nothrow) Run;
        if (!run) {
            ReleaseReservation();
            return { DocumentSaveWorkerStart::NoMemory, 0 };
        }
        run->work = std::move(work);
        errno = 0;
        uintptr_t const thread = startThread_(&Execute, run);
        int const error = errno;
        if (!thread) {
            work = std::move(run->work);
            delete run;
            ReleaseReservation();
            return { DocumentSaveWorkerStart::ThreadFailure, error };
        }
        run_ = run;
        thread_ = reinterpret_cast<HANDLE>(thread);
        gate_->Attach(thread_);
        reserved_ = false;
        return { DocumentSaveWorkerStart::Started, 0 };
    }

    // Borrowed handle, valid only while this worker owns the active operation. Never block on it on the UI thread.
    HANDLE CompletionHandle() const noexcept { return thread_; }

    // The caller owns the returned wait-only handle, including after this worker is destroyed.
    HANDLE DuplicateCompletionHandle() const noexcept
    {
        if (!thread_) {
            SetLastError(ERROR_INVALID_HANDLE);
            return nullptr;
        }
        HANDLE duplicate = nullptr;
        HANDLE const process = GetCurrentProcess();
        if (!DuplicateHandle(process, thread_, process, &duplicate, SYNCHRONIZE, FALSE, 0)) { return nullptr; }
        return duplicate;
    }

    DocumentSaveWorkerTake TakeCompleted(std::unique_ptr<DocumentSaveWork>& work, bool holdSlot = false) noexcept
    {
        if (!run_) { return DocumentSaveWorkerTake::Empty; }
        DWORD const wait = WaitForSingleObject(thread_, 0);
        if (wait == WAIT_TIMEOUT) { return DocumentSaveWorkerTake::Pending; }
        if (wait != WAIT_OBJECT_0) { return DocumentSaveWorkerTake::WaitFailure; }
        work = std::move(run_->work);
        Release(run_);
        run_ = nullptr;
        if (!holdSlot) { ReleaseCompleted(); }
        return DocumentSaveWorkerTake::Completed;
    }

    void ReleaseCompleted() noexcept
    {
        if (thread_ && !run_) {
            gate_->ReleaseCompleted();
            thread_ = nullptr;
        }
    }

private:
    struct Run {
        std::atomic<unsigned> references{ 2 };
        std::unique_ptr<DocumentSaveWork> work;
    };

    static void Release(Run* run) noexcept
    {
        if (run && run->references.fetch_sub(1, std::memory_order_acq_rel) == 1) { delete run; }
    }

    static unsigned __stdcall Execute(void* parameter) noexcept
    {
        std::set_terminate(FatalTerminateHandler);
        auto* const run = static_cast<Run*>(parameter);
        run->work->Execute();
        Release(run);
        return 0;
    }

// Keep this inline default identical when a translation unit redirects thread creation.
#pragma push_macro("_beginthreadex")
#undef _beginthreadex
    static uintptr_t StartDefaultThread(ThreadEntry entry, void* parameter) noexcept
    {
        return _beginthreadex(nullptr, 0, entry, parameter, 0, nullptr);
    }
#pragma pop_macro("_beginthreadex")

    std::shared_ptr<DocumentSaveWriteGate> const gate_;
    StartThread const startThread_;
    Run* run_ = nullptr;
    HANDLE thread_ = nullptr;
    bool reserved_ = false;
};
