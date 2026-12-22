#include "AppFakes.h"
#include "FileJob.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <fstream>
#include <string>

namespace {

// A document that follows its file, which another program just wrote.
class ReloadFixture {
public:
    ReloadFixture() : directory(L"np3-reload-"), previousWatching(FileWatching)
    {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_AUTORELOAD;
        FileWatching.MonitoringLog = false;
        Paths.CurrentFile = (directory.path / L"document.txt").wstring();
        std::ofstream(Paths.CurrentFile, std::ios::binary) << "changed";
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM) -> LRESULT {
            switch (message) {
            case SCI_GETMODIFY: return dirty;
            case SCI_GETTEXTLENGTH:
            case SCI_GETLENGTH: return 5;
            case SCI_POSITIONAFTER: return static_cast<LRESULT>(wParam) + 1;
            case SCI_MARKERNEXT: return -1; // no bookmarks
            case SCI_SETSAVEPOINT: dirty = false; return 0;
            default: return 0;
            }
        });
        SetSaveDone();
        InstallFileWatching(true);
        s_fileWatch.observed = {};
        s_fileWatch.observed.dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
        s_fileWatch.hasObservation = s_fileWatch.changed = true;
        s_fileWatch.rearm = false;
    }
    ~ReloadFixture()
    {
        app.fileJobStuck = false;
        if (app.heldFileJob) { RunHeldFileJob(); }
        InstallFileWatching(false);
        if (Polling()) { Poll(); }
        s_fileWatch.hasBaseline = s_fileWatch.changed = s_fileWatch.hasObservation = s_fileWatch.rearm = false;
        s_fileWatch.notified = s_fileWatch.readOnly = false;
        FileWatching = previousWatching;
    }
    ReloadFixture(const ReloadFixture&) = delete;
    ReloadFixture& operator=(const ReloadFixture&) = delete;

    void Notify() const
    {
        MsgFileChangeNotify(GetDesktopWindow(), s_fileWatch.generation, static_cast<LPARAM>(s_fileWatch.baselineVersion));
    }
    static bool Polling() { return app.timers.count(ID_BACKGROUNDRELOADTIMER) == 1; }
    static void Poll()
    {
        REQUIRE(Polling());
        app.timers[ID_BACKGROUNDRELOADTIMER].proc(nullptr, WM_TIMER, ID_BACKGROUNDRELOADTIMER, 0);
    }

    TemporaryDirectory const directory;
    bool dirty = false;

private:
    FILEWATCHING_T const previousWatching;
};

}

TEST_CASE("An automatic reload reads in the background and then replaces the text", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    fixture.Notify();
    REQUIRE(app.heldFileJob);
    CHECK_FALSE(app.heldFileJobWrites);
    ReloadFixture::Poll();
    CHECK(app.loads.empty());
    RunHeldFileJob();
    ReloadFixture::Poll();
    CHECK(app.loads == std::vector<std::wstring>{ Paths.CurrentFile });
    CHECK(app.loadReads == std::vector<std::string>{ "changed" });
    CHECK_FALSE(ReloadFixture::Polling());
    CHECK(app.messages.empty());
}

TEST_CASE("An edit during an automatic reload wins", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    fixture.Notify();
    ++Globals.documentRevision;
    bool reloads = true;
    SECTION("A revision without an edit does not count") {}
    SECTION("An edit") {
        fixture.dirty = true;
        reloads = false;
    }
    RunHeldFileJob();
    ReloadFixture::Poll();
    CHECK(app.loads.size() == (reloads ? 1u : 0u));
    CHECK(s_fileWatch.changed == !reloads);
    CHECK_FALSE(ReloadFixture::Polling());
}

TEST_CASE("A background reload is dropped once its document was replaced", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    fixture.Notify();
    REQUIRE(FileLoad(L"", static_cast<FileLoadFlags>(FLF_New | FLF_DontSave), 0, 0));
    RunHeldFileJob();
    ReloadFixture::Poll();
    CHECK(app.loads.empty());
    CHECK(Paths.CurrentFile.empty());
}

TEST_CASE("A change during another file job is posted again", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    fixture.Notify();
    REQUIRE(app.heldFileJob);
    CHECK_FALSE(s_fileWatch.rearm);
    fixture.Notify();
    CHECK(s_fileWatch.rearm);
}

TEST_CASE("A large file is only opened by a background reload", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    int const previous = Settings2.FileLoadWarningMB;
    Settings2.FileLoadWarningMB = 1;
    std::ofstream(Paths.CurrentFile, std::ios::binary) << std::string(1 << 20, 'x');
    fixture.Notify();
    RunHeldFileJob();
    ReloadFixture::Poll();
    Settings2.FileLoadWarningMB = previous;
    CHECK(app.loads.size() == 1);
    CHECK(app.loadReads == std::vector<std::string>{ "" });
}

TEST_CASE("Closing does not ask about a stuck read", "[notepad3][backgroundreload]")
{
    ReloadFixture fixture;
    HWND const main = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(main);
    Globals.hwndMain = main;
    fixture.Notify();
    app.fileJobStuck = true;
    MainWndProc(main, WM_CLOSE, 0, 0);
    CHECK_FALSE(IsWindow(main));
    CHECK(app.messages.empty());
    if (IsWindow(main)) { DestroyWindow(main); }
}
