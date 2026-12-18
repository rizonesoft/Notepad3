#include "ConfigFakes.h"
#include "../pathlib/PathLibFakes.h"
#include <catch_amalgamated.hpp>
#include <climits>
#include <string>

namespace {

LPCWSTR const section = L"Recent Files";

MRULIST List(int size)
{
    MRULIST list{};
    list.szRegKey = section;
    list.iSize = size;
    return list;
}

void Put(MRULIST& list, int i, LPCWSTR path, DocPos caret, LPCWSTR bookMarks)
{
    list.items[i] = path;
    list.iCaretPos[i] = caret;
    list.iSelAnchPos[i] = caret + 1;
    list.bookMarks[i] = bookMarks;
    list.bDirty[i] = true;
}

// The list the INI holds, with its file properties.
MRULIST Loaded(int size)
{
    MRULIST list = List(size);
    REQUIRE(MRU_Load(&list, true));
    return list;
}

}

TEST_CASE("A file path is added once, found by its absolute form", "[config][mru]")
{
    TestSetPersistenceMode(1);
    Settings.PreserveCaretPos = true;
    MRULIST list = List(3);
    bool already = true;

    CHECK(MRU_AddPathChecked(&list, L"D:\\app\\first.txt", false, false, 1, 10, 11, L"first", &already));
    CHECK_FALSE(already);
    CHECK(*list.items[0] == L"D:\\app\\first.txt");
    CHECK(MRU_AddPathChecked(&list, L"D:\\app\\second.txt", false, false, 2, 20, 21, L"second", &already));
    CHECK_FALSE(already);
    CHECK(list.bookMarks[1] == L"first");
    // the bookmarks may be the entry's own
    CHECK(MRU_AddPathChecked(&list, L"D:\\app\\first.txt", false, false, 3, 30, 31, list.bookMarks[1].c_str(), &already));
    CHECK(already);
    CHECK(list.bookMarks[0] == L"first");
    CHECK(*list.items[1] == L"D:\\app\\second.txt");

    SECTION("a path that cannot be stored or looked up changes nothing") {
        TestSetPersistenceMode(3);
        CHECK_FALSE(MRU_AddPathChecked(&list, L"D:\\app\\first.txt", true, true, 4, 40, 41, list.bookMarks[0].c_str(), &already));
        TestSetPersistenceMode(1);
        CHECK_FALSE(MRU_AddPathChecked(&list, nullptr, false, false, 5, 50, 51, nullptr, &already));
        CHECK_FALSE(already);
        CHECK(list.iCaretPos[0] == 30);
        CHECK(*list.items[0] == L"D:\\app\\first.txt");
        CHECK(*list.items[1] == L"D:\\app\\second.txt");
    }
    SECTION("the lookup compares ordinally, as the file system does") {
        int index = -1;
        CHECK_FALSE(MRU_FindPath(&list, nullptr, &index));
        CHECK(MRU_FindPath(&list, L"D:\\app\\second.txt", &index));
        CHECK(index == 1);
        CHECK(MRU_FindPath(&list, L"D:\\APP\\SECOND.TXT", &index));
        CHECK(index == 1);
        CHECK_FALSE(MRU_FindPath(&list, L"D:\\app\\sec\u00ADond.txt", &index));
    }
}

TEST_CASE("A case-sensitive history keeps an empty text as an entry", "[config][mru]")
{
    MRULIST history = List(3);
    CHECK(MRU_Add(&history, L"abc", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"ABC", 0, -1, -1, nullptr));
    CHECK(MRU_Add(&history, L"abc", 0, -1, -1, nullptr));
    CHECK(*history.items[0] == L"abc");
    CHECK(*history.items[1] == L"ABC");
    CHECK(history.items[2]->empty());
    CHECK(MRU_Add(&history, L"", 0, -1, -1, nullptr));
    CHECK(history.items[0]->empty());
    CHECK(*history.items[1] == L"abc");
    CHECK(*history.items[2] == L"ABC");
    // the text may be the entry's own
    CHECK(MRU_Add(&history, history.items[2]->c_str(), 0, -1, -1, nullptr));
    CHECK(*history.items[0] == L"ABC");
    CHECK(history.items[1]->empty());
    CHECK(*history.items[2] == L"abc");
}

TEST_CASE("The entries count up to the first missing one and are read by index", "[config][mru]")
{
    std::wstring const longText(5000, L'x');
    MRULIST history = List(4);
    history.items[0] = L"first";
    history.items[1] = L"";
    history.items[2] = longText;
    CHECK(MRU_Count(&history) == 3);
    CHECK(MRU_Enum(&history, 0) == L"first");
    CHECK(MRU_Enum(&history, 1).empty());
    CHECK(MRU_Enum(&history, 2) == longText);
    CHECK(MRU_Enum(&history, -1).empty());
    CHECK(MRU_Enum(&history, 3).empty());
    CHECK(MRU_Enum(&history, 4).empty());
    CHECK(MRU_Count(nullptr) == 0);
    CHECK(MRU_Enum(nullptr, 0).empty());
    history.items[1].reset();
    CHECK(MRU_Count(&history) == 1);
}

TEST_CASE("A canonical path reaches the shell's recent documents", "[config][mru]")
{
    Flags.ShellUseSystemMRU = true;
    AddFilePathToRecentDocs(L"D:\\app\\sub\\..\\first.txt");
    AddFilePathToRecentDocs(L"");
    AddFilePathToRecentDocs(nullptr);
    REQUIRE(config.recentDocs.size() == 1);
    CHECK(config.recentDocs[0] == L"D:\\app\\first.txt");
    Flags.ShellUseSystemMRU = false;
    AddFilePathToRecentDocs(L"D:\\app\\second.txt");
    CHECK(config.recentDocs.size() == 1);
}

TEST_CASE("The file list saved to the INI keeps the INI's properties of files this session did not visit", "[config][mru]")
{
    TestSetPersistenceMode(1);
    Settings.PreserveCaretPos = true;
    TempRoot root;
    Paths.IniFile = root.File(L"Notepad3.ini", "");
    MRULIST list = List(3);
    Put(list, 0, L"D:\\app\\first.txt", 30, L"first");
    Put(list, 1, L"D:\\app\\second.txt", 20, L"");
    MRU_Save(&list);

    SECTION("a visited file brings its own") {
        list.iCaretPos[0] = 50;
        list.bDirty[0] = false;
        list.iCaretPos[1] = 60;
        CHECK(MRU_MergeSave(&list, true, false, false));
        MRULIST const saved = Loaded(3);
        CHECK(*saved.items[0] == L"D:\\app\\first.txt");
        CHECK(saved.iCaretPos[0] == 30);
        CHECK(saved.bookMarks[0] == L"first");
        CHECK(*saved.items[1] == L"D:\\app\\second.txt");
        CHECK(saved.iCaretPos[1] == 60);
    }
    SECTION("a caret beyond 2 GB survives") {
        if constexpr (sizeof(DocPos) > sizeof(int)) {
            auto const beyond2GB = static_cast<DocPos>(static_cast<long long>(INT_MAX) + 5);
            list.iCaretPos[0] = beyond2GB;
            MRU_Save(&list);
            list.iCaretPos[0] = 50;
            list.bDirty[0] = false;
            CHECK(MRU_MergeSave(&list, true, false, false));
            CHECK(Loaded(3).iCaretPos[0] == beyond2GB);
        }
    }
    SECTION("a path that cannot be prepared is left out") {
        MRULIST incoming = List(3);
        incoming.items[0] = L"%CSIDL:DESKTOP%\\failed.txt";
        incoming.bDirty[0] = true;
        TestSetPersistenceMode(3);
        CHECK(MRU_MergeSave(&incoming, true, true, true));
        TestSetPersistenceMode(1);
        MRULIST const saved = Loaded(3);
        CHECK(*saved.items[0] == L"D:\\app\\first.txt");
        CHECK(*saved.items[1] == L"D:\\app\\second.txt");
        CHECK_FALSE(saved.items[2]);
    }
}

TEST_CASE("A saved file list is quoted and loaded whole; a list that cannot be stored is not saved", "[config][mru]")
{
    TempRoot root;
    Paths.IniFile = root.File(L"Notepad3.ini", "");
    // longer than any fixed INI line buffer
    std::wstring const longPath = L"D:\\" + std::wstring(5000, L'x') + L".txt";
    MRULIST list = List(1);
    list.items[0] = longPath;

    MRU_Save(&list);
    CHECK(config.cacheSaves == 1);
    CHECK(config.files[Paths.IniFile][section][L"01"] == L"\"" + longPath + L"\"");
    CHECK(*Loaded(1).items[0] == longPath);

    // the section is cleared and only partly rewritten, so the cache is not saved
    list.items[0] = L"D:\\other.txt";
    config.failSetString = true;
    MRU_Save(&list);
    config.failSetString = false;
    CHECK(config.cacheSaves == 1);
    CHECK(config.diagnostics == 1);
    CHECK(*Loaded(1).items[0] == longPath);
}
