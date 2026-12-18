#pragma once
#include "Fakes.h"
#include "Scintilla.h"
#include <vector>
#include <string>

// SCI_SEARCHINTARGET answers one scripted search after another; each checks the target it is given.
struct ScriptedSearch {
    DocPos expectedStart, expectedEnd, position, matchStart, matchEnd;
    int status;
};

struct FindReplaceFakes {
    std::vector<ScriptedSearch> searches;
    size_t searchCount = 0;
    int searchFlags = 0;
    int searchStatus = SC_STATUS_WARN_REGEX;
    int changeHistory = 0;
    DocPos targetStart = 33;
    DocPos targetEnd = 44;
    std::string lastPattern;
    std::string selection;
    std::wstring clipboard;
    std::wstring mru;
    size_t clipboardCapacity = 0;
    int clipboardReads = 0;
    int mruReads = 0;
    int diagnostics = 0;
    // The nth conversion call from now fails; 0 fails none.
    int failMultiByteAt = 0;
    int failWideCharAt = 0;
};
extern FindReplaceFakes findReplace;

// Resets the fakes, installs the Scintilla handler, and resets the find pattern and the find settings.
void ResetFindReplaceFakes();

// Makes AllocMem fail while it lives: the process heap is swapped for a full, fixed-size heap.
class ExhaustedHeap {
public:
    ExhaustedHeap();
    ~ExhaustedHeap();
    ExhaustedHeap(const ExhaustedHeap&) = delete;
    ExhaustedHeap& operator=(const ExhaustedHeap&) = delete;
private:
    HANDLE heap;
    HANDLE previous;
};
