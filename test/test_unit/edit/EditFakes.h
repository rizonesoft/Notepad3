#pragma once
#include "Fakes.h"
#include "Edit.h"
#include "Helpers.h"
#include <string>
#include <vector>

// A one-view document behind the shared Scintilla fake: text, selection, target and bookmarks.
// Other messages answer 0.
struct EditDocument {
    std::string text;
    DocPos anchor = 0;
    DocPos caret = 0;
    DocPos targetStart = 0;
    DocPos targetEnd = 0;
    int selections = 1;
    bool rectangle = false;
    std::vector<DocLn> bookmarks;
    int bookmarkMask = 0;
    // SCI_REPLACETARGET raises an SEH exception.
    bool failReplace = false;
    // B and E: undo transaction begin and end; I: selection empty queried; S: selection start queried;
    // R: selection replaced; P: caret queried; T: selection set.
    std::string events;
};
extern EditDocument document;

extern Fake<bool()> editIsEncryptionRequired;
extern Fake<bool(BYTE*, size_t, HeapMemPtr<char[]>&, size_t*)> editEncryptToBuffer;
extern Fake<void()> editSetSaveDone;
extern Fake<LONG(UINT, LPCWSTR, UINT)> editInfoBoxLng;

// EditReplaceAll and EditReplaceAllInSelection, as Edit.cpp calls them.
struct ReplaceAllCall {
    bool inSelection;
    HWND hwnd;
    UINT flags;
    std::wstring find;
    std::wstring replace;
    bool showInfo;
};
extern std::vector<ReplaceAllCall> replaceAllCalls;

// Resets the document, the calls and the undo nesting, installs the Scintilla handler
// and sorts in en-US.
void ResetEditFakes();
// Undo transactions not ended.
int OpenUndoTransactions();
