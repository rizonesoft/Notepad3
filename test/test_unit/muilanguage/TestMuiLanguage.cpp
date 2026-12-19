#include "MuiLanguageFakes.h"
#include <catch_amalgamated.hpp>
#include <cstring>

namespace {

unsigned German() { return GetMUILanguageIndexByLocaleName(L"de-DE"); }

}

TEST_CASE("The settings bridges read the settings structures", "[muilanguage]")
{
    ResetMuiLanguageFakes();
    SETTINGS_T const settings = Settings;
    SETTINGS2_T const settings2 = Settings2;
    CHECK(Settings.DarkModeHiglightContrast == 0);
    CHECK_FALSE(Settings.DialogsLayoutRTL);
    CHECK_FALSE(Settings.MuteMessageBeep);
    Settings2.DarkModeBkgColor = 0x112233;
    Settings2.DarkModeBtnFaceColor = 0x445566;
    Settings2.DarkModeTxtColor = 0x778899;
    Settings2.LargeIconScalePrecent = 150;
    Settings.DarkModeHiglightContrast = 37;
    Settings.DialogsLayoutRTL = true;
    Settings.MuteMessageBeep = true;
    CHECK(GetModeBkColor(true) == 0x112233);
    CHECK(GetModeBtnfaceColor(true) == 0x445566);
    CHECK(Settings2.DarkModeTxtColor == 0x778899);
    CHECK(LargeIconDPI() == 144);
    Settings = settings;
    Settings2 = settings2;
}

TEST_CASE("The language tables agree and are looked up by locale name", "[muilanguage]")
{
    ResetMuiLanguageFakes();
    unsigned const german = German();
    CHECK(MuiLanguages_CountOf() == 26);
    CHECK(grepWinLang_CountOf() == MuiLanguages_CountOf());
    CHECK(grepWinLangPortApps_CountOf() == MuiLanguages_CountOf());
    CHECK(german != 0);
    CHECK(german < MuiLanguages_CountOf());
    CHECK(GetMUILanguageIndexByLocaleName(L"DE-de") == german);
    CHECK(GetMUILanguageIndexByLocaleName(L"not-a-real-locale") == 0);
    CHECK(std::wstring(MUI_LanguageDLLs[german].LocaleName) == L"de-DE");
    CHECK(GetLangIdByLocaleName(L"en-US") == 1033);
    CHECK(GetLangIdByLocaleName(L"") == 1033);
    CHECK(GetLangIdByLocaleName(nullptr) == 1033);
    CHECK(std::wstring(grepWinLangFileName[german].filename) == L"German.lang");
    CHECK(std::wstring(grepWinLangFileNamePortableApps[GetMUILanguageIndexByLocaleName(L"pt-BR")].filename) == L"Portuguese_Brazilian.lang");
}

TEST_CASE("Language strings fall back to the program's resources", "[muilanguage]")
{
    ResetMuiLanguageFakes();
    // kernel32 has no string 40100; the test executable's MuiLanguageStrings.rc has.
    Globals.hLngResContainer = GetModuleHandleW(L"kernel32.dll");
    WCHAR wide[128] = L"";
    char narrow[128] = "";
    CHECK(LoadLngStringW(40100, wide, COUNTOF(wide)) == 8);
    CHECK(std::wstring(wide) == L"fallback");
    CHECK(LoadLngStringA(40100, narrow, COUNTOF(narrow)) == 8);
    CHECK(std::strcmp(narrow, "fallback") == 0);
    CHECK(LoadLngStringW2MB(40100, narrow, COUNTOF(narrow)) == 9);
    CHECK(std::strcmp(narrow, "fallback") == 0);
    CHECK(FormatLngStringW(wide, COUNTOF(wide), 40101, L"word", 42) == 7);
    CHECK(std::wstring(wide) == L"word 42");
    CHECK(FormatLngStringA(narrow, COUNTOF(narrow), 40101, "word", 42) == 7);
    CHECK(std::strcmp(narrow, "word 42") == 0);
}

TEST_CASE("SetMuiLanguage saves a changed language unless the INI is new, and deletes the default", "[muilanguage]")
{
    ResetMuiLanguageFakes();
    Globals.CurrentLngLocaleName[0] = L'\0';
    Settings2.PreferredLanguageLocaleName[0] = L'\0';
    unsigned const german = German();
    Globals.bCanSaveIniFile = true;
    Globals.bIniFileFromScratch = true;
    SetMuiLanguage(german);
    CHECK(std::wstring(Globals.CurrentLngLocaleName) == L"de-DE");
    CHECK(std::wstring(Settings2.PreferredLanguageLocaleName) == L"de-DE");
    CHECK(iniSets == 0);
    CHECK(iniDeletes == 0);

    Globals.bIniFileFromScratch = false;
    SetMuiLanguage(german);
    CHECK(iniSets == 0);
    CHECK(iniDeletes == 0);
    SetMuiLanguage(MuiLanguages_CountOf());
    CHECK(std::wstring(Globals.CurrentLngLocaleName) == L"en-US");
    CHECK(iniDeletes == 1);
    CHECK(iniSets == 0);
    SetMuiLanguage(german);
    CHECK(iniDeletes == 1);
    CHECK(iniSets == 1);
}

TEST_CASE("LoadLanguageResources falls back to the internal language", "[muilanguage]")
{
    ResetMuiLanguageFakes();
    unsigned const german = German();
    testLanguageLoad = true;
    Globals.hLngResContainer = Globals.hInstance;

    // An unknown locale falls back without reading past MUI_LanguageDLLs.
    LoadLanguageResources(L"xx-XX");
    CHECK(Globals.hLngResContainer == Globals.hInstance);
    CHECK(MUI_LanguageDLLs[GetMUILanguageIndexByLocaleName(L"en-US")].bIsActive);
    CHECK(std::wstring(Globals.CurrentLngLocaleName) == L"en-US");
    CHECK(infoBoxes == 1);

    // A failed absolute conversion neither probes nor loads a path relative to the current directory.
    absoluteFailAt = 1;
    LoadLanguageResources(L"de-DE");
    CHECK(absoluteCalls == 1);
    CHECK(queryCalls == 0);
    CHECK(diagnostics == 1);
    CHECK_FALSE(MUI_LanguageDLLs[german].bHasDLL);
    CHECK(Globals.hLngResContainer == Globals.hInstance);
    CHECK(std::wstring(Globals.CurrentLngLocaleName) == L"en-US");
    CHECK(infoBoxes == 2);

    absoluteCalls = 0;
    absoluteFailAt = 2;
    LoadLanguageResources(L"de-DE");
    CHECK(absoluteCalls == 2);
    CHECK(queryCalls == 1);
    CHECK(diagnostics == 1);
    CHECK(MUI_LanguageDLLs[german].bHasDLL);
    CHECK(Globals.hLngResContainer == Globals.hInstance);
    CHECK(std::wstring(Globals.CurrentLngLocaleName) == L"en-US");
    CHECK(infoBoxes == 3);
    testLanguageLoad = false;
}
