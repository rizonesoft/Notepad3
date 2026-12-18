#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <utility>

namespace {

// Sets the product globals the initial directory reads, and restores them.
class InitialDirectoryGlobals {
public:
    InitialDirectoryGlobals() : paths(Paths), settings(Settings), settings2(Settings2)
    {
        REQUIRE(Path_GetAppDirectoryText(appDirectory));
        Paths.CurrentFile.clear();
        Paths.WorkingDirectory = L"C:\\Working";
        Paths.ModuleDirectory = appDirectory;
        Settings.DefaultDirectoryOverride.clear();
        Settings.SaveRecentFiles = true;
        Settings2.DefaultDirectory.clear();
    }
    ~InitialDirectoryGlobals()
    {
        Paths = paths;
        Settings = settings;
        Settings2 = settings2;
    }
    InitialDirectoryGlobals(const InitialDirectoryGlobals&) = delete;
    InitialDirectoryGlobals& operator=(const InitialDirectoryGlobals&) = delete;

    std::wstring appDirectory;

private:
    PATHS_T paths;
    SETTINGS_T settings;
    SETTINGS2_T settings2;
};

std::pair<DWORD, std::wstring> OpenDirectory(LPCWSTR initial = L"")
{
    std::wstring directory;
    DWORD const error = _ResolveOpenInitialDir(initial, directory);
    return { error, directory };
}

std::wstring Open(LPCWSTR initial = L"")
{
    auto const [error, directory] = OpenDirectory(initial);
    CHECK(error == ERROR_SUCCESS);
    return directory;
}

}

TEST_CASE("The Open dialog starts in the most recent file's existing directory, after the configured ones", "[dialogs][initialdir]")
{
    ResetDialogsFakes();
    InitialDirectoryGlobals globals;
    std::wstring const appRecent = globals.appDirectory + L"\\Recent";
    dialogs.directories = { L"C:\\Working", L"C:\\Recent", L"C:\\Current", L"C:\\Override", L"C:\\Default",
                            L"C:\\Explicit", appRecent, L"C:\\" };

    SECTION("Without history, the working directory")
    {
        CHECK(Open() == L"C:\\Working");
        dialogs.mru = { L"" };
        CHECK(Open() == L"C:\\Working");
    }

    SECTION("The existing directory of a missing recent file; a drive root keeps its backslash")
    {
        dialogs.mru = { L"C:\\Recent\\deleted.txt" };
        CHECK(Open() == L"C:\\Recent");
        dialogs.mru = { L"C:\\file.txt" };
        CHECK(Open() == L"C:\\");
    }

    SECTION("Not when recent files are not saved, and never for the Save dialog")
    {
        dialogs.mru = { L"C:\\Recent\\deleted.txt" };
        Settings.SaveRecentFiles = false;
        CHECK(Open() == L"C:\\Working");
        Settings.SaveRecentFiles = true;
        std::wstring directory;
        CHECK(_CanonicalizeInitialDir(L"", directory, true) == ERROR_SUCCESS);
        CHECK(directory == L"C:\\Working");
    }

    SECTION("Only the newest entry counts")
    {
        dialogs.mru = { L"C:\\Missing\\file.txt", L"C:\\Recent\\older.txt" };
        CHECK(Open() == L"C:\\Working");
    }

    SECTION("Relative directories are relative to the program")
    {
        Paths.WorkingDirectory = L"Recent";
        CHECK(Open() == appRecent);
        Paths.WorkingDirectory = L"C:\\Working";
        dialogs.mru = { L"\"Recent\\file.txt\"" };
        CHECK(Open() == appRecent);
        CHECK(Open(L"Recent") == appRecent);
    }

    SECTION("An explicit directory, the current file, the menu default and the configured default come first, in that order")
    {
        dialogs.mru = { L"C:\\Recent\\file.txt" };
        Settings2.DefaultDirectory = L"C:\\Default";
        CHECK(Open() == L"C:\\Default");
        Settings.DefaultDirectoryOverride = L"C:\\Override";
        CHECK(Open() == L"C:\\Override");
        Paths.CurrentFile = L"C:\\Current\\file.txt";
        CHECK(Open() == L"C:\\Current");
        CHECK(Open(L"C:\\Explicit") == L"C:\\Explicit");
    }

    SECTION("A history entry of the longest path is read, a longer one fails")
    {
        dialogs.mru = { L"C:\\Recent\\" + std::wstring(PATHLONG_MAX_CCH - 10, L'x') };
        CHECK(Open() == L"C:\\Recent");
        dialogs.mru[0].push_back(L'x');
        auto const [error, directory] = OpenDirectory();
        CHECK(error == ERROR_INSUFFICIENT_BUFFER);
        CHECK(directory.empty());
    }

    SECTION("A failed query falls back like a missing directory, finally to Documents")
    {
        dialogs.mru = { L"C:\\Recent\\file.txt" };
        dialogs.failQueryPath = L"C:\\Recent";
        dialogs.failQueryError = ERROR_ACCESS_DENIED;
        CHECK(Open() == L"C:\\Working");
        dialogs.mru.clear();
        dialogs.failQueryPath = L"C:\\Working";
        CHECK(Open() == L"C:\\Documents");
        dialogs.failQueryPath.clear();
        Paths.WorkingDirectory = L"C:\\Missing";
        CHECK(Open() == L"C:\\Documents");
    }
}
