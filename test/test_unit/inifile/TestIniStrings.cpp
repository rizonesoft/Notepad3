#define NOMINMAX
#include "Config\IniFile.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

// A string reader of IniFile.cpp with the setter of its cache.
struct Reader {
    const char* name;
    bool (*set)(LPCWSTR, LPCWSTR, LPCWSTR);
    size_t (*read)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, size_t);
};

// Both caches are empty before and after a test case.
class CacheFixture {
public:
    CacheFixture() { Reset(); }
    ~CacheFixture() { Reset(); }
    CacheFixture(const CacheFixture&) = delete;
    CacheFixture& operator=(const CacheFixture&) = delete;

private:
    static void Reset()
    {
        ResetIniFileCache();
        ResetTmpCache();
    }
};

WCHAR const high = static_cast<WCHAR>(0xD83D);

}

TEST_CASE("The INI string readers cut a value before a split surrogate pair and copy a value that fits whole", "[inifile]")
{
    CacheFixture const fixture;
    auto const reader = GENERATE(Reader{ "TmpCacheGetString", TmpCacheSetString, TmpCacheGetString },
                                 Reader{ "IniSectionGetString", IniSectionSetString, IniSectionGetString },
                                 Reader{ "IniSectionGetStringNoQuotes", IniSectionSetString, IniSectionGetStringNoQuotes });
    CAPTURE(reader.name);
    REQUIRE(reader.set(L"s", L"pair", L"ab\U0001F600"));
    REQUIRE(reader.set(L"s", L"lone", (std::wstring(L"ab") + high).c_str()));
    WCHAR buffer[4]{};

    CHECK(reader.read(L"s", L"pair", L"", buffer, 4) == 2);
    CHECK(std::wstring(buffer) == L"ab");
    CHECK(reader.read(L"s", L"pair", L"", buffer, 3) == 2);
    CHECK(std::wstring(buffer) == L"ab");
    CHECK(reader.read(L"s", L"missing", L"x\U0001F600", buffer, 4) == 3);
    CHECK(std::wstring(buffer) == L"x\U0001F600");
    CHECK(reader.read(L"s", L"lone", L"", buffer, 4) == 3);
    CHECK(std::wstring(buffer) == std::wstring(L"ab") + high);
    CHECK(reader.read(L"s", L"pair", L"", buffer, 1) == 0);
    CHECK(buffer[0] == L'\0');
    buffer[0] = L'z';
    CHECK(reader.read(L"s", L"pair", L"", buffer, 0) == 0);
    CHECK(buffer[0] == L'z');
}

TEST_CASE("The INI string reader without quotes strips every quote at either end, and only there", "[inifile]")
{
    CacheFixture const fixture;
    WCHAR buffer[41]{};
    REQUIRE(IniSectionSetString(L"s", L"quoted", (L"\"" + std::wstring(40, L'b') + L"\"").c_str()));
    CHECK(IniSectionGetStringNoQuotes(L"s", L"quoted", L"", buffer, 41) == 40);
    CHECK(std::wstring(buffer) == std::wstring(40, L'b'));

    REQUIRE(IniSectionSetString(L"s", L"quoted", L"\"ab'cd\""));
    CHECK(IniSectionGetStringNoQuotes(L"s", L"quoted", L"", buffer, 4) == 3);
    CHECK(std::wstring(buffer) == L"ab'");

    REQUIRE(IniSectionSetString(L"s", L"quoted", L"'\"a'b\"'"));
    CHECK(IniSectionGetStringNoQuotes(L"s", L"quoted", L"", buffer, 41) == 3);
    CHECK(std::wstring(buffer) == L"a'b");

    REQUIRE(IniSectionSetString(L"s", L"quoted", L"\"'"));
    CHECK(IniSectionGetStringNoQuotes(L"s", L"quoted", L"", buffer, 41) == 0);
    CHECK(buffer[0] == L'\0');
}
