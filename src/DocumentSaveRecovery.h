#pragma once

#include "DocumentSaveCoordinator.h"
#include "DocumentSaveNotification.h"

// UI-thread callbacks must not reenter. A failed arm must leave no timer; the owner validates timer lifetime.
struct DocumentSaveRecoveryTimer {
    void* context;
    bool (*arm)(void*, DWORD*) noexcept;
    bool (*disarm)(void*, DWORD*) noexcept;
};

enum class DocumentSaveRecoveryStart { Started, NotStarted, TimerFailure, Busy, Closed, Invalid };
enum class DocumentSaveRecoveryNotification { None, Attached, DuplicateFailed, AllocationFailed, StartFailed, PreviousNotifierPending };
enum class DocumentSaveRecoveryCollect { Empty, Pending, Completed, AwaitingAcknowledgment, WaitFailure, Ignored, Closed };

struct DocumentSaveRecoveryStartResult {
    DocumentSaveRecoveryStart status;
    DocumentSaveStartResult operation{ DocumentSaveStart::NoPending };
    DocumentSaveRecoveryNotification notification = DocumentSaveRecoveryNotification::None;
    DocumentSaveNotifierStartResult notifier{ DocumentSaveNotifierStart::Invalid };
    DWORD error = ERROR_SUCCESS;
};

// Shared by UI owners on one thread; retain it across window lifetimes.
class DocumentSaveNotificationSlot {
public:
    DocumentSaveNotificationSlot() = default;
    DocumentSaveNotificationSlot(const DocumentSaveNotificationSlot&) = delete;
    DocumentSaveNotificationSlot& operator=(const DocumentSaveNotificationSlot&) = delete;

private:
    friend class DocumentSaveCompletionRecovery;

    bool Available() noexcept
    {
        if (!notifier_) { return true; }
        if (WaitForSingleObject(notifier_->CompletionHandle(), 0) != WAIT_OBJECT_0) { return false; }
        notifier_.reset();
        target_.reset();
        return true;
    }

    void Attach(std::unique_ptr<DocumentSaveCompletionNotifier> notifier,
                const std::shared_ptr<DocumentSaveNotificationTarget>& target) noexcept
    {
        notifier_ = std::move(notifier);
        target_ = target;
    }

    void Cancel(const std::shared_ptr<DocumentSaveNotificationTarget>& target) noexcept
    {
        if (target_ == target && notifier_) { notifier_->Cancel(); }
    }

    std::unique_ptr<DocumentSaveCompletionNotifier> notifier_;
    std::shared_ptr<DocumentSaveNotificationTarget> target_;
};

// The coordinator, timer context and this object must outlive reentrant preparation callbacks.
// Each target belongs to one controller; notifier and duplicate callbacks must not reenter.
class DocumentSaveCompletionRecovery {
public:
    using MakeNotifier = std::unique_ptr<DocumentSaveCompletionNotifier> (*)() noexcept;
    using DuplicateCompletion = HANDLE (*)(DocumentSaveCoordinator&) noexcept;

    DocumentSaveCompletionRecovery(DocumentSaveCoordinator& coordinator,
                                  std::shared_ptr<DocumentSaveNotificationTarget> target,
                                  DocumentSaveRecoveryTimer timer, MakeNotifier makeNotifier = nullptr,
                                  DuplicateCompletion duplicate = &DuplicateDefault,
                                  std::shared_ptr<DocumentSaveNotificationSlot> slot = nullptr)
        : coordinator_(coordinator), target_(std::move(target)), timer_(timer),
          makeNotifier_(makeNotifier ? makeNotifier : &MakeDefaultNotifier), duplicate_(duplicate),
          slot_(slot ? std::move(slot) : std::make_shared<DocumentSaveNotificationSlot>()) {}
    ~DocumentSaveCompletionRecovery() noexcept { Stop(); }
    DocumentSaveCompletionRecovery(const DocumentSaveCompletionRecovery&) = delete;
    DocumentSaveCompletionRecovery& operator=(const DocumentSaveCompletionRecovery&) = delete;

    template <typename Factory>
    DocumentSaveRecoveryStartResult StartNext(Factory&& factory) noexcept
    {
        if (closed_) { return { DocumentSaveRecoveryStart::Closed }; }
        if (state_ != State::Idle) { return { DocumentSaveRecoveryStart::Busy }; }
        if (!target_ || !timer_.arm || !timer_.disarm || !duplicate_) { return { DocumentSaveRecoveryStart::Invalid }; }
        if (armed_) {
            DocumentSaveRecoveryStartResult result{ DocumentSaveRecoveryStart::TimerFailure };
            result.error = timerError_;
            return result;
        }
        state_ = State::Starting;
        DWORD error = ERROR_SUCCESS;
        if (!timer_.arm(timer_.context, &error)) {
            state_ = State::Idle;
            DocumentSaveRecoveryStartResult result{ DocumentSaveRecoveryStart::TimerFailure };
            result.error = error;
            return result;
        }
        armed_ = true;
        DocumentSaveStartResult const started = coordinator_.StartNext([&](DocumentSaveTicket ticket) noexcept {
            std::unique_ptr<DocumentSaveWork> work = factory(ticket);
            return closed_ ? std::unique_ptr<DocumentSaveWork>{} : std::move(work);
        });
        if (closed_) {
            DocumentSaveRecoveryStartResult result{ DocumentSaveRecoveryStart::Closed, started };
            result.error = timerError_;
            return result;
        }
        if (started.status != DocumentSaveStart::Started) {
            state_ = State::Idle;
            DocumentSaveRecoveryStartResult result{ DocumentSaveRecoveryStart::NotStarted, started };
            if (!Disarm()) { result.error = timerError_; }
            return result;
        }
        state_ = State::Running;
        DocumentSaveRecoveryStartResult result{ DocumentSaveRecoveryStart::Started, started };
        AttachNotifier(result);
        return result;
    }

    // The timer is an independent fallback even when a notifier was attached successfully.
    DocumentSaveRecoveryCollect OnTimer(DocumentSaveCompletion& completion) noexcept { return Collect(completion); }

    DocumentSaveRecoveryCollect OnMessage(WPARAM wParam, LPARAM lParam, DocumentSaveCompletion& completion) noexcept
    {
        if (closed_) { return DocumentSaveRecoveryCollect::Closed; }
        if (!target_ || !target_->Matches(wParam, lParam)) { return DocumentSaveRecoveryCollect::Ignored; }
        return Collect(completion);
    }

    bool Acknowledge(const DocumentSaveTicket& ticket, bool succeeded) noexcept
    {
        if (closed_ || state_ != State::AwaitingAcknowledgment || !coordinator_.Acknowledge(ticket, succeeded)) {
            return false;
        }
        state_ = State::Idle;
        return true;
    }

    // The owner must stop before destroying the window, and retain the coordinator/write gate as needed.
    void Stop() noexcept
    {
        if (!closed_) {
            closed_ = true;
            if (target_) { target_->Stop(); }
            slot_->Cancel(target_);
        }
        Disarm();
    }

    bool RetryTimerDisarm() noexcept { return !armed_ || (disarmFailed_ && Disarm()); }
    DWORD TimerError() const noexcept { return timerError_; }
    HANDLE NotifierHandle() const noexcept
    {
        return slot_->target_ == target_ && slot_->notifier_ ? slot_->notifier_->CompletionHandle() : nullptr;
    }
    DocumentSaveNotifierStatus NotifierStatus() const noexcept
    {
        return slot_->target_ == target_ && slot_->notifier_ ? slot_->notifier_->Status() : DocumentSaveNotifierStatus::Empty;
    }

private:
    enum class State { Idle, Starting, Running, AwaitingAcknowledgment };

    static std::unique_ptr<DocumentSaveCompletionNotifier> MakeDefaultNotifier() noexcept
    {
        return std::unique_ptr<DocumentSaveCompletionNotifier>(new (std::nothrow) DocumentSaveCompletionNotifier);
    }

    static HANDLE DuplicateDefault(DocumentSaveCoordinator& coordinator) noexcept
    {
        return coordinator.DuplicateCompletionHandle();
    }

    bool Disarm() noexcept
    {
        if (armed_) {
            DWORD error = ERROR_SUCCESS;
            if (!timer_.disarm(timer_.context, &error)) {
                timerError_ = error;
                disarmFailed_ = true;
                return false;
            }
            armed_ = false;
        }
        timerError_ = ERROR_SUCCESS;
        disarmFailed_ = false;
        return true;
    }

    void AttachNotifier(DocumentSaveRecoveryStartResult& result) noexcept
    {
        if (!slot_->Available()) {
            result.notification = DocumentSaveRecoveryNotification::PreviousNotifierPending;
            return;
        }
        HANDLE completion = duplicate_(coordinator_);
        if (!completion) {
            result.notification = DocumentSaveRecoveryNotification::DuplicateFailed;
            result.error = GetLastError();
            return;
        }
        auto notifier = makeNotifier_();
        if (!notifier) {
            CloseHandle(completion);
            result.notification = DocumentSaveRecoveryNotification::AllocationFailed;
            return;
        }
        result.notifier = notifier->Start(completion, target_, 100);
        if (completion) { CloseHandle(completion); }
        if (result.notifier.status != DocumentSaveNotifierStart::Started) {
            result.notification = DocumentSaveRecoveryNotification::StartFailed;
            return;
        }
        slot_->Attach(std::move(notifier), target_);
        result.notification = DocumentSaveRecoveryNotification::Attached;
    }

    DocumentSaveRecoveryCollect Collect(DocumentSaveCompletion& completion) noexcept
    {
        if (closed_) { return DocumentSaveRecoveryCollect::Closed; }
        if (state_ == State::Idle) { return DocumentSaveRecoveryCollect::Empty; }
        if (state_ == State::Starting) { return DocumentSaveRecoveryCollect::Pending; }
        if (state_ == State::AwaitingAcknowledgment) { return DocumentSaveRecoveryCollect::AwaitingAcknowledgment; }
        switch (coordinator_.Collect(completion)) {
        case DocumentSaveCollect::Empty:
        case DocumentSaveCollect::Pending:
            return DocumentSaveRecoveryCollect::Pending;
        case DocumentSaveCollect::WaitFailure:
            return DocumentSaveRecoveryCollect::WaitFailure;
        case DocumentSaveCollect::AwaitingAcknowledgment:
            return DocumentSaveRecoveryCollect::AwaitingAcknowledgment;
        case DocumentSaveCollect::Completed:
            state_ = State::AwaitingAcknowledgment;
            slot_->Cancel(target_);
            Disarm();
            return DocumentSaveRecoveryCollect::Completed;
        }
        return DocumentSaveRecoveryCollect::WaitFailure;
    }

    DocumentSaveCoordinator& coordinator_;
    std::shared_ptr<DocumentSaveNotificationTarget> target_;
    DocumentSaveRecoveryTimer timer_;
    MakeNotifier const makeNotifier_;
    DuplicateCompletion const duplicate_;
    std::shared_ptr<DocumentSaveNotificationSlot> slot_;
    State state_ = State::Idle;
    DWORD timerError_ = ERROR_SUCCESS;
    bool armed_ = false;
    bool disarmFailed_ = false;
    bool closed_ = false;
};
