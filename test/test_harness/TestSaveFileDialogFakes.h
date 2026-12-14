#pragma once
// Shared with TestSaveFileDialogFakes.cpp, whose C-vtable fakes need CINTERFACE and so their own translation unit.

extern int dialogReleases;
extern int itemReleases;
extern int showMode;
extern int openShows;
extern WCHAR capturedFile[512];
extern WCHAR initialDirectory[512];
extern LPCWSTR const expectedPath;

void InstallFileDialogFakes();
HRESULT WINAPI TestCoCreateInstance(REFCLSID clsid, LPUNKNOWN, DWORD, REFIID, LPVOID* output);
HRESULT WINAPI TestCreateItem(LPCWSTR name, IBindCtx*, REFIID, void** output);
