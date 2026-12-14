#pragma once
// Shared with TestAppUserModelFakes.cpp, whose C-vtable fake needs CINTERFACE and so its own translation unit.

extern HRESULT storeResult;
extern int releases;

void InstallPropertyStoreFake();
HRESULT TestGetPropertyStore(HWND, REFIID, void** output);
