#include "Allocation.h"
#include <catch_amalgamated.hpp>
#include <cstdio>
#include <cstdlib>
#include <new>

bool failAllocation;
bool failNothrowAllocation;

// A fixed table: a container would allocate inside the allocation functions.
static SRWLOCK lock = SRWLOCK_INIT;
static void* liveNothrow[64];
static int liveNothrowCount;

int LiveNothrowAllocations()
{
    AcquireSRWLockShared(&lock);
    int const count = liveNothrowCount;
    ReleaseSRWLockShared(&lock);
    return count;
}

void* operator new(size_t size)
{
    if (!failAllocation) {
        if (void* const block = std::malloc(size ? size : 1)) {
            return block;
        }
    }
    throw std::bad_alloc();
}

void* operator new(size_t size, const std::nothrow_t&) noexcept
{
    if (failNothrowAllocation) { return nullptr; }
    void* const block = std::malloc(size ? size : 1);
    if (!block) { return nullptr; }
    AcquireSRWLockExclusive(&lock);
    if (liveNothrowCount == ARRAYSIZE(liveNothrow)) {
        std::fputs("Too many live nothrow allocations\n", stderr);
        std::abort();
    }
    liveNothrow[liveNothrowCount++] = block;
    ReleaseSRWLockExclusive(&lock);
    return block;
}

void operator delete(void* block) noexcept
{
    AcquireSRWLockExclusive(&lock);
    for (int i = 0; i < liveNothrowCount; ++i) {
        if (liveNothrow[i] == block) {
            liveNothrow[i] = liveNothrow[--liveNothrowCount];
            break;
        }
    }
    ReleaseSRWLockExclusive(&lock);
    std::free(block);
}

void operator delete(void* block, size_t) noexcept { operator delete(block); }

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
