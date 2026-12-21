#include "AppFakes.h"
#include "FindReplace.h"
#include "Helpers.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <shellapi.h>
#include <string>
#include <vector>

namespace {

// The startup arguments empty, before and after each test, in C:\startup as program and working directory.
class StartupFixture {
public:
    StartupFixture()
    {
        Reset();
        Paths.ModuleDirectory = L"C:\\startup";
        Paths.WorkingDirectory = L"C:\\startup";
    }
    ~StartupFixture() { Reset(); }
    StartupFixture(const StartupFixture&) = delete;
    StartupFixture& operator=(const StartupFixture&) = delete;

private:
    static void Reset()
    {
        s_argFilePath.clear();
        for (auto& file : s_fileList) { file.clear(); }
        s_cFileList = 0;
        s_cchiFileList = 0;
        s_relaunchElevatedFile.clear();
        s_IsThisAnElevatedRelaunch = false;
        s_flagLexerSpecified = false;
        s_schemeArg.reset();
        s_wchTitleExcerpt[0] = L'\0';
        s_flagChangeNotify = FILE_WATCHING_MODE::FWM_NO_INIT;
        s_flagQuietCreate = false;
        s_bAutoLoadedMostRecent = false;
        s_iInitialLexer = 0;
        g_flagMatchText = 0;
        SetFindPattern(L"");
    }
};

std::vector<std::wstring> Arguments(std::wstring const& command)
{
    int count = 0;
    LPWSTR* const arguments = CommandLineToArgvW(command.c_str(), &count);
    REQUIRE(arguments);
    std::vector<std::wstring> result(arguments, arguments + count);
    LocalFree(arguments);
    return result;
}

// The four strings a receiver reads after wchData.
std::vector<std::wstring> ReceivedStrings(LPnp3params params)
{
    std::vector<std::wstring> strings;
    LPCWSTR text = &params->wchData;
    for (int i = 0; i < 4; ++i) {
        strings.emplace_back(text);
        text = StrEndW(text, 0) + 1;
    }
    return strings;
}

}

TEST_CASE("Startup takes the program directory, and the current directory unless it is unknown or empty", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Paths.ModuleDirectory = L"previous-module-directory";
    Paths.WorkingDirectory = L"previous-working-directory";

    SECTION("Without the program directory nothing changes")
    {
        app.appDirectory.reset();
        CHECK_FALSE(_InitializeStartupDirectories());
        CHECK(Paths.ModuleDirectory == L"previous-module-directory");
        CHECK(Paths.WorkingDirectory == L"previous-working-directory");
    }
    SECTION("The current directory")
    {
        CHECK(_InitializeStartupDirectories());
        CHECK(Paths.ModuleDirectory == L"C:\\Program Files\\Notepad3");
        CHECK(Paths.WorkingDirectory == L"C:\\Work");
    }
    SECTION("An unknown current directory is the program's")
    {
        app.currentDirectory.reset();
        CHECK(_InitializeStartupDirectories());
        CHECK(Paths.WorkingDirectory == L"C:\\Program Files\\Notepad3");
    }
    SECTION("An empty one too")
    {
        app.currentDirectory = L"";
        CHECK(_InitializeStartupDirectories());
        CHECK(Paths.WorkingDirectory == L"C:\\Program Files\\Notepad3");
    }
}

TEST_CASE("An early startup error shows the system's message, else its code", "[notepad3][startup]")
{
    StartupFixture const fixture;
    _ReportEarlyStartupError(ERROR_PATH_NOT_FOUND);
    app.systemMessage.reset();
    _ReportEarlyStartupError(ERROR_PATH_NOT_FOUND);
    CHECK(app.messageBoxes == std::vector<std::wstring>{ L"System message", L"0x00000003" });
}

TEST_CASE("The command line names one file, quoted as given, or several after a dash", "[notepad3][startup]")
{
    StartupFixture const fixture;

    SECTION("One file")
    {
        app.commandLine = L"notepad3.exe \"C:\\some folder\\file.txt\"";
        CHECK(ParseCommandLine() == ERROR_SUCCESS);
        CHECK(s_argFilePath == L"\"C:\\some folder\\file.txt\"");
        CHECK(s_cFileList == 1);
        CHECK(s_fileList[0] == L"\"C:\\some folder\\file.txt\"");
    }
    SECTION("Several, separated by tabs")
    {
        app.commandLine = L"notepad3.exe\t-\t\"C:\\one folder\\one.txt\"\t\"C:\\two.txt\"";
        CHECK(ParseCommandLine() == ERROR_SUCCESS);
        CHECK(Globals.CmdLnFlag_MultiFileArg == 1);
        CHECK(s_cFileList == 2);
        CHECK(s_fileList[0] == L"\"C:\\one folder\\one.txt\"");
        CHECK(s_fileList[1] == L"C:\\two.txt");
    }
    SECTION("Several, separated by blanks")
    {
        app.commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\"";
        CHECK(ParseCommandLine() == ERROR_SUCCESS);
        CHECK(Globals.CmdLnFlag_MultiFileArg == 1);
        CHECK(s_argFilePath == L"\"C:\\one.txt\" \"C:\\two.txt\"");
        CHECK(s_cFileList == 2);
        CHECK(s_fileList[0] == L"C:\\one.txt");
        CHECK(s_fileList[1] == L"C:\\two.txt");
    }
}

TEST_CASE("The command line fails for a root-relative file without a working directory", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Paths.WorkingDirectory.clear();
    app.commandLine = L"notepad3.exe \\startup\\file.txt";
    CHECK(ParseCommandLine() == ERROR_PATH_NOT_FOUND);
    CHECK(s_cFileList == 0);
}

TEST_CASE("The command line of an elevated relaunch names its snapshot", "[notepad3][startup]")
{
    StartupFixture const fixture;
    app.commandLine = L"notepad3.exe /tmpfbuf=C:\\startup\\recovery.tmp";
    CHECK(ParseCommandLine() == ERROR_SUCCESS);
    CHECK(s_IsThisAnElevatedRelaunch);
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");
}

TEST_CASE("Without a file the most recent one opens, once, unquoted and not for a single-file instance", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Settings.AutoLoadMRUFile = true;
    app.recentFiles = { L"\"C:\\startup\\recent.txt\"" };

    SECTION("Opened once")
    {
        CHECK(CheckAutoLoadMostRecent());
        CHECK(s_argFilePath == L"C:\\startup\\recent.txt");
        CHECK_FALSE(CheckAutoLoadMostRecent());
    }
    SECTION("A path longer than a path can be is read once")
    {
        app.recentFiles = { std::wstring(PATHLONG_MAX_CCH, L'x') };
        (void)CheckAutoLoadMostRecent();
        CHECK(app.recentReads == 1);
    }
    SECTION("Not for a single-file instance")
    {
        Globals.CmdLnFlag_SingleFileInstance = 1;
        CHECK_FALSE(CheckAutoLoadMostRecent());
        CHECK(s_argFilePath.empty());
    }
}

TEST_CASE("A most recent file that failed to autoload leaves the list only while it is missing", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Settings.AutoLoadMRUFile = true;
    app.recentFiles = { L"C:\\startup\\recent.txt", L"C:\\startup\\older.txt" };
    REQUIRE(CheckAutoLoadMostRecent());

    SECTION("Missing on a present volume: removed")
    {
        app.attributes = INVALID_FILE_ATTRIBUTES;
        app.onQuery = [] { app.attributes = FILE_ATTRIBUTE_DIRECTORY; }; // the root, queried second
        ForgetMissingMostRecent(s_argFilePath.c_str());
        CHECK(app.recentFiles == std::vector<std::wstring>{ L"C:\\startup\\older.txt" });
    }
    SECTION("Missing on an absent volume: kept")
    {
        app.attributes = INVALID_FILE_ATTRIBUTES;
        ForgetMissingMostRecent(s_argFilePath.c_str());
        CHECK(app.recentFiles.size() == 2);
    }
    SECTION("Existing: kept")
    {
        app.attributes = FILE_ATTRIBUTE_NORMAL;
        ForgetMissingMostRecent(s_argFilePath.c_str());
        CHECK(app.recentFiles.size() == 2);
    }
    SECTION("Failed query: kept")
    {
        app.queryError = ERROR_ACCESS_DENIED;
        ForgetMissingMostRecent(s_argFilePath.c_str());
        CHECK(app.recentFiles.size() == 2);
    }
}

TEST_CASE("A missing file that was not autoloaded keeps the recent files", "[notepad3][startup]")
{
    StartupFixture const fixture;
    app.recentFiles = { L"C:\\startup\\recent.txt" };
    app.attributes = INVALID_FILE_ATTRIBUTES;
    ForgetMissingMostRecent(L"C:\\startup\\recent.txt");
    CHECK(app.recentFiles.size() == 1);
}

TEST_CASE("A startup file argument gets the working directory's drive when root-relative, else stays", "[notepad3][startup]")
{
    StartupFixture const fixture;
    auto const [input, expected] = GENERATE(table<LPCWSTR, LPCWSTR>({
        { L"C:\\long path\\file.txt", L"C:\\long path\\file.txt" },
        { L"\\folder\\file.txt", L"C:\\folder\\file.txt" },
        { L"relative\\file.txt", L"relative\\file.txt" },
        { L"C:relative.txt", L"C:relative.txt" },
        { L"\\\\server\\share", L"\\\\server\\share" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share\\file.txt" },
        { L"\\\\?\\C:\\long\\file.txt", L"\\\\?\\C:\\long\\file.txt" },
        { L"\\\\?\\UNC\\server\\share\\file.txt", L"\\\\?\\UNC\\server\\share\\file.txt" },
        { L"\\\\.\\UNC\\server\\share\\file.txt", L"\\\\.\\UNC\\server\\share\\file.txt" },
        { L"\"C:\\one.txt\" \"C:\\two.txt\"", L"\"C:\\one.txt\" \"C:\\two.txt\"" } }));
    CHECK(_PrepareStartupArgument(input) == ERROR_SUCCESS);
    CHECK(s_argFilePath == expected);
}

TEST_CASE("A startup file argument may be the current one", "[notepad3][startup]")
{
    StartupFixture const fixture;
    s_argFilePath = L"C:\\a-long-aliased-startup-argument.txt";
    CHECK(_PrepareStartupArgument(s_argFilePath.c_str()) == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\a-long-aliased-startup-argument.txt");
}

TEST_CASE("An elevated relaunch's snapshot path is taken as given", "[notepad3][startup]")
{
    StartupFixture const fixture;
    s_relaunchElevatedFile = L"old";
    _PrepareElevatedStartupPath(L"C:\\startup\\recovery.tmp");
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");
}

TEST_CASE("The INI file option takes a long quoted path, resolves a relative one, and /f0 drops the INI file", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Paths.ModuleDirectory = L"C:\\module";
    Paths.IniFile = L"previous.ini";
    size_t const len = 8192;
    std::wstring option(len, L'\0');
    std::wstring rest(len, L'\0');
    auto const run = [&](LPCWSTR name, std::wstring const& arguments) {
        REQUIRE(SUCCEEDED(StringCchCopyW(option.data(), len, name)));
        REQUIRE(SUCCEEDED(StringCchCopyW(rest.data(), len, arguments.c_str())));
        ParseCmdLnOption(option.data(), rest.data(), len);
    };

    SECTION("No INI file")
    {
        run(L"f0", L"");
        CHECK(Globals.CmdLnFlag_NoIniFile);
        CHECK(Paths.IniFile.empty());
    }
    SECTION("A long quoted path, and the rest of the command line")
    {
        Globals.CmdLnFlag_NoIniFile = true;
        std::wstring const ini = L"C:\\" + std::wstring(4000, L'i') + L"\\Notepad3.ini";
        run(L"f", L"\"" + ini + L"\" file.txt");
        CHECK(Paths.IniFile == L"\\\\?\\" + ini);
        CHECK_FALSE(Globals.CmdLnFlag_NoIniFile);
        CHECK(std::wstring(rest.c_str()) == L"file.txt");
    }
    SECTION("An absolute path, beside the program or not")
    {
        run(L"f", L"C:\\config\\Notepad3.ini");
        CHECK(Paths.IniFile == L"C:\\config\\Notepad3.ini");
        run(L"fx", L"C:\\config\\other.ini");
        CHECK(Paths.IniFile == L"C:\\config\\other.ini");
    }
    SECTION("A relative path: in the working directory, and with /fx in the program's")
    {
        run(L"f", L"config\\my.ini");
        CHECK(Paths.IniFile == L"C:\\startup\\config\\my.ini");
        run(L"fx", L"config\\my.ini");
        CHECK(Paths.IniFile == L"C:\\module\\config\\my.ini");
        CHECK_FALSE(Globals.CmdLnFlag_NoIniFile);
    }
}

TEST_CASE("A single-file instance looks for its file, made absolute, in the other instances", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Flags.bSingleFileInstance = true;
    s_argFilePath = L"file.txt";
    CHECK_FALSE(ActivatePrevInst(true));
    CHECK(s_argFilePath == L"C:\\startup\\file.txt");
    CHECK(app.windowEnumerations == 1);
}

TEST_CASE("A startup handoff that cannot be allocated is reported, or logged for the recent file", "[notepad3][startup]")
{
    StartupFixture const fixture;

    SECTION("Reported")
    {
        app.failAllocAt = 1;
        CHECK(_AllocateStartupParams(sizeof(np3params), true) == nullptr);
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].error == ERROR_OUTOFMEMORY);
    }
    SECTION("Logged")
    {
        app.failAllocAt = 1;
        CHECK(_AllocateStartupParams(sizeof(np3params), false) == nullptr);
        CHECK(app.diagnostics == 1);
        CHECK(app.errors.empty());
    }
    SECTION("Not sent")
    {
        app.failAllocAt = 1;
        _SendStartupParams(nullptr, nullptr, true);
        CHECK(app.errors.size() == 1);
        CHECK(app.copyData.empty());
    }
    SECTION("Allocated empty")
    {
        LPnp3params const params = _AllocateStartupParams(sizeof(np3params), true);
        REQUIRE(params);
        CHECK_FALSE(params->flagFileSpecified);
        CHECK(params->wchData == L'\0');
        FreeMem(params);
    }
}

TEST_CASE("A startup handoff carries the file, scheme, title excerpt and find pattern in slots of their own", "[notepad3][startup]")
{
    StartupFixture const fixture;
    s_flagLexerSpecified = true;
    s_schemeArg = L"Web Source Code";
    REQUIRE(SUCCEEDED(StringCchCopyW(s_wchTitleExcerpt, MIDSZ_BUFFER, L"excerpt")));
    SetFindPattern(L"needle");
    g_flagMatchText = 1;
    s_flagChangeNotify = FILE_WATCHING_MODE::FWM_AUTORELOAD;
    s_flagQuietCreate = true;
    auto const receive = [] {
        REQUIRE(app.copyData.size() == 1);
        std::vector<BYTE>& sent = app.copyData.front();
        COPYDATASTRUCT received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(sent.size()), sent.data() };
        LPnp3params const copy = _CopyStartupParams(&received);
        REQUIRE(copy);
        return copy;
    };

    SECTION("With a file")
    {
        std::wstring const file = L"\"C:\\startup\\some file.txt\"";
        _SendStartupParams(nullptr, file.c_str(), true);
        LPnp3params const copy = receive();
        CHECK(copy->flagFileSpecified);
        CHECK(copy->iInitialLexer == -1);
        CHECK(copy->flagTitleExcerpt);
        CHECK(copy->flagMatchText == 1);
        CHECK(copy->flagChangeNotify == FILE_WATCHING_MODE::FWM_AUTORELOAD);
        CHECK(copy->flagQuietCreate);
        CHECK(ReceivedStrings(copy) == std::vector<std::wstring>{ file, L"Web Source Code", L"excerpt", L"needle" });
        FreeMem(copy);
    }
    SECTION("Without a file the title excerpt and the file's flags stay out")
    {
        s_schemeArg.reset();
        s_iInitialLexer = 7;
        _SendStartupParams(nullptr, nullptr, true);
        LPnp3params const copy = receive();
        CHECK_FALSE(copy->flagFileSpecified);
        CHECK(copy->iInitialLexer == 7);
        CHECK_FALSE(copy->flagTitleExcerpt);
        CHECK_FALSE(copy->flagQuietCreate);
        CHECK(copy->flagChangeNotify == FILE_WATCHING_MODE::FWM_DONT_CARE);
        CHECK(ReceivedStrings(copy) == std::vector<std::wstring>{ L"", L"", L"", L"needle" });
        FreeMem(copy);
    }
}

TEST_CASE("A received startup handoff must be whole; unterminated strings end inside the copy", "[notepad3][startup]")
{
    StartupFixture const fixture;
    std::vector<BYTE> block(sizeof(np3params) + 10, 0x41);
    COPYDATASTRUCT received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(sizeof(np3params) - 1), block.data() };

    SECTION("Short")
    {
        CHECK(_CopyStartupParams(&received) == nullptr);
    }
    SECTION("Of odd size")
    {
        received.cbData = static_cast<DWORD>(sizeof(np3params) + 3);
        CHECK(_CopyStartupParams(&received) == nullptr);
    }
    SECTION("Without data")
    {
        received.lpData = nullptr;
        received.cbData = sizeof(np3params);
        CHECK(_CopyStartupParams(&received) == nullptr);
    }
    SECTION("Unterminated")
    {
        received.cbData = static_cast<DWORD>(block.size());
        LPnp3params const copy = _CopyStartupParams(&received);
        REQUIRE(copy);
        LPCWSTR last = &copy->wchData;
        for (int i = 0; i < 3; ++i) { last = StrEndW(last, 0) + 1; }
        CHECK(reinterpret_cast<BYTE const*>(last + 1) <= reinterpret_cast<BYTE const*>(copy) + block.size() + (4 * sizeof(WCHAR)));
        CHECK(*last == L'\0');
        FreeMem(copy);
    }
}

TEST_CASE("Several files start one instance each, at offset positions unless one is given", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Flags.MultiFileArg = true;

    SECTION("A command line offset out of range is reported and starts nothing")
    {
        app.commandLine = L"notepad3.exe - \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
        REQUIRE(ParseCommandLine() == ERROR_SUCCESS);
        s_cchiFileList = -1;
        CHECK(RelaunchMultiInst());
        CHECK(app.processes.empty());
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].error == ERROR_INVALID_DATA);
        CHECK(s_fileList[0] == L"\"C:\\some folder\\one.txt\"");
    }
    SECTION("Each file once; the list is used up")
    {
        app.commandLine = L"notepad3.exe - \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
        REQUIRE(ParseCommandLine() == ERROR_SUCCESS);
        CHECK(RelaunchMultiInst());
        REQUIRE(app.processes.size() == 2);
        CHECK(app.processes[0].find(L"\"C:\\some folder\\one.txt\"") != std::wstring::npos);
        CHECK(app.processes[1].find(L"C:\\two.txt") != std::wstring::npos);
        CHECK(s_argFilePath.empty());
        CHECK(s_fileList[0].empty());
        CHECK(s_fileList[1].empty());
    }
    SECTION("A failed start is reported once; the other files still start")
    {
        app.commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\" \"C:\\three.txt\"";
        REQUIRE(ParseCommandLine() == ERROR_SUCCESS);
        app.failProcesses = 2;
        CHECK(RelaunchMultiInst());
        REQUIRE(app.processes.size() == 1);
        CHECK(app.processes[0].find(L"three.txt") != std::wstring::npos);
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].error == ERROR_ACCESS_DENIED);
        CHECK(s_fileList[2].empty());
    }
}

TEST_CASE("Several files keep the given position and add none", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Flags.MultiFileArg = true;
    Globals.CmdLnFlag_PosParam = true;
    auto const [command, first, second] = GENERATE(table<LPCWSTR, LPCWSTR, LPCWSTR>({
        { L"notepad3.exe + \"C:\\some folder\\one.txt\" \"C:\\two.txt\"",
          L"notepad3.exe    /n - \"C:\\some folder\\one.txt\"", L"notepad3.exe    /n - C:\\two.txt" },
        { L"notepad3.exe \"C:\\some folder\\one.txt\" \"C:\\two.txt\"",
          L"notepad3.exe  /n - \"C:\\some folder\\one.txt\"", L"notepad3.exe  /n - C:\\two.txt" } }));
    app.commandLine = command;
    REQUIRE(ParseCommandLine() == ERROR_SUCCESS);
    CHECK(RelaunchMultiInst());
    CHECK(app.processes == std::vector<std::wstring>{ first, second });
}

TEST_CASE("Several files without a position get one, whatever the blanks before them", "[notepad3][startup]")
{
    StartupFixture const fixture;
    Flags.MultiFileArg = true;
    LPCWSTR const spacing = GENERATE(L" ", L"  ", L"   ", L"\t  ");
    app.commandLine = std::wstring(L"notepad3.exe") + spacing + L"\"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    REQUIRE(ParseCommandLine() == ERROR_SUCCESS);
    CHECK(RelaunchMultiInst());
    REQUIRE(app.processes.size() == 2);
    std::vector<std::wstring> const arguments = Arguments(app.processes[0]);
    REQUIRE(arguments.size() == 6);
    CHECK(arguments[1] == L"-pos");
    CHECK(arguments[3] == L"/n");
    CHECK(arguments[4] == L"-");
    CHECK(arguments[5] == L"C:\\some folder\\one.txt");
}
