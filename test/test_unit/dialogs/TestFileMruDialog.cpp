#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include "Dialogs.h"
#include "Notepad3.h"
#include "PathLib.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <commctrl.h>
#include <string>
#include <vector>

namespace {

std::wstring Executable()
{
    WCHAR path[MAX_PATH];
    REQUIRE(GetModuleFileNameW(nullptr, path, ARRAYSIZE(path)) > 0);
    return path;
}

// The recent-files dialog's environment: the dialog saves and loads no list, and its settings are restored.
class MruDialogFixture {
public:
    MruDialogFixture() : settings(Settings), canSaveIniFile(Globals.bCanSaveIniFile)
    {
        ResetDialogsFakes();
        Settings.SaveRecentFiles = false;
        Globals.bCanSaveIniFile = false;
        dialogs.files = { executable };
        dialogs.directories = { directory };
    }
    ~MruDialogFixture()
    {
        // The icon thread writes to the fakes; the next test resets them, and process exit destroys them.
        WaitForIconThreads();
        Settings = settings;
        Globals.bCanSaveIniFile = canSaveIniFile;
    }
    MruDialogFixture(const MruDialogFixture&) = delete;
    MruDialogFixture& operator=(const MruDialogFixture&) = delete;

    std::wstring const executable = Executable();
    std::wstring const directory = executable.substr(0, executable.find_last_of(L'\\'));
    std::wstring const missing = directory + L"\\missing\\file.txt";

private:
    SETTINGS_T const settings;
    bool const canSaveIniFile;
};

// Opens the dialog on path; script drives it hidden and ends it.
bool RunDialog(std::wstring& path, std::function<void(HWND)> script)
{
    dialogs.dialogScript = std::move(script);
    return FileMRUDlg(nullptr, path);
}

HWND List(HWND hwnd) { return GetDlgItem(hwnd, IDC_FILEMRU); }

void Command(HWND hwnd, int id) { SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0); }

void Select(HWND hwnd, int item)
{
    ListView_SetItemState(List(hwnd), item, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
}

int Selected(HWND hwnd) { return ListView_GetNextItem(List(hwnd), -1, LVNI_SELECTED); }

bool Enabled(HWND hwnd, int id) { return IsWindowEnabled(GetDlgItem(hwnd, id)) != FALSE; }

// Dialogs.cpp's error format, from DialogsStrings.rc: context|system text|error code.
void CheckReported(LPCWSTR context, DWORD error)
{
    REQUIRE(dialogs.messages.size() == 1);
    std::wstring const& message = dialogs.messages.front();
    CAPTURE(message);
    CHECK(message.starts_with(std::wstring(context) + L"|"));
    CHECK(message.ends_with(L"|" + std::to_wstring(error)));
}

}

TEST_CASE("The recent-files dialog lists the entries and opens the selected existing file", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path = L"previous";

    SECTION("The entry after the current one is selected, and OK opens it")
    {
        dialogs.mru = { fixture.missing, fixture.executable };
        CHECK(RunDialog(path, [](HWND hwnd) {
            CHECK_FALSE(IsWindowVisible(hwnd));
            CHECK(ListView_GetItemCount(List(hwnd)) == 2);
            CHECK(Selected(hwnd) == 1);
            CHECK(Enabled(hwnd, IDOK));
            CHECK(Enabled(hwnd, IDC_REMOVE));
            Command(hwnd, IDOK);
        }));
        CHECK(path == fixture.executable);
        CHECK(dialogs.ended == std::vector<INT_PTR>{ IDOK });
        CHECK(dialogs.messages.empty());
    }
    SECTION("A quoted entry opens its path")
    {
        dialogs.mru = { L" \"" + fixture.executable + L"\" " };
        CHECK(RunDialog(path, [](HWND hwnd) { Command(hwnd, IDOK); }));
        CHECK(path == fixture.executable);
    }
    SECTION("Cancel keeps the path")
    {
        dialogs.mru = { fixture.executable };
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) { Command(hwnd, IDCANCEL); }));
        CHECK(path == L"previous");
    }
    SECTION("An entry longer than a path leaves the list empty, and OK only beeps")
    {
        dialogs.mru = { fixture.executable, std::wstring(PATHLONG_MAX_CCH + 1ull, L'x') };
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) {
            CHECK(ListView_GetItemCount(List(hwnd)) == 0);
            CHECK_FALSE(Enabled(hwnd, IDOK));
            CHECK_FALSE(Enabled(hwnd, IDC_REMOVE));
            Command(hwnd, IDOK);
            Command(hwnd, IDCANCEL);
        }));
        CHECK(dialogs.diagnostics == 1);
        CHECK(dialogs.beeps == 1);
        CHECK(dialogs.messages.empty());
        CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
    }
    SECTION("An entry of exactly the longest path is listed")
    {
        dialogs.mru = { std::wstring(static_cast<size_t>(PATHLONG_MAX_CCH), L'x') };
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) {
            CHECK(ListView_GetItemCount(List(hwnd)) == 1);
            Command(hwnd, IDCANCEL);
        }));
        CHECK(dialogs.diagnostics == 0);
    }
}

TEST_CASE("The recent-files dialog reports a selected entry it cannot read", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path = L"previous";
    dialogs.mru = { fixture.executable };

    auto const openWithText = [&path](std::wstring text) {
        return RunDialog(path, [text](HWND hwnd) mutable {
            ListView_SetItemText(List(hwnd), 0, 0, text.data());
            Command(hwnd, IDOK);
            Command(hwnd, IDCANCEL);
        });
    };
    SECTION("An empty quoted path")
    {
        CHECK_FALSE(openWithText(L"\"\""));
        CheckReported(L"FileMRUDlg", ERROR_GEN_FAILURE);
    }
    SECTION("A text longer than a path")
    {
        CHECK_FALSE(openWithText(std::wstring(PATHLONG_MAX_CCH + 1ull, L'x')));
        CheckReported(L"FileMRUDlg", ERROR_INSUFFICIENT_BUFFER);
    }
    CHECK(path == L"previous");
    CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
    CHECK(dialogs.deletedEntries.empty());
}

TEST_CASE("The recent-files dialog removes a missing file after confirmation, never the current one", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path = L"previous";
    dialogs.mru = { fixture.executable, fixture.missing };
    auto const run = [&path](int command) {
        return RunDialog(path, [command](HWND hwnd) {
            REQUIRE(Selected(hwnd) == 1);
            Command(hwnd, command);
            Command(hwnd, IDCANCEL);
        });
    };

    SECTION("OK on a missing file asks, and Yes removes it")
    {
        dialogs.messageResult = IDYES;
        CHECK_FALSE(run(IDOK));
        CHECK(dialogs.messages.size() == 1);
        CHECK(dialogs.deletedEntries == std::vector<int>{ 1 });
    }
    SECTION("No keeps it")
    {
        dialogs.messageResult = IDNO;
        CHECK_FALSE(run(IDOK));
        CHECK(dialogs.messages.size() == 1);
        CHECK(dialogs.deletedEntries.empty());
    }
    SECTION("A refresh while the question is open removes nothing and beeps")
    {
        dialogs.messageResult = IDYES;
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) {
            dialogs.onMessage = [hwnd] { SendMessageW(hwnd, WM_COMMAND, IDC_FILEMRU_UPDATE_VIEW, 0); };
            Command(hwnd, IDOK);
            dialogs.onMessage = nullptr;
            Command(hwnd, IDCANCEL);
        }));
        CHECK(dialogs.deletedEntries.empty());
        CHECK(dialogs.beeps == 1);
    }
    SECTION("Remove deletes without asking")
    {
        CHECK_FALSE(run(IDC_REMOVE));
        CHECK(dialogs.messages.empty());
        CHECK(dialogs.deletedEntries == std::vector<int>{ 1 });
    }
    SECTION("Remove keeps the current file")
    {
        dialogs.currentEntry = 1;
        CHECK_FALSE(run(IDC_REMOVE));
        CHECK(dialogs.messages.empty());
        CHECK(dialogs.deletedEntries.empty());
    }
    SECTION("A failed query is reported, and the entry is neither opened nor removed")
    {
        dialogs.failQueryPath = fixture.missing;
        dialogs.failQueryError = ERROR_ACCESS_DENIED;
        CHECK_FALSE(run(IDOK));
        CheckReported(fixture.missing.c_str(), ERROR_ACCESS_DENIED);
        CHECK(dialogs.deletedEntries.empty());
    }
    CHECK(path == L"previous");
    CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
}

TEST_CASE("Browsing for a renamed recent file replaces its entry and opens it", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path = L"previous";
    dialogs.mru = { fixture.executable, fixture.missing };
    auto const browse = [&path] {
        return RunDialog(path, [](HWND hwnd) {
            Command(hwnd, IDC_MRU_BROWSE_RENAMED);
            Command(hwnd, IDCANCEL);
        });
    };

    SECTION("The chosen file replaces the entry")
    {
        dialogs.fileDialogResult = fixture.executable;
        CHECK(browse());
        CHECK(path == fixture.executable);
        CHECK(dialogs.deletedEntries == std::vector<int>{ 1 });
        CHECK(dialogs.ended == std::vector<INT_PTR>{ IDOK, IDCANCEL });
    }
    SECTION("The current file's entry stays")
    {
        dialogs.fileDialogResult = fixture.executable;
        dialogs.currentEntry = 1;
        CHECK(browse());
        CHECK(path == fixture.executable);
        CHECK(dialogs.deletedEntries.empty());
    }
    SECTION("A cancelled file dialog changes nothing")
    {
        CHECK_FALSE(browse());
        CHECK(path == L"previous");
        CHECK(dialogs.deletedEntries.empty());
        CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
    }
    SECTION("A refresh while the file dialog is open changes nothing and beeps")
    {
        dialogs.fileDialogResult = fixture.executable;
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) {
            dialogs.onFileDialog = [hwnd] { SendMessageW(hwnd, WM_COMMAND, IDC_FILEMRU_UPDATE_VIEW, 0); };
            Command(hwnd, IDC_MRU_BROWSE_RENAMED);
            Command(hwnd, IDCANCEL);
        }));
        CHECK(path == L"previous");
        CHECK(dialogs.deletedEntries.empty());
        CHECK(dialogs.beeps == 1);
    }
    CHECK(dialogs.fileDialogs == 1);
    CHECK(dialogs.messages.empty());
}

TEST_CASE("The recent-files dialog copies the shell form of a path", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path;
    auto const copy = [&path](std::wstring entry, int command) {
        dialogs.mru = { std::move(entry) };
        dialogs.clipboard.clear();
        CHECK_FALSE(RunDialog(path, [command](HWND hwnd) {
            Command(hwnd, command);
            Command(hwnd, IDCANCEL);
        }));
        REQUIRE(dialogs.clipboard.size() == 1);
        return dialogs.clipboard.front();
    };

    CHECK(copy(L"\\\\?\\UNC\\server\\share\\file.txt", IDC_MRU_COPY_FULLPATH) == L"\\\\server\\share\\file.txt");
    CHECK(copy(L"\\\\?\\UNC\\server\\share\\file.txt", IDC_MRU_COPY_DIRPATH) == L"\\\\server\\share");
    CHECK(copy(L"\\\\?\\UNC\\server\\share\\file.txt", IDC_MRU_COPY_FILENAME) == L"file.txt");
    CHECK(copy(L"\\\\?\\C:\\long-directory\\file.txt", IDC_MRU_COPY_FULLPATH) == L"C:\\long-directory\\file.txt");
    std::wstring longest = L"\\\\?\\C:\\";
    longest.resize(PATHLONG_MAX_CCH, L'x');
    CHECK(copy(longest, IDC_MRU_COPY_FULLPATH) == longest.substr(4));
    CHECK(dialogs.messages.empty());
}

TEST_CASE("Open folder reveals a recent file in Explorer, or explores its nearest existing folder", "[dialogs][filemru]")
{
    MruDialogFixture const fixture;
    std::wstring path;
    auto const openFolder = [&path](std::wstring entry) {
        dialogs.mru = { std::move(entry) };
        CHECK_FALSE(RunDialog(path, [](HWND hwnd) {
            Command(hwnd, IDC_MRU_OPEN_FOLDER);
            Command(hwnd, IDCANCEL);
        }));
    };

    SECTION("An existing file is selected in its folder")
    {
        openFolder(fixture.executable);
        CHECK(dialogs.parsed == std::vector<std::wstring>{ fixture.executable });
        CHECK(dialogs.selections == 1);
        CHECK(dialogs.pidlsFreed == 1);
        CHECK(dialogs.explored.empty());
    }
    SECTION("A failed selection explores the folder")
    {
        dialogs.selectResult = E_FAIL;
        openFolder(fixture.executable);
        CHECK(dialogs.pidlsFreed == 1);
        CHECK(dialogs.explored == std::vector<std::wstring>{ fixture.directory });
    }
    SECTION("An unparsed path explores the folder")
    {
        dialogs.parseSucceeds = false;
        openFolder(fixture.executable);
        CHECK(dialogs.selections == 0);
        CHECK(dialogs.explored == std::vector<std::wstring>{ fixture.directory });
    }
    SECTION("A missing file explores its nearest existing folder")
    {
        openFolder(fixture.missing);
        CHECK(dialogs.parsed.empty());
        CHECK(dialogs.explored == std::vector<std::wstring>{ fixture.directory });
    }
    SECTION("A failed exploration beeps")
    {
        dialogs.exploreSucceeds = false;
        openFolder(fixture.missing);
        CHECK(dialogs.beeps == 1);
    }
    SECTION("A failed query is reported and opens nothing")
    {
        dialogs.failQueryPath = fixture.executable;
        dialogs.failQueryError = ERROR_ACCESS_DENIED;
        openFolder(fixture.executable);
        CheckReported(L"FileMRUDlg", ERROR_ACCESS_DENIED);
        CHECK(dialogs.parsed.empty());
        CHECK(dialogs.explored.empty());
        return;
    }
    CHECK(dialogs.messages.empty());
}

TEST_CASE("Revealing a file in Explorer beeps only when it fails", "[dialogs][filemru]")
{
    ResetDialogsFakes();
    CHECK(ShellRevealInExplorer(L"\\\\?\\C:\\long-directory\\file.txt"));
    CHECK(dialogs.parsed == std::vector<std::wstring>{ L"C:\\long-directory\\file.txt" });
    CHECK(dialogs.beeps == 0);
    dialogs.selectResult = E_FAIL;
    CHECK_FALSE(ShellRevealInExplorer(L"C:\\long-directory\\file.txt"));
    CHECK(dialogs.pidlsFreed == 2);
    CHECK(dialogs.beeps == 1);
    CHECK(dialogs.messages.empty());
}
