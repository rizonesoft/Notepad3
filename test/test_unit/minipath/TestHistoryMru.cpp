#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>

TEST_CASE("History goes back and forward and skips a case-insensitive repeat", "[minipath][history]")
{
    HISTORY history;
    CHECK(History_Init(&history));
    CHECK_FALSE(History_CanBack(&history));
    CHECK(History_Add(&history, L"C:\\a"));
    CHECK(History_Add(&history, L"C:\\b"));
    CHECK_FALSE(History_Add(&history, L"c:\\B"));
    CHECK(History_Add(&history, L"C:\\c"));

    std::wstring item;
    CHECK(History_Back(&history, item));
    CHECK(item == L"C:\\b");
    CHECK(History_CanForward(&history));
    CHECK(History_Back(&history, item));
    CHECK(item == L"C:\\a");
    CHECK_FALSE(History_Back(&history, item));
    CHECK(History_Forward(&history, item));
    CHECK(item == L"C:\\b");

    // Adding after going back drops the forward entries.
    CHECK(History_Add(&history, L"C:\\d"));
    CHECK_FALSE(History_CanForward(&history));
    CHECK(History_Back(&history, item));
    CHECK(item == L"C:\\b");
}

TEST_CASE("A full history drops the oldest entry", "[minipath][history]")
{
    HISTORY history;
    CHECK(History_Init(&history));
    for (int i = 0; i < HISTORY_ITEMS + 1; ++i) {
        CHECK(History_Add(&history, (L"C:\\" + std::to_wstring(i)).c_str()));
    }
    CHECK(history.iCurItem == HISTORY_ITEMS - 1);
    CHECK(std::wstring(history.psz[0]) == L"C:\\1");
    CHECK(std::wstring(history.psz[HISTORY_ITEMS - 1]) == L"C:\\" + std::to_wstring(HISTORY_ITEMS));
    CHECK_FALSE(History_Add(nullptr, L"C:\\x"));
}

TEST_CASE("MRU lists move a repeat to the front and drop the oldest", "[minipath][mru]")
{
    LPMRULIST mru = MRU_Create(L"Test MRU", MRU_NOCASE, 3);
    REQUIRE(mru);
    CHECK(mru->iSize == 3);
    MRU_Add(mru, L"C:\\a");
    MRU_Add(mru, L"C:\\b");
    MRU_Add(mru, L"c:\\A");
    CHECK(MRU_Count(mru) == 2);
    CHECK(std::wstring(MRU_Enum(mru, 0)) == L"c:\\A");
    CHECK(std::wstring(MRU_Enum(mru, 1)) == L"C:\\b");
    MRU_Add(mru, L"C:\\c");
    MRU_Add(mru, L"C:\\d");
    CHECK(MRU_Count(mru) == 3);
    CHECK(std::wstring(MRU_Enum(mru, 2)) == L"c:\\A");
    CHECK(std::wstring(MRU_Enum(mru, 3)).empty());
    CHECK(MRU_Delete(mru, 0));
    CHECK(std::wstring(MRU_Enum(mru, 0)) == L"C:\\c");
    CHECK(MRU_Count(mru) == 2);
    CHECK_FALSE(MRU_Delete(mru, 3));
    MRU_Destroy(mru);

    LPMRULIST const exact = MRU_Create(L"Test MRU", 0, MRU_MAXITEMS + 5);
    REQUIRE(exact);
    CHECK(exact->iSize == MRU_MAXITEMS);
    MRU_Add(exact, L"C:\\a");
    MRU_Add(exact, L"c:\\A");
    CHECK(MRU_Count(exact) == 2);
    MRU_Destroy(exact);
}

TEST_CASE("Saved MRU values are quoted; loading strips the quotes and skips empty entries", "[minipath][mru]")
{
    ResetFakes();
    std::wstring const ini = FreshDir(L"mru") + L"\\mru.ini";
    WriteText(ini, "[Copy/Move MRU]\r\n01=\"C:\\old\"\r\n02=\r\n03=C:\\unquoted\r\n");
    g_wchIniFile = ini;
    MRU_AddOneItem(L"Copy/Move MRU", L"C:\\new dir");
    CHECK(IniGet(ini, L"Copy/Move MRU", L"01") == L"\"C:\\new dir\"");
    CHECK(IniGet(ini, L"Copy/Move MRU", L"02") == L"\"C:\\old\"");
    CHECK(IniGet(ini, L"Copy/Move MRU", L"03") == L"\"C:\\unquoted\"");
    CHECK(IniGet(ini, L"Copy/Move MRU", L"04") == L"<none>");
    LPMRULIST const loaded = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(loaded));
    CHECK(MRU_Count(loaded) == 3);
    CHECK(std::wstring(MRU_Enum(loaded, 0)) == L"C:\\new dir");
    MRU_Destroy(loaded);
    MRU_AddOneItem(L"Copy/Move MRU", L"");
    CHECK(IniGet(ini, L"Copy/Move MRU", L"01") == L"\"C:\\new dir\"");

    // A long path round-trips whole; a lone quote is kept as it is.
    std::wstring const longItem = L"C:\\" + std::wstring(2000, L'x');
    MRU_AddOneItem(L"Copy/Move MRU", longItem.c_str());
    LPMRULIST const reloaded = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(reloaded));
    CHECK(std::wstring(MRU_Enum(reloaded, 0)) == longItem);
    MRU_Destroy(reloaded);
    WriteText(ini, "[Copy/Move MRU]\r\n01=\"\r\n");
    LPMRULIST const quote = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(quote));
    CHECK(std::wstring(MRU_Enum(quote, 0)) == L"\"");
    MRU_Destroy(quote);
    g_wchIniFile.clear();
    CHECK_FALSE(IsIniFileCached());
}
