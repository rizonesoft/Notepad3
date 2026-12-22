#include <catch_amalgamated.hpp>
#include "TargetVersion.h"
#include <windows.h>
#include <process.h>

[[maybe_unused]] static uintptr_t __cdecl RedirectedThread(void*, unsigned, _beginthreadex_proc_type,
                                                            void*, unsigned, unsigned*) noexcept
{
    return 0;
}
[[maybe_unused]] static DWORD WINAPI RedirectedWait(DWORD, const HANDLE*, BOOL, DWORD) noexcept
{
    return WAIT_FAILED;
}
#define _beginthreadex RedirectedThread
#define WaitForMultipleObjects RedirectedWait
#include "DocumentSaveCoordinator.h"
#include "DocumentSaveNotification.h"
#include "DocumentSaveRecovery.h"
#undef WaitForMultipleObjects
#undef _beginthreadex
#include "Helpers.h"
#include <atomic>
#include <memory>

namespace {

struct FakePostState {
    HandlePtr attempted = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr posted = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    std::atomic<int> attempts{ 0 };
    std::atomic<int> failures{ 0 };
    std::atomic<WPARAM> wParam{ 0 };
    std::atomic<LPARAM> lParam{ 0 };
};

BOOL FakePost(HWND hwnd, UINT, WPARAM wParam, LPARAM lParam) noexcept
{
    auto& state = *reinterpret_cast<FakePostState*>(hwnd);
    int const attempt = ++state.attempts;
    SetEvent(state.attempted.get());
    if (attempt <= state.failures) {
        SetLastError(ERROR_NOT_ENOUGH_QUOTA);
        return FALSE;
    }
    state.wParam = wParam;
    state.lParam = lParam;
    SetEvent(state.posted.get());
    return TRUE;
}

struct SaveState {
    HandlePtr entered = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr release = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    std::atomic<DWORD> waitResult{ WAIT_FAILED };
};

struct BlockingSave : DocumentSaveWork {
    explicit BlockingSave(std::shared_ptr<SaveState> state) : state(std::move(state)) {}
    void Execute() noexcept override
    {
        SetEvent(state->entered.get());
        state->waitResult = WaitForSingleObject(state->release.get(), 10000);
    }
    std::shared_ptr<SaveState> state;
};

struct SaveFixture {
    std::shared_ptr<SaveState> state = std::make_shared<SaveState>();
    DocumentSaveCoordinator coordinator;
    ~SaveFixture()
    {
        if (state->release) { SetEvent(state->release.get()); }
        if (coordinator.CompletionHandle()) { WaitForSingleObject(coordinator.CompletionHandle(), 10000); }
    }
    DocumentSaveStartResult Start()
    {
        coordinator.Request(DocumentSaveKind::Explicit, 1);
        return coordinator.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
            return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(state));
        });
    }
};

struct NotificationFixture {
    FakePostState post;
    std::shared_ptr<DocumentSaveNotificationTarget> target =
        std::make_shared<DocumentSaveNotificationTarget>(reinterpret_cast<HWND>(&post), WM_APP + 71,
                                                          0xfedcba9876543210ULL, &FakePost);
    DocumentSaveCompletionNotifier notifier;
    ~NotificationFixture()
    {
        target->Stop();
        notifier.Cancel();
        if (notifier.CompletionHandle()) { WaitForSingleObject(notifier.CompletionHandle(), 10000); }
    }
};

struct PostRace {
    HandlePtr entered = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr release = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr stopStarted = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr stopFinished = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr postThread;
    HandlePtr stopThread;
    std::shared_ptr<DocumentSaveNotificationTarget> target;
    std::atomic<int> calls{ 0 };
    std::atomic<DWORD> postWait{ WAIT_FAILED };
    std::atomic<DocumentSavePostStatus> result{ DocumentSavePostStatus::Invalid };

    ~PostRace()
    {
        if (release) { SetEvent(release.get()); }
        if (postThread) { WaitForSingleObject(postThread.get(), 10000); }
        if (stopThread) { WaitForSingleObject(stopThread.get(), 10000); }
    }
};

struct SignalOnExit {
    HANDLE event;
    ~SignalOnExit() { if (event) { SetEvent(event); } }
};

BOOL BlockingPost(HWND hwnd, UINT, WPARAM, LPARAM) noexcept
{
    auto& race = *reinterpret_cast<PostRace*>(hwnd);
    ++race.calls;
    SetEvent(race.entered.get());
    race.postWait = WaitForSingleObject(race.release.get(), 10000);
    return TRUE;
}

unsigned __stdcall RunBlockingPost(void* parameter) noexcept
{
    auto& race = *static_cast<PostRace*>(parameter);
    race.result = race.target->Post().status;
    return 0;
}

unsigned __stdcall StopDuringPost(void* parameter) noexcept
{
    auto& race = *static_cast<PostRace*>(parameter);
    SetEvent(race.stopStarted.get());
    race.target->Stop();
    SetEvent(race.stopFinished.get());
    return 0;
}

uintptr_t FailNotificationThread(DocumentSaveCompletionNotifier::ThreadEntry, void*) noexcept
{
    errno = EAGAIN;
    return 0;
}

DWORD FailNotificationWait(DWORD, const HANDLE*, BOOL, DWORD) noexcept
{
    SetLastError(ERROR_INVALID_HANDLE);
    return WAIT_FAILED;
}

struct FakeRecoveryTimer {
    bool allow = true;
    bool allowStop = true;
    bool armed = false;
    int starts = 0;
    int stops = 0;
};

bool ArmRecoveryTimer(void* parameter, DWORD* error) noexcept
{
    auto& timer = *static_cast<FakeRecoveryTimer*>(parameter);
    ++timer.starts;
    if (!timer.allow) {
        *error = ERROR_NOT_ENOUGH_MEMORY;
        return false;
    }
    timer.armed = true;
    return true;
}

bool DisarmRecoveryTimer(void* parameter, DWORD* error) noexcept
{
    auto& timer = *static_cast<FakeRecoveryTimer*>(parameter);
    ++timer.stops;
    if (!timer.allowStop) {
        *error = ERROR_INVALID_HANDLE;
        return false;
    }
    timer.armed = false;
    return true;
}

DocumentSaveRecoveryTimer RecoveryTimer(FakeRecoveryTimer& timer) noexcept
{
    return { &timer, &ArmRecoveryTimer, &DisarmRecoveryTimer };
}

std::unique_ptr<DocumentSaveCompletionNotifier> MakeFailingNotifier() noexcept
{
    return std::unique_ptr<DocumentSaveCompletionNotifier>(
        new (std::nothrow) DocumentSaveCompletionNotifier(&FailNotificationThread));
}

std::unique_ptr<DocumentSaveCompletionNotifier> MakeFailingWaitNotifier() noexcept
{
    return std::unique_ptr<DocumentSaveCompletionNotifier>(
        new (std::nothrow) DocumentSaveCompletionNotifier(&FailNotificationWait));
}

std::unique_ptr<DocumentSaveCompletionNotifier> MakeNoNotifier() noexcept { return {}; }

HANDLE FailDuplicateCompletion(DocumentSaveCoordinator&) noexcept
{
    SetLastError(ERROR_TOO_MANY_OPEN_FILES);
    return nullptr;
}

HANDLE DuplicateCompletion(DocumentSaveCoordinator& coordinator) noexcept
{
    return coordinator.DuplicateCompletionHandle();
}

struct BlockedNotifierWait {
    HandlePtr entered = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr release = MakeHandlePtr(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HandlePtr thread;
    ~BlockedNotifierWait()
    {
        if (release) { SetEvent(release.get()); }
        if (thread) { WaitForSingleObject(thread.get(), 10000); }
    }
};

BlockedNotifierWait* blockedNotifierWait = nullptr;

DWORD WaitForBlockedNotifier(DWORD, const HANDLE*, BOOL, DWORD) noexcept
{
    SetEvent(blockedNotifierWait->entered.get());
    if (WaitForSingleObject(blockedNotifierWait->release.get(), 10000) == WAIT_OBJECT_0) {
        return WAIT_OBJECT_0;
    }
    return WAIT_FAILED;
}

std::unique_ptr<DocumentSaveCompletionNotifier> MakeBlockedWaitNotifier() noexcept
{
    return std::unique_ptr<DocumentSaveCompletionNotifier>(
        new (std::nothrow) DocumentSaveCompletionNotifier(&WaitForBlockedNotifier));
}

}

TEST_CASE("Completion messages reject a prior window lifetime", "[notepad3][documentsave][completionnotify]")
{
    FakePostState post;
    REQUIRE((post.attempted && post.posted));
    HWND const hwnd = reinterpret_cast<HWND>(&post);
    DocumentSaveNotificationTarget oldTarget(hwnd, WM_APP + 71, 0xfedcba9876543210ULL, &FakePost);
    auto const result = oldTarget.Post();
    REQUIRE(result.status == DocumentSavePostStatus::Posted);
    WPARAM const oldWParam = post.wParam;
    LPARAM const oldLParam = post.lParam;
    CHECK(oldTarget.Matches(oldWParam, oldLParam));
    oldTarget.Stop();
    CHECK_FALSE(oldTarget.Matches(oldWParam, oldLParam));
    CHECK(oldTarget.Post().status == DocumentSavePostStatus::Stopped);

    DocumentSaveNotificationTarget newTarget(hwnd, WM_APP + 71, 0x1234567887654321ULL, &FakePost);
    CHECK_FALSE(newTarget.Matches(oldWParam, oldLParam));
    REQUIRE(newTarget.Post().status == DocumentSavePostStatus::Posted);
    CHECK(newTarget.Matches(post.wParam, post.lParam));
}

TEST_CASE("An invalid completion target cannot post or match a message", "[notepad3][documentsave][completionnotify]")
{
    FakePostState post;
    DocumentSaveNotificationTarget target(reinterpret_cast<HWND>(&post), WM_APP + 71, 0, &FakePost);
    auto const result = target.Post();
    CHECK(result.status == DocumentSavePostStatus::Invalid);
    CHECK(result.error == ERROR_INVALID_PARAMETER);
    CHECK_FALSE(target.Matches(0, 0));
    CHECK(post.attempts == 0);
}

TEST_CASE("Stopping a completion target synchronizes with an in-flight post", "[notepad3][documentsave][completionnotify]")
{
    PostRace race;
    REQUIRE((race.entered && race.release && race.stopStarted && race.stopFinished));
    race.target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&race), WM_APP + 71, 1, &BlockingPost);
    race.postThread = MakeHandlePtr(reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, RunBlockingPost, &race, 0, nullptr)));
    REQUIRE(race.postThread);
    REQUIRE(WaitForSingleObject(race.entered.get(), 5000) == WAIT_OBJECT_0);
    race.stopThread = MakeHandlePtr(reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, StopDuringPost, &race, 0, nullptr)));
    REQUIRE(race.stopThread);
    REQUIRE(WaitForSingleObject(race.stopStarted.get(), 5000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(race.stopFinished.get(), 0) == WAIT_TIMEOUT);
    REQUIRE(SetEvent(race.release.get()));
    REQUIRE(WaitForSingleObject(race.postThread.get(), 5000) == WAIT_OBJECT_0);
    REQUIRE(WaitForSingleObject(race.stopThread.get(), 5000) == WAIT_OBJECT_0);
    CHECK(race.postWait == WAIT_OBJECT_0);
    CHECK(race.result == DocumentSavePostStatus::Posted);
    CHECK(race.target->Post().status == DocumentSavePostStatus::Stopped);
    CHECK(race.calls == 1);
}

TEST_CASE("A stale completion wakeup cannot acknowledge the next save", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    DocumentSaveNotificationTarget target(reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    REQUIRE((save.state->entered && save.state->release && post.attempted && post.posted));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(target.Post().status == DocumentSavePostStatus::Posted);
    WPARAM const oldWParam = post.wParam;
    LPARAM const oldLParam = post.lParam;
    DocumentSaveCompletion first;
    REQUIRE(save.coordinator.Collect(first) == DocumentSaveCollect::Completed);
    REQUIRE(save.coordinator.Acknowledge(first.ticket, true));

    REQUIRE(ResetEvent(save.state->entered.get()));
    REQUIRE(ResetEvent(save.state->release.get()));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    CHECK(target.Matches(oldWParam, oldLParam));
    DocumentSaveCompletion second;
    CHECK(save.coordinator.Collect(second) == DocumentSaveCollect::Pending);
    CHECK_FALSE(save.coordinator.Acknowledge(first.ticket, true));
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(save.coordinator.Collect(second) == DocumentSaveCollect::Completed);
    CHECK_FALSE(save.coordinator.CanApply(first.ticket));
    CHECK(save.coordinator.CanApply(second.ticket));
    CHECK(save.coordinator.Acknowledge(second.ticket, true));
}

TEST_CASE("A completion notifier waits for worker exit and retries failed posts", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    NotificationFixture notification;
    REQUIRE((save.state->entered && save.state->release && notification.post.attempted && notification.post.posted));
    notification.post.failures = 1;
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notification.notifier.Start(raw, notification.target, 10);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    CHECK(raw == nullptr);
    CHECK(WaitForSingleObject(notification.post.attempted.get(), 0) == WAIT_TIMEOUT);
    DocumentSaveCompletion result;
    CHECK(save.coordinator.Collect(result) == DocumentSaveCollect::Pending);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(notification.post.posted.get(), 5000) == WAIT_OBJECT_0);
    REQUIRE(WaitForSingleObject(notification.notifier.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(notification.post.attempts == 2);
    CHECK(notification.notifier.Status() == DocumentSaveNotifierStatus::Posted);
    CHECK(notification.notifier.LastError() == ERROR_NOT_ENOUGH_QUOTA);
    CHECK(notification.target->Matches(notification.post.wParam, notification.post.lParam));
    REQUIRE(save.coordinator.Collect(result) == DocumentSaveCollect::Completed);
    CHECK(save.coordinator.Acknowledge(result.ticket, true));
}

TEST_CASE("A completion notifier stops without posting after its target closes", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    NotificationFixture notification;
    REQUIRE((save.state->entered && save.state->release && notification.post.attempted && notification.post.posted));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notification.notifier.Start(raw, notification.target, 10);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    notification.target->Stop();
    notification.notifier.Cancel();
    REQUIRE(WaitForSingleObject(notification.notifier.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(notification.post.attempts == 0);
    CHECK(notification.notifier.Status() == DocumentSaveNotifierStatus::Canceled);
}

TEST_CASE("A stopped target drops a late completion without a post", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    NotificationFixture notification;
    REQUIRE((save.state->entered && save.state->release && notification.post.attempted && notification.post.posted));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notification.notifier.Start(raw, notification.target, 10);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    notification.target->Stop();
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(notification.notifier.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(notification.notifier.Status() == DocumentSaveNotifierStatus::TargetStopped);
    CHECK(notification.post.attempts == 0);
}

TEST_CASE("Closing a completion target cancels failed-post retries", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    NotificationFixture notification;
    REQUIRE((save.state->entered && save.state->release && notification.post.attempted && notification.post.posted));
    notification.post.failures = 100000;
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notification.notifier.Start(raw, notification.target, 60000);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(notification.post.attempted.get(), 5000) == WAIT_OBJECT_0);
    notification.target->Stop();
    notification.notifier.Cancel();
    REQUIRE(WaitForSingleObject(notification.notifier.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(notification.post.attempts == 1);
    CHECK(WaitForSingleObject(notification.post.posted.get(), 0) == WAIT_TIMEOUT);
    CHECK(notification.notifier.Status() == DocumentSaveNotifierStatus::Canceled);
}

TEST_CASE("Destroying a notifier cancels its wait without stopping the save", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    auto notifier = std::make_unique<DocumentSaveCompletionNotifier>();
    REQUIRE((save.state->entered && save.state->release && post.attempted && post.posted));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notifier->Start(raw, target, 10);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    HANDLE duplicate = nullptr;
    BOOL const duplicated = DuplicateHandle(GetCurrentProcess(), notifier->CompletionHandle(), GetCurrentProcess(),
                                            &duplicate, SYNCHRONIZE, FALSE, 0);
    auto observer = MakeHandlePtr(duplicate);
    REQUIRE(duplicated);
    target->Stop();
    notifier.reset();
    REQUIRE(WaitForSingleObject(observer.get(), 5000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(save.coordinator.CompletionHandle(), 0) == WAIT_TIMEOUT);
    CHECK(post.attempts == 0);
}

TEST_CASE("A failed notification-thread start retains the completion handle", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionNotifier notifier(&FailNotificationThread);
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const result = notifier.Start(raw, target, 10);
    CHECK(result.status == DocumentSaveNotifierStart::ThreadFailure);
    CHECK(result.error == EAGAIN);
    CHECK(raw == completion.get());
    CHECK(WaitForSingleObject(raw, 0) == WAIT_TIMEOUT);
}

TEST_CASE("Invalid notifier requests retain the completion handle", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    NotificationFixture notification;
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    CHECK(notification.notifier.Start(raw, notification.target, 0).status == DocumentSaveNotifierStart::Invalid);
    CHECK(notification.notifier.Start(raw, notification.target, INFINITE).status == DocumentSaveNotifierStart::Invalid);
    CHECK(raw == completion.get());
    CHECK(notification.notifier.Status() == DocumentSaveNotifierStatus::Empty);
}

TEST_CASE("A failed notifier wait leaves the save and its gate active", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionNotifier notifier(&FailNotificationWait);
    REQUIRE((save.state->entered && save.state->release));
    REQUIRE(save.Start().status == DocumentSaveStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    auto completion = MakeHandlePtr(save.coordinator.DuplicateCompletionHandle());
    REQUIRE(completion);
    HANDLE raw = completion.get();
    auto const started = notifier.Start(raw, target, 10);
    if (!raw) { completion.release(); }
    REQUIRE(started.status == DocumentSaveNotifierStart::Started);
    REQUIRE(WaitForSingleObject(notifier.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(notifier.Status() == DocumentSaveNotifierStatus::WaitFailure);
    CHECK(notifier.LastError() == ERROR_INVALID_HANDLE);
    CHECK(post.attempts == 0);
    DocumentSaveCompletion result;
    CHECK(save.coordinator.Collect(result) == DocumentSaveCollect::Pending);
    CHECK(save.coordinator.StartNext([](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return {};
    }).status == DocumentSaveStart::Busy);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(save.coordinator.Collect(result) == DocumentSaveCollect::Completed);
    CHECK(save.coordinator.Acknowledge(result.ticket, true));
}

TEST_CASE("Recovery timer failure prevents starting a save", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    timer.allow = false;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    int preparations = 0;
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++preparations;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    };
    auto const failed = recovery.StartNext(factory);
    CHECK(failed.status == DocumentSaveRecoveryStart::TimerFailure);
    CHECK(failed.error == ERROR_NOT_ENOUGH_MEMORY);
    CHECK(preparations == 0);
    CHECK(save.coordinator.CompletionHandle() == nullptr);
    CHECK_FALSE(timer.armed);
    timer.allow = true;
    REQUIRE(recovery.StartNext(factory).status == DocumentSaveRecoveryStart::Started);
    CHECK(preparations == 1);
    CHECK(timer.armed);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK_FALSE(timer.armed);
    CHECK(recovery.Acknowledge(completion.ticket, true));
}

TEST_CASE("Recovery polling collects saves when notifier startup fails", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer), &MakeFailingNotifier);
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    };
    auto const started = recovery.StartNext(factory);
    REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
    CHECK(started.notification == DocumentSaveRecoveryNotification::StartFailed);
    CHECK(started.notifier.status == DocumentSaveNotifierStart::ThreadFailure);
    CHECK(timer.armed);
    CHECK_FALSE(recovery.RetryTimerDisarm());
    CHECK(timer.armed);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    CHECK(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Pending);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK_FALSE(timer.armed);
    CHECK(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::AwaitingAcknowledgment);
    CHECK(recovery.Acknowledge(completion.ticket, true));
    CHECK(timer.stops == 1);
}

TEST_CASE("Recovery polling survives duplicate-handle and notifier-wait failures", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    SECTION("Handle duplication fails") {
        DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer), nullptr, &FailDuplicateCompletion);
        REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
            return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
        });
        REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
        CHECK(started.notification == DocumentSaveRecoveryNotification::DuplicateFailed);
        CHECK(started.error == ERROR_TOO_MANY_OPEN_FILES);
        REQUIRE(SetEvent(save.state->release.get()));
        REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
        DocumentSaveCompletion completion;
        REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
        CHECK(recovery.Acknowledge(completion.ticket, true));
    }
    SECTION("The notifier wait fails") {
        DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer), &MakeFailingWaitNotifier);
        REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
            return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
        });
        REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
        REQUIRE(started.notification == DocumentSaveRecoveryNotification::Attached);
        REQUIRE(WaitForSingleObject(recovery.NotifierHandle(), 5000) == WAIT_OBJECT_0);
        CHECK(recovery.NotifierStatus() == DocumentSaveNotifierStatus::WaitFailure);
        REQUIRE(SetEvent(save.state->release.get()));
        REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
        DocumentSaveCompletion completion;
        REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
        CHECK(recovery.Acknowledge(completion.ticket, true));
    }
    SECTION("Notifier allocation fails") {
        DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer), &MakeNoNotifier);
        REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
            return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
        });
        REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
        CHECK(started.notification == DocumentSaveRecoveryNotification::AllocationFailed);
        REQUIRE(SetEvent(save.state->release.get()));
        REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
        DocumentSaveCompletion completion;
        REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
        CHECK(recovery.Acknowledge(completion.ticket, true));
    }
}

TEST_CASE("Closing during save preparation does not start a worker", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    SECTION("Timer stops normally") {}
    SECTION("Timer stop fails") { timer.allowStop = false; }
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        recovery.Stop();
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    });
    CHECK(started.status == DocumentSaveRecoveryStart::Closed);
    CHECK(save.coordinator.CompletionHandle() == nullptr);
    DWORD const expectedError = timer.allowStop ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
    CHECK(started.error == expectedError);
    CHECK(timer.armed == !timer.allowStop);
    CHECK(timer.stops == 1);
    timer.allowStop = true;
    CHECK(recovery.RetryTimerDisarm());
}

TEST_CASE("An unconfirmed timer stop prevents another save until repaired", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer), &MakeFailingNotifier);
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    int preparations = 0;
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        ++preparations;
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    };
    REQUIRE(recovery.StartNext(factory).status == DocumentSaveRecoveryStart::Started);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    timer.allowStop = false;
    DocumentSaveCompletion completion;
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK(recovery.TimerError() == ERROR_INVALID_HANDLE);
    REQUIRE(recovery.Acknowledge(completion.ticket, true));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const blocked = recovery.StartNext(factory);
    CHECK(blocked.status == DocumentSaveRecoveryStart::TimerFailure);
    CHECK(blocked.error == ERROR_INVALID_HANDLE);
    CHECK(preparations == 1);
    timer.allowStop = true;
    REQUIRE(recovery.RetryTimerDisarm());
    CHECK_FALSE(timer.armed);
    REQUIRE(recovery.StartNext(factory).status == DocumentSaveRecoveryStart::Started);
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK(recovery.Acknowledge(completion.ticket, true));
}

TEST_CASE("A failed timer stop is reported when no save starts", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    timer.allowStop = false;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    auto const factory = [](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> { return {}; };
    auto const result = recovery.StartNext(factory);
    CHECK(result.status == DocumentSaveRecoveryStart::NotStarted);
    CHECK(result.operation.status == DocumentSaveStart::NoPending);
    CHECK(result.error == ERROR_INVALID_HANDLE);
    CHECK(recovery.TimerError() == ERROR_INVALID_HANDLE);
    CHECK(recovery.StartNext(factory).status == DocumentSaveRecoveryStart::TimerFailure);
    timer.allowStop = true;
    REQUIRE(recovery.RetryTimerDisarm());
    CHECK_FALSE(timer.armed);
    CHECK(recovery.StartNext(factory).status == DocumentSaveRecoveryStart::NotStarted);
}

TEST_CASE("Recovery handles stale and early messages without losing the timer", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 0x1234567887654321ULL, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    REQUIRE((save.state->entered && save.state->release && post.posted));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    });
    REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
    REQUIRE(started.notification == DocumentSaveRecoveryNotification::Attached);
    REQUIRE(target->Post().status == DocumentSavePostStatus::Posted);
    WPARAM const wParam = post.wParam;
    LPARAM const lParam = post.lParam;
    DocumentSaveCompletion completion;
    CHECK(recovery.OnMessage(wParam + 1, lParam, completion) == DocumentSaveRecoveryCollect::Ignored);
    CHECK(recovery.OnMessage(wParam, lParam, completion) == DocumentSaveRecoveryCollect::Pending);
    CHECK(timer.armed);
    REQUIRE(ResetEvent(post.posted.get()));
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(post.posted.get(), 5000) == WAIT_OBJECT_0);
    REQUIRE(recovery.OnMessage(wParam, lParam, completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK_FALSE(timer.armed);
    CHECK(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::AwaitingAcknowledgment);
    CHECK(recovery.Acknowledge(completion.ticket, true));
    recovery.Stop();
    CHECK(recovery.OnMessage(wParam, lParam, completion) == DocumentSaveRecoveryCollect::Closed);
}

TEST_CASE("A pending old notifier does not spawn another notifier", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    PostRace race;
    FakeRecoveryTimer timer;
    REQUIRE((save.state->entered && save.state->release && race.entered && race.release));
    race.target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&race), WM_APP + 71, 1, &BlockingPost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, race.target, RecoveryTimer(timer));
    SignalOnExit unblock{ race.release.get() };
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    };
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const first = recovery.StartNext(factory);
    REQUIRE(first.status == DocumentSaveRecoveryStart::Started);
    REQUIRE(first.notification == DocumentSaveRecoveryNotification::Attached);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(race.entered.get(), 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    REQUIRE(recovery.Acknowledge(completion.ticket, true));
    REQUIRE(ResetEvent(save.state->entered.get()));
    REQUIRE(ResetEvent(save.state->release.get()));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const second = recovery.StartNext(factory);
    REQUIRE(second.status == DocumentSaveRecoveryStart::Started);
    CHECK(second.notification == DocumentSaveRecoveryNotification::PreviousNotifierPending);
    CHECK(timer.armed);
    CHECK(race.calls == 1);
    REQUIRE(SetEvent(race.release.get()));
    REQUIRE(WaitForSingleObject(recovery.NotifierHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK(recovery.Acknowledge(completion.ticket, true));
    CHECK(race.calls == 1);
}

TEST_CASE("A shared notifier slot survives a window lifetime", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    BlockedNotifierWait blocked;
    blockedNotifierWait = &blocked;
    FakePostState firstPost;
    FakePostState secondPost;
    FakeRecoveryTimer firstTimer;
    FakeRecoveryTimer secondTimer;
    auto const slot = std::make_shared<DocumentSaveNotificationSlot>();
    auto const firstTarget = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&firstPost), WM_APP + 71, 1, &FakePost);
    auto const secondTarget = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&secondPost), WM_APP + 71, 2, &FakePost);
    REQUIRE((blocked.entered && blocked.release && save.state->release));
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    };
    {
        DocumentSaveCompletionRecovery first(save.coordinator, firstTarget, RecoveryTimer(firstTimer),
                                             &MakeBlockedWaitNotifier, &DuplicateCompletion, slot);
        REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
        auto const started = first.StartNext(factory);
        REQUIRE(started.notification == DocumentSaveRecoveryNotification::Attached);
        HANDLE duplicate = nullptr;
        BOOL const duplicated = DuplicateHandle(GetCurrentProcess(), first.NotifierHandle(), GetCurrentProcess(),
                                                &duplicate, SYNCHRONIZE, FALSE, 0);
        if (!duplicated) {
            SetEvent(blocked.release.get());
            WaitForSingleObject(first.NotifierHandle(), 10000);
        }
        REQUIRE(duplicated);
        blocked.thread = MakeHandlePtr(duplicate);
        REQUIRE(WaitForSingleObject(blocked.entered.get(), 5000) == WAIT_OBJECT_0);
        REQUIRE(SetEvent(save.state->release.get()));
        REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
        DocumentSaveCompletion completion;
        REQUIRE(first.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
        REQUIRE(first.Acknowledge(completion.ticket, true));
    }
    DocumentSaveCompletionRecovery second(save.coordinator, secondTarget, RecoveryTimer(secondTimer),
                                          nullptr, &DuplicateCompletion, slot);
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const pending = second.StartNext(factory);
    REQUIRE(pending.status == DocumentSaveRecoveryStart::Started);
    CHECK(pending.notification == DocumentSaveRecoveryNotification::PreviousNotifierPending);
    CHECK(second.NotifierHandle() == nullptr);
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(second.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    REQUIRE(second.Acknowledge(completion.ticket, true));
    REQUIRE(SetEvent(blocked.release.get()));
    REQUIRE(WaitForSingleObject(blocked.thread.get(), 5000) == WAIT_OBJECT_0);
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const resumed = second.StartNext(factory);
    REQUIRE(resumed.status == DocumentSaveRecoveryStart::Started);
    CHECK(resumed.notification == DocumentSaveRecoveryNotification::Attached);
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    REQUIRE(second.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    CHECK(second.Acknowledge(completion.ticket, true));
    CHECK(firstPost.attempts == 0);
}

TEST_CASE("Recovery polling cancels repeated post failures after collection", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    post.failures = 100000;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    REQUIRE((save.state->release && post.attempted && post.posted));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    });
    REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
    REQUIRE(started.notification == DocumentSaveRecoveryNotification::Attached);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(post.attempted.get(), 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Completed);
    REQUIRE(WaitForSingleObject(recovery.NotifierHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(recovery.NotifierStatus() == DocumentSaveNotifierStatus::Canceled);
    CHECK(WaitForSingleObject(post.posted.get(), 0) == WAIT_TIMEOUT);
    CHECK(recovery.Acknowledge(completion.ticket, true));
}

TEST_CASE("Stopping recovery does not wait for a blocked save", "[notepad3][documentsave][completionnotify]")
{
    SaveFixture save;
    FakePostState post;
    FakeRecoveryTimer timer;
    auto const target = std::make_shared<DocumentSaveNotificationTarget>(
        reinterpret_cast<HWND>(&post), WM_APP + 71, 1, &FakePost);
    DocumentSaveCompletionRecovery recovery(save.coordinator, target, RecoveryTimer(timer));
    REQUIRE((save.state->entered && save.state->release));
    REQUIRE(save.coordinator.Request(DocumentSaveKind::Explicit, 1) == DocumentSaveRequest::Queued);
    auto const started = recovery.StartNext([&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) BlockingSave(save.state));
    });
    REQUIRE(started.status == DocumentSaveRecoveryStart::Started);
    REQUIRE(WaitForSingleObject(save.state->entered.get(), 5000) == WAIT_OBJECT_0);
    recovery.Stop();
    CHECK_FALSE(timer.armed);
    CHECK(WaitForSingleObject(save.coordinator.CompletionHandle(), 0) == WAIT_TIMEOUT);
    DocumentSaveCompletion completion;
    CHECK(recovery.OnTimer(completion) == DocumentSaveRecoveryCollect::Closed);
    REQUIRE(SetEvent(save.state->release.get()));
    REQUIRE(WaitForSingleObject(save.coordinator.CompletionHandle(), 5000) == WAIT_OBJECT_0);
    CHECK(save.coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    CHECK_FALSE(recovery.Acknowledge(completion.ticket, true));
    CHECK(save.coordinator.Acknowledge(completion.ticket, false));
}
