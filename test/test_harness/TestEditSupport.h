#pragma once
#include "TypeDefs.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <shlwapi.h>
#include <wchar.h>
#include <algorithm>
#include <string>
#include <vector>

#define COUNTOF(ar) ARRAYSIZE(ar)
static __forceinline bool StrIsEmptyW(LPCWSTR s) { return !s || *s == L'\0'; }
#define StrIsNotEmpty(s) (!StrIsEmptyW(s))
// src\Helpers.h's comparison with a fixed locale in place of the selected Notepad3 language
static __forceinline int StrCompareLinguistic(const wchar_t* a, const wchar_t* b, DWORD flags) {
    if (!a || !b) {
        return a ? 1 : (b ? -1 : 0);
    }
    int const result = CompareStringEx(L"en-US", flags, a, -1, b, -1, nullptr, nullptr, 0);
    return (result != 0) ? (result - CSTR_EQUAL) : wcscmp(a, b);
}
static __forceinline int wcscmp_s(const wchar_t* a, const wchar_t* b) {
    return (a && b) ? wcscmp(a, b) : (a ? 1 : (b ? -1 : 0));
}

LONG BeginUndoActionSelection(void);
void EndUndoActionSelection(LONG token);
bool TestSelectionEmpty(void);
DocPos TestSelectionStart(void);
void TestReplaceSel(const char* text);
DocPos TestCurrentPos(void);
void TestSetSel(DocPos start, DocPos end);
void EditReplaceSelection(const char* text, bool force);
void EditDetectEOLMode(LPCSTR data, size_t length, EditFileIOStatus* status);
bool TestModifyDec(const char* text, bool increase, char* out, size_t size);
bool TestModifyHex(const char* text, bool increase, char* out, size_t size);
bool TestModifyBin(const char* text, bool increase, char* out, size_t size);
int TestLogicalCompare(wchar_t* line1, wchar_t* key1, wchar_t* line2, wchar_t* key2, bool reverse);
enum TestSortMode { TEST_SORT_STD, TEST_SORT_NOCASE, TEST_SORT_LOGICAL, TEST_SORT_LEXICOGRAPH, TEST_SORT_SHUFFLE };
// keyOffsets (or NULL) gives each line's sort-column start; sorts lines in place
void TestSortLines(wchar_t** lines, const int* keyOffsets, int count, int mode, bool descending);
enum TestJoinMode { TEST_JOIN_KEEP, TEST_JOIN_REMZEROLEN, TEST_JOIN_REMDUP, TEST_JOIN_UNIQUNIQ, TEST_JOIN_UNITEDUP, TEST_JOIN_SHUFFLE };
// joins sorted lines in ascending mode (as shuffled lines for TEST_JOIN_SHUFFLE) with CRLF; a NULL line is a zero-length one
std::string TestJoinSortedLines(const char* const* lines, int count, int mode);
bool TestIsBlankSortLine(const char* line);
bool TestInsertAutoCWord(std::vector<std::string>& words, const char* word, size_t length);
bool Sci_IsMultiOrRectangleSelection(void);
LONG InfoBoxLng(UINT type, LPCWSTR setting, UINT id, ...);
void SelectionModeBeep(void);
bool TestCReplacement(LPCWSTR find, LPCWSTR replacement);
bool TestTimestampReplacement(HWND hwnd, LPCWSTR find, LPCWSTR replacement, UINT flags, bool selection, bool showInfo);
void TestInitTimestamp(void);
void EditUpdateTimestamps(void);
void EditEscapeCChars(HWND hwnd);
void EditUnescapeCChars(HWND hwnd);

#define UndoTransActionBegin() { LONG _token_ = 0L; __try { _token_ = BeginUndoActionSelection();
#define EndUndoTransAction() ;} __finally { EndUndoActionSelection(_token_); } }
#define SciCall_IsSelectionEmpty TestSelectionEmpty
#define SciCall_GetSelectionStart TestSelectionStart
#define SciCall_ReplaceSel TestReplaceSel
#define SciCall_GetCurrentPos TestCurrentPos
#define SciCall_SetSel TestSetSel
#define SciCall_MarkerNext TestMarkerNext
DocLn TestMarkerNext(DocLn line, int mask);
std::wstring EditGetBookmarkList(HWND hwnd);
