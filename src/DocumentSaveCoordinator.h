#pragma once

#include "DocumentSaveQueue.h"
#include "DocumentSaveWorker.h"

enum class DocumentSaveStart { Started, NoPending, Busy, Discarded, PrepareFailed, WorkerFailed };
enum class DocumentSaveCollect { Empty, Pending, Completed, AwaitingAcknowledgment, WaitFailure };

struct DocumentSaveStartResult {
    DocumentSaveStart status;
    DocumentSaveWorkerStart workerStatus = DocumentSaveWorkerStart::Started;
    int error = 0;
    DWORD waitError = ERROR_SUCCESS;
};

struct DocumentSaveCompletion {
    DocumentSaveTicket ticket{};
    std::unique_ptr<DocumentSaveWork> work;
};

// UI-thread coordinator for ordinary saves and autosaves without continuations.
class DocumentSaveCoordinator {
public:
    DocumentSaveCoordinator() = default;
    explicit DocumentSaveCoordinator(DocumentSaveWorker::StartThread startThread) : worker_(startThread) {}
    explicit DocumentSaveCoordinator(std::shared_ptr<DocumentSaveWriteGate> gate) noexcept : worker_(std::move(gate)) {}
    DocumentSaveCoordinator(std::shared_ptr<DocumentSaveWriteGate> gate, DocumentSaveWorker::StartThread startThread) noexcept
        : worker_(std::move(gate), startThread) {}

    DocumentSaveRequest Request(DocumentSaveKind kind, std::uint64_t document)
    {
        return queue_.Request(kind, document);
    }

    void DocumentEdited(std::uint64_t document) { queue_.DocumentEdited(document); }

    void DiscardDocument(std::uint64_t document)
    {
        queue_.DiscardDocument(document);
        if (active_ && active_->document == document) { discarded_ = true; }
    }

    // The factory snapshots the selected request on the UI thread, not when it was queued.
    template <typename Factory>
    DocumentSaveStartResult StartNext(Factory&& factory) noexcept
    {
        if (active_) { return { DocumentSaveStart::Busy }; }
        if (!queue_.HasPending()) { return { DocumentSaveStart::NoPending }; }
        DocumentSaveGateReserve const reservation = worker_.Reserve();
        if (reservation == DocumentSaveGateReserve::Busy) { return { DocumentSaveStart::Busy }; }
        if (reservation == DocumentSaveGateReserve::WaitFailure) {
            return { DocumentSaveStart::WorkerFailed, DocumentSaveWorkerStart::GateWaitFailure, 0, GetLastError() };
        }
        if (reservation != DocumentSaveGateReserve::Reserved) {
            return { DocumentSaveStart::WorkerFailed, DocumentSaveWorkerStart::Invalid };
        }
        active_ = queue_.StartNext();
        if (!active_) {
            worker_.ReleaseReservation();
            return { DocumentSaveStart::NoPending };
        }
        discarded_ = false;
        std::unique_ptr<DocumentSaveWork> work = factory(*active_);
        if (discarded_) {
            worker_.ReleaseReservation();
            Finish(false);
            return { DocumentSaveStart::Discarded };
        }
        if (!work) {
            worker_.ReleaseReservation();
            Finish(false);
            return { DocumentSaveStart::PrepareFailed };
        }
        DocumentSaveWorkerStartResult const started = worker_.Start(work);
        if (started.status != DocumentSaveWorkerStart::Started) {
            Finish(false);
            return { DocumentSaveStart::WorkerFailed, started.status, started.error, started.waitError };
        }
        return { DocumentSaveStart::Started };
    }

    HANDLE CompletionHandle() const noexcept { return worker_.CompletionHandle(); }
    HANDLE DuplicateCompletionHandle() const noexcept { return worker_.DuplicateCompletionHandle(); }

    DocumentSaveCollect Collect(DocumentSaveCompletion& completion) noexcept
    {
        if (!active_) { return DocumentSaveCollect::Empty; }
        if (awaitingAcknowledgment_) { return DocumentSaveCollect::AwaitingAcknowledgment; }
        std::unique_ptr<DocumentSaveWork> work;
        switch (worker_.TakeCompleted(work, true)) {
        case DocumentSaveWorkerTake::Empty:
        case DocumentSaveWorkerTake::Pending:
            return DocumentSaveCollect::Pending;
        case DocumentSaveWorkerTake::WaitFailure:
            return DocumentSaveCollect::WaitFailure;
        case DocumentSaveWorkerTake::Completed:
            completion.ticket = *active_;
            completion.work = std::move(work);
            awaitingAcknowledgment_ = true;
            return DocumentSaveCollect::Completed;
        }
        return DocumentSaveCollect::WaitFailure;
    }

    // This does not replace document revision, policy, target or window-lifetime validation.
    bool CanApply(const DocumentSaveTicket& ticket) const noexcept
    {
        return active_ && *active_ == ticket && awaitingAcknowledgment_ && !discarded_;
    }

    bool Acknowledge(const DocumentSaveTicket& ticket, bool succeeded) noexcept
    {
        if (!active_ || *active_ != ticket || !awaitingAcknowledgment_) { return false; }
        worker_.ReleaseCompleted();
        Finish(succeeded);
        return true;
    }

private:
    void Finish(bool succeeded) noexcept
    {
        queue_.Finish(*active_, succeeded);
        active_.reset();
        awaitingAcknowledgment_ = false;
        discarded_ = false;
    }

    DocumentSaveQueue queue_;
    DocumentSaveWorker worker_;
    std::optional<DocumentSaveTicket> active_;
    bool discarded_ = false;
    bool awaitingAcknowledgment_ = false;
};
