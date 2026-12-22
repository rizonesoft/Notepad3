#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <exception>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace {

DWORD const BaselineChanged = WAIT_OBJECT_0 + 1;
DWORD const DirectoryChanged = WAIT_OBJECT_0 + 2;

// A watched file of 10 bytes in a directory of its own, for a main window that is a message-only window. The
// observer of a started watch runs on the test's thread when the test asks, or at the end, after the watch stopped.
class WatchFixture {
public:
    using Step = std::function<DWORD()>;

    WatchFixture()
        : directory(L"np3-watch-"), file(directory.path / L"watched.txt"),
          main(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr)),
          previousWatching(FileWatching), previousTerminate(std::get_terminate())
    {
        REQUIRE(main);
        Globals.hwndMain = main;
        Paths.CurrentFile = file.wstring();
        Write(10);
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_INDICATORSILENT;
        FileWatching.FileCheckInterval = 500;
        FileWatching.MonitoringLog = false;
        FileWatching.LogRotateRetryCount = 0;
        Settings2.FileWatchingMethod = FILE_WATCHING_METHOD::FWMTH_PUSH;
        scintilla.Install([](UINT, WPARAM, LPARAM) -> LRESULT { return 0; });
        Forget();
    }
    ~WatchFixture()
    {
        InstallFileWatching(false);
        app.onQuery = nullptr;
        while (observed < app.threads.size()) { Observe(); } // cancelled: each ends without waiting
        Forget();
        FileWatching = previousWatching;
        std::set_terminate(previousTerminate);
        DestroyWindow(main);
    }
    WatchFixture(const WatchFixture&) = delete;
    WatchFixture& operator=(const WatchFixture&) = delete;

    void Write(size_t size) const { std::ofstream(file, std::ios::binary | std::ios::trunc) << std::string(size, 'x'); }
    void Remove() const { REQUIRE(std::filesystem::remove(file)); }

    // Runs the observer of the next started watch: each of its waits runs the next step, which returns the wait's
    // result; a wait after the last step is cancelled. Returns the observer's exit code. The observer is noexcept: a
    // step's failed REQUIRE cancels it and is rethrown after it.
    unsigned Observe(std::vector<Step> const& steps = {})
    {
        auto const observer = TakeObserver();
        size_t next = 0;
        std::exception_ptr failure;
        app.onWait = [&](DWORD count, HANDLE const* handles, DWORD timeout) -> DWORD {
            waitHandles.assign(handles, handles + count);
            waitTimeout = timeout;
            if (failure || next == steps.size()) { return WAIT_OBJECT_0; }
            try {
                return steps[next++]();
            } catch (...) {
                failure = std::current_exception();
                return WAIT_OBJECT_0;
            }
        };
        unsigned const code = observer.proc(observer.parameter);
        std::set_terminate(previousTerminate); // the observer sets the product's, which opens a message box
        app.onWait = nullptr;
        if (failure) { std::rethrow_exception(failure); }
        CHECK(next == steps.size());
        return code;
    }

    AppFakes::Thread TakeObserver()
    {
        REQUIRE(observed < app.threads.size());
        return app.threads[observed++];
    }

    // Lets the observer's timeout pass, as a wait no event ends.
    DWORD Elapse() const
    {
        REQUIRE(waitTimeout != INFINITE);
        Sleep(waitTimeout);
        return WAIT_TIMEOUT;
    }

    // The messages posted to the main window since the last look.
    std::vector<MSG> Posted() const
    {
        std::vector<MSG> posted;
        MSG msg;
        while (PeekMessageW(&msg, main, 0, 0, PM_REMOVE)) { posted.push_back(msg); }
        return posted;
    }

    MSG PostedOnce() const
    {
        auto const posted = Posted();
        REQUIRE(posted.size() == 1);
        return posted.front();
    }

    void Send(UINT message, WPARAM wParam, LPARAM lParam) const { MainWndProc(main, message, wParam, lParam); }
    void Send(MSG const& msg) const { Send(msg.message, msg.wParam, msg.lParam); }

    void RunTimer(UINT_PTR id) const
    {
        REQUIRE(app.timers.count(id) == 1);
        app.timers.at(id).proc(main, WM_TIMER, id, 0);
    }

    bool SaveNeeded() const { return MainWndProc(main, WM_FATALRECOVERY, FATAL_RECOVERY_QUERY, 0) != 0; }

    TemporaryDirectory const directory;
    std::filesystem::path const file;
    HWND const main;
    std::vector<HANDLE> waitHandles;
    DWORD waitTimeout = 0;

private:
    // No baseline, change, deletion or forced save carries over between test cases.
    static void Forget()
    {
        s_fileWatch.hasBaseline = s_fileWatch.hasSeen = s_fileWatch.hasObservation = false;
        s_fileWatch.changed = s_fileWatch.deleted = s_fileWatch.notified = s_fileWatch.rearm = s_fileWatch.readOnly = false;
        SetSaveDone();
    }

    FILEWATCHING_T const previousWatching;
    std::terminate_handler const previousTerminate;
    size_t observed = 0;
};

bool IsCurrentChange(MSG const& msg)
{
    return msg.message == WM_FILECHANGEDNOTIFY && msg.wParam == s_fileWatch.generation;
}

}

TEST_CASE("A posted file change is handled without querying on the window thread", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    SECTION("Silent indicator") {}
    SECTION("The user keeps the document")
    {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_MSGBOX;
        app.infoBoxAnswer = IDCANCEL;
    }
    InstallFileWatching(true);
    fixture.Observe({ [&] {
        fixture.Write(11);
        return DirectoryChanged;
    } });
    MSG const change = fixture.PostedOnce();
    REQUIRE(IsCurrentChange(change));

    bool queried = false;
    app.onQuery = [&] { queried = true; };
    fixture.Send(change);
    CHECK_FALSE(queried);
    CHECK(s_fileWatch.changed);
}

TEST_CASE("The atomic-save timer asks the watcher to query, not the window thread", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            REQUIRE(app.timers.count(ID_ATOMICSAVETIMER) == 1);
            bool queried = false;
            app.onQuery = [&] { queried = true; };
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            CHECK_FALSE(queried);
            app.onQuery = nullptr;
            return BaselineChanged;
        },
    });
}

TEST_CASE("An untagged file-change message does not query on the window thread", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    bool queried = false;
    app.onQuery = [&] { queried = true; };
    fixture.Send(WM_FILECHANGEDNOTIFY, 0, 0);
    CHECK_FALSE(queried);
    CHECK_FALSE(fixture.SaveNeeded());
}

TEST_CASE("A failed probe invalidates a posted observation until the file answers", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Write(11);
            return DirectoryChanged;
        },
        [&] {
            MSG const change = fixture.PostedOnce();
            REQUIRE(IsCurrentChange(change));
            app.queryError = ERROR_BAD_NETPATH;
            return DirectoryChanged;
        },
        [&] {
            MSG const change = { fixture.main, WM_FILECHANGEDNOTIFY, s_fileWatch.generation,
                                 static_cast<LPARAM>(s_fileWatch.baselineVersion) };
            bool queried = false;
            app.onQuery = [&] { queried = true; };
            fixture.Send(change);
            CHECK_FALSE(queried);
            CHECK(s_fileWatch.rearm);
            CHECK(fixture.Posted().empty());
            app.onQuery = nullptr;
            app.queryError = ERROR_SUCCESS;
            return DirectoryChanged;
        },
    });
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A change dropped during a wait is posted again without a further directory change", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Write(11);
            return DirectoryChanged;
        },
        [&] {
            app.waitingForFileJob = true;
            fixture.Send(fixture.PostedOnce());
            app.waitingForFileJob = false;
            CHECK(fixture.waitTimeout == INFINITE);
            REQUIRE(fixture.waitHandles.size() > 1);
            CHECK(WaitForSingleObject(fixture.waitHandles[1], 0) == WAIT_TIMEOUT); // paced: the wait may go on
            fixture.RunTimer(ID_WATCHTIMER);
            CHECK(app.timers.count(ID_WATCHTIMER) == 0);
            CHECK(WaitForSingleObject(fixture.waitHandles[1], 0) == WAIT_OBJECT_0);
            return BaselineChanged;
        },
    });
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A change dialog does not apply an invalidated observation", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_MSGBOX;
    app.infoBoxAnswer = IDCANCEL;
    InstallFileWatching(true);
    fixture.Observe({ [&] {
        fixture.Write(11);
        return DirectoryChanged;
    } });
    MSG const change = fixture.PostedOnce();
    app.onInfoBox = [] {
        AcquireSRWLockExclusive(&s_fileWatch.lock);
        s_fileWatch.hasObservation = false;
        ReleaseSRWLockExclusive(&s_fileWatch.lock);
    };
    fixture.Send(change);
    CHECK(FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_MSGBOX);
    CHECK_FALSE(fixture.SaveNeeded());
    CHECK(s_fileWatch.rearm);
}

TEST_CASE("A watch posts a change once, and again after a further write", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Write(11);
            return DirectoryChanged;
        },
        [&] {
            CHECK(IsCurrentChange(fixture.PostedOnce()));
            CHECK(s_fileWatch.changed);
            return DirectoryChanged;
        },
        [&] {
            CHECK(fixture.Posted().empty());
            fixture.Write(12);
            return DirectoryChanged;
        },
    });
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A watch keeps the file and directory it started with", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    Paths.CurrentFile = L"C:\\Elsewhere\\other.txt";
    fixture.Observe({ [&] {
        fixture.Write(11);
        return DirectoryChanged;
    } });
    CHECK(app.watchedDirectories == std::vector<std::wstring>{ fixture.directory.path.wstring() });
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A watch posts a missing file as a deletion, also when it is missing as the watch starts", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    SECTION("Missing at the start") { fixture.Remove(); }
    SECTION("Deleted later") {}
    InstallFileWatching(true);
    fixture.Observe({ [&] {
        if (std::filesystem::exists(fixture.file)) { fixture.Remove(); }
        return DirectoryChanged;
    } });
    CHECK(IsCurrentChange(fixture.PostedOnce()));
    CHECK(s_fileWatch.changed);
    CHECK(s_fileWatch.deleted);
}

TEST_CASE("A watch reads a failed query as unknown, not as a deletion", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    bool deleted = false;
    SECTION("Of a file that exists") {}
    SECTION("Of a file reported deleted")
    {
        deleted = true;
        fixture.Remove();
    }
    fixture.Observe({ [&] {
        fixture.Write(11);
        app.queryError = ERROR_ACCESS_DENIED;
        return DirectoryChanged;
    } });
    CHECK(s_fileWatch.changed == deleted);
    CHECK(s_fileWatch.deleted == deleted);
}

TEST_CASE("A watch recovers after a simulated share disconnect", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.FileCheckInterval = 10;
    DWORD error = ERROR_BAD_NETPATH;
    SECTION("The network path is unavailable") {}
    SECTION("The network query times out") { error = ERROR_SEM_TIMEOUT; }
    bool changed = false;
    SECTION("The file is unchanged on reconnect") {}
    SECTION("The file changed on reconnect") { changed = true; }
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            app.queryError = error;
            return WAIT_FAILED;
        },
        [&] {
            CHECK(fixture.waitHandles.size() == 2);
            CHECK_FALSE(s_fileWatch.changed);
            CHECK_FALSE(s_fileWatch.deleted);
            CHECK_FALSE(fixture.SaveNeeded());
            CHECK(fixture.Posted().empty());
            return fixture.Elapse();
        },
        [&] {
            CHECK_FALSE(s_fileWatch.changed);
            CHECK_FALSE(s_fileWatch.deleted);
            CHECK(fixture.Posted().empty());
            if (changed) { fixture.Write(11); }
            app.queryError = ERROR_SUCCESS;
            return fixture.Elapse();
        },
        [&] {
            CHECK(s_fileWatch.changed == changed);
            CHECK_FALSE(s_fileWatch.deleted);
            if (changed) {
                MSG const posted = fixture.PostedOnce();
                CHECK(IsCurrentChange(posted));
                fixture.Send(posted);
                CHECK(s_fileWatch.changed);
            } else {
                CHECK(fixture.Posted().empty());
            }
            CHECK_FALSE(fixture.SaveNeeded());
            return WAIT_OBJECT_0;
        },
    });
}

TEST_CASE("A watch keeps the file's read-only attribute over a failed query", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    REQUIRE(SetFileAttributesW(fixture.file.c_str(), FILE_ATTRIBUTE_READONLY));
    fixture.Observe({
        [] { return DirectoryChanged; },
        [&] {
            CHECK(s_fileWatch.readOnly);
            REQUIRE(SetFileAttributesW(fixture.file.c_str(), FILE_ATTRIBUTE_NORMAL));
            app.queryError = ERROR_BAD_NETPATH;
            return DirectoryChanged;
        },
    });
    CHECK(s_fileWatch.readOnly);
}

TEST_CASE("A watch retries the query when the baseline is replaced during it", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_MSGBOX;
    app.infoBoxAnswer = IDCANCEL;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Write(11);
            return DirectoryChanged;
        },
        [&] {
            MSG const posted = fixture.PostedOnce();
            fixture.Write(20);
            app.onQuery = [&fixture, posted] { fixture.Send(posted); };
            return DirectoryChanged;
        },
    });
    CHECK(s_fileWatch.changed);
    CHECK(s_fileWatch.baseline.nFileSizeLow == 11);
    CHECK(s_fileWatch.observed.nFileSizeLow == 20);
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A change made while the watch was off is posted when it restarts, until the post succeeds", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe();
    InstallFileWatching(false);
    fixture.Write(11);
    InstallFileWatching(true);
    app.failPosts = 1;
    app.waitTimeouts.clear();
    fixture.Observe({ [] { return WAIT_TIMEOUT; } });
    CHECK(app.waitTimeouts == std::vector<DWORD>{ 100, INFINITE });
    MSG const posted = fixture.PostedOnce();
    CHECK(IsCurrentChange(posted));
    fixture.Send(posted);
    CHECK(s_fileWatch.notified); // the message is current: nothing is posted again
}

TEST_CASE("A restart does not post a posted change again until its stale message is dropped or the file is written", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({ [&] {
        fixture.Write(11);
        return DirectoryChanged;
    } });
    MSG const stale = fixture.PostedOnce();
    InstallFileWatching(false);
    InstallFileWatching(true);
    SECTION("The stale message is dropped")
    {
        fixture.Observe({ [&] {
            CHECK(fixture.Posted().empty());
            fixture.Send(stale);
            CHECK(WaitForSingleObject(fixture.waitHandles.at(1), 0) == WAIT_OBJECT_0); // it wakes the observer
            return BaselineChanged;
        } });
    }
    SECTION("The file is written again")
    {
        fixture.Observe({ [&] {
            CHECK(fixture.Posted().empty());
            fixture.Write(12);
            return DirectoryChanged;
        } });
    }
    MSG const posted = fixture.PostedOnce();
    CHECK(IsCurrentChange(posted));
    CHECK(posted.wParam != stale.wParam);
}

TEST_CASE("A query that outlives its watch reports nothing", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Remove();
    HANDLE const started = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE const release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    REQUIRE((started && release));
    app.onQuery = [&] {
        SetEvent(started);
        WaitForSingleObject(release, 5000);
    };
    auto const observer = fixture.TakeObserver();
    std::thread worker([observer] { observer.proc(observer.parameter); });
    bool const blocked = WaitForSingleObject(started, 5000) == WAIT_OBJECT_0;
    ULONG const generation = s_fileWatch.generation;
    ULONG const version = s_fileWatch.baselineVersion;
    ULONGLONG const stopStart = GetTickCount64();
    InstallFileWatching(false);
    bool const stoppedWhileBlocked = GetTickCount64() - stopStart < 2000;
    SetEvent(release);
    worker.join();
    CloseHandle(started);
    CloseHandle(release);
    REQUIRE(blocked);
    CHECK(stoppedWhileBlocked); // a stop that waited for the query would wait out its 5 s
    CHECK_FALSE(s_fileWatch.changed);
    CHECK_FALSE(s_fileWatch.deleted);
    CHECK(fixture.Posted().empty());
    fixture.Send(WM_FILECHANGEDNOTIFY, generation, version);
    CHECK(app.timers.count(ID_ATOMICSAVETIMER) == 0); // stale: the missing file is not checked
}

TEST_CASE("A watch polls on its thread without directory notifications", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.FileCheckInterval = 10;
    std::vector<WatchFixture::Step> steps;
    SECTION("Both methods") { Settings2.FileWatchingMethod = FILE_WATCHING_METHOD::FWMTH_BOTH; }
    SECTION("Poll only") { Settings2.FileWatchingMethod = FILE_WATCHING_METHOD::FWMTH_POLL; }
    SECTION("The directory is not watched") { app.directoryWatchFails = true; }
    SECTION("The directory watch is not re-armed")
    {
        app.rearmFails = true;
        steps.push_back([] { return DirectoryChanged; });
    }
    steps.push_back([&] {
        fixture.Write(11);
        return fixture.Elapse();
    });
    InstallFileWatching(true);
    fixture.Observe(steps);
    CHECK(IsCurrentChange(fixture.PostedOnce()));
    CHECK(app.timers.count(ID_WATCHTIMER) == 0);
    CHECK(app.watchedDirectories.empty() == (Settings2.FileWatchingMethod == FILE_WATCHING_METHOD::FWMTH_POLL));
}

TEST_CASE("A failed wait reports that monitoring is unavailable", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    app.failPosts = 1;
    CHECK(fixture.Observe({
        [&] {
            CHECK(fixture.waitHandles.size() == 3);
            return WAIT_FAILED;
        },
        [&] {
            CHECK(fixture.waitHandles.size() == 2); // polls on its thread without the directory
            return WAIT_FAILED;
        },
    }) == 1);
    MSG const failed = fixture.PostedOnce();
    CHECK(failed.message == WM_FILEWATCHFAILED);
    CHECK(failed.wParam == s_fileWatch.generation);

    fixture.Send(WM_FILEWATCHFAILED, failed.wParam - 1, 0);
    CHECK(app.timers.count(ID_WATCHTIMER) == 0);
    CHECK(s_fileWatch.run != nullptr);

    fixture.Send(failed);
    CHECK(app.timers.count(ID_WATCHTIMER) == 0);
    CHECK(s_fileWatch.run == nullptr);
    CHECK(s_fileWatch.unavailable);
    CHECK(app.modelessWarnings == 1);
    fixture.Write(11);
    InstallFileWatching(true);
    CHECK(s_fileWatch.run != nullptr);
    CHECK_FALSE(s_fileWatch.unavailable);
    fixture.Observe();
    CHECK(IsCurrentChange(fixture.PostedOnce()));
}

TEST_CASE("A watch that cannot start reports unavailable and closes what it opened", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    SECTION("Its allocation fails") { app.nothrowAllocationFails = true; }
    SECTION("Its cancel event fails") { app.failEventAt = 1; }
    SECTION("Its baseline event fails") { app.failEventAt = 2; }
    SECTION("Its thread does not start") { app.threadStartFails = true; }
    InstallFileWatching(true);
    CHECK(app.threads.empty());
    CHECK(s_fileWatch.run == nullptr);
    CHECK(app.timers.count(ID_WATCHTIMER) == 0);
    CHECK(s_fileWatch.unavailable);
    CHECK(app.modelessWarnings == 1);
    for (HANDLE const event : app.events) {
        DWORD flags = 0;
        CHECK_FALSE((event && GetHandleInformation(event, &flags)));
    }
}

TEST_CASE("Cancelled watcher workers remain bounded until they actually exit", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    for (int i = 0; i < 4; ++i) { InstallFileWatching(true); }
    REQUIRE(app.threads.size() == 4);
    InstallFileWatching(true);
    CHECK(app.threads.size() == 4);
    CHECK(s_fileWatch.run == nullptr);
    CHECK(s_fileWatch.unavailable);
    CHECK(app.modelessWarnings == 1);
    CHECK(app.timers.count(ID_WATCHTIMER) == 0);

    fixture.Observe();
    InstallFileWatching(true);
    CHECK(app.threads.size() == 5);
    CHECK(s_fileWatch.run != nullptr);
    CHECK_FALSE(s_fileWatch.unavailable);
}

TEST_CASE("The atomic save check reads a failed query as unknown, and the deletion is posted again once the file answers", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            app.queryError = ERROR_ACCESS_DENIED;
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            CHECK(app.timers.count(ID_ATOMICSAVETIMER) == 0);
            CHECK(s_fileWatch.run != nullptr);
            CHECK_FALSE(fixture.SaveNeeded());
            CHECK(fixture.Posted().empty());
            return BaselineChanged;
        },
        [&] {
            MSG const checked = fixture.PostedOnce();
            REQUIRE(checked.message == WM_FILEWATCHCHECKED);
            fixture.Send(checked);
            CHECK(s_fileWatch.rearm);
            CHECK_FALSE(fixture.SaveNeeded());
            app.queryError = ERROR_SUCCESS;
            return DirectoryChanged;
        },
        [&] {
            CHECK(IsCurrentChange(fixture.PostedOnce()));
            fixture.Write(10);
            return DirectoryChanged;
        },
    });
    CHECK(IsCurrentChange(fixture.PostedOnce())); // the restored file is a further change
    CHECK(s_fileWatch.changed);
    CHECK_FALSE(s_fileWatch.deleted);
}

TEST_CASE("An unknown atomic-save check is retried without a directory notification", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            app.queryError = ERROR_BAD_NETPATH;
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            REQUIRE(app.timers.count(ID_ATOMICSAVETIMER) == 1);
            CHECK(app.timers.at(ID_ATOMICSAVETIMER).interval == 500);
            app.queryError = ERROR_SUCCESS;
            fixture.Write(11);
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            CHECK(IsCurrentChange(fixture.PostedOnce()));
            CHECK_FALSE(fixture.SaveNeeded());
            return WAIT_OBJECT_0;
        },
    });
}

TEST_CASE("The atomic save check takes a restored file as a change, and a deleted one ends the watch", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    bool restored = false;
    bool monitoring = false;
    SECTION("Restored") { restored = true; }
    SECTION("Deleted") {}
    SECTION("Deleted while a log is followed") { monitoring = true; }
    FileWatching.MonitoringLog = monitoring;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            REQUIRE(app.timers.count(ID_ATOMICSAVETIMER) == 1);
            if (restored) { fixture.Write(11); }
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            MSG const checked = fixture.PostedOnce();
            REQUIRE(checked.message == WM_FILEWATCHCHECKED);
            fixture.Send(checked);
            if (restored) {
                CHECK(s_fileWatch.baseline.nFileSizeLow == 11);
                CHECK(IsCurrentChange(fixture.PostedOnce()));
                CHECK(s_fileWatch.run != nullptr);
                CHECK_FALSE(fixture.SaveNeeded());
            } else {
                CHECK((s_fileWatch.run != nullptr) == monitoring);
                CHECK(fixture.SaveNeeded());
                CHECK(app.timers.count(ID_LOGROTATETIMER) == (monitoring ? 1u : 0u));
            }
            return WAIT_OBJECT_0;
        },
    });
    CHECK(app.timers.count(ID_ATOMICSAVETIMER) == 0);
}

TEST_CASE("A restored-file notification is retried when its post fails", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            fixture.Write(11);
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            MSG const checked = fixture.PostedOnce();
            REQUIRE(checked.message == WM_FILEWATCHCHECKED);
            app.failPosts = 1;
            fixture.Send(checked);
            CHECK(s_fileWatch.changed);
            CHECK_FALSE(s_fileWatch.notified);
            return BaselineChanged;
        },
        [&] {
            CHECK(IsCurrentChange(fixture.PostedOnce()));
            return WAIT_OBJECT_0;
        },
    });
}

TEST_CASE("An atomic-save result cannot replace a newer observation", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    InstallFileWatching(true);
    MSG checked = {};
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            fixture.Write(11);
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            checked = fixture.PostedOnce();
            REQUIRE(checked.message == WM_FILEWATCHCHECKED);
            fixture.Write(12);
            return DirectoryChanged;
        },
        [&] {
            MSG const newer = fixture.PostedOnce();
            REQUIRE(IsCurrentChange(newer));
            fixture.Send(checked);
            CHECK(s_fileWatch.baseline.nFileSizeLow == 10);
            CHECK(s_fileWatch.observed.nFileSizeLow == 12);
            CHECK(s_fileWatch.rearm);
            return WAIT_OBJECT_0;
        },
    });
}

TEST_CASE("A followed log that is deleted is checked until it returns or the checks run out", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.MonitoringLog = true;
    InstallFileWatching(true);
    bool returns = false;
    SECTION("The log returns") { returns = true; }
    SECTION("A pending check cannot prevent the deadline") {}
    fixture.Observe({
        [&] {
            fixture.Remove();
            return DirectoryChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            fixture.RunTimer(ID_ATOMICSAVETIMER);
            return BaselineChanged;
        },
        [&] {
            fixture.Send(fixture.PostedOnce());
            REQUIRE(app.timers.count(ID_LOGROTATETIMER) == 1);
            if (returns) {
                fixture.Write(10);
                fixture.RunTimer(ID_LOGROTATETIMER);
                return BaselineChanged;
            }
            for (int check = 0; check < 20; ++check) { fixture.RunTimer(ID_LOGROTATETIMER); }
            CHECK(app.timers.count(ID_LOGROTATETIMER) == 0);
            MSG const command = fixture.PostedOnce();
            CHECK(command.message == WM_COMMAND);
            CHECK(LOWORD(command.wParam) == IDM_VIEW_CHASING_DOCTAIL);
            return BaselineChanged;
        },
        [&] {
            MSG const checked = fixture.PostedOnce();
            REQUIRE(checked.message == WM_FILEWATCHCHECKED);
            fixture.Send(checked);
            CHECK(app.timers.count(ID_LOGROTATETIMER) == 0);
            if (returns) { CHECK(IsCurrentChange(fixture.PostedOnce())); }
            else { CHECK(fixture.Posted().empty()); }
            CHECK(s_fileWatch.run != nullptr);
            return WAIT_OBJECT_0;
        },
    });
}

TEST_CASE("A blocked log-rotation query cannot delay its deadline", "[notepad3][filewatcher]")
{
    WatchFixture fixture;
    FileWatching.MonitoringLog = true;
    InstallFileWatching(true);
    HANDLE const ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE const advance = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE const blocked = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE const release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    REQUIRE((ready && advance && blocked && release));
    int step = 0;
    app.onWait = [&](DWORD, HANDLE const*, DWORD) {
        if (step == 3) { return DWORD(WAIT_OBJECT_0); }
        ++step;
        SetEvent(ready);
        if (WaitForSingleObject(advance, 5000) != WAIT_OBJECT_0) { return DWORD(WAIT_OBJECT_0); }
        return step == 1 ? DirectoryChanged : BaselineChanged;
    };
    auto const observer = fixture.TakeObserver();
    std::terminate_handler const previousTerminate = std::get_terminate();
    std::thread worker([observer] { observer.proc(observer.parameter); });
    struct WorkerCleanup {
        std::thread& worker;
        HANDLE ready, advance, blocked, release;
        std::terminate_handler previousTerminate;
        ~WorkerCleanup()
        {
            SetEvent(advance);
            SetEvent(release);
            if (worker.joinable()) { worker.join(); }
            app.onWait = nullptr;
            app.onQuery = nullptr;
            std::set_terminate(previousTerminate);
            CloseHandle(ready);
            CloseHandle(advance);
            CloseHandle(blocked);
            CloseHandle(release);
        }
    } const cleanup{ worker, ready, advance, blocked, release, previousTerminate };

    REQUIRE(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    fixture.Remove();
    SetEvent(advance);
    REQUIRE(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    fixture.Send(fixture.PostedOnce());
    fixture.RunTimer(ID_ATOMICSAVETIMER);
    SetEvent(advance);
    REQUIRE(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    fixture.Send(fixture.PostedOnce());
    fixture.RunTimer(ID_LOGROTATETIMER);
    app.onQuery = [&] {
        SetEvent(blocked);
        WaitForSingleObject(release, 5000);
    };
    SetEvent(advance);
    REQUIRE(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0);
    ULONGLONG const start = GetTickCount64();
    for (int i = 1; i < 20; ++i) { fixture.RunTimer(ID_LOGROTATETIMER); }
    CHECK(GetTickCount64() - start < 2000);
    CHECK(app.timers.count(ID_LOGROTATETIMER) == 0);
    MSG const command = fixture.PostedOnce();
    CHECK(command.message == WM_COMMAND);
    CHECK(LOWORD(command.wParam) == IDM_VIEW_CHASING_DOCTAIL);
    SetEvent(release);
    worker.join();
    MSG const late = fixture.PostedOnce();
    CHECK(late.message == WM_FILEWATCHCHECKED);
    fixture.Send(late);
    CHECK(fixture.Posted().empty());
}
