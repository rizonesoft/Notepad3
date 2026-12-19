#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <vector>

namespace {

// Commands of a window without one: the document has text, is clean unless dirty, and nothing watches it.
class CommandFixture {
public:
    CommandFixture() : previousWatching(FileWatching)
    {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
        Flags.ShellUseSystemMRU = false;
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM) -> LRESULT {
            switch (message) {
            case SCI_GETMODIFY: return dirty;
            case SCI_GETTEXTLENGTH:
            case SCI_GETLENGTH: return 5;
            case SCI_POSITIONAFTER: return static_cast<LRESULT>(wParam) + 1;
            case SCI_MARKERNEXT: return -1; // no bookmarks
            default: return 0;
            }
        });
    }
    ~CommandFixture()
    {
        FileWatching = previousWatching;
        s_wchTitleExcerpt[0] = L'\0';
        s_fileWatch.changed = s_fileWatch.deleted = false;
    }
    CommandFixture(const CommandFixture&) = delete;
    CommandFixture& operator=(const CommandFixture&) = delete;

    static void Command(UINT id) { MsgCommand(nullptr, WM_COMMAND, MAKEWPARAM(id, 0), 0); }

    bool dirty = false;

private:
    FILEWATCHING_T const previousWatching;
};

}

TEST_CASE("Launch opens the current file in its directory", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    std::wstring directory;

    SECTION("In a folder")
    {
        Paths.CurrentFile = L"C:\\work\\document.txt";
        directory = L"C:\\work";
    }
    SECTION("In a root")
    {
        Paths.CurrentFile = L"C:\\file.txt";
        directory = L"C:\\";
    }
    SECTION("Read before the launch changes the current file")
    {
        Paths.CurrentFile = L"C:\\work\\document.txt";
        directory = L"C:\\work";
        app.onLaunch = [](SHELLEXECUTEINFOW const&) { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; };
    }
    std::wstring const file = Paths.CurrentFile;
    CommandFixture::Command(IDM_FILE_LAUNCH);
    REQUIRE(app.launches.size() == 1);
    CHECK(app.launches[0].file == file);
    CHECK(app.launches[0].directory == directory);
    CHECK(app.launches[0].verb.empty());
    CHECK(app.saves.empty());
}

TEST_CASE("Launch without a file does nothing", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    CommandFixture::Command(IDM_FILE_LAUNCH);
    CHECK(app.launches.empty());
    CHECK(app.messages.empty());
}

TEST_CASE("Launch asks to save a changed document first", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    fixture.dirty = true;

    SECTION("Yes saves, then launches")
    {
        app.infoBoxAnswer = IDYES;
        CommandFixture::Command(IDM_FILE_LAUNCH);
        REQUIRE(app.saves.size() == 1);
        CHECK(app.saves[0].path == L"C:\\work\\document.txt");
        CHECK(app.launches.size() == 1);
    }
    SECTION("No launches without saving")
    {
        app.infoBoxAnswer = IDNO;
        CommandFixture::Command(IDM_FILE_LAUNCH);
        CHECK(app.saves.empty());
        CHECK(app.launches.size() == 1);
    }
    SECTION("Cancel launches nothing")
    {
        app.infoBoxAnswer = IDCANCEL;
        CommandFixture::Command(IDM_FILE_LAUNCH);
        CHECK(app.saves.empty());
        CHECK(app.launches.empty());
    }
    SECTION("A failed save launches nothing")
    {
        app.infoBoxAnswer = IDYES;
        app.saveError = ERROR_DISK_FULL;
        CommandFixture::Command(IDM_FILE_LAUNCH);
        CHECK(app.saves.size() == 1);
        CHECK(app.launches.empty());
    }
    REQUIRE_FALSE(app.messages.empty());
    CHECK(app.messages.front() == L"Save \ndocument.txt\n\n\x27A4 [C:\\work]");
}

TEST_CASE("A clean document launches without a question", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    CommandFixture::Command(IDM_FILE_LAUNCH);
    CHECK(app.messages.empty());
    CHECK(app.launches.size() == 1);
}

TEST_CASE("Run proposes the current file, quoted when it has spaces", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    auto const [file, expected] = GENERATE(table<std::wstring, std::wstring>({
        { L"C:\\simple.txt", L"C:\\simple.txt" },
        { L"C:\\folder\\file name.txt", L"\"C:\\folder\\file name.txt\"" },
        { L"C:\\folder\\file\tname.txt", L"C:\\folder\\file\tname.txt" },
        { L"\"already quoted", L"\"already quoted" },
        { L"C:\\\x03a9\\file name.txt", L"\"C:\\\x03a9\\file name.txt\"" },
        { L"", L"" } }));
    Paths.CurrentFile = file;
    CommandFixture::Command(IDM_FILE_RUN);
    CHECK(app.runDialogs == std::vector<std::wstring>{ expected });
}

TEST_CASE("Run's proposal is taken before the dialog changes the current file", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\before\\file name.txt";
    app.onRun = [] { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; };
    CommandFixture::Command(IDM_FILE_RUN);
    CHECK(app.runDialogs == std::vector<std::wstring>{ L"\"C:\\before\\file name.txt\"" });
}

TEST_CASE("Run asks to save a changed document first", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;

    SECTION("Yes saves a file in place, then runs")
    {
        Paths.CurrentFile = L"C:\\work\\file name.txt";
        app.infoBoxAnswer = IDYES;
        CommandFixture::Command(IDM_FILE_RUN);
        CHECK(app.saves.size() == 1);
        CHECK(app.runDialogs == std::vector<std::wstring>{ L"\"C:\\work\\file name.txt\"" });
    }
    SECTION("Yes on an untitled document and a cancelled Save dialog runs nothing")
    {
        app.infoBoxAnswer = IDYES;
        CommandFixture::Command(IDM_FILE_RUN);
        CHECK(app.messages == std::vector<std::wstring>{ L"Save Untitled" });
        CHECK(app.saveDialogs.size() == 1);
        CHECK(app.runDialogs.empty());
    }
    SECTION("Cancel runs nothing")
    {
        app.infoBoxAnswer = IDCANCEL;
        CommandFixture::Command(IDM_FILE_RUN);
        CHECK(app.saveDialogs.empty());
        CHECK(app.runDialogs.empty());
    }
}

TEST_CASE("The save question shows the file's directory", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    fixture.dirty = true;
    app.infoBoxAnswer = IDCANCEL;
    auto const [file, directory] = GENERATE(table<std::wstring, std::wstring>({
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"file.txt", L"file.txt" } }));
    Paths.CurrentFile = file;
    CHECK_FALSE(FileSave(FSF_Ask));
    REQUIRE(app.messages.size() == 1);
    CHECK(app.messages[0].ends_with(L"\x27A4 [" + directory + L"]"));
    CHECK(app.saves.empty());
}

TEST_CASE("The copy-path commands copy the file name, its directory or its path", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    CommandFixture::Command(IDM_EDIT_INSERT_FILENAME);
    CommandFixture::Command(IDM_EDIT_INSERT_DIRNAME);
    CommandFixture::Command(IDM_EDIT_INSERT_PATHNAME);
    CHECK(app.clipboard == std::vector<std::wstring>{ L"document.txt", L"C:\\work", L"C:\\work\\document.txt" });

    app.clipboard.clear();
    Paths.CurrentFile = L"C:\\document.txt";
    CommandFixture::Command(IDM_EDIT_INSERT_DIRNAME);
    Paths.CurrentFile = L"\\\\?\\C:\\folder\\\x03a9.txt";
    CommandFixture::Command(IDM_EDIT_INSERT_FILENAME);
    CommandFixture::Command(IDM_EDIT_INSERT_DIRNAME);
    Paths.CurrentFile = L"\\document.txt";
    CommandFixture::Command(IDM_EDIT_INSERT_DIRNAME);
    CHECK(app.clipboard == std::vector<std::wstring>{ L"C:\\", L"\x03a9.txt", L"\\\\?\\C:\\folder", L"" });
}

TEST_CASE("The copy-path commands copy Untitled without a file", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    UINT const command = GENERATE(UINT{ IDM_EDIT_INSERT_FILENAME }, UINT{ IDM_EDIT_INSERT_DIRNAME }, UINT{ IDM_EDIT_INSERT_PATHNAME });
    CommandFixture::Command(command);
    CHECK(app.clipboard == std::vector<std::wstring>{ L"Untitled" });
}

TEST_CASE("The tray tip shows the title and the document's state", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    HWND const hwnd = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(hwnd);
    StringCchCopyW(Settings2.FileChangedIndicator, ARRAYSIZE(Settings2.FileChangedIndicator), L"changed");
    StringCchCopyW(Settings2.FileDeletedIndicator, ARRAYSIZE(Settings2.FileDeletedIndicator), L"deleted");
    Paths.CurrentFile = L"C:\\work\\document.txt";
    std::wstring expected;

    SECTION("The file name")
    {
        expected = L"document.txt";
    }
    SECTION("Untitled")
    {
        Paths.CurrentFile.clear();
        expected = L"Untitled";
    }
    SECTION("A title excerpt")
    {
        StringCchCopyW(s_wchTitleExcerpt, ARRAYSIZE(s_wchTitleExcerpt), L"excerpt");
        expected = L"<excerpt>";
    }
    SECTION("Modified and changed on disk")
    {
        fixture.dirty = true;
        s_fileWatch.changed = true;
        expected = L"* changed document.txt";
    }
    SECTION("Deleted on disk")
    {
        s_fileWatch.changed = s_fileWatch.deleted = true;
        expected = L"deleted document.txt";
    }
    SetNotifyIconTitle(hwnd);
    CHECK(app.trayTips == std::vector<std::wstring>{ expected });
    DestroyWindow(hwnd);
}

TEST_CASE("The tray tip needs a window", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    SetNotifyIconTitle(nullptr);
    CHECK(app.trayTips.empty());
}
