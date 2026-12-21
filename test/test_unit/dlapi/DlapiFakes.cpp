#include "DlapiFakes.h"
#include <shellapi.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <cstring>
#include <mutex>
#include <process.h>
#include <vector>

DlapiFakes dlapi;

void ResetDlapiFakes() { dlapi = DlapiFakes{}; }

static std::mutex iconThreadsLock;
static std::vector<HANDLE> iconThreads;

uintptr_t __cdecl DlapiBeginThread(void* security, unsigned stackSize, _beginthreadex_proc_type start, void* argument,
                                   unsigned flags, unsigned* threadId)
{
    uintptr_t const thread = _beginthreadex(security, stackSize, start, argument, flags, threadId);
    HANDLE copy = nullptr;
    if (thread && DuplicateHandle(GetCurrentProcess(), reinterpret_cast<HANDLE>(thread), GetCurrentProcess(), &copy,
                                  SYNCHRONIZE, FALSE, 0)) {
        std::scoped_lock const lock(iconThreadsLock);
        iconThreads.push_back(copy);
    }
    return thread;
}

void WaitForIconThreads()
{
    std::vector<HANDLE> threads;
    {
        std::scoped_lock const lock(iconThreadsLock);
        threads.swap(iconThreads);
    }
    for (HANDLE const thread : threads) {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
}

HANDLE WINAPI DlapiGetProp(HWND hwnd, LPCWSTR name)
{
    return hwnd == windowlessList ? dlapi.property : GetPropW(hwnd, name);
}

BOOL WINAPI DlapiSetProp(HWND hwnd, LPCWSTR name, HANDLE value)
{
    if (hwnd != windowlessList) { return SetPropW(hwnd, name, value); }
    if (dlapi.failProperty) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    dlapi.property = value;
    return TRUE;
}

HANDLE WINAPI DlapiRemoveProp(HWND hwnd, LPCWSTR name)
{
    if (hwnd != windowlessList) { return RemovePropW(hwnd, name); }
    HANDLE const value = dlapi.property;
    dlapi.property = nullptr;
    return value;
}

void WINAPI DlapiCoTaskMemFree(LPVOID value)
{
    if (value && dlapi.countFrees) { ++dlapi.frees; }
    if (value && value == dlapi.failedItem) {
        ++dlapi.freedFailedItems;
        dlapi.failedItem = nullptr;
    }
    if (value && value == dlapi.failedPidl) {
        ++dlapi.freedFailedPidls;
        dlapi.failedPidl = nullptr;
    }
    CoTaskMemFree(value);
}

LRESULT WINAPI DlapiSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (hwnd == windowlessList) {
        if (message == WM_SETREDRAW && !wParam && dlapi.nestedDirectory) {
            LPCWSTR const directory = dlapi.nestedDirectory;
            dlapi.nestedDirectory = nullptr;
            dlapi.nestedResult = DirList_Fill(hwnd, directory, 0, nullptr, false, false, DS_NAME, false);
        }
        if (message == LVM_INSERTITEMW) {
            auto* const data = reinterpret_cast<LV_ITEMDATA*>(reinterpret_cast<LVITEMW*>(lParam)->lParam);
            if (dlapi.failInsert) {
                ++dlapi.failedInserts;
                dlapi.failedItem = data;
                dlapi.failedPidl = data->pidl;
                return -1;
            }
            if (dlapi.destroyDuringFill) {
                dlapi.destroyDuringFill = false;
                DirList_Destroy(hwnd);
            }
            data->lpsf->Release();
            CoTaskMemFree(data->pidl);
            CoTaskMemFree(data);
        }
        return 0;
    }
    if (hwnd == itemList && message == LVM_GETITEMW) {
        reinterpret_cast<LVITEMW*>(lParam)->lParam = reinterpret_cast<LPARAM>(dlapi.item);
        return TRUE;
    }
    return SendMessageW(hwnd, message, wParam, lParam);
}

BOOL WINAPI DlapiPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto const thread = static_cast<LONG>(GetCurrentThreadId());
    if (InterlockedCompareExchange(&dlapi.failIconPostThread, 0, thread) == thread) {
        InterlockedIncrement(&dlapi.failedIconPosts);
        return FALSE;
    }
    InterlockedIncrement(&dlapi.posts);
    return PostMessageW(hwnd, message, wParam, lParam);
}

HRESULT WINAPI DlapiCoInitializeEx(LPVOID reserved, DWORD model)
{
    return dlapi.failCom ? E_FAIL : CoInitializeEx(reserved, model);
}

HRESULT WINAPI DlapiStrRetToBuf(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR buffer, UINT count)
{
    if (dlapi.failDisplayConversion) {
        if (value->uType == STRRET_WSTR) { CoTaskMemFree(value->pOleStr); }
        return E_FAIL;
    }
    return StrRetToBufW(value, pidl, buffer, count);
}

HRESULT WINAPI DlapiStrRetToStr(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR* text)
{
    if (dlapi.failDisplayConversion) {
        if (value->uType == STRRET_WSTR) { CoTaskMemFree(value->pOleStr); }
        *text = nullptr;
        return E_FAIL;
    }
    return StrRetToStrW(value, pidl, text);
}

HRESULT WINAPI DlapiGetDataFromIDList(IShellFolder* folder, PCUITEMID_CHILD pidl, int format, void* data, int size)
{
    if (dlapi.failFindData) {
        std::memset(data, 0xFF, static_cast<size_t>(size));
        return E_FAIL;
    }
    return SHGetDataFromIDListW(folder, pidl, format, data, size);
}

DWORD_PTR WINAPI DlapiGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags)
{
    if (flags & SHGFI_PIDL) {
        if (flags & SHGFI_USEFILEATTRIBUTES) { InterlockedExchange(&dlapi.invalidPidlFlags, TRUE); }
        InterlockedIncrement(&dlapi.pidlIconCalls);
    }
    return SHGetFileInfoW(path, attributes, info, size, flags);
}

HRESULT WINAPI DlapiBindToParent(PCIDLIST_ABSOLUTE, REFIID, void** parent, PCUITEMID_CHILD* child)
{
    *parent = nullptr;
    *child = nullptr;
    return E_NOINTERFACE;
}
