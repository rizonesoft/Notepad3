#pragma once
#include "Helpers.h"
#include "PathLib.h"
#include "Dialogs.h"
#include "Config\Config.h"
#include "MuiLanguage.h"

// LoadLanguageResources may read defaults, settings and paths; anything else that does aborts.
extern bool testLanguageLoad;
extern int iniSets;
extern int iniDeletes;
extern int infoBoxes;
// MuiLanguage.cpp's Path_AbsoluteFromAppText calls, and the one that fails (counted from 1, 0 for none).
extern int absoluteCalls;
extern int absoluteFailAt;
extern int queryCalls;
extern int diagnostics;

// Resets the counters above and sets the heap and instance handles.
void ResetMuiLanguageFakes();
