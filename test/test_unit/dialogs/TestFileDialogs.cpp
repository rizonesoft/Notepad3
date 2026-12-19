#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include "Dialogs.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <vector>

namespace {

constexpr LPCWSTR selected = L"D:\\selected long directory\\selected file.txt";

// The file dialogs' environment: no configured, current or recent directory; the globals are restored.
class FileDialogFixture {
public:
    FileDialogFixture() : paths(Paths), settings(Settings), settings2(Settings2)
    {
        ResetDialogsFakes();
        Paths.CurrentFile.clear();
        Paths.WorkingDirectory.clear();
        Settings.DefaultDirectoryOverride.clear();
        Settings2.DefaultDirectory.clear();
        Settings.SaveRecentFiles = true;
        dialogs.directories = { L"C:\\Initial" };
        dialogs.fileDialogResult = selected;
    }
    ~FileDialogFixture()
    {
        Paths = paths;
        Settings = settings;
        Settings2 = settings2;
    }
    FileDialogFixture(const FileDialogFixture&) = delete;
    FileDialogFixture& operator=(const FileDialogFixture&) = delete;

private:
    PATHS_T const paths;
    SETTINGS_T const settings;
    SETTINGS2_T const settings2;
};

bool Show(bool save, std::wstring& path, LPCWSTR initialDirectory)
{
    return save ? DialogsFileSaveDlg(nullptr, path, initialDirectory, nullptr, nullptr, 0)
                : DialogsFileOpenDlg(nullptr, path, initialDirectory, nullptr, nullptr, 0);
}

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

TEST_CASE("The file dialogs start at the given folder and file and return the chosen file", "[dialogs][filedialog]")
{
    FileDialogFixture const fixture;
    bool const save = GENERATE(false, true);
    CAPTURE(save);

    SECTION("The file name of the path and the folder are preset")
    {
        std::wstring path = L"C:\\old\\file.txt";
        CHECK(Show(save, path, L"C:\\Initial"));
        CHECK(path == selected);
        CHECK(dialogs.fileDialogNames == std::vector<std::wstring>{ L"file.txt" });
        CHECK(dialogs.fileDialogFolders == std::vector<std::wstring>{ L"C:\\Initial" });
    }
    SECTION("An empty path presets no file name, an empty folder none")
    {
        std::wstring path;
        CHECK(Show(save, path, L""));
        CHECK(path == selected);
        CHECK(dialogs.fileDialogNames.empty());
        CHECK(dialogs.fileDialogFolders.empty());
    }
    SECTION("Cancel keeps the path")
    {
        dialogs.fileDialogResult.reset();
        std::wstring path = L"C:\\old\\file.txt";
        CHECK_FALSE(Show(save, path, L"C:\\Initial"));
        CHECK(path == L"C:\\old\\file.txt");
    }
    CHECK(dialogs.fileDialogs == 1);
    CHECK(dialogs.messages.empty());
    CHECK(dialogs.shellObjects == 0);
}

TEST_CASE("A file dialog result that cannot be read is reported and keeps the path", "[dialogs][filedialog]")
{
    FileDialogFixture const fixture;
    bool const save = GENERATE(false, true);
    CAPTURE(save);
    using enum DialogsFakes::ResultFault;
    auto const [fault, error] = GENERATE(table<DialogsFakes::ResultFault, DWORD>({
        { Result, ERROR_OUTOFMEMORY }, { NoItem, ERROR_GEN_FAILURE }, { Name, ERROR_OUTOFMEMORY } }));
    dialogs.resultFault = fault;

    std::wstring path = L"C:\\old\\file.txt";
    CHECK_FALSE(Show(save, path, L"C:\\Initial"));
    CHECK(path == L"C:\\old\\file.txt");
    CheckReported(save ? L"SaveFileDlg" : L"OpenFileDlg", error);
    CHECK(dialogs.shellObjects == 0);
}

TEST_CASE("Open and Save As start in the resolved directory", "[dialogs][filedialog]")
{
    FileDialogFixture const fixture;
    std::wstring path = L"C:\\old\\file.txt";

    SECTION("Open")
    {
        CHECK(OpenFileDlg(nullptr, path, L"C:\\Initial"));
    }
    SECTION("Save As")
    {
        CHECK(SaveFileDlg(nullptr, path, L"C:\\Initial"));
    }
    CHECK(path == selected);
    CHECK(dialogs.fileDialogFolders == std::vector<std::wstring>{ L"C:\\Initial" });
    CHECK(dialogs.fileDialogNames == std::vector<std::wstring>{ L"file.txt" });
    CHECK(dialogs.messages.empty());
}

TEST_CASE("Open reports a directory it cannot resolve and shows no dialog", "[dialogs][filedialog]")
{
    FileDialogFixture const fixture;
    dialogs.mru = { L"C:\\Recent\\" + std::wstring(static_cast<size_t>(PATHLONG_MAX_CCH), L'x') };
    std::wstring path = L"C:\\old\\file.txt";
    CHECK_FALSE(OpenFileDlg(nullptr, path, L""));
    CHECK(path == L"C:\\old\\file.txt");
    CheckReported(L"OpenFileDlg", ERROR_INSUFFICIENT_BUFFER);
    CHECK(dialogs.fileDialogs == 0);
}
