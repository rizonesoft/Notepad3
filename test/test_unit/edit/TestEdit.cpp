#include "EditFakes.h"
#include "EditInternal.h"
#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <string>
#include <vector>

namespace {

enum SortMode { SORT_MODE_STD, SORT_MODE_NOCASE, SORT_MODE_LOGICAL, SORT_MODE_LEXICOGRAPH, SORT_MODE_SHUFFLE };

// keyOffsets (or nullptr) gives each line's sort-column start; sorts lines in place.
void SortLines(wchar_t** lines, const int* keyOffsets, int count, int mode, bool descending)
{
    static const int modes[] = { 0, SORT_NOCASE, SORT_LOGICAL, SORT_LEXICOGRAPH };
    int const flags = (mode == SORT_MODE_SHUFFLE) ? SORT_SHUFFLE : (modes[mode] | (descending ? SORT_DESCENDING : SORT_ASCENDING));
    std::vector<SORTLINE> sorted(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        sorted[i].pwszLine = lines[i];
        sorted[i].pwszSortEntry = (lines[i] && keyOffsets) ? lines[i] + keyOffsets[i] : lines[i];
    }
    _SortLines(sorted.data(), count, flags);
    for (int i = 0; i < count; ++i) {
        lines[i] = sorted[i].pwszLine;
    }
}

bool SortsTo(wchar_t* const* input, const int* keyOffsets, int count, int mode, bool descending, wchar_t* const* expected)
{
    std::vector<wchar_t*> lines(input, input + count);
    SortLines(lines.data(), keyOffsets, count, mode, descending);
    return std::equal(lines.begin(), lines.end(), expected);
}

int LogicalCompare(wchar_t* a, wchar_t* keyA, wchar_t* b, wchar_t* keyB, bool reverse)
{
    SORTLINE const x = { a, keyA, nullptr };
    SORTLINE const y = { b, keyB, nullptr };
    return reverse ? CmpStdLogical(&y, &x) : CmpStdLogical(&x, &y);
}

enum JoinMode { JOIN_KEEP, JOIN_REMZEROLEN, JOIN_REMDUP, JOIN_UNIQUNIQ, JOIN_UNITEDUP, JOIN_SHUFFLE };

// Joins sorted lines in ascending mode (as shuffled lines for JOIN_SHUFFLE) with CRLF; a null line is a zero-length one.
std::string JoinSortedLines(const char* const* lines, int count, int mode)
{
    static const int modes[] = { 0, SORT_REMZEROLEN, SORT_REMDUP, SORT_UNIQUNIQ, SORT_UNITEDUP, SORT_SHUFFLE };
    std::vector<SORTLINE> sorted(static_cast<size_t>(count));
    std::vector<std::wstring> keys(static_cast<size_t>(count));
    int zeroLength = 0;
    for (int i = 0; i < count; ++i) {
        if (lines[i]) {
            keys[i].resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, lines[i], -1, nullptr, 0)));
            MultiByteToWideChar(CP_UTF8, 0, lines[i], -1, keys[i].data(), static_cast<int>(keys[i].size()));
            sorted[i].pwszLine = sorted[i].pwszSortEntry = keys[i].data();
            sorted[i].pszLine = const_cast<char*>(lines[i]);
        }
        zeroLength += lines[i] ? 0 : 1;
    }
    char* const result = _JoinSortedLines(sorted.data(), count, SORT_ASCENDING | modes[mode], zeroLength, "\r\n");
    REQUIRE(result);
    std::string text(result);
    FreeMem(result);
    return text;
}

int Sign(int value) { return (value > 0) - (value < 0); }
int LogicalCmp(const wchar_t* a, const wchar_t* b) { return StrCompareLinguistic(a, b, SORT_DIGITSASNUMBERS | NORM_IGNORECASE); }

bool AutoCWords(const std::vector<const char*>& input, const std::vector<std::string>& expected)
{
    std::vector<std::string> words;
    for (const char* word : input) {
        _InsertAutoCWord(words, word, strlen(word));
    }
    return words == expected;
}

}

TEST_CASE("EditDetectEOLMode counts the line ends and picks the most frequent", "[edit][text]")
{
    EditFileIOStatus st = {};
    st.iEOLMode = SC_EOL_LF;
    st.eolCount[0] = 9;
    EditDetectEOLMode(nullptr, 3, &st);
    CHECK(st.iEOLMode == SC_EOL_LF);
    CHECK(st.eolCount[0] == 9);
    EditDetectEOLMode("", 0, &st);
    CHECK(st.eolCount[0] == 9);

    const char mixed[] = { 'a', '\r', '\n', 'b', '\r', 'c', '\n', '\n' };
    EditDetectEOLMode(mixed, sizeof(mixed), &st);
    CHECK(st.iEOLMode == SC_EOL_LF);
    CHECK(st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_CRLF] == 1);
    CHECK(st.eolCount[SC_EOL_CR] == 1);
    CHECK(st.eolCount[SC_EOL_LF] == 2);
    st.iEOLMode = SC_EOL_LF;
    EditDetectEOLMode("\r\n\r", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_CRLF);
    CHECK(st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_CRLF] == 1);
    CHECK(st.eolCount[SC_EOL_CR] == 1);
    CHECK(st.eolCount[SC_EOL_LF] == 0);
    st.iEOLMode = SC_EOL_CR;
    EditDetectEOLMode("\r\n\r", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_CR);
    EditDetectEOLMode("\n", 1, &st);
    CHECK(st.iEOLMode == SC_EOL_LF);
    CHECK_FALSE(st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_LF] == 1);
    EditDetectEOLMode("abc", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_LF);
    CHECK_FALSE(st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_LF] == 0);
}

TEST_CASE("Numbers are incremented and decremented in their radix and width", "[edit][text]")
{
    char out[128];
    CHECK(_ModifyDec("009", true, out, sizeof(out)));
    CHECK(std::string(out) == "010");
    CHECK(_ModifyDec("0", false, out, sizeof(out)));
    CHECK(std::string(out) == "0");
    CHECK(_ModifyDec("4294967295", true, out, sizeof(out)));
    CHECK(std::string(out) == "4294967295");
    CHECK_FALSE(_ModifyDec("4294967296", true, out, sizeof(out)));
    CHECK_FALSE(_ModifyDec("12x", true, out, sizeof(out)));
    CHECK(_ModifyHex("0X00fF", true, out, sizeof(out)));
    CHECK(std::string(out) == "0X0100");
    CHECK(_ModifyHex("0x00A", true, out, sizeof(out)));
    CHECK(std::string(out) == "0x00B");
    CHECK_FALSE(_ModifyHex("0x", true, out, sizeof(out)));
    CHECK_FALSE(_ModifyHex("0x100000000", true, out, sizeof(out)));
    CHECK(_ModifyBin("0B0011", true, out, sizeof(out)));
    CHECK(std::string(out) == "0B0100");
    CHECK(_ModifyBin("0b11", true, out, sizeof(out)));
    CHECK(std::string(out) == "0b100");
    CHECK_FALSE(_ModifyBin("0b2", true, out, sizeof(out)));
    CHECK_FALSE(_ModifyBin("0b11", true, out, 5));
}

TEST_CASE("EditReplaceSelection replaces in one undo step and selects the text when asked", "[edit][selection]")
{
    ResetEditFakes();
    document.text = "0123456789";
    document.anchor = document.caret = 7;
    EditReplaceSelection("abc", false);
    CHECK(document.events == "BISRE");
    CHECK(document.text == "0123456abc789");

    document.events.clear();
    document.anchor = document.caret = 7;
    EditReplaceSelection("abc", true);
    CHECK(document.events == "BISRPTE");
    CHECK(document.anchor == 7);
    CHECK(document.caret == 10);

    document.events.clear();
    document.text = "0123456xy9";
    document.anchor = 7;
    document.caret = 9;
    EditReplaceSelection("abc", false);
    CHECK(document.events == "BISRPTE");
    CHECK(document.text == "0123456abc9");
    CHECK(document.anchor == 7);
    CHECK(document.caret == 10);
    CHECK(OpenUndoTransactions() == 0);
}

TEST_CASE("The logical line comparison orders numbers by value and handles missing lines", "[edit][sort]")
{
    ResetEditFakes();
    // a line at the start of a 64 KiB page: the comparison reads nothing before it
    auto* const aligned = static_cast<WCHAR*>(VirtualAlloc(nullptr, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    REQUIRE(aligned);
    CHECK((reinterpret_cast<uintptr_t>(aligned) & 0xFFFFu) == 0);
    wcscpy_s(aligned, 32, L"item2");
    WCHAR item10[] = L"item10";
    WCHAR empty[] = L"";
    WCHAR key10[] = L"key10";
    WCHAR key2[] = L"key2";
    CHECK(LogicalCompare(aligned, aligned, item10, item10, false) < 0);
    CHECK(LogicalCompare(aligned, aligned, item10, item10, true) > 0);
    CHECK(LogicalCompare(nullptr, nullptr, aligned, aligned, false) < 0);
    CHECK(LogicalCompare(aligned, aligned, nullptr, nullptr, false) > 0);
    CHECK(LogicalCompare(nullptr, nullptr, aligned, aligned, true) > 0);
    CHECK(LogicalCompare(nullptr, nullptr, nullptr, nullptr, false) == 0);
    CHECK(LogicalCompare(empty, empty, aligned, aligned, false) < 0);
    CHECK(LogicalCompare(aligned, empty, item10, empty, false) < 0);
    CHECK(LogicalCompare(aligned, empty, item10, empty, true) > 0);
    CHECK(LogicalCompare(aligned, key10, item10, key2, false) > 0);
    CHECK(LogicalCompare(aligned, aligned, aligned, aligned, false) == 0);
    CHECK(VirtualFree(aligned, 0, MEM_RELEASE));
}

// std::stable_sort needs a strict weak ordering; to stay in bounds it relies only on a deterministic, asymmetric comparator.
TEST_CASE("The logical collation is antisymmetric, and transitive for ASCII", "[edit][sort]")
{
    ResetEditFakes();
    static const wchar_t* const corpus[] = {
        L"", L"a", L"A", L"a1", L"a01", L"a001", L"a1b", L"a01b", L"a1b1", L"a1b01", L"a10", L"a2", L"1", L"01", L"10", L"2",
        L"-1", L"1.5", L"1.10", L"x 1", L"x1", L"12345678901234567890", L"12345678901234567891", L"item2", L"Item2", L"item02",
        L"ss", L"\x0662", L"\x00B2", L"\x2082", L"\xFF12", L"\x00DF", L"a\x00ADb"
    };
    int const count = static_cast<int>(std::size(corpus));
    int const asciiCount = count - 6;
    int asymmetric = 0;
    int intransitive = 0;
    for (int i = 0; i < count; ++i) {
        CHECK(LogicalCmp(corpus[i], corpus[i]) == 0);
        for (int j = 0; j < count; ++j) {
            asymmetric += Sign(LogicalCmp(corpus[i], corpus[j])) != -Sign(LogicalCmp(corpus[j], corpus[i]));
        }
    }
    for (int i = 0; i < asciiCount; ++i) {
        for (int j = 0; j < asciiCount; ++j) {
            int const ij = LogicalCmp(corpus[i], corpus[j]);
            for (int k = 0; k < asciiCount; ++k) {
                int const jk = LogicalCmp(corpus[j], corpus[k]);
                int const ik = LogicalCmp(corpus[i], corpus[k]);
                intransitive += (ij < 0 && jk < 0 && ik >= 0) || (ij == 0 && jk == 0 && ik != 0);
            }
        }
    }
    CHECK(asymmetric == 0);
    CHECK(intransitive == 0);
    // non-ASCII digits are not transitive ("10" < superscript 2 < Arabic-Indic 2 < "10"): the order is unspecified, not unsafe
    WCHAR ten[] = L"10", superscript[] = L"\x00B2", arabic[] = L"\x0662";
    wchar_t* cycle[] = { ten, superscript, arabic };
    CHECK(LogicalCmp(ten, superscript) < 0);
    CHECK(LogicalCmp(superscript, arabic) < 0);
    CHECK(LogicalCmp(arabic, ten) < 0);
    SortLines(cycle, nullptr, 3, SORT_MODE_LOGICAL, false);
    CHECK(cycle[0] != cycle[1]);
    CHECK(cycle[1] != cycle[2]);
    CHECK(cycle[0] != cycle[2]);
}

TEST_CASE("Sorting is stable in every mode and direction", "[edit][sort]")
{
    ResetEditFakes();
    WCHAR one[] = L"one";
    wchar_t* single[] = { one };
    for (int mode = SORT_MODE_STD; mode <= SORT_MODE_SHUFFLE; ++mode) {
        CAPTURE(mode);
        CHECK(SortsTo(single, nullptr, 0, mode, false, single));
        CHECK(SortsTo(single, nullptr, 1, mode, false, single));
    }

    // identical lines tie in every mode and keep document order in both directions
    WCHAR x1[] = L"x", y[] = L"y", x2[] = L"x";
    wchar_t* dups[] = { x1, y, x2 };
    wchar_t* const dupsAsc[] = { x1, x2, y };
    wchar_t* const dupsDesc[] = { y, x1, x2 };
    for (int mode = SORT_MODE_STD; mode <= SORT_MODE_LEXICOGRAPH; ++mode) {
        CAPTURE(mode);
        CHECK(SortsTo(dups, nullptr, 3, mode, false, dupsAsc));
        CHECK(SortsTo(dups, nullptr, 3, mode, true, dupsDesc));
    }

    // case variants tie without case; duplicate removal needs them adjacent
    WCHAR b[] = L"b", abcUpper[] = L"ABC", a[] = L"a", abc[] = L"abc";
    wchar_t* cases[] = { b, abcUpper, a, abc };
    wchar_t* const nocaseAsc[] = { a, abcUpper, abc, b };
    wchar_t* const nocaseDesc[] = { b, abcUpper, abc, a };
    wchar_t* const linguisticAsc[] = { a, abc, abcUpper, b };
    wchar_t* const ordinalAsc[] = { abcUpper, a, abc, b };
    CHECK(SortsTo(cases, nullptr, 4, SORT_MODE_NOCASE, false, nocaseAsc));
    CHECK(SortsTo(cases, nullptr, 4, SORT_MODE_NOCASE, true, nocaseDesc));
    CHECK(SortsTo(cases, nullptr, 4, SORT_MODE_STD, false, linguisticAsc));
    CHECK(SortsTo(cases, nullptr, 4, SORT_MODE_LEXICOGRAPH, false, ordinalAsc));

    // logical numbering; missing and empty lines tie and sort first; case variants fall back to collation
    WCHAR item10[] = L"item10", item2[] = L"item2", item2Upper[] = L"Item2", item1[] = L"item1", empty[] = L"";
    wchar_t* items[] = { item10, item2, nullptr, item2Upper, item1, empty };
    wchar_t* const itemsAsc[] = { nullptr, empty, item1, item2, item2Upper, item10 };
    wchar_t* const itemsDesc[] = { item10, item2Upper, item2, item1, nullptr, empty };
    CHECK(SortsTo(items, nullptr, 6, SORT_MODE_LOGICAL, false, itemsAsc));
    CHECK(SortsTo(items, nullptr, 6, SORT_MODE_LOGICAL, true, itemsDesc));

    // column sorting compares from the column, then breaks ties on the full line
    WCHAR b2[] = L"b 2", a1[] = L"a 1", c1[] = L"c 1";
    wchar_t* columns[] = { b2, a1, c1 };
    int const keyOffsets[] = { 2, 2, 2 };
    wchar_t* const columnsAsc[] = { a1, c1, b2 };
    wchar_t* const columnsDesc[] = { b2, c1, a1 };
    CHECK(SortsTo(columns, keyOffsets, 3, SORT_MODE_STD, false, columnsAsc));
    CHECK(SortsTo(columns, keyOffsets, 3, SORT_MODE_STD, true, columnsDesc));
}

TEST_CASE("A shuffle yields every order, the unchanged one included", "[edit][sort]")
{
    WCHAR first[] = L"first", second[] = L"second", third[] = L"third";
    wchar_t* const input[] = { first, second, third };
    bool seen[27] = {};
    for (int run = 0; run < 600; ++run) {
        wchar_t* lines[] = { first, second, third };
        SortLines(lines, nullptr, 3, SORT_MODE_SHUFFLE, false);
        int code = 0;
        for (int i = 0; i < 3; ++i) {
            int index = 0;
            while (index < 3 && lines[i] != input[index]) ++index;
            REQUIRE(index < 3);
            code = code * 3 + index;
        }
        seen[code] = true;
    }
    int permutations = 0;
    for (bool s : seen) permutations += s;
    // Sattolo's algorithm never produces the unchanged order
    CHECK(permutations == 6);
    CHECK(seen[0 * 9 + 1 * 3 + 2]);
}

TEST_CASE("Sorted lines are joined with duplicates, blanks and invalid UTF-8 handled", "[edit][sort]")
{
    SECTION("An invalid UTF-8 byte reads as U+FFFD for sorting and is written back unchanged")
    {
        const char* const lines[] = { "\xff\xfe\x80\xc3", nullptr, "a\xff", nullptr };
        CHECK(JoinSortedLines(lines, 4, JOIN_KEEP) == "\xff\xfe\x80\xc3\r\na\xff\r\n\r\n");
        CHECK(JoinSortedLines(lines, 4, JOIN_REMZEROLEN) == "\xff\xfe\x80\xc3\r\na\xff");
    }

    // Remove duplicates drops every copy, unique-only keeps only the duplicated lines, merge keeps one copy;
    // zero-length lines follow at the end, merged to one by remove duplicates and merge.
    SECTION("Duplicates are removed, kept or merged")
    {
        const char* const lines[] = { "a", "a", "b", nullptr, nullptr };
        CHECK(JoinSortedLines(lines, 5, JOIN_KEEP) == "a\r\na\r\nb\r\n\r\n");
        CHECK(JoinSortedLines(lines, 5, JOIN_REMZEROLEN) == "a\r\na\r\nb");
        CHECK(JoinSortedLines(lines, 5, JOIN_REMDUP) == "b\r\n\r\n");
        CHECK(JoinSortedLines(lines, 5, JOIN_UNIQUNIQ) == "a\r\na\r\n\r\n");
        CHECK(JoinSortedLines(lines, 5, JOIN_UNITEDUP) == "a\r\nb\r\n");
    }

    SECTION("A shuffle keeps empty lines in place, the last one too")
    {
        const char* const lines[] = { "a", "", "b", "" };
        CHECK(JoinSortedLines(lines, 4, JOIN_SHUFFLE) == "a\r\n\r\nb\r\n");
    }

    // "Remove blank lines" drops lines of only white-space; a line with any other character is kept as written
    SECTION("A blank line is white-space only")
    {
        CHECK(_IsBlankSortLine(""));
        CHECK(_IsBlankSortLine("   \t\v \r\n"));
        CHECK_FALSE(_IsBlankSortLine("  a"));
        CHECK_FALSE(_IsBlankSortLine("\tindented"));
        CHECK_FALSE(_IsBlankSortLine("trailing  "));
        CHECK_FALSE(_IsBlankSortLine("  \xE3\x80\x80  "));
    }
}

TEST_CASE("Auto-complete words are kept in byte order without exact repeats", "[edit][text]")
{
    // byte order: case variants stay, exact repeats are dropped
    CHECK(AutoCWords({ "apple", "Apple", "apple", "Apple" }, { "Apple", "apple" }));
    CHECK(AutoCWords({ "beta", "Alpha", "alpha", "gamma", "Beta", "beta", "alpha" }, { "Alpha", "Beta", "alpha", "beta", "gamma" }));
    // punctuation and UTF-8 words are told apart by their bytes
    CHECK(AutoCWords({ "ab", "a_b", "a-b", "z\xC3\xA4hler", "zahl", "a_b", "z\xC3\xA4hler" }, { "a-b", "a_b", "ab", "zahl", "z\xC3\xA4hler" }));

    std::vector<std::string> words;
    CHECK(_InsertAutoCWord(words, "word", 4));
    CHECK_FALSE(_InsertAutoCWord(words, "word", 4));
    CHECK_FALSE(_InsertAutoCWord(words, "", 0));
    CHECK(words.size() == 1);
    // the length bounds the word, and an embedded NUL ends it
    CHECK(_InsertAutoCWord(words, "wordy", 3));
    CHECK(words[0] == "wor");
    CHECK_FALSE(_InsertAutoCWord(words, "wor\0d", 5));
    std::string const longWord(300, 'x');
    CHECK(_InsertAutoCWord(words, longWord.c_str(), longWord.size()));
    CHECK(words.back().size() == 239);
}

TEST_CASE("C characters are escaped and unescaped in one undo step, never in a multiple selection", "[edit][selection]")
{
    ResetEditFakes();
    document.text = "say \"it's\\\"";
    document.anchor = 0;
    document.caret = static_cast<DocPos>(document.text.size());
    LPCWSTR const plain[] = { L"\\", L"\"", L"\'" };
    LPCWSTR const escaped[] = { L"\\\\", L"\\\"", L"\\\'" };

    EditEscapeCChars(nullptr);
    CHECK(document.events == "IBE");
    REQUIRE(replaceAllCalls.size() == 3);
    for (size_t i = 0; i < 3; ++i) {
        CAPTURE(i);
        CHECK(replaceAllCalls[i].inSelection);
        CHECK(replaceAllCalls[i].find == plain[i]);
        CHECK(replaceAllCalls[i].replace == escaped[i]);
        CHECK_FALSE(replaceAllCalls[i].showInfo);
    }

    document.events.clear();
    replaceAllCalls.clear();
    EditUnescapeCChars(nullptr);
    CHECK(document.events == "IBE");
    REQUIRE(replaceAllCalls.size() == 3);
    for (size_t i = 0; i < 3; ++i) {
        CAPTURE(i);
        CHECK(replaceAllCalls[i].find == escaped[i]);
        CHECK(replaceAllCalls[i].replace == plain[i]);
    }

    // a multiple selection only beeps; an empty one does nothing
    document.events.clear();
    replaceAllCalls.clear();
    document.selections = 2;
    Settings.MuteMessageBeep = true;
    EditEscapeCChars(nullptr);
    Settings.MuteMessageBeep = false;
    CHECK(document.events == "I");
    document.events.clear();
    document.anchor = document.caret;
    EditUnescapeCChars(nullptr);
    CHECK(document.events == "I");
    CHECK(replaceAllCalls.empty());
}

TEST_CASE("EditUpdateTimestamps replaces the timestamps in the selection, or else everywhere", "[edit][selection]")
{
    ResetEditFakes();
    Globals.hwndEdit = reinterpret_cast<HWND>(1);
    StringCchCopyW(Settings2.TimeStampRegEx, COUNTOF(Settings2.TimeStampRegEx), L"timestamp-regular-expression");
    // without a format specifier the format is the replacement
    StringCchCopyW(Settings2.TimeStampFormat, COUNTOF(Settings2.TimeStampFormat), L"timestamp-replacement-value");
    document.text = "text";
    document.anchor = 0;
    document.caret = 4;
    EditUpdateTimestamps();
    document.anchor = document.caret;
    EditUpdateTimestamps();
    REQUIRE(replaceAllCalls.size() == 2);
    CHECK(replaceAllCalls[0].inSelection);
    CHECK_FALSE(replaceAllCalls[1].inSelection);
    for (const ReplaceAllCall& call : replaceAllCalls) {
        CHECK(call.hwnd == Globals.hwndEdit);
        CHECK(call.flags == (SCFIND_REGEXP | SCFIND_POSIX));
        CHECK(call.find == L"timestamp-regular-expression");
        CHECK(call.replace == L"timestamp-replacement-value");
        CHECK(call.showInfo);
    }
    Globals.hwndEdit = nullptr;
    Settings2.TimeStampRegEx[0] = L'\0';
    Settings2.TimeStampFormat[0] = L'\0';
}

// A list longer than the 512 characters of an MRU buffer keeps every line number whole.
TEST_CASE("EditGetBookmarkList lists the bookmarked line numbers", "[edit][text]")
{
    ResetEditFakes();
    CHECK(EditGetBookmarkList(nullptr).empty());
    CHECK(document.bookmarkMask == BOOKMARK_BITMASK());
    document.bookmarks = { 7 };
    CHECK(EditGetBookmarkList(nullptr) == L"7");
    document.bookmarks.clear();
    std::wstring expected;
    for (DocLn line = 1000000; line < 1000100; ++line) {
        document.bookmarks.push_back(line);
        expected += (expected.empty() ? L"" : L";") + std::to_wstring(line);
    }
    std::wstring const list = EditGetBookmarkList(nullptr);
    CHECK(list.size() > 512);
    CHECK(list == expected);
}

TEST_CASE("An atomic save's temporary file is created in the target's directory", "[edit][save]")
{
    WCHAR temp[MAX_PATH];
    REQUIRE(GetTempPathW(ARRAYSIZE(temp), temp) > 0);
    WCHAR unique[MAX_PATH];
    REQUIRE(GetTempFileNameW(temp, L"np3", 0, unique) != 0);
    REQUIRE(DeleteFileW(unique));
    std::wstring const directory = std::wstring(unique) + L" with a long directory name";
    REQUIRE(CreateDirectoryW(directory.c_str(), nullptr));

    WCHAR tempFile[MAX_PATH] = {};
    std::wstring const target = directory + L"\\target file.txt";
    CHECK(_PrepareAtomicSaveTemporaryFile(target.c_str(), tempFile));
    std::wstring const created(tempFile);
    CHECK(created.rfind(directory + L"\\NP3", 0) == 0);
    CHECK(GetFileAttributesW(tempFile) != INVALID_FILE_ATTRIBUTES);
    DeleteFileW(tempFile);

    CHECK_FALSE(_PrepareAtomicSaveTemporaryFile((directory + L"\\missing\\target.txt").c_str(), tempFile));
    CHECK_FALSE(_PrepareAtomicSaveTemporaryFile(L"", tempFile));
    CHECK(RemoveDirectoryW(directory.c_str()));
}
