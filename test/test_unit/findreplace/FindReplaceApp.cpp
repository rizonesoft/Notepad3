// What FindReplace.cpp calls in product files notepad3_tests does not link, for the findreplace suite.
#include "Fakes.h"
#include "Config/Config.h"
#include "Dialogs.h"
#include "Notepad3.h"

bool MRU_Empty(LPMRULIST, bool, bool) { Unexpected(__func__); }
// The find and replace histories are empty.
int MRU_Count(LPMRULIST) { return 0; }
void ShowWrapAroundCallTip(bool) { Unexpected(__func__); }
void MarkAllOccurrences(const LONG64, const bool) { Unexpected(__func__); }
void UpdateStatusbar(const bool) {}
