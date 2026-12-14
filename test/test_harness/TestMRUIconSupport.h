#pragma once
#include "Helpers.h"
#include "PathLib.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

DWORD_PTR WINAPI TestMRUGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);
void* FileMRUCreateIconInput(LPCWSTR path);
void FileMRULookupIcon(void* input, bool noFadeHidden, LVITEMW* result);
void FileMRUFreeIconInput(void* input);
#include <new>
#include <stdexcept>
#include <string>

#define SHGetFileInfoW TestMRUGetFileInfo
