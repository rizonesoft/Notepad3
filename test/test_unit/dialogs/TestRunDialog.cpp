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

// The Run dialog's environment: the current file's directory is the launch directory; Paths is restored.
class RunFixture {
public:
    RunFixture() : paths(Paths)
    {
        ResetDialogsFakes();
        Paths.CurrentFile = L"C:\\Work\\document.txt";
    }
    ~RunFixture() { Paths = paths; }
    RunFixture(const RunFixture&) = delete;
    RunFixture& operator=(const RunFixture&) = delete;

private:
    PATHS_T const paths;
};

void Command(HWND hwnd, int id) { SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0); }

std::wstring CommandLine(HWND hwnd)
{
    std::wstring text(static_cast<size_t>(GetWindowTextLengthW(GetDlgItem(hwnd, IDC_COMMANDLINE))) + 1, L'\0');
    text.resize(GetDlgItemTextW(hwnd, IDC_COMMANDLINE, text.data(), static_cast<int>(text.size())));
    return text;
}

// Opens the Run dialog, sets the command line, clicks command and cancels if that did not end the dialog.
INT_PTR Run(std::wstring const& commandLine, int command = IDOK, std::wstring* result = nullptr)
{
    dialogs.dialogScript = [&](HWND hwnd) {
        REQUIRE(SetDlgItemTextW(hwnd, IDC_COMMANDLINE, commandLine.c_str()));
        Command(hwnd, command);
        if (result) { *result = CommandLine(hwnd); }
        if (dialogs.ended.empty()) { Command(hwnd, IDCANCEL); }
    };
    return RunDlg(nullptr, L"");
}

// The launch the Run dialog made.
DialogsFakes::Launch const& Launched()
{
    REQUIRE(dialogs.launches.size() == 1);
    return dialogs.launches.front();
}

}

TEST_CASE("The Run dialog starts the command in the current file's directory and closes", "[dialogs][run]")
{
    RunFixture const fixture;

    SECTION("A program and its arguments")
    {
        CHECK(Run(L"notepad.exe /a") == IDOK);
        CHECK(Launched().file == L"notepad.exe");
        CHECK(Launched().parameters == L"/a");
        CHECK(Launched().directory == L"C:\\Work");
        CHECK(Launched().mask == SEE_MASK_DEFAULT);
    }
    SECTION("A quoted program, in double or single quotes")
    {
        CHECK(Run(L"\"C:\\Program Files\\app.exe\" /argument") == IDOK);
        CHECK(Launched().file == L"C:\\Program Files\\app.exe");
        CHECK(Launched().parameters == L"/argument");
        dialogs.launches.clear();
        dialogs.ended.clear();
        CHECK(Run(L"'notepad.exe'") == IDOK);
        CHECK(Launched().file == L"notepad.exe");
    }
    SECTION("Environment variables expand, also within quotes and to arguments longer than the line")
    {
        REQUIRE(SetEnvironmentVariableW(L"NP3_RUN_TEST", L"C:\\Program Files"));
        CHECK(Run(L"\"%NP3_RUN_TEST%\\app.exe\" /argument") == IDOK);
        std::wstring const longArgument(9000, L'x');
        REQUIRE(SetEnvironmentVariableW(L"NP3_RUN_LONG", longArgument.c_str()));
        dialogs.ended.clear();
        CHECK(Run(L"notepad.exe %NP3_RUN_LONG%") == IDOK);
        SetEnvironmentVariableW(L"NP3_RUN_TEST", nullptr);
        SetEnvironmentVariableW(L"NP3_RUN_LONG", nullptr);
        REQUIRE(dialogs.launches.size() == 2);
        CHECK(dialogs.launches[0].file == L"C:\\Program Files\\app.exe");
        CHECK(dialogs.launches[1].parameters == longArgument);
    }
    SECTION("This program by name is started from its own path, without the zone check")
    {
        CHECK(Run(L"Notepad3 /test") == IDOK);
        CHECK(Launched().file == Executable());
        CHECK(Launched().parameters == L"/test");
        CHECK((Launched().mask & SEE_MASK_NOZONECHECKS) != 0);
    }
    SECTION("A failed launch keeps the dialog open")
    {
        dialogs.launchSucceeds = false;
        CHECK(Run(L"notepad.exe /a") == IDCANCEL);
        CHECK(dialogs.launches.size() == 1);
    }
    CHECK(dialogs.diagnostics == 0);
}

TEST_CASE("The Run dialog's launch directory is the current file's, a drive root with its backslash", "[dialogs][run]")
{
    RunFixture const fixture;
    auto const [file, directory] = GENERATE(table<LPCWSTR, LPCWSTR>({
        { L"C:\\Work\\document.txt", L"C:\\Work" },
        { L"C:\\document.txt", L"C:\\" },
        { L"C:", L"C:\\" },
        { L"1:\\document.txt", L"1:\\" },
        { L"filename.txt", L"filename.txt" },
        { L"\\", L"" } }));
    Paths.CurrentFile = file;
    CHECK(Run(L"notepad.exe") == IDOK);
    CHECK(Launched().directory == directory);
}

TEST_CASE("The Run dialog starts in no directory without a current file", "[dialogs][run]")
{
    RunFixture const fixture;
    Paths.CurrentFile.clear();
    CHECK(Run(L"notepad.exe") == IDOK);
    CHECK_FALSE(Launched().directory);
}

TEST_CASE("The Run dialog starts nothing for a line without a program or longer than the limit", "[dialogs][run]")
{
    RunFixture const fixture;
    std::wstring const line = GENERATE(std::wstring(L"\"\" /argument"), std::wstring(L"''"), std::wstring(L" \t "),
                                       std::wstring(CMDLN_LENGTH_LIMIT + 1, L'x'));
    CHECK(Run(line) == IDCANCEL);
    CHECK(dialogs.launches.empty());
    CHECK(dialogs.diagnostics == 1);
}

TEST_CASE("The Run dialog enables OK only for a line that names a program within the limit", "[dialogs][run]")
{
    RunFixture const fixture;
    auto const [line, enabled] = GENERATE(table<std::wstring, bool>({
        { L"", false },
        { L" \t ", false },
        { L"\"\" --argument", false },
        { L"\"C:\\Program Files\\app.exe\" /argument", true },
        { L"notepad.exe file.txt", true },
        { std::wstring(CMDLN_LENGTH_LIMIT, L'x'), true },
        { std::wstring(CMDLN_LENGTH_LIMIT + 1, L'x'), false },
        { std::wstring(CMDLN_LENGTH_LIMIT, L' ') + L"x", false } }));
    bool okEnabled = !enabled;
    dialogs.dialogScript = [&](HWND hwnd) {
        REQUIRE(SetDlgItemTextW(hwnd, IDC_COMMANDLINE, line.c_str()));
        Command(hwnd, IDC_COMMANDLINE);
        okEnabled = IsWindowEnabled(GetDlgItem(hwnd, IDOK)) != FALSE;
        Command(hwnd, IDCANCEL);
    };
    RunDlg(nullptr, L"");
    CHECK(okEnabled == enabled);
}

TEST_CASE("Browsing in the Run dialog replaces the program and keeps the arguments", "[dialogs][run]")
{
    RunFixture const fixture;
    dialogs.fileDialogResult = L"C:\\Program Files\\chosen.exe";
    std::wstring result;

    SECTION("The chosen program is quoted; the dialog starts at the old one's name")
    {
        Run(L"\"C:\\Old Folder\\old.exe\" /argument", IDC_SEARCHEXE, &result);
        CHECK(result == L"\"C:\\Program Files\\chosen.exe\" /argument");
        CHECK(dialogs.fileDialogNames == std::vector<std::wstring>{ L"old.exe" });
    }
    SECTION("Environment variables expand first")
    {
        REQUIRE(SetEnvironmentVariableW(L"NP3_RUN_BROWSE", L"C:\\Tools"));
        Run(L"%NP3_RUN_BROWSE%\\old.exe /test", IDC_SEARCHEXE, &result);
        SetEnvironmentVariableW(L"NP3_RUN_BROWSE", nullptr);
        CHECK(result == L"\"C:\\Program Files\\chosen.exe\" /test");
    }
    SECTION("Cancelled, the line stays")
    {
        dialogs.fileDialogResult.reset();
        Run(L"notepad.exe /unchanged", IDC_SEARCHEXE, &result);
        CHECK(result == L"notepad.exe /unchanged");
    }
    SECTION("A line longer than the limit is not browsed")
    {
        std::wstring const line(CMDLN_LENGTH_LIMIT + 1, L'x');
        Run(line, IDC_SEARCHEXE, &result);
        CHECK(result == line);
        CHECK(dialogs.fileDialogs == 0);
        CHECK(dialogs.diagnostics == 1);
    }
    SECTION("A choice that makes the line too long keeps it")
    {
        std::wstring const line = L"old.exe " + std::wstring(CMDLN_LENGTH_LIMIT - 8, L'x');
        Run(line, IDC_SEARCHEXE, &result);
        CHECK(result == line);
        CHECK(dialogs.fileDialogs == 1);
        CHECK(dialogs.diagnostics == 1);
    }
    CHECK(dialogs.launches.empty());
    CHECK(dialogs.ended == std::vector<INT_PTR>{ IDCANCEL });
}
