#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "SciLexer.h"
#include <catch_amalgamated.hpp>
#include <thread>

namespace {

class IniAccessFixture {
public:
    IniAccessFixture()
        : main(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                               GetModuleHandleW(nullptr), nullptr))
    {
        REQUIRE(main);
        Globals.hwndMain = main;
        Paths.IniFile = L"C:\\settings-test.ini";
        Paths.IniFileDefault.clear();
        Paths.CurrentFile.clear();
        Flags.bSettingsFileSoftLocked = false;
        Flags.bDoRelaunchElevated = false;
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
        scintilla.Install([](UINT, WPARAM, LPARAM) -> LRESULT { return 0; });
        SetSaveDone();
    }

    ~IniAccessFixture()
    {
        app.onIniCheck = nullptr;
        while (observed < app.threads.size()) { RunWorker(); }
        Paths.IniFile.clear();
        if (IsWindow(main)) { DestroyWindow(main); }
    }

    void RunWorker()
    {
        auto const worker = app.threads.at(observed++);
        worker.proc(worker.parameter);
    }

    MSG Receive() const
    {
        MSG message = {};
        REQUIRE(PeekMessageW(&message, main, WM_INIACCESSCHECKED, WM_INIACCESSCHECKED, PM_REMOVE));
        return message;
    }

    void Deliver(MSG const& message) const { MainWndProc(main, message.message, message.wParam, message.lParam); }
    void SaveBeforeNewWindow() const { MainWndProc(main, WM_NEWWINDOWCONFIRM, 0, 0); }

    HWND const main;
    size_t observed = 0;
};

}

TEST_CASE("Swap is enabled only over a selection, with something to paste, in a writable document", "[notepad3][menu]")
{
    bool selection = true;
    bool canPaste = true;
    bool readOnly = false;
    bool enabled = false;
    SECTION("A selection and a clipboard") { enabled = true; }
    SECTION("No selection") { selection = false; }
    SECTION("Nothing to paste") { canPaste = false; }
    SECTION("A read-only document") { readOnly = true; }

    scintilla.Install([&](UINT message, WPARAM, LPARAM) -> LRESULT {
        switch (message) {
        case SCI_GETSELECTIONEMPTY: return !selection;
        case SCI_CANPASTE: return canPaste;
        case SCI_GETREADONLY: return readOnly;
        case SCI_GETSELECTIONS: return 1;
        case SCI_GETLEXER: return SCLEX_NULL;
        default: return 0;
        }
    });
    HMENU const bar = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    REQUIRE(bar);
    Globals.hMainMenu = bar;
    MsgInitMenu(nullptr, reinterpret_cast<WPARAM>(bar), 0);
    CHECK(!(GetMenuState(bar, IDM_EDIT_SWAP, MF_BYCOMMAND) & MF_GRAYED) == enabled);
    DestroyMenu(bar);
}

TEST_CASE("The read-only file check shows the last known state without querying the file", "[notepad3][menu]")
{
    bool known = false;
    SECTION("Read-only") { known = true; }
    SECTION("Writable") {}

    scintilla.Install([](UINT message, WPARAM, LPARAM) -> LRESULT {
        switch (message) {
        case SCI_GETSELECTIONS: return 1;
        case SCI_GETLEXER: return SCLEX_NULL;
        default: return 0;
        }
    });
    Paths.CurrentFile = L"\\\\offline\\share\\file.txt";
    bool queried = false;
    app.onQuery = [&] { queried = true; };
    HMENU const bar = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    REQUIRE(bar);
    Globals.hMainMenu = bar;
    s_fileWatch.readOnly = known;
    MsgInitMenu(nullptr, reinterpret_cast<WPARAM>(bar), 0);
    s_fileWatch.readOnly = false;
    CHECK_FALSE(queried); // a query blocks while an offline share does not answer
    CHECK(((GetMenuState(bar, IDM_FILE_READONLY, MF_BYCOMMAND) & MF_CHECKED) != 0) == known);
    DestroyMenu(bar);
}

TEST_CASE("INI access checks coalesce and gate automatic settings saves", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    bool writable = false;
    SECTION("Writable") { writable = true; }
    SECTION("Unavailable") {}
    app.iniWritable = writable;
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    CHECK_FALSE(Globals.bCanSaveIniFile);
    UpdateSaveSettingsCmds();
    CHECK(app.threads.size() == 1);
    CHECK(app.iniChecks.empty());
    fixture.SaveBeforeNewWindow();
    CHECK(app.settingsSaves == 0);

    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK(Globals.bCanSaveIniFile == writable);
    fixture.SaveBeforeNewWindow();
    CHECK(app.settingsSaves == (writable ? 1 : 0));
}

TEST_CASE("A queued INI check completion coalesces later menu updates", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    fixture.RunWorker();
    for (int i = 0; i < 10; ++i) { UpdateSaveSettingsCmds(); }
    CHECK(app.threads.size() == 1);
    CHECK_FALSE(Globals.bCanSaveIniFile);
    fixture.Deliver(fixture.Receive());
    CHECK(Globals.bCanSaveIniFile);
    CHECK(app.threads.size() == 1);
}

TEST_CASE("A stale INI access result cannot make a new path writable", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    Paths.IniFile = L"C:\\other-settings-test.ini";
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK_FALSE(Globals.bCanSaveIniFile);
    REQUIRE(app.threads.size() == 2);
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK(Globals.bCanSaveIniFile);
    CHECK(app.iniChecks == std::vector<std::wstring>{ L"C:\\settings-test.ini", L"C:\\other-settings-test.ini" });
}

TEST_CASE("A stale INI access result cannot override a new lock or redirect policy", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    SECTION("A redirect becomes load-only") { app.loadOnlyIni = true; }
    SECTION("A soft-locked file is exclusively locked")
    {
        Flags.bSettingsFileSoftLocked = true;
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
    }
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK_FALSE(Globals.bCanSaveIniFile);
    CHECK(app.threads.size() == 1);
    fixture.SaveBeforeNewWindow();
    CHECK(app.settingsSaves == 0);
}

TEST_CASE("A blocked INI check does not block the window or session end", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    HANDLE const started = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE const release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    REQUIRE((started && release));
    app.onIniCheck = [&] {
        SetEvent(started);
        WaitForSingleObject(release, 5000);
    };
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    auto const worker = app.threads[fixture.observed++];
    std::thread thread([worker] { worker.proc(worker.parameter); });
    bool const blocked = WaitForSingleObject(started, 5000) == WAIT_OBJECT_0;
    ULONGLONG const start = GetTickCount64();
    UpdateSaveSettingsCmds();
    fixture.SaveBeforeNewWindow();
    MainWndProc(fixture.main, WM_ENDSESSION, TRUE, 0);
    bool const responsive = GetTickCount64() - start < 2000;
    SetEvent(release);
    thread.join();
    CloseHandle(started);
    CloseHandle(release);
    REQUIRE(blocked);
    CHECK(responsive);
    CHECK(app.threads.size() == 1);
    CHECK(app.settingsSaves == 0);
    MSG late = {};
    CHECK_FALSE(PeekMessageW(&late, fixture.main, WM_INIACCESSCHECKED, WM_INIACCESSCHECKED, PM_REMOVE));
}

TEST_CASE("An unavailable INI permits cancelling close", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.infoBoxAnswer = IDCANCEL;
    UpdateSaveSettingsCmds();
    MainWndProc(fixture.main, WM_CLOSE, 0, 0);
    CHECK(IsWindow(fixture.main));
    REQUIRE(app.messages.size() == 1);
    CHECK(app.messages.front() == L"Settings are unavailable. Close without saving settings?");
    CHECK(app.settingsSaves == 0);
}

TEST_CASE("Watching or locking the file checks the INI access again", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
    SECTION("Untitled") {}
    SECTION("Not watched") { Paths.CurrentFile = L"C:\\work\\document.txt"; }
    SECTION("Locked")
    {
        Paths.CurrentFile = L"C:\\work\\document.txt";
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
    }
    InstallFileWatching(true);
    REQUIRE(app.threads.size() == 1);
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive()); // a check in flight would block the next section's
    Paths.CurrentFile.clear();
}

TEST_CASE("Closing right after a save waits for the INI check it started", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    app.infoBoxAnswer = IDCANCEL;
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    REQUIRE(Globals.bCanSaveIniFile);
    UpdateSaveSettingsCmds(); // as a save does
    REQUIRE(app.threads.size() == 2);
    fixture.RunWorker(); // its result is posted, not handled yet
    MainWndProc(fixture.main, WM_CLOSE, 0, 0);
    CHECK(app.messages.empty());
    CHECK_FALSE(IsWindow(fixture.main));
    MainWndProc(fixture.main, WM_ENDSESSION, TRUE, 0); // the stand-in window does not pass on WM_DESTROY
    CHECK(app.settingsSaves == 1);
}

TEST_CASE("INI check start and post failures remain unavailable until retried", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    SECTION("Thread creation fails")
    {
        app.threadStartFails = true;
        UpdateSaveSettingsCmds();
        CHECK(app.threads.empty());
        app.threadStartFails = false;
    }
    SECTION("Posting the result fails")
    {
        UpdateSaveSettingsCmds();
        REQUIRE(app.threads.size() == 1);
        app.failPosts = 1;
        fixture.RunWorker();
    }
    CHECK_FALSE(Globals.bCanSaveIniFile);
    fixture.SaveBeforeNewWindow();
    CHECK(app.settingsSaves == 0);
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK(Globals.bCanSaveIniFile);
}

TEST_CASE("Settings saves resume after a simulated INI share reconnect", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    Paths.IniFile = L"\\\\simulated\\share\\settings.ini";
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    fixture.SaveBeforeNewWindow();
    REQUIRE(app.settingsSaves == 1);

    app.iniWritable = false;
    UpdateSaveSettingsCmds();
    fixture.SaveBeforeNewWindow();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    fixture.SaveBeforeNewWindow();
    CHECK_FALSE(Globals.bCanSaveIniFile);
    CHECK(app.settingsSaves == 1);

    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    fixture.SaveBeforeNewWindow();
    CHECK(Globals.bCanSaveIniFile);
    CHECK(app.settingsSaves == 2);
    CHECK(app.iniChecks == std::vector<std::wstring>(3, Paths.IniFile));
}

TEST_CASE("Closing without an automatic INI save does not warn", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    SECTION("No active INI") { Paths.IniFile.clear(); }
    SECTION("A load-only INI") { app.loadOnlyIni = true; }
    SECTION("A soft-locked INI") { Flags.bSettingsFileSoftLocked = true; }
    UpdateSaveSettingsCmds();
    MainWndProc(fixture.main, WM_CLOSE, 0, 0);
    CHECK_FALSE(IsWindow(fixture.main));
    CHECK(app.messages.empty());
    CHECK(app.settingsSaves == 0);
}

TEST_CASE("An unavailable INI can be skipped when closing", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.infoBoxAnswer = IDOK;
    UpdateSaveSettingsCmds();
    MainWndProc(fixture.main, WM_CLOSE, 0, 0);
    CHECK_FALSE(IsWindow(fixture.main));
    REQUIRE(app.messages.size() == 1);
    CHECK(app.settingsSaves == 0);
}

TEST_CASE("Session end skips unavailable INI settings without waiting", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    UpdateSaveSettingsCmds();
    REQUIRE(app.threads.size() == 1);
    MainWndProc(fixture.main, WM_ENDSESSION, TRUE, 0);
    CHECK(app.settingsSaves == 0);
    CHECK(app.messages.empty());
    CHECK(app.iniChecks.empty());
}

TEST_CASE("Session end saves an INI whose access check succeeded", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    REQUIRE(Globals.bCanSaveIniFile);
    MainWndProc(fixture.main, WM_ENDSESSION, TRUE, 0);
    CHECK(app.settingsSaves == 1);
    CHECK(app.messages.empty());
}

TEST_CASE("A cancelled session end leaves the INI check usable", "[notepad3][menu][ini]")
{
    IniAccessFixture fixture;
    app.iniWritable = true;
    UpdateSaveSettingsCmds();
    MainWndProc(fixture.main, WM_ENDSESSION, FALSE, 0);
    fixture.RunWorker();
    fixture.Deliver(fixture.Receive());
    CHECK(Globals.bCanSaveIniFile);
}
