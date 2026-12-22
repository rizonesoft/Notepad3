#include "AppFakes.h"
#include "DocumentSaveQueue.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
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
            case SCI_SETSAVEPOINT: ++savePoints; return 0;
            default: return 0;
            }
        });
    }
    ~CommandFixture()
    {
        FileWatching = previousWatching;
        s_wchTitleExcerpt[0] = L'\0';
        s_fileWatch.changed = s_fileWatch.deleted = s_fileWatch.readOnly = false;
    }
    CommandFixture(const CommandFixture&) = delete;
    CommandFixture& operator=(const CommandFixture&) = delete;

    static void Command(UINT id) { MsgCommand(nullptr, WM_COMMAND, MAKEWPARAM(id, 0), 0); }

    bool dirty = false;
    int savePoints = 0;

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

TEST_CASE("The Save dialog starts in the current file's directory, a Save Copy in the last copy's", "[notepad3][filecommands]")
{
    Paths.CurrentFile = L"C:\\work\\document.txt";
    std::wstring directory;
    _PrepareSaveDialogDirectory(directory, L"", true);
    CHECK(directory == L"C:\\work");
    _PrepareSaveDialogDirectory(directory, L"C:\\copies", true);
    CHECK(directory == L"C:\\copies");
    _PrepareSaveDialogDirectory(directory, L"C:\\copies", false);
    CHECK(directory == L"C:\\work");
    Paths.CurrentFile = L"C:\\";
    _PrepareSaveDialogDirectory(directory, L"", false);
    CHECK(directory == L"C:\\");
}

TEST_CASE("A Save Copy remembers the copy's directory", "[notepad3][filecommands]")
{
    auto const [file, expected] = GENERATE(table<std::wstring, std::wstring>({
        { L"C:\\copies\\copy.txt", L"C:\\copies" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\folder\\file.txt", L"\\\\?\\C:\\folder" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"C:\\" + std::wstring(200, L'x') + L"\\file.txt", L"C:\\" + std::wstring(200, L'x') },
        { L"", L"" },
    }));
    std::wstring remembered = L"previous";
    _RememberSaveCopyDirectory(remembered, file.c_str());
    CHECK(remembered == expected);
}

TEST_CASE("Save Copy saves to the chosen file and offers its directory next", "[notepad3][filecommands][documentsave]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.saveAs = L"D:\\copies\\copy.txt";
    ULONGLONG const revision = Globals.documentRevision;
    CommandFixture::Command(IDM_FILE_SAVECOPY);
    REQUIRE(app.saves.size() == 1);
    CHECK(app.saves[0].path == L"D:\\copies\\copy.txt");
    CHECK((app.saves[0].flags & FSF_SaveCopy) != 0);
    CHECK((app.saves[0].flags & (FSF_AsIs | FSF_AutoSave)) == 0);
    CHECK(Paths.CurrentFile == L"C:\\work\\document.txt");
    CHECK(Globals.documentRevision == revision);

    // A failed copy is not remembered.
    app.saveAs = L"E:\\failed\\copy.txt";
    app.saveError = ERROR_DISK_FULL;
    CommandFixture::Command(IDM_FILE_SAVECOPY);
    app.saveAs.reset();
    CommandFixture::Command(IDM_FILE_SAVECOPY);
    CommandFixture::Command(IDM_FILE_SAVEAS);
    CHECK(app.saveDialogs.size() == 4);
    CHECK(app.saveDialogs[2] == L"D:\\copies");
    CHECK(app.saveDialogs[3] == L"C:\\work");
}

TEST_CASE("Save As adopts the target only after a successful write", "[notepad3][filecommands][documentsave]")
{
    CommandFixture fixture;
    fixture.dirty = true;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.saveAs = L"D:\\copies\\renamed.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    ULONGLONG const identity = GetDocumentIdentity();
    ULONGLONG const revision = Globals.documentRevision;
    ULONGLONG revisionDuringWrite = 0;
    ULONGLONG revisionAfterAdoption = 0;
    bool observedAdoption = false;
    std::wstring pathDuringWrite;
    app.onSave = [&](AppFakes::Save const&) {
        pathDuringWrite = Paths.CurrentFile;
        revisionDuringWrite = Globals.documentRevision;
        app.onQuery = [&] {
            if (Paths.CurrentFile == L"D:\\copies\\renamed.txt") {
                revisionAfterAdoption = Globals.documentRevision;
                observedAdoption = true;
            }
        };
    };
    bool succeeds = true;

    SECTION("The write succeeds") {}
    SECTION("The write fails") {
        app.saveError = ERROR_DISK_FULL;
        succeeds = false;
    }

    bool const saved = FileSave(FSF_SaveAs);
    app.onQuery = nullptr;
    app.onSave = nullptr;
    CHECK(saved == succeeds);
    REQUIRE(app.saves.size() == 1);
    CHECK(app.saves[0].path == L"D:\\copies\\renamed.txt");
    CHECK((app.saves[0].flags & FSF_EndSession) != 0);
    CHECK(pathDuringWrite == L"C:\\work\\document.txt");
    CHECK(Paths.CurrentFile == (succeeds ? L"D:\\copies\\renamed.txt" : L"C:\\work\\document.txt"));
    CHECK(GetDocumentIdentity() == identity);
    CHECK((Globals.documentRevision != revision) == succeeds);
    if (succeeds) {
        CHECK(observedAdoption);
        CHECK(revisionAfterAdoption != revisionDuringWrite);
    }
}

TEST_CASE("Save As away and back invalidates the original document revision", "[notepad3][filecommands][documentsave]")
{
    CommandFixture fixture;
    fixture.dirty = true;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    ULONGLONG const identity = GetDocumentIdentity();
    ULONGLONG const revision = Globals.documentRevision;
    std::vector<ULONGLONG> revisionsBeforeAdoption;
    std::vector<ULONGLONG> revisionsAfterAdoption;
    app.onSave = [&](AppFakes::Save const& save) {
        revisionsBeforeAdoption.push_back(Globals.documentRevision);
        app.onQuery = [&, target = save.path] {
            if (Paths.CurrentFile == target) { revisionsAfterAdoption.push_back(Globals.documentRevision); }
        };
    };
    app.saveAs = L"D:\\copies\\renamed.txt";
    REQUIRE(FileSave(FSF_SaveAs));
    REQUIRE(revisionsAfterAdoption.size() == 1);
    CHECK(revisionsAfterAdoption[0] != revisionsBeforeAdoption[0]);
    app.saveAs = L"C:\\work\\document.txt";
    REQUIRE(FileSave(FSF_SaveAs));
    app.onQuery = nullptr;
    app.onSave = nullptr;
    REQUIRE(revisionsAfterAdoption.size() == 2);
    CHECK(revisionsAfterAdoption[1] != revisionsBeforeAdoption[1]);
    CHECK(Paths.CurrentFile == L"C:\\work\\document.txt");
    CHECK(GetDocumentIdentity() == identity);
    CHECK(Globals.documentRevision != revision);
}

TEST_CASE("Document identity changes before a new document can replace the old one", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    ULONGLONG const previous = GetDocumentIdentity();
    REQUIRE(previous != 0);

    SECTION("New document") {
        CHECK(FileLoad(L"", static_cast<FileLoadFlags>(FLF_New | FLF_DontSave), 0, 0));
        CHECK(GetDocumentIdentity() != previous);
    }
    SECTION("Open or reload starts reading") {
        ULONGLONG identityDuringLoad = 0;
        app.onLoad = [&](EditFileIOStatus&) { identityDuringLoad = GetDocumentIdentity(); };
        app.loadFails = true;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
        CHECK(identityDuringLoad != previous);
        CHECK(GetDocumentIdentity() == identityDuringLoad);
    }
    SECTION("Open succeeds") {
        ULONGLONG identityDuringLoad = 0;
        app.onLoad = [&](EditFileIOStatus&) { identityDuringLoad = GetDocumentIdentity(); };
        CHECK(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
        CHECK(identityDuringLoad != previous);
        CHECK(GetDocumentIdentity() == identityDuringLoad);
    }
    SECTION("Reload starts reading") {
        ULONGLONG identityDuringLoad = 0;
        app.onLoad = [&](EditFileIOStatus&) { identityDuringLoad = GetDocumentIdentity(); };
        app.loadFails = true;
        CHECK_FALSE(FileReload(FLF_DontSave, 0, 0));
        CHECK(identityDuringLoad != previous);
        CHECK(GetDocumentIdentity() == identityDuringLoad);
    }
    SECTION("A missing file is created") {
        TemporaryDirectory const directory(L"np3-identity-");
        app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
        app.infoBoxAnswer = IDYES;
        CHECK(FileLoad((directory.path / L"created.txt").c_str(), FLF_DontSave, 0, 0));
        CHECK(GetDocumentIdentity() != previous);
    }
    SECTION("Creating a missing file fails") {
        app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
        app.infoBoxAnswer = IDYES;
        app.createError = ERROR_ACCESS_DENIED;
        CHECK_FALSE(FileLoad(L"C:\\missing\\file.txt", FLF_DontSave, 0, 0));
        CHECK(GetDocumentIdentity() == previous);
    }
    SECTION("Canceled Open dialog") {
        CHECK_FALSE(FileLoad(L"", FLF_DontSave, 0, 0));
        CHECK(GetDocumentIdentity() == previous);
    }
    SECTION("Canceled save question") {
        fixture.dirty = true;
        app.infoBoxAnswer = IDCANCEL;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(app.loads.empty());
        CHECK(GetDocumentIdentity() == previous);
    }
}

TEST_CASE("A new document cannot use a save slot held by an older document", "[notepad3][filecommands][documentsave]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    DocumentSaveQueue queue;
    ULONGLONG const previous = GetDocumentIdentity();
    REQUIRE(queue.Request(DocumentSaveKind::Explicit, previous) == DocumentSaveRequest::Queued);
    auto const ticket = queue.StartNext();
    REQUIRE(ticket);
    std::unique_ptr<void, decltype(&CloseHandle)> const started(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    std::unique_ptr<void, decltype(&CloseHandle)> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE((started && release));

    std::atomic<bool> finished = false;
    std::jthread worker([&] {
        SetEvent(started.get());
        WaitForSingleObject(release.get(), 10000);
        finished = true;
    });
    bool const startedInTime = WaitForSingleObject(started.get(), 5000) == WAIT_OBJECT_0;
    bool const loaded = FileLoad(L"", static_cast<FileLoadFlags>(FLF_New | FLF_DontSave), 0, 0);
    ULONGLONG const next = GetDocumentIdentity();
    auto const whileBlocked = queue.Request(DocumentSaveKind::Automatic, next);
    bool const cannotStart = !queue.StartNext();
    bool const stillBlocked = !finished;
    SetEvent(release.get());
    worker.join();

    REQUIRE(startedInTime);
    REQUIRE(loaded);
    CHECK(next != previous);
    CHECK(stillBlocked);
    CHECK(whileBlocked == DocumentSaveRequest::Busy);
    CHECK(cannotStart);
    REQUIRE(queue.Finish(*ticket, true));
    CHECK(queue.Request(DocumentSaveKind::Automatic, next) == DocumentSaveRequest::Queued);
}

TEST_CASE("The default directory command takes the current file's directory", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.DefaultDirectoryOverride = L"previous";
    auto const [file, expected] = GENERATE(table<std::wstring, std::wstring>({
        { L"C:\\work\\document.txt", L"C:\\work" },
        { L"C:\\file.txt", L"C:\\" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"\\file.txt", L"" },
    }));
    Paths.CurrentFile = file;
    CommandFixture::Command(IDM_SET_DEFAULTDIR);
    CHECK(Settings.DefaultDirectoryOverride == expected);
    CHECK(app.errors.empty());
}

TEST_CASE("The default directory command reports an untitled document", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Settings.DefaultDirectoryOverride = L"previous";
    Paths.CurrentFile.clear();
    CommandFixture::Command(IDM_SET_DEFAULTDIR);
    CHECK(Settings.DefaultDirectoryOverride == L"previous");
    REQUIRE(app.errors.size() == 1);
    CHECK(app.errors[0].context == L"DefaultDirectoryOverride");
    CHECK(app.errors[0].error == ERROR_INVALID_DATA);
    CHECK(_SetDefaultDirectoryFromFile(Settings.DefaultDirectoryOverride, nullptr) == ERROR_INVALID_DATA);

    CommandFixture::Command(IDM_SET_DEFAULTDIR_RESET);
    CHECK(Settings.DefaultDirectoryOverride.empty());
}

TEST_CASE("FileIO loads and saves the given path", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    EditFileIOStatus status = {};
    app.attributes = DWORD{ FILE_ATTRIBUTE_READONLY };
    CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
    CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\loaded.txt" });
    CHECK(Flags.bDocViewOnlyFromFileAttr);

    // A failed query keeps the view-only state.
    app.queryError = ERROR_ACCESS_DENIED;
    CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
    CHECK(Flags.bDocViewOnlyFromFileAttr);
    CHECK(app.diagnostics == 1);
    app.queryError = ERROR_SUCCESS;
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
    CHECK_FALSE(Flags.bDocViewOnlyFromFileAttr);

    CHECK(FileIO(false, L"C:\\work\\saved.txt", &status, FLF_None, FSF_None, true));
    REQUIRE(app.saves.size() == 1);
    CHECK(app.saves[0].path == L"C:\\work\\saved.txt");
}

TEST_CASE("FileLoad loads the given file or the one the Open dialog chooses", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;
    std::vector<std::wstring> loads;

    SECTION("A path")
    {
        FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0);
        loads = { L"C:\\work\\next.txt" };
        CHECK(app.openDialogs.empty());
    }
    SECTION("No path")
    {
        app.openChoice = L"C:\\work\\chosen.txt";
        FileLoad(L"", FLF_None, 0, 0);
        loads = { L"C:\\work\\chosen.txt" };
        CHECK(app.openDialogs == std::vector<std::wstring>{ L"" });
    }
    SECTION("No path, and the Open dialog is cancelled")
    {
        CHECK_FALSE(FileLoad(L"", FLF_None, 0, 0));
        CHECK(app.openDialogs.size() == 1);
    }
    SECTION("The current file")
    {
        CHECK_FALSE(FileLoad(L"C:\\work\\document.txt", FLF_None, 0, 0));
    }
    SECTION("A reload of an untitled document")
    {
        Paths.CurrentFile.clear();
        app.openChoice = L"C:\\work\\chosen.txt";
        FileReload(FLF_None, 0, 0);
        loads = { L"C:\\work\\chosen.txt" };
        CHECK(app.errors.empty());
    }
    CHECK(app.loads == loads);
    CHECK(app.messages.size() == loads.size());
}

TEST_CASE("FileLoad asks to save first and reads the reloaded file after the save", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    fixture.dirty = true;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;

    SECTION("Cancel loads nothing")
    {
        app.infoBoxAnswer = IDCANCEL;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(app.loads.empty());
    }
    SECTION("A failed save loads nothing")
    {
        app.infoBoxAnswer = IDYES;
        app.saveError = ERROR_DISK_FULL;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(app.loads.empty());
    }
    SECTION("FLF_DontSave asks nothing")
    {
        FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0);
        CHECK(app.saves.empty());
        CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\next.txt" });
    }
    SECTION("A reload loads the file the save renamed")
    {
        app.infoBoxAnswer = IDYES;
        app.onSave = [](AppFakes::Save const&) { Paths.CurrentFile = L"C:\\saved\\renamed.txt"; };
        FileReload(FLF_None, 0, 0);
        CHECK(app.saves.size() == 1);
        CHECK(app.loads == std::vector<std::wstring>{ L"C:\\saved\\renamed.txt" });
    }
}

TEST_CASE("FileLoad offers to create a missing file, not one whose query failed", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.loadFails = true;

    SECTION("A missing file")
    {
        app.attributes = DWORD{ INVALID_FILE_ATTRIBUTES };
        app.infoBoxAnswer = IDNO;
        CHECK_FALSE(FileLoad(L"C:\\missing\\np3-create.txt", FLF_None, 0, 0));
        CHECK(app.messages == std::vector<std::wstring>{ L"Create C:\\missing\\np3-create.txt" });
        CHECK(app.errors.empty());
    }
    SECTION("A failed query")
    {
        app.queryError = ERROR_ACCESS_DENIED;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(app.messages.empty());
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].context == L"C:\\work\\next.txt");
        CHECK(app.errors[0].error == ERROR_ACCESS_DENIED);
    }
    SECTION("A reload queries nothing")
    {
        app.queryError = ERROR_ACCESS_DENIED;
        FileReload(FLF_None, 0, 0);
        CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\document.txt" });
        CHECK(app.errors.empty());
    }
}

TEST_CASE("A non-reload resets encryption before Open has resolved its target", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";

    SECTION("Canceled Open dialog") {
        CHECK_FALSE(FileLoad(L"", FLF_DontSave, 0, 0));
        CHECK(app.encryptionResets == 1);
    }
    SECTION("The requested file is already open") {
        CHECK_FALSE(FileLoad(L"C:\\work\\document.txt", FLF_DontSave, 0, 0));
        CHECK(app.encryptionResets == 1);
    }
    SECTION("The target query fails") {
        app.queryError = ERROR_ACCESS_DENIED;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
        CHECK(app.encryptionResets == 1);
    }
    SECTION("The save question is canceled") {
        fixture.dirty = true;
        app.infoBoxAnswer = IDCANCEL;
        CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(app.encryptionResets == 0);
    }
    SECTION("Reload") {
        app.loadFails = true;
        CHECK_FALSE(FileReload(FLF_DontSave, 0, 0));
        CHECK(app.encryptionResets == 0);
    }
    CHECK(Paths.CurrentFile == L"C:\\work\\document.txt");
}

TEST_CASE("A created file is writable, whatever the file before it was", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    TemporaryDirectory const directory(L"np3-create-");
    Paths.CurrentFile = L"C:\\work\\read-only.txt";
    Flags.bDocViewOnlyFromFileAttr = true;
    s_fileWatch.readOnly = true;
    app.infoBoxAnswer = IDYES;
    REQUIRE(FileLoad((directory.path / L"created.txt").c_str(), FLF_None, 0, 0));
    CHECK(std::filesystem::exists(directory.path / L"created.txt"));
    CHECK_FALSE(Flags.bDocViewOnlyFromFileAttr);
    CHECK_FALSE(s_fileWatch.readOnly);
}

TEST_CASE("A save takes the read-only attribute it finds as the known state", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    fixture.dirty = true;
    app.infoBoxAnswer = IDNO; // no Save As for a read-only file
    bool readOnly = false;

    SECTION("Read-only")
    {
        readOnly = true;
    }
    SECTION("Writable")
    {
        s_fileWatch.readOnly = true;
    }
    app.attributes = static_cast<DWORD>(readOnly ? FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL);
    CommandFixture::Command(IDM_FILE_SAVE);
    CHECK(s_fileWatch.readOnly == readOnly);
    CHECK(app.saves.size() == (readOnly ? 0u : 1u));
}

TEST_CASE("Open Recent loads the chosen file with the detection settings", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    app.recentFiles = { L"C:\\long path\\recent.txt" };
    app.recentChoice = L"C:\\long path\\recent.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;
    unsigned expected = FLF_DontSave;

    SECTION("Detection on") {}
    SECTION("Detection skipped")
    {
        Settings.SkipUnicodeDetection = true;
        Settings.SkipANSICodePageDetection = true;
        expected |= FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
    }
    CommandFixture::Command(IDM_FILE_RECENT);
    CHECK(app.recentDialogs == 1);
    CHECK(app.loads == std::vector<std::wstring>{ L"C:\\long path\\recent.txt" });
    REQUIRE(app.loadFlags.size() == 1);
    CHECK((static_cast<unsigned>(app.loadFlags[0]) & (FLF_DontSave | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection)) == expected);
}

TEST_CASE("Open Recent loads nothing without a choice", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    app.recentFiles = { L"C:\\work\\recent.txt" };
    app.recentChoice = L"C:\\work\\recent.txt";
    int dialogs = 0;

    SECTION("No recent files")
    {
        app.recentFiles.clear();
    }
    SECTION("The save question is cancelled")
    {
        fixture.dirty = true;
        app.infoBoxAnswer = IDCANCEL;
    }
    SECTION("The dialog is cancelled")
    {
        app.recentChoice.reset();
        dialogs = 1;
    }
    CommandFixture::Command(IDM_FILE_RECENT);
    CHECK(app.recentDialogs == dialogs);
    CHECK(app.loads.empty());
}

TEST_CASE("Open Favorite loads the chosen file, a shortcut's target, or a file chosen in the chosen folder", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;
    TemporaryDirectory const folder(L"np3-favorite-");
    std::vector<std::wstring> browsed;
    std::vector<std::wstring> loads;

    SECTION("A file")
    {
        app.favoriteChoice = L"C:\\Favorites\\example.txt";
        loads = { L"C:\\Favorites\\example.txt" };
    }
    SECTION("A shortcut")
    {
        app.favoriteChoice = L"C:\\Favorites\\example.lnk";
        app.shortcutTarget = L"C:\\work\\target.txt";
        loads = { L"C:\\work\\target.txt" };
    }
    SECTION("A folder")
    {
        app.favoriteChoice = folder.path.wstring();
        app.openChoice = L"C:\\work\\chosen.txt";
        browsed = { folder.path.wstring() };
        loads = { L"C:\\work\\chosen.txt" };
    }
    SECTION("A folder whose Open dialog is cancelled")
    {
        app.favoriteChoice = folder.path.wstring();
        browsed = { folder.path.wstring() };
    }
    CommandFixture::Command(IDM_FILE_OPENFAV);
    CHECK(app.favoritesDialogs == 1);
    CHECK(app.openDialogs == browsed);
    CHECK(app.loads == loads);
    CHECK(app.errors.empty());
}

TEST_CASE("Open Favorite reports a shortcut that does not resolve and loads nothing without a choice", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    app.favoriteChoice = L"C:\\Favorites\\example.lnk";
    int dialogs = 1;
    size_t errors = 0;

    SECTION("The shortcut does not resolve")
    {
        app.shortcutFails = true;
        errors = 1;
    }
    SECTION("The dialog is cancelled") { app.favoriteChoice.reset(); }
    SECTION("The save question is cancelled")
    {
        fixture.dirty = true;
        app.infoBoxAnswer = IDCANCEL;
        dialogs = 0;
    }
    CommandFixture::Command(IDM_FILE_OPENFAV);
    CHECK(app.favoritesDialogs == dialogs);
    CHECK(app.loads.empty());
    REQUIRE(app.errors.size() == errors);
    if (errors) {
        CHECK(app.errors[0].context == L"FavoritesDlg");
        CHECK(app.errors[0].error == ERROR_GEN_FAILURE);
    }
}

TEST_CASE("Saving the settings file offers a relaunch, which closes this window once the new one started", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    HWND const main = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(main);
    Globals.hwndMain = main;
    Paths.CurrentFile = L"C:\\Settings\\Notepad3.ini";
    Flags.bSettingsFileSoftLocked = true;
    fixture.dirty = true;
    app.onSave = [&fixture](AppFakes::Save const&) { fixture.dirty = false; };
    app.infoBoxAnswer = IDYES;
    size_t saves = 1;
    std::vector<std::wstring> windows = { L"C:\\Settings\\Notepad3.ini" };
    bool closes = true;

    SECTION("The new window starts") {}
    SECTION("The new window fails")
    {
        app.newWindowFails = true;
        closes = false;
    }
    SECTION("The document is still changed, and its save fails")
    {
        app.onSave = [](AppFakes::Save const&) {
            if (app.saves.size() == 2) { app.saveError = ERROR_DISK_FULL; }
        };
        saves = 2;
        windows.clear();
        closes = false;
    }
    SECTION("The relaunch is declined")
    {
        app.infoBoxAnswer = IDNO;
        windows.clear();
        closes = false;
    }
    CommandFixture::Command(IDM_FILE_SAVE);
    CHECK(app.saves.size() == saves);
    CHECK(app.newWindows == windows);
    MSG msg;
    CHECK((PeekMessageW(&msg, main, WM_CLOSE, WM_CLOSE, PM_REMOVE) != FALSE) == closes);
    DestroyWindow(main);
}

TEST_CASE("A save to a missing folder recreates the folder on request and saves again", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    TemporaryDirectory const directory(L"np3-recreate-");
    std::filesystem::path const folder = directory.path / L"gone";
    Paths.CurrentFile = (folder / L"document.txt").wstring();
    fixture.dirty = true;
    app.saveError = ERROR_PATH_NOT_FOUND;
    app.onSave = [](AppFakes::Save const&) {
        if (app.saves.size() == 2) { app.saveError = ERROR_SUCCESS; }
    };
    app.infoBoxAnswer = IDYES;
    size_t saves = 2;
    size_t saveDialogs = 0;
    bool created = true;

    SECTION("The folder is created") {}
    SECTION("The folder exists by then") { std::filesystem::create_directories(folder); }
    SECTION("A file is in the folder's place")
    {
        std::ofstream(folder).put('x');
        saves = 1;
        created = false;
    }
    SECTION("Without recreation Save As is offered")
    {
        app.infoBoxAnswer = IDNO;
        saves = 1;
        saveDialogs = 1;
        created = false;
    }
    CommandFixture::Command(IDM_FILE_SAVE);
    CHECK(app.saves.size() == saves);
    CHECK(app.saveDialogs.size() == saveDialogs);
    CHECK(std::filesystem::is_directory(folder) == created);
}

TEST_CASE("A failed load is reported once, by its cause", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;
    EditFileIOStatus failure = {};
    bool reported = false;
    bool outOfMemory = false;

    SECTION("A read error")
    {
        reported = true;
    }
    SECTION("A failure the size check reported")
    {
        failure.bSizeReported = true;
    }
    SECTION("A declined unknown extension")
    {
        failure.bUnknownExt = true;
    }
    SECTION("Out of memory")
    {
        failure.bOutOfMemory = true;
        outOfMemory = true;
    }
    app.onLoad = [failure](EditFileIOStatus& status) {
        status.bSizeReported = failure.bSizeReported;
        status.bUnknownExt = failure.bUnknownExt;
        status.bOutOfMemory = failure.bOutOfMemory;
    };
    CHECK_FALSE(FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
    CHECK(app.messages.size() == (reported ? 1u : 0u));
    if (reported) { CHECK(app.messages[0].starts_with(L"Not loaded ")); }
    CHECK(app.errors.size() == (outOfMemory ? 1u : 0u));
    if (outOfMemory) {
        CHECK(app.errors[0].context == L"C:\\work\\next.txt");
        CHECK(app.errors[0].error == ERROR_NOT_ENOUGH_MEMORY);
    }
    CHECK(Paths.CurrentFile == L"C:\\work\\document.txt");
}

TEST_CASE("A failed load that cleared the document detaches it from its file", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    app.loadFails = true;
    bool outOfMemory = false;

    SECTION("Out of memory")
    {
        outOfMemory = true;
    }
    SECTION("After the size check reported it") {}
    app.onLoad = [outOfMemory](EditFileIOStatus& status) {
        status.bTextDiscarded = true;
        status.bOutOfMemory = outOfMemory;
        status.bSizeReported = !outOfMemory;
    };
    CHECK_FALSE(FileLoad(L"C:\\work\\huge.txt", FLF_None, 0, 0));
    CHECK(Paths.CurrentFile.empty());
    CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\huge.txt" });
    CHECK(app.errors.size() == (outOfMemory ? 1u : 0u));
    CHECK(app.messages.size() == (outOfMemory ? 0u : 1u));
}

TEST_CASE("Revert reloads the current file and keeps the save state when the reload fails", "[notepad3][filecommands]")
{
    CommandFixture fixture;
    Paths.CurrentFile = L"C:\\work\\current.txt";
    app.loadFails = true;
    CHECK_FALSE(FileRevert(false));
    CHECK(app.loads == std::vector<std::wstring>{ L"C:\\work\\current.txt" });
    CHECK(fixture.savePoints == 0);

    app.loadFails = false;
    CHECK(FileRevert(false));
    CHECK(fixture.savePoints == 1);

    Paths.CurrentFile.clear();
    app.loads.clear();
    CHECK_FALSE(FileRevert(false));
    CHECK(app.loads.empty());
}
