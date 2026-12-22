#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "PathLib.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

// A real drop of the files, freed by DragFinish.
HDROP NewDrop(std::vector<std::wstring> const& files)
{
    size_t chars = 1;
    for (std::wstring const& file : files) { chars += file.size() + 1; }
    HGLOBAL const memory = GlobalAlloc(GHND, sizeof(DROPFILES) + chars * sizeof(WCHAR));
    REQUIRE(memory);
    auto* const header = static_cast<DROPFILES*>(GlobalLock(memory));
    header->pFiles = sizeof(DROPFILES);
    header->fWide = TRUE;
    auto* names = reinterpret_cast<WCHAR*>(header + 1);
    for (std::wstring const& file : files) {
        std::copy(file.begin(), file.end(), names);
        names += file.size() + 1;
    }
    GlobalUnlock(memory);
    return static_cast<HDROP>(memory);
}

// Drops into a window without one: the temporary folder is <dir>\temp, the local application data folder <dir>\local,
// other files are in <dir>\work; the document is clean unless dirty, and nothing watches it.
class DropFixture {
public:
    DropFixture() : previousWatching(FileWatching)
    {
        std::filesystem::create_directories(temp);
        std::filesystem::create_directories(work);
        app.tempPath = temp.wstring() + L"\\";
        app.localAppData = local.wstring();
        Settings2.MaxFileDropInstances = 5;
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
        scintilla.Install([this](UINT message, WPARAM, LPARAM) -> LRESULT { return message == SCI_GETMODIFY ? dirty : 0; });
    }
    ~DropFixture()
    {
        s_dropSnapshots.clear();
        s_fileWatch.changed = s_fileWatch.deleted = false;
        FileWatching = previousWatching;
    }
    DropFixture(const DropFixture&) = delete;
    DropFixture& operator=(const DropFixture&) = delete;

    static std::wstring File(std::filesystem::path const& path)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path).put('x');
        return path.wstring();
    }
    std::filesystem::path Drops() const { return temp / L"Notepad3" / L"drops"; }
    // The names in the snapshot folder.
    std::vector<std::wstring> Snapshots() const
    {
        std::vector<std::wstring> names;
        if (std::filesystem::exists(Drops())) {
            for (auto const& entry : std::filesystem::directory_iterator(Drops())) { names.push_back(entry.path().filename().wstring()); }
        }
        return names;
    }
    // The file as the drop's entry index.
    DWORD Prepare(std::wstring const& file, DropEntry& entry, UINT index = 0) const
    {
        HDROP const drop = NewDrop(std::vector<std::wstring>(index + 1, file));
        DWORD const error = _PrepareDropEntry(drop, index, entry);
        GlobalFree(drop);
        return error;
    }
    void Drop(std::vector<std::wstring> const& files) const
    {
        CHECK(MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(NewDrop(files)), 0) == 0);
    }

    TemporaryDirectory const directory{ L"np3-drop-" };
    std::filesystem::path const temp = directory.path / L"temp";
    std::filesystem::path const local = directory.path / L"local";
    std::filesystem::path const work = directory.path / L"work";
    bool dirty = false;

private:
    FILEWATCHING_T const previousWatching;
};

std::wstring SnapshotPrefix()
{
    return L"np3drop-" + std::to_wstring(GetCurrentProcessId()) + L"-";
}

}

TEST_CASE("A drop during a wait is ignored", "[notepad3][drop]")
{
    DropFixture fixture;
    std::wstring const file = (fixture.work / L"dropped.txt").wstring();
    std::filesystem::create_directories(fixture.work);
    std::ofstream(file).put('x');
    app.attributes = DWORD{ FILE_ATTRIBUTE_NORMAL };
    bool const waiting = GENERATE(false, true);
    app.waitingForFileJob = waiting;
    InstallFileWatching(true);
    ULONG const generation = s_fileWatch.generation;
    fixture.Drop({ file });
    CHECK((s_fileWatch.generation == generation) == waiting);
    app.waitingForFileJob = false;
}

TEST_CASE("A dropped name is read whole and queried", "[notepad3][drop]")
{
    DropFixture fixture;
    DropEntry entry;

    SECTION("Longer than a short path")
    {
        app.attributes = FILE_ATTRIBUTE_NORMAL;
        std::wstring const file = L"C:\\folder\\" + std::wstring(2200, L'a') + L"\\file.txt";
        CHECK(fixture.Prepare(file, entry) == ERROR_SUCCESS);
        CHECK(entry.isOk);
        CHECK_FALSE(entry.snapshot);
        CHECK(entry.orig == file);
        CHECK(entry.eff == file);
    }
    SECTION("A read that copies nothing")
    {
        app.failDropReadAt = 0;
        CHECK(fixture.Prepare(DropFixture::File(fixture.work / L"other.txt"), entry) == ERROR_INVALID_DATA);
        CHECK_FALSE(entry.isOk);
    }
    SECTION("Longer than the longest path")
    {
        CHECK(fixture.Prepare(std::wstring(PATHLONG_MAX_CCH, L'a'), entry) == ERROR_INSUFFICIENT_BUFFER);
        CHECK_FALSE(entry.isOk);
    }
    SECTION("A failed query")
    {
        app.queryError = ERROR_ACCESS_DENIED;
        CHECK(fixture.Prepare(DropFixture::File(fixture.work / L"other.txt"), entry) == ERROR_ACCESS_DENIED);
        CHECK_FALSE(entry.isOk);
    }
    SECTION("A missing file is unusable without an error")
    {
        CHECK(fixture.Prepare((fixture.work / L"missing.txt").wstring(), entry) == ERROR_SUCCESS);
        CHECK_FALSE(entry.isOk);
    }
    SECTION("A directory")
    {
        CHECK(fixture.Prepare(fixture.work.wstring(), entry) == ERROR_SUCCESS);
        CHECK(entry.isOk);
        CHECK(entry.isDir);
        CHECK(entry.eff == fixture.work.wstring());
    }
}

TEST_CASE("A file in a temporary folder is copied into the snapshot folder", "[notepad3][drop]")
{
    DropFixture fixture;
    std::filesystem::path folder;
    SECTION("The temporary folder") { folder = fixture.temp; }
    SECTION("Temp in the local application data folder") { folder = fixture.local / L"Temp"; }
    SECTION("The internet cache") { folder = fixture.local / L"Microsoft" / L"Windows" / L"INetCache"; }
    std::wstring const file = DropFixture::File(folder / L"archive.txt");
    DropEntry entry;
    CHECK(fixture.Prepare(file, entry, 2) == ERROR_SUCCESS);
    CHECK(entry.isOk);
    CHECK(entry.snapshot);
    CHECK(entry.orig == file);
    std::filesystem::path const snapshot(entry.eff);
    CHECK(snapshot.parent_path() == fixture.Drops());
    CHECK(snapshot.filename().wstring().starts_with(SnapshotPrefix()));
    CHECK(snapshot.filename().wstring().ends_with(L"-2-archive.txt"));
    CHECK(std::filesystem::file_size(snapshot) == 1);
    CHECK(std::filesystem::exists(file));
}

TEST_CASE("A file outside the temporary folders is used in place", "[notepad3][drop]")
{
    DropFixture fixture;
    std::wstring const file = DropFixture::File(fixture.work / L"other.txt");

    SECTION("With the local application data folder") {}
    SECTION("Without it")
    {
        app.knownFolderError = ERROR_FILE_NOT_FOUND;
    }
    DropEntry entry;
    CHECK(fixture.Prepare(file, entry) == ERROR_SUCCESS);
    CHECK(entry.isOk);
    CHECK_FALSE(entry.snapshot);
    CHECK(entry.eff == file);
    CHECK(fixture.Snapshots().empty());
}

TEST_CASE("A snapshot or a temporary folder that fails fails the entry", "[notepad3][drop]")
{
    DropFixture fixture;
    std::wstring file = DropFixture::File(fixture.temp / L"archive.txt");
    DWORD expected = ERROR_SUCCESS;

    SECTION("A denied copy")
    {
        app.copyError = expected = ERROR_ACCESS_DENIED;
    }
    SECTION("A snapshot name in use")
    {
        app.copyError = expected = ERROR_FILE_EXISTS;
    }
    SECTION("A file in place of the snapshot folder")
    {
        DropFixture::File(fixture.temp / L"Notepad3");
        expected = ERROR_FILE_EXISTS;
    }
    SECTION("A snapshot name longer than a short path")
    {
        app.attributes = FILE_ATTRIBUTE_NORMAL;
        file = (fixture.temp / std::wstring(MAX_PATH_EXPLICIT, L'a')).wstring();
        expected = ERROR_INSUFFICIENT_BUFFER;
    }
    SECTION("No temporary folder")
    {
        app.tempPathError = expected = ERROR_PATH_NOT_FOUND;
    }
    SECTION("No memory for the local application data folder")
    {
        file = DropFixture::File(fixture.work / L"other.txt");
        app.knownFolderError = expected = ERROR_OUTOFMEMORY;
    }
    SECTION("No buffer for it")
    {
        file = DropFixture::File(fixture.work / L"other.txt");
        app.knownFolderError = expected = ERROR_INSUFFICIENT_BUFFER;
    }
    DropEntry entry;
    CHECK(fixture.Prepare(file, entry) == expected);
    CHECK_FALSE(entry.isOk);
    CHECK_FALSE(entry.snapshot);
    CHECK(fixture.Snapshots().empty());
}

TEST_CASE("A registered snapshot is deleted once it is not the current file", "[notepad3][drop]")
{
    DropFixture fixture;
    DropEntry entry;
    REQUIRE(fixture.Prepare(DropFixture::File(fixture.temp / L"archive.txt"), entry) == ERROR_SUCCESS);
    CHECK(_RegisterDropSnapshot(entry.eff.c_str()));
    CHECK(_RegisterDropSnapshot(entry.eff.c_str()));
    CHECK(s_dropSnapshots.size() == 1);

    SECTION("The current file stays until all are dropped")
    {
        Paths.CurrentFile = entry.eff;
        _CleanupDropSnapshots(false);
        CHECK(std::filesystem::exists(entry.eff));
        CHECK(s_dropSnapshots.size() == 1);
        _CleanupDropSnapshots(true);
    }
    SECTION("Another current file")
    {
        Paths.CurrentFile = (fixture.work / L"other.txt").wstring();
        _CleanupDropSnapshots(false);
    }
    SECTION("No current file")
    {
        _CleanupDropSnapshots(false);
    }
    CHECK_FALSE(std::filesystem::exists(entry.eff));
    CHECK(s_dropSnapshots.empty());
}

TEST_CASE("A file outside the snapshot folder registers as nothing to delete", "[notepad3][drop]")
{
    DropFixture fixture;
    CHECK(_RegisterDropSnapshot(DropFixture::File(fixture.work / L"other.txt").c_str()));
    CHECK(s_dropSnapshots.empty());
}

TEST_CASE("Stale snapshots are pruned, except the current file", "[notepad3][drop]")
{
    DropFixture fixture;
    // A tick ahead of now marks a snapshot from before the last restart.
    std::wstring const stale = SnapshotPrefix() + L"18446744073709551000-0-a.txt";
    std::wstring const current = SnapshotPrefix() + L"18446744073709551000-1-b.txt";
    std::wstring const fresh = SnapshotPrefix() + std::to_wstring(GetTickCount64()) + L"-0-c.txt";
    std::wstring const foreign = L"other.txt";
    for (std::wstring const& name : { stale, current, fresh, foreign }) { DropFixture::File(fixture.Drops() / name); }
    Paths.CurrentFile = (fixture.Drops() / current).wstring();

    SECTION("Listed") {}
    SECTION("A listing that fails after its files")
    {
        app.listError = ERROR_ACCESS_DENIED;
    }
    _PruneOldDropSnapshots(60 * 60);
    std::vector<std::wstring> left = fixture.Snapshots();
    std::sort(left.begin(), left.end());
    std::vector<std::wstring> expected{ current, fresh, foreign };
    std::sort(expected.begin(), expected.end());
    CHECK(left == expected);
}

TEST_CASE("A dropped file that cannot be used is reported once, after the drop is finished", "[notepad3][drop]")
{
    DropFixture fixture;
    std::wstring const other = DropFixture::File(fixture.work / L"other.txt");
    app.copyError = ERROR_ACCESS_DENIED;

    SECTION("One of three: the others open")
    {
        fixture.Drop({ DropFixture::File(fixture.temp / L"archive.txt"), other, fixture.work.wstring() });
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].context == L"Drop file");
        CHECK(app.openDialogs == std::vector<std::wstring>{ fixture.work.wstring() });
    }
    SECTION("Two of three: the first error and the count")
    {
        fixture.Drop({ DropFixture::File(fixture.temp / L"one.txt"), DropFixture::File(fixture.temp / L"two.txt"), other });
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].context == L"Drop file (2 of 3 not opened)");
    }
    CHECK(app.errors[0].error == ERROR_ACCESS_DENIED);
    CHECK(app.dropFinishes == std::vector<size_t>{ 0 });
    CHECK(app.newWindows == std::vector<std::wstring>{ other });
    CHECK(fixture.Snapshots().empty());
}

TEST_CASE("A dropped missing file is reported without an error", "[notepad3][drop]")
{
    DropFixture fixture;
    fixture.Drop({ (fixture.work / L"missing.txt").wstring() });
    CHECK(app.errors.empty());
    CHECK(app.messages == std::vector<std::wstring>{ L"No file" });
    CHECK(app.newWindows.empty());
}

TEST_CASE("A snapshot opened in a new window is left to it", "[notepad3][drop]")
{
    DropFixture fixture;
    fixture.dirty = true;
    fixture.Drop({ DropFixture::File(fixture.temp / L"archive.txt") });
    REQUIRE(app.newWindows.size() == 1);
    CHECK(std::filesystem::path(app.newWindows[0]).parent_path() == fixture.Drops());
    CHECK(fixture.Snapshots().size() == 1);
    CHECK(s_dropSnapshots.empty());
}

TEST_CASE("A snapshot no window opens is deleted after the drop", "[notepad3][drop]")
{
    DropFixture fixture;
    InstanceWindows instances;
    std::wstring const file = DropFixture::File(fixture.temp / L"a.txt");

    SECTION("The new window fails")
    {
        fixture.dirty = true;
        app.newWindowFails = true;
        fixture.Drop({ file });
        CHECK(app.newWindows.size() == 1);
    }
    SECTION("Over the limit of new windows: one warning for both files")
    {
        fixture.dirty = true;
        Settings2.MaxFileDropInstances = 0;
        fixture.Drop({ file, DropFixture::File(fixture.temp / L"b.txt") });
        CHECK(app.messages == std::vector<std::wstring>{ L"Limit 0" });
        CHECK(app.newWindows.empty());
    }
    SECTION("Another instance holds the file")
    {
        Flags.bSingleFileInstance = true;
        HWND const holder = instances.Instance(file);
        fixture.Drop({ file });
        CHECK(app.foregroundWindows == std::vector<HWND>{ holder });
        CHECK(app.newWindows.empty());
    }
    SECTION("Looking for another instance fails")
    {
        Flags.bSingleFileInstance = true;
        std::wstring tooLong = L"C:\\lookup\\";
        tooLong.resize(PATHLONG_MAX_CCH, L'x');
        instances.Instance(tooLong);
        fixture.Drop({ file });
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].context == L"FindOtherInstance");
        CHECK(app.newWindows.empty());
    }
    CHECK(fixture.Snapshots().empty());
    CHECK(s_dropSnapshots.empty());
}

TEST_CASE("A drop discards a clean document whose file is gone", "[notepad3][drop]")
{
    DropFixture fixture;
    s_fileWatch.changed = true;
    bool discarded = false;

    SECTION("Gone")
    {
        Paths.CurrentFile = (fixture.work / L"gone.txt").wstring();
        discarded = true;
    }
    SECTION("Still there")
    {
        Paths.CurrentFile = DropFixture::File(fixture.work / L"changed.txt");
    }
    SECTION("A failed query keeps it")
    {
        Paths.CurrentFile = (fixture.work / L"gone.txt").wstring();
        app.queryError = ERROR_ACCESS_DENIED;
    }
    SECTION("A dirty document is kept")
    {
        Paths.CurrentFile = (fixture.work / L"gone.txt").wstring();
        fixture.dirty = true;
    }
    fixture.Drop({ fixture.work.wstring() });
    CHECK(s_fileWatch.changed == !discarded);
}
