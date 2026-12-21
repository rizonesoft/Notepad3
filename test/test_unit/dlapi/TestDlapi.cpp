#include "DlapiFakes.h"
#include "Allocation.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <commctrl.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <cstring>
#include <string>

namespace {

// A shell folder whose display names fail or exceed the longest path.
class FakeFolder final : public IShellFolder {
public:
    explicit FakeFolder(bool oversized) : oversized(oversized) {}
    STDMETHODIMP QueryInterface(REFIID, void** object) override { *object = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return 1; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP ParseDisplayName(HWND, IBindCtx*, LPWSTR, ULONG*, PIDLIST_RELATIVE*, ULONG*) override { return E_NOTIMPL; }
    STDMETHODIMP EnumObjects(HWND, SHCONTF, IEnumIDList**) override { return E_NOTIMPL; }
    STDMETHODIMP BindToObject(PCUIDLIST_RELATIVE, IBindCtx*, REFIID, void**) override { return E_NOTIMPL; }
    STDMETHODIMP BindToStorage(PCUIDLIST_RELATIVE, IBindCtx*, REFIID, void**) override { return E_NOTIMPL; }
    STDMETHODIMP CompareIDs(LPARAM, PCUIDLIST_RELATIVE, PCUIDLIST_RELATIVE) override { return E_NOTIMPL; }
    STDMETHODIMP CreateViewObject(HWND, REFIID, void**) override { return E_NOTIMPL; }
    STDMETHODIMP GetAttributesOf(UINT, PCUITEMID_CHILD_ARRAY, SFGAOF*) override { return E_NOTIMPL; }
    STDMETHODIMP GetUIObjectOf(HWND, UINT, PCUITEMID_CHILD_ARRAY, REFIID, UINT*, void**) override { return E_NOTIMPL; }
    STDMETHODIMP SetNameOf(HWND, PCUITEMID_CHILD, LPCWSTR, SHGDNF, PITEMID_CHILD*) override { return E_NOTIMPL; }
    STDMETHODIMP GetDisplayNameOf(PCUITEMID_CHILD, SHGDNF, STRRET* name) override
    {
        if (!oversized) { return E_FAIL; }
        name->uType = STRRET_WSTR;
        name->pOleStr = static_cast<LPWSTR>(CoTaskMemAlloc((PATHLONG_MAX_CCH + 1) * sizeof(WCHAR)));
        if (!name->pOleStr) { return E_OUTOFMEMORY; }
        wmemset(name->pOleStr, L'x', PATHLONG_MAX_CCH);
        name->pOleStr[PATHLONG_MAX_CCH] = L'\0';
        return S_OK;
    }

private:
    bool oversized;
};

struct Com {
    Com() { REQUIRE(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))); }
    ~Com() { CoUninitialize(); }
};

std::wstring ExecutablePath()
{
    WCHAR path[MAX_PATH];
    DWORD const length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    REQUIRE((length > 0 && length < ARRAYSIZE(path)));
    return path;
}

std::wstring ExecutableDirectory()
{
    std::wstring path = ExecutablePath();
    path.resize(path.find_last_of(L'\\'));
    return path;
}

void PumpPostedMessages()
{
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { DispatchMessageW(&msg); }
}

// Pumps messages until done() holds, for at most five seconds.
template <typename Done>
bool PumpUntil(Done done)
{
    ULONGLONG const deadline = GetTickCount64() + 5000;
    while (!done()) {
        if (GetTickCount64() >= deadline) { return false; }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
        PumpPostedMessages();
    }
    return true;
}

LRESULT CALLBACK ParentProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NOTIFY) {
        auto* const header = reinterpret_cast<NMHDR*>(lParam);
        if (GetPropW(header->hwndFrom, L"DirListData")) {
            if (header->code == LVN_DELETEITEM) { DirList_DeleteItem(header->hwndFrom, lParam); }
            if (header->code == LVN_GETDISPINFO) { DirList_GetDispInfo(header->hwndFrom, lParam, false); }
        }
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// A report list view in a message-only parent that forwards the directory list's notifications.
class ListWindow {
public:
    ListWindow()
    {
        INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
        REQUIRE(InitCommonControlsEx(&controls));
        WNDCLASSW cls = {};
        cls.lpfnWndProc = ParentProc;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.lpszClassName = L"Notepad3DirListTest";
        REQUIRE(RegisterClassW(&cls));
        parent = CreateWindowExW(0, cls.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, cls.hInstance, nullptr);
        REQUIRE(parent);
        list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT, 0, 0, 100, 100, parent, nullptr, cls.hInstance, nullptr);
        REQUIRE(list);
    }
    ~ListWindow()
    {
        DestroyWindow(parent);
        UnregisterClassW(L"Notepad3DirListTest", GetModuleHandleW(nullptr));
    }
    ListWindow(const ListWindow&) = delete;
    ListWindow& operator=(const ListWindow&) = delete;

    HWND parent = nullptr;
    HWND list = nullptr;
};

// The data DirList_Init stores in the DirListData property.
struct DirListData {
    UINT cbidl;
    PIDLIST_ABSOLUTE pidl;
    LPSHELLFOLDER folder;
};

std::wstring PidlPath(PCIDLIST_ABSOLUTE pidl)
{
    WCHAR path[MAX_PATH] = L"";
    CHECK(SHGetPathFromIDListW(pidl, path));
    return path;
}

struct IconInput {
    HANDLE entered;
    HANDLE proceed;
    HANDLE released;
    int icon;
};

void LookupIcon(void* input, bool, LVITEMW* result)
{
    auto* const job = static_cast<IconInput*>(input);
    if (job->entered) { SetEvent(job->entered); }
    if (job->proceed && WaitForSingleObject(job->proceed, 5000) != WAIT_OBJECT_0) { return; }
    result->mask = LVIF_IMAGE;
    result->iImage = job->icon;
}

void LookupIconWithFailedPost(void* input, bool noFadeHidden, LVITEMW* result)
{
    LookupIcon(input, noFadeHidden, result);
    InterlockedExchange(&dlapi.failIconPostThread, static_cast<LONG>(GetCurrentThreadId()));
}

void ReleaseIcon(void* input)
{
    auto* const job = static_cast<IconInput*>(input);
    if (job->released) { SetEvent(job->released); }
}

int IconAt(HWND list, int index)
{
    LVITEMW item = {};
    item.mask = LVIF_IMAGE;
    item.iItem = index;
    return ListView_GetItem(list, &item) ? item.iImage : -1;
}

// The fake SHBindToParent leaves the worker the lookup by item ID list, which this repeats for each row.
bool EveryRowHasItsIcon(HWND list, const DirListData* data)
{
    int const count = ListView_GetItemCount(list);
    for (int row = 0; row < count; ++row) {
        LVITEMW item = {};
        item.mask = LVIF_PARAM | LVIF_IMAGE;
        item.iItem = row;
        if (!ListView_GetItem(list, &item)) { return false; }
        PIDLIST_ABSOLUTE const absolute = IL_Create(data->pidl, data->cbidl, reinterpret_cast<LV_ITEMDATA*>(item.lParam)->pidl, 0);
        SHFILEINFOW info = {};
        bool const found = SHGetFileInfoW(reinterpret_cast<LPCWSTR>(absolute), 0, &info, sizeof(info),
                                          SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON) != 0;
        CoTaskMemFree(absolute);
        if (found && item.iImage != info.iIcon) { return false; }
    }
    return true;
}

LRESULT CALLBACK CancelWhileApplying(HWND list, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR data)
{
    if (message == LVM_SETITEMW) {
        *reinterpret_cast<bool*>(data) = true;
        ListIconTask_Cancel(list);
    }
    return DefSubclassProc(list, message, wParam, lParam);
}

void CheckShellItem(const std::wstring& path, bool directory)
{
    CAPTURE(path);
    PIDLIST_ABSOLUTE absolute = nullptr;
    REQUIRE(SUCCEEDED(SHParseDisplayName(path.c_str(), nullptr, &absolute, 0, nullptr)));
    IShellFolder* parent = nullptr;
    PCUITEMID_CHILD child = nullptr;
    // child points into absolute.
    HRESULT const bound = SHBindToParent(absolute, IID_IShellFolder, reinterpret_cast<void**>(&parent), &child);
    if (FAILED(bound)) { CoTaskMemFree(absolute); }
    REQUIRE(SUCCEEDED(bound));

    WCHAR display[MAX_PATH] = L"";
    CHECK(IL_GetDisplayName(parent, child, SHGDN_FORPARSING, display, ARRAYSIZE(display)));
    CHECK(display == path);
    dlapi.failDisplayConversion = true;
    CHECK_FALSE(IL_GetDisplayName(parent, child, SHGDN_FORPARSING, display, ARRAYSIZE(display)));
    dlapi.failDisplayConversion = false;

    LV_ITEMDATA listItem = { const_cast<PITEMID_CHILD>(child), parent };
    DLITEM selected = { DLI_ALL, {}, {}, DLE_NONE };
    dlapi.item = &listItem;
    CHECK(DirList_GetItem(itemList, 0, &selected) == 0);
    CHECK(selected.szFileName == path);
    CHECK_FALSE(selected.szDisplayName.empty());
    CHECK(selected.ntype == (directory ? DLE_DIR : DLE_FILE));
    dlapi.failDisplayConversion = true;
    CHECK(DirList_GetItem(itemList, 0, &selected) == -1);
    CHECK(selected.ntype == DLE_NONE);
    selected.mask = DLI_DISPNAME;
    CHECK(DirList_GetItem(itemList, 0, &selected) == 0);
    CHECK(selected.szDisplayName.empty());
    dlapi.failDisplayConversion = false;
    dlapi.item = nullptr;

    DL_FILTER filter;
    DirList_CreateFilter(&filter, L"*.txt;*.exe", false);
    REQUIRE(filter.nCount == 2);
    CHECK(std::wstring(filter.pFilter[0]) == L"*.txt");
    CHECK(std::wstring(filter.pFilter[1]) == L"*.exe");
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, L"*.txt;*.exe", true);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    DirList_CreateFilter(&filter, L"*.txt", false);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    DirList_CreateFilter(&filter, L"*.txt", true);
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, L"*.*", false);
    CHECK(filter.nCount == 0);
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, L"*.*", true);
    CHECK(filter.nCount == 0);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    dlapi.failFindData = true;
    DirList_CreateFilter(&filter, L"*.*", false);
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, L"*.txt;*.exe", false);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    DirList_CreateFilter(&filter, L"*.txt", true);
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, L"*.*", true);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    dlapi.failFindData = false;
    DirList_CreateFilter(&filter, nullptr, false);
    CHECK(DirList_MatchFilter(parent, child, &filter));
    DirList_CreateFilter(&filter, nullptr, true);
    CHECK(DirList_MatchFilter(parent, child, &filter) == directory);
    parent->Release();
    CoTaskMemFree(absolute);
}

}

TEST_CASE("A display name fails with its folder; an item's name is not cut to a buffer", "[dlapi][items]")
{
    ResetDlapiFakes();
    FakeFolder failing(false);
    WCHAR name[16] = L"";
    CHECK_FALSE(IL_GetDisplayName(&failing, nullptr, SHGDN_FORPARSING, name, ARRAYSIZE(name)));
    std::wstring text;
    CHECK_FALSE(IL_GetDisplayName(&failing, nullptr, SHGDN_FORPARSING, text));

    FakeFolder oversized(true);
    LV_ITEMDATA item = { nullptr, &oversized };
    DLITEM selected = { DLI_FILENAME, {}, {}, DLE_NONE };
    dlapi.item = &item;
    CHECK(DirList_GetItem(itemList, 0, &selected) == 0);
    CHECK(selected.szFileName == std::wstring(PATHLONG_MAX_CCH, L'x'));
}

TEST_CASE("A filter spec is cut to its buffer, and no spec leaves no filter", "[dlapi][items]")
{
    DL_FILTER filter;
    std::wstring const spec = L"*.a;" + std::wstring(DL_FILTER_BUFSIZE, L'b');
    DirList_CreateFilter(&filter, spec.c_str(), false);
    REQUIRE(filter.nCount == 2);
    CHECK(std::wstring(filter.pFilter[0]) == L"*.a");
    CHECK(std::wstring(filter.pFilter[1]) == std::wstring(DL_FILTER_BUFSIZE - 1 - 4, L'b'));

    DirList_CreateFilter(&filter, nullptr, true);
    CHECK(filter.nCount == 0);
    CHECK(filter.bExcludeFilter);
    CHECK(filter.tFilterBuf[0] == L'\0');
}

TEST_CASE("Item ID lists are measured and combined", "[dlapi][items]")
{
    unsigned char first[] = { 4, 0, 0x11, 0x22, 0, 0 };
    unsigned char second[] = { 4, 0, 0x33, 0x44, 0, 0 };
    CHECK(IL_GetSize(nullptr) == 0);
    CHECK(IL_GetSize(reinterpret_cast<LPCITEMIDLIST>(first)) == 4);
    CHECK(IL_Create(nullptr, 0, nullptr, 0) == nullptr);

    PIDLIST_ABSOLUTE const copy = IL_Create(nullptr, 0, reinterpret_cast<PCUIDLIST_RELATIVE>(second), 0);
    REQUIRE(copy);
    CHECK(IL_GetSize(copy) == 4);
    CHECK(std::memcmp(copy, second, sizeof(second)) == 0);
    CoTaskMemFree(copy);

    PIDLIST_ABSOLUTE const combined = IL_Create(reinterpret_cast<PCIDLIST_ABSOLUTE>(first), 0,
                                                reinterpret_cast<PCUIDLIST_RELATIVE>(second), 0);
    REQUIRE(combined);
    CHECK(IL_GetSize(combined) == 8);
    const unsigned char expected[] = { 4, 0, 0x11, 0x22, 4, 0, 0x33, 0x44, 0, 0 };
    CHECK(std::memcmp(combined, expected, sizeof(expected)) == 0);
    CoTaskMemFree(combined);
}

TEST_CASE("A shell item has its parsing name, its type and the filter's verdict", "[dlapi][items]")
{
    ResetDlapiFakes();
    Com com;
    CheckShellItem(ExecutablePath(), false);
    CheckShellItem(ExecutableDirectory(), true);
}

TEST_CASE("A directory list frees its data and items on every failure", "[dlapi][list]")
{
    ResetDlapiFakes();
    Com com;
    std::wstring const directory = ExecutableDirectory();
    int const live = LiveNothrowAllocations();

    failNothrowAllocation = true;
    CHECK_FALSE(DirList_Init(windowlessList, nullptr));
    failNothrowAllocation = false;
    CHECK_FALSE(dlapi.property);
    dlapi.failProperty = true;
    CHECK_FALSE(DirList_Init(windowlessList, nullptr));
    dlapi.failProperty = false;
    CHECK_FALSE(dlapi.property);
    CHECK(LiveNothrowAllocations() == live);

    REQUIRE(DirList_Init(windowlessList, nullptr));
    std::wstring const parent = directory.substr(0, directory.find_last_of(L'\\'));
    dlapi.nestedDirectory = parent.c_str();
    CHECK(DirList_Fill(windowlessList, directory.c_str(), 0, nullptr, false, false, DS_NAME, false) >= 0);
    CHECK(dlapi.nestedResult >= 0);
    auto* const data = static_cast<DirListData*>(dlapi.property);
    REQUIRE(data);
    REQUIRE(data->pidl);
    CHECK(_wcsicmp(PidlPath(data->pidl).c_str(), directory.c_str()) == 0);

    dlapi.failInsert = true;
    CHECK(DirList_Fill(windowlessList, directory.c_str(), SHCONTF_NONFOLDERS, nullptr, false, false, DS_NAME, false) >= 0);
    dlapi.failInsert = false;
    CHECK(dlapi.failedInserts > 0);
    CHECK(dlapi.freedFailedItems == dlapi.failedInserts);
    CHECK(dlapi.freedFailedPidls == dlapi.failedInserts);
    dlapi.countFrees = true;
    CHECK(DirList_Fill(windowlessList, directory.c_str(), SHCONTF_NONFOLDERS, L"*.notepad3-no-such-extension",
                       false, false, DS_NAME, false) >= 0);
    dlapi.countFrees = false;
    CHECK(dlapi.frees > dlapi.failedInserts);
    DirList_Destroy(windowlessList);
    CHECK_FALSE(dlapi.property);
    CHECK(LiveNothrowAllocations() == live);

    REQUIRE(DirList_Init(windowlessList, nullptr));
    dlapi.destroyDuringFill = true;
    CHECK(DirList_Fill(windowlessList, directory.c_str(), SHCONTF_NONFOLDERS, nullptr, false, false, DS_NAME, false) == -1);
    CHECK_FALSE(dlapi.destroyDuringFill);
    CHECK_FALSE(dlapi.property);
    CHECK(LiveNothrowAllocations() == live);
}

TEST_CASE("A directory list window keeps its folder and looks up icons by item ID", "[dlapi][list]")
{
    ResetDlapiFakes();
    Com com;
    ListWindow window;
    std::wstring const directory = ExecutableDirectory();

    REQUIRE(DirList_Init(window.list, L""));
    CHECK(DirList_Fill(window.list, directory.c_str(), SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, L"*.*", false, false, 0, false) >= 0);
    auto* const data = static_cast<DirListData*>(GetPropW(window.list, L"DirListData"));
    REQUIRE(data);
    CHECK(data->folder);
    REQUIRE(data->pidl);
    CHECK(data->cbidl == IL_GetSize(data->pidl));
    CHECK(_wcsicmp(PidlPath(data->pidl).c_str(), directory.c_str()) == 0);
    CHECK(ListView_GetItemCount(window.list) > 0);

    std::wstring longPath;
    CHECK(DirList_GetLongPathName(window.list, longPath));
    CHECK(_wcsicmp(longPath.c_str(), directory.c_str()) == 0);
    std::wstring const executable = ExecutablePath();
    CHECK(DirList_SelectItem(window.list, nullptr, executable.c_str()));
    DLITEM selected = { DLI_FILENAME, {}, {}, DLE_NONE };
    CHECK(DirList_GetItem(window.list, -1, &selected) >= 0);
    CHECK(_wcsicmp(selected.szFileName.c_str(), executable.c_str()) == 0);
    CHECK_FALSE(DirList_SelectItem(window.list, nullptr, L""));
    CHECK_FALSE(DirList_SelectItem(window.list, nullptr, (directory + L"\\notepad3-no-such-file.txt").c_str()));

    DirList_StartIconThread(window.list);
    CHECK(PumpUntil([] { return InterlockedCompareExchange(&dlapi.pidlIconCalls, 0, 0) > 0; }));
    CHECK_FALSE(InterlockedCompareExchange(&dlapi.invalidPidlFlags, 0, 0));
    ListView_DeleteAllItems(window.list);
    DirList_Destroy(window.list);
}

TEST_CASE("Rows sorted while their icons load get their own icons", "[dlapi][list]")
{
    ResetDlapiFakes();
    Com com;
    ListWindow window;
    REQUIRE(DirList_Init(window.list, L""));
    REQUIRE(DirList_Fill(window.list, ExecutableDirectory().c_str(), SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, nullptr, false, false,
                         DS_NAME, false) > 1);
    auto* const data = static_cast<DirListData*>(GetPropW(window.list, L"DirListData"));
    REQUIRE(data);

    DirList_StartIconThread(window.list);
    CHECK(DirList_Sort(window.list, DS_NAME, true)); // no message was pumped: no icon is applied yet
    CHECK(PumpUntil([&] { return EveryRowHasItsIcon(window.list, data); }));
    ListView_DeleteAllItems(window.list);
    DirList_Destroy(window.list);
}

TEST_CASE("Icons apply asynchronously until their task is cancelled or the list is destroyed", "[dlapi][icons]")
{
    ResetDlapiFakes();
    ListWindow window;
    HWND const list = window.list;
    LVITEMW item = {};
    item.mask = LVIF_IMAGE;
    item.iImage = 4;
    REQUIRE(ListView_InsertItem(list, &item) == 0);

    SECTION("A failed post still applies the icon")
    {
        IconInput only = { nullptr, nullptr, nullptr, 8 };
        ListIconTask* const task = ListIconTask_Create(list, true, LookupIconWithFailedPost, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 0, &only);
        ListIconTask_Start(task);
        CHECK(PumpUntil([&] { return IconAt(list, 0) == 8; }));
        CHECK(InterlockedCompareExchange(&dlapi.failedIconPosts, 0, 0) == 1);
        ListIconTask_Cancel(list);
    }

    item.iItem = 1;
    REQUIRE(ListView_InsertItem(list, &item) == 1);
    IconInput early = { nullptr, nullptr, nullptr, 9 };
    IconInput slow = { CreateEventW(nullptr, TRUE, FALSE, nullptr), CreateEventW(nullptr, TRUE, FALSE, nullptr),
                       CreateEventW(nullptr, TRUE, FALSE, nullptr), 10 };
    REQUIRE((slow.entered && slow.proceed && slow.released));

    SECTION("A cancelled task applies nothing and releases its input only when its lookup returns")
    {
        IconInput fresh = { nullptr, nullptr, CreateEventW(nullptr, TRUE, FALSE, nullptr), 11 };
        REQUIRE(fresh.released);
        ListIconTask* task = ListIconTask_Create(list, true, LookupIcon, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 0, &early);
        ListIconTask_SetInput(task, 1, &slow);
        ListIconTask_Start(task);
        REQUIRE(WaitForSingleObject(slow.entered, 5000) == WAIT_OBJECT_0);
        ListIconTask_Cancel(list);
        CHECK(WaitForSingleObject(slow.released, 0) == WAIT_TIMEOUT);

        task = ListIconTask_Create(list, true, LookupIcon, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 1, &fresh);
        ListIconTask_Start(task);
        CHECK(PumpUntil([&] { return IconAt(list, 1) == 11; }));
        CHECK(IconAt(list, 0) == 4);
        ListIconTask_Cancel(list);
        CHECK(WaitForSingleObject(fresh.released, 5000) == WAIT_OBJECT_0);
        CloseHandle(fresh.released);
        SetEvent(slow.proceed);
        CHECK(WaitForSingleObject(slow.released, 5000) == WAIT_OBJECT_0);
    }

    SECTION("Cancelling while an icon is applied keeps that icon")
    {
        bool reentered = false;
        REQUIRE(SetWindowSubclass(list, CancelWhileApplying, 0, reinterpret_cast<DWORD_PTR>(&reentered)));
        ListIconTask* const task = ListIconTask_Create(list, true, LookupIcon, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 0, &early);
        ListIconTask_Start(task);
        CHECK(PumpUntil([&] { return reentered; }));
        CHECK(IconAt(list, 0) == 9);
        CHECK(RemoveWindowSubclass(list, CancelWhileApplying, 0));
    }

    SECTION("A worker without COM looks up nothing and still releases the inputs")
    {
        dlapi.failCom = true;
        ListIconTask* const task = ListIconTask_Create(list, true, LookupIcon, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 1, &slow);
        ListIconTask_Start(task);
        CHECK(PumpUntil([] { return InterlockedCompareExchange(&dlapi.posts, 0, 0) > 0; }));
        ListIconTask_Cancel(list);
        CHECK(WaitForSingleObject(slow.released, 5000) == WAIT_OBJECT_0);
        CHECK(WaitForSingleObject(slow.entered, 0) == WAIT_TIMEOUT);
        CHECK(IconAt(list, 1) == 4);
    }

    SECTION("Destroying the list releases the input only when its lookup returns")
    {
        ListIconTask* const task = ListIconTask_Create(list, true, LookupIcon, ReleaseIcon);
        REQUIRE(task);
        ListIconTask_SetInput(task, 1, &slow);
        ListIconTask_Start(task);
        REQUIRE(WaitForSingleObject(slow.entered, 5000) == WAIT_OBJECT_0);
        CHECK(DestroyWindow(list));
        CHECK(WaitForSingleObject(slow.released, 0) == WAIT_TIMEOUT);
        SetEvent(slow.proceed);
        CHECK(WaitForSingleObject(slow.released, 5000) == WAIT_OBJECT_0);
    }

    CloseHandle(slow.entered);
    CloseHandle(slow.proceed);
    CloseHandle(slow.released);
}
