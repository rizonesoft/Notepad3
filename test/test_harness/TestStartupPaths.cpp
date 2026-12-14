#include <windows.h>
#include <shlwapi.h>
#include <cassert>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <optional>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Encoding.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};

static int diagnostics;
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static std::wstring commandLine;
static std::wstring recentFile;
static int mruReads;
static int failAppAllocAt;
static LPVOID TestAllocMem(size_t bytes, DWORD flags) {
    if (failAppAllocAt && --failAppAllocAt == 0) return nullptr;
    return HeapAlloc(Globals.hndlProcessHeap, flags, bytes);
}
#define AllocMem TestAllocMem
static LPWSTR TestGetCommandLine() { return commandLine.data(); }
static int TestMruCount(LPMRULIST) { return recentFile.empty() ? 0 : 1; }
static std::wstring TestMruEnum(LPMRULIST, int)
{
    ++mruReads;
    return recentFile;
}
#undef GetCommandLine
#define GetCommandLine TestGetCommandLine
#define MRU_Count TestMruCount
#define MRU_Enum TestMruEnum
#define FILE_LIST_SIZE 32
static std::wstring s_argFilePath;
static std::wstring s_relaunchElevatedFile;
static std::wstring s_fileList[FILE_LIST_SIZE];
static int errors;
static DWORD lastError;
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; lastError = error; return error; }
#include "StartupParams.inc"
static void ParseCmdLnOption(LPWSTR, LPWSTR, size_t);
static int s_cFileList;
static int s_cchiFileList;
static cpi_enc_t s_flagSetEncoding;

#include "RelaunchHelpers.inc"
#include "StartupHelpers.inc"
#include "StartupPaths.inc"

static bool s_IsThisAnElevatedRelaunch;
enum class InstanceLookupResult { Failed, NotFound, Found };
static int lookups;
static InstanceLookupResult FindOtherInstance(HWND*, LPCWSTR path) {
    if (*path) ++lookups;
    return InstanceLookupResult::NotFound;
}
static bool formatFails;
static int earlyMessages;
static WCHAR earlyMessage[512];
static DWORD WINAPI TestFormatMessage(DWORD, LPCVOID, DWORD, DWORD, LPWSTR output, DWORD size, va_list*) {
    if (formatFails) return 0;
    StringCchCopyW(output, size, L"localized system error");
    return 22;
}
static int WINAPI TestMessageBox(HWND, LPCWSTR message, LPCWSTR, UINT) {
    ++earlyMessages;
    StringCchCopyW(earlyMessage, COUNTOF(earlyMessage), message);
    return IDOK;
}
#undef FormatMessageW
#undef MessageBoxW
#define FormatMessageW TestFormatMessage
#define MessageBoxW TestMessageBox
#define SAPPNAME "Notepad3"
#define RELAUNCH_ELEVATED_BUF_ARG L"tmpfbuf="
#include "StartupCallers.inc"
static void ParseCmdLnOption(LPWSTR option, LPWSTR, size_t) { TestElevatedOption(option); }

static bool s_flagLexerSpecified;
static std::optional<std::wstring> s_schemeArg;
static WCHAR s_wchTitleExcerpt[MIDSZ_BUFFER];
static FILE_WATCHING_MODE s_flagChangeNotify = FILE_WATCHING_MODE::FWM_NO_INIT;
static bool s_flagQuietCreate;
static int s_iInitialLexer;
static bool s_flagJumpTo;
static int s_iInitialLine;
static int s_iInitialColumn;
static int s_flagSetEOLMode;
static int g_flagMatchText;
static std::wstring findPattern;
static bool IsFindPatternEmpty() { return findPattern.empty(); }
static const std::wstring& GetFindPattern() { return findPattern; }
static std::vector<BYTE> sentParams;
static LRESULT TestSendMessage(HWND, UINT, WPARAM, LPARAM lParam)
{
    auto const cds = reinterpret_cast<PCOPYDATASTRUCT>(lParam);
    BYTE const* const data = static_cast<BYTE const*>(cds->lpData);
    sentParams.assign(data, data + cds->cbData);
    return 0;
}
#undef SendMessage
#define SendMessage TestSendMessage
#include "StartupHandoff.inc"
#undef SendMessage

// The receiver's walk over the four strings after wchData.
static std::vector<std::wstring> ReceivedStrings(LPnp3params params)
{
    std::vector<std::wstring> strings;
    LPCWSTR text = &params->wchData;
    for (int i = 0; i < 4; ++i) {
        strings.emplace_back(text);
        text = StrEndW(text, 0) + 1;
    }
    return strings;
}

static bool failModuleLookup;
static bool failWorkingLookup;
static bool emptyWorking;
static int workingLookups;
static int setDirectoryCalls;
static WCHAR processDirectory[128];
static bool TestGetAppDirectoryText(std::wstring& output)
{
    if (failModuleLookup) { return false; }
    output = L"C:\\long-module-directory";
    return true;
}
#define Path_GetAppDirectoryText TestGetAppDirectoryText
static bool TestGetWorkingDirectoryText(std::wstring& output)
{
    ++workingLookups;
    if (failWorkingLookup) { return false; }
    if (!emptyWorking) { output = L"D:\\long-working-directory"; }
    return true;
}
#define Path_GetCurrentDirectoryText TestGetWorkingDirectoryText
static BOOL WINAPI TestSetCurrentDirectory(LPCWSTR path)
{
    ++setDirectoryCalls;
    StringCchCopyW(processDirectory, COUNTOF(processDirectory), path);
    return TRUE;
}
#define SetCurrentDirectoryW TestSetCurrentDirectory
#include "StartupDirectories.inc"
#undef Path_GetAppDirectory
#undef Path_GetAppDirectoryText
#undef Path_GetCurrentDirectory
#undef Path_GetCurrentDirectoryText
#undef SetCurrentDirectoryW

WININFO g_IniWinInfo{};
static std::vector<std::wstring> launched;
static int failLaunches;
static BOOL TestCreateProcess(LPCWSTR, LPWSTR command, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                              BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info) {
    if (failLaunches > 0) {
        --failLaunches;
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    launched.emplace_back(command);
    info->hProcess = reinterpret_cast<HANDLE>(1);
    info->hThread = reinterpret_cast<HANDLE>(2);
    return TRUE;
}
static DWORD TestWaitForSingleObject(HANDLE, DWORD) { return WAIT_OBJECT_0; }
static BOOL TestCloseHandle(HANDLE) { return TRUE; }
#undef CreateProcessW
#undef WaitForSingleObject
#undef CloseHandle
#define CreateProcessW TestCreateProcess
#define WaitForSingleObject TestWaitForSingleObject
#define CloseHandle TestCloseHandle
#include "StartupMulti.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void ResetArguments()
{
    for (int i = 0; i < s_cFileList; ++i) {
        s_fileList[i].clear();
    }
    s_cFileList = 0;
    Globals.CmdLnFlag_MultiFileArg = 0;
}

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.ModuleDirectory = L"previous-module-directory";
    Paths.WorkingDirectory = L"previous-working-directory";
    failModuleLookup = true;
    CHECK(TestDirectoryStart() == 1 && earlyMessages == 1 && workingLookups == 0 && setDirectoryCalls == 0);
    CHECK(Paths.ModuleDirectory == L"previous-module-directory" && Paths.WorkingDirectory == L"previous-working-directory");
    failModuleLookup = false;
    failWorkingLookup = true;
    CHECK(TestDirectoryStart() == 0 && setDirectoryCalls == 1);
    CHECK(wcscmp(processDirectory, L"C:\\long-module-directory") == 0);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == Paths.ModuleDirectory);
    failWorkingLookup = false;
    emptyWorking = true;
    CHECK(_InitializeStartupDirectories() && Paths.WorkingDirectory == Paths.ModuleDirectory);
    emptyWorking = false;
    CHECK(_InitializeStartupDirectories());
    CHECK(Paths.WorkingDirectory == L"D:\\long-working-directory");
    earlyMessages = 0;
    Paths.WorkingDirectory = L"C:\\startup";
    Paths.ModuleDirectory = L"C:\\startup";
    CHECK(!Paths.WorkingDirectory.empty() && !Paths.ModuleDirectory.empty());

    commandLine = L"notepad3.exe \"C:\\some folder\\file.txt\"";
    ParseCommandLine();
    CHECK(s_argFilePath == L"\"C:\\some folder\\file.txt\"");
    CHECK(s_fileList[0] == L"\"C:\\some folder\\file.txt\"");
    CHECK(s_cFileList == 1);
    ResetArguments();

    commandLine = L"notepad3.exe\t-\t\"C:\\one folder\\one.txt\"\t\"C:\\two.txt\"";
    ParseCommandLine();
    CHECK(Globals.CmdLnFlag_MultiFileArg == 1 && s_cFileList == 2);
    CHECK(s_fileList[0] == L"\"C:\\one folder\\one.txt\"" && s_fileList[1] == L"C:\\two.txt");
    ResetArguments();

    commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\"";
    ParseCommandLine();
    CHECK(Globals.CmdLnFlag_MultiFileArg == 1 && s_cFileList == 2);
    CHECK(s_argFilePath == L"\"C:\\one.txt\" \"C:\\two.txt\"");
    CHECK(s_fileList[0] == L"C:\\one.txt" && s_fileList[1] == L"C:\\two.txt");
    ResetArguments();

    s_argFilePath.clear();
    recentFile = L"\"C:\\startup\\recent.txt\"";
    Settings.AutoLoadMRUFile = true;
    CHECK(CheckAutoLoadMostRecent());
    CHECK(s_argFilePath == L"C:\\startup\\recent.txt");
    CHECK(!CheckAutoLoadMostRecent());

    s_argFilePath.clear();
    recentFile.assign(PATHLONG_MAX_CCH, L'x');
    int const previousReads = mruReads;
    (void)CheckAutoLoadMostRecent();
    CHECK(mruReads == previousReads + 1);
    s_argFilePath.clear();
    recentFile = L"\"C:\\startup\\recent.txt\"";
    Globals.CmdLnFlag_SingleFileInstance = 1;
    CHECK(!CheckAutoLoadMostRecent() && s_argFilePath.empty());
    Globals.CmdLnFlag_SingleFileInstance = 0;

    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\long path\\file.txt");
    CHECK(_PrepareStartupArgument(L"\\folder\\file.txt") == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\folder\\file.txt");
    for (LPCWSTR input : { L"relative\\file.txt", L"C:relative.txt", L"\\\\server\\share",
                           L"\\\\server\\share\\file.txt", L"\\\\?\\C:\\long\\file.txt",
                           L"\\\\?\\UNC\\server\\share\\file.txt", L"\\\\.\\UNC\\server\\share\\file.txt",
                           L"\"C:\\one.txt\" \"C:\\two.txt\"" }) {
        CHECK(_PrepareStartupArgument(input) == ERROR_SUCCESS);
        CHECK(s_argFilePath == input);
    }
    s_argFilePath = L"C:\\a-long-aliased-startup-argument.txt";
    CHECK(_PrepareStartupArgument(s_argFilePath.c_str()) == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\a-long-aliased-startup-argument.txt");
    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_SUCCESS);

    s_relaunchElevatedFile = L"old";
    _PrepareElevatedStartupPath(L"C:\\startup\\recovery.tmp");
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");

    // A root-relative argument without a working-directory root fails the parse.
    Paths.WorkingDirectory.clear();
    commandLine = L"notepad3.exe \\startup\\file.txt";
    CHECK(ParseCommandLine() == ERROR_PATH_NOT_FOUND && s_cFileList == 0);
    CHECK(TestEarlyParse() == 1 && earlyMessages == 1 && wcscmp(earlyMessage, L"localized system error") == 0);
    formatFails = true;
    CHECK(TestEarlyParse() == 1 && earlyMessages == 2 && wcscmp(earlyMessage, L"0x00000003") == 0);
    formatFails = false;
    Paths.WorkingDirectory = L"C:\\startup";

    commandLine = L"notepad3.exe /tmpfbuf=C:\\startup\\recovery.tmp";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_IsThisAnElevatedRelaunch);
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");
    s_IsThisAnElevatedRelaunch = false;

    {
        size_t const len = 8192;
        std::vector<WCHAR> option(len), rest(len);
        std::wstring const longIni = L"C:\\" + std::wstring(4000, L'i') + L"\\Notepad3.ini";
        std::wstring const quotedLongIni = L"\"" + longIni + L"\" file.txt";
        auto const runIniOption = [&](LPCWSTR name, LPCWSTR arguments) {
            StringCchCopyW(option.data(), len, name);
            StringCchCopyW(rest.data(), len, arguments);
            TestIniFileOption(option.data(), rest.data(), len);
        };
        Paths.IniFile = L"previous.ini";
        runIniOption(L"f0", L"");
        CHECK(Globals.CmdLnFlag_NoIniFile && Paths.IniFile.empty());
        runIniOption(L"f", quotedLongIni.c_str());
        CHECK(Paths.IniFile == L"\\\\?\\" + longIni);
        CHECK(!Globals.CmdLnFlag_NoIniFile);
        CHECK(wcscmp(rest.data(), L"file.txt") == 0);
        runIniOption(L"f", L"C:\\config\\Notepad3.ini");
        CHECK(Paths.IniFile == L"C:\\config\\Notepad3.ini");
        // A relative INI argument resolves against the working directory with /f and the module directory with /fx.
        Paths.ModuleDirectory = L"C:\\module";
        runIniOption(L"f", L"config\\my.ini");
        CHECK(Paths.IniFile == L"C:\\startup\\config\\my.ini");
        runIniOption(L"fx", L"config\\my.ini");
        CHECK(Paths.IniFile == L"C:\\module\\config\\my.ini" && !Globals.CmdLnFlag_NoIniFile);
        runIniOption(L"fx", L"C:\\config\\Notepad3.ini");
        CHECK(Paths.IniFile == L"C:\\config\\Notepad3.ini");
        Paths.ModuleDirectory = L"C:\\startup";

        Paths.IniFile.clear();
    }

    s_argFilePath = L"C:\\startup\\file.txt";
    Flags.bSingleFileInstance = true;
    int const oldErrors = errors;
    CHECK(!TestStartupNormalize() && lookups == 1);

    s_argFilePath.clear();

    failAppAllocAt = 1;
    CHECK(!_AllocateStartupParams(sizeof(np3params), true) && !failAppAllocAt && errors == oldErrors + 1);
    int const beforeMruHandoff = diagnostics;
    failAppAllocAt = 1;
    CHECK(!_AllocateStartupParams(sizeof(np3params), false) && !failAppAllocAt && diagnostics == beforeMruHandoff + 1);
    LPnp3params const params = _AllocateStartupParams(sizeof(np3params), true);
    CHECK(params && !params->flagFileSpecified && !params->wchData);
    FreeMem(params);
    int const handoffErrors = errors;
    failAppAllocAt = 1;
    _SendStartupParams(nullptr, nullptr, true);
    CHECK(!failAppAllocAt && errors == handoffErrors + 1 && sentParams.empty());

    // the scheme, title excerpt and find pattern each keep their own slot after the file path
    s_argFilePath = L"\"C:\\startup\\some file.txt\"";
    s_flagLexerSpecified = true;
    s_schemeArg = L"Web Source Code";
    StringCchCopyW(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), L"excerpt");
    findPattern = L"needle";
    g_flagMatchText = 1;
    s_flagChangeNotify = FILE_WATCHING_MODE::FWM_AUTORELOAD;
    s_flagQuietCreate = true;
    _SendStartupParams(nullptr, s_argFilePath.c_str(), true);
    CHECK(sentParams.size() >= sizeof(np3params));
    COPYDATASTRUCT received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(sentParams.size()), sentParams.data() };
    LPnp3params copy = _CopyStartupParams(&received);
    CHECK(copy && copy->flagFileSpecified && copy->iInitialLexer == -1 && copy->flagTitleExcerpt && copy->flagMatchText == 1);
    if (copy) {
        CHECK(copy->flagChangeNotify == FILE_WATCHING_MODE::FWM_AUTORELOAD && copy->flagQuietCreate);
        CHECK(ReceivedStrings(copy) == (std::vector<std::wstring>{ s_argFilePath, L"Web Source Code", L"excerpt", L"needle" }));
        FreeMem(copy);
    }

    // without a file (single-file instance) the title excerpt and the file-only flags stay out
    s_schemeArg.reset();
    s_iInitialLexer = 7;
    _SendStartupParams(nullptr, nullptr, true);
    received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(sentParams.size()), sentParams.data() };
    copy = _CopyStartupParams(&received);
    CHECK(copy && !copy->flagFileSpecified && copy->iInitialLexer == 7 && !copy->flagTitleExcerpt && !copy->flagQuietCreate);
    if (copy) {
        CHECK(copy->flagChangeNotify == FILE_WATCHING_MODE::FWM_DONT_CARE);
        CHECK(ReceivedStrings(copy) == (std::vector<std::wstring>{ L"", L"", L"", L"needle" }));
        FreeMem(copy);
    }
    s_flagLexerSpecified = false;
    s_wchTitleExcerpt[0] = L'\0';
    findPattern.clear();
    g_flagMatchText = 0;
    s_flagChangeNotify = FILE_WATCHING_MODE::FWM_NO_INIT;
    s_flagQuietCreate = false;
    s_iInitialLexer = 0;

    // a short or odd-sized block is rejected; a block without terminators still yields four strings inside the copy
    received.cbData = sizeof(np3params) - 1;
    CHECK(!_CopyStartupParams(&received));
    std::vector<BYTE> odd(sizeof(np3params) + 3, 0x41);
    received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(odd.size()), odd.data() };
    CHECK(!_CopyStartupParams(&received));
    received.lpData = nullptr;
    received.cbData = sizeof(np3params);
    CHECK(!_CopyStartupParams(&received));
    std::vector<BYTE> unterminated(sizeof(np3params) + 10, 0x41);
    received = { DATA_NOTEPAD3_PARAMS, static_cast<DWORD>(unterminated.size()), unterminated.data() };
    copy = _CopyStartupParams(&received);
    CHECK(copy != nullptr);
    if (copy) {
        LPCWSTR last = &copy->wchData;
        for (int i = 0; i < 3; ++i) {
            last = StrEndW(last, 0) + 1;
        }
        CHECK(reinterpret_cast<BYTE const*>(last + 1) <= reinterpret_cast<BYTE const*>(copy) + unterminated.size() + (4 * sizeof(WCHAR)));
        CHECK(*last == L'\0');
        FreeMem(copy);
    }

    commandLine = L"notepad3.exe - \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    Flags.MultiFileArg = true;
    int const originalFileListOffset = s_cchiFileList;
    s_cchiFileList = -1;
    CHECK(RelaunchMultiInst() && launched.empty() && lastError == ERROR_INVALID_DATA);
    CHECK(s_fileList[0] == L"\"C:\\some folder\\one.txt\"" && s_fileList[1] == L"C:\\two.txt");
    s_cchiFileList = originalFileListOffset;
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    CHECK(launched[0].find(L"\"C:\\some folder\\one.txt\"") != std::wstring::npos);
    CHECK(launched[1].find(L"C:\\two.txt") != std::wstring::npos);
    CHECK(s_argFilePath.empty() && s_fileList[0].empty() && s_fileList[1].empty());
    ResetArguments();

    // a failed launch is reported once and the remaining files are still launched
    launched.clear();
    commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\" \"C:\\three.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 3);
    int const beforeLaunchErrors = errors;
    failLaunches = 2;
    CHECK(RelaunchMultiInst() && launched.size() == 1 && launched[0].find(L"three.txt") != std::wstring::npos);
    CHECK(errors == beforeLaunchErrors + 1 && lastError == ERROR_ACCESS_DENIED && !failLaunches);
    CHECK(s_fileList[0].empty() && s_fileList[1].empty() && s_fileList[2].empty());
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = true;
    commandLine = L"notepad3.exe + \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        CHECK(launched[0] == L"notepad3.exe    /n - \"C:\\some folder\\one.txt\"");
        CHECK(launched[1] == L"notepad3.exe    /n - C:\\two.txt");
    }
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = false;
    commandLine = L"notepad3.exe \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(launched[0].c_str(), &argc);
        CHECK(argv && argc == 6);
        if (argv) {
            if (argc == 6) {
                CHECK(wcscmp(argv[1], L"-pos") == 0);
                CHECK(wcscmp(argv[3], L"/n") == 0 && wcscmp(argv[4], L"-") == 0);
                CHECK(wcscmp(argv[5], L"C:\\some folder\\one.txt") == 0);
            }
            LocalFree(argv);
        }
    }
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = true;
    commandLine = L"notepad3.exe \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        CHECK(launched[0] == L"notepad3.exe  /n - \"C:\\some folder\\one.txt\"");
        CHECK(launched[1] == L"notepad3.exe  /n - C:\\two.txt");
    }
    ResetArguments();

    for (LPCWSTR spacing : { L"  ", L"   ", L"\t  " }) {
        launched.clear();
        commandLine = std::wstring(L"notepad3.exe") + spacing + L"\"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
        CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
        CHECK(RelaunchMultiInst() && launched.size() == 2);
        if (launched.size() == 2) {
            int argc = 0;
            LPWSTR* argv = CommandLineToArgvW(launched[0].c_str(), &argc);
            CHECK(argv && argc == 4);
            if (argv) {
                if (argc == 4) {
                    CHECK(wcscmp(argv[1], L"/n") == 0 && wcscmp(argv[2], L"-") == 0);
                    CHECK(wcscmp(argv[3], L"C:\\some folder\\one.txt") == 0);
                }
                LocalFree(argv);
            }
        }
        ResetArguments();
    }
    std::printf("Startup path characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
