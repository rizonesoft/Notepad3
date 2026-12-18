#include "FindReplaceFakes.h"
#include "Config/Config.h"
#include "FindReplace.h"
#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <cstdio>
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

bool MRU_Add(LPMRULIST, LPCWSTR text, cpi_enc_t, DocPos, DocPos, LPCWSTR)
{
    findReplace.mruAdded.emplace_back(text);
    return true;
}

namespace {

bool Faulted(HWND hwnd, FindReplaceFakes::TextFault fault)
{
    return findReplace.textFault == fault && GetDlgCtrlID(hwnd) == findReplace.textFaultId;
}

}

int WINAPI FindReplaceGetWindowTextLengthW(HWND hwnd)
{
    int const length = GetWindowTextLengthW(hwnd);
    if (Faulted(hwnd, FindReplaceFakes::TextFault::Grow) && ++findReplace.lengthReads > 1) { return length + 1; }
    return length;
}

int WINAPI FindReplaceGetWindowTextW(HWND hwnd, LPWSTR text, int capacity)
{
    if (Faulted(hwnd, FindReplaceFakes::TextFault::Read)) {
        SetLastError(ERROR_INVALID_WINDOW_HANDLE);
        return 0;
    }
    if (Faulted(hwnd, FindReplaceFakes::TextFault::ShortRead)) {
        text[0] = L'\0';
        return 0;
    }
    return GetWindowTextW(hwnd, text, capacity);
}

BOOL WINAPI FindReplaceSetWindowTextW(HWND hwnd, LPCWSTR text)
{
    if (Faulted(hwnd, FindReplaceFakes::TextFault::Set)) { return FALSE; }
    return SetWindowTextW(hwnd, text);
}

BOOL WINAPI FindReplaceShowWindow(HWND, int) { return FALSE; }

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
    default: {
        static char what[64];
        std::snprintf(what, sizeof(what), "Scintilla message %u of the findreplace suite", message);
        Unexpected(what);
    }
    }
}

LRESULT DialogDocument(UINT message, WPARAM, LPARAM lParam)
{
    switch (message) {
    case SCI_SEARCHINTARGET:
        return -1;
    case SCI_INDICATORCLEARRANGE:
        ++findReplace.indicatorClears;
        return 0;
    case SCI_GETSELTEXT:
        if (lParam) {
            std::memcpy(reinterpret_cast<char*>(lParam), findReplace.selection.c_str(), findReplace.selection.size() + 1);
        }
        return static_cast<LRESULT>(findReplace.selection.size());
    default:
        return 0;
    }
}

}

void InstallDialogDocument()
{
    scintilla.Install(DialogDocument);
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
