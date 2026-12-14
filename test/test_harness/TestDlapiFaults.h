#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

DWORD_PTR WINAPI TestDlapiGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);
HRESULT WINAPI TestDlapiBindToParent(PCIDLIST_ABSOLUTE pidl, REFIID iid, void** parent, PCUITEMID_CHILD* child);
BOOL WINAPI TestDlapiPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
HRESULT WINAPI TestDlapiStrRetToBuf(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR buffer, UINT count);
LRESULT WINAPI TestDlapiSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
HANDLE WINAPI TestDlapiGetProp(HWND hwnd, LPCWSTR name);
BOOL WINAPI TestDlapiSetProp(HWND hwnd, LPCWSTR name, HANDLE value);
HANDLE WINAPI TestDlapiRemoveProp(HWND hwnd, LPCWSTR name);
void WINAPI TestDlapiCoTaskMemFree(LPVOID value);

#define SHGetFileInfoW TestDlapiGetFileInfo
#define SHBindToParent TestDlapiBindToParent
#define StrRetToBufW TestDlapiStrRetToBuf
#define GetPropW TestDlapiGetProp
#define SetPropW TestDlapiSetProp
#define RemovePropW TestDlapiRemoveProp
#define CoTaskMemFree TestDlapiCoTaskMemFree
#undef SendMessage
#define SendMessage TestDlapiSendMessage
#undef PostMessage
#define PostMessage TestDlapiPostMessage
