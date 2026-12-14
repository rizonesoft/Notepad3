// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Dlapi.h                                                                     *
*   Definitions for Directory Listing APIs                                    *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#ifndef _DLAPI_H_
#define _DLAPI_H_

#include <string>




//==== DirList ================================================================

//==== LV_ITEMDATA Structure ==================================================
struct LV_ITEMDATA { // lvid
    PITEMID_CHILD pidl; // Item Id
    LPSHELLFOLDER lpsf; // Parent IShellFolder Interface

};
using LPLV_ITEMDATA = LV_ITEMDATA*;


//==== DlInit() ===============================================================

bool DirList_Init(HWND,LPCWSTR);


//==== DlDestroy() ============================================================

bool DirList_Destroy(HWND);


//==== DlStartIconThread() ====================================================

bool DirList_StartIconThread(HWND);


//==== DlTerminateIconThread() ================================================

bool DirList_TerminateIconThread(HWND);


//==== DlFill() ===============================================================

inline constexpr DWORD DL_FOLDERS    = 32;
inline constexpr DWORD DL_NONFOLDERS = 64;
inline constexpr DWORD DL_INCLHIDDEN = 128;
inline constexpr DWORD DL_ALLOBJECTS = DL_FOLDERS | DL_NONFOLDERS | DL_INCLHIDDEN;

int DirList_Fill(HWND,LPCWSTR,DWORD,LPCWSTR,bool,bool,int,bool);


//==== DlIconThread() =========================================================

void WINAPIV DirList_IconThread(LPVOID) noexcept;


//==== DlGetDispInfo() ========================================================

bool DirList_GetDispInfo(HWND,LPARAM,bool);


//==== DlDeleteItem() =========================================================

bool DirList_DeleteItem(HWND,LPARAM);


//==== DlSort() ===============================================================

inline constexpr int DS_NAME    = 0;
inline constexpr int DS_SIZE    = 1;
inline constexpr int DS_TYPE    = 2;
inline constexpr int DS_LASTMOD = 3;

bool DirList_Sort(HWND,int,bool);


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

int DirList_GetItem(HWND,int,LPDLITEM);


//==== DlGetItemEx() ==========================================================

int DirList_GetItemEx(HWND,int,LPWIN32_FIND_DATA);


//==== DlPropertyDlg() ========================================================

bool DirList_PropertyDlg(HWND,int);


//==== DlDoDragDrop() =========================================================

void DirList_DoDragDrop(HWND,LPARAM);

//==== DlGetLongPathName() ====================================================

bool DirList_GetLongPathName(HWND,std::wstring&);

//==== DlSelectItem() =========================================================

bool DirList_SelectItem(HWND,LPCWSTR,LPCWSTR);

//==== DlCreateFilter() and DlMatchFilter() ===================================

inline constexpr int DL_FILTER_BUFSIZE = 256;

struct DL_FILTER { //dlf
    int   nCount;
    WCHAR  tFilterBuf[DL_FILTER_BUFSIZE];
    WCHAR* pFilter[DL_FILTER_BUFSIZE];
    bool  bExcludeFilter;
};
using PDL_FILTER = DL_FILTER*;


void DirList_CreateFilter(PDL_FILTER,LPCWSTR,bool);

bool DirList_MatchFilter(LPSHELLFOLDER,PCUITEMID_CHILD,PDL_FILTER);



//==== DriveBox ===============================================================

bool DriveBox_Init(HWND);
int  DriveBox_Fill(HWND);
bool DriveBox_GetSelDrive(HWND,std::wstring&,bool);
bool DriveBox_SelectDrive(HWND,LPCWSTR);
bool DriveBox_PropertyDlg(HWND);

LRESULT DriveBox_DeleteItem(HWND,LPARAM);
LRESULT DriveBox_GetDispInfo(HWND,LPARAM);



//==== ItemID =================================================================

//==== IL_Next() ==============================================================
inline LPITEMIDLIST _IL_Next(LPITEMIDLIST pidl) { return reinterpret_cast<LPITEMIDLIST>(reinterpret_cast<LPBYTE>(pidl) + pidl->mkid.cb); }

//==== IL_Create() ============================================================
PIDLIST_ABSOLUTE IL_Create(PCIDLIST_ABSOLUTE,UINT,
                           PCUIDLIST_RELATIVE,UINT);

//==== IL_GetSize() ===========================================================
UINT IL_GetSize(LPCITEMIDLIST);

//==== IL_GetDisplayName() ====================================================
bool IL_GetDisplayName(LPSHELLFOLDER,
                       PCUITEMID_CHILD,
                       DWORD,LPWSTR,int);
bool IL_GetDisplayName(LPSHELLFOLDER,PCUITEMID_CHILD,DWORD,std::wstring&);






#endif // _DLAPI_H_


///   End of Dlapi.h   \\\
