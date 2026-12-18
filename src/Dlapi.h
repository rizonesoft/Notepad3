// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Dlapi.h                                                                     *
*   Definitions for Directory Listing APIs                                    *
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

#define DL_FOLDERS      32
#define DL_NONFOLDERS   64
#define DL_INCLHIDDEN  128
#define DL_ALLOBJECTS  (32|64|128)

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

#define DS_NAME     0
#define DS_SIZE     1
#define DS_TYPE     2
#define DS_LASTMOD  3

bool DirList_Sort(HWND hwnd,int lFlags,bool);


//==== DlGetItem() ============================================================

#define DLE_NONE 0
#define DLE_DIR  1
#define DLE_FILE 2

#define DLI_FILENAME 1
#define DLI_DISPNAME 2
#define DLI_TYPE     4
#define DLI_ALL (1|2|4)

struct DLITEM { // dli

    UINT mask;
    wchar_t* pthFileName;
    wchar_t* strDisplayName;
    int  ntype;

};
using LPDLITEM = DLITEM*;

int DirList_GetItem(HWND hwnd,int iItem,LPDLITEM lpdli);


#if 0 // unused
//==== DlGetItemEx() ==========================================================

int DirList_GetItemEx(HWND hwnd,int iItem,LPWIN32_FIND_DATA pfd);


//==== DlPropertyDlg() ========================================================

bool DirList_PropertyDlg(HWND hwnd,int iItem);
#endif


//==== DlCreateFilter() and DlMatchFilter() ===================================

#define DL_FILTER_BUFSIZE 128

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






#endif //_NP3_DLAPI_H_

///   End of Dlapi.h   ///
