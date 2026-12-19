#include "EditFakes.h"
#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <string>

namespace {

bool OneUndoTransaction()
{
    return std::count(document.events.begin(), document.events.end(), 'B') == 1 &&
           std::count(document.events.begin(), document.events.end(), 'E') == 1;
}

void SetPatterns(ENCLOSESELDATA& patterns, LPCWSTR prefix, LPCWSTR suffix)
{
    StringCchCopyW(patterns.pwsz1, COUNTOF(patterns.pwsz1), prefix);
    StringCchCopyW(patterns.pwsz2, COUNTOF(patterns.pwsz2), suffix);
}

// No C++ objects to unwind here: the SEH exception the fake raises ends the call.
bool RaisesException(PENCLOSESELDATA patterns)
{
    __try {
        EditModifyLines(patterns);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
    return false;
}

}

TEST_CASE("EditModifyLines evaluates ${...} expressions of the line number and index", "[edit][modifylines]")
{
    ResetEditFakes();
    ENCLOSESELDATA patterns{};
    SetPatterns(patterns, L"${N*10}:", L"${L+I}");
    document.text = "a\nb\nc";
    document.anchor = 0;
    document.caret = static_cast<DocPos>(document.text.size());
    EditModifyLines(&patterns);
    CHECK(document.text == "10:a1\n20:b3\n30:c5");
    CHECK(OneUndoTransaction());
    document.events.clear();

    SECTION("An invalid expression is marked in the text")
    {
        SetPatterns(patterns, L"${1+*2}", L"");
        document.text = "a\nb";
        document.anchor = document.caret = 0;
        EditModifyLines(&patterns);
        CHECK(document.text.find("<???>") != std::string::npos);
        CHECK(OneUndoTransaction());
    }

    SECTION("A multiple selection is left alone")
    {
        document.selections = 2;
        std::string const before = document.text;
        Settings.MuteMessageBeep = true;
        EditModifyLines(&patterns);
        Settings.MuteMessageBeep = false;
        CHECK(document.text == before);
        CHECK(document.events.find('B') == std::string::npos);
    }

    SECTION("A failed replacement still ends the undo transaction")
    {
        document.failReplace = true;
        CHECK(RaisesException(&patterns));
        CHECK(OneUndoTransaction());
        CHECK(OpenUndoTransactions() == 0);
    }
}
