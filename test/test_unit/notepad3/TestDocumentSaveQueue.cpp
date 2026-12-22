#include "DocumentSaveQueue.h"
#include <catch_amalgamated.hpp>
#include <atomic>
#include <memory>
#include <thread>
#include <windows.h>

TEST_CASE("A pending explicit save supersedes autosave requests", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    CHECK(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    for (int i = 0; i < 100; ++i) {
        CHECK(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Coalesced);
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    }
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(next->kind == DocumentSaveKind::Explicit);
    CHECK(next->document == 1);
    CHECK(queue.Finish(*next, true));
    CHECK_FALSE(queue.StartNext());
}

TEST_CASE("A save keeps its slot until the operation actually finishes", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);

    std::unique_ptr<void, decltype(&CloseHandle)> const started(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    std::unique_ptr<void, decltype(&CloseHandle)> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE((started && release));
    std::atomic<bool> finished = false;
    std::thread worker([&] {
        SetEvent(started.get());
        WaitForSingleObject(release.get(), 10000);
        finished = true;
    });
    bool const blocked = WaitForSingleObject(started.get(), 5000) == WAIT_OBJECT_0;
    auto stale = *first;
    ++stale.serial;
    bool const staleRejected = !queue.Finish(stale, true);
    queue.DocumentEdited(1);
    auto const request = queue.Request(DocumentSaveKind::Automatic, 1);
    bool const didNotStart = !queue.StartNext();
    bool const stillBlocked = !finished;
    SetEvent(release.get());
    worker.join();

    REQUIRE(blocked);
    CHECK(stillBlocked);
    CHECK(staleRejected);
    CHECK(request == DocumentSaveRequest::Queued);
    CHECK(didNotStart);
    REQUIRE(queue.Finish(*first, true));
    auto const second = queue.StartNext();
    REQUIRE(second);
    CHECK(second->kind == DocumentSaveKind::Automatic);
    CHECK(second->serial != first->serial);
    CHECK_FALSE(queue.Finish(*first, true));
    CHECK(queue.Finish(*second, true));
}

TEST_CASE("Save requests cannot be transferred to another document", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    CHECK(queue.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Busy);
    auto const first = queue.StartNext();
    REQUIRE(first);
    CHECK(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Busy);
    REQUIRE(queue.Finish(*first, true));
    CHECK(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
    auto const second = queue.StartNext();
    REQUIRE(second);
    CHECK(second->document == 2);
    CHECK(queue.Finish(*second, true));
}

TEST_CASE("A ticket from another queue cannot finish an active save", "[notepad3][documentsave]")
{
    DocumentSaveQueue first;
    DocumentSaveQueue second;
    REQUIRE(first.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(second.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const firstTicket = first.StartNext();
    auto const secondTicket = second.StartNext();
    REQUIRE(firstTicket);
    REQUIRE(secondTicket);
    REQUIRE(firstTicket->serial == secondTicket->serial);
    CHECK_FALSE(second.Finish(*firstTicket, true));
    CHECK(second.Finish(*secondTicket, true));
    CHECK(first.Finish(*firstTicket, true));
}

TEST_CASE("Discarding a document removes its pending and deferred save intents", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    SECTION("Pending intents")
    {
        REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        queue.DiscardDocument(2);
        CHECK(queue.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Busy);
        queue.DiscardDocument(1);
        REQUIRE(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
        auto const next = queue.StartNext();
        REQUIRE(next);
        CHECK(next->document == 2);
        CHECK(queue.Finish(*next, true));
    }
    SECTION("Deferred intent")
    {
        REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
        REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const first = queue.StartNext();
        REQUIRE(first);
        REQUIRE(queue.Finish(*first, false));
        queue.DiscardDocument(1);
        REQUIRE(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
        auto const next = queue.StartNext();
        REQUIRE(next);
        CHECK(next->document == 2);
        CHECK(queue.Finish(*next, true));
    }
}

TEST_CASE("Discarding a document retains its running save slot until completion", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);

    queue.DiscardDocument(1);
    CHECK(queue.Request(DocumentSaveKind::Explicit, 2) == DocumentSaveRequest::Busy);
    CHECK_FALSE(queue.StartNext());
    auto stale = *first;
    ++stale.serial;
    CHECK_FALSE(queue.Finish(stale, false));
    REQUIRE(queue.Finish(*first, false));
    CHECK_FALSE(queue.StartNext());
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(next->document == 2);
    CHECK(queue.Finish(*next, true));
}

TEST_CASE("A discarded document cannot enqueue more saves while its write finishes", "[notepad3][documentsave]")
{
    bool const succeeded = GENERATE(false, true);
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    queue.DiscardDocument(1);
    SECTION("A stale autosave tick")
    {
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Busy);
    }
    SECTION("A stale explicit save")
    {
        CHECK(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Busy);
    }
    REQUIRE(queue.Finish(*first, succeeded));
    CHECK_FALSE(queue.StartNext());
    CHECK(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(next->document == 2);
    CHECK(queue.Finish(*next, true));
}

TEST_CASE("A failed explicit save defers its superseded autosave", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    REQUIRE(queue.Finish(*first, false));
    CHECK_FALSE(queue.StartNext());
    CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
    CHECK(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Busy);

    SECTION("A new edit rearms autosave")
    {
        queue.DocumentEdited(1);
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    }
    SECTION("An explicit retry fails again")
    {
        REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const retry = queue.StartNext();
        REQUIRE(retry);
        REQUIRE(queue.Finish(*retry, false));
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
        queue.DiscardDeferred(1);
        CHECK(queue.Request(DocumentSaveKind::Automatic, 2) == DocumentSaveRequest::Queued);
    }
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(queue.Finish(*next, true));
}

TEST_CASE("An edit during a failed save can schedule a new autosave", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    queue.DocumentEdited(1);
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Finish(*first, false));
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(next->kind == DocumentSaveKind::Automatic);
    CHECK(queue.Finish(*next, true));
}

TEST_CASE("Autosave during an unchanged explicit save follows that save's outcome", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);

    SECTION("A successful save covers the autosave")
    {
        REQUIRE(queue.Finish(*first, true));
        CHECK_FALSE(queue.StartNext());
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    }
    SECTION("A failed save defers the autosave")
    {
        REQUIRE(queue.Finish(*first, false));
        CHECK_FALSE(queue.StartNext());
        CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
    }
}

TEST_CASE("An edit rearms an autosave superseded by an in-flight explicit save", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    queue.DocumentEdited(1);
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Finish(*first, false));
    auto const next = queue.StartNext();
    REQUIRE(next);
    CHECK(next->kind == DocumentSaveKind::Automatic);
    CHECK(queue.Finish(*next, true));
}

TEST_CASE("A timer tick during a failed save does not bypass deferral", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Coalesced);
    REQUIRE(queue.Finish(*first, false));
    CHECK_FALSE(queue.StartNext());
    CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
}

TEST_CASE("A queued retry preserves a superseded autosave across failures", "[notepad3][documentsave]")
{
    DocumentSaveQueue queue;
    REQUIRE(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = queue.StartNext();
    REQUIRE(first);
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    REQUIRE(queue.Finish(*first, false));
    auto const retry = queue.StartNext();
    REQUIRE(retry);
    REQUIRE(queue.Finish(*retry, false));
    CHECK_FALSE(queue.StartNext());
    CHECK(queue.Request(DocumentSaveKind::Automatic, 1) == DocumentSaveRequest::Deferred);
}
