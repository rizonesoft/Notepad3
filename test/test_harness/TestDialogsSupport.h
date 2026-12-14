#pragma once
#include <windows.h>
#include <shobjidl.h>
#include <stdlib.h>

#define MB_FILECHANGEDNOTIFY 0x0000000EL

void* TestDialogAlloc(size_t size, DWORD flags);
#define AllocMem TestDialogAlloc
