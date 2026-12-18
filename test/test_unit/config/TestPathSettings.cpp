#include "ConfigFakes.h"
#include "../pathlib/PathLibFakes.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <string>

namespace {

// The application in D:\app, the known folders in D:\users.
void UseFixturePaths()
{
    TestSetPersistenceMode(1);
    Paths.ModuleDirectory = L"D:\\app";
}

void SetValue(LPCWSTR key, LPCWSTR value) { config.cache[L"test"][key] = value; }

std::wstring SavedValue(LPCWSTR key) { return config.cache[L"test"][key]; }

const std::wstring oversized(PATHLONG_MAX_CCH, L'x');

}

TEST_CASE("A directory setting is the INI value, else the known folder", "[config][paths]")
{
    UseFixturePaths();
    std::wstring setting = L"previous";
    std::wstring defaultSetting = L"old-default";

    SECTION("without a value it is the known folder, which is the default") {
        CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
        CHECK(setting == L"D:\\users\\desktop");
        CHECK(defaultSetting == L"D:\\users\\desktop");
    }
    SECTION("a value is unquoted and relative to the application; an empty one stays empty") {
        SetValue(L"Favorites", L"\"child\\..\\folder\"");
        CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
        CHECK(setting == L"D:\\app\\folder");
        CHECK(defaultSetting == L"D:\\users\\favorites");
        SetValue(L"Favorites", L"");
        CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
        CHECK(setting.empty());
    }
    SECTION("a failed known folder is the fallback and leaves the default") {
        TestSetPersistenceMode(2);
        CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
        CHECK(setting == L"D:\\app");
        Paths.WorkingDirectory = L"E:\\working";
        CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.WorkingDirectory.c_str(), L"test", L"Favorites"));
        CHECK(setting == L"E:\\working");
        CHECK(defaultSetting == L"old-default");
    }
    SECTION("a known folder out of memory, an unexpandable or an oversized value keeps both") {
        TestSetPersistenceMode(3);
        CHECK_FALSE(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
        TestSetPersistenceMode(1);
        SetValue(L"OpenWithDir", L"relative\\folder");
        TestSetExpandMode(1);
        CHECK_FALSE(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
        TestSetExpandMode(0);
        SetValue(L"OpenWithDir", oversized.c_str());
        CHECK_FALSE(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
        CHECK(setting == L"previous");
        CHECK(defaultSetting == L"old-default");
    }
}

TEST_CASE("A tool setting is unquoted and expanded; a program with switches keeps its quotes", "[config][paths]")
{
    UseFixturePaths();
    std::wstring setting = L"previous";

    SECTION("the forms of a tool") {
        REQUIRE(SetEnvironmentVariableW(L"NP3_TOOL_TEST", L"D:\\Tools"));
        struct { LPCWSTR input; LPCWSTR expected; } const cases[] = {
            { L"", L"" },
            { L"\"\"C:\\Program Files\\browser.exe\"\"", L"C:\\Program Files\\browser.exe" },
            { L"\"%NP3_TOOL_TEST%\\browser.exe\" /option", L"\"D:\\Tools\\browser.exe\" /option" },
            { L"'\"%CSIDL:DESKTOP%\\my browser.exe\" /a'", L"\"D:\\users\\desktop\\my browser.exe\" /a" },
            { L"minipath.exe /option", L"minipath.exe /option" },
            { L"%CSIDL:DESKTOP%\\browser.exe", L"D:\\users\\desktop\\browser.exe" },
            { L"'''quoted.exe'''", L"quoted.exe" }
        };
        for (auto const& c : cases) {
            CAPTURE(std::wstring(c.input));
            SetValue(L"filebrowser.exe", c.input);
            CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
            CHECK(setting == c.expected);
        }
        SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
    }
    SECTION("a failed known folder is the application directory") {
        TestSetPersistenceMode(2);
        SetValue(L"filebrowser.exe", L"%CSIDL:DESKTOP%\\tool.exe");
        CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        CHECK(setting == L"D:\\app\\tool.exe");
    }
    SECTION("a known folder out of memory, an oversized value or expansion keeps the setting") {
        int const logged = config.diagnostics;
        TestSetPersistenceMode(3);
        SetValue(L"filebrowser.exe", L"%CSIDL:DESKTOP%\\tool.exe");
        CHECK_FALSE(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        TestSetPersistenceMode(1);
        SetValue(L"filebrowser.exe", oversized.c_str());
        CHECK_FALSE(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        SetValue(L"filebrowser.exe", L"long enough to require allocation for the tool setting");
        TestSetExpandMode(1);
        CHECK_FALSE(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        TestSetExpandMode(0);
        std::wstring const large(PATHLONG_MAX_CCH - 10, L'x');
        REQUIRE(SetEnvironmentVariableW(L"NP3_TOOL_TEST", large.c_str()));
        SetValue(L"filebrowser.exe", L"%NP3_TOOL_TEST%\\browser.exe");
        CHECK_FALSE(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
        CHECK(setting == L"previous");
        CHECK(config.diagnostics == logged + 4);
    }
}

TEST_CASE("A default directory is unquoted and expanded, or canonicalized against the application", "[config][paths]")
{
    UseFixturePaths();
    std::wstring directory = L"previous";

    SECTION("an empty value clears only what may not stay") {
        CHECK(_PrepareDefaultDirectory(directory, L"\"relative\\folder\"", L"DefaultDirectory", true, false, true));
        CHECK(directory == L"relative\\folder");
        CHECK(_PrepareDefaultDirectory(directory, L"", L"DefaultDirectory", true, false, true));
        CHECK(directory == L"relative\\folder");
        CHECK(_PrepareDefaultDirectory(directory, L"\"child\\..\\folder\"", L"DefaultDirectoryOverride", true, true, false));
        CHECK(directory == L"D:\\app\\folder");
        CHECK(_PrepareDefaultDirectory(directory, L"", L"DefaultDirectoryOverride", true, true, false));
        CHECK(directory.empty());
    }
    SECTION("an oversized or unexpandable value keeps the directory and is logged") {
        CHECK_FALSE(_PrepareDefaultDirectory(directory, oversized.c_str(), L"DefaultDirectory", true, false, true));
        CHECK(config.diagnostics == 1);
        TestSetExpandMode(1);
        CHECK_FALSE(_PrepareDefaultDirectory(directory, L"child\\folder", L"DefaultDirectoryOverride", true, true, false));
        CHECK_FALSE(_PrepareDefaultDirectory(directory, L"%UNKNOWN%\\folder", L"DefaultDirectory", true, false, true));
        CHECK(directory == L"previous");
    }
}

TEST_CASE("A redirecting INI's DefaultDirectory replaces the setting unless it is empty or unusable", "[config][paths]")
{
    UseFixturePaths();
    LPCWSTR const ini = L"D:\\app\\redirect.ini";
    auto load = [ini](LPCWSTR value) {
        config.files[ini][L"Settings2"][L"DefaultDirectory"] = value;
        _LoadRedirectDefaultDirectory(ini);
        return Settings2.DefaultDirectory;
    };
    Settings2.DefaultDirectory = L"previous";

    CHECK(load(L"\"first\\directory\"") == L"first\\directory");
    CHECK(load(L"\"'mixed quotes'\"") == L"mixed quotes");
    CHECK(load(L"%CSIDL:DESKTOP%\\folder") == L"D:\\users\\desktop\\folder");
    CHECK(load(L"second\\directory") == L"second\\directory");
    CHECK(load(L"") == L"second\\directory");
    CHECK(load(oversized.c_str()) == L"second\\directory");
    config.files.clear();
    _LoadRedirectDefaultDirectory(ini);
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    CHECK(load(L"\"\"").empty());
}

TEST_CASE("A path setting is saved relative to the application or canonicalized", "[config][paths]")
{
    UseFixturePaths();

    CHECK(_SavePathSettingText(L"test", L"path", L"D:\\app\\first.txt", true));
    CHECK(SavedValue(L"path") == L"first.txt\\");
    TestSetPersistenceMode(3);
    CHECK_FALSE(_SavePathSettingText(L"test", L"other", L"D:\\app\\first.txt", true));
    TestSetPersistenceMode(1);
    CHECK(_SavePathSettingText(L"test", L"path", L"child\\..\\folder", false));
    CHECK(SavedValue(L"path") == L"D:\\app\\folder");
    TestSetExpandMode(1);
    CHECK_FALSE(_SavePathSettingText(L"test", L"other", L"child\\..\\folder", false));
    CHECK(config.cache[L"test"].count(L"other") == 0);
    CHECK(config.diagnostics == 2);
}

TEST_CASE("The directory settings are saved when they differ from their defaults", "[config][paths]")
{
    UseFixturePaths();
    TempRoot root;
    Paths.IniFile = root.File(L"Notepad3.ini", "");
    std::wstring const ini = Paths.IniFile;
    config.files[ini][L"Settings"][L"OpenWithDir"] = L"stale";
    config.files[ini][L"Settings"][L"Favorites"] = L"stale";
    config.files[ini][L"Settings"][L"DefaultDirectoryOverride"] = L"stale";
    Defaults.OpenWithDir = L"D:\\users\\desktop";
    Defaults.FavoritesDir = L"D:\\users\\favorites";
    Settings.OpenWithDir = Defaults.OpenWithDir;
    Settings.FavoritesDir = Defaults.FavoritesDir;
    auto saved = [&ini](LPCWSTR key) {
        IniSectionData const& settings = config.files[ini][L"Settings"];
        auto const value = settings.find(key);
        return value == settings.end() ? std::wstring(L"<deleted>") : value->second;
    };

    SECTION("a directory relative to the application, the others deleted") {
        Settings.OpenWithDir = L"D:\\app\\other";
        REQUIRE(SaveAllSettings(true));
        CHECK(saved(L"OpenWithDir") == L"other\\");
        CHECK(saved(L"Favorites") == L"<deleted>");
        CHECK(saved(L"DefaultDirectoryOverride") == L"<deleted>");
    }
    SECTION("the favorites") {
        Settings.FavoritesDir = L"D:\\app\\favorites";
        REQUIRE(SaveAllSettings(true));
        CHECK(saved(L"OpenWithDir") == L"<deleted>");
        CHECK(saved(L"Favorites") == L"favorites\\");
    }
    SECTION("the default directory override, canonicalized") {
        Settings.DefaultDirectoryOverride = L"child\\..\\folder";
        REQUIRE(SaveAllSettings(true));
        CHECK(saved(L"DefaultDirectoryOverride") == L"D:\\app\\folder");
    }
}
