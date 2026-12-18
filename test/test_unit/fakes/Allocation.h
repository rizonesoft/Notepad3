#pragma once
// notepad3_tests' allocation fakes: the replaceable allocation functions (pathlib_tests has its own in
// PathLibFakes.cpp) and a heap that fails AllocMem.
#include "TypeDefs.h"

// While set, every throwing allocation fails.
extern bool failAllocation;
// While set, every nothrow allocation returns null.
extern bool failNothrowAllocation;
// Nothrow allocations not yet deleted; at most 64 are tracked at a time.
int LiveNothrowAllocations();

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
