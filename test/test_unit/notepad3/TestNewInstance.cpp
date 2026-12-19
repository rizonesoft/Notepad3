#include "AppFakes.h"
#include "Notepad3.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

// The window position LaunchNewInstance passes for app.placement.
std::wstring const position = L"-pos 1,2,300,400,96,0";

std::wstring Module()
{
    std::wstring module;
    REQUIRE(Path_GetModuleFilePathText(module));
    return module;
}

AppFakes::Launch const& Launched()
{
    REQUIRE(app.launches.size() == 1);
    return app.launches.front();
}

}

TEST_CASE("A new instance gets the file quoted after its window position, in the file's directory", "[notepad3][newinstance]")
{
    Paths.WorkingDirectory = L"C:\\Work";
    std::wstring file;
    std::wstring directory;
    SECTION("In a folder")
    {
        file = L"C:\\Notes\\some file.txt";
        directory = L"C:\\Notes";
    }
    SECTION("In a root")
    {
        file = L"C:\\file.txt";
        directory = L"C:\\";
    }
    CHECK(LaunchNewInstance(nullptr, L"/n", file.c_str()));
    CHECK(Launched().file == Module());
    CHECK(Launched().parameters == L"/n " + position + L" \"" + file + L"\"");
    CHECK(Launched().directory == directory);
    CHECK(Launched().show == SW_NORMAL);
}

TEST_CASE("A new instance without a file gets its parameters alone, in the working directory", "[notepad3][newinstance]")
{
    Paths.WorkingDirectory = L"C:\\Work";
    SECTION("With parameters")
    {
        CHECK(LaunchNewInstance(nullptr, L"/n", nullptr));
        CHECK(Launched().parameters == L"/n");
    }
    SECTION("Without")
    {
        CHECK(LaunchNewInstance(nullptr, nullptr, nullptr));
        CHECK(Launched().parameters.empty());
    }
    CHECK(Launched().directory == L"C:\\Work");
}

TEST_CASE("A new instance gets the file as it was before the window placement changed it", "[notepad3][newinstance]")
{
    Paths.CurrentFile = L"C:\\Notes\\readme.md";
    app.onPlacement = [] { Paths.CurrentFile[0] = L'D'; };
    CHECK(LaunchNewInstance(nullptr, L"/n", Paths.CurrentFile.c_str()));
    CHECK(Launched().parameters == L"/n " + position + L" \"C:\\Notes\\readme.md\"");
    CHECK(Launched().directory == L"C:\\Notes");
}

TEST_CASE("A new instance keeps to the command line limit", "[notepad3][newinstance]")
{
    std::wstring const prefix = L"/n " + position + L" \"";
    std::wstring file = L"C:\\Notes\\";
    file.append(CMDLN_LENGTH_LIMIT - prefix.size() - 1 - file.size(), L'x');
    SECTION("A command line at the limit is launched")
    {
        CHECK(LaunchNewInstance(nullptr, L"/n", file.c_str()));
        CHECK(Launched().parameters == prefix + file + L"\"");
    }
    SECTION("A longer file is reported, not launched cut short")
    {
        file += L'x';
        CHECK_FALSE(LaunchNewInstance(nullptr, L"/n", file.c_str()));
        CHECK(app.launches.empty());
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].error == ERROR_INSUFFICIENT_BUFFER);
    }
    SECTION("Longer parameters without a file are reported")
    {
        std::wstring const parameters(CMDLN_LENGTH_LIMIT + 1, L'x');
        CHECK_FALSE(LaunchNewInstance(nullptr, parameters.c_str(), nullptr));
        CHECK(app.launches.empty());
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].error == ERROR_INSUFFICIENT_BUFFER);
    }
}

TEST_CASE("A new instance fails without its program, for a window that is gone, or when the shell fails", "[notepad3][newinstance]")
{
    SECTION("Without its program, which is reported")
    {
        app.moduleLookupFails = true;
        CHECK_FALSE(LaunchNewInstance(nullptr, L"/n", nullptr));
        CHECK(app.launches.empty());
        REQUIRE(app.errors.size() == 1);
        CHECK(app.errors[0].context == L"LaunchNewInstance");
        CHECK(app.errors[0].error == ERROR_FILE_NOT_FOUND);
    }
    SECTION("For a window that is gone")
    {
        CHECK_FALSE(LaunchNewInstance(reinterpret_cast<HWND>(1), L"/n", L"C:\\Notes\\a.txt"));
        CHECK(app.launches.empty());
        CHECK(app.errors.empty());
    }
    SECTION("When the shell fails")
    {
        app.launchError = ERROR_FILE_NOT_FOUND;
        CHECK_FALSE(LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt"));
        CHECK(app.launches.size() == 1);
    }
}
