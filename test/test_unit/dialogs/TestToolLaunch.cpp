#include "DialogsFakes.h"
#include "Dialogs.h"
#include "Config/IniFile.h"
#include "PathLib.h"
#include "resource.h"
#include "VersionEx.h"
#include "Version.h"
#include <catch_amalgamated.hpp>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

// The globals the tool launches read, restored afterwards; ModuleDirectory is a temporary directory with browser.exe.
class ToolFixture {
public:
    ToolFixture() : paths(Paths), settings2(Settings2)
    {
        ResetDialogsFakes();
        WCHAR temp[MAX_PATH];
        REQUIRE(GetTempPathW(ARRAYSIZE(temp), temp) > 0);
        // Unique per fixture: a crashed run leaves its directory, and process ids are reused.
        GUID guid;
        REQUIRE(SUCCEEDED(CoCreateGuid(&guid)));
        WCHAR name[40];
        REQUIRE(StringFromGUID2(guid, name, ARRAYSIZE(name)) > 0);
        directory = std::wstring(temp) + L"np3-tools-" + name;
        REQUIRE(CreateDirectoryW(directory.c_str(), nullptr));
        HANDLE const file = CreateFileW((directory + L"\\browser.exe").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        REQUIRE(file != INVALID_HANDLE_VALUE);
        CloseHandle(file);
        Paths.ModuleDirectory = directory;
        Paths.WorkingDirectory = L"C:\\Work";
        Paths.CurrentFile = L"C:\\Docs\\current file.txt";
        Paths.IniFile.clear();
        Settings2.FileBrowserPath.clear();
        Settings2.AdministrationTool.clear();
    }
    ~ToolFixture()
    {
        DeleteFileW((directory + L"\\browser.exe").c_str());
        RemoveDirectoryW(directory.c_str());
        Paths = paths;
        Settings2 = settings2;
    }
    ToolFixture(const ToolFixture&) = delete;
    ToolFixture& operator=(const ToolFixture&) = delete;

    std::wstring directory;

private:
    PATHS_T const paths;
    SETTINGS2_T const settings2;
};

// A hidden window that counts the commands sent to it.
class CommandWindow {
public:
    CommandWindow()
    {
        static ATOM const registered = [] {
            WNDCLASSW windowClass = {};
            windowClass.lpfnWndProc = [](HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
                if (message == WM_COMMAND) {
                    reinterpret_cast<CommandWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))->commands.push_back(LOWORD(wParam));
                    return 0;
                }
                return DefWindowProcW(hwnd, message, wParam, lParam);
            };
            windowClass.hInstance = GetModuleHandleW(nullptr);
            windowClass.lpszClassName = L"NP3CommandWindow";
            return RegisterClassW(&windowClass);
        }();
        REQUIRE(registered);
        hwnd = CreateWindowW(L"NP3CommandWindow", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        REQUIRE(hwnd);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }
    ~CommandWindow() { DestroyWindow(hwnd); }
    CommandWindow(const CommandWindow&) = delete;
    CommandWindow& operator=(const CommandWindow&) = delete;

    HWND hwnd = nullptr;
    std::vector<WORD> commands;
};

DialogsFakes::Launch const& Launched()
{
    REQUIRE(dialogs.launches.size() == 1);
    return dialogs.launches.front();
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

TEST_CASE("The file browser starts on the current file with the configured arguments", "[dialogs][tools]")
{
    ToolFixture const fixture;

    SECTION("A configured browser gets its arguments and the quoted current file")
    {
        Settings2.FileBrowserPath = L"\"C:\\Tools\\browser.exe\" /flag";
        DialogFileBrowse(nullptr);
        CHECK(Launched().file == L"C:\\Tools\\browser.exe");
        CHECK(Launched().parameters == L"/flag \"C:\\Docs\\current file.txt\"");
        CHECK(Launched().mask == (SEE_MASK_FLAG_NO_UI | SEE_MASK_NOZONECHECKS));
    }
    SECTION("A quoted current file stays as it is")
    {
        Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe /flag";
        Paths.CurrentFile = L"\"already quoted";
        DialogFileBrowse(nullptr);
        CHECK(Launched().parameters == L"/flag \"already quoted");
    }
    SECTION("Without a setting, MiniPath")
    {
        DialogFileBrowse(nullptr);
        CHECK(Launched().file == L"minipath.exe");
        CHECK(Launched().parameters == L"\"C:\\Docs\\current file.txt\"");
    }
    SECTION("A relative browser is the program directory's when it is there")
    {
        Settings2.FileBrowserPath = L"folder\\..\\browser.exe /arg";
        DialogFileBrowse(nullptr);
        Settings2.FileBrowserPath = L"other.exe";
        DialogFileBrowse(nullptr);
        REQUIRE(dialogs.launches.size() == 2);
        CHECK(dialogs.launches[0].file == fixture.directory + L"\\browser.exe");
        CHECK(dialogs.launches[0].parameters == L"/arg \"C:\\Docs\\current file.txt\"");
        CHECK(dialogs.launches[1].file == L"other.exe");
    }
    SECTION("Environment variables and known folders expand")
    {
        REQUIRE(SetEnvironmentVariableW(L"NP3_BROWSER_TEST", L"D:\\Program Files"));
        Settings2.FileBrowserPath = L"\"%NP3_BROWSER_TEST%\\browser.exe\" /env";
        DialogFileBrowse(nullptr);
        SetEnvironmentVariableW(L"NP3_BROWSER_TEST", nullptr);
        Settings2.FileBrowserPath = L"%CSIDL:DESKTOP%\\browser.exe";
        DialogFileBrowse(nullptr);
        std::wstring desktop;
        REQUIRE(Path_GetKnownFolderText(FOLDERID_Desktop, desktop) == ERROR_SUCCESS);
        REQUIRE(dialogs.launches.size() == 2);
        CHECK(dialogs.launches[0].file == L"D:\\Program Files\\browser.exe");
        CHECK(dialogs.launches[0].parameters == L"/env \"C:\\Docs\\current file.txt\"");
        CHECK(dialogs.launches[1].file == desktop + L"\\browser.exe");
    }
    SECTION("Explorer without arguments is the program's own Explore command")
    {
        CommandWindow window;
        Settings2.FileBrowserPath = L"explorer.exe";
        DialogFileBrowse(window.hwnd);
        CHECK(window.commands == std::vector<WORD>{ IDM_FILE_EXPLORE_DIR });
        CHECK(dialogs.launches.empty());
    }
    CHECK(dialogs.messages.empty());
}

TEST_CASE("The file browser reports a setting or command line that is too long and warns of a browser that does not start", "[dialogs][tools]")
{
    ToolFixture const fixture;

    SECTION("The setting")
    {
        Settings2.FileBrowserPath.assign(PATHLONG_MAX_CCH, L'x');
        DialogFileBrowse(nullptr);
        CheckReported(L"DialogFileBrowse", ERROR_INSUFFICIENT_BUFFER);
        CHECK(dialogs.launches.empty());
    }
    SECTION("The arguments with the current file")
    {
        Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe " + std::wstring(PATHLONG_MAX_CCH - 26, L'x');
        DialogFileBrowse(nullptr);
        CheckReported(L"DialogFileBrowse", ERROR_INSUFFICIENT_BUFFER);
        CHECK(dialogs.launches.empty());
    }
    SECTION("A failed start warns")
    {
        dialogs.launchSucceeds = false;
        DialogFileBrowse(nullptr);
        CHECK(dialogs.launches.size() == 1);
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No file browser" });
    }
}

TEST_CASE("The administration tool starts from the search path or the program directory or offers the update page", "[dialogs][tools]")
{
    ToolFixture const fixture;
    Settings2.AdministrationTool = L"admin.exe";
    std::wstring const updateCheck = VERSION_UPDATE_CHECK;

    SECTION("Found on the search path")
    {
        dialogs.searchPathResult = L"C:\\Tools\\admin.exe";
        DialogAdminExe(nullptr, true);
        CHECK(Launched().file == L"C:\\Tools\\admin.exe");
        CHECK(Launched().directory == L"C:\\Work");
        CHECK(dialogs.messages.empty());
    }
    SECTION("Found in the program directory")
    {
        WCHAR module[MAX_PATH];
        REQUIRE(GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) > 0);
        Settings2.AdministrationTool = Path_FindFileNamePath(module);
        DialogAdminExe(nullptr, true);
        CHECK(Launched().file == module);
        CHECK(dialogs.messages.empty());
    }
    SECTION("A search result that keeps growing is reported")
    {
        dialogs.searchPathGrows = true;
        DialogAdminExe(nullptr, true);
        CheckReported(L"DialogAdminExe", ERROR_INSUFFICIENT_BUFFER);
        CHECK(dialogs.launches.empty());
    }
    SECTION("A missing tool offers the update page; OK opens it")
    {
        dialogs.messageResult = IDOK;
        DialogAdminExe(nullptr, true);
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No administration tool" });
        CHECK(Launched().file == updateCheck);
    }
    SECTION("A tool that does not start offers it too; Cancel opens nothing")
    {
        dialogs.searchPathResult = L"C:\\Tools\\admin.exe";
        dialogs.launchSucceeds = false;
        dialogs.messageResult = IDCANCEL;
        DialogAdminExe(nullptr, true);
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No administration tool" });
        CHECK(Launched().file == L"C:\\Tools\\admin.exe");
    }
    SECTION("Without a configured tool, nothing")
    {
        Settings2.AdministrationTool.clear();
        DialogAdminExe(nullptr, true);
        CHECK(dialogs.launches.empty());
        CHECK(dialogs.messages.empty());
    }
    SECTION("The update check opens the page, and reports a page that does not open")
    {
        DialogAdminExe(nullptr, false);
        dialogs.launchSucceeds = false;
        DialogAdminExe(nullptr, false);
        REQUIRE(dialogs.launches.size() == 2);
        CHECK(dialogs.launches[0].file == updateCheck);
        CheckReported(L"DialogAdminExe", ERROR_NO_ASSOCIATION);
    }
}

TEST_CASE("The AutoSave dialog's backup folder button browses from the working directory", "[dialogs][tools]")
{
    ToolFixture const fixture;
    auto const browse = [] {
        dialogs.dialogScript = [](HWND hwnd) {
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_AS_BACKUP_OPENFOLDER, BN_CLICKED), 0);
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
        };
        CHECK_FALSE(AutoSaveBackupSettingsDlg(nullptr));
    };

    SECTION("A chosen folder is shown")
    {
        browse();
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"Load C:\\Selected" });
    }
    SECTION("Cancelled, nothing")
    {
        dialogs.browseError = ERROR_CANCELLED;
        browse();
        CHECK(dialogs.messages.empty());
    }
    SECTION("A failure is reported")
    {
        dialogs.browseError = ERROR_ACCESS_DENIED;
        browse();
        CheckReported(L"Path_BrowseDirectoryText", ERROR_ACCESS_DENIED);
    }
    CHECK(dialogs.browseStarts == std::vector<std::wstring>{ L"C:\\Work" });
    CHECK(Paths.WorkingDirectory == L"C:\\Work");
}

namespace {

// grepWin in the fixture's directory, its INI written there; Settings and the language are restored.
class GrepWinFixture : public ToolFixture {
public:
    GrepWinFixture() : settings(Settings)
    {
        StringCchCopyW(locale, ARRAYSIZE(locale), Globals.CurrentLngLocaleName);
        StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), L"xx-XX");
        Settings.EFR_Data.fuFlags = 0;
        Settings.EFR_Data.bRegExprSearch = false;
        Settings.EFR_Data.chFindPattern = L"found";
        Settings.EFR_Data.chReplaceTemplate = L"replaced";
        executable = directory + L"\\grepWin.exe";
        Settings2.GrepWinPath = executable;
        dialogs.files = { executable };
    }
    ~GrepWinFixture()
    {
        ResetIniFileCache();
        std::error_code ignored;
        std::filesystem::remove(directory + L"\\grepwin.ini", ignored);
        std::filesystem::remove_all(directory + L"\\Data", ignored);
        std::filesystem::remove_all(directory + L"\\grepWin", ignored);
        StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), locale);
        Settings = settings;
    }

    std::wstring Ini() const { return directory + L"\\grepwin.ini"; }

    std::wstring executable;

private:
    SETTINGS_T const settings;
    WCHAR locale[ARRAYSIZE(Globals.CurrentLngLocaleName)] = {};
};

void WriteIni(std::wstring const& path, char const* text)
{
    std::ofstream(std::filesystem::path(path), std::ios::binary) << text;
}

std::wstring IniValue(std::wstring const& path, LPCWSTR section, LPCWSTR key)
{
    REQUIRE(LoadIniFileCache(path.c_str()));
    std::wstring value;
    IniSectionGetString(section, key, L"<none>", value);
    ResetIniFileCache();
    return value;
}

// The launch's arguments as grepWin reads them.
std::vector<std::wstring> Arguments(std::wstring const& parameters)
{
    int count = 0;
    LPWSTR* const arguments = CommandLineToArgvW((L"grepWin " + parameters).c_str(), &count);
    REQUIRE(arguments);
    std::vector<std::wstring> result(arguments + 1, arguments + count);
    LocalFree(arguments);
    return result;
}

}

TEST_CASE("grepWin starts in its directory and searches the current file's folder with the pattern in its INI", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    WriteIni(fixture.Ini(), "[global]\r\nSize=5\r\n");
    DialogGrepWin(nullptr, L"pattern");

    CHECK(Launched().file == fixture.executable);
    CHECK(Launched().directory == fixture.directory);
    CHECK(Launched().mask == (SEE_MASK_FLAG_NO_UI | SEE_MASK_NOZONECHECKS));
    CHECK(Arguments(Launched().parameters) == std::vector<std::wstring>{ L"/portable", L"/content", L"/i:yes", L"/n:no",
        L"/wholewords:no", L"/regex:no", L"/searchini:" + fixture.Ini(), L"/name:np3cmds", L"/searchpath:C:\\Docs" });
    std::wstring module;
    REQUIRE(Path_GetModuleFilePathText(module));
    CHECK(IniValue(fixture.Ini(), L"np3cmds", L"searchfor") == L"pattern");
    CHECK(IniValue(fixture.Ini(), L"np3cmds", L"replacewith") == L"<none>");
    CHECK(IniValue(fixture.Ini(), L"global", L"editorcmd") == module + L" /g %line% /mr \"%pattern%\" - %path%");
    CHECK(IniValue(fixture.Ini(), L"global", L"Size") == L"5");
    CHECK(IniValue(fixture.Ini(), L"global", L"onlyone") == L"1");
    CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == L"<none>");
    CHECK(dialogs.messages.empty());
}

TEST_CASE("grepWin takes the find dialog's pattern, replacement and options without a pattern", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    Settings2.GrepWinPath = L"\"" + fixture.executable + L"\" /custom";
    Settings.EFR_Data.fuFlags = SCFIND_MATCHCASE | SCFIND_WHOLEWORD | SCFIND_DOT_MATCH_ALL;
    Settings.EFR_Data.bRegExprSearch = true;
    DialogGrepWin(nullptr, nullptr);

    CHECK(Launched().file == fixture.executable);
    std::vector<std::wstring> const arguments = Arguments(Launched().parameters);
    CHECK(std::vector<std::wstring>(arguments.begin(), arguments.begin() + 7) == std::vector<std::wstring>{
        L"/portable", L"/content", L"/custom", L"/i:no", L"/n:yes", L"/wholewords:yes", L"/regex:yes" });
    CHECK(IniValue(fixture.Ini(), L"np3cmds", L"searchfor") == L"found");
    CHECK(IniValue(fixture.Ini(), L"np3cmds", L"replacewith") == L"replaced");
    CHECK(IniValue(fixture.Ini(), L"global", L"CaseSensitive") == L"1");
    CHECK(IniValue(fixture.Ini(), L"global", L"DotMatchesNewline") == L"1");
}

TEST_CASE("grepWin gets the pattern as an argument when its INI cannot be written", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    dialogs.createIni = false;
    std::wstring const pattern = GENERATE(std::wstring(L""), std::wstring(L"space and \"quotes\""), std::wstring(L"C:\\folder\\"),
        std::wstring(L"before\\\"after"), std::wstring(L"\\"), std::wstring(L"\\\\\""), std::wstring(L"\\a\\"),
        std::wstring(L"\"\"\\\\"), std::wstring(L"\u03a9\U0001f600"));
    DialogGrepWin(nullptr, pattern.c_str());

    std::vector<std::wstring> const arguments = Arguments(Launched().parameters);
    CHECK(arguments == std::vector<std::wstring>{ L"/portable", L"/content", L"/searchfor:" + pattern, L"/searchpath:C:\\Docs" });
}

TEST_CASE("grepWin searches a folder with no trailing backslash, else the working directory", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    auto const [file, working, searched] = GENERATE(table<LPCWSTR, std::wstring, LPCWSTR>({
        { L"D:\\file.txt", L"C:\\Work", L"D:\\." },
        { L"file.txt", L"C:\\Work", L"file.txt" },
        { L"", L"C:\\dir\\", L"C:\\dir" },
        { L"", L"\\\\server\\share\\", L"\\\\server\\share" },
        { L"", L"", L"" },
        { L"", std::wstring(L"C:\\dir\0ignored", 14), L"C:\\dir" } }));
    Paths.CurrentFile = file;
    Paths.WorkingDirectory = working;
    DialogGrepWin(nullptr, L"pattern");

    CHECK(Arguments(Launched().parameters).back() == std::wstring(L"/searchpath:") + searched);
}

TEST_CASE("grepWin Portable has its INI under Data and its language under App", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    std::wstring const portable = fixture.directory + L"\\GREPWINPORTABLE.EXE";
    std::wstring const ini = fixture.directory + L"\\Data\\settings\\grepwin.ini";
    Settings2.GrepWinPath = portable;
    dialogs.files = { portable };
    REQUIRE(std::filesystem::create_directories(fixture.directory + L"\\Data\\settings"));
    WriteIni(ini, "[global]\r\nlanguagefile=German.lang\r\n");
    StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), L"de-DE");
    DialogGrepWin(nullptr, L"pattern");

    CHECK(Launched().file == portable);
    CHECK(Launched().directory == fixture.directory);
    std::vector<std::wstring> const arguments = Arguments(Launched().parameters);
    CHECK(arguments.front() == L"/content");
    CHECK(arguments[arguments.size() - 2] == L"/searchfor:pattern");
    CHECK(IniValue(ini, L"np3cmds", L"searchfor") == L"pattern");
    CHECK(IniValue(ini, L"global", L"languagefile") == fixture.directory + L"\\App\\GrepWin\\German.lang");
}

TEST_CASE("grepWin's language file is resolved in its directory for a known language and dropped when empty", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;

    SECTION("A known language")
    {
        StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), L"de-DE");
        WriteIni(fixture.Ini(), "[global]\r\nlanguagefile=German.lang\r\n");
        DialogGrepWin(nullptr, L"pattern");
        CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == fixture.directory + L"\\German.lang");
    }
    SECTION("A known language without a setting gets its language file")
    {
        StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), L"de-DE");
        WriteIni(fixture.Ini(), "[global]\r\n");
        DialogGrepWin(nullptr, L"pattern");
        CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == fixture.directory + L"\\German.lang");
    }
    SECTION("The built-in language without a setting gets none")
    {
        StringCchCopyW(Globals.CurrentLngLocaleName, ARRAYSIZE(Globals.CurrentLngLocaleName), L"en-US");
        WriteIni(fixture.Ini(), "[global]\r\n");
        DialogGrepWin(nullptr, L"pattern");
        CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == L"<none>");
    }
    SECTION("An unknown language keeps the setting")
    {
        WriteIni(fixture.Ini(), "[global]\r\nlanguagefile=German.lang\r\n");
        DialogGrepWin(nullptr, L"pattern");
        CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == L"German.lang");
    }
    SECTION("An empty setting is removed")
    {
        WriteIni(fixture.Ini(), "[global]\r\nlanguagefile=\r\n");
        DialogGrepWin(nullptr, L"pattern");
        CHECK(IniValue(fixture.Ini(), L"global", L"languagefile") == L"<none>");
    }
    CHECK(dialogs.launches.size() == 1);
}

TEST_CASE("grepWin falls back to AppData, else it warns that grepWin is missing", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;
    std::wstring const configured = L"C:\\missing\\grepWin.exe";
    std::wstring const fallback = fixture.directory + L"\\grepWin\\Rizonesoft\\Notepad3\\grepWin\\grepWin.exe";
    Settings2.GrepWinPath = configured + L" /custom";
    dialogs.appData = fixture.directory + L"\\grepWin";
    dialogs.appDataError = ERROR_SUCCESS;

    SECTION("Found in AppData")
    {
        dialogs.files = { fallback };
        REQUIRE(std::filesystem::create_directories(std::filesystem::path(fallback).parent_path()));
        DialogGrepWin(nullptr, L"pattern");
        CHECK(Launched().file == fallback);
        CHECK(Arguments(Launched().parameters)[2] == L"/custom");
        CHECK(dialogs.messages.empty());
    }
    SECTION("Missing in both")
    {
        dialogs.files.clear();
        DialogGrepWin(nullptr, L"pattern");
        CHECK(dialogs.launches.empty());
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No grepWin" });
    }
    SECTION("grepWin Portable missing")
    {
        Settings2.GrepWinPath = fixture.directory + L"\\grepWinPortable.exe";
        dialogs.files.clear();
        DialogGrepWin(nullptr, L"pattern");
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No grepWin Portable" });
    }
    SECTION("A start that fails warns")
    {
        dialogs.files = { configured };
        dialogs.createIni = false;
        dialogs.launchSucceeds = false;
        DialogGrepWin(nullptr, L"pattern");
        CHECK(dialogs.launches.size() == 1);
        CHECK(dialogs.messages == std::vector<std::wstring>{ L"No grepWin" });
    }
}

TEST_CASE("grepWin reports a failed lookup, a setting too long and a missing module without starting", "[dialogs][grepwin]")
{
    GrepWinFixture const fixture;

    SECTION("The setting is too long")
    {
        Settings2.GrepWinPath.assign(PATHLONG_MAX_CCH, L'x');
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_INSUFFICIENT_BUFFER);
    }
    SECTION("The executable's query fails and AppData has none")
    {
        dialogs.failQueryPath = fixture.executable;
        dialogs.failQueryError = ERROR_ACCESS_DENIED;
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_ACCESS_DENIED);
    }
    SECTION("The AppData query fails after a missing executable")
    {
        dialogs.files.clear();
        dialogs.appData = L"C:\\AppData";
        dialogs.appDataError = ERROR_SUCCESS;
        dialogs.failQueryPath = L"C:\\AppData\\Rizonesoft\\Notepad3\\grepWin\\grepWin.exe";
        dialogs.failQueryError = ERROR_ACCESS_DENIED;
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_ACCESS_DENIED);
    }
    SECTION("AppData runs out of memory")
    {
        dialogs.files.clear();
        dialogs.appDataError = ERROR_OUTOFMEMORY;
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_OUTOFMEMORY);
    }
    SECTION("The language setting is too long")
    {
        WriteIni(fixture.Ini(), ("[global]\r\nlanguagefile=" + std::string(PATHLONG_MAX_CCH - 1, 'x') + "\r\n").c_str());
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_INSUFFICIENT_BUFFER);
    }
    SECTION("The module path is missing")
    {
        dialogs.moduleMissing = true;
        DialogGrepWin(nullptr, L"pattern");
        CheckReported(L"DialogGrepWin", ERROR_PATH_NOT_FOUND);
    }
    CHECK(dialogs.launches.empty());
}
