// Forced include of src\Dlapi.cpp: redirects its window property, list view message, shell and COM memory calls to
// DlapiFakes.cpp, which pass them on except for the fake list windows and the failures a test case asks for.
#include "TargetVersion.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

DWORD_PTR WINAPI DlapiGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);
HRESULT WINAPI DlapiBindToParent(PCIDLIST_ABSOLUTE pidl, REFIID iid, void** parent, PCUITEMID_CHILD* child);
HRESULT WINAPI DlapiStrRetToBuf(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR buffer, UINT count);
HANDLE WINAPI DlapiGetProp(HWND hwnd, LPCWSTR name);
BOOL WINAPI DlapiSetProp(HWND hwnd, LPCWSTR name, HANDLE value);
HANDLE WINAPI DlapiRemoveProp(HWND hwnd, LPCWSTR name);
void WINAPI DlapiCoTaskMemFree(LPVOID value);
LRESULT WINAPI DlapiSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
BOOL WINAPI DlapiPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

#define SHGetFileInfoW DlapiGetFileInfo
#define SHBindToParent DlapiBindToParent
#define StrRetToBufW DlapiStrRetToBuf
#define GetPropW DlapiGetProp
#define SetPropW DlapiSetProp
#define RemovePropW DlapiRemoveProp
#define CoTaskMemFree DlapiCoTaskMemFree
#undef SendMessage
#define SendMessage DlapiSendMessage
#undef PostMessage
#define PostMessage DlapiPostMessage
