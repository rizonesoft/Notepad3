#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>

TEST_CASE("CheckIniFile looks beside the program, in AppData and in the profile", "[minipath][discovery]")
{
    ResetFakes();
    SetApp(FreshDir(L"find1"));
    WriteText(appDir + L"\\minipath.ini", "[Settings]\r\n");
    MakeDir(appDataDir + L"\\Rizonesoft\\Notepad3");
    MakeDir(profileDir);
    WriteText(appDataDir + L"\\Rizonesoft\\Notepad3\\only_appdata.ini", "");
    WriteText(profileDir + L"\\only_home.ini", "");

    std::wstring file = L"minipath.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 1);
    CHECK(file == appDir + L"\\minipath.ini");
    file = L"only_appdata.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 1);
    CHECK(file == appDataDir + L"\\Rizonesoft\\Notepad3\\only_appdata.ini");
    file = L"only_home.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 1);
    CHECK(file == profileDir + L"\\only_home.ini");
    file = L"nowhere.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 0);
    CHECK(file == L"nowhere.ini");
    REQUIRE(SetEnvironmentVariableW(L"MPTEST_APP", appDir.c_str()));
    file = L"%MPTEST_APP%\\minipath.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 1);
    CHECK(file == appDir + L"\\minipath.ini");
    SetEnvironmentVariableW(L"MPTEST_APP", nullptr);
    file = appDir + L"\\absent.ini";
    CHECK(CheckIniFile(file, modulePath.c_str()) == 0);
}

TEST_CASE("CheckIniFileRedirect follows an existing target and creates a missing one", "[minipath][discovery]")
{
    ResetFakes();
    SetApp(FreshDir(L"redirect"));
    WriteText(appDir + L"\\redirect.ini", "");
    WriteText(appDir + L"\\admin.ini", "[minipath]\r\nminipath.ini=redirect.ini\r\n");
    std::wstring file = appDir + L"\\admin.ini";
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, modulePath.c_str()) == 1);
    CHECK(file == appDir + L"\\redirect.ini");
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, modulePath.c_str()) == 0);
    CHECK(file == appDir + L"\\redirect.ini");

    // A missing target is created with a [minipath] section.
    WriteText(appDir + L"\\admin.ini", "[minipath]\r\nminipath.ini=created\\new.ini\r\n");
    file = appDir + L"\\admin.ini";
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, modulePath.c_str()) == 1);
    CHECK(file == appDir + L"\\created\\new.ini");
    CHECK(ReadText(appDir + L"\\created\\new.ini").find("[minipath]") != std::string::npos);
}

TEST_CASE("FindIniFile names MiniPath's and Notepad3's INI beside the program", "[minipath][discovery]")
{
    ResetFakes();
    SetApp(FreshDir(L"find2"));
    WriteText(appDir + L"\\minipath.ini", "");
    WriteText(appDir + L"\\Notepad3.ini", "");
    CHECK(FindIniFile() == 1);
    CHECK(g_wchIniFile == appDir + L"\\minipath.ini");
    CHECK(g_wchNP3IniFile == appDir + L"\\Notepad3.ini");

    SetApp(FreshDir(L"find3"));
    g_wchIniFile.clear();
    CHECK(FindIniFile() == 0);
    CHECK(g_wchIniFile == appDir + L"\\minipath.ini");
    CHECK(g_wchNP3IniFile == appDir + L"\\Notepad3.ini");

    g_wchIniFile = L"*?";
    CHECK(FindIniFile() == 0);
    CHECK(g_wchIniFile == L"*?");
}

TEST_CASE("FindIniFile resolves a relative /f path against the working directory, uncut at MAX_PATH", "[minipath][discovery]")
{
    ResetFakes();
    SetApp(FreshDir(L"find-relative"));
    std::wstring previous;
    REQUIRE(Path_GetCurrentDirectoryText(previous));
    std::wstring const launch = FreshDir(L"launch");
    REQUIRE(SetCurrentDirectoryW(launch.c_str()));
    Path_ReleaseCaches();
    // The file exists beside the program, not in the working directory.
    MakeDir(appDir + L"\\rel");
    WriteText(appDir + L"\\rel\\x.ini", "");
    g_wchIniFile = L"rel\\x.ini";
    CHECK(FindIniFile() == 1);
    CHECK(g_wchIniFile == launch + L"\\rel\\x.ini");

    std::wstring const longName(300, L'n');
    g_wchIniFile = L"rel\\" + longName + L".ini";
    CHECK(FindIniFile() == 1);
    CHECK(g_wchIniFile.ends_with(launch + L"\\rel\\" + longName + L".ini"));
    CHECK(SetCurrentDirectoryW(previous.c_str()));
    Path_ReleaseCaches();
}

TEST_CASE("TestIniFile rejects an invalid name and completes a directory", "[minipath][discovery]")
{
    ResetFakes();
    g_wchIniFile = L"*?";
    g_wchIniFile2 = L"x";
    CHECK(TestIniFile() == 0);
    CHECK(g_wchIniFile.empty());
    CHECK(g_wchIniFile2.empty());

    // A directory gets the module's INI name, then minipath.ini.
    SetApp(FreshDir(L"find4"), L"mp64.exe");
    std::wstring const dir = FreshDir(L"inidir");
    WriteText(dir + L"\\minipath.ini", "");
    g_wchIniFile = dir;
    g_wchNP3IniFile.clear();
    CHECK(TestIniFile() == 1);
    CHECK(g_wchIniFile == dir + L"\\minipath.ini");
    CHECK(g_wchNP3IniFile.empty());

    // Notepad3's directory gets Notepad3.ini.
    WriteText(dir + L"\\Notepad3.ini", "");
    g_wchNP3IniFile = dir + L"\\";
    CHECK(TestIniFile() == 1);
    CHECK(g_wchNP3IniFile == dir + L"\\Notepad3.ini");

    std::wstring const empty = FreshDir(L"emptydir") + L"\\";
    g_wchIniFile = empty;
    CHECK(TestIniFile() == 0);
    CHECK(g_wchIniFile.empty());
    CHECK(g_wchIniFile2 == empty + L"mp64.ini");
}
