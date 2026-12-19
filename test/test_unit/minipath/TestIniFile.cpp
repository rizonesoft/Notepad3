#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>

namespace {

std::wstring collected;
void CALLBACK CollectKey(LPCWSTR key, LPCWSTR value) { collected += std::wstring(key) + L"=" + value + L";"; }

// The INI layer shows only the first failed read and the first failed update of a process: checks of that
// run in a child process, this executable running the hidden test case below.
DWORD RunSessionChild(LPCWSTR mode)
{
    WCHAR module[MAX_PATH];
    WCHAR command[MAX_PATH + 32];
    if (!GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" \"INI session child\"", module)) ||
        !SetEnvironmentVariableW(L"NP3_TEST_SESSION_MODE", mode)) {
        return MAXDWORD;
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    BOOL const created = CreateProcessW(module, command, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process);
    SetEnvironmentVariableW(L"NP3_TEST_SESSION_MODE", nullptr);
    if (!created) { return MAXDWORD; }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = MAXDWORD;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

void FailedReadSession()
{
    ResetFakes();
    SetApp(FreshDir(L"session-read"));
    std::wstring const ini = appDir + L"\\minipath.ini";
    WCHAR value[MAX_PATH];
    int const boxes = messageBoxes;
    // A missing file reports an error.
    CHECK(IniFileGetString((testBase + L"\\session-missing.ini").c_str(), L"S", L"k", L"def", value, ARRAYSIZE(value)) == 3);
    CHECK(messageBoxes == boxes + 1);
    // Later failed reads of the session go to the debugger output only.
    WriteText(ini, "[Settings]\r\n");
    LoadFrom(ini, appDir + L"\\absent.ini");
    CHECK(messageBoxes == boxes + 1);
    CHECK(Settings.tchFavoritesDir == documentsDir);
}

void FailedUpdateSession()
{
    ResetFakes();
    std::wstring const ini = FreshDir(L"session-update") + L"\\update.ini";
    std::string const before = "[S]\r\nk=v\r\n";
    std::wstring const longValue(4000, L'x');
    WriteText(ini, before.c_str());
    int const boxes = messageBoxes;
    writeFailures = 1;
    CHECK_FALSE(IniFileSetString(ini.c_str(), L"S", L"k", L"changed"));
    CHECK(ReadText(ini) == before);
    CHECK(messageBoxes == boxes + 1);
    resizeFailures = 1;
    CHECK_FALSE(IniFileSetString(ini.c_str(), L"S", L"added", longValue.c_str()));
    CHECK(ReadText(ini) == before);
    // Later failed updates of the session go to the debugger output only.
    CHECK(messageBoxes == boxes + 1);
    CHECK(IniFileSetString(ini.c_str(), L"S", L"k", L"changed"));
    CHECK(IniGet(ini, L"S", L"k") == L"changed");
    CHECK(writeFailures == 0);
    CHECK(resizeFailures == 0);
}

}

TEST_CASE("INI session child", "[.]")
{
    WCHAR mode[16];
    REQUIRE(GetEnvironmentVariableW(L"NP3_TEST_SESSION_MODE", mode, ARRAYSIZE(mode)) > 0);
    if (std::wstring(mode) == L"read") { FailedReadSession(); }
    else if (std::wstring(mode) == L"update") { FailedUpdateSession(); }
    else { FAIL("unknown session mode"); }
}

TEST_CASE("Only the first failed read and the first failed update of a session are shown", "[minipath][ini]")
{
    CHECK(RunSessionChild(L"read") == 0);
    CHECK(RunSessionChild(L"update") == 0);
}

TEST_CASE("The INI cache loads, reads, changes and saves a file", "[minipath][ini]")
{
    ResetFakes();
    std::wstring const dir = FreshDir(L"cache");
    std::wstring const ini = dir + L"\\cache.ini";
    CHECK_FALSE(LoadIniFileCache(L""));
    CHECK_FALSE(LoadIniFileCache((dir + L"\\missing.ini").c_str()));
    CHECK_FALSE(IsIniFileCached());
    CHECK_FALSE(SaveIniFileCache(ini.c_str()));
    CHECK_FALSE(Exists(ini));

    WriteText(ini, "[S]\r\ntext=value\r\nnumber=42\r\nflag=true\r\n[Other]\r\nk=v\r\n");
    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IsIniFileCached());
    WCHAR value[MAX_PATH];
    CHECK(IniSectionGetString(L"S", L"text", L"def", value, ARRAYSIZE(value)) == 5);
    CHECK(std::wstring(value) == L"value");
    CHECK(IniSectionGetString(L"S", L"missing", L"def", value, ARRAYSIZE(value)) == 3);
    CHECK(IniSectionGetInt(L"S", L"number", 0) == 42);
    CHECK(IniSectionGetInt(L"S", L"missing", -7) == -7);
    CHECK(IniSectionGetBool(L"S", L"flag", false));
    CHECK(IniSectionGetString(L"S", L"text", L"", value, 3) == 2);
    CHECK(std::wstring(value) == L"va");

    // The string form reads the whole value; its default may point into the result.
    std::wstring const longValue(PATHLONG_MAX_CCH + 10, L'v');
    CHECK(IniSectionSetString(L"S", L"long", longValue.c_str()));
    std::wstring read;
    CHECK(IniSectionGetString(L"S", L"long", L"", read) == longValue.size());
    read = L"own";
    CHECK(IniSectionGetString(L"S", L"missing", read.c_str(), read) == 3);
    CHECK(read == L"own");
    CHECK(IniSectionDelete(L"S", L"long", false));

    CHECK(IniSectionSetString(L"S", L"path", L"C:\\a b"));
    CHECK(IniSectionSetInt(L"S", L"int", -5));
    CHECK(IniSectionSetBool(L"S", L"bool", false));
    CHECK(IniSectionDelete(L"S", L"text", false));
    CHECK(IniSectionClear(L"Other", false));
    CHECK(SaveIniFileCache(ini.c_str()));
    CHECK(ResetIniFileCache());
    CHECK_FALSE(IsIniFileCached());

    std::string const text = ReadText(ini);
    CHECK(text.starts_with("\xEF\xBB\xBF"));
    CHECK(text.find("[Other]") != std::string::npos);
    CHECK(text.find("k=") == std::string::npos);
    CHECK(IniGet(ini, L"S", L"path") == L"C:\\a b");
    CHECK(IniGet(ini, L"S", L"int") == L"-5");
    CHECK(IniGet(ini, L"S", L"bool") == L"false");
    CHECK(IniGet(ini, L"S", L"text") == L"<none>");
}

TEST_CASE("The INI cache guards save or reset the cache when they leave", "[minipath][ini]")
{
    ResetFakes();
    std::wstring const ini = FreshDir(L"guards") + L"\\guards.ini";
    WriteText(ini, "[S]\r\n");
    {
        IniCacheSaveGuard const guard(ini.c_str());
        CHECK(LoadIniFileCache(ini.c_str()));
        CHECK(IniSectionSetString(L"S", L"guarded", L"1"));
    }
    CHECK(IniGet(ini, L"S", L"guarded") == L"1");
    CHECK_FALSE(IsIniFileCached());
    {
        IniCacheResetGuard const guard;
        CHECK(LoadIniFileCache(ini.c_str()));
    }
    CHECK_FALSE(IsIniFileCached());
}

TEST_CASE("A failed save leaves the INI with its previous content, whether the file would grow or shrink", "[minipath][ini]")
{
    ResetFakes();
    std::wstring const ini = FreshDir(L"savefail") + L"\\savefail.ini";
    std::string const before = "[S]\r\nk=v\r\n";
    std::wstring const longValue(4000, L'x');

    WriteText(ini, before.c_str());
    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IniSectionSetString(L"S", L"long", longValue.c_str()));
    // The new size cannot be reserved.
    resizeFailures = 1;
    SetLastError(ERROR_SUCCESS);
    bool const resized = SaveIniFileCache(ini.c_str());
    DWORD const resizeError = GetLastError();
    CHECK_FALSE(resized);
    CHECK(resizeError == ERROR_DISK_FULL);
    CHECK(resizeFailures == 0);
    CHECK(ReadText(ini) == before);
    // The write stops halfway.
    writeFailures = 1;
    SetLastError(ERROR_SUCCESS);
    bool const written = SaveIniFileCache(ini.c_str());
    DWORD const writeError = GetLastError();
    CHECK_FALSE(written);
    CHECK(writeError == ERROR_DISK_FULL);
    CHECK(writeFailures == 0);
    CHECK(ReadText(ini) == before);
    CHECK(SaveIniFileCache(ini.c_str()));
    CHECK(ResetIniFileCache());
    std::string const grown = ReadText(ini);
    CHECK(grown.size() > 4000);
    CHECK(IniGet(ini, L"S", L"long") == longValue);

    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IniSectionDelete(L"S", L"long", false));
    writeFailures = 1;
    CHECK_FALSE(SaveIniFileCache(ini.c_str()));
    CHECK(ReadText(ini) == grown);
    CHECK(ResetIniFileCache());
}

TEST_CASE("The INI file functions read and write single values", "[minipath][ini]")
{
    ResetFakes();
    std::wstring const ini = FreshDir(L"file") + L"\\file.ini";
    WCHAR value[MAX_PATH];
    CHECK(IniFileGetString(L"", L"S", L"k", L"def", value, ARRAYSIZE(value)) == 3);
    CHECK(IniFileGetString(ini.c_str(), L"S", L"k", L"def", value, ARRAYSIZE(value)) == 3);
    CHECK_FALSE(IniFileSetString(L"", L"S", L"k", L"v"));

    CHECK(IniFileSetString(ini.c_str(), L"S", L"b", L"2"));
    CHECK(IniFileSetString(ini.c_str(), L"S", L"a", L"1"));
    CHECK(IniFileSetLong(ini.c_str(), L"S", L"n", 7));
    CHECK(IniFileSetBool(ini.c_str(), L"S", L"f", true));
    CHECK(IniFileGetLong(ini.c_str(), L"S", L"n", 0) == 7);
    CHECK(IniGet(ini, L"S", L"f") == L"true");
    CHECK(IniFileGetLong(L"", L"S", L"n", 3) == 3);
    CHECK(IniFileDelete(ini.c_str(), L"S", L"f", false));
    CHECK(IniGet(ini, L"S", L"f") == L"<none>");
    std::wstring const longPath = L"C:\\" + std::wstring(400, L'p');
    CHECK(IniFileSetString(ini.c_str(), L"S", L"long", longPath.c_str()));
    std::wstring read;
    CHECK(IniFileGetString(ini.c_str(), L"S", L"long", L"", read) == longPath.size());
    CHECK(read == longPath);
    CHECK(IniFileGetString(L"", L"S", L"long", L"def", read) == 3);
    CHECK(IniFileDelete(ini.c_str(), L"S", L"long", false));
    collected.clear();
    CHECK(IniFileIterateSection(ini.c_str(), L"S", CollectKey));
    CHECK(collected == L"b=2;a=1;n=7;");
    CHECK(ReadText(ini).starts_with("\xEF\xBB\xBF"));
}
