#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

// A changed document of a watched file with the periodic autosave on.
class AutoSaveFixture {
public:
    AutoSaveFixture() : previousWatching(FileWatching)
    {
        Settings.AutoSaveOptions = ASB_Periodic;
        Settings.AutoSaveInterval = 2000;
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_MSGBOX;
        Paths.CurrentFile = L"C:\\work\\document.txt";
        app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
        app.infoBoxAnswer = IDNO;
        s_fileWatch.hasBaseline = false;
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
        dirty = true;
        SetSaveNeeded(false);
        REQUIRE(app.timers.count(ID_AUTOSAVETIMER) == 1);
    }
    ~AutoSaveFixture()
    {
        app.fileJobStuck = false;
        app.waitingForFileJob = false;
        if (app.heldFileJob) { RunHeldFileJob(); }
        Paths.CurrentFile.clear();
        dirty = false;
        (void)FileSave(FSF_None);
        InstallFileWatching(false);
        AutoSaveStop();
        s_fileWatch.hasBaseline = s_fileWatch.changed = s_fileWatch.notified = s_fileWatch.readOnly = false;
        FileWatching = previousWatching;
    }
    AutoSaveFixture(const AutoSaveFixture&) = delete;
    AutoSaveFixture& operator=(const AutoSaveFixture&) = delete;

    static void Tick() { AutoSaveDoWork(); }
    static void Poll()
    {
        REQUIRE(app.timers.count(ID_BACKGROUNDSAVETIMER) == 1);
        app.timers[ID_BACKGROUNDSAVETIMER].proc(nullptr, WM_TIMER, ID_BACKGROUNDSAVETIMER, 0);
    }
    static bool Polling() { return app.timers.count(ID_BACKGROUNDSAVETIMER) == 1; }
    static bool Watching() { return s_fileWatch.run != nullptr; }
    static void KnowOtherState()
    {
        s_fileWatch.hasBaseline = true;
        s_fileWatch.baseline = {};
        s_fileWatch.baseline.nFileSizeLow = 99;
    }

    bool dirty = false;

private:
    FILEWATCHING_T const previousWatching;
};

}

TEST_CASE("A periodic autosave writes in the background and then marks the document as saved", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    InstallFileWatching(true);
    REQUIRE(AutoSaveFixture::Watching());
    AutoSaveFixture::Tick();
    REQUIRE(app.heldFileJob);
    CHECK_FALSE(AutoSaveFixture::Watching()); // the write is not an external change
    InstallFileWatching(true);
    CHECK_FALSE(AutoSaveFixture::Watching());
    AutoSaveFixture::Poll();
    CHECK(fixture.dirty);
    AutoSaveFixture::Tick(); // skipped
    RunHeldFileJob();
    CHECK(fixture.dirty);
    AutoSaveFixture::Poll();
    CHECK_FALSE(fixture.dirty);
    CHECK(app.saves.size() == 1);
    CHECK(AutoSaveFixture::Watching());
    CHECK(s_fileWatch.hasBaseline);
    CHECK_FALSE(AutoSaveFixture::Polling());
    CHECK(app.timers.count(ID_AUTOSAVETIMER) == 0);
    CHECK(app.messages.empty());
}

TEST_CASE("An edit during a background save keeps the document unsaved and the autosave running", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    ++Globals.documentRevision;
    RunHeldFileJob();
    AutoSaveFixture::Poll();
    CHECK(fixture.dirty);
    CHECK(app.timers.count(ID_AUTOSAVETIMER) == 1);
    CHECK(AutoSaveFixture::Watching());
    AutoSaveFixture::Tick();
    CHECK(app.heldFileJob);
}

TEST_CASE("A background save's failure is reported once and stops the autosave", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    app.saveError = ERROR_DISK_FULL;
    for (int i = 0; i < 2; ++i) {
        AutoSaveFixture::Tick();
        RunHeldFileJob();
        AutoSaveFixture::Poll();
        CHECK(fixture.dirty);
        CHECK(app.timers.count(ID_AUTOSAVETIMER) == 0);
        CHECK(AutoSaveFixture::Watching());
    }
    CHECK(app.messages == std::vector<std::wstring>{ L"Not saved C:\\work\\document.txt" });
}

TEST_CASE("A background save does not overwrite an external change", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::KnowOtherState();
    bool reported = false;
    SECTION("The watcher asks the user") {}
    SECTION("Nobody else tells the user") {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
        reported = true;
    }
    SECTION("The automatic reload gave way to an edit") {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_AUTORELOAD;
        s_fileWatch.changed = s_fileWatch.notified = true;
        reported = true;
    }
    AutoSaveFixture::Tick();
    RunHeldFileJob();
    AutoSaveFixture::Poll();
    CHECK(fixture.dirty);
    CHECK(app.messages.size() == (reported ? 1u : 0u));
    CHECK(s_fileWatch.hasBaseline);
    CHECK(s_fileWatch.baseline.nFileSizeLow == 99);
}

TEST_CASE("A new document ignores the end of the previous one's background save", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    REQUIRE(FileLoad(L"", static_cast<FileLoadFlags>(FLF_New | FLF_DontSave), 0, 0));
    CHECK_FALSE(AutoSaveFixture::Polling());
    fixture.dirty = true;
    RunHeldFileJob();
    CHECK(fixture.dirty);
}

TEST_CASE("A reload waits for the background save", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    CHECK(FileReload(FLF_DontSave, 0, 0));
    CHECK(app.saves.size() == 1);
    CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\document.txt" });
}

TEST_CASE("A given-up save of the previous file does not stop the autosave of the next one", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    auto const stuck = std::exchange(app.heldFileJob, nullptr);
    Paths.CurrentFile = L"D:\\work\\document.txt"; // Save As
    AutoSaveFixture::Tick();
    REQUIRE(app.heldFileJob);
    RunHeldFileJob();
    AutoSaveFixture::Poll();
    CHECK_FALSE(fixture.dirty);
    REQUIRE(app.saves.size() == 1);
    CHECK(app.saves[0].path == L"D:\\work\\document.txt");
    stuck(false);
}

TEST_CASE("A load stops if the document is edited while its file is looked up", "[notepad3][filecommands]")
{
    AutoSaveFixture fixture;
    bool const edited = GENERATE(false, true);
    app.onInfoBox = [edited] { app.onQuery = [edited] { Globals.documentRevision += edited; }; }; // No to the save question
    CHECK(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0) == !edited);
    CHECK(app.messages.size() == 1);
    CHECK(app.loads.size() == (edited ? 0u : 1u));
}

TEST_CASE("An explicit save waits for the background save", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    size_t saves = 1;
    SECTION("Nothing is left to save") {}
    SECTION("A later edit is saved") {
        ++Globals.documentRevision;
        saves = 2;
    }
    CHECK(FileSave(FSF_None));
    CHECK(app.saves.size() == saves);
    CHECK_FALSE(AutoSaveFixture::Polling());
}

TEST_CASE("A stuck background save blocks a save, but the document can be discarded", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    app.fileJobStuck = true;
    SECTION("Save") {
        CHECK_FALSE(FileSave(FSF_None));
        CHECK(app.saves.empty());
        CHECK(app.messages == std::vector<std::wstring>{ L"Not saved C:\\work\\document.txt" });
    }
    SECTION("Discard") {
        CHECK(FileSave(FSF_Ask));
        CHECK(app.saves.empty());
    }
    CHECK(fixture.dirty);
    CHECK(AutoSaveFixture::Polling());
}

TEST_CASE("The automatic save at session end asks only if the document stays unsaved", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    Settings.AutoSaveOptions = ASB_Shutdown;
    size_t saves = 1;
    size_t questions = 0;
    bool ends = true;
    SECTION("Saved") {}
    SECTION("A periodic save runs already") { AutoSaveFixture::Tick(); }
    SECTION("Failed") {
        app.saveError = ERROR_DISK_FULL;
        app.infoBoxAnswer = IDCANCEL;
        questions = 1;
        ends = false;
    }
    SECTION("Read-only") {
        app.saveError = ERROR_FILE_READ_ONLY;
        questions = 1; // answered with No
    }
    SECTION("Untitled") {
        Paths.CurrentFile.clear();
        saves = 0;
        questions = 1;
    }
    SECTION("Not finished in time") {
        app.fileJobStuck = true;
        saves = 0;
        questions = 2; // the document, then the running write
        ends = false;
    }
    CHECK((MainWndProc(nullptr, WM_QUERYENDSESSION, 0, 0) != FALSE) == ends);
    CHECK(app.saves.size() == saves);
    CHECK(app.messages.size() == questions);
}

TEST_CASE("The automatic save at suspend waits for a limited time", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    Settings.AutoSaveOptions = ASB_Suspend;
    size_t messages = 0;
    SECTION("Saved") {}
    SECTION("Failed") {
        app.saveError = ERROR_DISK_FULL;
        messages = 1;
    }
    SECTION("A reload runs") {
        app.heldFileJob = [](const std::atomic<bool>&) {};
    }
    SECTION("The write goes on after the resume") {
        app.fileJobStuck = true;
        MainWndProc(nullptr, WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
        CHECK(app.saves.empty());
        CHECK(fixture.dirty);
        app.fileJobStuck = false;
        RunHeldFileJob();
        AutoSaveFixture::Poll();
    }
    MainWndProc(nullptr, WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
    CHECK(app.saves.size() == 1);
    CHECK(app.messages.size() == messages);
    CHECK(fixture.dirty == (messages != 0));
    CHECK_FALSE(AutoSaveFixture::Polling());
}

TEST_CASE("The exclusive lock is held, or falls back to another mode", "[notepad3][filewatch]")
{
    AutoSaveFixture fixture;
    WCHAR directory[MAX_PATH] = { L'\0' };
    WCHAR file[MAX_PATH] = { L'\0' };
    REQUIRE(GetTempPathW(MAX_PATH, directory));
    REQUIRE(GetTempFileNameW(directory, L"NP3", 0, file));
    Paths.CurrentFile = file;
    FILE_WATCHING_MODE const previousMode = Settings.FileWatchingMode;
    Settings.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
    FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
    auto const canWrite = [&file] {
        HANDLE const other = CreateFileW(file, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (other == INVALID_HANDLE_VALUE) { return false; }
        CloseHandle(other);
        return true;
    };
    bool locked = false;
    bool fallsBack = false;
    SECTION("Locked") { locked = true; }
    SECTION("The open fails") { app.createError = ERROR_SHARING_VIOLATION; fallsBack = true; }
    SECTION("Another job is stuck") {
        app.fileJobStuck = true;
        app.heldFileJob = [](const std::atomic<bool>&) {};
        fallsBack = true;
    }
    SECTION("The state is unknown") { app.queryError = ERROR_BAD_NETPATH; locked = true; }
    SECTION("Read-only") { app.attributes = DWORD{ FILE_ATTRIBUTE_READONLY }; }
    SECTION("Missing") { app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES }; }
    InstallFileWatching(true);
    CHECK(canWrite() == !locked);
    CHECK(app.messages.size() == (fallsBack ? size_t{ 1 } : 0));
    CHECK((FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_DONT_CARE) == fallsBack);
    InstallFileWatching(false);
    CHECK(canWrite());
    Settings.FileWatchingMode = previousMode;
    app.createError = app.queryError = ERROR_SUCCESS;
    DeleteFileW(file);
}

TEST_CASE("Closing during a stuck write asks first", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    HWND const main = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(main);
    Globals.hwndMain = main;
    AutoSaveFixture::Tick();
    app.fileJobStuck = true;
    bool closes = false;
    SECTION("Stay") {}
    SECTION("Close") {
        closes = true;
        app.onInfoBox = [] { app.onInfoBox = [] { app.infoBoxAnswer = IDYES; }; }; // No to the save question, Yes to closing
    }
    MainWndProc(main, WM_CLOSE, 0, 0);
    CHECK((IsWindow(main) == 0) == closes);
    REQUIRE(app.messages.size() == 2);
    CHECK(app.messages[1].find(L"Close anyway?") != std::wstring::npos);
    CHECK(app.saves.empty());
    if (IsWindow(main)) { DestroyWindow(main); }
}

TEST_CASE("Saves, loads and closing are refused while a wait dispatches messages", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    app.waitingForFileJob = true;
    CHECK_FALSE(FileSave(FSF_Ask));
    CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    AutoSaveFixture::Tick();
    MainWndProc(nullptr, WM_CLOSE, 0, 0);
    CHECK_FALSE(app.heldFileJob);
    CHECK(app.saves.empty());
    CHECK(app.loads.empty());
    CHECK(app.messages.empty());
}

TEST_CASE("Save asks before it overwrites an external change", "[notepad3][filecommands][filesave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::KnowOtherState();
    size_t saves = 0;
    size_t questions = 1;
    SECTION("No") {}
    SECTION("Yes") { app.infoBoxAnswer = IDYES; saves = 1; }
    SECTION("With file watching off") { FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE; }
    SECTION("The indicator shows the change already") {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_INDICATORSILENT;
        s_fileWatch.changed = true;
        saves = 1;
        questions = 0;
    }
    SECTION("The file is gone") {
        app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
        saves = 1;
        questions = 0;
    }
    CHECK(FileSave(FSF_None) == (saves == 1));
    CHECK(app.saves.size() == saves);
    CHECK(app.messages.size() == questions);
}

TEST_CASE("Save does not overwrite a file whose state cannot be read", "[notepad3][filecommands][filesave]")
{
    AutoSaveFixture fixture;
    app.queryError = ERROR_BAD_NETPATH;
    CHECK_FALSE(FileSave(FSF_None));
    CHECK(app.saves.empty());
    CHECK(app.messages == std::vector<std::wstring>{ L"Not saved C:\\work\\document.txt" });
}

TEST_CASE("Closing keeps the window if the document was edited during the save", "[notepad3][filecommands][filesave]")
{
    AutoSaveFixture fixture;
    app.infoBoxAnswer = IDYES;
    app.editedDuringSave = true;
    CHECK_FALSE(FileSave(FSF_Ask));
    fixture.dirty = true;
    CHECK(FileSave(FSF_None));
}

TEST_CASE("Closing keeps the window if the document was edited while the lock was restored", "[notepad3][filecommands][filesave]")
{
    AutoSaveFixture fixture;
    FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
    app.infoBoxAnswer = IDYES;
    app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
    app.onSave = [&fixture](AppFakes::Save const&) { app.onQuery = [&fixture] { fixture.dirty = true; }; };
    CHECK_FALSE(FileSave(FSF_Ask));
    CHECK(app.saves.size() == 1);
}

TEST_CASE("A load that cannot query its file while a write is stuck is reported", "[notepad3][backgroundsave]")
{
    AutoSaveFixture fixture;
    AutoSaveFixture::Tick();
    app.fileJobStuck = true;
    CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(app.loads.empty());
    REQUIRE(app.messages.size() == 1);
    CHECK(app.messages[0].starts_with(L"Not loaded "));
    CHECK(AutoSaveFixture::Polling()); // the kept document still takes the save's result
}
