#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <cstring>

TEST_CASE("SplitFilePathLineColNum splits a line and column suffix", "[helpers][strings]")
{
    WCHAR path[128] = L"C:\\folder\\name.c:42:7";
    int line = 0;
    int column = 0;
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(std::wstring(path) == L"C:\\folder\\name.c");
    CHECK(line == 42);
    CHECK(column == 7);

    REQUIRE(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c(25)")));
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(std::wstring(path) == L"C:\\folder\\name.c");
    CHECK(line == 25);
    CHECK(column == -1);

    REQUIRE(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c:123456789")));
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(std::wstring(path) == L"C:\\folder\\name.c");
    CHECK(line == 123456789);
}

TEST_CASE("SplitFilePathLineColNum leaves a path without a valid suffix unchanged", "[helpers][strings]")
{
    // A number beyond int is no line number.
    LPCWSTR const input = GENERATE(L"C:\\folder\\name.c:42+1", L"C:\\folder\\name.c:99999999999", L"C:\\folder\\name.c(1234567890)");
    WCHAR path[128];
    REQUIRE(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), input)));
    int line = 0;
    int column = 0;
    CHECK_FALSE(SplitFilePathLineColNum(path, &line, &column));
    CHECK(std::wstring(path) == input);
}

TEST_CASE("ExtractFirstArgument splits the first argument off", "[helpers][strings]")
{
    WCHAR first[128];
    WCHAR rest[128];
    CHECK(ExtractFirstArgument(L" \"quoted file.txt\"  --next value", first, rest, ARRAYSIZE(first)));
    CHECK(std::wstring(first) == L"quoted file.txt");
    CHECK(std::wstring(rest) == L"--next value");
    CHECK_FALSE(ExtractFirstArgument(L"", first, rest, ARRAYSIZE(first)));

    WCHAR inPlace[128] = L"\\\"\" --next";
    CHECK(ExtractFirstArgument(inPlace + 1, inPlace + 1, rest, ARRAYSIZE(inPlace) - 1));
    CHECK(inPlace[0] == L'\\');
    CHECK(inPlace[1] == L'\0');
    CHECK(std::wstring(rest) == L"--next");
}

TEST_CASE("SlashCtrlW and UnSlashCtrlW escape control characters", "[helpers][strings]")
{
    WCHAR escaped[128];
    CHECK(SlashCtrlW(escaped, ARRAYSIZE(escaped), L"a\nb\tc") == 7);
    CHECK(std::wstring(escaped) == L"a\\nb\\tc");
    CHECK(UnSlashCtrlW(escaped) == 5);
    CHECK(std::wstring(escaped) == L"a\nb\tc");

    WCHAR shortEscaped[4];
    // A pair that does not fit is cut whole.
    CHECK(SlashCtrlW(shortEscaped, ARRAYSIZE(shortEscaped), L"ab\n") == 2);
    CHECK(std::wstring(shortEscaped) == L"ab");
    CHECK(SlashCtrlW(shortEscaped, ARRAYSIZE(shortEscaped), L"a\nb") == 3);
    CHECK(std::wstring(shortEscaped) == L"a\\n");
}

TEST_CASE("ReadVectorFromString reads at most the vector and MIDSZ_BUFFER - 1 characters", "[helpers][strings]")
{
    WCHAR longVector[MIDSZ_BUFFER + 8];
    for (size_t i = 0; i < ARRAYSIZE(longVector) - 1; ++i) {
        longVector[i] = (i % 2) ? L' ' : L'7';
    }
    longVector[ARRAYSIZE(longVector) - 1] = L'\0';
    int vector[4] = { 0 };
    CHECK(ReadVectorFromString(longVector, vector, ARRAYSIZE(vector), 0, 100, -1, false) == 4);
    CHECK(vector[3] == 7);
    int allColumns[MIDSZ_BUFFER] = { 0 };
    CHECK(ReadVectorFromString(longVector, allColumns, ARRAYSIZE(allColumns), 0, 100, -1, false) == MIDSZ_BUFFER / 2);
}

TEST_CASE("ContrastColor clamps dark channels to 0", "[helpers][strings]")
{
    CHECK(ContrastColor(RGB(0x20, 0x80, 0xE0), 2.0f) == RGB(0x00, 0x80, 0xFF));
}

TEST_CASE("Hex2Char decodes escapes and passes UTF-8 through", "[helpers][strings]")
{
    char hex[64] = "a\xc3\xa4\\x41\\u00E4\\q";
    CHECK(Hex2Char(hex, ARRAYSIZE(hex)) == 7);
    CHECK(std::strcmp(hex, "a\xc3\xa4" "A\xc3\xa4q") == 0);
    REQUIRE(SUCCEEDED(StringCchCopyA(hex, ARRAYSIZE(hex), "x\\")));
    CHECK(Hex2Char(hex, ARRAYSIZE(hex)) == 1);
    CHECK(std::strcmp(hex, "x") == 0);
}

TEST_CASE("StrCutIW removes every case-insensitive match", "[helpers][strings]")
{
    WCHAR text[32] = L"oneXXtwoXX";
    CHECK(StrCutIW(text, L"xx") == text);
    CHECK(std::wstring(text) == L"onetwo");
    WCHAR cutTail[] = { L'a', L'X', L'X', L'b', L'\0', L'S', L'T' };
    CHECK(std::wstring(StrCutIW(cutTail, L"xx")) == L"ab");
    // Nothing is read past the original terminator.
    CHECK(cutTail[3] != L'S');
}

TEST_CASE("Ordinal comparisons fold case without linguistic equivalence", "[helpers][strings]")
{
    CHECK(StrEqualsOrdinalI(L"Utf-8", L"UTF-8"));
    CHECK(StrEqualsOrdinalI(L"\u00E4.TXT", L"\u00C4.txt"));
    CHECK_FALSE(StrEqualsOrdinalI(L"ab", L"a\u00ADb"));
    CHECK_FALSE(StrEqualsOrdinalI(L"\u00E4", L"a\u0308"));
    CHECK(StrStartsWithOrdinalI(L"FILE:///c:/x", L"file://"));
    CHECK(StrStartsWithOrdinalI(L"file://", L"file://"));
    CHECK_FALSE(StrStartsWithOrdinalI(L"file:/", L"file://"));
    CHECK_FALSE(StrStartsWithOrdinalI(L"fi\u00ADle://", L"file://"));
    CHECK(StrEqualsOrdinalI(std::wstring_view(L"\u00E4.TXT tail", 5), std::wstring(L"\u00C4.txt")));
    CHECK(StrEqualsOrdinalI(std::wstring_view(), std::wstring_view(L"x", 0)));
    CHECK_FALSE(StrEqualsOrdinalI(std::wstring_view(L"ab"), std::wstring_view(L"abc")));
    CHECK(StrEqualsAsciiI("TabStop", "tabstop"));
    CHECK(StrEqualsAsciiI(std::string_view("SET x", 4), "set "));
    CHECK_FALSE(StrEqualsAsciiI("ts", "tsx"));
    // Only ASCII letters fold.
    CHECK_FALSE(StrEqualsAsciiI("\xC3\x84", "\xC3\xA4"));
}

TEST_CASE("The Ex conversion wrappers convert within int range", "[helpers][strings]")
{
    char narrow[8] = "unused";
    WCHAR wide[8] = L"unused";
    CHECK(WideCharToMultiByteEx(CP_UTF8, 0, L"a\u00e4", -1, narrow, ARRAYSIZE(narrow), nullptr, nullptr) == 4);
    CHECK(std::strcmp(narrow, "a\xc3\xa4") == 0);
    CHECK(MultiByteToWideCharEx(CP_UTF8, 0, "a\xc3\xa4", -1, wide, ARRAYSIZE(wide)) == 3);
    CHECK(std::wstring(wide) == L"a\u00e4");
}

// Debug builds assert on an oversized input instead.
#if defined(_WIN64) && defined(NDEBUG)
TEST_CASE("The Ex conversion wrappers reject inputs above INT_MAX and clamp the capacity", "[helpers][strings]")
{
    char narrow[8] = "unused";
    WCHAR wide[8] = L"unused";
    ptrdiff_t const aboveInt = static_cast<ptrdiff_t>(INT_MAX) + 1;
    // 2^32 + 1 would truncate to a 1-unit prefix that converts successfully.
    ptrdiff_t const wrapsToOne = (static_cast<ptrdiff_t>(1) << 32) + 1;
    ptrdiff_t const length = GENERATE_COPY(aboveInt, wrapsToOne);
    // The last error is read before an assertion can change it.
    SetLastError(ERROR_SUCCESS);
    ptrdiff_t const narrowed = WideCharToMultiByteEx(CP_UTF8, 0, L"a", length, narrow, ARRAYSIZE(narrow), nullptr, nullptr);
    DWORD const narrowError = GetLastError();
    CHECK(narrowed == 0);
    CHECK(narrowError == ERROR_INVALID_PARAMETER);
    CHECK(std::strcmp(narrow, "unused") == 0);
    SetLastError(ERROR_SUCCESS);
    ptrdiff_t const widened = MultiByteToWideCharEx(CP_UTF8, 0, "a", length, wide, ARRAYSIZE(wide));
    DWORD const wideError = GetLastError();
    CHECK(widened == 0);
    CHECK(wideError == ERROR_INVALID_PARAMETER);
    CHECK(std::wstring(wide) == L"unused");

    // A capacity above INT_MAX is clamped; the call writes only its result.
    CHECK(WideCharToMultiByteEx(CP_UTF8, 0, L"a\u00e4", -1, narrow, aboveInt, nullptr, nullptr) == 4);
    CHECK(std::strcmp(narrow, "a\xc3\xa4") == 0);
    CHECK(MultiByteToWideCharEx(CP_UTF8, 0, "a\xc3\xa4", -1, wide, aboveInt) == 3);
    CHECK(std::wstring(wide) == L"a\u00e4");
}
#endif
