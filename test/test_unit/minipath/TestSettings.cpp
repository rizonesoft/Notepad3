#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>

namespace {

std::wstring SettingsIni()
{
    ResetFakes();
    SetApp(FreshDir(L"settings"));
    return appDir + L"\\minipath.ini";
}

}

TEST_CASE("Settings load application-relative and environment paths and save them relative again", "[minipath][settings]")
{
    std::wstring const ini = SettingsIni();
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\nQuikview.exe=qv\\viewer.exe\r\nQuikviewParams=-x\r\n"
                   "OpenWithDir=%MPTEST_DIR%\\ow\r\nFileFilter=*.txt\r\n[Toolbar Images]\r\nBitmapDefault=tb.bmp\r\n");
    LoadFrom(ini, L"");
    CHECK(Settings.tchFavoritesDir == appDir + L"\\fav");
    CHECK_FALSE(Settings.bNP3sFavoritesSettings);
    CHECK(Settings.szQuickview == appDir + L"\\qv\\viewer.exe");
    CHECK_FALSE(Settings.bHasQuickview);
    CHECK(Settings.szQuickviewParams == L"-x");
    CHECK(Settings.tchOpenWithDir == testBase + L"\\env\\ow");
    CHECK(std::wstring(Settings.tchFilter) == L"*.txt");
    CHECK(Settings.tchToolbarBitmap == L"tb.bmp");
    CHECK_FALSE(IsIniFileCached());

    // Saving makes the paths application-relative again (directories end in a separator) and keeps the Quick View
    // path and parameters apart.
    SaveSettings(false);
    // The save guard resets the cache.
    CHECK_FALSE(IsIniFileCached());
    CHECK(IniGet(ini, L"Settings", L"Favorites") == L"fav\\");
    CHECK(IniGet(ini, L"Settings", L"Quikview.exe") == L"qv\\viewer.exe");
    CHECK(IniGet(ini, L"Settings", L"QuikviewParams") == L"-x");
    CHECK(IniGet(ini, L"Settings", L"OpenWithDir") == L"..\\env\\ow\\");
    CHECK(IniGet(ini, L"Settings", L"FileFilter") == L"*.txt");
    CHECK(IniGet(ini, L"Settings", L"SaveSettings") == L"<none>");
    LoadFrom(ini, L"");
    CHECK(Settings.szQuickview == appDir + L"\\qv\\viewer.exe");
    CHECK(Settings.szQuickviewParams == L"-x");

    // Empty parameters delete their key only.
    Settings.szQuickviewParams.clear();
    SaveSettings(false);
    CHECK(IniGet(ini, L"Settings", L"Quikview.exe") == L"qv\\viewer.exe");
    CHECK(IniGet(ini, L"Settings", L"QuikviewParams") == L"<none>");
}

TEST_CASE("Settings values over MAX_PATH load and save whole", "[minipath][settings]")
{
    std::wstring const ini = SettingsIni();
    std::wstring const longDir = L"Q:\\" + std::wstring(300, L'l');
    WriteText(ini, ("[Settings]\r\nFavorites=Q:\\" + std::string(300, 'l') + "\r\n").c_str());
    LoadFrom(ini, L"");
    CHECK(Settings.tchFavoritesDir.ends_with(longDir.substr(2)));
    SaveSettings(false);
    CHECK(IniGet(ini, L"Settings", L"Favorites").ends_with(longDir.substr(2)));
}

TEST_CASE("Missing settings take known folders and the system viewer", "[minipath][settings]")
{
    std::wstring const ini = SettingsIni();
    WriteText(ini, "[Settings]\r\n");
    LoadFrom(ini, L"");
    CHECK(Settings.tchFavoritesDir == documentsDir);
    WCHAR viewer[MAX_PATH];
    REQUIRE(GetSystemDirectoryW(viewer, ARRAYSIZE(viewer)) > 0);
    CHECK(Settings.szQuickview == std::wstring(viewer) + L"\\Viewers\\Quikview.exe");
    CHECK(SystemQuickviewPath() == Settings.szQuickview);
    CHECK(Settings.tchOpenWithDir == desktopDir);
    CHECK(std::wstring(Settings.tchFilter) == L"*.*");
}

TEST_CASE("Notepad3's INI supplies missing favorites and Open With directories", "[minipath][settings]")
{
    std::wstring const ini = SettingsIni();
    WriteText(ini, "[Settings]\r\n");
    std::wstring const np3Ini = appDir + L"\\Notepad3.ini";
    WriteText(np3Ini, "[Settings]\r\nFavorites=Q:\\np3fav\r\nOpenWithDir=np3ow\r\n");
    LoadFrom(ini, np3Ini);
    CHECK(Settings.bNP3sFavoritesSettings);
    CHECK(Settings.tchFavoritesDir == L"Q:\\np3fav");
    CHECK(Settings.tchOpenWithDir == appDir + L"\\np3ow");

    LoadFrom(ini, appDir + L"\\absent.ini");
    CHECK(Settings.tchFavoritesDir == documentsDir);
}

TEST_CASE("Without SaveSettings only that flag and the MRU directory are written", "[minipath][settings]")
{
    std::wstring const ini = SettingsIni();
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\n");
    LoadFrom(ini, L"");
    Settings.bSaveSettings = false;
    Settings.iStartupDir = 1;
    Settings.szCurDir = L"C:\\cur";
    Settings.tchFavoritesDir = L"C:\\changed";
    SaveSettings(false);
    CHECK(IniGet(ini, L"Settings", L"SaveSettings") == L"false");
    CHECK(IniGet(ini, L"Settings", L"MRUDirectory") == L"C:\\cur");
    CHECK(IniGet(ini, L"Settings", L"Favorites") == L".\\fav");

    // No INI file: nothing to do.
    g_wchIniFile.clear();
    SaveSettings(true);
}
