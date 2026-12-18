#include "TestEditSupport.h"
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { printf("Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static char events[32];
static size_t eventCount;
static bool selectionEmpty;
static bool multiSelection;
static int warnings;
static int replacements;
static bool escaping;
static int timestampCalls;
static bool timestampSelection;
static DocPos selectedStart, selectedEnd;
static void Event(char c) { events[eventCount++] = c; events[eventCount] = '\0'; }
LONG BeginUndoActionSelection(void) { Event('B'); return 42; }
void EndUndoActionSelection(LONG token) { if (token != 42) abort(); Event('E'); }
bool TestSelectionEmpty(void) { Event('I'); return selectionEmpty; }
DocPos TestSelectionStart(void) { Event('S'); return 7; }
void TestReplaceSel(const char* text) { if (strcmp(text, "abc") != 0) abort(); Event('R'); }
DocPos TestCurrentPos(void) { Event('P'); return 10; }
void TestSetSel(DocPos start, DocPos end) { selectedStart = start; selectedEnd = end; Event('T'); }
bool Sci_IsMultiOrRectangleSelection(void) { return multiSelection; }
LONG InfoBoxLng(UINT type, LPCWSTR setting, UINT id, ...)
{ (void)type; (void)setting; (void)id; ++warnings; return 0; }
void SelectionModeBeep(void) { ++warnings; }
bool TestTimestampReplacement(HWND hwnd, LPCWSTR find, LPCWSTR replacement, UINT flags, bool selection, bool showInfo)
{
    if (hwnd != (HWND)1 || wcscmp(find, L"timestamp-regular-expression") ||
        wcscmp(replacement, L"timestamp-replacement-value") ||
        flags != (SCFIND_REGEXP | SCFIND_POSIX) || selection != timestampSelection || !showInfo) abort();
    ++timestampCalls;
    return true;
}
bool TestCReplacement(LPCWSTR find, LPCWSTR replacement)
{
    const WCHAR* plain[] = { L"\\", L"\"", L"\'" };
    const WCHAR* escaped[] = { L"\\\\", L"\\\"", L"\\\'" };
    if (replacements >= 3 || wcscmp(find, escaping ? plain[replacements] : escaped[replacements]) ||
        wcscmp(replacement, escaping ? escaped[replacements] : plain[replacements])) abort();
    ++replacements;
    Event('R');
    return true;
}

static int TestEOL(void)
{
    EditFileIOStatus st = { 0 };
    st.iEOLMode = SC_EOL_LF;
    st.eolCount[0] = 9;
    EditDetectEOLMode(NULL, 3, &st);
    CHECK(st.iEOLMode == SC_EOL_LF && st.eolCount[0] == 9);
    EditDetectEOLMode("", 0, &st);
    CHECK(st.eolCount[0] == 9);

    const char mixed[] = { 'a', '\r', '\n', 'b', '\r', 'c', '\n', '\n' };
    EditDetectEOLMode(mixed, sizeof(mixed), &st);
    CHECK(st.iEOLMode == SC_EOL_LF && st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_CRLF] == 1 && st.eolCount[SC_EOL_CR] == 1 && st.eolCount[SC_EOL_LF] == 2);
    st.iEOLMode = SC_EOL_LF;
    EditDetectEOLMode("\r\n\r", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_CRLF && st.bInconsistentEOLs);
    CHECK(st.eolCount[SC_EOL_CRLF] == 1 && st.eolCount[SC_EOL_CR] == 1 && st.eolCount[SC_EOL_LF] == 0);
    st.iEOLMode = SC_EOL_CR;
    EditDetectEOLMode("\r\n\r", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_CR);
    EditDetectEOLMode("\n", 1, &st);
    CHECK(st.iEOLMode == SC_EOL_LF && !st.bInconsistentEOLs && st.eolCount[SC_EOL_LF] == 1);
    EditDetectEOLMode("abc", 3, &st);
    CHECK(st.iEOLMode == SC_EOL_LF && !st.bInconsistentEOLs && st.eolCount[SC_EOL_LF] == 0);
    return 0;
}

static int TestNumbers(void)
{
    char out[128];
    CHECK(TestModifyDec("009", true, out, sizeof(out)) && strcmp(out, "010") == 0);
    CHECK(TestModifyDec("0", false, out, sizeof(out)) && strcmp(out, "0") == 0);
    CHECK(TestModifyDec("4294967295", true, out, sizeof(out)) && strcmp(out, "4294967295") == 0);
    CHECK(!TestModifyDec("4294967296", true, out, sizeof(out)));
    CHECK(!TestModifyDec("12x", true, out, sizeof(out)));
    CHECK(TestModifyHex("0X00fF", true, out, sizeof(out)) && strcmp(out, "0X0100") == 0);
    CHECK(TestModifyHex("0x00A", true, out, sizeof(out)) && strcmp(out, "0x00B") == 0);
    CHECK(!TestModifyHex("0x", true, out, sizeof(out)));
    CHECK(!TestModifyHex("0x100000000", true, out, sizeof(out)));
    CHECK(TestModifyBin("0B0011", true, out, sizeof(out)) && strcmp(out, "0B0100") == 0);
    CHECK(TestModifyBin("0b11", true, out, sizeof(out)) && strcmp(out, "0b100") == 0);
    CHECK(!TestModifyBin("0b2", true, out, sizeof(out)));
    CHECK(!TestModifyBin("0b11", true, out, 5));
    return 0;
}

static int TestSelection(void)
{
    selectionEmpty = true;
    EditReplaceSelection("abc", false);
    CHECK(strcmp(events, "BISRE") == 0);
    eventCount = 0;
    EditReplaceSelection("abc", true);
    CHECK(strcmp(events, "BISRPTE") == 0 && selectedStart == 7 && selectedEnd == 10);
    eventCount = 0;
    selectionEmpty = false;
    EditReplaceSelection("abc", false);
    CHECK(strcmp(events, "BISRPTE") == 0 && selectedStart == 7 && selectedEnd == 10);
    return 0;
}

static int TestLogicalSort(void)
{
    WCHAR* aligned = (WCHAR*)VirtualAlloc(NULL, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(aligned != NULL && ((uintptr_t)aligned & 0xFFFFu) == 0);
    wcscpy_s(aligned, 32, L"item2");
    WCHAR item10[] = L"item10";
    CHECK(TestLogicalCompare(aligned, aligned, item10, item10, false) < 0);
    CHECK(TestLogicalCompare(aligned, aligned, item10, item10, true) > 0);
    CHECK(TestLogicalCompare(NULL, NULL, aligned, aligned, false) < 0);
    CHECK(TestLogicalCompare(aligned, aligned, NULL, NULL, false) > 0);
    CHECK(TestLogicalCompare(NULL, NULL, aligned, aligned, true) > 0);
    CHECK(TestLogicalCompare(NULL, NULL, NULL, NULL, false) == 0);
    CHECK(TestLogicalCompare((wchar_t*)L"", (wchar_t*)L"", aligned, aligned, false) < 0);
    CHECK(TestLogicalCompare(aligned, (wchar_t*)L"", item10, (wchar_t*)L"", false) < 0);
    CHECK(TestLogicalCompare(aligned, (wchar_t*)L"", item10, (wchar_t*)L"", true) > 0);
    CHECK(TestLogicalCompare(aligned, (wchar_t*)L"key10", item10, (wchar_t*)L"key2", false) > 0);
    CHECK(TestLogicalCompare(aligned, aligned, aligned, aligned, false) == 0);
    CHECK(VirtualFree(aligned, 0, MEM_RELEASE));
    return 0;
}

static int Sign(int value) { return (value > 0) - (value < 0); }
static int LogicalCmp(const wchar_t* a, const wchar_t* b) { return StrCompareLinguistic(a, b, SORT_DIGITSASNUMBERS | NORM_IGNORECASE); }

// std::stable_sort needs a strict weak ordering; to stay in bounds it relies only on a deterministic, asymmetric comparator
static int TestLogicalOrdering(void)
{
    static const wchar_t* const corpus[] = {
        L"", L"a", L"A", L"a1", L"a01", L"a001", L"a1b", L"a01b", L"a1b1", L"a1b01", L"a10", L"a2", L"1", L"01", L"10", L"2",
        L"-1", L"1.5", L"1.10", L"x 1", L"x1", L"12345678901234567890", L"12345678901234567891", L"item2", L"Item2", L"item02",
        L"ss", L"\x0662", L"\x00B2", L"\x2082", L"\xFF12", L"\x00DF", L"a\x00ADb"
    };
    int const count = (int)COUNTOF(corpus);
    int const asciiCount = count - 6;
    for (int i = 0; i < count; ++i) {
        CHECK(LogicalCmp(corpus[i], corpus[i]) == 0);
        for (int j = 0; j < count; ++j) {
            CHECK(Sign(LogicalCmp(corpus[i], corpus[j])) == -Sign(LogicalCmp(corpus[j], corpus[i])));
        }
    }
    for (int i = 0; i < asciiCount; ++i) {
        for (int j = 0; j < asciiCount; ++j) {
            int const ij = LogicalCmp(corpus[i], corpus[j]);
            for (int k = 0; k < asciiCount; ++k) {
                int const jk = LogicalCmp(corpus[j], corpus[k]);
                int const ik = LogicalCmp(corpus[i], corpus[k]);
                CHECK(!(ij < 0 && jk < 0) || ik < 0);
                CHECK(!(ij == 0 && jk == 0) || ik == 0);
            }
        }
    }
    // non-ASCII digits are not transitive ("10" < superscript 2 < Arabic-Indic 2 < "10"): the order is unspecified, not unsafe
    WCHAR ten[] = L"10", superscript[] = L"\x00B2", arabic[] = L"\x0662";
    wchar_t* cycle[] = { ten, superscript, arabic };
    CHECK(LogicalCmp(ten, superscript) < 0 && LogicalCmp(superscript, arabic) < 0 && LogicalCmp(arabic, ten) < 0);
    TestSortLines(cycle, NULL, 3, TEST_SORT_LOGICAL, false);
    CHECK(cycle[0] != cycle[1] && cycle[1] != cycle[2] && cycle[0] != cycle[2]);
    return 0;
}

static bool SortsTo(wchar_t* const* input, const int* keyOffsets, int count, int mode, bool descending, wchar_t* const* expected)
{
    wchar_t* lines[16] = {};
    memcpy(lines, input, count * sizeof(*lines));
    TestSortLines(lines, keyOffsets, count, mode, descending);
    return memcmp(lines, expected, count * sizeof(*lines)) == 0;
}

static int TestSortLineOrder(void)
{
    WCHAR one[] = L"one";
    wchar_t* single[] = { one };
    for (int mode = TEST_SORT_STD; mode <= TEST_SORT_SHUFFLE; ++mode) {
        CHECK(SortsTo(single, NULL, 0, mode, false, single));
        CHECK(SortsTo(single, NULL, 1, mode, false, single));
    }

    // identical lines tie in every mode and keep document order in both directions
    WCHAR x1[] = L"x", y[] = L"y", x2[] = L"x";
    wchar_t* dups[] = { x1, y, x2 };
    wchar_t* const dupsAsc[] = { x1, x2, y };
    wchar_t* const dupsDesc[] = { y, x1, x2 };
    for (int mode = TEST_SORT_STD; mode <= TEST_SORT_LEXICOGRAPH; ++mode) {
        CHECK(SortsTo(dups, NULL, 3, mode, false, dupsAsc));
        CHECK(SortsTo(dups, NULL, 3, mode, true, dupsDesc));
    }

    // case variants tie without case; duplicate removal needs them adjacent
    WCHAR b[] = L"b", abcUpper[] = L"ABC", a[] = L"a", abc[] = L"abc";
    wchar_t* cases[] = { b, abcUpper, a, abc };
    wchar_t* const nocaseAsc[] = { a, abcUpper, abc, b };
    wchar_t* const nocaseDesc[] = { b, abcUpper, abc, a };
    wchar_t* const linguisticAsc[] = { a, abc, abcUpper, b };
    wchar_t* const ordinalAsc[] = { abcUpper, a, abc, b };
    CHECK(SortsTo(cases, NULL, 4, TEST_SORT_NOCASE, false, nocaseAsc));
    CHECK(SortsTo(cases, NULL, 4, TEST_SORT_NOCASE, true, nocaseDesc));
    CHECK(SortsTo(cases, NULL, 4, TEST_SORT_STD, false, linguisticAsc));
    CHECK(SortsTo(cases, NULL, 4, TEST_SORT_LEXICOGRAPH, false, ordinalAsc));

    // logical numbering; missing and empty lines tie and sort first; case variants fall back to collation
    WCHAR item10[] = L"item10", item2[] = L"item2", item2Upper[] = L"Item2", item1[] = L"item1", empty[] = L"";
    wchar_t* items[] = { item10, item2, NULL, item2Upper, item1, empty };
    wchar_t* const itemsAsc[] = { NULL, empty, item1, item2, item2Upper, item10 };
    wchar_t* const itemsDesc[] = { item10, item2Upper, item2, item1, NULL, empty };
    CHECK(SortsTo(items, NULL, 6, TEST_SORT_LOGICAL, false, itemsAsc));
    CHECK(SortsTo(items, NULL, 6, TEST_SORT_LOGICAL, true, itemsDesc));

    // column sorting compares from the column, then breaks ties on the full line
    WCHAR b2[] = L"b 2", a1[] = L"a 1", c1[] = L"c 1";
    wchar_t* columns[] = { b2, a1, c1 };
    int const keyOffsets[] = { 2, 2, 2 };
    wchar_t* const columnsAsc[] = { a1, c1, b2 };
    wchar_t* const columnsDesc[] = { b2, c1, a1 };
    CHECK(SortsTo(columns, keyOffsets, 3, TEST_SORT_STD, false, columnsAsc));
    CHECK(SortsTo(columns, keyOffsets, 3, TEST_SORT_STD, true, columnsDesc));
    return 0;
}

static bool AutoCWords(const std::vector<const char*>& input, const std::vector<std::string>& expected)
{
    std::vector<std::string> words;
    for (const char* word : input) {
        TestInsertAutoCWord(words, word, strlen(word));
    }
    return words == expected;
}

static int TestAutoCompleteWords(void)
{
    // byte order: case variants stay, exact repeats are dropped
    CHECK(AutoCWords({ "apple", "Apple", "apple", "Apple" }, { "Apple", "apple" }));
    CHECK(AutoCWords({ "beta", "Alpha", "alpha", "gamma", "Beta", "beta", "alpha" }, { "Alpha", "Beta", "alpha", "beta", "gamma" }));
    // punctuation and UTF-8 words are told apart by their bytes
    CHECK(AutoCWords({ "ab", "a_b", "a-b", "z\xC3\xA4hler", "zahl", "a_b", "z\xC3\xA4hler" }, { "a-b", "a_b", "ab", "zahl", "z\xC3\xA4hler" }));

    std::vector<std::string> words;
    CHECK(TestInsertAutoCWord(words, "word", 4) && !TestInsertAutoCWord(words, "word", 4));
    CHECK(!TestInsertAutoCWord(words, "", 0) && words.size() == 1);
    // the length bounds the word, and an embedded NUL ends it
    CHECK(TestInsertAutoCWord(words, "wordy", 3) && words[0] == "wor");
    CHECK(!TestInsertAutoCWord(words, "wor\0d", 5));
    std::string const longWord(300, 'x');
    CHECK(TestInsertAutoCWord(words, longWord.c_str(), longWord.size()) && words.back().size() == 239);
    return 0;
}

// An invalid UTF-8 byte reads as U+FFFD for sorting and is written back unchanged.
static int TestJoinReplacementChars(void)
{
    const char* const lines[] = { "\xff\xfe\x80\xc3", nullptr, "a\xff", nullptr };
    CHECK(TestJoinSortedLines(lines, 4, TEST_JOIN_KEEP) == "\xff\xfe\x80\xc3\r\na\xff\r\n\r\n");
    CHECK(TestJoinSortedLines(lines, 4, TEST_JOIN_REMZEROLEN) == "\xff\xfe\x80\xc3\r\na\xff");
    return 0;
}

// Remove duplicates drops every copy, unique-only keeps only the duplicated lines, merge keeps one copy;
// zero-length lines follow at the end, merged to one by remove duplicates and merge.
static int TestJoinDuplicates(void)
{
    const char* const lines[] = { "a", "a", "b", nullptr, nullptr };
    CHECK(TestJoinSortedLines(lines, 5, TEST_JOIN_KEEP) == "a\r\na\r\nb\r\n\r\n");
    CHECK(TestJoinSortedLines(lines, 5, TEST_JOIN_REMZEROLEN) == "a\r\na\r\nb");
    CHECK(TestJoinSortedLines(lines, 5, TEST_JOIN_REMDUP) == "b\r\n\r\n");
    CHECK(TestJoinSortedLines(lines, 5, TEST_JOIN_UNIQUNIQ) == "a\r\na\r\n\r\n");
    CHECK(TestJoinSortedLines(lines, 5, TEST_JOIN_UNITEDUP) == "a\r\nb\r\n");
    return 0;
}

// a shuffle keeps empty lines in place, the last one too
static int TestJoinShuffle(void)
{
    const char* const lines[] = { "a", "", "b", "" };
    CHECK(TestJoinSortedLines(lines, 4, TEST_JOIN_SHUFFLE) == "a\r\n\r\nb\r\n");
    return 0;
}

// "Remove blank lines" drops lines of only white-space; a line with any other character is kept as written
static int TestBlankSortLine(void)
{
    CHECK(TestIsBlankSortLine(""));
    CHECK(TestIsBlankSortLine("   \t\v \r\n"));
    CHECK(!TestIsBlankSortLine("  a"));
    CHECK(!TestIsBlankSortLine("\tindented"));
    CHECK(!TestIsBlankSortLine("trailing  "));
    CHECK(!TestIsBlankSortLine("  \xE3\x80\x80  "));
    return 0;
}

static int TestShuffle(void)
{
    WCHAR first[] = L"first", second[] = L"second", third[] = L"third";
    wchar_t* const input[] = { first, second, third };
    bool seen[27] = {};
    for (int run = 0; run < 600; ++run) {
        wchar_t* lines[] = { first, second, third };
        TestSortLines(lines, NULL, 3, TEST_SORT_SHUFFLE, false);
        int code = 0;
        for (int i = 0; i < 3; ++i) {
            int index = 0;
            while (index < 3 && lines[i] != input[index]) ++index;
            CHECK(index < 3);
            code = code * 3 + index;
        }
        seen[code] = true;
    }
    int permutations = 0;
    for (bool s : seen) permutations += s;
    // all six orders occur, including the unchanged one that Sattolo's algorithm never produces
    CHECK(permutations == 6 && seen[0 * 9 + 1 * 3 + 2]);
    return 0;
}

static int TestCChars(void)
{
    eventCount = 0;
    selectionEmpty = false;
    multiSelection = false;
    escaping = true;
    replacements = 0;
    EditEscapeCChars(NULL);
    CHECK(strcmp(events, "IBRRRE") == 0 && replacements == 3);
    eventCount = 0;
    escaping = false;
    replacements = 0;
    EditUnescapeCChars(NULL);
    CHECK(strcmp(events, "IBRRRE") == 0 && replacements == 3);
    eventCount = 0;
    multiSelection = true;
    EditEscapeCChars(NULL);
    CHECK(strcmp(events, "I") == 0 && warnings == 1);
    eventCount = 0;
    selectionEmpty = true;
    EditUnescapeCChars(NULL);
    CHECK(strcmp(events, "I") == 0 && warnings == 1);
    return 0;
}

static int TestTimestamp(void)
{
    TestInitTimestamp();
    selectionEmpty = false;
    timestampSelection = true;
    EditUpdateTimestamps();
    CHECK(timestampCalls == 1);
    selectionEmpty = true;
    timestampSelection = false;
    EditUpdateTimestamps();
    CHECK(timestampCalls == 2);
    return 0;
}

static std::vector<DocLn> bookmarkLines;
DocLn TestMarkerNext(DocLn line, int mask)
{
    if (mask != BOOKMARK_BITMASK()) { return -1; }
    for (DocLn const bookmark : bookmarkLines) {
        if (bookmark >= line) { return bookmark; }
    }
    return -1;
}

// A list longer than the 512 characters of an MRU buffer keeps every line number whole.
static int TestBookmarkList(void)
{
    if (!EditGetBookmarkList(nullptr).empty()) { return 1; }
    bookmarkLines = { 7 };
    if (EditGetBookmarkList(nullptr) != L"7") { return 1; }
    bookmarkLines.clear();
    std::wstring expected;
    for (DocLn line = 1000000; line < 1000100; ++line) {
        bookmarkLines.push_back(line);
        expected += (expected.empty() ? L"" : L";") + std::to_wstring(line);
    }
    std::wstring const list = EditGetBookmarkList(nullptr);
    bookmarkLines.clear();
    if (list.size() <= 512 || list != expected) { fputs("bookmark list\n", stderr); return 1; }
    return 0;
}

int main(void)
{
    if (TestBookmarkList() || TestEOL() || TestNumbers() || TestSelection() || TestLogicalSort() || TestLogicalOrdering() || TestSortLineOrder() || TestJoinReplacementChars() || TestJoinDuplicates() || TestJoinShuffle() || TestBlankSortLine() || TestShuffle() || TestAutoCompleteWords() || TestCChars() || TestTimestamp()) return 1;
    puts("Edit helper checks passed");
    return 0;
}
