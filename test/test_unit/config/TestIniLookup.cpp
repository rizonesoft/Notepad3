#include "ConfigFakes.h"
#include "Fakes.h"
#include "../pathlib/PathLibFakes.h"
#include "MuiLanguage.h"
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <string>
#include <string_view>

namespace {

// The administrator's INI names the user's in [Notepad3] Notepad3.ini.
void Redirect(const std::wstring& from, const std::wstring& to) { config.files[from][L"Notepad3"][L"Notepad3.ini"] = to; }

bool HandleRedirect(std::wstring& ini, int maxDepth) { return _HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", ini, maxDepth); }

bool EndsWith(const std::wstring& text, std::wstring_view end)
{
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

bool Shown(UINT message) { return std::find(config.messages.begin(), config.messages.end(), message) != config.messages.end(); }

std::wstring ModuleDirectoryVariable()
{
    WCHAR value[MAX_PATH] = { L'\0' };
    DWORD const length = GetEnvironmentVariableW(NOTEPAD3_MODULE_DIR_ENV_VAR, value, ARRAYSIZE(value));
    return length < ARRAYSIZE(value) ? value : L"<too long>";
}

}

TEST_CASE("The INI is the one named, else Notepad3.ini beside the program, else that name for a new file", "[config][ini]")
{
    TempRoot root;
    TestSetCacheMode(1); // the program is D:\first\Notepad3.exe
    Paths.ModuleDirectory = L"D:\\first";

    SECTION("/f0 searches nothing, but the program directory is published") {
        Globals.CmdLnFlag_NoIniFile = true;
        CHECK_FALSE(FindIniFile());
        CHECK(ModuleDirectoryVariable() == L"D:\\first");
        CHECK(Paths.IniFile.empty());
        CHECK(config.queried.empty());
    }
    SECTION("a named INI that exists is kept, normalized") {
        root.File(L"chosen.ini", "");
        Paths.IniFile = root.File(L"sub\\..\\chosen.ini");
        CHECK(FindIniFile());
        CHECK(Paths.IniFile == root.File(L"chosen.ini"));
    }
    SECTION("without one beside the program, in %APPDATA% or the profile, the name beside the program stays") {
        CHECK_FALSE(FindIniFile());
        CHECK(Paths.IniFile == L"D:\\first\\Notepad3.ini");
        CHECK(std::any_of(config.queried.begin(), config.queried.end(),
                          [](const std::wstring& path) { return EndsWith(path, L"\\Rizonesoft\\Notepad3\\Notepad3.ini"); }));
    }
    SECTION("without a program path the search ends and names nothing") {
        Path_ReleaseCaches();
        TestSetCacheMode(3);
        CHECK_FALSE(FindIniFile());
        CHECK(Paths.IniFile.empty());
        CHECK(config.queried.empty());
    }
}

TEST_CASE("A missing INI is cleared and becomes the file Save Settings Now creates", "[config][ini]")
{
    TempRoot root;
    Paths.IniFileDefault = L"C:\\old.ini";

    SECTION("/f0 clears both") {
        Globals.CmdLnFlag_NoIniFile = true;
        Paths.IniFile = root.File(L"ignored.ini", "");
        CHECK_FALSE(TestIniFile());
        CHECK(Paths.IniFile.empty());
        CHECK(Paths.IniFileDefault.empty());
    }
    SECTION("a missing INI") {
        Paths.IniFile = root.File(L"missing.ini");
        CHECK_FALSE(TestIniFile());
        CHECK(Paths.IniFile.empty());
        CHECK(Paths.IniFileDefault == root.File(L"missing.ini"));
    }
    SECTION("an existing INI is stored normalized") {
        root.File(L"a.ini", "");
        Paths.IniFile = root.File(L"sub\\..\\a.ini");
        CHECK(TestIniFile());
        CHECK(Paths.IniFile == root.File(L"a.ini"));
    }
}

TEST_CASE("A redirect whose target cannot be created makes the INI load-only until Save Settings Now creates it", "[config][ini]")
{
    TempRoot root;
    std::wstring admin = root.File(L"admin.ini", "");
    // a file in the way of the target's directory
    std::wstring const blocker = root.File(L"user", "");
    std::wstring const target = root.File(L"user\\Notepad3.ini");
    Redirect(admin, target);
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&errors](LPCWSTR, DWORD error) { errors.push_back(error); return error; });

    REQUIRE(HandleRedirect(admin, 1));
    CHECK(errors == std::vector<DWORD>{ ERROR_FILE_EXISTS });
    CHECK(admin == root.File(L"admin.ini"));
    CHECK(Paths.IniFileDefault == target);

    Paths.IniFile = admin;
    std::wstring upper(admin);
    std::transform(upper.begin(), upper.end(), upper.begin(), towupper);
    CHECK(_IsLoadOnlyIniFile(upper.c_str()));
    CHECK_FALSE(_IsLoadOnlyIniFile(target.c_str()));
    CHECK_FALSE(CanAccessPath(admin.c_str(), GENERIC_WRITE));
    CHECK_FALSE(CanAccessPathWithPolicy(admin.c_str(), GENERIC_WRITE, true));
    CHECK(CanAccessPathWithPolicy(admin.c_str(), GENERIC_WRITE, false));

    // Save Settings Now saves into the target, never into the redirecting INI.
    CmdSaveSettingsNow();
    CHECK(errors == std::vector<DWORD>{ ERROR_FILE_EXISTS, ERROR_FILE_EXISTS });
    CHECK(Shown(IDS_MUI_CREATEINI_FAIL));
    CHECK(config.cacheSaves == 0);
    CHECK(Paths.IniFile == admin);
    CHECK(Paths.IniFileDefault == target);

    REQUIRE(DeleteFileW(blocker.c_str()));

    SECTION("a target that has content by then is overwritten only on a Yes") {
        root.File(L"user\\Notepad3.ini", "[Settings]");
        config.answer = IDNO;
        config.messages.clear();
        CmdSaveSettingsNow();
        CHECK(config.messages == std::vector<UINT>{ IDS_MUI_INIFILE_OVERWRITE });
        CHECK(config.cacheSaves == 0);
        CHECK(config.themeUpdates == 0);
        CHECK(Paths.IniFile == admin);
        CHECK(Paths.IniFileDefault == target);
        CHECK_FALSE(Globals.bCanSaveIniFile);
    }
    SECTION("an empty target asks nothing and becomes the INI, with the save mutex and the standard theme") {
        config.messages.clear();
        CmdSaveSettingsNow();
        CHECK(config.messages == std::vector<UINT>{ IDS_MUI_SAVEDSETTINGS });
        CHECK(config.cacheSaves == 1);
        CHECK(config.files[target].count(L"Notepad3") == 1); // saved as a new INI
        CHECK(config.themeUpdates == 1);
        CHECK(Paths.IniFile == target);
        CHECK(Paths.IniFileDefault.empty());
        CHECK_FALSE(_IsLoadOnlyIniFile(target.c_str()));
        CloseIniFileSaveMutex();
    }
}

TEST_CASE("Without an INI Save Settings Now creates the retained one", "[config][ini]")
{
    TempRoot root;
    std::wstring const blocker = root.File(L"user", "");
    std::wstring const target = root.File(L"user\\Notepad3.ini");
    Paths.IniFileDefault = target;
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&errors](LPCWSTR, DWORD error) { errors.push_back(error); return error; });

    CmdSaveSettingsNow();
    CHECK(errors == std::vector<DWORD>{ ERROR_FILE_EXISTS });
    CHECK(Shown(IDS_MUI_CREATEINI_FAIL));
    CHECK(Paths.IniFile.empty());
    CHECK(Paths.IniFileDefault == target);

    REQUIRE(DeleteFileW(blocker.c_str()));
    CmdSaveSettingsNow();
    CHECK(Paths.IniFile == target);
    CHECK(Paths.IniFileDefault.empty());
    CHECK(config.cacheSaves == 1);
    CHECK(config.themeUpdates == 1);
    CloseIniFileSaveMutex();
}

TEST_CASE("Save Settings Now checks a writable INI when prior eligibility is unknown", "[config][ini]")
{
    TempRoot root;
    Paths.IniFile = root.File(L"settings.ini", "");
    Paths.IniFileDefault.clear();
    Globals.bCanSaveIniFile = false;
    CmdSaveSettingsNow();
    CHECK(config.cacheSaves == 1);
    CHECK(Shown(IDS_MUI_SAVEDSETTINGS));
    CHECK(Globals.bCanSaveIniFile);
    CloseIniFileSaveMutex();
}

TEST_CASE("A redirect is followed to an existing target, at most as deep as asked", "[config][ini]")
{
    TempRoot root;
    std::wstring const original = root.File(L"admin.ini", "");
    std::wstring admin = original;
    std::wstring const user = root.File(L"user.ini", "");
    std::wstring const custom = root.File(L"custom.ini", "");
    Redirect(admin, user);
    Redirect(user, custom);

    SECTION("one level") {
        CHECK(HandleRedirect(admin, 1));
        CHECK(admin == user);
    }
    SECTION("two levels") {
        CHECK(HandleRedirect(admin, 2));
        CHECK(admin == custom);
    }
    SECTION("an oversized second redirect ends the chain at the first") {
        Redirect(user, std::wstring(PATHLONG_MAX_CCH, L'x'));
        CHECK(HandleRedirect(admin, 2));
        CHECK(admin == user);
        CHECK(config.diagnostics == 1);
    }
    SECTION("a missing INI is not read") {
        admin = root.File(L"absent.ini");
        Redirect(admin, user);
        CHECK_FALSE(HandleRedirect(admin, 1));
        CHECK(admin == root.File(L"absent.ini"));
    }
}

TEST_CASE("A redirect that cannot be prepared changes nothing", "[config][ini]")
{
    TempRoot root;
    std::wstring const original = root.File(L"admin.ini", "");
    std::wstring admin = original;
    Paths.IniFileDefault = L"C:\\existing-fallback.ini";
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&errors](LPCWSTR, DWORD error) { errors.push_back(error); return error; });

    SECTION("the longest path is tried once, and not again at the next level") {
        // outside the root: its creation fails
        std::wstring const longest = L"Z:\\" + std::wstring(PATHLONG_MAX_CCH - 8, L'x') + L".ini";
        REQUIRE(longest.size() == PATHLONG_MAX_CCH - 1);
        Redirect(admin, longest);
        CHECK(HandleRedirect(admin, 2));
        CHECK(config.refused == std::vector<std::wstring>{ L"Z:\\" });
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
        CHECK(Paths.IniFileDefault == longest);
        CHECK(admin == original);
    }
    SECTION("an oversized path is logged") {
        Redirect(admin, std::wstring(PATHLONG_MAX_CCH, L'x'));
        CHECK_FALSE(HandleRedirect(admin, 1));
        CHECK(config.diagnostics == 1);
    }
    SECTION("an empty one is no redirect") {
        Redirect(admin, L"");
        CHECK_FALSE(HandleRedirect(admin, 1));
        CHECK(config.diagnostics == 0);
    }
    SECTION("one that cannot be expanded is logged") {
        Redirect(admin, L"%NP3_UNSET%\\Notepad3.ini");
        TestSetExpandMode(1);
        CHECK_FALSE(HandleRedirect(admin, 1));
        CHECK(config.diagnostics == 1);
    }
    SECTION("a relative one without a program directory is logged") {
        TestSetCacheMode(3);
        Redirect(admin, L"sub\\np3.ini");
        CHECK_FALSE(HandleRedirect(admin, 1));
        CHECK(config.diagnostics == 1);
    }
    CHECK(config.cacheSaves == 0);
    CHECK(admin == original);
    if (config.refused.empty()) {
        CHECK(Paths.IniFileDefault == L"C:\\existing-fallback.ini");
        CHECK(errors.empty());
    }
}

TEST_CASE("A relative INI or redirect is relative to the program directory", "[config][ini]")
{
    TempRoot root;
    TestSetCacheMode(1); // the program is D:\first\Notepad3.exe
    std::wstring relative = L"sub\\np3.ini";

    SECTION("an INI") {
        CHECK_FALSE(_CheckAndSetIniFile(relative));
        CHECK(relative == L"sub\\np3.ini");
        REQUIRE_FALSE(config.queried.empty());
        CHECK(config.queried.front() == L"D:\\first\\sub\\np3.ini");
    }
    SECTION("a redirect target, which is created there") {
        std::wstring admin = root.File(L"admin.ini", "");
        Redirect(admin, relative);
        std::vector<DWORD> errors;
        infoBoxLastError.Install([&errors](LPCWSTR, DWORD error) { errors.push_back(error); return error; });
        CHECK(HandleRedirect(admin, 1));
        CHECK(config.refused == std::vector<std::wstring>{ L"D:\\first\\sub" });
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
        CHECK(Paths.IniFileDefault == L"D:\\first\\sub\\np3.ini");
    }
    SECTION("a path that fails to expand is not looked up; the alternates are") {
        TestSetExpandMode(1);
        CHECK_FALSE(_CheckAndSetIniFile(relative));
        REQUIRE_FALSE(config.queried.empty());
        CHECK(EndsWith(config.queried.front(), L"\\Rizonesoft\\Notepad3\\np3.ini"));
    }
    SECTION("without a program directory it is not looked up; the alternates are") {
        Path_ReleaseCaches();
        TestSetCacheMode(3);
        CHECK_FALSE(_CheckAndSetIniFile(relative));
        REQUIRE_FALSE(config.queried.empty());
        CHECK(EndsWith(config.queried.front(), L"\\Rizonesoft\\Notepad3\\np3.ini"));
    }
}

TEST_CASE("A failed attribute query keeps the INI and its redirect, and stops the save", "[config][ini]")
{
    TempRoot root;
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&errors](LPCWSTR, DWORD error) { errors.push_back(error); return error; });
    std::wstring const locked = root.File(L"locked\\Notepad3.ini");
    std::wstring const user = root.File(L"user.ini");
    config.queryError = ERROR_ACCESS_DENIED;

    SECTION("the INI is kept, not replaced by a fallback") {
        Paths.IniFile = locked;
        Paths.IniFileDefault = L"C:\\unchanged-fallback.ini";
        CHECK(TestIniFile());
        CHECK(Paths.IniFile == locked);
        CHECK(Paths.IniFileDefault == L"C:\\unchanged-fallback.ini");
        CHECK(config.diagnostics == 1);
    }
    SECTION("its redirect is followed") {
        std::wstring admin = locked;
        Redirect(admin, user);
        CHECK(HandleRedirect(admin, 1));
        CHECK(admin == user);
    }
    SECTION("Save Settings Now reports the error and saves nothing") {
        Paths.IniFile = locked;
        CmdSaveSettingsNow();
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
        CHECK(config.cacheSaves == 0);
    }
    SECTION("an existing INI is not truncated") {
        std::wstring const ini = root.File(L"keep.ini", "keep");
        DWORD size = 0;
        CHECK_FALSE(CreateIniFile(ini.c_str(), &size));
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
        config.queryError = ERROR_SUCCESS;
        CHECK(CreateIniFile(ini.c_str(), &size));
        CHECK(size == 4);
        REQUIRE(DeleteFileW(ini.c_str()));
        CHECK(CreateIniFile(ini.c_str(), &size));
        CHECK(size == 0);
    }
}

TEST_CASE("CreateIniFile creates the INI's folder", "[config][ini]")
{
    TempRoot root;
    DWORD size = 123;

    SECTION("A new folder")
    {
        std::wstring const ini = root.File(L"new\\nested\\Notepad3.ini");
        CHECK(CreateIniFile(ini.c_str(), &size));
        CHECK(size == 0);
        CHECK(std::filesystem::exists(ini));
    }
    SECTION("An existing folder")
    {
        root.File(L"existing\\other.txt", "x");
        std::wstring const ini = root.File(L"existing\\Notepad3.ini");
        CHECK(CreateIniFile(ini.c_str(), &size));
        CHECK(std::filesystem::exists(ini));
    }
}

TEST_CASE("CreateIniFile reports a folder it cannot have once, before creating the file", "[config][ini]")
{
    TempRoot root;
    std::vector<std::wstring> messages;
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&](LPCWSTR message, DWORD error) {
        messages.emplace_back(message);
        errors.push_back(error);
        return error;
    });
    DWORD size = 123;
    std::wstring directory;

    SECTION("A file in place of the folder")
    {
        directory = root.File(L"conflict", "x");
        CHECK_FALSE(CreateIniFile((directory + L"\\Notepad3.ini").c_str(), &size));
        CHECK(errors == std::vector<DWORD>{ ERROR_FILE_EXISTS });
    }
    SECTION("A folder that cannot be created")
    {
        directory = L"C:\\np3-refused";
        CHECK_FALSE(CreateIniFile(L"C:\\np3-refused\\Notepad3.ini", &size));
        CHECK(config.refused == std::vector<std::wstring>{ L"C:\\np3-refused" });
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
    }
    CHECK(size == 0);
    CHECK(config.queried.empty());
    REQUIRE(messages.size() == 1);
    CHECK(messages[0].starts_with(L"CreateIniFile("));
    CHECK(messages[0].find(Path_FindFileNamePath(directory.c_str())) != std::wstring::npos);
    CHECK(EndsWith(messages[0], L"): FAILED TO CREATE INI FILE DIRECTORY!"));
}

TEST_CASE("CreateIniFile reports a failed creation or size read with the open's error", "[config][ini]")
{
    TempRoot root;
    std::vector<std::wstring> messages;
    std::vector<DWORD> errors;
    infoBoxLastError.Install([&](LPCWSTR message, DWORD error) {
        messages.emplace_back(message);
        errors.push_back(error);
        return error;
    });
    DWORD size = 123;

    SECTION("A folder in place of the INI is not created")
    {
        root.File(L"folder.ini\\inner.txt", "x");
        std::wstring const ini = root.File(L"folder.ini");
        CHECK_FALSE(CreateIniFile(ini.c_str(), &size));
        CHECK(size == 0);
        CHECK(errors == std::vector<DWORD>{ ERROR_ACCESS_DENIED });
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].starts_with(L"CreateIniFile("));
        CHECK(EndsWith(messages[0], L"): FAILED TO CREATE INITIAL INI FILE!"));
    }
    SECTION("An INI held open without sharing has an unknown size")
    {
        std::wstring const ini = root.File(L"Notepad3.ini", "keep");
        HANDLE const held = CreateFileW(ini.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        REQUIRE(held != INVALID_HANDLE_VALUE);
        bool const writable = CreateIniFile(ini.c_str(), &size);
        CloseHandle(held);
        CHECK(writable);
        CHECK(size == INVALID_FILE_SIZE);
        CHECK(errors == std::vector<DWORD>{ ERROR_SHARING_VIOLATION });
        REQUIRE(messages.size() == 1);
        CHECK(EndsWith(messages[0], L"): FAILED TO READ FILESIZE!"));
    }
}

TEST_CASE("Nested settings openers share one cache, saved once by the outermost close", "[config][ini]")
{
    TempRoot root;
    Paths.IniFile = root.File(L"Notepad3.ini", "");

    SECTION("a save asked by an inner close") {
        CHECK(OpenSettingsFile("outer"));
        CHECK(OpenSettingsFile("inner"));
        CHECK(config.cacheLoads == 1);
        CHECK_FALSE(CloseSettingsFile("inner", true));
        CHECK(config.cached);
        CHECK(config.cacheSaves == 0);
        CHECK(CloseSettingsFile("outer", false));
        CHECK_FALSE(config.cached);
        CHECK(config.cacheSaves == 1);
    }
    SECTION("no save asked") {
        CHECK(OpenSettingsFile("readonly"));
        CHECK_FALSE(CloseSettingsFile("readonly", false));
        CHECK_FALSE(config.cached);
        CHECK(config.cacheSaves == 0);
    }
    SECTION("nesting deeper than the name slots still balances") {
        for (int depth = 0; depth < 12; ++depth) {
            CHECK(OpenSettingsFile("deep"));
        }
        for (int depth = 1; depth < 12; ++depth) {
            CHECK_FALSE(CloseSettingsFile("deep", true));
        }
        CHECK(CloseSettingsFile("deep", true));
        CHECK(config.cacheSaves == 1);
        CHECK_FALSE(CloseSettingsFile("unopened", true));
        CHECK(config.cacheSaves == 1);
    }
    SECTION("a cache marked incomplete is not saved; the next load clears the mark") {
        MRULIST list{};
        list.szRegKey = L"Recent Files";
        list.iSize = 1;
        list.items[0] = L"D:\\file.txt";
        CHECK(OpenSettingsFile("discard"));
        config.failSetString = true;
        MRU_Save(&list);
        config.failSetString = false;
        CHECK_FALSE(CloseSettingsFile("discard", true));
        CHECK_FALSE(config.cached);
        CHECK(config.cacheSaves == 0);
        CHECK(OpenSettingsFile("after"));
        CHECK(CloseSettingsFile("after", true));
        CHECK(config.cacheSaves == 1);
    }
    SECTION("without write access nothing is saved, and the stack still balances") {
        REQUIRE(SetFileAttributesW(Paths.IniFile.c_str(), FILE_ATTRIBUTE_READONLY));
        CHECK(OpenSettingsFile("nosave"));
        CHECK_FALSE(CloseSettingsFile("nosave", true));
        CHECK(config.cached);
        CHECK(config.cacheSaves == 0);
        REQUIRE(SetFileAttributesW(Paths.IniFile.c_str(), FILE_ATTRIBUTE_NORMAL));
        ResetIniFileCache();
    }
}
