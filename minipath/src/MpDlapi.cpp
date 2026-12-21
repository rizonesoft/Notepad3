// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* MpDlapi.cpp                                                                 *
*   MiniPath's drag and drop and drive box APIs                               *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include <sdkddkver.h>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>
#include "MpDlapi.h"

//=============================================================================
//
//  DirList_DoDragDrop()
//
//  Execute an OLE Drag & Drop Operation in response to LVN_BEGIN(R)DRAG
//
extern LPDROPSOURCE CreateDropSource();

void DirList_DoDragDrop(HWND hwnd,LPARAM lParam)
{

    LV_ITEM lvi;
    LPLV_ITEMDATA lplvid;
    LPDATAOBJECT lpdo;
    LPDROPSOURCE lpds;
    DWORD dwEffect;
    NM_LISTVIEW *pnmlv = reinterpret_cast<NM_LISTVIEW*>(lParam);

    lvi.iItem = pnmlv->iItem;
    lvi.iSubItem = 0;
    lvi.mask = LVIF_PARAM;

    if (ListView_GetItem(hwnd,&lvi)) {

        lplvid = reinterpret_cast<LPLV_ITEMDATA>(lvi.lParam);

        if (SUCCEEDED(lplvid->lpsf->GetUIObjectOf(
                          GetParent(hwnd),
                          1,
                          &lplvid->pidl,
                          IID_IDataObject,
                          nullptr,
                          reinterpret_cast<void**>(&lpdo)))) {

            lpds = CreateDropSource();

            DoDragDrop(lpdo,lpds,DROPEFFECT_COPY|DROPEFFECT_MOVE|DROPEFFECT_LINK,&dwEffect);

            lpdo->Release();
            lpds->Release();

        }
    }
}



//==== DriveBox ===============================================================

//=============================================================================
//
//  Internal Itemdata Structure
//
struct DC_ITEMDATA {
    PITEMID_CHILD pidl;
    LPSHELLFOLDER lpsf;

};
using LPDC_ITEMDATA = DC_ITEMDATA*;


//=============================================================================
//
//  DriveBox_Init()
//
//  Initializes the drive box
//
bool DriveBox_Init(HWND hwnd)
{
    SendMessage(hwnd, CBEM_SETWINDOWTHEME, 0, reinterpret_cast<LPARAM>(L"Explorer"));
    SendMessage(hwnd, CB_SETEXTENDEDUI, TRUE, 0);

    SHFILEINFO shfi = {};
    auto const himl = reinterpret_cast<HIMAGELIST>(SHGetFileInfo(L"C:\\", 0, &shfi, sizeof(SHFILEINFO), SHGFI_SMALLICON | SHGFI_SYSICONINDEX));
    //HIMAGELIST const himl = (HIMAGELIST)SHGetFileInfo(L"C:\\", 0, &shfi, sizeof(SHFILEINFO), SHGFI_LARGEICON | SHGFI_SYSICONINDEX);
    SendMessage(hwnd, CBEM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));

    SendMessage(hwnd, CBEM_SETEXTENDEDSTYLE, CBES_EX_NOSIZELIMIT, CBES_EX_NOSIZELIMIT);
    SendMessage(hwnd, CBEM_SETEXTENDEDSTYLE, CBES_EX_TEXTENDELLIPSIS, CBES_EX_TEXTENDELLIPSIS);

    return true;
}


//=============================================================================
//
//  DriveBox_Fill
//

int DriveBox_Fill(HWND hwnd)
{

    LPSHELLFOLDER lpsfDesktop;
    LPSHELLFOLDER lpsf; // Workspace == CSIDL_DRIVES

    PIDLIST_ABSOLUTE pidl;
    PITEMID_CHILD pidlEntry;

    LPENUMIDLIST  lpe;

    COMBOBOXEXITEM  cbei;
    LPDC_ITEMDATA   lpdcid;

    ULONG dwAttributes = 0;

    DWORD const grfFlags = SHCONTF_FOLDERS;


    // Init ComboBox
    SendMessage(hwnd,WM_SETREDRAW,0,0);
    SendMessage(hwnd,CB_RESETCONTENT,0,0);

    ZeroMemory(&cbei,sizeof(COMBOBOXEXITEM));
    cbei.mask = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_LPARAM;
    cbei.pszText = LPSTR_TEXTCALLBACK;
    cbei.cchTextMax = MAX_PATH;
    cbei.iImage = I_IMAGECALLBACK;
    cbei.iSelectedImage = I_IMAGECALLBACK;


    // Get pidl to [My Computer]
    if (SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_ComputerFolder, 0, nullptr, &pidl))) {

        // Get Desktop Folder
        if (NOERROR == SHGetDesktopFolder(&lpsfDesktop)) {

            // Bind pidl to IShellFolder
            if (NOERROR == lpsfDesktop->BindToObject(
                        pidl,
                        nullptr,
                        IID_IShellFolder,
                        reinterpret_cast<void**>(&lpsf)))

            {

                // Create an Enumeration object for lpsf
                if (NOERROR == lpsf->EnumObjects(
                            hwnd,
                            grfFlags,
                            &lpe))

                {

                    // Enumerate the contents of [My Computer]
                    while (NOERROR == lpe->Next(
                                1,
                                &pidlEntry,
                                nullptr))

                    {
                        bool transferred = false;

                        // Add item to the List if it is part of the
                        // Filesystem
                        dwAttributes = SFGAO_FILESYSTEM;

                        lpsf->GetAttributesOf(
                            1,
                            &pidlEntry,
                            &dwAttributes);

                        if (dwAttributes & SFGAO_FILESYSTEM) {

                            // Windows XP: check if pidlEntry is a drive
                            SHDESCRIPTIONID di;
                            HRESULT const hr = SHGetDataFromIDList(lpsf,pidlEntry,SHGDFIL_DESCRIPTIONID,
                                                             &di,sizeof(SHDESCRIPTIONID));
                            if (hr != NOERROR || (di.dwDescriptionId >= SHDID_COMPUTER_DRIVE35 &&
                                                  di.dwDescriptionId <= SHDID_COMPUTER_OTHER)) {

                                lpdcid = static_cast<LPDC_ITEMDATA>(CoTaskMemAlloc(sizeof(DC_ITEMDATA)));
                                if (lpdcid) {
                                    //lpdcid->pidl = IL_Copy(pidlEntry);
                                    lpdcid->pidl = pidlEntry;
                                    lpdcid->lpsf = lpsf;

                                    lpsf->AddRef();

                                    // Insert sorted ...
                                    {
                                        COMBOBOXEXITEM cbei2;
                                        LPDC_ITEMDATA lpdcid2;
                                        cbei2.mask = CBEIF_LPARAM;
                                        cbei2.iItem = 0;

                                        while ((SendMessage(hwnd, CBEM_GETITEM, 0, reinterpret_cast<LPARAM>(&cbei2)))) {
                                            lpdcid2 = reinterpret_cast<LPDC_ITEMDATA>(cbei2.lParam);
                                            HRESULT const hr2 = (lpdcid->lpsf->CompareIDs(
                                                0,
                                                lpdcid->pidl,
                                                lpdcid2->pidl));

                                            if (static_cast<short>(SCODE_CODE(GetScode(hr2))) < 0) {
                                                break;
                                            }
                                            else {
                                                cbei2.iItem++;
                                            }
                                        }

                                        cbei.iItem = cbei2.iItem;
                                        cbei.lParam = reinterpret_cast<LPARAM>(lpdcid);
                                        if (SendMessage(hwnd, CBEM_INSERTITEM, 0, reinterpret_cast<LPARAM>(&cbei)) >= 0) {
                                            transferred = true;
                                        } else {
                                            lpsf->Release();
                                            CoTaskMemFree(lpdcid);
                                        }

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

                lpsf->Release();

            } // IShellFolder::BindToObject()

            CoTaskMemFree(pidl);

        } // SHGetKnownFolderIDList()

        lpsfDesktop->Release();

    } // SHGetDesktopFolder()


    SendMessage(hwnd,WM_SETREDRAW,1,0);
    // Return number of items added to combo box
    return (static_cast<int>(SendMessage(hwnd,CB_GETCOUNT,0,0)));

}


//=============================================================================
//
//  DriveBox_GetSelDrive
//
bool DriveBox_GetSelDrive(HWND hwnd,std::wstring& drive,bool fNoSlash)
{

    COMBOBOXEXITEM cbei;
    LPDC_ITEMDATA lpdcid;
    int const i = static_cast<int>(SendMessage(hwnd,CB_GETCURSEL,0,0));

    // CB_ERR means no Selection
    if (i == CB_ERR) {
        return false;
    }

    // Get DC_ITEMDATA* of selected Item
    cbei.mask = CBEIF_LPARAM;
    cbei.iItem = i;
    SendMessage(hwnd,CBEM_GETITEM,0,reinterpret_cast<LPARAM>(&cbei));
    lpdcid = reinterpret_cast<LPDC_ITEMDATA>(cbei.lParam);

    // Get File System Path for Drive
    if (!IL_GetDisplayName(lpdcid->lpsf,lpdcid->pidl,SHGDN_FORPARSING,drive)) {
        return false;
    }

    // Remove Backslash if required (makes Drive relative!!!)
    if (fNoSlash && drive.ends_with(L'\\')) {
        drive.pop_back();
    }

    return true;

}


//=============================================================================
//
//  DriveBox_SelectDrive
//
bool DriveBox_SelectDrive(HWND hwnd,LPCWSTR lpszPath)
{

    COMBOBOXEXITEM cbei;
    LPDC_ITEMDATA lpdcid;
    WCHAR szRoot[64];

    int i;
    int const cbItems = static_cast<int>(SendMessage(hwnd,CB_GETCOUNT,0,0));

    // No Drives in Combo Box
    if (!cbItems) {
        return false;
    }

    cbei.mask = CBEIF_LPARAM;

    for (i = 0; i < cbItems; i++) {
        // Get DC_ITEMDATA* of Item i
        cbei.iItem = i;
        SendMessage(hwnd,CBEM_GETITEM,0,reinterpret_cast<LPARAM>(&cbei));
        lpdcid = reinterpret_cast<LPDC_ITEMDATA>(cbei.lParam);

        // Get File System Path for Drive
        IL_GetDisplayName(lpdcid->lpsf,lpdcid->pidl,SHGDN_FORPARSING,szRoot,64);

        // Compare Root Directory with Path
        if (PathIsSameRoot(lpszPath,szRoot)) {
            // Select matching Drive
            SendMessage(hwnd,CB_SETCURSEL,i,0);
            return true;
        }
    }

    // Don't select anything
    SendMessage(hwnd,CB_SETCURSEL,static_cast<WPARAM>(1),0);
    return false;

}


//=============================================================================
//
//  DriveBox_PropertyDlg()
//
//  Shows standard Win95 Property Dlg for selected Drive
//
bool DriveBox_PropertyDlg(HWND hwnd)
{

    COMBOBOXEXITEM cbei;
    LPDC_ITEMDATA lpdcid;
    int iItem;
    LPCONTEXTMENU lpcm;
    CMINVOKECOMMANDINFO cmi;
    bool bSuccess = true;

    static const char *lpVerb = "properties";

    iItem = static_cast<int>(SendMessage(hwnd,CB_GETCURSEL,0,0));

    if (iItem == CB_ERR) {
        return false;
    }

    cbei.mask = CBEIF_LPARAM;
    cbei.iItem = iItem;
    SendMessage(hwnd,CBEM_GETITEM,0,reinterpret_cast<LPARAM>(&cbei));
    lpdcid = reinterpret_cast<LPDC_ITEMDATA>(cbei.lParam);

    if (NOERROR == lpdcid->lpsf->GetUIObjectOf(
                GetParent(hwnd),  // Owner
                1,                // Number of objects
                &lpdcid->pidl,    // pidl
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
//  DriveBox_DeleteItem
//
LRESULT DriveBox_DeleteItem(HWND hwnd,LPARAM lParam)
{

    NMCOMBOBOXEX *lpnmcbe;
    COMBOBOXEXITEM cbei;
    LPDC_ITEMDATA lpdcid;

    lpnmcbe = reinterpret_cast<NMCOMBOBOXEX*>(lParam);
    cbei.iItem = lpnmcbe->ceItem.iItem;

    cbei.mask = CBEIF_LPARAM;
    SendMessage(hwnd,CBEM_GETITEM,0,reinterpret_cast<LPARAM>(&cbei));
    lpdcid = reinterpret_cast<LPDC_ITEMDATA>(cbei.lParam);

    // Free pidl
    CoTaskMemFree(lpdcid->pidl);
    // Release lpsf
    lpdcid->lpsf->Release();

    // Free lpdcid itself
    CoTaskMemFree(lpdcid);

    return TRUE;

}


//=============================================================================
//
//  DriveBox_GetDispInfo
//
LRESULT DriveBox_GetDispInfo(HWND hwnd,LPARAM lParam)
{

    NMCOMBOBOXEX *lpnmcbe;
    LPDC_ITEMDATA lpdcid;
    SHFILEINFO shfi = {};
    WCHAR szTemp[256];

    lpnmcbe = reinterpret_cast<NMCOMBOBOXEX*>(lParam);
    lpdcid = reinterpret_cast<LPDC_ITEMDATA>(lpnmcbe->ceItem.lParam);

    if (!lpdcid) {
        return FALSE;
    }

    // Get Display Name
    if (lpnmcbe->ceItem.mask & CBEIF_TEXT) {
        IL_GetDisplayName(lpdcid->lpsf,lpdcid->pidl,SHGDN_NORMAL,lpnmcbe->ceItem.pszText,lpnmcbe->ceItem.cchTextMax);
    }

    // Get Icon Index
    if (lpnmcbe->ceItem.mask & (CBEIF_IMAGE | CBEIF_SELECTEDIMAGE)) {
        IL_GetDisplayName(lpdcid->lpsf,lpdcid->pidl,SHGDN_FORPARSING,szTemp,256);
        SHGetFileInfo(szTemp,0,&shfi,sizeof(SHFILEINFO),SHGFI_SYSICONINDEX | SHGFI_SMALLICON);
        lpnmcbe->ceItem.iImage = shfi.iIcon;
        lpnmcbe->ceItem.iSelectedImage = shfi.iIcon;
    }

    // Set values
    lpnmcbe->ceItem.mask |= CBEIF_DI_SETITEM;

    UNREFERENCED_PARAMETER(hwnd);

    return TRUE;
}


///   End of MpDlapi.cpp   ///
