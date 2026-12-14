#define CINTERFACE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <strsafe.h>
#include "TestDesktopLinkFakes.h"

WCHAR arguments[1024];
WCHAR executablePath[1024];
WCHAR shortcutFilename[1024];
int saves;
int linkCreates;
int linkReleases;
int persistReleases;
int failSetter;
bool mutateModuleDuringQuery;
std::wstring moduleText = L"C:\\Notepad3\\Notepad3.exe";
bool failSave;

static IShellLinkWVtbl linkVtbl{};
static IPersistFileVtbl persistVtbl{};
static IShellLinkW link{ &linkVtbl };
static IPersistFile persist{ &persistVtbl };

static HRESULT STDMETHODCALLTYPE TestQueryInterface(IShellLinkW*, REFIID, void** result) {
    if (mutateModuleDuringQuery) { moduleText = L"D:\\changed\\Notepad3.exe"; }
    *result = &persist;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE TestLinkRelease(IShellLinkW*) { ++linkReleases; return 0; }
static ULONG STDMETHODCALLTYPE TestPersistRelease(IPersistFile*) { ++persistReleases; return 0; }
static HRESULT STDMETHODCALLTYPE TestSetPath(IShellLinkW*, LPCWSTR text) {
    if (text) { StringCchCopyW(executablePath, ARRAYSIZE(executablePath), text); }
    return failSetter == 1 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE TestSetArguments(IShellLinkW*, LPCWSTR text) {
    if (text) { StringCchCopyW(arguments, ARRAYSIZE(arguments), text); }
    return failSetter == 2 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE TestSetDescription(IShellLinkW*, LPCWSTR) { return failSetter == 3 ? E_FAIL : S_OK; }
static HRESULT STDMETHODCALLTYPE TestSave(IPersistFile*, LPCOLESTR filename, BOOL) {
    ++saves;
    if (filename) { StringCchCopyW(shortcutFilename, ARRAYSIZE(shortcutFilename), filename); }
    return failSave ? E_FAIL : S_OK;
}
HRESULT WINAPI TestCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* result) {
    ++linkCreates;
    *result = &link;
    return S_OK;
}

void InstallDesktopLinkFakes()
{
    linkVtbl.QueryInterface = TestQueryInterface;
    linkVtbl.Release = TestLinkRelease;
    linkVtbl.SetPath = TestSetPath;
    linkVtbl.SetArguments = TestSetArguments;
    linkVtbl.SetDescription = TestSetDescription;
    persistVtbl.Release = TestPersistRelease;
    persistVtbl.Save = TestSave;
}
