#include "FindReplaceFakes.h"
#include "Config/Config.h"
#include "FindReplace.h"
#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <cstring>

FindReplaceFakes findReplace;
int g_flagMatchText;

int WINAPI FindReplaceMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength, LPWSTR output, int outputLength)
{
    if (findReplace.failMultiByteAt && --findReplace.failMultiByteAt == 0) { return 0; }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}

int WINAPI FindReplaceWideCharToMultiByte(UINT codePage, DWORD flags, LPCWCH input, int inputLength,
                                          LPSTR output, int outputLength, LPCCH defaultChar, LPBOOL usedDefault)
{
    if (findReplace.failWideCharAt && --findReplace.failWideCharAt == 0) { return 0; }
    return WideCharToMultiByte(codePage, flags, input, inputLength, output, outputLength, defaultChar, usedDefault);
}

void FindReplaceDiagLog(const wchar_t*, ...) { ++findReplace.diagnostics; }

void FindReplaceGetClipboardW(LPWSTR output, size_t capacity)
{
    ++findReplace.clipboardReads;
    findReplace.clipboardCapacity = capacity;
    StringCchCopyW(output, capacity, findReplace.clipboard.c_str());
}

char* FindReplaceGetClipboardText(HWND, bool, int*, int*)
{
    auto* const value = static_cast<char*>(AllocMem(10, HEAP_ZERO_MEMORY));
    if (value) { std::memcpy(value, "clipboard", 10); }
    return value;
}

std::wstring FindReplaceMRUEnum(LPMRULIST, int)
{
    ++findReplace.mruReads;
    return findReplace.mru;
}

namespace {

LRESULT Scintilla(UINT message, WPARAM wParam, LPARAM lParam)
{
    FindReplaceFakes& f = findReplace;
    switch (message) {
    case SCI_GETTARGETSTART:
        return f.targetStart;
    case SCI_GETTARGETEND:
        return f.targetEnd;
    case SCI_SETTARGETRANGE:
        f.targetStart = static_cast<DocPos>(wParam);
        f.targetEnd = static_cast<DocPos>(lParam);
        return 0;
    case SCI_SETSEARCHFLAGS:
        f.searchFlags = static_cast<int>(wParam);
        return 0;
    case SCI_SETSTATUS:
        f.searchStatus = static_cast<int>(wParam);
        return 0;
    case SCI_GETSTATUS:
        return f.searchStatus;
    case SCI_POSITIONAFTER:
        return static_cast<DocPos>(wParam) + 1;
    case SCI_POSITIONBEFORE:
        return static_cast<DocPos>(wParam) - 1;
    case SCI_GETCHANGEHISTORY:
        return f.changeHistory;
    case SCI_SEARCHINTARGET: {
        REQUIRE(f.searchCount < f.searches.size());
        ScriptedSearch const search = f.searches[f.searchCount++];
        CHECK(f.targetStart == search.expectedStart);
        CHECK(f.targetEnd == search.expectedEnd);
        const char* const text = reinterpret_cast<const char*>(lParam);
        CHECK(static_cast<size_t>(wParam) == std::strlen(text));
        f.lastPattern = text;
        f.targetStart = search.matchStart;
        f.targetEnd = search.matchEnd;
        f.searchStatus = search.status;
        return search.position;
    }
    // never empty: an empty selection would select the word at the caret through Edit.cpp
    case SCI_GETSELECTIONEMPTY:
        return 0;
    case SCI_GETSELTEXT:
        if (lParam) {
            std::memcpy(reinterpret_cast<char*>(lParam), f.selection.c_str(), f.selection.size() + 1);
        }
        return static_cast<LRESULT>(f.selection.size());
    default:
        Unexpected("Scintilla message of the findreplace suite");
    }
}

}

void ResetFindReplaceFakes()
{
    findReplace = FindReplaceFakes{};
    scintilla.Install(Scintilla);
    g_flagMatchText = 0;
    Globals.hwndDlgFindReplace = nullptr;
    Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;
    Settings.SearchByClipboardIfEmpty = false;
    Settings.ReplaceByClipboardTag = false;
    Settings.EFR_Data = INIT_EFR_DATA;
    FindReplaceInit();
}

ExhaustedHeap::ExhaustedHeap() : heap(HeapCreate(HEAP_NO_SERIALIZE, 0x1000, 0x1000)), previous(Globals.hndlProcessHeap)
{
    REQUIRE(heap);
    while (HeapAlloc(heap, 0, 16)) {}
    Globals.hndlProcessHeap = heap;
}

ExhaustedHeap::~ExhaustedHeap()
{
    Globals.hndlProcessHeap = previous;
    HeapDestroy(heap);
}
