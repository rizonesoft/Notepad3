#pragma once
// Shared with TestDesktopLinkFakes.cpp, whose C-vtable fakes need CINTERFACE and so their own translation unit.
#include <string>

extern WCHAR arguments[1024];
extern WCHAR executablePath[1024];
extern WCHAR shortcutFilename[1024];
extern int saves;
extern int linkCreates;
extern int linkReleases;
extern int persistReleases;
extern int failSetter;
extern bool mutateModuleDuringQuery;
extern std::wstring moduleText;
extern bool failSave;

void InstallDesktopLinkFakes();
HRESULT WINAPI TestCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* result);
