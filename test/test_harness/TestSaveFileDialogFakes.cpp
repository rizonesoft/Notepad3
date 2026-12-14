#define CINTERFACE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <strsafe.h>
#include <cwchar>
#include <cstring>
#include "TestSaveFileDialogFakes.h"

int dialogReleases;
int itemReleases;
int showMode;
int openShows;
WCHAR capturedFile[512];
WCHAR initialDirectory[512];
LPCWSTR const expectedPath = L"D:\\selected long directory\\selected file.txt";

static IFileSaveDialogVtbl dialogVtbl{};
static IFileOpenDialogVtbl openDialogVtbl{};
static IShellItemVtbl itemVtbl{};
static IFileSaveDialog dialog{ &dialogVtbl };
static IFileOpenDialog openDialog{ &openDialogVtbl };
static IShellItem item{ &itemVtbl };
static ULONG STDMETHODCALLTYPE DialogRelease(IFileSaveDialog*) { ++dialogReleases; return 0; }
static HRESULT STDMETHODCALLTYPE GetOptions(IFileSaveDialog*, DWORD* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE SetOptions(IFileSaveDialog*, DWORD) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFileTypes(IFileSaveDialog*, UINT, const COMDLG_FILTERSPEC*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetDefaultExtension(IFileSaveDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFolder(IFileSaveDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFileName(IFileSaveDialog*, LPCWSTR name) {
    StringCchCopyW(capturedFile, ARRAYSIZE(capturedFile), name);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE Show(IFileSaveDialog*, HWND) {
    return showMode == 1 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE GetResult(IFileSaveDialog*, IShellItem** output) {
    *output = (showMode == 3 || showMode == 4) ? nullptr : &item;
    return showMode == 3 ? E_OUTOFMEMORY : S_OK;
}
static ULONG STDMETHODCALLTYPE OpenRelease(IFileOpenDialog*) { ++dialogReleases; return 0; }
static HRESULT STDMETHODCALLTYPE OpenGetOptions(IFileOpenDialog*, DWORD* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetOptions(IFileOpenDialog*, DWORD) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFileTypes(IFileOpenDialog*, UINT, const COMDLG_FILTERSPEC*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetDefaultExtension(IFileOpenDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFolder(IFileOpenDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFileName(IFileOpenDialog*, LPCWSTR name) {
    StringCchCopyW(capturedFile, ARRAYSIZE(capturedFile), name);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE OpenShow(IFileOpenDialog*, HWND) {
    ++openShows;
    return showMode == 1 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE OpenGetResult(IFileOpenDialog*, IShellItem** output) {
    *output = (showMode == 3 || showMode == 4) ? nullptr : &item;
    return showMode == 3 ? E_OUTOFMEMORY : S_OK;
}
static ULONG STDMETHODCALLTYPE ItemRelease(IShellItem*) { ++itemReleases; return 0; }
static HRESULT STDMETHODCALLTYPE GetDisplayName(IShellItem*, SIGDN, LPWSTR* output) {
    if (showMode == 5) { *output = nullptr; return E_OUTOFMEMORY; }
    size_t const bytes = (wcslen(expectedPath) + 1) * sizeof(WCHAR);
    *output = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, expectedPath, bytes);
    return S_OK;
}
HRESULT WINAPI TestCoCreateInstance(REFCLSID clsid, LPUNKNOWN, DWORD, REFIID, LPVOID* output) {
    *output = IsEqualCLSID(clsid, CLSID_FileOpenDialog) ? static_cast<void*>(&openDialog) : static_cast<void*>(&dialog);
    return S_OK;
}
HRESULT WINAPI TestCreateItem(LPCWSTR name, IBindCtx*, REFIID, void** output) {
    StringCchCopyW(initialDirectory, ARRAYSIZE(initialDirectory), name);
    *output = &item;
    return S_OK;
}

void InstallFileDialogFakes()
{
    dialogVtbl.Release = DialogRelease;
    dialogVtbl.GetOptions = GetOptions;
    dialogVtbl.SetOptions = SetOptions;
    dialogVtbl.SetFileTypes = SetFileTypes;
    dialogVtbl.SetDefaultExtension = SetDefaultExtension;
    dialogVtbl.SetFolder = SetFolder;
    dialogVtbl.SetFileName = SetFileName;
    dialogVtbl.Show = Show;
    dialogVtbl.GetResult = GetResult;
    openDialogVtbl.Release = OpenRelease;
    openDialogVtbl.GetOptions = OpenGetOptions;
    openDialogVtbl.SetOptions = OpenSetOptions;
    openDialogVtbl.SetFileTypes = OpenSetFileTypes;
    openDialogVtbl.SetDefaultExtension = OpenSetDefaultExtension;
    openDialogVtbl.SetFolder = OpenSetFolder;
    openDialogVtbl.SetFileName = OpenSetFileName;
    openDialogVtbl.Show = OpenShow;
    openDialogVtbl.GetResult = OpenGetResult;
    itemVtbl.Release = ItemRelease;
    itemVtbl.GetDisplayName = GetDisplayName;
}
