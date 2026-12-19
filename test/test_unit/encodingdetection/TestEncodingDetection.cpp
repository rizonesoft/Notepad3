#include "Helpers.h"
#include "Encoding.h"
#include <catch_amalgamated.hpp>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

namespace {

// The fake UCHARDET: valid UTF-8 is UTF-8, anything else the legacy encoding, at a set confidence.
cpi_enc_t legacyEncoding;
float analysisConfidence;
int analysisCalls;
size_t analysisLength;

cpi_enc_t CP1251() { return Encoding_MatchA("windows-1251"); }
cpi_enc_t CP1258() { return Encoding_MatchA("windows-1258"); }

std::wstring TitleInfo() { return Encoding_GetTitleInfo(); }
bool TitleStartsWith(const wchar_t* text) { return TitleInfo().starts_with(text); }
bool TitleHas(const wchar_t* text) { return TitleInfo().find(text) != std::wstring::npos; }

std::string Encode16(const std::wstring& text, bool bigEndian)
{
    std::string bytes;
    for (wchar_t const ch : text) {
        bytes.push_back(static_cast<char>(bigEndian ? ch >> 8 : ch & 0xFF));
        bytes.push_back(static_cast<char>(bigEndian ? ch & 0xFF : ch >> 8));
    }
    return bytes;
}

ENC_DET_T Detect(const std::string& bytes, bool force = false, bool skip = false, LPCWSTR path = L"test.txt")
{
    return Encoding_DetectEncoding(path, bytes.data(), bytes.size(), CPI_ANSI_DEFAULT, skip, false, force);
}

// UTF-16 text with CRLF lines and two surrogate pairs.
std::wstring Utf16Text()
{
    std::wstring text;
    for (int i = 0; i < 20; ++i) { text += L"UTF-16 text with CRLF\r\n"; }
    return text + L"\xD83D\xDE00 \xD80C\xDC00\r\n";
}

// Normal, debug and forced detection select the same encoding; only debug and forced detection analyze.
void CheckModes(const std::string& bytes, cpi_enc_t expected)
{
    for (bool const debug : { false, true }) {
        Flags.bDevDebugMode = debug;
        for (bool const force : { false, true }) {
            CAPTURE(debug, force);
            int const before = analysisCalls;
            ENC_DET_T const result = Detect(bytes, force);
            CHECK(result.Encoding == expected);
            CHECK(result.bIsReverse == Encoding_IsUNICODE_REVERSE(expected));
            CHECK((analysisCalls > before) == (debug || force));
            if (debug) {
                CHECK(TitleStartsWith(expected == CPI_UTF8SIGN ? L"ENC=UTF-8+BOM" : L"ENC=UTF-16"));
                CHECK(TitleHas(expected == CPI_UTF8SIGN ? L"UCD(50.0%)=UTF-8" : L"UCD(60.0%)=WINDOWS-1252"));
                if (expected != CPI_UTF8SIGN) {
                    CHECK(TitleHas(L"U16=UTF-16"));
                }
            }
        }
    }
    Flags.bDevDebugMode = false;
}

struct DetectionFixture {
    DetectionFixture()
    {
        Globals.hndlProcessHeap = GetProcessHeap();
        Globals.DOSEncoding = CPI_OEM;
        // The code pages of the machine's defaults, fixed.
        ChangeEncodingCodePage(CPI_ANSI_DEFAULT, 1252);
        ChangeEncodingCodePage(CPI_OEM, 437);
        Settings.LoadASCIIasUTF8 = true;
        Settings.DefaultEncoding = CPI_UTF8;
        Settings.UseDefaultForFileEncoding = false;
        Settings.LoadNFOasOEM = false;
        Settings.AnalyzeReliableConfidenceLevel = 60;
        Settings2.LocaleAnsiCodePageAnalysisBonus = 0.20f;
        Flags.bDevDebugMode = false;
        Encoding_Forced(CPI_NONE);
        Encoding_SrcWeak(CPI_NONE);
        legacyEncoding = CPI_ANSI_DEFAULT;
        analysisConfidence = 0.5f;
        analysisCalls = 0;
        analysisLength = 0;
    }
};

}

cpi_enc_t AnalyzeText_UCHARDET(const char* text, size_t length, float* confidence, char* name, int count)
{
    ++analysisCalls;
    analysisLength = length;
    bool nulls = false;
    bool const utf8 = IsValidUTF8(text, length, nullptr, nullptr, &nulls) || nulls;
    StringCchCopyA(name, count, utf8 ? "UTF-8" : legacyEncoding == CP1258() ? "WINDOWS-1258" : "WINDOWS-1252");
    *confidence = analysisConfidence;
    return utf8 ? CPI_UTF8 : legacyEncoding;
}

TEST_CASE_METHOD(DetectionFixture, "The preference bonus applies once, for the analysis hint or the locale", "[encodingdetection]")
{
    for (std::string const sample : { std::string("legacy \xE9"), std::string("UTF-8 \xE2\x82\xAC") }) {
        bool const legacy = sample[0] == 'l';
        for (cpi_enc_t const hint : { CPI_NONE, CPI_ANSI_DEFAULT, CPI_UTF8 }) {
            CAPTURE(sample, hint);
            ENC_DET_T result = INIT_ENC_DET_T;
            Flags.bDevDebugMode = true;
            Encoding_AnalyzeText(sample.data(), sample.size(), &result, hint);
            float const expected = legacy || hint == CPI_UTF8 ? 0.60f : 0.50f;
            CHECK(std::fabs(result.confidence - expected) < 0.00001f);
        }
    }
    Flags.bDevDebugMode = false;
    for (float const weight : { 0.0f, 0.25f, 1.0f }) {
        CAPTURE(weight);
        Settings2.LocaleAnsiCodePageAnalysisBonus = weight;
        ENC_DET_T result = INIT_ENC_DET_T;
        Encoding_AnalyzeText("legacy \xE9", 8, &result, CPI_ANSI_DEFAULT);
        CHECK(std::fabs(result.confidence - (0.5f + 0.5f * weight)) < 0.00001f);
    }
}

TEST_CASE_METHOD(DetectionFixture, "The reliability threshold is inclusive and configurable", "[encodingdetection]")
{
    std::string const legacy = "legacy \xE9";
    // The 20% bonus lifts a raw 50% to the 60% threshold.
    CHECK(Detect(legacy).bIsAnalysisReliable);
    Settings2.LocaleAnsiCodePageAnalysisBonus = 0.0f;
    for (float const confidence : { 0.599f, 0.60f, 0.80f }) {
        CAPTURE(confidence);
        analysisConfidence = confidence;
        CHECK(Detect(legacy).bIsAnalysisReliable == (confidence >= 0.60f));
    }
    analysisConfidence = 0.5f;
    Settings2.LocaleAnsiCodePageAnalysisBonus = 0.20f;
    Settings.AnalyzeReliableConfidenceLevel = 50;
    CHECK(Detect(legacy).bIsAnalysisReliable);
}

TEST_CASE_METHOD(DetectionFixture, "The analysis sample is bounded and line-aligned", "[encodingdetection]")
{
    std::string large(500000, 'x');
    size_t length = 0;
    char* sample = _BuildAnalysisSample(large.data(), large.size(), &length);
    CHECK(sample != nullptr);
    CHECK(length == 200000);
    FreeMem(sample);
    for (size_t pos = 80; pos < large.size(); pos += 81) { large[pos] = '\n'; }
    sample = _BuildAnalysisSample(large.data(), large.size(), &length);
    REQUIRE(sample != nullptr);
    CHECK(length <= 200000);
    CHECK(sample[length - 1] == large.back());
    FreeMem(sample);

#ifndef __SANITIZE_ADDRESS__
    // AddressSanitizer serves HeapAlloc itself and ignores the cap.
    HANDLE const capped = HeapCreate(0, 0, 64 * 1024);
    REQUIRE(capped != nullptr);
    Globals.hndlProcessHeap = capped;
    Flags.bDevDebugMode = true;
    ENC_DET_T const result = Detect(large);
    Flags.bDevDebugMode = false;
    Globals.hndlProcessHeap = GetProcessHeap();
    HeapDestroy(capped);
    // A failed sample allocation falls back to the bounded prefix.
    CHECK(result.Encoding == CPI_UTF8);
    CHECK(analysisLength == 200000);
#endif

    Encoding_Forced(CPI_UTF8SIGN);
    for (std::string const shortText : { "", "x", "xy" }) {
        CAPTURE(shortText);
        // Short unsigned input cannot acquire a requested UTF-8 signature.
        CHECK_FALSE(Detect(shortText).bIsUTF8Sig);
    }
}

TEST_CASE_METHOD(DetectionFixture, "BOM-less UTF-16 is detected, validated and kept apart from explicit choices", "[encodingdetection]")
{
    bool const big = GENERATE(false, true);
    CAPTURE(big);
    cpi_enc_t const expected = big ? CPI_UNICODEBE : CPI_UNICODE;
    std::wstring const text = Utf16Text();
    std::string bytes = Encode16(text, big);
    CheckModes(bytes, expected);
    CheckModes(Encode16(L"\xFEFF" + text, big), big ? CPI_UNICODEBEBOM : CPI_UNICODEBOM);
    CheckModes(bytes + 'x', expected);
    CHECK(Detect(bytes, false, true).Encoding == CPI_ANSI_DEFAULT);

    SECTION("An explicit encoding survives forced detection, and a requested BOM is not invented")
    {
        Encoding_Forced(CPI_UTF8);
        CHECK(Detect(bytes, true).Encoding == CPI_UTF8);
        Encoding_Forced(big ? CPI_UNICODEBEBOM : CPI_UNICODEBOM);
        CHECK_FALSE(Detect(bytes).bHasBOM);
        CHECK(Detect(Encode16(L"\xFEFF" + text, big)).bHasBOM);
        std::string const oppositeBOM = big ? std::string("\xFF\xFE", 2) : std::string("\xFE\xFF", 2);
        ENC_DET_T const opposite = Detect(oppositeBOM + bytes, true);
        CHECK_FALSE(opposite.bHasBOM);
        CHECK(opposite.bIsReverse == big);

        Encoding_Forced(CPI_UTF8);
        Flags.bDevDebugMode = true;
        Detect(bytes, true);
        Flags.bDevDebugMode = false;
        CHECK(TitleStartsWith(L"ENC=UTF-8 <- OVR"));
        CHECK(TitleHas(L"UCD(60.0%)=WINDOWS-1252"));

        Encoding_Forced(big ? CPI_UNICODE : CPI_UNICODEBE);
        ENC_DET_T const forced = Detect(bytes, true);
        CHECK(forced.Encoding == (big ? CPI_UNICODE : CPI_UNICODEBE));
        CHECK(forced.bIsReverse == !big);
    }

    SECTION("Malformed surrogates are rejected, also beyond the first 4096 bytes")
    {
        std::string invalid = bytes + Encode16(L"\xD800", big);
        bool strong = false;
        CHECK(DetectUTF16ByNullDistribution(invalid.data(), invalid.size(), &strong) == CPI_NONE);
        CHECK(DetectUTF16ByWindows(invalid.data(), invalid.size()) == CPI_NONE);
        CHECK(Detect(invalid).Encoding == CPI_ANSI_DEFAULT);
        invalid = bytes + std::string(5000, '\0') + Encode16(L"\xDC00", big);
        CHECK_FALSE(IsValidUTF16(invalid.data(), invalid.size(), big));
        for (std::wstring const bad : { std::wstring(L"\xDC00"), std::wstring(L"\xD800\xD800"), std::wstring(L"\xD800x") }) {
            invalid = bytes + Encode16(bad, big);
            CHECK_FALSE(IsValidUTF16(invalid.data(), invalid.size(), big));
        }
    }

    SECTION("Sparse ASCII NULs leave the Windows evidence")
    {
        std::wstring sparse = L"\r\n";
        for (int i = 0; i < 50; ++i) { sparse += L"\x4E00\x4E81"; }
        sparse += L"\r\n";
        bytes = Encode16(sparse, big);
        CHECK(DetectUTF16ByWindows(bytes.data(), bytes.size()) == expected);
        CheckModes(bytes, expected);
        CHECK(std::wstring(Detect(bytes).selectionReason) == L"UTF-16(WIN)");
    }

    SECTION("UTF-32 precedes the UTF-16 heuristics, unless an encoding is explicit")
    {
        std::string const utf32 = big ? std::string("\0\0\0A\0\0\0B", 8) : std::string("A\0\0\0B\0\0\0", 8);
        ENC_DET_T const result = Detect(utf32);
        CHECK(result.bIsUTF32);
        CHECK(result.bIsReverse == big);
        Flags.bDevDebugMode = true;
        Detect(utf32);
        Flags.bDevDebugMode = false;
        CHECK(TitleHas(L"U8=valid+NUL"));
        Encoding_Forced(CPI_ANSI_DEFAULT);
        CHECK_FALSE(Detect(utf32, true).bIsUTF32);
        std::string const bom32 = big ? std::string("\0\0\xFE\xFF", 4) : std::string("\xFF\xFE\0\0", 4);
        CHECK_FALSE(Detect(bom32 + utf32).bIsUTF32);
    }
}

TEST_CASE_METHOD(DetectionFixture, "UTF-8 with a stray NUL stays UTF-8, and a requested signature strips nothing", "[encodingdetection]")
{
    std::string const utf8 = std::string("Hello\0 Unicode \xE2\x82\xAC\r\n", 20);
    Encoding_Forced(CPI_UTF8SIGN);
    CHECK_FALSE(Detect(utf8).bIsUTF8Sig);
    Encoding_Forced(CPI_NONE);
    CheckModes(std::string("\xEF\xBB\xBF") + utf8, CPI_UTF8SIGN);
    for (bool const debug : { false, true }) {
        Flags.bDevDebugMode = debug;
        CHECK(Detect(utf8).Encoding == CPI_UTF8);
    }
    Flags.bDevDebugMode = false;
    Settings.UseDefaultForFileEncoding = true;
    CHECK(Detect(utf8).Encoding == CPI_UTF8);
}

TEST_CASE_METHOD(DetectionFixture, "A remembered encoding, a file tag and the NFO preference compete with the analysis", "[encodingdetection]")
{
    std::string const legacyText("\xE0\xE1\xE2");
    legacyEncoding = CP1258();
    Encoding_SrcWeak(CP1251());
    ENC_DET_T const hint = Detect(legacyText);
    // An unreliable analysis loses to the remembered encoding, a reliable one wins.
    CHECK(hint.Encoding == CP1251());
    CHECK(hint.analyzedEncoding == CP1258());
    CHECK(std::wstring(hint.selectionReason) == L"HINT");
    analysisConfidence = 0.60f;
    CHECK(Detect(legacyText).Encoding == CP1258());
    analysisConfidence = 0.50f;

    std::string const tagged = legacyText + " coding: windows-1258\n";
    ENC_DET_T const tag = Detect(tagged, true);
    CHECK(tag.Encoding == CP1258());
    CHECK(std::wstring(tag.selectionReason) == L"F-TAG");
    Encoding_Forced(CP1251());
    CHECK(Detect(tagged, true).Encoding == CP1251());
    Encoding_Forced(CPI_NONE);
    Settings.LoadNFOasOEM = true;
    ENC_DET_T const nfo = Detect(tagged, true, false, L"test.nfo");
    CHECK(nfo.Encoding == CPI_OEM);
    CHECK(std::wstring(nfo.selectionReason) == L"NFO/OEM");
}

TEST_CASE_METHOD(DetectionFixture, "The title info names the selection, the UTF-8 scan and the analysis", "[encodingdetection]")
{
    ENC_DET_T result = INIT_ENC_DET_T;
    result.Encoding = CPI_UTF8;
    result.selectionReason = L"UTF-8(valid)";
    result.bUTF8WithNulls = true;
    result.analysisSkipReason = L"disabled";
    _SetEncodingTitleInfo(&result);
    CHECK(TitleHas(L"U8=valid+NUL"));
    CHECK(TitleHas(L"UCD=skipped(disabled)"));

    result.bIsUTF32 = true;
    result.bHasBOM = true;
    result.selectionReason = L"BOM(U32LE->U8)";
    _SetEncodingTitleInfo(&result);
    CHECK(TitleHas(L"U8=not checked"));

    result.bIsUTF32 = false;
    result.bHasBOM = false;
    result.bUCDRan = true;
    result.analyzedEncoding = CPI_ANSI_DEFAULT;
    result.Encoding = CPI_ANSI_DEFAULT;
    result.selectionReason = L"UCD(FORCE)";
    result.forcedEncoding = CPI_ANSI_DEFAULT;
    _SetEncodingTitleInfo(&result);
    CHECK(TitleHas(L"<- UCD(FORCE)"));

    result.selectionReason = L"UCD";
    result.forcedEncoding = CPI_NONE;
    _SetEncodingTitleInfo(&result);
    CHECK(TitleStartsWith(L"ENC=CP1252 <- UCD |"));
    CHECK_FALSE(TitleHas(L"accepted"));
    CHECK_FALSE(TitleHas(L"rejected"));
    CHECK_FALSE(TitleHas(L"ignored"));
}

TEST_CASE_METHOD(DetectionFixture, "The BOM-less UTF-16 fixture files are detected", "[encodingdetection]")
{
    auto const [endian, expected] = GENERATE(table<const char*, cpi_enc_t>({ { "le", CPI_UNICODE }, { "be", CPI_UNICODEBE } }));
    std::string const path = std::string(NP3_TEST_FILES) + "/encoding/UTF-16/test_utf16_" + endian + "_no_bom.txt";
    CAPTURE(path);
    std::ifstream file(path, std::ios::binary);
    REQUIRE(file.is_open());
    std::string const bytes((std::istreambuf_iterator<char>(file)), {});
    CheckModes(bytes, expected);
}
