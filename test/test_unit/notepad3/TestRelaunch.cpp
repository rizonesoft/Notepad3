#include "AppFakes.h"
#include "Encoding.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "PathLib.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <filesystem>
#include <new>
#include <string>

namespace {

// Freeing memory clobbers the last error while this is set, as any call between a failure and its report may.
bool clobberLastErrorOnFree = false;

std::wstring Module()
{
    std::wstring module;
    REQUIRE(Path_GetModuleFilePathText(module));
    return module;
}

// RelaunchElevated in an unelevated process that may relaunch, with an active INI file.
class RelaunchFixture {
public:
    RelaunchFixture()
    {
        Flags.bDoRelaunchElevated = true;
        Paths.IniFile = L"C:\\Config\\settings.ini";
        Paths.WorkingDirectory = L"C:\\Work";
    }
    ~RelaunchFixture()
    {
        s_bIsProcessElevated = false;
        clobberLastErrorOnFree = false;
    }
    RelaunchFixture(const RelaunchFixture&) = delete;
    RelaunchFixture& operator=(const RelaunchFixture&) = delete;
};

AppFakes::Launch const& Launched()
{
    REQUIRE(app.launches.size() == 1);
    return app.launches.front();
}

}

void* operator new(size_t size)
{
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept
{
    std::free(memory);
    if (clobberLastErrorOnFree) { SetLastError(ERROR_INVALID_HANDLE); }
}
void operator delete(void* memory, size_t) noexcept { operator delete(memory); }

TEST_CASE("An elevated relaunch passes this command line, without /u and with the active INI file", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;
    app.commandLine = L"\"C:\\Program Files\\Notepad3.exe\" /u /n \"file.txt\"";

    SECTION("The INI file is inserted")
    {
        CHECK(RelaunchElevated(nullptr));
        CHECK(Launched().parameters == L"/f \"C:\\Config\\settings.ini\" /n \"file.txt\"");
        CHECK(Launched().verb == L"runas");
        CHECK(Launched().file == Module());
        CHECK(Launched().directory == L"C:\\Work");
    }
    SECTION("A load-only INI file is not: the elevated instance follows its redirect")
    {
        app.loadOnlyIni = true;
        CHECK(RelaunchElevated(nullptr));
        CHECK(Launched().parameters == L"/n \"file.txt\"");
    }
}

TEST_CASE("An elevated relaunch drops unquoted /u and inserts the INI file unless an INI option is given", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;
    auto const [arguments, expected] = GENERATE(table<LPCWSTR, LPCWSTR>({
        { L"/f \"C:\\other.ini\" -u /x", L"/f \"C:\\other.ini\" /x" },
        { L"/f \"C:\\folder /u name.ini\"", L"/f \"C:\\folder /u name.ini\"" },
        { L"  -U   /n \"my -u /f file.txt\"  /U", L"/f \"C:\\Config\\settings.ini\" /n \"my -u /f file.txt\"" },
        { L"/m \"a\\\" -u b\" -F x /update", L"/m \"a\\\" -u b\" -F x /update" },
        { L"/u C:\\Temp\\my  file.txt", L"/f \"C:\\Config\\settings.ini\" C:\\Temp\\my  file.txt" },
        { L"/fx local.ini /x", L"/fx local.ini /x" },
        { L"--F0 /x", L"--F0 /x" } }));
    CHECK(RelaunchElevated(arguments));
    CHECK(Launched().parameters == expected);
}

TEST_CASE("An elevated relaunch keeps its program path while the module cache is released", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;
    std::wstring const module = Module();
    app.onLaunch = [](SHELLEXECUTEINFOW const&) { Path_ReleaseCaches(); };
    CHECK(RelaunchElevated(L"/f x"));
    CHECK(Launched().file == module);
}

TEST_CASE("A failed elevated relaunch reports the shell's error", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;
    app.launchError = ERROR_CANCELLED;
    clobberLastErrorOnFree = true;
    bool const launched = RelaunchElevated(L"/x");
    DWORD const error = GetLastError();
    clobberLastErrorOnFree = false;
    CHECK_FALSE(launched);
    CHECK(error == ERROR_CANCELLED);
}

TEST_CASE("An elevated relaunch keeps to the command line limit, the INI file included", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;
    std::wstring const limit(CMDLN_LENGTH_LIMIT, L'x');

    SECTION("Longer than the limit")
    {
        CHECK_FALSE(RelaunchElevated((limit + L"x").c_str()));
        CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER);
        CHECK(app.launches.empty());
    }
    SECTION("At the limit")
    {
        Paths.IniFile.clear();
        CHECK(RelaunchElevated(limit.c_str()));
        CHECK(Launched().parameters.size() == CMDLN_LENGTH_LIMIT);
    }
    SECTION("At the limit with the INI file")
    {
        CHECK_FALSE(RelaunchElevated(limit.c_str()));
        CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER);
        CHECK(app.launches.empty());
    }
}

TEST_CASE("An elevated relaunch starts nothing without arguments or from an elevated process", "[notepad3][relaunch]")
{
    RelaunchFixture const fixture;

    SECTION("Nothing left but /u")
    {
        Paths.IniFile.clear();
        CHECK_FALSE(RelaunchElevated(L"/u"));
    }
    SECTION("Already elevated")
    {
        s_bIsProcessElevated = true;
        CHECK_FALSE(RelaunchElevated(L"/x"));
    }
    CHECK(app.launches.empty());
}

namespace {

// DoElevatedRelaunch with its snapshot in a temporary directory, the caret at line 3, column 5, and a UTF-8 document.
class SnapshotFixture : public RelaunchFixture {
public:
    SnapshotFixture()
    {
        GUID guid;
        REQUIRE(SUCCEEDED(CoCreateGuid(&guid)));
        WCHAR name[40];
        REQUIRE(StringFromGUID2(guid, name, ARRAYSIZE(name)) > 0);
        directory = std::filesystem::temp_directory_path() / (std::wstring(L"np3-relaunch-") + name);
        REQUIRE(std::filesystem::create_directory(directory));
        app.tempPath = directory.wstring() + L"\\";
        Paths.IniFile.clear();
        Paths.CurrentFile = L"C:\\Work\\document.txt";
        Encoding_Current(CPI_UTF8);
        scintilla.Install([this](UINT message, WPARAM, LPARAM) -> LRESULT {
            switch (message) {
            case SCI_GETCURRENTPOS: return 12;
            case SCI_LINEFROMPOSITION: return 2;
            case SCI_GETCOLUMN: return 4;
            case SCI_SETSAVEPOINT: ++savePoints; return 0;
            default: FAIL("Unexpected Scintilla message " << message); return 0;
            }
        });
    }
    ~SnapshotFixture()
    {
        std::error_code ignored;
        std::filesystem::remove_all(directory, ignored);
    }

    // The files left in the temporary directory.
    size_t Files() const
    {
        return static_cast<size_t>(std::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator()));
    }
    std::wstring Snapshot() const
    {
        REQUIRE(app.saves.size() == 1);
        return app.saves.front().path;
    }

    std::filesystem::path directory;
    int savePoints = 0;
    EditFileIOStatus status{};
};

}

TEST_CASE("An elevated relaunch hands over a held snapshot and waits until the elevated instance has loaded it", "[notepad3][relaunch]")
{
    SnapshotFixture fixture;
    bool eventOpen = false;
    app.onSave = [&](AppFakes::Save const& save) {
        // Others may read the snapshot, not change it, until the elevated instance confirms.
        HANDLE const reader = CreateFileW(save.path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(reader != INVALID_HANDLE_VALUE);
        if (reader != INVALID_HANDLE_VALUE) { CloseHandle(reader); }
        CHECK(CreateFileW(save.path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr) == INVALID_HANDLE_VALUE);
        CHECK(GetLastError() == ERROR_SHARING_VIOLATION);
    };
    app.onLaunch = [&](SHELLEXECUTEINFOW const&) {
        std::wstring const name = L"Local\\Notepad3_Relaunch_" + std::filesystem::path(fixture.Snapshot()).filename().wstring();
        HANDLE const loaded = OpenEventW(SYNCHRONIZE, FALSE, name.c_str());
        eventOpen = loaded != nullptr;
        if (loaded) { CloseHandle(loaded); }
    };
    CHECK(DoElevatedRelaunch(&fixture.status, true));

    std::wstring const snapshot = fixture.Snapshot();
    CHECK(snapshot.starts_with(fixture.directory.wstring() + L"\\NP3"));
    CHECK(snapshot.ends_with(L".txt"));
    CHECK(app.saves.front().flags == (FSF_SaveCopy | FSF_AsIs));
    CHECK(app.saves.front().target != nullptr);
    CHECK(Launched().parameters == L"/QS /UTF-8 /pos 1,2,300,400,96,0 /g 3,5 /tmpfbuf=\"" + snapshot + L"\"  \"C:\\Work\\document.txt\"");
    CHECK(eventOpen);
    CHECK(app.waitTimeouts == std::vector<DWORD>{ 30000 });
    CHECK(app.settingsSaves == 1);
    CHECK(fixture.savePoints == 1);
    CHECK(fixture.Files() == 0);
}

TEST_CASE("An elevated relaunch hands over a file without extension under its own name", "[notepad3][relaunch]")
{
    SnapshotFixture fixture;
    Paths.CurrentFile = L"C:\\Work\\Temp";
    CHECK(DoElevatedRelaunch(&fixture.status, false));
    CHECK(Launched().parameters.starts_with(L"/UTF-8 "));
    CHECK(Launched().parameters.ends_with(L" \"C:\\Work\\Temp\""));
    CHECK(fixture.savePoints == 1);
    CHECK(fixture.Files() == 0);
}

TEST_CASE("A snapshot named like its guard file reuses the guard", "[notepad3][relaunch]")
{
    SnapshotFixture fixture;
    Paths.CurrentFile = L"C:\\Work\\document.tmp";
    app.saveError = ERROR_WRITE_FAULT;
    CHECK_FALSE(DoElevatedRelaunch(&fixture.status, true));
    CHECK(fixture.Snapshot().ends_with(L".tmp"));
    CHECK(fixture.Files() == 0);
}

TEST_CASE("A failed elevated relaunch keeps the document unsaved and removes its files", "[notepad3][relaunch]")
{
    SnapshotFixture fixture;
    DWORD expected = ERROR_SUCCESS;
    size_t saves = 1;
    size_t launches = 0;

    SECTION("No temporary directory")
    {
        app.tempPathError = expected = ERROR_PATH_NOT_FOUND;
        saves = 0;
    }
    SECTION("The snapshot cannot be reserved")
    {
        app.createError = expected = ERROR_FILE_EXISTS;
        saves = 0;
    }
    SECTION("The snapshot cannot be written")
    {
        app.saveError = expected = ERROR_WRITE_FAULT;
    }
    SECTION("The elevated instance does not start")
    {
        app.launchError = expected = ERROR_CANCELLED;
        launches = 1;
    }
    SECTION("The elevated instance ends without confirming")
    {
        app.waitResult = WAIT_OBJECT_0 + 1;
        expected = ERROR_PROCESS_ABORTED;
        launches = 1;
    }
    SECTION("No document status")
    {
        CHECK_FALSE(DoElevatedRelaunch(nullptr, true));
        CHECK(Globals.dwLastError == ERROR_INVALID_PARAMETER);
        CHECK(app.saves.empty());
        return;
    }
    CHECK_FALSE(DoElevatedRelaunch(&fixture.status, true));
    CHECK(Globals.dwLastError == expected);
    CHECK(app.saves.size() == saves);
    CHECK(app.launches.size() == launches);
    CHECK_FALSE(Flags.bDoRelaunchElevated);
    CHECK(fixture.savePoints == 0);
    CHECK(app.messages.empty());
    CHECK(fixture.Files() == 0);
}

TEST_CASE("An unconfirmed elevated relaunch reports and keeps the snapshot for the elevated instance", "[notepad3][relaunch]")
{
    SnapshotFixture fixture;
    app.waitResult = WAIT_TIMEOUT;
    CHECK_FALSE(DoElevatedRelaunch(&fixture.status, true));
    CHECK(Globals.dwLastError == ERROR_TIMEOUT);
    CHECK(app.messages == std::vector<std::wstring>{ L"Unconfirmed " + fixture.Snapshot() });
    CHECK(fixture.savePoints == 0);
    CHECK(fixture.Files() == 2);
}
