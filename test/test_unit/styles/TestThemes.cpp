#include "Styles.h"
#include "StylesFakes.h"
#include "Fakes.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <shobjidl.h>
#include <string>
#include <vector>

namespace {

std::wstring const settingsFile = L"C:\\App\\Notepad3.ini";
std::wstring const first = L"C:\\App\\themes\\First.ini";
std::wstring const second = L"C:\\App\\themes\\Second.ini";

struct ThemeFixture {
    ThemeFixture()
    {
        ResetStylesFakes();
        Paths.IniFile = settingsFile;
        Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";
        StringCchCopyW(Settings.CurrentThemeName, COUNTOF(Settings.CurrentThemeName), L"Second");
        Settings.SaveSettings = true;
        Flags.bSettingsFileSoftLocked = false;
        styles.themeFiles = { L"First.ini", L"notes.txt", L"Second.ini" };
        infoBoxLastError.Install([this](LPCWSTR, DWORD error) {
            ++errors;
            reportedError = error;
            return error;
        });
    }
    ~ThemeFixture()
    {
        ThemesItems_Release();
        Paths.IniFile.clear();
        Paths.IniFileDefault.clear();
        Settings.CurrentThemeName[0] = L'\0';
        Settings.SaveSettings = false;
        Globals.uCurrentThemeIndex = 0;
    }
    int errors = 0;
    DWORD reportedError = ERROR_SUCCESS;
};

// What importing a theme of the menu table loads: the settings file, a theme file, or nothing.
std::wstring ImportedPath(int index)
{
    int const loads = styles.loads;
    int const opened = styles.settingsOpened;
    if (!Style_ImportTheme(index)) { return L"<none>"; }
    if (styles.settingsOpened > opened) { return Paths.IniFile; }
    return styles.loads > loads ? styles.loaded : L"<factory>";
}

std::vector<std::wstring> MenuNames()
{
    HMENU const bar = CreateMenu();
    AppendMenuW(bar, MF_STRING, IDM_VIEW_SCHEMECONFIG, L"Schemes");
    REQUIRE(Style_InsertThemesMenu(bar));
    HMENU const themes = GetSubMenu(bar, 0);
    std::vector<std::wstring> names;
    // After the factory reset and a separator.
    for (int i = 2; i < GetMenuItemCount(themes); ++i) {
        WCHAR name[MINI_BUFFER] = L"";
        GetMenuStringW(themes, i, name, COUNTOF(name), MF_BYPOSITION);
        names.emplace_back(name);
    }
    DestroyMenu(bar);
    return names;
}

}

TEST_CASE_METHOD(ThemeFixture, "The themes menu lists the .ini files of the themes directory", "[styles]")
{
    _FillThemesMenuTable();
    CHECK(Globals.uCurrentThemeIndex == 2);
    CHECK(ThemesItems_MaxIndex() == 2);
    CHECK(styles.listedDirectory == L"C:\\App\\themes");
    CHECK(MenuNames() == std::vector<std::wstring>{ L"Standard Config", L"First", L"Second" });
    CHECK(ImportedPath(0) == settingsFile);
    CHECK(ImportedPath(1) == first);
    CHECK(ImportedPath(2) == second);

    SECTION("The extension matches case-insensitively")
    {
        styles.themeFiles.push_back(L"Third.INI");
        _FillThemesMenuTable();
        CHECK(ThemesItems_MaxIndex() == 3);
        CHECK(MenuNames().back() == L"Third");
        CHECK(ImportedPath(3) == L"C:\\App\\themes\\Third.INI");
    }
    SECTION("A theme no longer listed is no longer current")
    {
        styles.themeFiles.pop_back();
        _FillThemesMenuTable();
        CHECK(ThemesItems_MaxIndex() == 1);
        CHECK(ImportedPath(2) == L"<none>");
        CHECK(Globals.uCurrentThemeIndex == 0);
    }
    SECTION("Without a settings file, the themes are beside the default one")
    {
        Paths.IniFile.clear();
        _FillThemesMenuTable();
        CHECK(ImportedPath(0) == L"<none>");
        CHECK(ImportedPath(1) == L"C:\\Fallback\\themes\\First.ini");
        Paths.IniFileDefault.clear();
        _FillThemesMenuTable();
        CHECK(styles.diagnostics == 0);
        CHECK(ThemesItems_MaxIndex() == 0);
    }
    SECTION("A listing failure keeps the themes listed before it")
    {
        styles.failListing = true;
        _FillThemesMenuTable();
        CHECK(styles.diagnostics == 1);
        CHECK(ThemesItems_MaxIndex() == 1);
        CHECK(ImportedPath(1) == first);
        CHECK(Globals.uCurrentThemeIndex == 0);
    }
    SECTION("A missing or unreadable themes directory lists no theme")
    {
        styles.directoryExists = false;
        _FillThemesMenuTable();
        CHECK(ThemesItems_MaxIndex() == 0);
        CHECK(ImportedPath(1) == L"<none>");
        styles.directoryExists = true;
        styles.failQuery = L"C:\\App\\themes";
        _FillThemesMenuTable();
        CHECK(styles.diagnostics == 1);
        CHECK(ThemesItems_MaxIndex() == 0);
    }
}

TEST_CASE_METHOD(ThemeFixture, "A theme switch exports changed styles first and abandons on a failed query", "[styles]")
{
    _FillThemesMenuTable();
    Globals.uCurrentThemeIndex = 1;
    // Saving clears a change that an earlier test case left.
    REQUIRE(Style_SaveSettings(true));
    styles.saves = 0;
    Style_SetThemeModified();

    // A failed query abandons the switch: of the selected theme after saving, of the current one before.
    styles.failQuery = second;
    CHECK_FALSE(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 1);
    CHECK(reportedError == ERROR_ACCESS_DENIED);
    int const resets = styles.resets;
    CHECK(resets > 0);
    CHECK(styles.loaded == first); // loaded to export it, the selected theme not
    CHECK(styles.saves == 1);
    CHECK(Globals.uCurrentThemeIndex == 1);
    styles.failQuery = first;
    CHECK_FALSE(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 2);
    CHECK(styles.resets == resets);
    CHECK(styles.saves == 1);
    CHECK(Globals.uCurrentThemeIndex == 1);
    styles.failQuery.clear();
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(styles.loaded == second);
    CHECK(styles.saved == first);
    CHECK(Globals.uCurrentThemeIndex == 2);
    CHECK(std::wstring(Settings.CurrentThemeName) == L"Second");

    int const saves = styles.saves;
    CHECK(Style_SaveSettings(false));
    CHECK(styles.saves == saves + 1);
    CHECK(styles.saved == second);
    CHECK(ImportedPath(1) == first);
    CHECK(ImportedPath(-1) == L"<factory>");
    styles.fileExists = false;
    CHECK(ImportedPath(1) == L"<none>");
    styles.fileExists = true;
    styles.failQuery = first;
    CHECK(ImportedPath(1) == L"<none>");
    CHECK(errors == 3);
    styles.failQuery.clear();

    int const loads = styles.loads;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG - 1));
    CHECK(Globals.uCurrentThemeIndex == 0);
    CHECK(styles.loads == loads);
    // A factory reset counts as a change: the settings file does not hold the reset styles.
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(styles.settingsCreated == 1);
    CHECK(styles.settingsSaved == 1);
    CHECK(Globals.uCurrentThemeIndex == 1);

    SECTION("Unchanged styles are not exported; a failed export is reported, and the switch goes on")
    {
        styles.saveResult = false;
        int const unchanged = styles.saves;
        CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
        CHECK(styles.saves == unchanged);
        CHECK(styles.infoBoxes == 0);
        CHECK(Globals.uCurrentThemeIndex == 2);
        Style_SetThemeModified();
        CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
        CHECK(styles.infoBoxes == 1);
        CHECK(styles.infoBoxMessage == IDS_MUI_EXPORT_FAIL);
        CHECK(styles.saved == second);
        CHECK(styles.loaded == first);
        CHECK(Globals.uCurrentThemeIndex == 1);
        // The switch cleared the change.
        CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
        CHECK(styles.infoBoxes == 1);
        Globals.uCurrentThemeIndex = 0;
        Style_SetThemeModified();
        CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
        CHECK(styles.infoBoxes == 2);
        CHECK(styles.settingsSaved == 2);
        CHECK(Globals.uCurrentThemeIndex == 1);
        CHECK_FALSE(Style_SaveSettings(false));
    }
    SECTION("Saving clears the change only when the settings are saved")
    {
        Settings.SaveSettings = false;
        int const unsaved = styles.saves;
        CHECK(Style_SaveSettings(false));
        CHECK(styles.saves == unsaved);
        Settings.SaveSettings = true;
        Style_SetThemeModified();
        CHECK(Style_SaveSettings(false));
        styles.saveResult = false;
        int const saved = styles.saves;
        CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
        CHECK(styles.saves == saved);
    }
}

TEST_CASE_METHOD(ThemeFixture, "Exporting opens the theme file without truncating it; importing \"\" is the factory reset", "[styles]")
{
    _FillThemesMenuTable();
    LPCWSTR const path = L"C:\\App\\themes\\new.ini";
    CHECK(Style_ExportToFile(path, false));
    CHECK(styles.creationDisposition == OPEN_ALWAYS);
    CHECK(styles.saved == path);
    styles.creationDisposition = 0;
    Globals.uCurrentThemeIndex = 1;
    CHECK_FALSE(Style_ExportToFile(L"", false));
    CHECK(styles.creationDisposition == 0);
    CHECK(styles.infoBoxMessage == IDS_MUI_SETTINGSNOTSAVED);

    int const loads = styles.loads;
    CHECK(Style_ImportFromFile(L""));
    CHECK(styles.loads == loads);
    CHECK(Style_ImportFromFile(path));
    CHECK(styles.loaded == path);
}

TEST_CASE_METHOD(ThemeFixture, "The theme dialogs open in the themes directory with the INI filter", "[styles]")
{
    std::wstring initial;
    std::wstring filter;
    std::wstring extension;
    DWORD flags = 0;
    bool choose = true;
    styles.fileDialog = [&](std::wstring& path, LPCWSTR initialDir, LPCWSTR filterText, LPCWSTR ext, DWORD dialogFlags) {
        initial = initialDir;
        // A filter is a list of strings ending with an empty one.
        LPCWSTR end = filterText;
        while (*end) { end += wcslen(end) + 1; }
        filter.assign(filterText, end);
        extension = ext;
        flags = dialogFlags;
        if (choose) { path = second; }
        return choose;
    };
    std::wstring const iniFilter(L"INI files\0*.ini\0All files\0*.*\0", 30);

    CHECK(Style_Import(nullptr));
    CHECK(styles.openDialogs == 1);
    CHECK(styles.loaded == second);
    CHECK(styles.createdDirectories == 1);
    CHECK(initial == L"C:\\App\\themes");
    CHECK(filter == iniFilter);
    CHECK(extension == L"ini");
    CHECK(flags == (FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));

    CHECK(Style_Export(nullptr));
    CHECK(styles.saveDialogs == 1);
    CHECK(styles.saved == second);
    CHECK(flags == (FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));
    styles.saveResult = false;
    CHECK_FALSE(Style_Export(nullptr));
    CHECK(styles.infoBoxes == 1);
    CHECK(styles.infoBoxMessage == IDS_MUI_EXPORT_FAIL);

    SECTION("A filter as long as the buffer keeps its double-NUL end")
    {
        HMODULE const language = LoadLibraryExW(L"styles_long_filter.dll", nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
        REQUIRE(language);
        Globals.hLngResContainer = language;
        LPCWSTR seen = nullptr;
        styles.fileDialog = [&](std::wstring&, LPCWSTR, LPCWSTR filterText, LPCWSTR, DWORD) {
            CHECK(filterText[0] == L'X');
            CHECK(filterText[1] == L'\0');
            CHECK(wcslen(filterText + 2) == EXTENSIONS_FILTER_BUFFER - 2);
            CHECK(filterText[EXTENSIONS_FILTER_BUFFER + 1] == L'\0');
            seen = filterText;
            return false;
        };
        CHECK_FALSE(Style_Import(nullptr));
        CHECK(seen);
        Globals.hLngResContainer = Globals.hInstance;
        FreeLibrary(language);
    }
    SECTION("Without a settings file, the dialog opens without a directory")
    {
        Paths.IniFile.clear();
        Paths.IniFileDefault.clear();
        choose = false;
        int const loads = styles.loads;
        CHECK_FALSE(Style_Import(nullptr));
        CHECK(initial.empty());
        CHECK(styles.loads == loads);
    }
}
