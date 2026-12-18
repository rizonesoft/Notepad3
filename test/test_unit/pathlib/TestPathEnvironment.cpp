#include "PathLibFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <shlobj.h>
#include <string>

TEST_CASE("Environment variables expand in paths, tool settings and command lines", "[pathlib][environment]")
{
    REQUIRE(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", L"C:\\fixture folder"));
    REQUIRE(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_UNKNOWN", nullptr));
    std::wstring path = L"\"%NP3_PATHLIB_EXPAND_TEST%\\child\"";
    CHECK(Path_ExpandEnvStringsText(path));
    CHECK(path == L"C:\\fixture folder\\child");
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", nullptr));

    REQUIRE(SetEnvironmentVariableW(L"NP3_TEST_TOOLS", L"C:\\tools"));
    std::wstring text = L"%NP3_TEST_TOOLS%\\app.exe %NP3_TEST_UNDEFINED%";
    CHECK(Path_ExpandEnvironment(text) == ERROR_SUCCESS);
    CHECK(text == L"C:\\tools\\app.exe %NP3_TEST_UNDEFINED%");
    text = L"\"'%NP3_TEST_TOOLS%\\app.exe'\"";
    CHECK(Path_ExpandToolSetting(text) == ERROR_SUCCESS);
    CHECK(text == L"C:\\tools\\app.exe");
    std::wstring desktop;
    CHECK(Path_GetKnownFolderText(FOLDERID_Desktop, desktop) == ERROR_SUCCESS);
    text = L"\"%CSIDL:DESKTOP%\\%NP3_TEST_TOOLS:~3%\"";
    CHECK(Path_ExpandToolSetting(text) == ERROR_SUCCESS);
    CHECK(text == desktop + L"\\%NP3_TEST_TOOLS:~3%");
    text = L"'\"%NP3_TEST_TOOLS%\\app.exe\" %CSIDL:DESKTOP%'";
    CHECK(Path_ExpandCommandLine(text) == ERROR_SUCCESS);
    CHECK(text == L"\"C:\\tools\\app.exe\" " + desktop);
    CHECK(SetEnvironmentVariableW(L"NP3_TEST_TOOLS", nullptr));
}

TEST_CASE("Path_UnExpandEnvStringsText replaces a leading value that ends a component", "[pathlib][environment]")
{
    struct Case { LPCWSTR input; LPCWSTR result; } const cases[] = {
        { L"C:\\fixture\\dir\\C:\\fixture", L"%ALLUSERSPROFILE%\\dir\\C:\\fixture" },
        { L"D:\\fixture\\file", L"%APPDATA%\\file" },
        { L"c:\\fixture\\file", L"%ALLUSERSPROFILE%\\file" },
        { L"c:\\FIXTURE\\dir\\C:\\Fixture", L"%ALLUSERSPROFILE%\\dir\\C:\\Fixture" },
        { L"C:\\fixture", L"%ALLUSERSPROFILE%" },
        { L"C:\\fixtureX\\C:\\fixture", L"C:\\fixtureX\\C:\\fixture" },
        { L"C:\\fixture/file", L"%ALLUSERSPROFILE%/file" },
        { L"prefix\\C:\\fixture", L"prefix\\C:\\fixture" },
        { L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture", L"%ALLUSERSPROFILE%\\C:\\fixture\\C:\\fixture\\C:\\fixture" }
    };
    for (const auto& c : cases) {
        CAPTURE(c.input);
        std::wstring path = c.input;
        Path_UnExpandEnvStringsText(path);
        CHECK(path == c.result);
    }

    // A variable that cannot be read is not replaced; the others still are.
    for (int mode = 1; mode <= 2; ++mode) {
        CAPTURE(mode);
        TestSetEnvMode(mode);
        std::wstring path = L"C:\\fixture\\file";
        Path_UnExpandEnvStringsText(path);
        CHECK(path == L"C:\\fixture\\file");
        path = L"D:\\fixture\\file";
        Path_UnExpandEnvStringsText(path);
        CHECK(path == L"%APPDATA%\\file");
    }
}
