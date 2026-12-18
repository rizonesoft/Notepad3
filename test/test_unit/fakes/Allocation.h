#pragma once
// notepad3_tests' replaceable allocation functions; pathlib_tests has its own in PathLibFakes.cpp.

// While set, every throwing allocation fails.
extern bool failAllocation;
// While set, every nothrow allocation returns null.
extern bool failNothrowAllocation;
// Nothrow allocations not yet deleted; at most 64 are tracked at a time.
int LiveNothrowAllocations();
