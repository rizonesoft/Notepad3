#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include "Dlapi.h"

// Fake list windows: Dlapi's calls on them never reach Win32.
// LVM_GETITEMW on itemList answers dlapi.item.
inline HWND const itemList = reinterpret_cast<HWND>(1);
// windowlessList keeps its DirListData property in dlapi.property and releases every inserted item.
inline HWND const windowlessList = reinterpret_cast<HWND>(2);

struct DlapiFakes {
    LV_ITEMDATA* item = nullptr;
    HANDLE property = nullptr;
    bool failProperty = false;
    bool failDisplayConversion = false;
    // The find data query fails and leaves the buffer filled with 0xFF, a directory's attributes.
    bool failFindData = false;
    bool failInsert = false;
    int failedInserts = 0;
    void* failedItem = nullptr;
    void* failedPidl = nullptr;
    int freedFailedItems = 0;
    int freedFailedPidls = 0;
    bool countFrees = false;
    int frees = 0;
    bool destroyDuringFill = false;
    // Filled again from inside the fill of windowlessList, when it turns redraw off.
    LPCWSTR nestedDirectory = nullptr;
    int nestedResult = -1;
    // Written by the icon thread.
    LONG volatile pidlIconCalls = 0;
    LONG volatile invalidPidlFlags = 0;
    // The icon post of this thread fails once.
    LONG volatile failIconPostThread = 0;
    LONG volatile failedIconPosts = 0;
    LONG volatile posts = 0;
    // The icon thread's COM initialization fails.
    bool failCom = false;
};
extern DlapiFakes dlapi;

void ResetDlapiFakes();
