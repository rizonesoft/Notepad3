#pragma once

#include "DocumentSaveWorker.h"

enum class DocumentSavePostStatus { Posted, Stopped, Invalid, Failed };

struct DocumentSavePostResult {
    DocumentSavePostStatus status;
    DWORD error = ERROR_SUCCESS;
};

// The owner supplies a distinct nonzero token for each window lifetime and stops before destruction.
class DocumentSaveNotificationTarget {
public:
    // The post function must not block or reenter this target.
    using PostMessageFn = BOOL (*)(HWND, UINT, WPARAM, LPARAM) noexcept;

    DocumentSaveNotificationTarget(HWND hwnd, UINT message, std::uint64_t token,
                                   PostMessageFn post = &PostDefault) noexcept
        : hwnd_(hwnd), message_(message), token_(token), post_(post) {}
    DocumentSaveNotificationTarget(const DocumentSaveNotificationTarget&) = delete;
    DocumentSaveNotificationTarget& operator=(const DocumentSaveNotificationTarget&) = delete;

    DocumentSavePostResult Post() noexcept
    {
        AcquireSRWLockShared(&lock_);
        DocumentSavePostResult result{ DocumentSavePostStatus::Stopped };
        if (active_) {
            if (!hwnd_ || !message_ || !token_ || !post_) {
                result = { DocumentSavePostStatus::Invalid, ERROR_INVALID_PARAMETER };
            } else if (post_(hwnd_, message_, LowToken(), HighToken())) {
                result = { DocumentSavePostStatus::Posted };
            } else {
                result = { DocumentSavePostStatus::Failed, GetLastError() };
            }
        }
        ReleaseSRWLockShared(&lock_);
        return result;
    }

    bool Matches(WPARAM wParam, LPARAM lParam) noexcept
    {
        AcquireSRWLockShared(&lock_);
        bool const matches = active_ && hwnd_ && message_ && token_ && post_ &&
            wParam == LowToken() && lParam == HighToken();
        ReleaseSRWLockShared(&lock_);
        return matches;
    }

    void Stop() noexcept
    {
        AcquireSRWLockExclusive(&lock_);
        active_ = false;
        ReleaseSRWLockExclusive(&lock_);
    }

private:
    static BOOL PostDefault(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) noexcept
    {
        return PostMessageW(hwnd, message, wParam, lParam);
    }

    WPARAM LowToken() const noexcept { return static_cast<WPARAM>(static_cast<std::uint32_t>(token_)); }
    LPARAM HighToken() const noexcept { return static_cast<LPARAM>(static_cast<ULONG_PTR>(token_ >> 32)); }

    SRWLOCK lock_ = SRWLOCK_INIT;
    HWND const hwnd_;
    UINT const message_;
    std::uint64_t const token_;
    PostMessageFn const post_;
    bool active_ = true;
};

enum class DocumentSaveNotifierStart { Started, Busy, Invalid, NoMemory, EventFailure, ThreadFailure };
enum class DocumentSaveNotifierStatus { Empty, Waiting, Retrying, Posted, Canceled, TargetStopped, InvalidTarget, WaitFailure };

struct DocumentSaveNotifierStartResult {
    DocumentSaveNotifierStart status;
    int error = 0;
    DWORD winError = ERROR_SUCCESS;
};

// One notifier waits for actual worker exit; it never owns the write gate or the window.
class DocumentSaveCompletionNotifier {
public:
    using ThreadEntry = unsigned (__stdcall *)(void*);
    // A zero return means no thread was started.
    using StartThread = uintptr_t (*)(ThreadEntry, void*) noexcept;
    using WaitEvents = DWORD (*)(DWORD, const HANDLE*, BOOL, DWORD) noexcept;

    explicit DocumentSaveCompletionNotifier(StartThread startThread = &StartDefaultThread) noexcept
        : startThread_(startThread), waitEvents_(&WaitDefaultEvents) {}
    explicit DocumentSaveCompletionNotifier(WaitEvents waitEvents) noexcept
        : startThread_(&StartDefaultThread), waitEvents_(waitEvents) {}
    ~DocumentSaveCompletionNotifier() noexcept
    {
        Cancel();
        if (thread_) { CloseHandle(thread_); }
        Release(run_);
    }
    DocumentSaveCompletionNotifier(const DocumentSaveCompletionNotifier&) = delete;
    DocumentSaveCompletionNotifier& operator=(const DocumentSaveCompletionNotifier&) = delete;

    // completion is an owned worker-thread handle. On success it transfers; on failure the caller retains it.
    DocumentSaveNotifierStartResult Start(HANDLE& completion, const std::shared_ptr<DocumentSaveNotificationTarget>& target,
                                          DWORD retryMilliseconds) noexcept
    {
        if (run_) { return { DocumentSaveNotifierStart::Busy }; }
        if (!completion || completion == INVALID_HANDLE_VALUE || !target || !startThread_ || !waitEvents_ ||
            !retryMilliseconds || retryMilliseconds == INFINITE) {
            return { DocumentSaveNotifierStart::Invalid };
        }
        HANDLE const cancel = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!cancel) { return { DocumentSaveNotifierStart::EventFailure, 0, GetLastError() }; }
        auto* const run = new (std::nothrow) Run;
        if (!run) {
            CloseHandle(cancel);
            return { DocumentSaveNotifierStart::NoMemory };
        }
        run->cancel = cancel;
        run->completion = completion;
        run->target = target;
        run->retryMilliseconds = retryMilliseconds;
        run->waitEvents = waitEvents_;
        errno = 0;
        uintptr_t const thread = startThread_(&Execute, run);
        int const error = errno;
        if (!thread) {
            run->completion = nullptr;
            delete run;
            return { DocumentSaveNotifierStart::ThreadFailure, error };
        }
        completion = nullptr;
        run_ = run;
        thread_ = reinterpret_cast<HANDLE>(thread);
        return { DocumentSaveNotifierStart::Started };
    }

    // Cancellation does not retract a post already in progress; stop the target before destroying its window.
    void Cancel() noexcept { if (run_) { SetEvent(run_->cancel); } }
    // Borrowed handle; do not wait for it on the UI thread.
    HANDLE CompletionHandle() const noexcept { return thread_; }
    DocumentSaveNotifierStatus Status() const noexcept
    {
        return run_ ? run_->status.load(std::memory_order_acquire) : DocumentSaveNotifierStatus::Empty;
    }
    // The most recent failure remains available even after a later post succeeds.
    DWORD LastError() const noexcept { return run_ ? run_->lastError.load(std::memory_order_relaxed) : ERROR_SUCCESS; }

private:
    struct Run {
        std::atomic<unsigned> references{ 2 };
        std::atomic<DocumentSaveNotifierStatus> status{ DocumentSaveNotifierStatus::Waiting };
        std::atomic<DWORD> lastError{ ERROR_SUCCESS };
        HANDLE completion = nullptr;
        HANDLE cancel = nullptr;
        std::shared_ptr<DocumentSaveNotificationTarget> target;
        DWORD retryMilliseconds = 0;
        WaitEvents waitEvents = nullptr;

        ~Run() noexcept
        {
            if (completion) { CloseHandle(completion); }
            if (cancel) { CloseHandle(cancel); }
        }
    };

    static void Release(Run* run) noexcept
    {
        if (run && run->references.fetch_sub(1, std::memory_order_acq_rel) == 1) { delete run; }
    }

    static unsigned __stdcall Execute(void* parameter) noexcept
    {
        std::set_terminate(FatalTerminateHandler);
        auto* const run = static_cast<Run*>(parameter);
        HANDLE const handles[] = { run->cancel, run->completion };
        DWORD const wait = run->waitEvents(2, handles, FALSE, INFINITE);
        if (wait == WAIT_OBJECT_0) {
            run->status.store(DocumentSaveNotifierStatus::Canceled, std::memory_order_release);
        } else if (wait != WAIT_OBJECT_0 + 1) {
            run->lastError.store(GetLastError(), std::memory_order_relaxed);
            run->status.store(DocumentSaveNotifierStatus::WaitFailure, std::memory_order_release);
        } else {
            PostUntilFinished(*run);
        }
        Release(run);
        return 0;
    }

    static void PostUntilFinished(Run& run) noexcept
    {
        for (;;) {
            DocumentSavePostResult const posted = run.target->Post();
            if (posted.status == DocumentSavePostStatus::Posted) {
                run.status.store(DocumentSaveNotifierStatus::Posted, std::memory_order_release);
                return;
            }
            if (posted.status == DocumentSavePostStatus::Stopped || posted.status == DocumentSavePostStatus::Invalid) {
                run.lastError.store(posted.error, std::memory_order_relaxed);
                run.status.store(posted.status == DocumentSavePostStatus::Stopped ? DocumentSaveNotifierStatus::TargetStopped :
                                 DocumentSaveNotifierStatus::InvalidTarget, std::memory_order_release);
                return;
            }
            run.lastError.store(posted.error, std::memory_order_relaxed);
            run.status.store(DocumentSaveNotifierStatus::Retrying, std::memory_order_release);
            DWORD const wait = WaitForSingleObject(run.cancel, run.retryMilliseconds);
            if (wait == WAIT_TIMEOUT) { continue; }
            if (wait == WAIT_OBJECT_0) {
                run.status.store(DocumentSaveNotifierStatus::Canceled, std::memory_order_release);
            } else {
                run.lastError.store(GetLastError(), std::memory_order_relaxed);
                run.status.store(DocumentSaveNotifierStatus::WaitFailure, std::memory_order_release);
            }
            return;
        }
    }

#pragma push_macro("_beginthreadex")
#undef _beginthreadex
    static uintptr_t StartDefaultThread(ThreadEntry entry, void* parameter) noexcept
    {
        return _beginthreadex(nullptr, 0, entry, parameter, 0, nullptr);
    }
#pragma pop_macro("_beginthreadex")

    static DWORD WaitDefaultEvents(DWORD count, const HANDLE* handles, BOOL waitAll, DWORD timeout) noexcept
    {
        return WaitForMultipleObjectsEx(count, handles, waitAll, timeout, FALSE);
    }

    StartThread const startThread_;
    WaitEvents const waitEvents_;
    Run* run_ = nullptr;
    HANDLE thread_ = nullptr;
};
