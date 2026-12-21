// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Dlapi.h                                                                     *
*   Definitions for Directory Listing APIs, shared with MiniPath              *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

#ifndef _NP3_DLAPI_H_
#define _NP3_DLAPI_H_

#include "TargetVersion.h"
#include <windows.h>
#include <shlobj.h>
#include <string>




//==== DirList ================================================================

//==== LV_ITEMDATA Structure ==================================================
struct LV_ITEMDATA { // lvid
    PITEMID_CHILD pidl; // Item Id
    LPSHELLFOLDER lpsf; // Parent IShellFolder Interface

};
using LPLV_ITEMDATA = LV_ITEMDATA*;


//==== DlInit() ===============================================================

[[nodiscard]] bool DirList_Init(HWND hwnd, LPCWSTR pszHeader);


//==== DlDestroy() ============================================================

bool DirList_Destroy(HWND hwnd);


//==== DlStartIconThread() ====================================================

void DirList_StartIconThread(HWND hwnd);


//==== DlFill() ===============================================================

inline constexpr DWORD DL_FOLDERS    = 32;
inline constexpr DWORD DL_NONFOLDERS = 64;
inline constexpr DWORD DL_INCLHIDDEN = 128;
inline constexpr DWORD DL_ALLOBJECTS = DL_FOLDERS | DL_NONFOLDERS | DL_INCLHIDDEN;

int DirList_Fill(HWND hwnd,LPCWSTR lpszDir,DWORD grfFlags,LPCWSTR lpszFileSpec,bool,bool,int iSortFlags,bool);


struct ListIconTask;
using ListIconLookup = void (*)(void* input, bool noFadeHidden, LVITEMW* result);
using ListIconFree = void (*)(void* input);

ListIconTask* ListIconTask_Create(HWND list, bool noFadeHidden, ListIconLookup lookup, ListIconFree release);
void ListIconTask_SetInput(ListIconTask* task, int index, void* input);
void ListIconTask_Start(ListIconTask* task);
void ListIconTask_Cancel(HWND list);


//==== DlGetDispInfo() ========================================================

bool DirList_GetDispInfo(HWND hwnd,LPARAM lParam,bool);


//==== DlDeleteItem() =========================================================

bool DirList_DeleteItem(HWND hwnd,LPARAM lParam);


//==== DlSort() ===============================================================

inline constexpr int DS_NAME    = 0;
inline constexpr int DS_SIZE    = 1;
inline constexpr int DS_TYPE    = 2;
inline constexpr int DS_LASTMOD = 3;

bool DirList_Sort(HWND hwnd,int lFlags,bool);


//==== DlGetItem() ============================================================

inline constexpr int DLE_NONE = 0;
inline constexpr int DLE_DIR  = 1;
inline constexpr int DLE_FILE = 2;

inline constexpr UINT DLI_FILENAME = 1;
inline constexpr UINT DLI_DISPNAME = 2;
inline constexpr UINT DLI_TYPE     = 4;
inline constexpr UINT DLI_ALL      = DLI_FILENAME | DLI_DISPNAME | DLI_TYPE;

struct DLITEM { // dli

    UINT mask;
    std::wstring szFileName;
    std::wstring szDisplayName;
    int  ntype;

};
using LPDLITEM = DLITEM*;

int DirList_GetItem(HWND hwnd,int iItem,LPDLITEM lpdli);


//==== DlGetItemEx() ==========================================================

int DirList_GetItemEx(HWND hwnd,int iItem,LPWIN32_FIND_DATA pfd);


//==== DlPropertyDlg() ========================================================

bool DirList_PropertyDlg(HWND hwnd,int iItem);


//==== DlGetLongPathName() ====================================================

bool DirList_GetLongPathName(HWND hwnd,std::wstring& longPath);


//==== DlSelectItem() =========================================================

bool DirList_SelectItem(HWND hwnd,LPCWSTR lpszDisplayName,LPCWSTR lpszFullPath);


//==== DlCreateFilter() and DlMatchFilter() ===================================

inline constexpr int DL_FILTER_BUFSIZE = 256;

struct DL_FILTER { //dlf
    int   nCount;
    WCHAR  tFilterBuf[DL_FILTER_BUFSIZE];
    WCHAR  *pFilter  [DL_FILTER_BUFSIZE];
    bool  bExcludeFilter;
};
using PDL_FILTER = DL_FILTER*;

void DirList_CreateFilter(PDL_FILTER pdlf,LPCWSTR lpszFileSpec,bool);

bool DirList_MatchFilter(LPSHELLFOLDER lpsf,PCUITEMID_CHILD pidl,PDL_FILTER pdlf);



//==== ItemID =================================================================

//==== IL_Next() ==============================================================
inline LPITEMIDLIST _IL_Next(LPITEMIDLIST pidl) { return reinterpret_cast<LPITEMIDLIST>(reinterpret_cast<LPBYTE>(pidl) + pidl->mkid.cb); }

//==== IL_Create() ============================================================
PIDLIST_ABSOLUTE IL_Create(PCIDLIST_ABSOLUTE pidl1,UINT cb1,
                           PCUIDLIST_RELATIVE pidl2,UINT cb2);

//==== IL_GetSize() ===========================================================
UINT IL_GetSize(LPCITEMIDLIST pidl);

//==== IL_GetDisplayName() ====================================================
bool IL_GetDisplayName(LPSHELLFOLDER lpsf,
                       PCUITEMID_CHILD pidl,
                       DWORD dwFlags,LPWSTR lpszDisplayName,int nDisplayName);
bool IL_GetDisplayName(LPSHELLFOLDER lpsf,PCUITEMID_CHILD pidl,DWORD dwFlags,std::wstring& displayName);






#endif //_NP3_DLAPI_H_

///   End of Dlapi.h   ///
