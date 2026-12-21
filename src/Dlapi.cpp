// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Dlapi.c                                                                     *
*   Directory Listing APIs used in Notepad3 and MiniPath                      *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include "TargetVersion.h"

#include <windows.h>
#include <commctrl.h>
#include <process.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#pragma comment(lib, "pathcch")
#include <atomic>
#include <cstring>
#include <exception>
#include <memory>
#include <new>
#include <string>


#include "PathLib.h"
#include "Dlapi.h"

// MiniPath compiles this file too, so it includes no program's Helpers.h: each program's Helpers.cpp defines these.
void DiagLog(const wchar_t* fmt, ...);
void FatalTerminateHandler() noexcept;


struct ListIconEntry {
    void* input;
    LVITEMW result;
};

struct ListIconTask {
    HWND list;
    UINT_PTR id;
    int count;
    int applied;
    std::atomic<LONG> refs;
    std::atomic<bool> cancelled;
    std::atomic<int> ready;
    std::atomic<bool> posted;
    bool noFadeHidden;
    ListIconLookup lookup;
    ListIconFree release;
    std::unique_ptr<ListIconEntry[]> entries;
};

static constexpr UINT WM_LISTICONSREADY = WM_APP + 1;
static LRESULT CALLBACK ListIconSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data) noexcept;

static ListIconTask* ListIconTask_Current(HWND list)
{
    DWORD_PTR data = 0;
    return GetWindowSubclass(list, ListIconSubclass, 0, &data) ? reinterpret_cast<ListIconTask*>(data) : nullptr;
}

static void ListIconTask_Release(ListIconTask* task)
{
    if (--task->refs == 0) {
        for (int i = 0; i < task->count; ++i) {
            if (task->entries[i].input) {
                task->release(task->entries[i].input);
            }
        }
        delete task;
    }
}

void ListIconTask_Cancel(HWND list)
{
    ListIconTask* const task = ListIconTask_Current(list);
    if (task) {
        RemoveWindowSubclass(list, ListIconSubclass, 0);
        task->cancelled = true;
        ListIconTask_Release(task);
    }
}

static LRESULT CALLBACK ListIconSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR data) noexcept
{
    if (msg == WM_NCDESTROY) {
        ListIconTask_Cancel(hwnd);
    } else if (msg == WM_LISTICONSREADY) {
        auto* const task = reinterpret_cast<ListIconTask*>(data);
        if (wParam == task->id) {
            // Setting a row can notify the parent synchronously, including during teardown.
            ++task->refs;
            task->posted = false;
            int const ready = task->ready;
            while (task->applied < ready && ListIconTask_Current(hwnd) == task) {
                LVITEMW& item = task->entries[task->applied++].result;
                if (item.mask) {
                    ListView_SetItem(hwnd, &item);
                }
            }
            if (task->applied == task->count && ListIconTask_Current(hwnd) == task) {
                ListIconTask_Cancel(hwnd);
            }
            ListIconTask_Release(task);
        }
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

ListIconTask* ListIconTask_Create(HWND list, bool noFadeHidden, ListIconLookup lookup, ListIconFree release)
{
    auto const count = ListView_GetItemCount(list);
    if (count <= 0) { return nullptr; }
    auto* const task = new (std::nothrow) ListIconTask{};
    if (!task) { return nullptr; }
    if (static_cast<size_t>(count) <= SIZE_MAX / sizeof(ListIconEntry)) {
        task->entries.reset(new (std::nothrow) ListIconEntry[count]{});
    }
    if (!task->entries) {
        delete task;
        return nullptr;
    }
    task->list = list;
    task->count = count;
    task->refs = 1;
    task->noFadeHidden = noFadeHidden;
    task->lookup = lookup;
    task->release = release;
    return task;
}

void ListIconTask_SetInput(ListIconTask* task, int index, void* input)
{
    task->entries[index].input = input;
}

static unsigned int WINAPI ListIconTask_Run(LPVOID parameter) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    auto* const task = static_cast<ListIconTask*>(parameter);
    HRESULT const com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_SPEED_OVER_MEMORY);
    for (int i = 0; i < task->count && !task->cancelled; ++i) {
        ListIconEntry& entry = task->entries[i];
        if (SUCCEEDED(com) && entry.input) {
            task->lookup(entry.input, task->noFadeHidden, &entry.result);
            entry.result.iItem = i;
            task->release(entry.input);
            entry.input = nullptr;
        }
        if (task->cancelled) { break; }
        task->ready = i + 1;
        while (!task->cancelled && !task->posted.exchange(true)) {
            if (PostMessage(task->list, WM_LISTICONSREADY, task->id, 0)) { break; }
            task->posted = false;
            if (i + 1 < task->count) { break; }
            Sleep(100); // No later row can retry the final wakeup.
        }
    }
    if (SUCCEEDED(com)) {
        CoUninitialize();
    }
    ListIconTask_Release(task);
    return 0;
}

void ListIconTask_Start(ListIconTask* task)
{
    static std::atomic<ULONG> nextId;
    ListIconTask_Cancel(task->list);
    task->id = ++nextId;
    if (!SetWindowSubclass(task->list, ListIconSubclass, 0, reinterpret_cast<DWORD_PTR>(task))) {
        ListIconTask_Release(task);
        return;
    }
    ++task->refs;
    auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, ListIconTask_Run, task, 0, nullptr));
    if (thread) {
        CloseHandle(thread);
    } else {
        ListIconTask_Cancel(task->list);
        ListIconTask_Release(task);
    }
}

//==== DirList ================================================================

//==== DLDATA Structure =======================================================

struct DLDATA { // dl

    UINT cbidl;                // Size of pidl
    PIDLIST_ABSOLUTE pidl;     // Directory Id
    LPSHELLFOLDER lpsf;        // IShellFolder Interface to pidl
    int iDefIconFolder;        // Default Folder Icon
    int iDefIconFile;          // Default File Icon
    bool bNoFadeHidden;        // Flag passed from GetDispInfo()

};
using LPDLDATA = DLDATA*;


//==== Property Name ==========================================================

static const WCHAR *pDirListProp = L"DirListData";


//=============================================================================
//
//  DirList_Init()
//
//  Initializes the DLDATA structure and sets up the listview control
//
bool DirList_Init(HWND hwnd,LPCWSTR pszHeader)
{
    UNREFERENCED_PARAMETER(pszHeader);

    // Allocate DirListData Property
    auto lpdl = new (std::nothrow) DLDATA{};
    if (!lpdl) {
        SetLastError(ERROR_OUTOFMEMORY);
        return false;
    }
    if (!SetProp(hwnd, pDirListProp, reinterpret_cast<HANDLE>(lpdl))) {
        DWORD const error = GetLastError();
        delete lpdl;
        SetLastError(error ? error : ERROR_OUTOFMEMORY);
        return false;
    }
    // Add Imagelists
    SHFILEINFO shfi = {};
    auto hil = reinterpret_cast<HIMAGELIST>(SHGetFileInfo(L"C:\\", FILE_ATTRIBUTE_DIRECTORY, &shfi, sizeof(SHFILEINFO),
                                                SHGFI_SMALLICON | SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES));
    ListView_SetImageList(hwnd, hil, LVSIL_SMALL);
    hil = reinterpret_cast<HIMAGELIST>(SHGetFileInfo(L"C:\\", FILE_ATTRIBUTE_DIRECTORY, &shfi, sizeof(SHFILEINFO),
                                    SHGFI_LARGEICON | SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES));
    ListView_SetImageList(hwnd, hil, LVSIL_NORMAL);

    return true;
}


//=============================================================================
//
//  DirList_Destroy()
//
//  Free memory used by dl structure
//
bool DirList_Destroy(HWND hwnd)
{
    auto lpdl = static_cast<LPDLDATA>(RemoveProp(hwnd, pDirListProp));

    ListIconTask_Cancel(hwnd);
    if (!lpdl) { return false; }

    if (lpdl->pidl) {
        CoTaskMemFree(reinterpret_cast<LPVOID>(lpdl->pidl));
    }
    if (lpdl->lpsf) {
        lpdl->lpsf->Release();
    }
    delete lpdl;

    return false;
}


//=============================================================================
//
//  DirList_StartIconThread()
//
//  Start thread to extract file icons in the background
//
static void DirList_LookupIcon(void* input, bool noFadeHidden, LVITEMW* result);
static void DirList_FreeIconInput(void* input) { CoTaskMemFree(input); }

void DirList_StartIconThread(HWND hwnd)
{
    auto lpdl = static_cast<LPDLDATA>(GetProp(hwnd, pDirListProp));

    if (!lpdl || !lpdl->pidl) { return; }
    ListIconTask* const task = ListIconTask_Create(hwnd, lpdl->bNoFadeHidden, DirList_LookupIcon, DirList_FreeIconInput);
    if (!task) { return; }
    for (int i = 0; i < task->count; ++i) {
        LVITEMW item = { LVIF_PARAM, i };
        if (ListView_GetItem(hwnd, &item) && item.lParam) {
            auto* const data = reinterpret_cast<LPLV_ITEMDATA>(item.lParam);
            ListIconTask_SetInput(task, i, IL_Create(lpdl->pidl, lpdl->cbidl, data->pidl, 0));
        }
    }
    ListIconTask_Start(task);
}


//=============================================================================
//
//  DirList_Fill()
//
//  Snapshots a directory and displays the items in the listview control
//
int DirList_Fill(HWND hwnd,LPCWSTR lpszDir,DWORD grfFlags,LPCWSTR lpszFileSpec,
                 bool bExcludeFilter,bool bNoFadeHidden,
                 int iSortFlags,bool fSortRev)
{
    if (!lpszDir || !*lpszDir) {
        DiagLog(L"Directory list: empty directory\n");
        return -1;
    }
    std::wstring directory(lpszDir);

    auto lpdl = static_cast<LPDLDATA>(GetProp(hwnd, pDirListProp));
    ListIconTask_Cancel(hwnd);
    if (!lpdl) {
        DiagLog(L"Directory list: missing list state\n");
        return -1;
    }

    // Initialize default icons
    SHFILEINFO shfi = {};
    SHGetFileInfo(L"Icon",FILE_ATTRIBUTE_DIRECTORY,&shfi,sizeof(SHFILEINFO),
                  SHGFI_USEFILEATTRIBUTES | SHGFI_SMALLICON | SHGFI_SYSICONINDEX);
    // The fill loop uses the copies: the list, and with it lpdl, can be destroyed while filling.
    int const iDefIconFolder = shfi.iIcon;
    lpdl->iDefIconFolder = iDefIconFolder;

    SHGetFileInfo(L"Icon",FILE_ATTRIBUTE_NORMAL,&shfi,sizeof(SHFILEINFO),
                  SHGFI_USEFILEATTRIBUTES | SHGFI_SMALLICON | SHGFI_SYSICONINDEX);
    int const iDefIconFile = shfi.iIcon;
    lpdl->iDefIconFile = iDefIconFile;

    // Init ListView
    SendMessage(hwnd,WM_SETREDRAW,0,0);
    ListView_DeleteAllItems(hwnd);

    // Init Filter
    DL_FILTER dlf = {};
    DirList_CreateFilter(&dlf,lpszFileSpec,bExcludeFilter);

    // Init lvi
    LV_ITEM lvi = {};
    lvi.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    lvi.iItem = 0;
    lvi.iSubItem = 0;
    lvi.pszText = LPSTR_TEXTCALLBACK;
    lvi.cchTextMax = MAX_PATH;
    lvi.iImage = I_IMAGECALLBACK;

    // Get Desktop Folder
    LPSHELLFOLDER lpsf = nullptr;
    LPSHELLFOLDER lpsfDesktop = nullptr;
    PIDLIST_RELATIVE pidl = nullptr;
    if (NOERROR == SHGetDesktopFolder(&lpsfDesktop)) {

        // Convert wszDir into a pidl
        ULONG chParsed = 0;
        ULONG dwAttributes = 0;
        if (NOERROR == lpsfDesktop->ParseDisplayName(
                    hwnd,
                    nullptr,
                    directory.data(),
                    &chParsed,
                    &pidl,
                    &dwAttributes))

        {

            // Bind pidl to IShellFolder
            if (NOERROR == lpsfDesktop->BindToObject(
                        pidl,
                        nullptr,
                        IID_IShellFolder,
                        reinterpret_cast<void**>(&lpsf)))

            {

                // Create an Enumeration object for lpsf
                LPENUMIDLIST lpe = nullptr;
                if (NOERROR == lpsf->EnumObjects(
                            hwnd,
                            grfFlags,
                            &lpe))

                {

                    // Enumerate the contents of lpsf
                    PITEMID_CHILD pidlEntry = nullptr;
                    while (NOERROR == lpe->Next(
                                1,
                                &pidlEntry,
                                nullptr))

                    {
                        bool transferred = false;

                        // Add found item to the List
                        // Check if it's part of the Filesystem
                        dwAttributes = SFGAO_FILESYSTEM | SFGAO_FOLDER;

                        lpsf->GetAttributesOf(
                            1,
                            &pidlEntry,
                            &dwAttributes);

                        if (dwAttributes & SFGAO_FILESYSTEM) {

                            // Check if item matches specified filter
                            if (DirList_MatchFilter(lpsf,pidlEntry,&dlf)) {

                                auto lplvid = static_cast<LPLV_ITEMDATA>(CoTaskMemAlloc(sizeof(LV_ITEMDATA)));
                                if (lplvid) {
                                    lplvid->pidl = pidlEntry;
                                    lplvid->lpsf = lpsf;

                                    lpsf->AddRef();

                                    lvi.lParam = reinterpret_cast<LPARAM>(lplvid);

                                    // Setup default Icon - Folder or File
                                    lvi.iImage = (dwAttributes & SFGAO_FOLDER) ?
                                                 iDefIconFolder : iDefIconFile;

                                    if (ListView_InsertItem(hwnd, &lvi) >= 0) {
                                        transferred = true;
                                        lvi.iItem++;
                                    } else {
                                        lpsf->Release();
                                        CoTaskMemFree(lplvid);
                                    }
                                }
                            }

                        }

                        if (!transferred) {
                            CoTaskMemFree(pidlEntry);
                        }

                    } // IEnumIDList::Next()

                    lpe->Release();

                } // IShellFolder::EnumObjects()

            } // IShellFolder::BindToObject()

        } // IShellFolder::ParseDisplayName()

        lpsfDesktop->Release();

    } // SHGetDesktopFolder()

    // The Shell calls above can dispatch messages, and with them destroy the list.
    if (GetProp(hwnd, pDirListProp) != lpdl) {
        if (lpsf) {
            lpsf->Release();
        }
        CoTaskMemFree(pidl);
        DiagLog(L"Directory list: list destroyed while filling\n");
        return -1;
    }

    if (lpdl->pidl) {
        CoTaskMemFree(reinterpret_cast<LPVOID>(lpdl->pidl));
    }

    if (lpdl->lpsf) {
        lpdl->lpsf->Release();
    }

    // Set lpdl
    if (!lpsf && pidl) {
        CoTaskMemFree(pidl);
        pidl = nullptr;
    }
    lpdl->cbidl = IL_GetSize(pidl);
    lpdl->pidl = static_cast<PIDLIST_ABSOLUTE>(pidl); // parsed by the desktop folder, hence absolute
    lpdl->lpsf = lpsf;
    lpdl->bNoFadeHidden = bNoFadeHidden;

    // Set column width to fit window
    ListView_SetColumnWidth(hwnd,0,LVSCW_AUTOSIZE_USEHEADER);

    // Sort before display is updated
    DirList_Sort(hwnd,iSortFlags,fSortRev);

    // Redraw Listview
    SendMessage(hwnd,WM_SETREDRAW,1,0);

    // Return number of items in the control
    return (ListView_GetItemCount(hwnd));
}


//=============================================================================
//
//  DirList_LookupIcon()
//
static void DirList_LookupIcon(void* input, bool noFadeHidden, LVITEMW* result)
{
    auto const absolute = static_cast<PCIDLIST_ABSOLUTE>(input);
    PCUITEMID_CHILD child = nullptr;
    IShellFolder* folder = nullptr;
    if (SUCCEEDED(SHBindToParent(absolute, IID_IShellFolder, reinterpret_cast<void**>(&folder), &child))) {
        IShellIcon* icons = nullptr;
        if (SUCCEEDED(folder->QueryInterface(IID_IShellIcon, reinterpret_cast<void**>(&icons)))) {
            if (icons->GetIconOf(child, GIL_FORSHELL, &result->iImage) == S_OK) {
                result->mask |= LVIF_IMAGE;
            }
            icons->Release();
        }

        DWORD attributes = SFGAO_LINK | SFGAO_SHARE;
        if (SUCCEEDED(folder->GetAttributesOf(1, &child, &attributes))) {
            if (attributes & SFGAO_LINK) {
                result->state |= INDEXTOOVERLAYMASK(2);
            } else if (attributes & SFGAO_SHARE) {
                result->state |= INDEXTOOVERLAYMASK(1);
            }
        }
        if (!noFadeHidden) {
            WIN32_FIND_DATA fd;
            if (SUCCEEDED(SHGetDataFromIDList(folder, child, SHGDFIL_FINDDATA, &fd, sizeof(fd))) &&
                (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) {
                result->state |= LVIS_CUT;
            }
        }
        folder->Release();
    }
    if (!(result->mask & LVIF_IMAGE)) {
        SHFILEINFO info = {};
        if (SHGetFileInfo(reinterpret_cast<LPCWSTR>(absolute), 0, &info, sizeof(info),
                          SHGFI_PIDL | SHGFI_SYSICONINDEX | SHGFI_SMALLICON)) {
            result->iImage = info.iIcon;
            result->mask |= LVIF_IMAGE;
        }
    }
    result->mask |= LVIF_STATE;
    result->stateMask = LVIS_OVERLAYMASK | LVIS_CUT;
}


//=============================================================================
//
//  DirList_GetDispInfo()
//
//  Must be called in response to a WM_NOTIFY/LVN_GETDISPINFO message from
//  the listview control
//
bool DirList_GetDispInfo(HWND hwnd,LPARAM lParam,bool bNoFadeHidden)
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(bNoFadeHidden);

    LV_DISPINFO *lpdi = reinterpret_cast<LV_DISPINFO*>(lParam);

    auto lplvid = reinterpret_cast<LPLV_ITEMDATA>(lpdi->item.lParam);

    // SubItem 0 is handled only
    if (lpdi->item.iSubItem != 0) {
        return false;
    }

    // Text
    if (lpdi->item.mask & LVIF_TEXT)
        IL_GetDisplayName(lplvid->lpsf,lplvid->pidl,SHGDN_INFOLDER,
                          lpdi->item.pszText,lpdi->item.cchTextMax);

    // Set values
    lpdi->item.mask |= LVIF_DI_SETITEM;

    return true;
}


//=============================================================================
//
//  DirList_DeleteItem()
//
//  Must be called in response to a WM_NOTIFY/LVN_DELETEITEM message
//  from the control
//
bool DirList_DeleteItem(HWND hwnd,LPARAM lParam)
{
    if (!lParam) {
        return false;
    }

    auto lpnmlv = reinterpret_cast<LPNMLISTVIEW>(lParam);

    LV_ITEM lvi = {};
    lvi.iItem = lpnmlv->iItem;
    lvi.iSubItem = 0;
    lvi.mask = LVIF_PARAM;

    if (ListView_GetItem(hwnd,&lvi)) {
        // Free mem
        auto lplvid = reinterpret_cast<LPLV_ITEMDATA>(lvi.lParam);
        CoTaskMemFree(reinterpret_cast<LPVOID>(lplvid->pidl));
        lplvid->lpsf->Release();

        CoTaskMemFree(lplvid);

        return true;
    }
    return false;
}


//=============================================================================
//
//  DirList_CompareProc()
//
//  Compares two list items
//
int CALLBACK DirList_CompareProcFw(LPARAM lp1,LPARAM lp2,LPARAM lFlags) noexcept
{
    auto lplvid1 = reinterpret_cast<LPLV_ITEMDATA>(lp1);
    auto lplvid2 = reinterpret_cast<LPLV_ITEMDATA>(lp2);

    HRESULT hr = (lplvid1->lpsf->CompareIDs(lFlags,lplvid1->pidl,lplvid2->pidl));

    int result = static_cast<short>(SCODE_CODE(GetScode(hr)));

    if (result != 0 || lFlags == 0) {
        return result;
    }

    hr = (lplvid1->lpsf->CompareIDs(0,lplvid1->pidl,lplvid2->pidl));

    result = static_cast<short>(SCODE_CODE(GetScode(hr)));

    return result;
}

int CALLBACK DirList_CompareProcRw(LPARAM lp1,LPARAM lp2,LPARAM lFlags) noexcept
{
    auto lplvid1 = reinterpret_cast<LPLV_ITEMDATA>(lp1);
    auto lplvid2 = reinterpret_cast<LPLV_ITEMDATA>(lp2);

    HRESULT hr = (lplvid1->lpsf->CompareIDs(lFlags,lplvid1->pidl,lplvid2->pidl));

    int result = -static_cast<short>(SCODE_CODE(GetScode(hr)));

    if (result != 0) {
        return result;
    }

    hr = (lplvid1->lpsf->CompareIDs(0,lplvid1->pidl,lplvid2->pidl));

    result = -static_cast<short>(SCODE_CODE(GetScode(hr)));

    return result;
}


//=============================================================================
//
//  DirList_Sort()
//
//  Sorts the listview control by the specified order
//
bool DirList_Sort(HWND hwnd,int lFlags,bool fRev)
{
    // A running icon task applies its results by row index, so it starts over on the moved rows.
    bool const iconsLoading = ListIconTask_Current(hwnd) != nullptr;
    bool const sorted = ListView_SortItems(hwnd, fRev ? DirList_CompareProcRw : DirList_CompareProcFw, lFlags) != FALSE;
    if (iconsLoading) {
        DirList_StartIconThread(hwnd);
    }
    return sorted;
}


//=============================================================================
//
//  DirList_GetItem()
//
//  Copies the data of the specified item in the listview control to a buffer
//
int DirList_GetItem(HWND hwnd,int iItem,LPDLITEM lpdli)
{
    if (lpdli->mask & DLI_TYPE) {
        lpdli->ntype = DLE_NONE;
    }
    if (iItem == -1) {
        if (ListView_GetSelectedCount(hwnd)) {
            iItem = ListView_GetNextItem(hwnd,-1,LVNI_ALL | LVNI_SELECTED);
        } else {
            return(-1);
        }
    }

    LV_ITEM lvi = {};
    lvi.mask = LVIF_PARAM;
    lvi.iItem = iItem;
    lvi.iSubItem = 0;

    if (!ListView_GetItem(hwnd,&lvi)) {
        if (lpdli->mask & DLI_TYPE) {
            lpdli->ntype = DLE_NONE;
        }

        return(-1);
    }

    auto lplvid = reinterpret_cast<LPLV_ITEMDATA>(lvi.lParam);

    // Filename
    if ((lpdli->mask & DLI_FILENAME) &&
        !IL_GetDisplayName(lplvid->lpsf,lplvid->pidl,SHGDN_FORPARSING,lpdli->szFileName)) {
        return -1;
    }

    // Displayname
    if ((lpdli->mask & DLI_DISPNAME) &&
        !IL_GetDisplayName(lplvid->lpsf,lplvid->pidl,SHGDN_INFOLDER,lpdli->szDisplayName)) {
        lpdli->szDisplayName.clear();
    }

    // Type (File / Directory)
    if (lpdli->mask & DLI_TYPE) {

        WIN32_FIND_DATA fd;

        if (NOERROR == SHGetDataFromIDList(lplvid->lpsf,
                                           lplvid->pidl,
                                           SHGDFIL_FINDDATA,
                                           &fd,
                                           sizeof(WIN32_FIND_DATA)))

            lpdli->ntype = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ?
                           DLE_DIR : DLE_FILE;

        //ULONG dwAttributes = SFGAO_FILESYSTEM;
        /*lplvid->lpsf->GetAttributesOf(
                                1,
                                &lplvid->pidl,
                                &dwAttributes);

        lpdli->ntype = (dwAttributes & SFGAO_FOLDER) ? DLE_DIR : DLE_FILE;*/

    }

    return iItem;
}


//=============================================================================
//
//  DirList_GetItemEx()
//
//  Retrieves extended infomration on a dirlist item
//
int DirList_GetItemEx(HWND hwnd,int iItem,LPWIN32_FIND_DATA pfd)
{
    LV_ITEM lvi;
    LPLV_ITEMDATA lplvid = nullptr;

    if (iItem == -1) {
        if (ListView_GetSelectedCount(hwnd))
        {
            iItem = ListView_GetNextItem(hwnd,-1,LVNI_ALL | LVNI_SELECTED);
        }
        else
        {
            return(-1);
        }
    }

    lvi.mask = LVIF_PARAM;
    lvi.iItem = iItem;
    lvi.iSubItem = 0;

    if (!ListView_GetItem(hwnd, &lvi)) {
        return(-1);
    }
    lplvid = reinterpret_cast<LPLV_ITEMDATA>(lvi.lParam);

    if (NOERROR == SHGetDataFromIDList(lplvid->lpsf,
                                       lplvid->pidl,
                                       SHGDFIL_FINDDATA,
                                       pfd,
                                       sizeof(WIN32_FIND_DATA))) {
        return iItem;
    }
    return(-1);
}


//=============================================================================
//
//  DirList_PropertyDlg()
//
//  Shows standard Win95 Property Dlg for selected Item
//
bool DirList_PropertyDlg(HWND hwnd,int iItem)
{
    LV_ITEM lvi;
    LPLV_ITEMDATA lplvid = nullptr;
    LPCONTEXTMENU lpcm = nullptr;
    CMINVOKECOMMANDINFO cmi;
    bool bSuccess = true;

    static const char *lpVerb = "properties";

    if (iItem == -1) {
        if (ListView_GetSelectedCount(hwnd)) {
            iItem = ListView_GetNextItem(hwnd,-1,LVNI_ALL | LVNI_SELECTED);
        }
        else {
            return false;
        }
    }

    lvi.mask = LVIF_PARAM;
    lvi.iItem = iItem;
    lvi.iSubItem = 0;

    if (!ListView_GetItem(hwnd,&lvi)) {
        return false;
    }

    lplvid = reinterpret_cast<LPLV_ITEMDATA>(lvi.lParam);

    if (NOERROR == lplvid->lpsf->GetUIObjectOf(
            GetParent(hwnd),  // Owner
            1,                // Number of objects
            &lplvid->pidl,    // pidl
            IID_IContextMenu,
            nullptr,
            reinterpret_cast<void**>(&lpcm))) {
        cmi.cbSize = sizeof(CMINVOKECOMMANDINFO);
        cmi.fMask = 0;
        cmi.hwnd = GetParent(hwnd);
        cmi.lpVerb = lpVerb;
        cmi.lpParameters = nullptr;
        cmi.lpDirectory = nullptr;
        cmi.nShow = SW_SHOWNORMAL;
        cmi.dwHotKey = 0;
        cmi.hIcon = nullptr;

        if (NOERROR != lpcm->InvokeCommand(&cmi)) {
            bSuccess = false;
        }
        lpcm->Release();
    }
    else {
        bSuccess = false;
    }
    return(bSuccess);
}


//=============================================================================
//
//  DirList_GetLongPathName()
//
//  Get long pathname for currently displayed directory
//
bool DirList_GetLongPathName(HWND hwnd,std::wstring& longPath)
{
    auto lpdl = static_cast<LPDLDATA>(GetProp(hwnd,pDirListProp));
    if (!lpdl) {
        return(false);
    }
    std::wstring path(PATHLONG_MAX_CCH, L'\0');
    if (!SHGetPathFromIDListEx(lpdl->pidl, path.data(), static_cast<DWORD>(path.size()), GPFIDL_DEFAULT)) {
        return(false);
    }
    path.resize(wcslen(path.c_str()));
    longPath.swap(path);
    return(true);
}


//=============================================================================
//
//  DirList_SelectItem()
//
//  Select specified item in the list
//
bool DirList_SelectItem(HWND hwnd,LPCWSTR lpszDisplayName,LPCWSTR lpszFullPath)
{
    constexpr UINT selectedFocused = LVIS_SELECTED | LVIS_FOCUSED;

    if (!lpszFullPath || !*lpszFullPath) {
        return(false);
    }

    SHFILEINFO shfi = {};
    if (!lpszDisplayName || !*lpszDisplayName) {
        SHGetFileInfo(lpszFullPath,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
    } else {
        StringCchCopyN(shfi.szDisplayName, ARRAYSIZE(shfi.szDisplayName), lpszDisplayName, MAX_PATH);
    }

    LV_FINDINFO lvfi = {};
    lvfi.flags = LVFI_STRING;
    lvfi.psz   = shfi.szDisplayName;

    DLITEM dli;
    dli.mask = DLI_FILENAME;

    int i = -1;
    while ((i = ListView_FindItem(hwnd,i,&lvfi)) != -1) {

        if (DirList_GetItem(hwnd,i,&dli) == -1) {
            continue;
        }

        if (Path_IsSameFileText(dli.szFileName.c_str(),lpszFullPath)) {
            ListView_SetItemState(hwnd,i,selectedFocused,selectedFocused);
            ListView_EnsureVisible(hwnd,i,FALSE);

            return(true);
        }

    }

    return(false);
}


//=============================================================================
//
//  DirList_CreateFilter()
//
//  Create a valid DL_FILTER structure
//
void DirList_CreateFilter(PDL_FILTER pdlf,LPCWSTR lpszFileSpec,
                          bool bExcludeFilter)
{
    ZeroMemory(pdlf,sizeof(DL_FILTER));
    pdlf->bExcludeFilter = bExcludeFilter;

    if (!lpszFileSpec || !*lpszFileSpec || (wcscmp(lpszFileSpec, L"*.*") == 0)) {
        return;
    }
    StringCchCopyN(pdlf->tFilterBuf, ARRAYSIZE(pdlf->tFilterBuf), lpszFileSpec, DL_FILTER_BUFSIZE - 1);

    pdlf->nCount = 1;
    pdlf->pFilter[0] = &pdlf->tFilterBuf[0];    // Zeile zum Ausprobieren

    WCHAR* p = StrChr(pdlf->pFilter[pdlf->nCount - 1], L';');
    while (p) {
        *p = L'\0';                             // Replace L';' by L'\0'
        pdlf->pFilter[pdlf->nCount] = (p + 1);  // Next position after L';'
        p = StrChr(pdlf->pFilter[pdlf->nCount], L';');
        pdlf->nCount++;                         // Increase number of filters
    }

}



//=============================================================================
//
//  DirList_MatchFilter()
//
//  Check if a specified item matches a given filter
//
bool DirList_MatchFilter(LPSHELLFOLDER lpsf,PCUITEMID_CHILD pidl,PDL_FILTER pdlf)
{

    int i = 0;
    WIN32_FIND_DATA fd;
    bool bMatchSpec = false;

    // Immediately return true if lpszFileSpec is *.* or NULL
    if (pdlf->nCount == 0 && !pdlf->bExcludeFilter) {
        return true;
    }

    if (FAILED(SHGetDataFromIDList(lpsf,pidl,SHGDFIL_FINDDATA,&fd,sizeof(WIN32_FIND_DATA)))) {
        // Without find data a folder is still added; a file has no name that a pattern could match.
        SFGAOF attributes = SFGAO_FOLDER;
        bool const folder = SUCCEEDED(lpsf->GetAttributesOf(1, &pidl, &attributes)) && (attributes & SFGAO_FOLDER);
        return folder || (pdlf->bExcludeFilter && pdlf->nCount > 0);
    }

    // All the directories are added
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        return true;
    }

    // Check if exclude *.* after directories have been added
    if (pdlf->nCount == 0 && pdlf->bExcludeFilter) {
        return false;
    }

    for (i = 0; i < pdlf->nCount; i++) {
        if (*pdlf->pFilter[i]) { // Filters like L"\0" are ignored
            bMatchSpec = PathMatchSpec(fd.cFileName,pdlf->pFilter[i]);
            if (bMatchSpec) {
                if (!pdlf->bExcludeFilter) {
                    return true;
                }
                return false;
            }
        }
    }

    // No matching
    return(pdlf->bExcludeFilter)?true:false;
}


//==== ItemID =================================================================

//=============================================================================
//
//  IL_Create()
//
// Creates an ITEMIDLIST by concatenating pidl1 and pidl2
// cb1 and cb2 indicate the sizes of the pidls, where cb1
// can be zero and pidl1 can be NULL
//
// If cb2 is zero, the size of pidl2 is retrieved using
// IL_GetSize(pidl2)
//
PIDLIST_ABSOLUTE IL_Create(PCIDLIST_ABSOLUTE pidl1,UINT cb1,
                           PCUIDLIST_RELATIVE pidl2,UINT cb2)
{

    PIDLIST_ABSOLUTE pidl = nullptr;

    if (!pidl2) {
        return nullptr;
    }

    if (!cb2) {
        cb2 = IL_GetSize(pidl2) + 2;    // Space for terminating Bytes
    }

    if (!cb1) {
        cb1 = IL_GetSize(pidl1);
    }

    // Allocate Memory
    pidl = static_cast<PIDLIST_ABSOLUTE>(CoTaskMemAlloc(cb1 + cb2));

    // Init new ITEMIDLIST
    if (pidl && pidl1) {
        CopyMemory(reinterpret_cast<LPBYTE>(pidl), static_cast<const void*>(pidl1), cb1);
    }
    // pidl2 can't be NULL here
    if (pidl) {
        CopyMemory(reinterpret_cast<LPBYTE>(pidl) + cb1, static_cast<const void*>(pidl2), cb2);
    }
    return pidl;
}


//=============================================================================
//
// IL_GetSize()
//
// Retrieves the number of bytes in a pidl
// Does not add space for zero terminators !!
//
UINT IL_GetSize(LPCITEMIDLIST pidl)
{

    LPITEMIDLIST pidlTmp = nullptr;
    UINT cb = 0;

    if (!pidl) {
        return 0;
    }

    for (pidlTmp = const_cast<LPITEMIDLIST>(pidl);
            pidlTmp->mkid.cb;
            pidlTmp = _IL_Next(pidlTmp))

    {
        cb += pidlTmp->mkid.cb;
    }


    return cb;

}


//=============================================================================
//
// IL_GetDisplayName()
//
// Gets the Display Name of a pidl. lpsf is the parent IShellFolder Interface
// dwFlags specify a SHGDN_xx value
//
bool IL_GetDisplayName(LPSHELLFOLDER lpsf,
                       PCUITEMID_CHILD pidl,
                       DWORD dwFlags,
                       LPWSTR lpszDisplayName,
                       int nDisplayName)
{
    STRRET str;

    if (NOERROR == lpsf->GetDisplayNameOf(
            pidl,
            dwFlags,
            &str)) {
        return SUCCEEDED(StrRetToBuf(&str,pidl,lpszDisplayName,nDisplayName));
    }
    return false;
}

// The whole name, without the length limit of a caller buffer.
bool IL_GetDisplayName(LPSHELLFOLDER lpsf, PCUITEMID_CHILD pidl, DWORD dwFlags, std::wstring& displayName)
{
    STRRET str;
    LPWSTR name = nullptr;
    if (FAILED(lpsf->GetDisplayNameOf(pidl, dwFlags, &str)) || FAILED(StrRetToStrW(&str, pidl, &name))) {
        return false;
    }
    displayName.assign(name);
    CoTaskMemFree(name);
    return true;
}


///   End of Dlapi.cpp   ///
