#include "Helpers.h"
#include "Encoding.h"
#include "uchardet/uchardet/src/uchardet.h"
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cstring>
#include <string>

namespace {

bool failCharsetCopy;

struct Sample {
    const char* label;
    std::string bytes;
};
Sample const samples[] = {
    { "empty", {} },
    { "ascii", "Plain ASCII text.\n" },
    { "nbsp", std::string("word\xa0word", 9) },
    { "utf8", "Gr\xc3\xbc\xc3\x9f" "e \xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e" },
    { "utf8-bom", "\xef\xbb\xbf" "hello" },
    { "utf16-bom", std::string("\xff\xfe" "a\0", 4) },
    { "latin1", "Caf\xe9 et cr\xe8me, d\xe9j\xe0 vu." },
    { "shift-jis", "\x93\xfa\x96\x7b\x8c\xea\x82\xcc\x83\x65\x83\x58\x83\x67" },
    { "iso-2022", "\x1b$B$3$s$K$A$O\x1b(B" },
    { "hz", "~{VPND~}" },
    { "uncertain", std::string("\x80", 1) },
};
unsigned const filters[] = { UCHARDET_FILTER_ALL, UCHARDET_FILTER_NON_CJK, UCHARDET_FILTER_JAPANESE,
                             UCHARDET_FILTER_CHINESE_SIMPLIFIED, UCHARDET_FILTER_KOREAN, 0 };

struct Detection {
    cpi_enc_t encoding = CPI_NONE;
    float confidence = 0.0f;
    std::string name = "unchanged";
    bool operator==(const Detection&) const = default;
};

// What uchardet's own interface detects, mapped like the adapter maps it; the status and an empty charset are counted.
Detection Expected(const std::string& sample, unsigned filter, int capacity, int& status, bool& empty)
{
    Detection expected;
    uchardet_t detector = uchardet_new();
    uchardet_set_language_filter(detector, filter);
    status = uchardet_handle_data(detector, sample.data(), sample.size());
    uchardet_data_end(detector);
    empty = !*uchardet_get_charset(detector);
    if (status == HANDLE_DATA_RESULT_DETECTED || status == HANDLE_DATA_RESULT_NEED_MORE_DATA) {
        const char* charset = uchardet_get_charset(detector);
        char name[128] = "";
        StringCchCopyA(name, capacity, charset);
        expected.name = name;
        expected.confidence = uchardet_get_confidence(detector);
        expected.encoding = _MapStdEncodingString2CPI(charset, &expected.confidence);
    }
    uchardet_delete(detector);
    expected.confidence = std::clamp(expected.confidence, 0.0f, 1.0f);
    return expected;
}

Detection Actual(const std::string& sample, unsigned filter, int capacity)
{
    Settings2.UchardetLanguageFilter = filter;
    char name[128] = "unchanged";
    Detection actual;
    actual.confidence = -1.0f;
    actual.encoding = AnalyzeText_UCHARDET(sample.data(), sample.size(), &actual.confidence, name, capacity);
    actual.name = name;
    return actual;
}

}

namespace Catch {
template <>
struct StringMaker<Detection> {
    static std::string convert(const Detection& d)
    {
        return std::to_string(d.encoding) + " " + std::to_string(d.confidence) + " '" + d.name + "'";
    }
};
}

char* TestCharsetDup(const char* charset) { return failCharsetCopy ? nullptr : _strdup(charset); }

TEST_CASE("AnalyzeText_UCHARDET reports what uchardet detects, for every filter and buffer size", "[uchardet]")
{
    failCharsetCopy = false;
    int detected = 0;
    int needMore = 0;
    int empty = 0;
    for (Sample const& sample : samples) {
        for (unsigned const filter : filters) {
            for (int const capacity : { 1, 8, 128 }) {
                CAPTURE(sample.label, filter, capacity);
                int status = 0;
                bool noCharset = false;
                CHECK(Actual(sample.bytes, filter, capacity) == Expected(sample.bytes, filter, capacity, status, noCharset));
                detected += status == HANDLE_DATA_RESULT_DETECTED;
                needMore += status == HANDLE_DATA_RESULT_NEED_MORE_DATA;
                empty += noCharset;
            }
        }
    }
    // The samples cover a detection, a need for more data and an empty result.
    CHECK(detected > 0);
    CHECK(needMore > 0);
    CHECK(empty > 0);
}

TEST_CASE("A failed copy of the charset gives an empty result without confidence", "[uchardet]")
{
    failCharsetCopy = true;
    Detection const actual = Actual("ASCII", UCHARDET_FILTER_ALL, 128);
    failCharsetCopy = false;
    CHECK(actual == Detection{ CPI_NONE, 0.0f, "" });
}
