#include "EditFakes.h"
#include "Helpers.h"
#include <algorithm>

EditDocument document;
std::vector<ReplaceAllCall> replaceAllCalls;
static int openUndo;

int OpenUndoTransactions() { return openUndo; }

LONG BeginUndoActionSelection()
{
    document.events += 'B';
    ++openUndo;
    return 42;
}

void EndUndoActionSelection(LONG token)
{
    if (token != 42) { Unexpected(__func__); }
    document.events += 'E';
    --openUndo;
}

bool EditTestReplaceAll(HWND hwnd, LPEDITFINDREPLACE data, bool showInfo)
{
    replaceAllCalls.push_back({ false, hwnd, data->fuFlags, data->chFindPattern, data->chReplaceTemplate, showInfo });
    return true;
}

bool EditTestReplaceAllInSelection(HWND hwnd, LPEDITFINDREPLACE data, bool showInfo)
{
    replaceAllCalls.push_back({ true, hwnd, data->fuFlags, data->chFindPattern, data->chReplaceTemplate, showInfo });
    return true;
}

namespace {

DocPos Length() { return static_cast<DocPos>(document.text.size()); }

DocLn LineFromPosition(DocPos pos)
{
    pos = std::clamp<DocPos>(pos, 0, Length());
    return static_cast<DocLn>(std::count(document.text.begin(), document.text.begin() + pos, '\n'));
}

DocPos PositionFromLine(DocLn line)
{
    size_t pos = 0;
    for (DocLn i = 0; i < line; ++i) {
        pos = document.text.find('\n', pos);
        if (pos == std::string::npos) { return Length(); }
        ++pos;
    }
    return static_cast<DocPos>(pos);
}

DocPos LineEnd(DocLn line)
{
    size_t const pos = document.text.find('\n', static_cast<size_t>(PositionFromLine(line)));
    return pos == std::string::npos ? Length() : static_cast<DocPos>(pos);
}

DocPos Replace(DocPos start, DocPos end, const char* text, size_t length)
{
    document.text.replace(static_cast<size_t>(start), static_cast<size_t>(end - start), text, length);
    return static_cast<DocPos>(length);
}

LRESULT Document(UINT message, WPARAM wParam, LPARAM lParam)
{
    DocPos const selStart = std::min(document.anchor, document.caret);
    DocPos const selEnd = std::max(document.anchor, document.caret);
    switch (message) {
    case SCI_GETLENGTH:
    case SCI_GETTEXTLENGTH:
        return Length();
    case SCI_GETSELECTIONEMPTY:
        document.events += 'I';
        return selStart == selEnd;
    case SCI_GETSELECTIONSTART:
        document.events += 'S';
        return selStart;
    case SCI_GETSELECTIONEND:
        return selEnd;
    case SCI_GETCURRENTPOS:
        document.events += 'P';
        return document.caret;
    case SCI_GETANCHOR:
        return document.anchor;
    case SCI_SETSEL:
        document.events += 'T';
        document.anchor = static_cast<DocPos>(wParam);
        document.caret = (lParam < 0) ? Length() : static_cast<DocPos>(lParam);
        return 0;
    case SCI_SETANCHOR:
        document.anchor = static_cast<DocPos>(wParam);
        return 0;
    case SCI_SETCURRENTPOS:
    case SCI_GOTOPOS:
        document.caret = static_cast<DocPos>(wParam);
        if (message == SCI_GOTOPOS) { document.anchor = document.caret; }
        return 0;
    case SCI_SETSELECTION:
        document.caret = static_cast<DocPos>(wParam);
        document.anchor = static_cast<DocPos>(lParam);
        return 0;
    case SCI_SELECTALL:
        document.anchor = 0;
        document.caret = Length();
        return 0;
    case SCI_REPLACESEL: {
        document.events += 'R';
        const char* const text = reinterpret_cast<const char*>(lParam);
        DocPos const inserted = Replace(selStart, selEnd, text, strlen(text));
        document.anchor = document.caret = selStart + inserted;
        return 0;
    }
    case SCI_GETLINECOUNT:
        return LineFromPosition(Length()) + 1;
    case SCI_LINEFROMPOSITION:
        return LineFromPosition(static_cast<DocPos>(wParam));
    case SCI_POSITIONFROMLINE:
        return PositionFromLine(static_cast<DocLn>(wParam));
    case SCI_GETLINEENDPOSITION:
        return LineEnd(static_cast<DocLn>(wParam));
    case SCI_SETTARGETRANGE:
        document.targetStart = static_cast<DocPos>(wParam);
        document.targetEnd = static_cast<DocPos>(lParam);
        return 0;
    case SCI_SETTARGETSTART:
        document.targetStart = static_cast<DocPos>(wParam);
        return 0;
    case SCI_SETTARGETEND:
        document.targetEnd = static_cast<DocPos>(wParam);
        return 0;
    case SCI_TARGETFROMSELECTION:
        document.targetStart = selStart;
        document.targetEnd = selEnd;
        return 0;
    case SCI_REPLACETARGET: {
        if (document.failReplace) { RaiseException(0xE0000001, 0, 0, nullptr); }
        const char* const text = reinterpret_cast<const char*>(lParam);
        size_t const length = (static_cast<DocPos>(wParam) < 0) ? strlen(text) : static_cast<size_t>(wParam);
        DocPos const replaced = Replace(document.targetStart, document.targetEnd, text, length);
        document.targetEnd = document.targetStart + replaced;
        return replaced;
    }
    case SCI_GETSELECTIONS:
        return document.selections;
    case SCI_SELECTIONISRECTANGLE:
        return document.rectangle;
    case SCI_MARKERNEXT: {
        document.bookmarkMask = static_cast<int>(lParam);
        for (DocLn const bookmark : document.bookmarks) {
            if (bookmark >= static_cast<DocLn>(wParam)) { return bookmark; }
        }
        return -1;
    }
    default:
        return 0;
    }
}

}

void ResetEditFakes()
{
    document = EditDocument{};
    replaceAllCalls.clear();
    openUndo = 0;
    scintilla.Install(Document);
    StringCchCopyW(Globals.CurrentLngLocaleName, COUNTOF(Globals.CurrentLngLocaleName), L"en-US");
}
