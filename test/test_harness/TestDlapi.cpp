#define CINTERFACE
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <new>
#include "Helpers.h"
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>

#include "PathLib.h"
#include "Dlapi.h"

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ExitProcess(1); } } while (0)
static volatile LONG pidlIconCalls;
static volatile LONG invalidPidlFlags;
static volatile LONG failIconPostThread;
static volatile LONG failedIconPosts;
static bool failDisplayConversion;
static LV_ITEMDATA* fakeListItem;
static HANDLE fakeProperty;
static bool failProperty;
static bool failNothrowNew;
static LPCWSTR nestedDirectory;
static int nestedResult;
static SRWLOCK nothrowLock = SRWLOCK_INIT;
static void* liveNothrow[16];
static int liveNothrowCount;
static bool failInsert;
static int failedInserts;
static int freedFailedItems;
static int freedFailedPidls;
static void* failedItem;
static void* failedPidl;
static bool countRejectedFrees;
static int rejectedFrees;
static bool destroyDuringFill;

void DiagLog(const wchar_t* format, ...) { (void)format; }
void FatalTerminateHandler() noexcept {}

HANDLE WINAPI TestDlapiGetProp(HWND hwnd, LPCWSTR name)
{
    return hwnd == (HWND)(UINT_PTR)2 ? fakeProperty : GetPropW(hwnd, name);
}

BOOL WINAPI TestDlapiSetProp(HWND hwnd, LPCWSTR name, HANDLE value)
{
    if (hwnd != (HWND)(UINT_PTR)2) return SetPropW(hwnd, name, value);
    if (failProperty) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    fakeProperty = value;
    return TRUE;
}

HANDLE WINAPI TestDlapiRemoveProp(HWND hwnd, LPCWSTR name)
{
    if (hwnd != (HWND)(UINT_PTR)2) return RemovePropW(hwnd, name);
    HANDLE value = fakeProperty;
    fakeProperty = NULL;
    return value;
}

// Dlapi allocates with nothrow new; these track its blocks until delete.
void* operator new(size_t size, const std::nothrow_t&) noexcept
{
    if (failNothrowNew) return NULL;
    void* p = malloc(size ? size : 1);
    if (!p) return NULL;
    AcquireSRWLockExclusive(&nothrowLock);
    REQUIRE(liveNothrowCount < (int)ARRAYSIZE(liveNothrow));
    liveNothrow[liveNothrowCount++] = p;
    ReleaseSRWLockExclusive(&nothrowLock);
    return p;
}
void* operator new[](size_t size, const std::nothrow_t& tag) noexcept { return operator new(size, tag); }
void* operator new(size_t size)
{
    if (void* p = malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](size_t size) { return operator new(size); }
void operator delete(void* p) noexcept
{
    AcquireSRWLockExclusive(&nothrowLock);
    for (int i = 0; i < liveNothrowCount; ++i) {
        if (liveNothrow[i] == p) { liveNothrow[i] = liveNothrow[--liveNothrowCount]; break; }
    }
    ReleaseSRWLockExclusive(&nothrowLock);
    free(p);
}
void operator delete(void* p, size_t) noexcept { operator delete(p); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, size_t) noexcept { operator delete(p); }

static int LiveNothrowCount()
{
    AcquireSRWLockShared(&nothrowLock);
    int const count = liveNothrowCount;
    ReleaseSRWLockShared(&nothrowLock);
    return count;
}

void WINAPI TestDlapiCoTaskMemFree(LPVOID value)
{
    if (value && countRejectedFrees) ++rejectedFrees;
    if (value && value == failedItem) { ++freedFailedItems; failedItem = NULL; }
    if (value && value == failedPidl) { ++freedFailedPidls; failedPidl = NULL; }
    CoTaskMemFree(value);
}

static HRESULT STDMETHODCALLTYPE FailGetDisplayName(IShellFolder* folder, PCUITEMID_CHILD pidl, SHGDNF flags, STRRET* value)
{
    (void)folder;
    (void)pidl;
    (void)flags;
    (void)value;
    return E_FAIL;
}

static HRESULT STDMETHODCALLTYPE OversizedDisplayName(IShellFolder* folder, PCUITEMID_CHILD pidl, SHGDNF flags, STRRET* value)
{
    (void)folder;
    (void)pidl;
    (void)flags;
    value->uType = STRRET_WSTR;
    value->pOleStr = (LPWSTR)CoTaskMemAlloc((PATHLONG_MAX_CCH + 1) * sizeof(WCHAR));
    if (!value->pOleStr) return E_OUTOFMEMORY;
    wmemset(value->pOleStr, L'x', PATHLONG_MAX_CCH);
    value->pOleStr[PATHLONG_MAX_CCH] = L'\0';
    return S_OK;
}

LRESULT WINAPI TestDlapiSendMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (hwnd == (HWND)(UINT_PTR)2) {
        if (message == WM_SETREDRAW && !wParam && nestedDirectory) {
            LPCWSTR directory = nestedDirectory;
            nestedDirectory = NULL;
            nestedResult = DirList_Fill(hwnd, directory, 0, NULL, false, false, DS_NAME, false);
        }
        if (message == LVM_INSERTITEMW) {
            LVITEMW* item = (LVITEMW*)lParam;
            LV_ITEMDATA* data = (LV_ITEMDATA*)item->lParam;
            if (failInsert) {
                ++failedInserts;
                failedItem = data;
                failedPidl = data->pidl;
                return -1;
            }
            if (destroyDuringFill) {
                destroyDuringFill = false;
                DirList_Destroy(hwnd);
            }
            data->lpsf->lpVtbl->Release(data->lpsf);
            CoTaskMemFree(data->pidl);
            CoTaskMemFree(data);
            return 0;
        }
        return 0;
    }
    if (hwnd == (HWND)(UINT_PTR)1 && message == LVM_GETITEMW) {
        LVITEMW* item = (LVITEMW*)lParam;
        item->lParam = (LPARAM)fakeListItem;
        return TRUE;
    }
    return SendMessageW(hwnd, message, wParam, lParam);
}

HRESULT WINAPI TestDlapiStrRetToBuf(STRRET* value, PCUITEMID_CHILD pidl, LPWSTR buffer, UINT count)
{
    if (failDisplayConversion) {
        if (value->uType == STRRET_WSTR) CoTaskMemFree(value->pOleStr);
        return E_FAIL;
    }
    return StrRetToBufW(value, pidl, buffer, count);
}

DWORD_PTR WINAPI TestDlapiGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags)
{
    if (flags & SHGFI_PIDL) {
        if (flags & SHGFI_USEFILEATTRIBUTES) InterlockedExchange(&invalidPidlFlags, TRUE);
        InterlockedIncrement(&pidlIconCalls);
    }
    return SHGetFileInfoW(path, attributes, info, size, flags);
}

HRESULT WINAPI TestDlapiBindToParent(PCIDLIST_ABSOLUTE pidl, REFIID iid, void** parent, PCUITEMID_CHILD* child)
{
    (void)pidl;
    (void)iid;
    *parent = NULL;
    *child = NULL;
    return E_NOINTERFACE;
}

BOOL WINAPI TestDlapiPostMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    LONG const thread = (LONG)GetCurrentThreadId();
    if (InterlockedCompareExchange(&failIconPostThread, 0, thread) == thread) {
        InterlockedIncrement(&failedIconPosts);
        return FALSE;
    }
    return PostMessageW(hwnd, message, wParam, lParam);
}


typedef struct TestDirListData {
    UINT cbidl;
    PIDLIST_ABSOLUTE pidl;
    LPSHELLFOLDER folder;
} TestDirListData;

typedef struct IconInput {
    HANDLE entered;
    HANDLE proceed;
    HANDLE released;
    int icon;
} IconInput;

static void LookupTestIcon(void* input, bool noFadeHidden, LVITEMW* result)
{
    IconInput* job = (IconInput*)input;
    (void)noFadeHidden;
    if (job->entered) SetEvent(job->entered);
    if (job->proceed && WaitForSingleObject(job->proceed, 5000) != WAIT_OBJECT_0) return;
    result->mask = LVIF_IMAGE;
    result->iImage = job->icon;
}

static void LookupIconWithFailedPost(void* input, bool noFadeHidden, LVITEMW* result)
{
    LookupTestIcon(input, noFadeHidden, result);
    InterlockedExchange(&failIconPostThread, (LONG)GetCurrentThreadId());
}

static void ReleaseTestIcon(void* input)
{
    IconInput* job = (IconInput*)input;
    if (job->released) SetEvent(job->released);
}

static void PumpPostedMessages(void)
{
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
}

static int IconAt(HWND list, int index)
{
    LVITEMW item = { 0 };
    item.mask = LVIF_IMAGE;
    item.iItem = index;
    return ListView_GetItem(list, &item) ? item.iImage : -1;
}

static LRESULT CALLBACK CancelWhileApplying(HWND list, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data)
{
    (void)id;
    if (msg == LVM_SETITEMW) {
        *(bool*)data = true;
        ListIconTask_Cancel(list);
    }
    return DefSubclassProc(list, msg, wParam, lParam);
}

static void CheckAsyncIcons(HWND list)
{
    LVITEMW item = { 0 };
    item.mask = LVIF_IMAGE;
    item.iImage = 4;
    CHECK(ListView_InsertItem(list, &item) == 0);

    IconInput only = { NULL, NULL, NULL, 8 };
    ListIconTask* task = ListIconTask_Create(list, true, LookupIconWithFailedPost, ReleaseTestIcon);
    REQUIRE(task);
    ListIconTask_SetInput(task, 0, &only);
    ListIconTask_Start(task);
    ULONGLONG deadline = GetTickCount64() + 5000;
    do {
        PumpPostedMessages();
        if (IconAt(list, 0) == 8) break;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
    } while (GetTickCount64() < deadline);
    CHECK(IconAt(list, 0) == 8 && InterlockedCompareExchange(&failedIconPosts, 0, 0) == 1);
    CHECK(ListView_SetItem(list, &item));

    item.iItem = 1;
    CHECK(ListView_InsertItem(list, &item) == 1);
    IconInput early = { NULL, NULL, NULL, 9 };
    IconInput slow = { CreateEventW(NULL, TRUE, FALSE, NULL), CreateEventW(NULL, TRUE, FALSE, NULL),
                       CreateEventW(NULL, TRUE, FALSE, NULL), 10 };
    IconInput fresh = { NULL, NULL, CreateEventW(NULL, TRUE, FALSE, NULL), 11 };
    task = ListIconTask_Create(list, true, LookupTestIcon, ReleaseTestIcon);
    REQUIRE(task && slow.entered && slow.proceed && slow.released && fresh.released);
    ListIconTask_SetInput(task, 0, &early);
    ListIconTask_SetInput(task, 1, &slow);
    ListIconTask_Start(task);
    REQUIRE(WaitForSingleObject(slow.entered, 5000) == WAIT_OBJECT_0);
    ListIconTask_Cancel(list);
    CHECK(WaitForSingleObject(slow.released, 0) == WAIT_TIMEOUT);
    task = ListIconTask_Create(list, true, LookupTestIcon, ReleaseTestIcon);
    REQUIRE(task);
    ListIconTask_SetInput(task, 1, &fresh);
    ListIconTask_Start(task);
    deadline = GetTickCount64() + 5000;
    do {
        PumpPostedMessages();
        if (IconAt(list, 1) == 11) break;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
    } while (GetTickCount64() < deadline);
    CHECK(IconAt(list, 0) == 4 && IconAt(list, 1) == 11);
    ListIconTask_Cancel(list);
    REQUIRE(WaitForSingleObject(fresh.released, 5000) == WAIT_OBJECT_0);
    CloseHandle(fresh.released);
    SetEvent(slow.proceed);
    REQUIRE(WaitForSingleObject(slow.released, 5000) == WAIT_OBJECT_0);

    bool reentered = false;
    REQUIRE(SetWindowSubclass(list, CancelWhileApplying, 0, (DWORD_PTR)&reentered));
    task = ListIconTask_Create(list, true, LookupTestIcon, ReleaseTestIcon);
    REQUIRE(task);
    ListIconTask_SetInput(task, 0, &early);
    ListIconTask_Start(task);
    deadline = GetTickCount64() + 5000;
    while (!reentered && GetTickCount64() < deadline) {
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
        PumpPostedMessages();
    }
    CHECK(reentered && IconAt(list, 0) == 9);
    CHECK(RemoveWindowSubclass(list, CancelWhileApplying, 0));

    ResetEvent(slow.entered);
    ResetEvent(slow.proceed);
    ResetEvent(slow.released);
    task = ListIconTask_Create(list, true, LookupTestIcon, ReleaseTestIcon);
    REQUIRE(task);
    ListIconTask_SetInput(task, 1, &slow);
    ListIconTask_Start(task);
    REQUIRE(WaitForSingleObject(slow.entered, 5000) == WAIT_OBJECT_0);
    CHECK(DestroyWindow(list));
    CHECK(WaitForSingleObject(slow.released, 0) == WAIT_TIMEOUT);
    SetEvent(slow.proceed);
    REQUIRE(WaitForSingleObject(slow.released, 5000) == WAIT_OBJECT_0);
    CloseHandle(slow.entered);
    CloseHandle(slow.proceed);
    CloseHandle(slow.released);
}

static LRESULT CALLBACK TestWindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY) {
        NMHDR* header = (NMHDR*)lparam;
        if (GetPropW(header->hwndFrom, L"DirListData")) {
            if (header->code == LVN_DELETEITEM) DirList_DeleteItem(header->hwndFrom, lparam);
            if (header->code == LVN_GETDISPINFO) DirList_GetDispInfo(header->hwndFrom, lparam, false);
        }
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

static void CheckDirectoryPidl(LPCWSTR directory)
{
    INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
    CHECK(InitCommonControlsEx(&controls));
    WNDCLASSW cls = { 0 };
    cls.lpfnWndProc = TestWindowProc;
    cls.hInstance = GetModuleHandleW(NULL);
    cls.lpszClassName = L"Notepad3DirListTest";
    CHECK(RegisterClassW(&cls) != 0);
    HWND parent = CreateWindowExW(0, cls.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, cls.hInstance, NULL);
    CHECK(parent != NULL);
    if (!parent) return;
    HWND list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT, 0, 0, 100, 100, parent, NULL, cls.hInstance, NULL);
    CHECK(list != NULL);
    if (list) {
        {
            CHECK(DirList_Init(list, L""));
            CHECK(DirList_Fill(list, directory, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, L"*.*", false, false, 0, false) >= 0);
            TestDirListData* data = (TestDirListData*)GetPropW(list, L"DirListData");
            CHECK(data && data->folder && data->pidl && data->cbidl == IL_GetSize(data->pidl));
            if (data && data->pidl) {
                WCHAR actual[MAX_PATH];
                CHECK(SHGetPathFromIDListW(data->pidl, actual));
                CHECK(_wcsicmp(actual, directory) == 0);
            }
            CHECK(ListView_GetItemCount(list) > 0);
            DirList_StartIconThread(list);
            ULONGLONG deadline = GetTickCount64() + 5000;
            while (!InterlockedCompareExchange(&pidlIconCalls, 0, 0) && GetTickCount64() < deadline) {
                MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
                PumpPostedMessages();
            }
            CHECK(InterlockedCompareExchange(&pidlIconCalls, 0, 0) > 0);
            CHECK(!InterlockedCompareExchange(&invalidPidlFlags, 0, 0));
            ListView_DeleteAllItems(list);
            DirList_Destroy(list);
        }
        CheckAsyncIcons(list);
    }
    DestroyWindow(parent);
    UnregisterClassW(cls.lpszClassName, cls.hInstance);
}

static void CheckShellItem(LPCWSTR path, bool directory)
{
    PIDLIST_ABSOLUTE absolute = NULL;
    PCUITEMID_CHILD child = NULL;
    IShellFolder* parent = NULL;
    HRESULT hr = SHParseDisplayName(path, NULL, &absolute, 0, NULL);
    CHECK(SUCCEEDED(hr) && absolute);
    if (FAILED(hr) || !absolute) return;
    hr = SHBindToParent(absolute, IID_IShellFolder, (void**)&parent, &child);
    CHECK(SUCCEEDED(hr) && parent && child);
    if (SUCCEEDED(hr) && parent && child) {
        WCHAR display[MAX_PATH] = L"";
        bool displayResult = IL_GetDisplayName(parent, child, SHGDN_FORPARSING, display, ARRAYSIZE(display));
        CHECK(displayResult && wcscmp(display, path) == 0);
        failDisplayConversion = true;
        CHECK(!IL_GetDisplayName(parent, child, SHGDN_FORPARSING, display, ARRAYSIZE(display)));
        failDisplayConversion = false;

        LV_ITEMDATA listItem = { (PITEMID_CHILD)child, parent };
        WCHAR filename[PATHLONG_MAX_CCH] = L"";
        DLITEM selected = { DLI_FILENAME | DLI_TYPE, filename, NULL, DLE_NONE };
        fakeListItem = &listItem;
        CHECK(DirList_GetItem((HWND)(UINT_PTR)1, 0, &selected) == 0);
        CHECK(wcscmp(filename, path) == 0 && selected.ntype == (directory ? DLE_DIR : DLE_FILE));
        failDisplayConversion = true;
        CHECK(DirList_GetItem((HWND)(UINT_PTR)1, 0, &selected) == -1);
        CHECK(selected.ntype == DLE_NONE);
        failDisplayConversion = false;
        fakeListItem = NULL;

        DL_FILTER filter;
        DirList_CreateFilter(&filter, L"*.txt;*.exe", false);
        CHECK(filter.nCount == 2);
        CHECK(wcscmp(filter.pFilter[0], L"*.txt") == 0 && wcscmp(filter.pFilter[1], L"*.exe") == 0);
        CHECK(DirList_MatchFilter(parent, child, &filter));
        DirList_CreateFilter(&filter, L"*.txt;*.exe", true);
        CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
        DirList_CreateFilter(&filter, L"*.txt", false);
        CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
        DirList_CreateFilter(&filter, L"*.txt", true);
        CHECK(DirList_MatchFilter(parent, child, &filter));
        DirList_CreateFilter(&filter, L"*.*", false);
        CHECK(filter.nCount == 0 && DirList_MatchFilter(parent, child, &filter));
        DirList_CreateFilter(&filter, L"*.*", true);
        CHECK(filter.nCount == 0 && DirList_MatchFilter(parent, child, &filter) == directory);
        parent->lpVtbl->Release(parent);
    }
    CoTaskMemFree(absolute);
}

static void CheckWindowlessDirectoryList(LPCWSTR directory)
{
    HWND const list = (HWND)(UINT_PTR)2;
    failNothrowNew = true;
    CHECK(!DirList_Init(list, NULL) && !fakeProperty);
    failNothrowNew = false;
    failProperty = true;
    CHECK(!DirList_Init(list, NULL) && !fakeProperty);
    CHECK(LiveNothrowCount() == 0);
    failProperty = false;
    REQUIRE(DirList_Init(list, NULL));

    WCHAR parent[MAX_PATH];
    REQUIRE(SUCCEEDED(StringCchCopyW(parent, ARRAYSIZE(parent), directory)));
    REQUIRE(PathRemoveFileSpecW(parent));
    nestedDirectory = parent;
    nestedResult = -1;
    CHECK(DirList_Fill(list, directory, 0, NULL, false, false, DS_NAME, false) >= 0);
    CHECK(nestedResult >= 0);
    TestDirListData* data = (TestDirListData*)fakeProperty;
    WCHAR actual[MAX_PATH] = L"";
    CHECK(data && data->pidl && SHGetPathFromIDListW(data->pidl, actual));
    CHECK(_wcsicmp(actual, directory) == 0);

    failInsert = true;
    CHECK(DirList_Fill(list, directory, SHCONTF_NONFOLDERS, NULL, false, false, DS_NAME, false) >= 0);
    failInsert = false;
    CHECK(failedInserts > 0);
    CHECK(freedFailedItems == failedInserts && freedFailedPidls == failedInserts);
    countRejectedFrees = true;
    CHECK(DirList_Fill(list, directory, SHCONTF_NONFOLDERS, L"*.notepad3-no-such-extension", false, false, DS_NAME, false) >= 0);
    countRejectedFrees = false;
    CHECK(rejectedFrees > failedInserts);
    DirList_Destroy(list);
    CHECK(!fakeProperty && LiveNothrowCount() == 0);

    REQUIRE(DirList_Init(list, NULL));
    destroyDuringFill = true;
    CHECK(DirList_Fill(list, directory, SHCONTF_NONFOLDERS, NULL, false, false, DS_NAME, false) == -1);
    CHECK(!destroyDuringFill && !fakeProperty && LiveNothrowCount() == 0);
}

int main(int argc, char** argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--windowless") != 0)) return 2;
    IShellFolderVtbl failedVtbl = { 0 };
    failedVtbl.GetDisplayNameOf = FailGetDisplayName;
    IShellFolder failedFolder = { &failedVtbl };
    WCHAR failedName[16] = L"";
    CHECK(!IL_GetDisplayName(&failedFolder, NULL, SHGDN_FORPARSING, failedName, ARRAYSIZE(failedName)));

    IShellFolderVtbl oversizedVtbl = { 0 };
    oversizedVtbl.GetDisplayNameOf = OversizedDisplayName;
    IShellFolder oversizedFolder = { &oversizedVtbl };
    LV_ITEMDATA oversizedItem = { NULL, &oversizedFolder };
    WCHAR oversizedName[PATHLONG_MAX_CCH] = L"";
    DLITEM oversizedSelection = { DLI_FILENAME, oversizedName, NULL, DLE_NONE };
    fakeListItem = &oversizedItem;
    CHECK(DirList_GetItem((HWND)(UINT_PTR)1, 0, &oversizedSelection) == -1);
    fakeListItem = NULL;

    unsigned char first[] = { 4, 0, 0x11, 0x22, 0, 0 };
    unsigned char second[] = { 4, 0, 0x33, 0x44, 0, 0 };
    CHECK(IL_GetSize(NULL) == 0);
    CHECK(IL_GetSize((LPCITEMIDLIST)first) == 4);
    CHECK(IL_Create(NULL, 0, NULL, 0) == NULL);
    PIDLIST_ABSOLUTE copy = IL_Create(NULL, 0, (PCUIDLIST_RELATIVE)second, 0);
    CHECK(copy && IL_GetSize(copy) == 4);
    if (copy) {
        CHECK(memcmp(copy, second, sizeof(second)) == 0);
        CoTaskMemFree(copy);
    }
    PIDLIST_ABSOLUTE combined = IL_Create((PCIDLIST_ABSOLUTE)first, 0, (PCUIDLIST_RELATIVE)second, 0);
    CHECK(combined && IL_GetSize(combined) == 8);
    if (combined) {
        const unsigned char expected[] = { 4, 0, 0x11, 0x22, 4, 0, 0x33, 0x44, 0, 0 };
        CHECK(memcmp(combined, expected, sizeof(expected)) == 0);
        CoTaskMemFree(combined);
    }

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    CHECK(SUCCEEDED(hr));
    if (SUCCEEDED(hr)) {
        WCHAR executable[MAX_PATH];
        DWORD length = GetModuleFileNameW(NULL, executable, ARRAYSIZE(executable));
        CHECK(length > 0 && length < ARRAYSIZE(executable));
        if (length > 0 && length < ARRAYSIZE(executable)) {
            CheckShellItem(executable, false);
            CHECK(PathRemoveFileSpecW(executable));
            CheckShellItem(executable, true);
            CheckWindowlessDirectoryList(executable);
            if (argc == 1) CheckDirectoryPidl(executable);
        }
        CoUninitialize();
    }
    if (failures) return 1;
    puts("Dlapi tests passed.");
    return 0;
}
