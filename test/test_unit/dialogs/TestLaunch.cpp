#include "DialogsFakes.h"
#include "Dialogs.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <shellapi.h>
#include <string>

namespace {

std::wstring Executable()
{
    WCHAR path[MAX_PATH];
    REQUIRE(GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)) > 0);
    return path;
}

// The globals a launch reads, and the settings the directory-list dialogs write, restored afterwards.
class LaunchFixture {
public:
    LaunchFixture() : paths(Paths), settings(Settings), settings2(Settings2), flags(Flags)
    {
        ResetDialogsFakes();
        Paths.IniFile = L"C:\\Settings Folder\\Notepad3.ini";
        Paths.WorkingDirectory = L"C:\\Work";
        Paths.CurrentFile.clear();
        StringCchCopyW(Settings2.AppUserModelID, ARRAYSIZE(Settings2.AppUserModelID), L"NP3.Test");
        Flags.ShellUseSystemMRU = false;
        Flags.bSingleFileInstance = false;
        Flags.bStickyWindowPosition = true;
    }
    ~LaunchFixture()
    {
        Paths = paths;
        Settings = settings;
        Settings2 = settings2;
        Flags = flags;
    }
    LaunchFixture(const LaunchFixture&) = delete;
    LaunchFixture& operator=(const LaunchFixture&) = delete;

private:
    PATHS_T const paths;
    SETTINGS_T const settings;
    SETTINGS2_T const settings2;
    FLAGS_T const flags;
};

void Command(HWND hwnd, int id) { SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0); }

// The next directory-list dialog: OK, then Cancel if OK did not end it.
void ChooseInNextDialog()
{
    dialogs.dialogScript = [](HWND hwnd) {
        Command(hwnd, IDOK);
        if (dialogs.ended.empty()) { Command(hwnd, IDCANCEL); }
    };
}

}

TEST_CASE("A new window starts this program with the settings file, the instance mode and the file", "[dialogs][launch]")
{
    LaunchFixture const fixture;

    SECTION("The file and the settings file are quoted, and the working directory is kept")
    {
        CHECK(DialogNewWindow(nullptr, false, L"C:\\Notes\\some file.txt", nullptr));
        REQUIRE(dialogs.launches.size() == 1);
        auto const& launch = dialogs.launches.front();
        CHECK(launch.file == Executable());
        CHECK(launch.parameters == L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"C:\\Settings Folder\\Notepad3.ini\" -n \"C:\\Notes\\some file.txt\"");
        CHECK(launch.directory == L"C:\\Work");
        CHECK(launch.mask == (SEE_MASK_NOASYNC | SEE_MASK_NOZONECHECKS));
        CHECK(launch.show == SW_SHOWNORMAL);
        CHECK(dialogs.saves == 0);
    }
    SECTION("Quoted paths stay as they are")
    {
        Paths.IniFile = L"\"already quoted.ini\"";
        CHECK(DialogNewWindow(nullptr, false, L"\"already quoted.txt\"", nullptr));
        REQUIRE(dialogs.launches.size() == 1);
        CHECK(dialogs.launches[0].parameters == L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"already quoted.ini\" -n \"already quoted.txt\"");
    }
    SECTION("A load-only settings file is not passed: the new window follows its redirection itself")
    {
        dialogs.loadOnlyIni = true;
        CHECK(DialogNewWindow(nullptr, false, L"file.txt", nullptr));
        REQUIRE(dialogs.launches.size() == 1);
        CHECK(dialogs.launches[0].parameters == L"-appid=\"NP3.Test\" -sysmru=\"0\" -n \"file.txt\"");
    }
    SECTION("Without a settings file, a single-file instance with the system MRU; the given position unless sticky")
    {
        Paths.IniFile.clear();
        Flags.bSingleFileInstance = true;
        Flags.ShellUseSystemMRU = true;
        CHECK(DialogNewWindow(nullptr, false, nullptr, nullptr));
        Flags.bStickyWindowPosition = false;
        WININFO position{ -1, -2, 100, 200, true, 80, 144 };
        CHECK(DialogNewWindow(nullptr, false, L"", &position));
        REQUIRE(dialogs.launches.size() == 2);
        CHECK(dialogs.launches[0].parameters == L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns");
        CHECK(dialogs.launches[1].parameters == L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns -pos -1,-2,100,200,144,1,80");
    }
    SECTION("Saving first: a refused save starts nothing")
    {
        CHECK(DialogNewWindow(nullptr, true, nullptr, nullptr));
        dialogs.saveResult = false;
        CHECK_FALSE(DialogNewWindow(nullptr, true, nullptr, nullptr));
        CHECK(dialogs.saves == 2);
        CHECK(dialogs.launches.size() == 1);
    }
    SECTION("A failed launch is the result")
    {
        dialogs.launchSucceeds = false;
        CHECK_FALSE(DialogNewWindow(nullptr, false, nullptr, nullptr));
        CHECK(dialogs.launches.size() == 1);
    }
    CHECK(dialogs.messages.empty());
}

TEST_CASE("Favorites returns the chosen item, and beeps without one", "[dialogs][launch]")
{
    LaunchFixture const fixture;
    std::wstring favorite = L"C:\\original.txt";
    ChooseInNextDialog();

    SECTION("A chosen file")
    {
        dialogs.dirListItem = L"C:\\Favorites\\example.txt";
        dialogs.dirListItemType = DLE_FILE;
        CHECK(FavoritesDlg(nullptr, favorite));
        CHECK(favorite == L"C:\\Favorites\\example.txt");
        CHECK(dialogs.beeps == 0);
    }
    SECTION("No selection")
    {
        CHECK_FALSE(FavoritesDlg(nullptr, favorite));
        CHECK(favorite == L"C:\\original.txt");
        CHECK(dialogs.beeps == 1);
        CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
    }
}

TEST_CASE("Open With starts the chosen program on the quoted file in the current file's directory", "[dialogs][launch]")
{
    LaunchFixture const fixture;
    dialogs.dirListItem = L"C:\\Tools\\editor.exe";
    dialogs.dirListItemType = DLE_FILE;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    auto const openWith = [](LPCWSTR file) {
        ChooseInNextDialog();
        return OpenWithDlg(nullptr, file);
    };

    SECTION("The file is quoted unless it is")
    {
        CHECK(openWith(L"C:\\Work\\a document with a long filename.txt"));
        CHECK(openWith(L"\"already quoted.txt\""));
        CHECK(openWith(nullptr));
        REQUIRE(dialogs.launches.size() == 3);
        CHECK(dialogs.launches[0].file == L"C:\\Tools\\editor.exe");
        CHECK(dialogs.launches[0].parameters == L"\"C:\\Work\\a document with a long filename.txt\"");
        CHECK(dialogs.launches[0].directory == L"C:\\Work");
        CHECK(dialogs.launches[1].parameters == L"\"already quoted.txt\"");
        CHECK(dialogs.launches[2].parameters == L"\"\"");
    }
    SECTION("Without a current file, no directory")
    {
        Paths.CurrentFile.clear();
        CHECK(openWith(L"file.txt"));
        REQUIRE(dialogs.launches.size() == 1);
        CHECK(dialogs.launches[0].directory.empty());
    }
    SECTION("Cancelled, nothing starts")
    {
        dialogs.dirListItemType = DLE_NONE;
        CHECK_FALSE(openWith(L"file.txt"));
        CHECK(dialogs.launches.empty());
        CHECK(dialogs.messages.empty());
    }
}
