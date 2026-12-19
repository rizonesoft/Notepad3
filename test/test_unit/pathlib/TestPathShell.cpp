#include "PathLibFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <string_view>

TEST_CASE("Path_GetLnkPathText reads a shortcut's target", "[pathlib][shell]")
{
    TestSetShellMode(1);
    std::wstring path = L"C:\\shortcut.lnk";
    std::wstring other = L"unchanged";
    CHECK(Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other == L"C:\\target\\file.txt");
    CHECK(TestShellPathCapacity() == PATHLONG_MAX_CCH);
    CHECK(path == L"C:\\shortcut.lnk");
    CHECK(Path_GetLnkPathText(path.c_str(), &path));
    CHECK(path == L"C:\\target\\file.txt");
    CHECK(TestShellLoads() == 2);
    CHECK(TestShellLinkReleases() == 2);
    CHECK(TestShellPersistReleases() == 2);
    WCHAR longShellTarget[301];
    longShellTarget[0] = L'C'; longShellTarget[1] = L':'; longShellTarget[2] = L'\\';
    for (size_t i = 3; i < ARRAYSIZE(longShellTarget) - 1; ++i) { longShellTarget[i] = L'x'; }
    longShellTarget[150] = 0x03a9;
    longShellTarget[ARRAYSIZE(longShellTarget) - 1] = L'\0';
    TestShellSetResult(longShellTarget);
    CHECK(Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other.find(longShellTarget) != std::wstring::npos);

    path = L"C:\\shortcut.lnk";
    other = L"unchanged";
    for (int const mode : { 2, 3, 7 }) {
        CAPTURE(mode);
        TestSetShellMode(mode);
        CHECK_FALSE(Path_GetLnkPathText(path.c_str(), &other));
        CHECK(other == L"unchanged");
    }
    // without a receiver the link is only validated
    TestSetShellMode(4);
    CHECK(Path_GetLnkPathText(path.c_str(), nullptr));
    CHECK_FALSE(Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other == L"unchanged");
    TestSetShellMode(8);
    CHECK(Path_GetLnkPathText(path.c_str(), nullptr));
}

TEST_CASE("Path_CreateFavLnkPath saves a new link and never overwrites one", "[pathlib][shell]")
{
    LPCWSTR const target = L"C:\\target\\file.txt";
    LPCWSTR const favorites = L"C:\\favorites";
    TestSetShellMode(1);
    CHECK(Path_CreateFavLnkPath(L"sample", target, favorites));
    CHECK(TestShellSaves() == 1);
    CHECK(std::wstring_view(TestShellSavePath()) == L"C:\\favorites\\sample.lnk");
    CHECK(std::wstring_view(TestShellTarget()) == target);
    CHECK(Path_CreateFavLnkPath(L"", target, favorites));
    CHECK(TestShellSaves() == 1);
    // an existing link, a failed existence query and a failed target save nothing
    for (int const mode : { 9, 11, 5 }) {
        CAPTURE(mode);
        TestSetShellMode(mode);
        CHECK_FALSE(Path_CreateFavLnkPath(L"sample", target, favorites));
        CHECK(TestShellSaves() == 0);
    }
    TestSetShellMode(6);
    CHECK_FALSE(Path_CreateFavLnkPath(L"sample", target, favorites));
    CHECK(TestShellSaves() == 1);
}

TEST_CASE("Path_CreateDeskLnk links the desktop to Notepad3 with the document as argument", "[pathlib][shell]")
{
    TestSetPersistenceMode(1);
    TestSetCacheMode(1);
    TestSetLinkInfoMode(1);
    TestSetShellMode(1);
    LPCWSTR const quoted = L"\"C:\\Work Folder\\document.txt\"";

    CHECK(Path_CreateDeskLnk(L"C:\\Work Folder\\document.txt", L"description"));
    CHECK(std::wstring_view(TestShellArguments()) == L"-n \"C:\\Work Folder\\document.txt\"");
    CHECK(std::wstring_view(TestShellTarget()) == L"D:\\first\\Notepad3.exe");
    CHECK(std::wstring_view(TestShellSavePath()) == L"D:\\users\\desktop\\test.lnk");
    CHECK(TestShellSaves() == 1);
    CHECK(TestShellLinkReleases() == 1);
    CHECK(TestShellPersistReleases() == 1);
    TestSetShellMode(1);
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    CHECK(std::wstring_view(TestShellArguments()) == L"-n \"C:\\Work Folder\\document.txt\"");
    CHECK(TestShellSaves() == 1);

    SECTION("Without a terminated link name nothing is created")
    {
        for (int const mode : { 2, 3 }) {
            CAPTURE(mode);
            TestSetLinkInfoMode(mode);
            TestSetShellMode(1);
            CHECK_FALSE(Path_CreateDeskLnk(quoted, L"description"));
            CHECK(TestShellSaves() == 0);
            CHECK(TestShellLinkReleases() == 0);
            CHECK(TestShellPersistReleases() == 0);
        }
    }

    SECTION("A link name of MAX_PATH - 1 characters is saved whole")
    {
        TestSetLinkInfoMode(4);
        TestSetShellMode(1);
        CHECK(Path_CreateDeskLnk(quoted, L"description"));
        CHECK(wcslen(TestShellSavePath()) == MAX_PATH - 1);
    }

    SECTION("A failed save or setter releases both interfaces")
    {
        for (int const mode : { 6, 5, 12, 13 }) {
            CAPTURE(mode);
            TestSetShellMode(mode);
            CHECK_FALSE(Path_CreateDeskLnk(quoted, L"description"));
            CHECK(TestShellSaves() == (mode == 6 ? 1 : 0));
            CHECK(TestShellLinkReleases() == 1);
            CHECK(TestShellPersistReleases() == 1);
        }
    }

    SECTION("Without the module path the link is released before its file is asked for")
    {
        Path_ReleaseCaches();
        TestSetCacheMode(3);
        TestSetShellMode(1);
        CHECK_FALSE(Path_CreateDeskLnk(quoted, L"description"));
        CHECK(TestShellSaves() == 0);
        CHECK(TestShellLinkReleases() == 1);
        CHECK(TestShellPersistReleases() == 0);
    }

    SECTION("The module path is read before the link is queried")
    {
        TestSetShellMode(1);
        TestShellSwitchModuleOnQuery(true);
        CHECK(Path_CreateDeskLnk(quoted, L"description"));
        CHECK(std::wstring_view(TestShellTarget()) == L"D:\\first\\Notepad3.exe");
    }

    SECTION("An empty document needs no link")
    {
        TestSetShellMode(1);
        CHECK(Path_CreateDeskLnk(L"", L"description"));
        CHECK(TestShellSaves() == 0);
    }
}

TEST_CASE("Path_BrowseDirectoryText starts in the directory and returns the selection", "[pathlib][shell]")
{
    std::wstring const original = L"C:\\initial\\directory-long-enough-to-allocate";
    std::wstring directory = original;
    TestSetBrowseMode(1);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_SUCCESS);
    CHECK(directory == L"D:\\selected\\directory-long-enough-to-allocate");
    CHECK(std::wstring_view(TestBrowseInitial()) == original);
    CHECK(TestBrowseShows() == 1);
    CHECK(TestBrowseDialogReleases() == 1);
    CHECK(TestBrowseItemReleases() == 2);

    for (int mode = 2; mode <= 4; ++mode) {
        CAPTURE(mode);
        directory = original;
        TestSetBrowseMode(mode);
        DWORD const error = Path_BrowseDirectoryText(nullptr, L"title", directory);
        CHECK(error == static_cast<DWORD>(mode == 2 ? ERROR_CANCELLED : mode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
        CHECK(directory == original);
        CHECK(TestBrowseShows() == 1);
        CHECK(TestBrowseDialogReleases() == 1);
        CHECK(TestBrowseItemReleases() == (mode == 2 || mode == 3 ? 1 : 2));
    }
    for (int mode = 6; mode <= 8; ++mode) {
        CAPTURE(mode);
        directory = original;
        TestSetBrowseMode(mode);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_GEN_FAILURE);
        CHECK(directory == original);
        CHECK(TestBrowseShows() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseDialogReleases() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseItemReleases() == (mode == 7 ? 0 : mode == 6 ? 1 : 2));
    }

    SECTION("Without a directory it starts in the cached current directory")
    {
        directory.clear();
        TestSetBrowseMode(1);
        TestSetCacheMode(3);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_PATH_NOT_FOUND);
        CHECK(directory.empty());
        CHECK(TestCurrentCalls() == 1);
        CHECK(TestBrowseShows() == 0);
        TestSetCacheMode(4);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_PATH_NOT_FOUND);
        CHECK(directory.empty());
        CHECK(TestCurrentCalls() == 1);
        CHECK(TestBrowseShows() == 0);
        TestSetCacheMode(1);
        std::wstring current;
        CHECK(Path_GetCurrentDirectoryText(current));
        CHECK(TestCurrentCalls() == 1);
        TestSetCacheMode(2);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_SUCCESS);
        CHECK(std::wstring_view(TestBrowseInitial()) == L"D:\\first\\working");
        CHECK(TestCurrentCalls() == 0);
    }
}

TEST_CASE("Path_ResolveShortcutText resolves a .lnk file and keeps other paths", "[pathlib][shell]")
{
    std::wstring shortcut = L"C:\\folder\\file.txt";
    TestSetShellMode(1);
    CHECK(Path_ResolveShortcutText(shortcut));
    CHECK(shortcut == L"C:\\folder\\file.txt");
    CHECK(TestShellLoads() == 0);
    shortcut = L"C:\\folder\\file.LNK";
    CHECK(Path_ResolveShortcutText(shortcut));
    CHECK(shortcut == L"C:\\target\\file.txt");
    CHECK(TestShellLoads() == 2);
    // an invalid link is kept; a valid link without a target fails
    shortcut = L"C:\\folder\\file.lnk";
    TestSetShellMode(2);
    CHECK(Path_ResolveShortcutText(shortcut));
    CHECK(shortcut == L"C:\\folder\\file.lnk");
    TestSetShellMode(10);
    CHECK_FALSE(Path_ResolveShortcutText(shortcut));
    CHECK(shortcut == L"C:\\folder\\file.lnk");
    CHECK(TestShellLoads() == 2);
    TestSetShellMode(1);
    TestShellSetResult(L"");
    CHECK_FALSE(Path_ResolveShortcutText(shortcut));
    CHECK(shortcut == L"C:\\folder\\file.lnk");
}
