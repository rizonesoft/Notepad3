#include "FindReplaceFakes.h"
#include "Allocation.h"
#include "FindReplace.h"
#include "Helpers.h"
#include "Notepad3.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <string>

namespace {

void Script(std::initializer_list<ScriptedSearch> searches)
{
    findReplace.searches = searches;
}

std::string Replacement(const char* input, bool regex, int history, int* message)
{
    char text[128];
    REQUIRE(SUCCEEDED(StringCchCopyA(text, ARRAYSIZE(text), input)));
    findReplace.changeHistory = history;
    *message = -1;
    _TransformReplaceBackslashes(text, regex, message);
    return text;
}

// Takes ownership of a _GetReplaceString result.
std::string ReplaceString(CLPCEDITFINDREPLACE efr, int* message)
{
    char* const result = _GetReplaceString(nullptr, efr, message);
    REQUIRE(result);
    std::string text(result);
    FreeMem(result);
    return text;
}

}

TEST_CASE("_FindInTarget searches the range, reports the match and restores the target", "[findreplace][search]")
{
    ResetFindReplaceFakes();
    DocPos begin = 0;
    DocPos end = 20;

    SECTION("A forward match updates the range and the found state")
    {
        Script({ { 0, 20, 4, 4, 7, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"\u00e9", SCFIND_MATCHCASE, &begin, &end, false, FR_UPD_MODES::FRMOD_NORM) == 4);
        CHECK(begin == 4);
        CHECK(end == 7);
        CHECK(findReplace.searchCount == 1);
        CHECK(findReplace.searchFlags == SCFIND_MATCHCASE);
        CHECK(findReplace.lastPattern == "\xc3\xa9");
        CHECK(findReplace.searchStatus == SC_STATUS_OK);
        CHECK(Globals.FindReplaceMatchFoundState == FR_STATES::NXT_FND);
    }

    SECTION("A backward match after wrapping reports a wrapped previous match")
    {
        begin = 20;
        end = 0;
        Script({ { 20, 0, 4, 4, 7, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"\u00e9", SCFIND_WHOLEWORD, &begin, &end, false, FR_UPD_MODES::FRMOD_WRAPED) == 4);
        CHECK(begin == 4);
        CHECK(end == 7);
        CHECK(findReplace.searchFlags == SCFIND_WHOLEWORD);
        CHECK(Globals.FindReplaceMatchFoundState == FR_STATES::PRV_WRP_FND);
    }

    SECTION("An invalid regular expression keeps the range and the regex warning")
    {
        Script({ { 0, 20, -1, 0, 20, SC_STATUS_WARN_REGEX } });
        CHECK(_FindInTarget(L"(", SCFIND_REGEXP, &begin, &end, false, FR_UPD_MODES::FRMOD_NORM) == -1);
        CHECK(begin == 0);
        CHECK(end == 20);
        CHECK(findReplace.searchStatus == SC_STATUS_WARN_REGEX);
        CHECK(Globals.FindReplaceMatchFoundState == FR_STATES::FND_NOP);
    }

    SECTION("Forcing the next match skips an empty match at the start, forward and backward")
    {
        begin = 3;
        end = 10;
        Script({ { 3, 10, 3, 3, 3, SC_STATUS_OK }, { 4, 10, 6, 6, 7, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"zero", SCFIND_REGEXP, &begin, &end, true, FR_UPD_MODES::FRMOD_IGNORE) == 6);
        CHECK(begin == 6);
        CHECK(end == 7);
        CHECK(findReplace.searchCount == 2);

        findReplace.searchCount = 0;
        begin = 7;
        end = 0;
        Script({ { 7, 0, 7, 7, 7, SC_STATUS_OK }, { 6, 0, 4, 4, 5, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"zero", SCFIND_REGEXP, &begin, &end, true, FR_UPD_MODES::FRMOD_IGNORE) == 4);
        CHECK(begin == 4);
        CHECK(end == 5);
        CHECK(findReplace.searchCount == 2);
    }

    SECTION("No match reports a failed next search")
    {
        end = 10;
        Script({ { 0, 10, -1, 0, 10, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"missing", 0, &begin, &end, false, FR_UPD_MODES::FRMOD_NORM) == -1);
        CHECK(begin == 0);
        CHECK(end == 10);
        CHECK(findReplace.searchCount == 1);
        CHECK(Globals.FindReplaceMatchFoundState == FR_STATES::NXT_NOT_FND);
    }

    SECTION("An empty match at the end of a forced range is no match")
    {
        begin = 3;
        end = 4;
        Script({ { 3, 4, 3, 3, 3, SC_STATUS_OK } });
        CHECK(_FindInTarget(L"zero", SCFIND_REGEXP, &begin, &end, true, FR_UPD_MODES::FRMOD_IGNORE) == -1);
        CHECK(begin == 3);
        CHECK(end == 4);
        CHECK(findReplace.searchCount == 1);
    }

    SECTION("An empty pattern does not search")
    {
        end = 10;
        CHECK(_FindInTarget(L"", 0, &begin, &end, false, FR_UPD_MODES::FRMOD_NORM) == -1);
        CHECK(findReplace.searchCount == 0);
        CHECK(findReplace.searchStatus == SC_STATUS_WARN_REGEX);
    }

    SECTION("A pattern longer than 8191 characters is searched whole")
    {
        std::wstring const longPattern(8199, L'a');
        end = 10;
        Script({ { 0, 10, 2, 2, 8201, SC_STATUS_OK } });
        CHECK(_FindInTarget(longPattern.c_str(), 0, &begin, &end, false, FR_UPD_MODES::FRMOD_NORM) == 2);
        CHECK(findReplace.searchCount == 1);
        CHECK(findReplace.lastPattern.size() == longPattern.size());
        CHECK(begin == 2);
        CHECK(end == 8201);
        CHECK(Globals.FindReplaceMatchFoundState == FR_STATES::NXT_FND);
    }

    // the caller's target survives every search
    CHECK(findReplace.targetStart == 33);
    CHECK(findReplace.targetEnd == 44);
}

TEST_CASE("Replacement backslashes are transformed, and the replace message follows the change history", "[findreplace][replace]")
{
    ResetFindReplaceFakes();
    int message = 0;
    CHECK(Replacement("a\\nb", false, 0, &message) == "a\nb");
    CHECK(message == SCI_REPLACETARGET);
    CHECK(Replacement("a\\tb", false, 1, &message) == "a\tb");
    CHECK(message == SCI_REPLACETARGETMINIMAL);
    CHECK(Replacement("$1\\n", true, 0, &message) == "$1\\n");
    CHECK(message == SCI_REPLACETARGETRE);
    CHECK(Replacement("\\0", true, 1, &message) == "\\0");
    CHECK(message == SCI_REPLACETARGETRE);
    CHECK(Replacement("a\\011b", true, 0, &message) == "a\tb");
    CHECK(message == SCI_REPLACETARGET);
}

TEST_CASE("Wildcards become a regular expression with the other metacharacters escaped", "[findreplace][pattern]")
{
    WCHAR wildcard[128] = L"a*b?c+(x)|\\*";
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.fuFlags = SCFIND_MATCHCASE;
    CHECK(_EscapeWildcards(wildcard, ARRAYSIZE(wildcard), &efr));
    CHECK(std::wstring_view(wildcard) == L"a.*b.c\\+\\(x\\)\\|\\*");
    CHECK(efr.fuFlags == (SCFIND_MATCHCASE | SCFIND_REGEXP));
}

TEST_CASE("The find pattern is kept as UTF-16 and converted from UTF-8", "[findreplace][pattern]")
{
    ResetFindReplaceFakes();
    CHECK(IsFindPatternEmpty());
    CHECK(LengthOfFindPattern() == 0);

    SetFindPattern(L"wide \u00e9");
    CHECK_FALSE(IsFindPatternEmpty());
    CHECK(LengthOfFindPattern() == 6);
    CHECK(GetFindPattern() == L"wide \u00e9");
    CHECK(SetFindPatternMB("utf8 \xf0\x9f\x98\x80"));
    CHECK(GetFindPattern() == L"utf8 \U0001f600");
    CHECK(LengthOfFindPattern() == 7);
    CHECK(SetFindPatternMB("\xff"));
    CHECK(GetFindPattern() == L"\ufffd");
    CHECK(SetFindPatternMB(nullptr));
    CHECK(IsFindPatternEmpty());
    // a pattern set from a view of itself
    SetFindPattern(L"prefix suffix");
    SetFindPattern(GetFindPattern().c_str() + 7);
    CHECK(GetFindPattern() == L"suffix");
    SetFindPattern(nullptr);
    CHECK(IsFindPatternEmpty());

    // a failed conversion, in its measuring or its writing call, keeps the previous pattern
    SetFindPattern(L"previous");
    for (int failure = 1; failure <= 2; ++failure) {
        CAPTURE(failure);
        int const before = findReplace.diagnostics;
        findReplace.failMultiByteAt = failure;
        CHECK_FALSE(SetFindPatternMB("replacement"));
        CHECK(findReplace.failMultiByteAt == 0);
        CHECK(findReplace.diagnostics == before + 1);
        CHECK(GetFindPattern() == L"previous");
    }
    FindReplaceRelease();
}

TEST_CASE("Without the dialog, preparing takes the current pattern into the find data and the settings", "[findreplace][prepare]")
{
    ResetFindReplaceFakes();
    Settings.EFR_Data.chFindPattern = L"settings";
    Settings.EFR_Data.chReplaceTemplate = L"replacement";
    SetFindPattern(L"initial");
    LPEDITFINDREPLACE const efr = FindReplacePrepare();
    REQUIRE(efr);
    CHECK(efr != &Settings.EFR_Data);
    CHECK(efr->chFindPattern == L"initial");
    CHECK(efr->chReplaceTemplate == L"replacement");
    CHECK(Settings.EFR_Data.chFindPattern == L"initial");
    CHECK_FALSE(_EditGetFindStrg(nullptr, efr, false).empty());

    std::wstring const longPattern(255, L'x');
    SetFindPattern(longPattern.c_str());
    CHECK(FindReplacePrepare() == efr);
    CHECK(efr->chFindPattern == longPattern);

    // a command-line search pattern sets the search mode from its flags
    SetFindPattern(L"command pattern");
    g_flagMatchText = 4 | 8 | 16 | 32;
    CHECK(FindReplacePrepare() == efr);
    CHECK(efr->chFindPattern == L"command pattern");
    CHECK((efr->fuFlags & (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL)) == (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL));
    CHECK(efr->bTransformBS);
    CHECK(efr->bRegExprSearch);
    ReleaseEFR(&Settings.EFR_Data);
    FindReplaceRelease();
}

TEST_CASE("FindReplaceUseSelection makes the selection the find pattern", "[findreplace][prepare]")
{
    ResetFindReplaceFakes();
    findReplace.selection = "selection \xc3\xa9";
    LPEDITFINDREPLACE const efr = FindReplaceUseSelection();
    REQUIRE(efr);
    CHECK(GetFindPattern() == L"selection \u00e9");
    CHECK(efr->chFindPattern == L"selection \u00e9");

    // a failed conversion keeps the pattern
    findReplace.selection = std::string(255, 'y');
    findReplace.failMultiByteAt = 2;
    CHECK(FindReplaceUseSelection() == nullptr);
    CHECK(findReplace.failMultiByteAt == 0);
    CHECK(GetFindPattern() == L"selection \u00e9");
    findReplace.selection.clear();
    CHECK(FindReplaceUseSelection() == nullptr);
    ReleaseEFR(&Settings.EFR_Data);
    FindReplaceRelease();
}

TEST_CASE("_EditGetFindStrg fills an empty pattern from the last one, the clipboard or the history", "[findreplace][prepare]")
{
    ResetFindReplaceFakes();
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.chFindPattern = L"current";
    SetFindPattern(L"last");
    CHECK(_EditGetFindStrg(nullptr, &efr, true) == L"current");
    CHECK(GetFindPattern() == L"current");

    efr.chFindPattern.clear();
    SetFindPattern(L"last");
    CHECK(_EditGetFindStrg(nullptr, &efr, true) == L"last");
    CHECK(efr.chFindPattern == L"last");

    efr.chFindPattern.clear();
    SetFindPattern(L"");
    Settings.SearchByClipboardIfEmpty = true;
    findReplace.clipboard = L"clipboard";
    findReplace.mru = L"history";
    CHECK(_EditGetFindStrg(nullptr, &efr, true) == L"clipboard");
    CHECK(findReplace.clipboardReads == 1);
    CHECK(findReplace.mruReads == 0);

    efr.chFindPattern.clear();
    SetFindPattern(L"");
    findReplace.clipboard.clear();
    CHECK(_EditGetFindStrg(nullptr, &efr, true) == L"history");
    CHECK(findReplace.mruReads == 1);

    // nothing to fill from is no pattern, not a failure
    efr.chFindPattern.clear();
    SetFindPattern(L"");
    findReplace.mru.clear();
    bool failed = true;
    CHECK(_EditGetFindStrg(nullptr, &efr, true, &failed).empty());
    CHECK_FALSE(failed);

    // a filled pattern is cut to the find buffer
    std::wstring const longText(5000, L'x');
    efr.chFindPattern.clear();
    SetFindPattern(L"");
    findReplace.clipboard = longText;
    CHECK(_EditGetFindStrg(nullptr, &efr, true).size() == FNDRPL_BUFFER);
    CHECK(findReplace.clipboardCapacity == FNDRPL_BUFFER + 1);
    efr.chFindPattern.clear();
    SetFindPattern(L"");
    findReplace.clipboard.clear();
    findReplace.mru = longText;
    CHECK(_EditGetFindStrg(nullptr, &efr, true).size() == FNDRPL_BUFFER);
    // a pattern of its own is not
    efr.chFindPattern = longText;
    CHECK(_EditGetFindStrg(nullptr, &efr, false).size() == 5000);
    FindReplaceRelease();
}

TEST_CASE("_EditGetFindStrg prepares wildcards and backslashes for the search", "[findreplace][prepare]")
{
    ResetFindReplaceFakes();
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.chFindPattern = L"a*b?c";
    efr.bWildcardSearch = true;
    efr.fuFlags = 0;
    CHECK(_EditGetFindStrg(nullptr, &efr, false) == L"a.*b.c");
    CHECK((efr.fuFlags & SCFIND_REGEXP) != 0);
    // the pattern keeps the wildcards as typed
    CHECK(GetFindPattern() == L"a*b?c");

    efr.bWildcardSearch = false;
    efr.fuFlags = 0;
    efr.bTransformBS = true;
    efr.chFindPattern = L"a\\tb";
    CHECK(_EditGetFindStrg(nullptr, &efr, false) == L"a\tb");
    efr.fuFlags = SCFIND_REGEXP;
    CHECK(_EditGetFindStrg(nullptr, &efr, false) == L"a\\tb");

#ifndef __SANITIZE_ADDRESS__
    // AddressSanitizer serves HeapAlloc itself and ignores the fixed heap.
    efr.chFindPattern = L"a*b";
    efr.bWildcardSearch = true;
    efr.bTransformBS = false;
    efr.fuFlags = 0;
    {
        ExhaustedHeap const exhausted;
        CHECK(_EditGetFindStrg(nullptr, &efr, false).empty());
    }
    CHECK(findReplace.diagnostics == 1);
    CHECK(efr.fuFlags == 0);
    CHECK(GetFindPattern() == L"a*b");
#endif
    FindReplaceRelease();
}

TEST_CASE("_GetReplaceString converts the replacement to UTF-8 or takes the clipboard", "[findreplace][replace]")
{
    ResetFindReplaceFakes();
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    int message = SCI_REPLACETARGET;
    efr.chReplaceTemplate = L"\u00e9\U0001f600";
    CHECK(ReplaceString(&efr, &message) == "\xc3\xa9\xf0\x9f\x98\x80");
    efr.chReplaceTemplate.clear();
    CHECK(ReplaceString(&efr, &message).empty());
    efr.chReplaceTemplate = L"a\\tb";
    efr.bTransformBS = true;
    CHECK(ReplaceString(&efr, &message) == "a\tb");
    efr.bTransformBS = false;
    efr.fuFlags = SCFIND_REGEXP;
    efr.chReplaceTemplate = L"\\1";
    CHECK(ReplaceString(&efr, &message) == "\\1");
    CHECK(message == SCI_REPLACETARGETRE);
    Settings.ReplaceByClipboardTag = true;
    efr.chReplaceTemplate = L"^c";
    CHECK(ReplaceString(&efr, &message) == "clipboard");
    CHECK(message == SCI_REPLACETARGET);
    Settings.ReplaceByClipboardTag = false;

    for (int failure = 1; failure <= 2; ++failure) {
        CAPTURE(failure);
        findReplace.failWideCharAt = failure;
        CHECK(_GetReplaceString(nullptr, &efr, &message) == nullptr);
        CHECK(findReplace.failWideCharAt == 0);
    }
#ifndef __SANITIZE_ADDRESS__
    // AddressSanitizer serves HeapAlloc itself and ignores the fixed heap.
    ExhaustedHeap const exhausted;
    CHECK(_GetReplaceString(nullptr, &efr, &message) == nullptr);
#endif
}
