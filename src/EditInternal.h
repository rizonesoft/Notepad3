// encoding: UTF-8
// Edit.cpp's sort types, the steps of its sort, number and auto-complete commands, and the atomic save's temporary
// file, with external linkage for the unit tests.
// Not in Edit.h: <shlobj.h> defines SORT_ASCENDING and SORT_DESCENDING.
#pragma once

#include "TypeDefs.h"
#include <string>
#include <vector>

enum SortOrderMask {
    SORT_ASCENDING   = 0x001,
    SORT_DESCENDING  = 0x002,
    SORT_SHUFFLE     = 0x004,
    SORT_UNITEDUP    = 0x008,
    SORT_REMDUP      = 0x010,
    SORT_UNIQUNIQ    = 0x020,
    SORT_REMZEROLEN  = 0x040,
    SORT_REMWSPACELN = 0x080,
    SORT_NOCASE      = 0x100,
    SORT_LOGICAL     = 0x200,
    SORT_LEXICOGRAPH = 0x400,
    SORT_COLUMN      = 0x800
};

struct SORTLINE {
    wchar_t* pwszLine;
    wchar_t* pwszSortEntry;
    char*    pszLine; // the line's document bytes: invalid UTF-8 survives, which pwszLine holds as U+FFFD
};

bool  _ModifyDec(const char* s, bool bInc, char* out, size_t outSz);
bool  _ModifyHex(const char* s, bool bInc, char* out, size_t outSz);
bool  _ModifyBin(const char* s, bool bInc, char* out, size_t outSz);
int   CmpStdLogical(const SORTLINE* line1, const SORTLINE* line2);
void  _SortLines(SORTLINE* const pLines, DocLn const iLineCount, int const iSortFlags);
char* _JoinSortedLines(const SORTLINE* const pLines, DocLn const iLineCount, int const iSortFlags, DocLn iZeroLenLineCount,
                       const char* const mszEOL);
bool  _IsBlankSortLine(const char* const pszLine);
bool  _InsertAutoCWord(std::vector<std::string>& words, const char* word, size_t length);
// Creates the temporary file of an atomic save in the file's directory; tempFile holds MAX_PATH characters.
bool  _PrepareAtomicSaveTemporaryFile(LPCWSTR file, LPWSTR tempFile);
