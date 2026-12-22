#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>

enum class DocumentSaveKind { Explicit, Automatic };
enum class DocumentSaveRequest { Queued, Coalesced, Deferred, Busy };

// Outstanding tickets keep their queue's identity alive even after the queue is destroyed.
struct DocumentSaveTicketOwner {};

struct DocumentSaveTicket {
    std::uint64_t serial;
    std::uint64_t document;
    DocumentSaveKind kind;
    std::shared_ptr<const DocumentSaveTicketOwner> owner;

    bool operator==(const DocumentSaveTicket&) const noexcept = default;
};

// UI-thread state for ordinary Save and autosave without continuations.
class DocumentSaveQueue {
public:
    DocumentSaveQueue() = default;
    DocumentSaveQueue(const DocumentSaveQueue&) = delete;
    DocumentSaveQueue& operator=(const DocumentSaveQueue&) = delete;

    bool HasPending() const noexcept { return pendingDocument_ != 0; }

    // document is a stable nonzero document identity, not a text revision.
    DocumentSaveRequest Request(DocumentSaveKind kind, std::uint64_t document)
    {
        if (!document || (deferredDocument_ && deferredDocument_ != document) ||
            (active_ && (active_->document != document || activeDiscarded_)) ||
            (pendingDocument_ && pendingDocument_ != document)) {
            return DocumentSaveRequest::Busy;
        }
        if (deferredDocument_) {
            if (kind == DocumentSaveKind::Automatic) { return DocumentSaveRequest::Deferred; }
            deferredDocument_ = 0;
            supersededAutomatic_ = true;
        }
        if (kind == DocumentSaveKind::Explicit) {
            pendingDocument_ = document;
            supersededAutomatic_ |= automatic_;
            automatic_ = false;
            bool const alreadyPending = explicit_;
            explicit_ = true;
            return alreadyPending ? DocumentSaveRequest::Coalesced : DocumentSaveRequest::Queued;
        }
        if (explicit_) {
            supersededAutomatic_ = true;
            return DocumentSaveRequest::Coalesced;
        }
        if (active_ && active_->kind == DocumentSaveKind::Explicit && !activeEdited_) {
            activeSupersededAutomatic_ = true;
            return DocumentSaveRequest::Coalesced;
        }
        if (automatic_) { return DocumentSaveRequest::Coalesced; }
        pendingDocument_ = document;
        automatic_ = true;
        return DocumentSaveRequest::Queued;
    }

    std::optional<DocumentSaveTicket> StartNext()
    {
        if (active_ || !pendingDocument_) { return std::nullopt; }
        DocumentSaveKind const kind = explicit_ ? DocumentSaveKind::Explicit : DocumentSaveKind::Automatic;
        if (serial_ == (std::numeric_limits<std::uint64_t>::max)()) {
            owner_ = std::make_shared<DocumentSaveTicketOwner>();
            serial_ = 0;
        }
        ++serial_;
        active_ = DocumentSaveTicket{ serial_, pendingDocument_, kind, owner_ };
        activeSupersededAutomatic_ = supersededAutomatic_;
        activeEdited_ = false;
        activeDiscarded_ = false;
        pendingDocument_ = 0;
        explicit_ = automatic_ = supersededAutomatic_ = false;
        return active_;
    }

    // A ticket is completed only after its actual operation has ended.
    bool Finish(const DocumentSaveTicket& ticket, bool succeeded)
    {
        if (!active_ || *active_ != ticket) { return false; }
        if (!succeeded && activeSupersededAutomatic_) {
            if (explicit_) {
                supersededAutomatic_ = true;
            } else if (!activeEdited_) {
                deferredDocument_ = active_->document;
                automatic_ = false;
                pendingDocument_ = 0;
            }
        }
        active_.reset();
        activeSupersededAutomatic_ = activeEdited_ = activeDiscarded_ = false;
        return true;
    }

    void DocumentEdited(std::uint64_t document)
    {
        if (active_ && active_->document == document) { activeEdited_ = true; }
        if (deferredDocument_ == document) { deferredDocument_ = 0; }
    }

    void DiscardDeferred(std::uint64_t document)
    {
        if (deferredDocument_ == document) { deferredDocument_ = 0; }
    }

    // Drop unsent intents without releasing a running operation's slot.
    void DiscardDocument(std::uint64_t document)
    {
        if (pendingDocument_ == document) {
            pendingDocument_ = 0;
            explicit_ = automatic_ = supersededAutomatic_ = false;
        }
        if (deferredDocument_ == document) { deferredDocument_ = 0; }
        if (active_ && active_->document == document) {
            activeSupersededAutomatic_ = false;
            activeDiscarded_ = true;
        }
    }

private:
    std::optional<DocumentSaveTicket> active_;
    std::shared_ptr<const DocumentSaveTicketOwner> owner_ = std::make_shared<DocumentSaveTicketOwner>();
    std::uint64_t pendingDocument_ = 0;
    std::uint64_t deferredDocument_ = 0;
    std::uint64_t serial_ = 0;
    bool explicit_ = false;
    bool automatic_ = false;
    bool supersededAutomatic_ = false;
    bool activeSupersededAutomatic_ = false;
    bool activeEdited_ = false;
    bool activeDiscarded_ = false;
};
