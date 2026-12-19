#include "Helpers.h"
#include "Encoding.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <string_view>

NP2ENCODING g_Encodings[] = {
    { NCP_DEFAULT | NCP_ANSI, 1252, ",ansi,", 0, L"" },
    { NCP_OEM, 437, ",oem,", 0, L"" },
    { NCP_UNICODE | NCP_UNICODE_BOM, 1200, ",utf-16le-bom,", 0, L"" },
    { NCP_UNICODE | NCP_UNICODE_BOM | NCP_UNICODE_REVERSE, 1201, ",utf-16be-bom,", 0, L"" },
    { NCP_UNICODE, 1200, ",utf-16le,", 0, L"" },
    { NCP_UNICODE | NCP_UNICODE_REVERSE, 1201, ",utf-16be,", 0, L"" },
    { NCP_UTF8, 65001, ",utf-8,utf8,", 0, L"" },
    { NCP_UTF8 | NCP_UTF8_SIGN, 65001, ",utf-8-sig,", 0, L"" },
    { NCP_INTERNAL, 65000, ",utf-7,", 0, L"" },
    { NCP_EXTERNAL_8BIT, 1252, ",windows-1252,", 0, L"" },
    { NCP_EXTERNAL_8BIT, 99999, ",invalid-cp,", 0, L"" }
};

cpi_enc_t Encoding_CountOf(void) { return static_cast<cpi_enc_t>(COUNTOF(g_Encodings)); }
void ChangeEncodingCodePage(const cpi_enc_t, UINT) {}
extern "C" int Scintilla_InputCodePage(void) { return 0; }

namespace {

struct EncodingFixture {
    EncodingFixture()
    {
        Globals.hndlProcessHeap = GetProcessHeap();
        Settings.DefaultEncoding = CPI_UTF8;
    }
};

std::string_view Decode(const char* base64, HeapMemPtr<unsigned char[]>& holder)
{
    size_t length = 0;
    holder.reset(Encoding_Base64Decode(reinterpret_cast<const unsigned char*>(base64), strlen(base64), &length));
    return holder ? std::string_view(reinterpret_cast<const char*>(holder.get()), length) : std::string_view();
}

}

TEST_CASE_METHOD(EncodingFixture, "Encoding_MapIniSetting maps between INI values and encodings, unknown to the default", "[encoding]")
{
    CHECK(Encoding_MapIniSetting(true, 3) == CPI_UTF8);
    CHECK(Encoding_MapIniSetting(false, CPI_UTF8SIGN) == 4);
    CHECK(Encoding_MapIniSetting(true, 1252) == 9);
    CHECK(Encoding_MapIniSetting(false, 9) == 1252);
    CHECK(Encoding_MapIniSetting(true, 99999) == CPI_UTF8);
    CHECK(Encoding_MapIniSetting(false, 999) == CPI_UTF8);
}

TEST_CASE_METHOD(EncodingFixture, "Encoding queries classify the table entries", "[encoding]")
{
    CHECK(Encoding_MapSignature(CPI_UNICODEBOM) == CPI_UNICODE);
    CHECK(Encoding_MapSignature(CPI_UNICODEBEBOM) == CPI_UNICODEBE);
    CHECK(Encoding_MapSignature(CPI_UTF8SIGN) == CPI_UTF8);
    CHECK(Encoding_MapSignature(CPI_UTF8) == CPI_UTF8);
    CHECK(Encoding_MatchA("UTF8") == CPI_UTF8);
    CHECK(Encoding_MatchA("windows-1252") == 9);
    CHECK(Encoding_MatchA("invalid-cp") == CPI_NONE);
    CHECK(Encoding_MatchA("unknown") == CPI_NONE);
    CHECK(Encoding_IsValid(CPI_UTF8));
    CHECK_FALSE(Encoding_IsValid(CPI_NONE));
    CHECK_FALSE(Encoding_IsValid(10));
    CHECK(Encoding_GetWCMBFlagsByCodePage(65001) == 0);
    CHECK(Encoding_GetWCMBFlagsByCodePage(1252) == WC_NO_BEST_FIT_CHARS);
    CHECK(Encoding_IsUNICODE_BOM(CPI_UNICODEBEBOM));
    CHECK(Encoding_IsUNICODE_REVERSE(CPI_UNICODEBE));
    CHECK(Encoding_MaybeUTF8_NO_SIGN(CPI_UTF8));
    CHECK_FALSE(Encoding_MaybeUTF8_NO_SIGN(CPI_UTF8SIGN));
}

TEST_CASE("The BOM checks need the whole mark", "[encoding]")
{
    static const char utf32le[] = "\xff\xfe\x00\x00";
    static const char utf32be[] = "\x00\x00\xfe\xff";
    static const char utf16be[] = "\xfe\xff";
    CHECK(Has_UTF32_LE_BOM(utf32le, 4));
    CHECK_FALSE(Has_UTF16_LE_BOM(utf32le, 4));
    CHECK(Has_UTF16_LE_BOM(utf32le, 2));
    CHECK(Has_UTF32_BE_BOM(utf32be, 4));
    CHECK(Has_UTF16_BE_BOM(utf16be, 2));
    CHECK_FALSE(Has_UTF32_BOM(utf32le, 3));
    CHECK_FALSE(Has_UTF16_BOM(nullptr, 4));
}

TEST_CASE("IsValidUTF8 reports validity, ASCII and NUL bytes", "[encoding]")
{
    static const char withNull[] = { 'a', '\0', 'b' };
    static const char invalid[] = "\xc0\x80\x00";
    struct Case { const char* bytes; size_t length; bool valid; bool ascii; bool hasNull; bool withNull; };
    auto const c = GENERATE_COPY(
        Case{ "abcdefgh", 8, true, true, false, false },
        Case{ "\xc3\xa9", 2, true, false, false, false },
        Case{ withNull, sizeof(withNull), false, false, true, true },
        Case{ invalid, sizeof(invalid) - 1, false, false, true, false },
        Case{ "\xe2\x82", 2, false, false, false, false });
    bool ascii = false;
    bool hasNull = false;
    bool withNullResult = false;
    CHECK(IsValidUTF8(c.bytes, c.length, &ascii, &hasNull, &withNullResult) == c.valid);
    CHECK(ascii == c.ascii);
    CHECK(hasNull == c.hasNull);
    CHECK(withNullResult == c.withNull);
}

TEST_CASE_METHOD(EncodingFixture, "Base64 round-trips binary data", "[encoding]")
{
    static const unsigned char original[] = { 0, 1, 2, 0xfd, 0xfe, 0xff };
    size_t encodedLength = 0;
    HeapMemPtr<unsigned char[]> const encoded(Encoding_Base64Encode(original, sizeof(original), &encodedLength));
    REQUIRE(encoded);
    CHECK(std::string_view(reinterpret_cast<const char*>(encoded.get()), encodedLength) == "AAEC/f7/");
    size_t decodedLength = 0;
    HeapMemPtr<unsigned char[]> const decoded(Encoding_Base64Decode(encoded.get(), encodedLength, &decodedLength));
    REQUIRE(decoded);
    CHECK(decodedLength == sizeof(original));
    CHECK(memcmp(decoded.get(), original, sizeof(original)) == 0);
}

TEST_CASE_METHOD(EncodingFixture, "Base64 decoding accepts missing padding", "[encoding]")
{
    // A single trailing character carries no whole byte.
    auto const [base64, expected] = GENERATE(table<const char*, std::string_view>({
        { "QUI=", "AB" }, { "QUI", "AB" }, { "QQ==", "A" }, { "QUJDQ", "ABC" } }));
    HeapMemPtr<unsigned char[]> holder;
    CHECK(Decode(base64, holder) == expected);
}
