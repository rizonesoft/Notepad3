#include <cstdio>
#include <string>
#include <shlobj.h>
#include "PathLib.h"

void TestSetBrowseMode(int);
int TestBrowseShows();
int TestBrowseDialogReleases();
int TestBrowseItemReleases();
LPCWSTR TestBrowseInitial();
void TestSetShellMode(int);
int TestShellSaves();
int TestShellLoads();
void TestShellSetResult(LPCWSTR);
void TestSetCacheMode(int);
int TestCurrentCalls();
LPCWSTR TestShellSavePath();

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    const std::wstring original = L"C:\\initial\\directory-long-enough-to-allocate";
    std::wstring directory = original;
    TestSetBrowseMode(1);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_SUCCESS);
    CHECK(directory == L"D:\\selected\\directory-long-enough-to-allocate");
    CHECK(wcscmp(TestBrowseInitial(), original.c_str()) == 0);
    CHECK(TestBrowseShows() == 1 && TestBrowseDialogReleases() == 1 && TestBrowseItemReleases() == 2);

    for (int mode = 2; mode <= 4; ++mode) {
        directory = original;
        TestSetBrowseMode(mode);
        DWORD const error = Path_BrowseDirectoryText(nullptr, L"title", directory);
        CHECK(error == static_cast<DWORD>(mode == 2 ? ERROR_CANCELLED : mode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
        CHECK(directory == original && TestBrowseShows() == 1 && TestBrowseDialogReleases() == 1);
        CHECK(TestBrowseItemReleases() == (mode == 2 || mode == 3 ? 1 : 2));
    }
    for (int mode = 6; mode <= 8; ++mode) {
        directory = original;
        TestSetBrowseMode(mode);
        CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_GEN_FAILURE);
        CHECK(directory == original);
        CHECK(TestBrowseShows() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseDialogReleases() == (mode == 7 ? 0 : 1));
        CHECK(TestBrowseItemReleases() == (mode == 7 ? 0 : mode == 6 ? 1 : 2));
    }

    directory.clear();
    TestSetBrowseMode(1);
    TestSetCacheMode(3);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_PATH_NOT_FOUND);
    CHECK(directory.empty() && TestCurrentCalls() == 1 && TestBrowseShows() == 0);
    TestSetCacheMode(4);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_PATH_NOT_FOUND);
    CHECK(directory.empty() && TestCurrentCalls() == 1 && TestBrowseShows() == 0);
    TestSetCacheMode(1);
    std::wstring current;
    CHECK(Path_GetCurrentDirectoryText(current) && TestCurrentCalls() == 1);
    TestSetCacheMode(2);
    CHECK(Path_BrowseDirectoryText(nullptr, L"title", directory) == ERROR_SUCCESS);
    CHECK(wcscmp(TestBrowseInitial(), L"D:\\first\\working") == 0 && TestCurrentCalls() == 0);
    Path_ReleaseCaches();
    TestSetCacheMode(0);
    TestSetBrowseMode(0);
    TestSetShellMode(1);
    CHECK(Path_CreateFavLnkPath(L"sample", L"C:\\target\\file.txt", L"C:\\favorites"));
    CHECK(TestShellSaves() == 1 && wcscmp(TestShellSavePath(), L"C:\\favorites\\sample.lnk") == 0);
    TestSetShellMode(5);
    CHECK(!Path_CreateFavLnkPath(L"sample", L"C:\\target\\file.txt", L"C:\\favorites") && TestShellSaves() == 0);
    TestSetShellMode(0);

    std::wstring shortcut = L"C:\\folder\\file.txt";
    TestSetShellMode(1);
    CHECK(Path_ResolveShortcutText(shortcut) && shortcut == L"C:\\folder\\file.txt" && TestShellLoads() == 0);
    shortcut = L"C:\\folder\\file.LNK";
    CHECK(Path_ResolveShortcutText(shortcut) && shortcut == L"C:\\target\\file.txt" && TestShellLoads() == 2);
    shortcut = L"C:\\folder\\file.lnk";
    TestSetShellMode(2);
    CHECK(Path_ResolveShortcutText(shortcut) && shortcut == L"C:\\folder\\file.lnk");
    TestSetShellMode(10);
    CHECK(!Path_ResolveShortcutText(shortcut) && shortcut == L"C:\\folder\\file.lnk" && TestShellLoads() == 2);
    TestSetShellMode(1);
    TestShellSetResult(L"");
    CHECK(!Path_ResolveShortcutText(shortcut) && shortcut == L"C:\\folder\\file.lnk");
    TestSetShellMode(0);

    WCHAR fromText[16] = L"unchanged";
    Path_GetDisplayNamePath(fromText, ARRAYSIZE(fromText), L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, true);
    CHECK(wcscmp(fromText, L"abc ... txt") == 0);
    if (failures) return 1;
    puts("Directory browse checks passed.");
    return 0;
}
