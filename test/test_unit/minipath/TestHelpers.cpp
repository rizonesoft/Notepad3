#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>

TEST_CASE("ExtractFirstArgument splits off the first argument", "[minipath][utilities]")
{
    std::wstring arg1;
    std::wstring arg2;
    CHECK(ExtractFirstArgument(L"  \"C:\\a b\\x.exe\"  -p 1 ", arg1, arg2));
    CHECK(arg1 == L"C:\\a b\\x.exe");
    CHECK(arg2 == L"-p 1");
    CHECK(ExtractFirstArgument(L"x.exe arg", arg1, arg2));
    CHECK(arg1 == L"x.exe");
    CHECK(arg2 == L"arg");
    CHECK(ExtractFirstArgument(L"x.exe", arg1, arg2));
    CHECK(arg2.empty());
    CHECK_FALSE(ExtractFirstArgument(L"", arg1, arg2));
    CHECK(ExtractFirstArgument(L"   ", arg1, arg2));
    CHECK(arg1.empty());

    std::wstring inPlace = L"a b c";
    CHECK(ExtractFirstArgument(inPlace.c_str(), arg1, inPlace));
    CHECK(arg1 == L"a");
    CHECK(inPlace == L"b c");

    std::wstring const longArg(300, L'x');
    CHECK(ExtractFirstArgument((L"\"" + longArg + L"\"  -p ").c_str(), arg1, arg2));
    CHECK(arg1 == longArg);
    CHECK(arg2 == L"-p");
}

TEST_CASE("String helpers find the file name, split filters, trim and replace tabs", "[minipath][utilities]")
{
    WCHAR file[MAX_PATH] = L"C:\\a\\b.txt";
    CHECK(GetFilenameStr(file) == file + 5);
    WCHAR bare[MAX_PATH] = L"b.txt";
    CHECK(GetFilenameStr(bare) == bare);

    WCHAR filter[MAX_PATH] = L"a\nb\n";
    PrepareFilterStr(filter);
    CHECK(filter[0] == L'a');
    CHECK(filter[1] == L'\0');
    CHECK(filter[2] == L'b');
    CHECK(filter[3] == L'\0');

    WCHAR trim[MAX_PATH] = L"  a b \t ";
    CHECK(TrimStringW(trim));
    CHECK(std::wstring(trim) == L"a b \t");
    WCHAR empty[MAX_PATH] = L"";
    CHECK_FALSE(TrimStringW(empty));

    WCHAR tabs[MAX_PATH] = L"a\tb\t";
    StrTab2Space(tabs);
    CHECK(std::wstring(tabs) == L"a b ");

    std::wstring const list = FileOpList(L"C:\\a");
    CHECK(list.size() == 5);
    CHECK(list[4] == L'\0');
    CHECK(wcslen(list.c_str()) == 4);
}

TEST_CASE("Shell links are created, recognized and resolved", "[minipath][utilities]")
{
    ResetFakes();
    std::wstring const dir = FreshDir(L"links");
    MakeDir(dir + L"\\target dir");
    WriteText(dir + L"\\target.txt", "x");
    CHECK_FALSE(PathIsLnkFile(L""));
    CHECK_FALSE(PathIsLnkFile((dir + L"\\target.txt").c_str()));
    CHECK_FALSE(PathIsLnkFile((dir + L"\\missing.lnk").c_str()));

    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target.txt").c_str()));
    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target dir").c_str()));
    WIN32_FIND_DATAW data;
    HANDLE const find = FindFirstFileW((dir + L"\\*.lnk").c_str(), &data);
    REQUIRE(find != INVALID_HANDLE_VALUE);
    int links = 0;
    do {
        std::wstring const link = dir + L"\\" + data.cFileName;
        ++links;
        CHECK(PathIsLnkFile(link.c_str()));
        std::wstring target;
        CHECK(PathGetLnkPath(link.c_str(), target));
        std::wstring directory = L"unchanged";
        bool const toDirectory = PathIsLnkToDirectory(link.c_str(), directory);
        if (target.ends_with(L"target dir")) {
            CHECK(target == dir + L"\\target dir");
            CHECK(toDirectory);
            CHECK(directory == dir + L"\\target dir");
        } else {
            CHECK(target == dir + L"\\target.txt");
            CHECK_FALSE(toDirectory);
            CHECK(directory == L"unchanged");
        }
    } while (FindNextFileW(find, &data));
    FindClose(find);
    CHECK(links == 2);

    // A second link to the same target gets a free name in the folder.
    std::wstring const next = NewLinkFileName(dir.c_str(), (dir + L"\\target.txt").c_str());
    CHECK(next.starts_with(dir + L"\\"));
    CHECK(next.ends_with(L".lnk"));
    CHECK_FALSE(Exists(next));
}

TEST_CASE("SearchPathEx looks in the current and the favorites directory", "[minipath][utilities]")
{
    ResetFakes();
    std::wstring const current = FreshDir(L"cur");
    std::wstring const favorites = FreshDir(L"fav");
    WriteText(current + L"\\a.txt", "a");
    WriteText(favorites + L"\\b.txt", "b");
    Settings.szCurDir = current;
    Settings.tchFavoritesDir = favorites;

    std::wstring found;
    CHECK(SearchPathEx(L"a.txt", found));
    CHECK(found == current + L"\\a.txt");
    CHECK(SearchPathEx(L"b.txt", found));
    CHECK(found == favorites + L"\\b.txt");
    CHECK_FALSE(SearchPathEx(L"missing.txt", found));
    CHECK(found == favorites + L"\\b.txt");
    CHECK(SearchPathEx(L"..", found));
    CHECK(found == testBase);

    Settings.szCurDir = testBase.substr(0, 3);
    CHECK(SearchPathEx(L"..", found));
    CHECK(found == L"*.*");
}

TEST_CASE("GetDefaultFavoritesDir is the documents folder, else the Windows directory", "[minipath][utilities]")
{
    ResetFakes();
    CHECK(GetDefaultFavoritesDir() == documentsDir);
    documentsDir.clear();
    WCHAR windows[MAX_PATH];
    REQUIRE(GetWindowsDirectoryW(windows, ARRAYSIZE(windows)) > 0);
    CHECK(GetDefaultFavoritesDir() == windows);
}
