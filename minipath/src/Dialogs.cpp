// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Dialogs.c                                                                   *
*   dialog boxes implementation                                               *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include <sdkddkver.h>
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#define OEMRESOURCE  // use OBM_ resource constants
#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <strsafe.h>
#include <pathcch.h>
#include <algorithm>
#include "minipath.h"
#include "dlapi.h"
#include "config.h"
#include "..\..\src\DarkMode\DarkMode.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Win32Buffer.h"
#include "dialogs.h"
#include "resource.h"

#include "version.h"


//=============================================================================

// The control's whole text; empty when it cannot be read.
static std::wstring _GetDlgItemString(HWND hwnd, int nIDDlgItem)
{
    HWND const hwndCtl = GetDlgItem(hwnd, nIDDlgItem);
    std::wstring text;
    (void)ReadTruncatingText(text, static_cast<size_t>(GetWindowTextLengthW(hwndCtl)), [hwndCtl](LPWSTR buffer, int capacity) {
        return GetWindowTextW(hwndCtl, buffer, capacity);
    });
    return text;
}

// Path fields take a long path; the settings store up to PATHLONG_MAX_CCH - 1 characters.
static void _LimitPathField(HWND hwnd, int nIDDlgItem, UINT limitMessage)
{
    SendDlgItemMessage(hwnd, nIDDlgItem, limitMessage, PATHLONG_MAX_CCH - 1, 0);
}

//=============================================================================
//
// GetDirectory()
//
bool GetDirectory(HWND hwndParent,int iTitle,std::wstring& folder,LPCWSTR pszBase,bool bNewDialogStyle)
{
    UNREFERENCED_PARAMETER(bNewDialogStyle);

    WCHAR szTitle[256] = { L'\0' };
    std::wstring base;

    GetLngString(iTitle,szTitle,COUNTOF(szTitle));

    if (!pszBase || !*pszBase) {
        // no start folder on failure
        (void)ReadRequiredSizeText(base, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
            return GetCurrentDirectoryW(capacity, buffer);
        });
    } else {
        base = pszBase;
    }

    IFileOpenDialog *pfd = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_IFileOpenDialog, reinterpret_cast<void **>(&pfd));
    if (FAILED(hr)) {
        return false;
    }

    DWORD dwOptions = 0;
    pfd->GetOptions(&dwOptions);
    pfd->SetOptions(dwOptions | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);

    pfd->SetTitle(szTitle);

    IShellItem *psiDir = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(base.c_str(), nullptr,
            IID_IShellItem, reinterpret_cast<void **>(&psiDir)))) {
        pfd->SetFolder(psiDir);
        psiDir->Release();
    }

    bool fOk = false;
    hr = pfd->Show(hwndParent);
    if (SUCCEEDED(hr)) {
        IShellItem *psiResult = nullptr;
        hr = pfd->GetResult(&psiResult);
        if (SUCCEEDED(hr)) {
            LPWSTR pszPath = nullptr;
            hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
            if (SUCCEEDED(hr) && pszPath) {
                folder = pszPath;
                CoTaskMemFree(pszPath);
                fOk = true;
            }
            psiResult->Release();
        }
    }

    pfd->Release();
    return fOk;
}


//=============================================================================
//
//  RunDlgProc()
//
//

INT_PTR CALLBACK RunDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch(umsg) {

    case WM_INITDIALOG: {
        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        MakeBitmapButton(hwnd,IDC_SEARCHEXE,g_hInstance,IDB_OPEN);

        DLITEM dli = {};
        dli.mask = DLI_FILENAME;
        if (DirList_GetItem(hwndDirList,-1,&dli) != -1) {
            std::wstring command;
            Path_AppendQuotedSpaces(command, GetFilenameStr(dli.szFileName.data()), false);
            SetDlgItemText(hwnd,IDC_COMMANDLINE,command.c_str());
        }
        _LimitPathField(hwnd, IDC_COMMANDLINE, EM_LIMITTEXT);

        SHAutoComplete(GetDlgItem(hwnd,IDC_COMMANDLINE),SHACF_FILESYSTEM);

        CenterDlgInParent(hwnd);
    }
    return TRUE;


    case WM_DESTROY:
        DeleteBitmapButton(hwnd,IDC_SEARCHEXE);
        return FALSE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_SEARCHEXE: {
            std::wstring file;
            std::wstring arg2;
            WCHAR szTitle[32];
            WCHAR szFilter[256];

            std::wstring args = _GetDlgItemString(hwnd, IDC_COMMANDLINE);
            (void)Path_ExpandEnvironment(args); // unexpanded on failure
            ExtractFirstArgument(args.c_str(),file,arg2);

            GetLngString(IDS_SEARCHEXE,szTitle,COUNTOF(szTitle));
            GetLngString(IDS_FILTER_EXE,szFilter,COUNTOF(szFilter));
            PrepareFilterStr(szFilter);

            IFileOpenDialog *pfd = nullptr;
            HRESULT hr = CoCreateInstance(
                CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                IID_IFileOpenDialog, reinterpret_cast<void **>(&pfd));
            if (SUCCEEDED(hr)) {
                DWORD dwOptions = 0;
                pfd->GetOptions(&dwOptions);
                pfd->SetOptions(dwOptions
                    | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT
                    | FOS_PATHMUSTEXIST | FOS_SHAREAWARE | FOS_NODEREFERENCELINKS
                    | FOS_FORCEFILESYSTEM);

                pfd->SetTitle(szTitle);

                // Convert double-null filter to COMDLG_FILTERSPEC
                COMDLG_FILTERSPEC filterSpec[8];
                int filterCount = 0;
                LPCWSTR p = szFilter;
                while (*p && filterCount < COUNTOF(filterSpec)) {
                    filterSpec[filterCount].pszName = p;
                    p += wcslen(p) + 1;
                    if (*p == L'\0') break;
                    filterSpec[filterCount].pszSpec = p;
                    p += wcslen(p) + 1;
                    ++filterCount;
                }
                if (filterCount > 0) {
                    pfd->SetFileTypes(static_cast<UINT>(filterCount), filterSpec);
                }

                if (!file.empty()) {
                    pfd->SetFileName(file.c_str());
                }

                hr = pfd->Show(hwnd);
                if (SUCCEEDED(hr)) {
                    IShellItem *psiResult = nullptr;
                    hr = pfd->GetResult(&psiResult);
                    if (SUCCEEDED(hr)) {
                        LPWSTR pszPath = nullptr;
                        hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
                        if (SUCCEEDED(hr) && pszPath) {
                            std::wstring command;
                            Path_AppendQuotedSpaces(command, pszPath, false);
                            CoTaskMemFree(pszPath);
                            if (!arg2.empty()) {
                                command += L' ';
                                command += arg2;
                            }
                            SetDlgItemText(hwnd,IDC_COMMANDLINE,command.c_str());
                        }
                        psiResult->Release();
                    }
                }
                pfd->Release();
            }

            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);
        }
        break;


        case IDC_COMMANDLINE: {
            bool bEnableOK = false;
            std::wstring arg1;
            std::wstring arg2;

            if (ExtractFirstArgument(_GetDlgItemString(hwnd, IDC_COMMANDLINE).c_str(),arg1,arg2))
                if (!arg1.empty()) {
                    bEnableOK = true;
                }

            EnableWindow(GetDlgItem(hwnd,IDOK),bEnableOK);
        }
        break;


        case IDOK: {
            std::wstring const command = _GetDlgItemString(hwnd, IDC_COMMANDLINE);
            std::wstring arg1;
            std::wstring arg2;

            if (!command.empty()) {

                if (command.starts_with(L'/')) {
                    EndDialog(hwnd,IDOK);

                    // Call DisplayPath() when dialog ended
                    ExtractFirstArgument(command.c_str() + 1,arg1,arg2);
                    DisplayPath(arg1,IDS_ERR_CMDLINE);
                }

                else {
                    std::wstring expanded(command);
                    (void)Path_ExpandEnvironment(expanded); // unexpanded on failure
                    ExtractFirstArgument(expanded.c_str(),arg1,arg2);

                    SHELLEXECUTEINFO sei = {};
                    sei.cbSize = sizeof(SHELLEXECUTEINFO);
                    sei.fMask = 0;
                    sei.hwnd = hwnd;
                    sei.lpVerb = nullptr;
                    sei.lpFile = arg1.c_str();
                    sei.lpParameters = arg2.c_str();
                    sei.lpDirectory = Settings.szCurDir.c_str();
                    sei.nShow = SW_SHOWNORMAL;

                    if (ShellExecuteEx(&sei)) {
                        EndDialog(hwnd,IDOK);
                    }

                    else
                        PostMessage(hwnd,WM_NEXTDLGCTL,
                                    reinterpret_cast<WPARAM>(GetDlgItem(hwnd,IDC_COMMANDLINE)),1);
                }
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    UNREFERENCED_PARAMETER(lParam);

    return FALSE;
}


//=============================================================================
//
//  RunDlg()
//
//
INT_PTR RunDlg(HWND hwnd)
{
    return ThemedDialogBox(g_hLngResContainer,MAKEINTRESOURCE(IDD_RUN),hwnd,RunDlgProc);
}


//=============================================================================
//
//  GotoDlgProc()
//
//

INT_PTR CALLBACK GotoDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static int cxClient;
    static int cyClient;
    static int mmiPtMaxY;
    static int mmiPtMinX;

    switch(umsg) {

    case WM_INITDIALOG: {
        WCHAR tch[64];

        RECT rc;
        GetClientRect(hwnd,&rc);
        cxClient = rc.right - rc.left;
        cyClient = rc.bottom - rc.top;

        // Apply WS_THICKFRAME BEFORE computing borders so styles match
        SetWindowLongPtr(hwnd,GWL_STYLE,GetWindowLongPtr(hwnd,GWL_STYLE)|WS_THICKFRAME);
        SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);

        UINT const dpi = GetDpiForWindow(hwnd);
        AdjustWindowRectExForDpi(&rc,GetWindowLong(hwnd,GWL_STYLE),FALSE,GetWindowLong(hwnd,GWL_EXSTYLE),dpi);
        mmiPtMinX = rc.right-rc.left;
        mmiPtMaxY = rc.bottom-rc.top;

        if (Settings.cxGotoDlg < mmiPtMinX) {
            Settings.cxGotoDlg = mmiPtMinX;
        }
        SetWindowPos(hwnd,nullptr,0,0,Settings.cxGotoDlg,mmiPtMaxY,SWP_NOZORDER|SWP_NOMOVE);

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        GetMenuString(GetSystemMenu(GetParent(hwnd),FALSE),SC_SIZE,tch,COUNTOF(tch),MF_BYCOMMAND);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_STRING|MF_ENABLED,SC_SIZE,tch);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_SEPARATOR,0,nullptr);

        SetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP),GWL_STYLE,
                         GetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP),GWL_STYLE)|SBS_SIZEGRIP|WS_CLIPSIBLINGS);

        int const cGrip = GetSystemMetricsForDpi(SM_CXHTHUMB,dpi);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP),nullptr,cxClient-cGrip,
                     cyClient-cGrip,cGrip,cGrip,SWP_NOZORDER);

        _LimitPathField(hwnd, IDC_GOTO, CB_LIMITTEXT);
        SendDlgItemMessage(hwnd,IDC_GOTO,CB_SETEXTENDEDUI,TRUE,0);

        for (int i = 0; i < HISTORY_ITEMS; i++) {
            if (!g_mHistory.psz[i].empty()) {
                int const iItem = static_cast<int>(SendDlgItemMessage(hwnd,IDC_GOTO,
                                                    CB_FINDSTRINGEXACT,static_cast<WPARAM>(-1),reinterpret_cast<LPARAM>(g_mHistory.psz[i].c_str())));
                if (iItem != LB_ERR) {
                    SendDlgItemMessage(hwnd,IDC_GOTO,CB_DELETESTRING,iItem,0);
                }
                SendDlgItemMessage(hwnd,IDC_GOTO,CB_INSERTSTRING,0,
                                   reinterpret_cast<LPARAM>(g_mHistory.psz[i].c_str()));
            }
        }

        COMBOBOXINFO cbi;
        cbi.cbSize = sizeof(COMBOBOXINFO);
        if (GetComboBoxInfo(GetDlgItem(hwnd,IDC_GOTO),&cbi)) {
            SHAutoComplete(cbi.hwndItem,SHACF_FILESYSTEM);
        }

        CenterDlgInParent(hwnd);
    }
    return TRUE;


    case WM_DESTROY: {
        RECT rc;
        GetWindowRect(hwnd,&rc);
        Settings.cxGotoDlg = rc.right-rc.left;
    }
    return FALSE;


    case WM_SIZE: {
        RECT rc;

        int const dxClient = LOWORD(lParam) - cxClient;
        int const dyClient = HIWORD(lParam) - cyClient;
        cxClient = LOWORD(lParam);
        cyClient = HIWORD(lParam);

        GetWindowRect(GetDlgItem(hwnd,IDC_RESIZEGRIP),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDC_RESIZEGRIP),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDOK),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDOK),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDOK),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDCANCEL),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDCANCEL),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDCANCEL),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_GOTO),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_GOTO),nullptr,0,0,rc.right-rc.left+dxClient,rc.bottom-rc.top,SWP_NOZORDER|SWP_NOMOVE);
        InvalidateRect(GetDlgItem(hwnd,IDC_GOTO),nullptr,TRUE);
    }
    return TRUE;


    case WM_DPICHANGED: {
        const RECT* rect = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    return TRUE;


    case WM_GETMINMAXINFO: {
        auto lpmmi = reinterpret_cast<LPMINMAXINFO>(lParam);
        lpmmi->ptMinTrackSize.x = mmiPtMinX;
        lpmmi->ptMinTrackSize.y = mmiPtMaxY;
        lpmmi->ptMaxTrackSize.y = mmiPtMaxY;
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_GOTO:
            EnableWindow(GetDlgItem(hwnd,IDOK),
                         (GetWindowTextLength(GetDlgItem(hwnd,IDC_GOTO)) ||
                          CB_ERR != SendDlgItemMessage(hwnd,IDC_GOTO,CB_GETCURSEL,0,0)));

            if (HIWORD(wParam) == CBN_CLOSEUP) {
                LONG lSelEnd = 0;
                SendDlgItemMessage(hwnd,IDC_GOTO,CB_GETEDITSEL,0,reinterpret_cast<LPARAM>(&lSelEnd));
                SendDlgItemMessage(hwnd,IDC_GOTO,CB_SETEDITSEL,0,MAKELPARAM(lSelEnd,lSelEnd));
            }
            break;


        case IDOK: {
            std::wstring const path = _GetDlgItemString(hwnd, IDC_GOTO);

            if (!path.empty()) {
                EndDialog(hwnd,IDOK);
                DisplayPath(Path_UnQuoteSpacesView(path),IDS_ERR_CMDLINE);
            }

            else
                EnableWindow(GetDlgItem(hwnd,IDOK),
                             (GetWindowTextLength(GetDlgItem(hwnd,IDC_GOTO)) ||
                              CB_ERR != SendDlgItemMessage(hwnd,IDC_GOTO,CB_GETCURSEL,0,0)));
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  GotoDlg()
//
//
INT_PTR GotoDlg(HWND hwnd)
{
    return ThemedDialogBox(g_hLngResContainer,MAKEINTRESOURCE(IDD_GOTO),hwnd,GotoDlgProc);
}


//=============================================================================
//
//  AboutDlgProc()
//
INT_PTR CALLBACK AboutDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static HFONT hFontTitle;

    switch(umsg) {
    case WM_INITDIALOG: {
        LOGFONT lf;

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        SetDlgItemText(hwnd,IDC_VERSION,VERSION_FILEVERSION_LONG);
        SetDlgItemText(hwnd,IDC_COPYRIGHT,VERSION_LEGALCOPYRIGHT_LONG);
        SetDlgItemText(hwnd,IDC_AUTHORNAME,VERSION_AUTHORNAME);

        if (hFontTitle) {
            DeleteObject(hFontTitle);
        }

        if (nullptr == (hFontTitle = reinterpret_cast<HFONT>(SendDlgItemMessage(hwnd, IDC_VERSION, WM_GETFONT, 0, 0)))) {
            hFontTitle = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        }
        GetObject(hFontTitle,sizeof(LOGFONT),&lf);
        lf.lfWeight = FW_BOLD;
        lf.lfWidth = 8;
        lf.lfHeight = 22;
        hFontTitle = CreateFontIndirect(&lf);
        SendDlgItemMessage(hwnd,IDC_VERSION,WM_SETFONT,reinterpret_cast<WPARAM>(hFontTitle),TRUE);

        WCHAR wch[256];
        if (GetDlgItem(hwnd,IDC_WEBPAGE) == nullptr) {
            SetDlgItemText(hwnd,IDC_WEBPAGE2,VERSION_WEBPAGEDISPLAY);
            ShowWindow(GetDlgItem(hwnd,IDC_WEBPAGE2),SW_SHOWNORMAL);
        } else {
            StringCchPrintf(wch, COUNTOF(wch), L"<A>%s</A>", VERSION_WEBPAGEDISPLAY);
            SetDlgItemText(hwnd,IDC_WEBPAGE,wch);
        }

        if (GetDlgItem(hwnd,IDC_EMAIL) == nullptr) {
            SetDlgItemText(hwnd,IDC_EMAIL2,VERSION_FBWEBPAGEDISPLAY);
            ShowWindow(GetDlgItem(hwnd,IDC_EMAIL2),SW_SHOWNORMAL);
        } else {
            StringCchPrintf(wch, COUNTOF(wch), L"<A>%s</A>", VERSION_FBWEBPAGEDISPLAY);
            SetDlgItemText(hwnd,IDC_EMAIL,wch);
        }

        GetLngString(IDS_MUI_TRANSL_AUTHOR, wch, COUNTOF(wch));
        SetDlgItemText(hwnd, IDC_TRANSL_AUTH, wch);

        CenterDlgInParent(hwnd);
    }
    return TRUE;



    case WM_NOTIFY: {
        auto pnmhdr = reinterpret_cast<LPNMHDR>(lParam);
        switch (pnmhdr->code) {

        case NM_CLICK:
        case NM_RETURN: {
            if (pnmhdr->idFrom == IDC_WEBPAGE) {
                ShellExecute(hwnd,L"open",L"https://www.flos-freeware.ch",nullptr,nullptr,SW_SHOWNORMAL);
            } else if (pnmhdr->idFrom == IDC_EMAIL) {
                ShellExecute(hwnd,L"open",L"mailto:florian.balmer@gmail.com",nullptr,nullptr,SW_SHOWNORMAL);
            }
        }
        break;
        }
    }
    break;

    case WM_COMMAND:

        switch(LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL:
            EndDialog(hwnd,IDOK);
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  GeneralPageProc
//
//

INT_PTR CALLBACK GeneralPageProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch (umsg) {

    case WM_INITDIALOG:

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        if (!g_wchIniFile.empty()) {
            if (Settings.bSaveSettings) {
                CheckDlgButton(hwnd,IDC_SAVESETTINGS,BST_CHECKED);
            }
        } else {
            EnableWindow(GetDlgItem(hwnd,IDC_SAVESETTINGS),FALSE);
        }

        if (Settings.bSingleClick) {
            CheckDlgButton(hwnd,IDC_SINGLECLICK,BST_CHECKED);
        }

        if (Settings.bTrackSelect) {
            CheckDlgButton(hwnd,IDC_TRACKSELECT,BST_CHECKED);
        }

        if (Settings.bFullRowSelect) {
            CheckDlgButton(hwnd,IDC_FULLROWSELECT,BST_CHECKED);
        }

        if (Settings.bFocusEdit) {
            CheckDlgButton(hwnd,IDC_FOCUSEDIT,BST_CHECKED);
        }

        if (Settings.bAlwaysOnTop) {
            CheckDlgButton(hwnd,IDC_ALWAYSONTOP,BST_CHECKED);
        }

        if (Settings.bMinimizeToTray) {
            CheckDlgButton(hwnd,IDC_MINIMIZETOTRAY,BST_CHECKED);
        }

        if (IniFileGetLong(g_wchIniFile.c_str(), L"Settings2", L"ReuseWindow", 1)) {
            CheckDlgButton(hwnd, IDC_REUSEWINDOW, BST_CHECKED);
        }
        return TRUE;


    case WM_NOTIFY:

        switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {

        case PSN_APPLY:

            if (IsWindowEnabled(GetDlgItem(hwnd,IDC_SAVESETTINGS))) {
                if (IsDlgButtonChecked(hwnd,IDC_SAVESETTINGS)) {
                    Settings.bSaveSettings = true;
                } else {
                    Settings.bSaveSettings = false;
                }
            }

            if (IsDlgButtonChecked(hwnd,IDC_SINGLECLICK)) {
                Settings.bSingleClick = true;
            } else {
                Settings.bSingleClick = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_TRACKSELECT)) {
                Settings.bTrackSelect = true;
            } else {
                Settings.bTrackSelect = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_FULLROWSELECT)) {
                Settings.bFullRowSelect = true;
            } else {
                Settings.bFullRowSelect  = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_FOCUSEDIT)) {
                Settings.bFocusEdit = true;
            } else {
                Settings.bFocusEdit = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_ALWAYSONTOP)) {
                Settings.bAlwaysOnTop = true;
            } else {
                Settings.bAlwaysOnTop = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_MINIMIZETOTRAY)) {
                Settings.bMinimizeToTray = true;
            } else {
                Settings.bMinimizeToTray = false;
            }

            int const rw = IsDlgButtonChecked(hwnd, IDC_REUSEWINDOW) ? 1 : 0;
            IniFileSetLong(g_wchIniFile.c_str(), L"Settings2", L"ReuseWindow", rw);

            SetWindowLongPtr(hwnd,DWLP_MSGRESULT,PSNRET_NOERROR);

            return TRUE;

        }

    }

    UNREFERENCED_PARAMETER(wParam);

    return FALSE;
}


//=============================================================================
//
//  AdvancedPageProc
//
//
INT_PTR CALLBACK AdvancedPageProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch (umsg) {

    case WM_INITDIALOG:

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        if (Settings.bClearReadOnly) {
            CheckDlgButton(hwnd,IDC_CLEARREADONLY,BST_CHECKED);
        }

        if (Settings.bRenameOnCollision) {
            CheckDlgButton(hwnd,IDC_RENAMEONCOLLISION,BST_CHECKED);
        }

        if (Settings.fUseRecycleBin) {
            CheckDlgButton(hwnd,IDC_USERECYCLEBIN,BST_CHECKED);
        }

        if (Settings.fNoConfirmDelete) {
            CheckDlgButton(hwnd,IDC_NOCONFIRMDELETE,BST_CHECKED);
        }

        if (Settings.iStartupDir) {
            CheckDlgButton(hwnd,IDC_STARTUPDIR,BST_CHECKED);
            if (Settings.iStartupDir == 1) {
                CheckRadioButton(hwnd,IDC_GOTOMRU,IDC_GOTOFAV,IDC_GOTOMRU);
            } else {
                CheckRadioButton(hwnd,IDC_GOTOMRU,IDC_GOTOFAV,IDC_GOTOFAV);
            }
        } else {
            CheckRadioButton(hwnd,IDC_GOTOMRU,IDC_GOTOFAV,IDC_GOTOMRU);
            EnableWindow(GetDlgItem(hwnd,IDC_GOTOMRU),FALSE);
            EnableWindow(GetDlgItem(hwnd,IDC_GOTOFAV),FALSE);
        }

        if (Settings.iEscFunction) {
            CheckDlgButton(hwnd,IDC_ESCFUNCTION,BST_CHECKED);
            if (Settings.iEscFunction == 1) {
                CheckRadioButton(hwnd,IDC_ESCMIN,IDC_ESCEXIT,IDC_ESCMIN);
            } else {
                CheckRadioButton(hwnd,IDC_ESCMIN,IDC_ESCEXIT,IDC_ESCEXIT);
            }
        } else {
            CheckRadioButton(hwnd,IDC_ESCMIN,IDC_ESCEXIT,IDC_ESCMIN);
            EnableWindow(GetDlgItem(hwnd,IDC_ESCMIN),FALSE);
            EnableWindow(GetDlgItem(hwnd,IDC_ESCEXIT),FALSE);
        }

        return TRUE;


    case WM_COMMAND:

        if (LOWORD(wParam) == IDC_STARTUPDIR) {
            if (IsDlgButtonChecked(hwnd,IDC_STARTUPDIR)) {
                EnableWindow(GetDlgItem(hwnd,IDC_GOTOMRU),TRUE);
                EnableWindow(GetDlgItem(hwnd,IDC_GOTOFAV),TRUE);
            } else {
                EnableWindow(GetDlgItem(hwnd,IDC_GOTOMRU),FALSE);
                EnableWindow(GetDlgItem(hwnd,IDC_GOTOFAV),FALSE);
            }
        }

        else if (LOWORD(wParam) == IDC_ESCFUNCTION) {
            if (IsDlgButtonChecked(hwnd,IDC_ESCFUNCTION)) {
                EnableWindow(GetDlgItem(hwnd,IDC_ESCMIN),TRUE);
                EnableWindow(GetDlgItem(hwnd,IDC_ESCEXIT),TRUE);
            } else {
                EnableWindow(GetDlgItem(hwnd,IDC_ESCMIN),FALSE);
                EnableWindow(GetDlgItem(hwnd,IDC_ESCEXIT),FALSE);
            }
        }

        return TRUE;


    case WM_NOTIFY:

        switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {

        case PSN_APPLY:

            if (IsDlgButtonChecked(hwnd,IDC_CLEARREADONLY)) {
                Settings.bClearReadOnly = true;
            } else {
                Settings.bClearReadOnly = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_RENAMEONCOLLISION)) {
                Settings.bRenameOnCollision = true;
            } else {
                Settings.bRenameOnCollision = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_USERECYCLEBIN)) {
                Settings.fUseRecycleBin = true;
            } else {
                Settings.fUseRecycleBin = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_NOCONFIRMDELETE)) {
                Settings.fNoConfirmDelete = true;
            } else {
                Settings.fNoConfirmDelete = false;
            }

            if (IsDlgButtonChecked(hwnd,IDC_STARTUPDIR)) {
                if (IsDlgButtonChecked(hwnd,IDC_GOTOMRU)) {
                    Settings.iStartupDir = 1;
                } else {
                    Settings.iStartupDir = 2;
                }
            } else {
                Settings.iStartupDir = 0;
            }

            if (IsDlgButtonChecked(hwnd,IDC_ESCFUNCTION)) {
                if (IsDlgButtonChecked(hwnd,IDC_ESCMIN)) {
                    Settings.iEscFunction = 1;
                } else {
                    Settings.iEscFunction = 2;
                }
            } else {
                Settings.iEscFunction = 0;
            }

            SetWindowLongPtr(hwnd,DWLP_MSGRESULT,PSNRET_NOERROR);

            return TRUE;

        }

    }

    return FALSE;

}


//=============================================================================
//
//  ItemsPageProc
//
//

INT_PTR CALLBACK ItemsPageProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static bool m_bDefCrNoFilt;
    static bool m_bDefCrFilter;

    static COLORREF m_crNoFilt;
    static COLORREF m_crFilter;

    static HBRUSH m_hbrNoFilt;
    static HBRUSH m_hbrFilter;

    CHOOSECOLOR cc;

    switch (umsg) {

    case WM_INITDIALOG:

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        m_bDefCrNoFilt = Settings.bDefCrNoFilt;
        m_bDefCrFilter = Settings.bDefCrFilter;

        m_crNoFilt = Settings.crNoFilt;
        m_crFilter = Settings.crFilter;

        m_hbrNoFilt = CreateSolidBrush(m_crNoFilt);
        m_hbrFilter = CreateSolidBrush(m_crFilter);

        if (m_bDefCrNoFilt) {
            CheckRadioButton(hwnd,IDC_COLOR_DEF1,IDC_COLOR_CUST1,IDC_COLOR_DEF1);
            EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK1),FALSE);
        } else {
            CheckRadioButton(hwnd,IDC_COLOR_DEF1,IDC_COLOR_CUST1,IDC_COLOR_CUST1);
        }

        if (m_bDefCrFilter) {
            CheckRadioButton(hwnd,IDC_COLOR_DEF2,IDC_COLOR_CUST2,IDC_COLOR_DEF2);
            EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK2),FALSE);
        } else {
            CheckRadioButton(hwnd,IDC_COLOR_DEF2,IDC_COLOR_CUST2,IDC_COLOR_CUST2);
        }

        return TRUE;


    case WM_DESTROY:

        DeleteObject(m_hbrNoFilt);
        DeleteObject(m_hbrFilter);

        return FALSE;


    case WM_COMMAND:

        switch (LOWORD(wParam)) {
        case IDC_COLOR_DEF1:
        case IDC_COLOR_CUST1:
            if (IsDlgButtonChecked(hwnd,IDC_COLOR_CUST1)) {
                m_bDefCrNoFilt = false;
                EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK1),TRUE);
            }

            else {
                m_bDefCrNoFilt = true;
                EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK1),FALSE);
            }

            InvalidateRect(GetDlgItem(hwnd,IDC_COLOR_SAMP1),nullptr,TRUE);
            break;

        case IDC_COLOR_DEF2:
        case IDC_COLOR_CUST2:
            if (IsDlgButtonChecked(hwnd,IDC_COLOR_CUST2)) {
                m_bDefCrFilter = false;
                EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK2),TRUE);
            }

            else {
                m_bDefCrFilter = true;
                EnableWindow(GetDlgItem(hwnd,IDC_COLOR_PICK2),FALSE);
            }

            InvalidateRect(GetDlgItem(hwnd,IDC_COLOR_SAMP2),nullptr,TRUE);
            break;

        case IDC_COLOR_PICK1:
            ZeroMemory(&cc,sizeof(CHOOSECOLOR));

            cc.lStructSize = sizeof(CHOOSECOLOR);
            cc.hwndOwner = hwnd;
            cc.rgbResult = m_crNoFilt;
            cc.lpCustColors = Settings.crCustom;
            cc.Flags = CC_RGBINIT | CC_SOLIDCOLOR;

            if (ChooseColor(&cc)) {
                DeleteObject(m_hbrNoFilt);
                m_crNoFilt = cc.rgbResult;
                m_hbrNoFilt = CreateSolidBrush(m_crNoFilt);
            }

            InvalidateRect(GetDlgItem(hwnd,IDC_COLOR_SAMP1),nullptr,TRUE);
            break;

        case IDC_COLOR_PICK2:
            ZeroMemory(&cc,sizeof(CHOOSECOLOR));

            cc.lStructSize = sizeof(CHOOSECOLOR);
            cc.hwndOwner = hwnd;
            cc.rgbResult = m_crFilter;
            cc.lpCustColors = Settings.crCustom;
            cc.Flags = CC_RGBINIT | CC_SOLIDCOLOR;

            if (ChooseColor(&cc)) {
                DeleteObject(m_hbrFilter);
                m_crFilter = cc.rgbResult;
                m_hbrFilter = CreateSolidBrush(m_crFilter);
            }

            InvalidateRect(GetDlgItem(hwnd,IDC_COLOR_SAMP2),nullptr,TRUE);
            break;
        }

        return TRUE;


    case WM_NOTIFY:

        switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {

        case PSN_APPLY:

            Settings.bDefCrNoFilt = m_bDefCrNoFilt;
            Settings.bDefCrFilter = m_bDefCrFilter;

            Settings.crNoFilt = m_crNoFilt;
            Settings.crFilter = m_crFilter;

            SetWindowLongPtr(hwnd,DWLP_MSGRESULT,PSNRET_NOERROR);

            return TRUE;

        }

    case WM_CTLCOLORSTATIC:

        if (!m_bDefCrNoFilt && GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == IDC_COLOR_SAMP1) {
            return reinterpret_cast<LRESULT>(m_hbrNoFilt);
        }

        else if (!m_bDefCrFilter && GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == IDC_COLOR_SAMP2) {
            return reinterpret_cast<LRESULT>(m_hbrFilter);
        }

        else {
            return FALSE;
        }

    }

    return FALSE;

}


//=============================================================================
//
//  ProgPageProc
//
//
INT_PTR CALLBACK ProgPageProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch (umsg) {

    case WM_INITDIALOG: {

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        MakeBitmapButton(hwnd,IDC_BROWSE_Q,g_hInstance,IDB_OPEN);
        MakeBitmapButton(hwnd,IDC_BROWSE_F,g_hInstance,IDB_OPEN);

        std::wstring quickview;
        Path_AppendQuotedSpaces(quickview, Settings.szQuickview, false);
        if (!Settings.szQuickviewParams.empty()) {
            quickview += L' ';
            quickview += Settings.szQuickviewParams;
        }
        _LimitPathField(hwnd, IDC_QUICKVIEW, EM_LIMITTEXT);
        SetDlgItemText(hwnd,IDC_QUICKVIEW,quickview.c_str());
        SHAutoComplete(GetDlgItem(hwnd,IDC_QUICKVIEW),SHACF_FILESYSTEM);

        _LimitPathField(hwnd, IDC_FAVORITES, EM_LIMITTEXT);
        SetDlgItemText(hwnd,IDC_FAVORITES, Settings.tchFavoritesDir.c_str());
        SHAutoComplete(GetDlgItem(hwnd,IDC_FAVORITES),SHACF_FILESYSTEM);
    }
    return TRUE;


    case WM_DESTROY:
        DeleteBitmapButton(hwnd,IDC_BROWSE_Q);
        DeleteBitmapButton(hwnd,IDC_BROWSE_F);
        return FALSE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_BROWSE_Q: {
            std::wstring file;
            std::wstring params;
            WCHAR szTitle[32];
            WCHAR szFilter[256];

            ExtractFirstArgument(_GetDlgItemString(hwnd, IDC_QUICKVIEW).c_str(),file,params);

            GetLngString(IDS_GETQUICKVIEWER,szTitle,COUNTOF(szTitle));
            GetLngString(IDS_FILTER_EXE,szFilter,COUNTOF(szFilter));
            PrepareFilterStr(szFilter);

            IFileOpenDialog *pfd = nullptr;
            HRESULT hr = CoCreateInstance(
                CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                IID_IFileOpenDialog, reinterpret_cast<void **>(&pfd));
            if (SUCCEEDED(hr)) {
                DWORD dwOptions = 0;
                pfd->GetOptions(&dwOptions);
                pfd->SetOptions(dwOptions
                    | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT
                    | FOS_PATHMUSTEXIST | FOS_SHAREAWARE | FOS_NODEREFERENCELINKS
                    | FOS_FORCEFILESYSTEM);

                pfd->SetTitle(szTitle);

                // Convert double-null filter to COMDLG_FILTERSPEC
                COMDLG_FILTERSPEC filterSpec[8];
                int filterCount = 0;
                LPCWSTR p = szFilter;
                while (*p && filterCount < COUNTOF(filterSpec)) {
                    filterSpec[filterCount].pszName = p;
                    p += wcslen(p) + 1;
                    if (*p == L'\0') break;
                    filterSpec[filterCount].pszSpec = p;
                    p += wcslen(p) + 1;
                    ++filterCount;
                }
                if (filterCount > 0) {
                    pfd->SetFileTypes(static_cast<UINT>(filterCount), filterSpec);
                }

                if (!file.empty()) {
                    pfd->SetFileName(file.c_str());
                }

                hr = pfd->Show(hwnd);
                if (SUCCEEDED(hr)) {
                    IShellItem *psiResult = nullptr;
                    hr = pfd->GetResult(&psiResult);
                    if (SUCCEEDED(hr)) {
                        LPWSTR pszPath = nullptr;
                        hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
                        if (SUCCEEDED(hr) && pszPath) {
                            std::wstring command;
                            Path_AppendQuotedSpaces(command, pszPath, false);
                            CoTaskMemFree(pszPath);
                            if (!params.empty()) {
                                command += L' ';
                                command += params;
                            }
                            SetDlgItemText(hwnd,IDC_QUICKVIEW,command.c_str());
                        }
                        psiResult->Release();
                    }
                }
                pfd->Release();
            }

            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);
        }
        break;

        case IDC_BROWSE_F: {
            std::wstring folder(Path_UnQuoteSpacesView(_GetDlgItemString(hwnd, IDC_FAVORITES)));

            if (GetDirectory(hwnd, IDS_FAVORITES, folder, folder.c_str(), false)) {
                SetDlgItemText(hwnd, IDC_FAVORITES, folder.c_str());
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);
        }
        break;

        }

        return TRUE;


    case WM_NOTIFY:

        switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {

        case PSN_APPLY: {

            std::wstring const quickview = _GetDlgItemString(hwnd, IDC_QUICKVIEW);
            if (quickview.empty()) {

                std::wstring const viewer = SystemQuickviewPath();
                Settings.szQuickview.clear();
                Path_AppendQuotedSpaces(Settings.szQuickview, viewer, false);
                Settings.szQuickviewParams.clear();
            } else {
                ExtractFirstArgument(quickview.c_str(), Settings.szQuickview, Settings.szQuickviewParams);
            }

            std::wstring const previousFavorites(Settings.tchFavoritesDir);
            std::wstring const favorites = _GetDlgItemString(hwnd, IDC_FAVORITES);
            if (favorites.empty()) {
                Settings.tchFavoritesDir = GetDefaultFavoritesDir();
            } else {
                Settings.tchFavoritesDir = Path_UnQuoteSpacesView(favorites);
            }

            if (Path_StrgComparePathText(previousFavorites.c_str(), Settings.tchFavoritesDir.c_str()) != 0) {
                Settings.bNP3sFavoritesSettings = false;
            }

            SetWindowLongPtr(hwnd,DWLP_MSGRESULT,PSNRET_NOERROR);

        }
        return TRUE;
        }
    }
    return FALSE;
}


//=============================================================================
//
//  OptionsPropSheet
//
//

INT_PTR OptionsPropSheet(HWND hwnd,HINSTANCE hInstance)
{

    PROPSHEETPAGE   psp[4] = {};

    psp[0].dwSize      = sizeof(PROPSHEETPAGE);
    psp[0].dwFlags     = PSP_DLGINDIRECT;
    psp[0].hInstance   = hInstance;
    psp[0].pResource   = LoadThemedDialogTemplate(MAKEINTRESOURCE(IDPP_GENERAL),hInstance);
    psp[0].pfnDlgProc  = GeneralPageProc;

    psp[1].dwSize      = sizeof(PROPSHEETPAGE);
    psp[1].dwFlags     = PSP_DLGINDIRECT;
    psp[1].hInstance   = hInstance;
    psp[1].pResource   = LoadThemedDialogTemplate(MAKEINTRESOURCE(IDPP_ADVANCED),hInstance);
    psp[1].pfnDlgProc  = AdvancedPageProc;

    psp[2].dwSize      = sizeof(PROPSHEETPAGE);
    psp[2].dwFlags     = PSP_DLGINDIRECT;
    psp[2].hInstance   = hInstance;
    psp[2].pResource   = LoadThemedDialogTemplate(MAKEINTRESOURCE(IDPP_ITEMS),hInstance);
    psp[2].pfnDlgProc  = ItemsPageProc;

    psp[3].dwSize      = sizeof(PROPSHEETPAGE);
    psp[3].dwFlags     = PSP_DLGINDIRECT;
    psp[3].hInstance   = hInstance;
    psp[3].pResource   = LoadThemedDialogTemplate(MAKEINTRESOURCE(IDPP_PROG),hInstance);
    psp[3].pfnDlgProc  = ProgPageProc;

    PROPSHEETHEADER psh = {};
    psh.dwSize      = sizeof(PROPSHEETHEADER);
    psh.dwFlags     = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW | PSH_PROPTITLE | PSH_USEHICON;
    psh.hwndParent  = hwnd;
    psh.hInstance   = hInstance;
    psh.hIcon       = g_hDlgIconSmall;
    psh.pszCaption  = L"MiniPath";
    psh.nPages      = 4;
    psh.nStartPage  = 0;
    psh.ppsp        = psp;

    INT_PTR const nResult = PropertySheet(&psh);

    if (psp[0].pResource) {
        LocalFree(const_cast<DLGTEMPLATE*>(psp[0].pResource));
    }
    if (psp[1].pResource) {
        LocalFree(const_cast<DLGTEMPLATE*>(psp[1].pResource));
    }
    if (psp[2].pResource) {
        LocalFree(const_cast<DLGTEMPLATE*>(psp[2].pResource));
    }
    if (psp[3].pResource) {
        LocalFree(const_cast<DLGTEMPLATE*>(psp[3].pResource));
    }

    // Apply the results
    if (nResult) {
        if (Settings.bAlwaysOnTop) {
            SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
        } else {
            SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
        }

        if (Settings.bTrackSelect)
            ListView_SetExtendedListViewStyleEx(hwndDirList,
                                                LVS_EX_TRACKSELECT|LVS_EX_ONECLICKACTIVATE,
                                                LVS_EX_TRACKSELECT|LVS_EX_ONECLICKACTIVATE);
        else
            ListView_SetExtendedListViewStyleEx(hwndDirList,
                                                LVS_EX_TRACKSELECT|LVS_EX_ONECLICKACTIVATE,0);

        if (Settings.bFullRowSelect) {
            ListView_SetExtendedListViewStyleEx(hwndDirList,
                                                LVS_EX_FULLROWSELECT,
                                                LVS_EX_FULLROWSELECT);
            SetExplorerTheme(hwndDirList);
        } else {
            ListView_SetExtendedListViewStyleEx(hwndDirList,
                                                LVS_EX_FULLROWSELECT,0);
            SetTheme(hwndDirList,L"Listview");
        }

        if (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrFilter) ? GetModeTextColor(UseDarkMode()) : Settings.crFilter);
            ListView_RedrawItems(hwndDirList,0,ListView_GetItemCount(hwndDirList)-1);
        } else {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrNoFilt) ? GetModeTextColor(UseDarkMode()) : Settings.crNoFilt);
            ListView_RedrawItems(hwndDirList,0,ListView_GetItemCount(hwndDirList)-1);
        }

    }
    return(nResult);
}


//=============================================================================
//
//  GetFilterDlgProc()
//
//

static HWND  s_hWnd = nullptr;
static HMENU s_hMenu = nullptr;
static DWORD s_dwIndex = 0;
static DWORD s_dwCheck = 0xFFFF; // index of current filter
static WCHAR s_szTypedFilter[512];


static void CALLBACK _AppendFilterMenu(LPCWSTR pszFilterName, LPCWSTR pszFilterValue)
{
    AppendMenu(s_hMenu, MF_ENABLED | MF_STRING, 1234 + s_dwIndex, pszFilterName);

    // Find description for current filter

    if ((StrEqualsOrdinalI(pszFilterValue,           s_szTypedFilter) && IsDlgButtonChecked(s_hWnd, IDC_NEGFILTER) != BST_CHECKED) ||
            (StrEqualsOrdinalI(CharNext(pszFilterValue), s_szTypedFilter) && IsDlgButtonChecked(s_hWnd, IDC_NEGFILTER) == BST_CHECKED && *pszFilterValue == L'-')) {
        s_dwCheck = s_dwIndex;
    }
    s_dwIndex++;
}


INT_PTR CALLBACK GetFilterDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch(umsg) {

    case WM_INITDIALOG: {
        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        MakeBitmapButton(hwnd,IDC_BROWSEFILTER,nullptr,OBM_COMBO);

        SendDlgItemMessage(hwnd,IDC_FILTER,EM_LIMITTEXT,COUNTOF(Settings.tchFilter)-1,0);
        SetDlgItemText(hwnd,IDC_FILTER, Settings.tchFilter);

        CheckDlgButton(hwnd,IDC_NEGFILTER, DlgBtnChk(Settings.bNegFilter));

        CenterDlgInParent(hwnd);
    }
    return TRUE;


    case WM_DESTROY:
        DeleteBitmapButton(hwnd,IDC_BROWSEFILTER);
        return FALSE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {
        case IDC_BROWSEFILTER: {
            s_hWnd = hwnd;
            s_dwIndex = 0;
            s_dwCheck = 0xFFFF; // index of current filter
            s_hMenu = CreatePopupMenu();
            GetDlgItemText(hwnd, IDC_FILTER, s_szTypedFilter, COUNTOF(s_szTypedFilter));

            IniFileIterateSection(g_wchIniFile.c_str(), L"Filters", _AppendFilterMenu);

            if (s_dwCheck != 0xFFFF) { // check description for current filter
                CheckMenuRadioItem(s_hMenu, 0, s_dwIndex, s_dwCheck, MF_BYPOSITION);
            }
            if (s_dwIndex > 0) { // at least 1 item exists
                RECT rc;
                GetWindowRect(GetDlgItem(hwnd,IDC_BROWSEFILTER),&rc);
                //MapWindowPoints(hwnd,NULL,(POINT*)&rc,2);
                // Seems that TrackPopupMenuEx() works with client coords...?

                DWORD const dwCmd = TrackPopupMenuEx(s_hMenu,
                                                     TPM_RETURNCMD|TPM_LEFTBUTTON|TPM_RIGHTBUTTON,
                                                     rc.left+1,rc.bottom+1,hwnd,nullptr);

                if (dwCmd > 0) {
                    WCHAR tchName[256];
                    WCHAR tchValue[256];
                    GetMenuString(s_hMenu,dwCmd,tchName,COUNTOF(tchName),MF_BYCOMMAND);

                    if (IniFileGetString(g_wchIniFile.c_str(), L"Filters", tchName, L"", tchValue, COUNTOF(tchValue))) {
                        if (tchValue[0] == L'-') { // Negative Filter
                            if (tchValue[1]) {
                                SetDlgItemText(hwnd,IDC_FILTER,&tchValue[1]);
                                CheckDlgButton(hwnd,IDC_NEGFILTER,BST_CHECKED);
                            } else {
                                MessageBeep(0);
                            }
                        } else {
                            SetDlgItemText(hwnd,IDC_FILTER,tchValue);
                            CheckDlgButton(hwnd,IDC_NEGFILTER,BST_UNCHECKED);
                        }
                    } else {
                        MessageBeep(0);
                    }
                }
            } else {
                ErrorMessage(0,IDS_ERR_FILTER);
            }

            DestroyMenu(s_hMenu);
            s_hMenu = nullptr;

            PostMessage(hwnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(hwnd,IDC_FILTER)),1);
        }
        break;


        case IDOK:
            if (GetDlgItemText(hwnd,IDC_FILTER, Settings.tchFilter,COUNTOF(Settings.tchFilter)-1)) {
                Settings.bNegFilter = IsDlgButtonChecked(hwnd,IDC_NEGFILTER)?true:false;
            } else {
                StringCchCopy(Settings.tchFilter, COUNTOF(Settings.tchFilter), L"*.*");
                Settings.bNegFilter = false;
            }
            EndDialog(hwnd,IDOK);
            break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    UNREFERENCED_PARAMETER(lParam);

    return FALSE;
}


//=============================================================================
//
//  GetFilterDlg()
//
//
bool GetFilterDlg(HWND hwnd)
{

    WCHAR tchOldFilter[DL_FILTER_BUFSIZE];
    bool bOldNegFilter;

    StringCchCopy(tchOldFilter, COUNTOF(tchOldFilter), Settings.tchFilter);
    bOldNegFilter = Settings.bNegFilter;

    if (IDOK == ThemedDialogBox(g_hLngResContainer,MAKEINTRESOURCE(IDD_FILTER),hwnd,GetFilterDlgProc)) {
        if (StrEqualsOrdinalI(Settings.tchFilter,tchOldFilter) && (bOldNegFilter == Settings.bNegFilter)) {
            return(false);    // Old and new filters are identical
        } else {
            return(true);
        }
    }

    return(false);

}


// Data structure used in file operation dialogs
struct FILEOPDLGDATA {
    std::wstring source;
    std::wstring destination;
    UINT wFunc = 0;
};

using LPFILEOPDLGDATA = FILEOPDLGDATA*;


//=============================================================================
//
//  RenameFileDlgProc()
//
//
INT_PTR CALLBACK RenameFileDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch(umsg) {

        LPFILEOPDLGDATA lpfod;

    case WM_INITDIALOG:
        lpfod = reinterpret_cast<LPFILEOPDLGDATA>(lParam);
        SetWindowLongPtr(hwnd,DWLP_USER,reinterpret_cast<LONG_PTR>(lpfod));

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        SetDlgItemText(hwnd,IDC_OLDNAME,lpfod->source.c_str());
        SetDlgItemText(hwnd,IDC_NEWNAME,lpfod->source.c_str());
        _LimitPathField(hwnd, IDC_NEWNAME, EM_LIMITTEXT);
        SendDlgItemMessage(hwnd,IDC_NEWNAME,EM_SETMODIFY,0,0);

        CenterDlgInParent(hwnd);
        return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_NEWNAME:
            EnableWindow(GetDlgItem(hwnd,IDOK),
                         GetWindowTextLength(GetDlgItem(hwnd,IDC_NEWNAME)));
            break;


        case IDOK:
            if (!SendDlgItemMessage(hwnd,IDC_NEWNAME,EM_GETMODIFY,0,0)) {
                EndDialog(hwnd,IDCANCEL);
            } else {
                lpfod = reinterpret_cast<LPFILEOPDLGDATA>(static_cast<LONG_PTR>(GetWindowLongPtr(hwnd,DWLP_USER)));
                lpfod->destination = _GetDlgItemString(hwnd, IDC_NEWNAME);
                EndDialog(hwnd,IDOK);
            }
            break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  RenameFileDlg()
//
//
bool RenameFileDlg(HWND hwnd)
{

    DLITEM dli;
    FILEOPDLGDATA fod;
    SHFILEOPSTRUCT shfos;

    dli.mask = DLI_FILENAME;
    if (DirList_GetItem(hwndDirList,-1,&dli) != -1) {
        fod.source = GetFilenameStr(dli.szFileName.data());
    }

    else {
        return false;
    }

    if (IDOK == ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_RENAME),hwnd,RenameFileDlgProc,reinterpret_cast<LPARAM>(&fod))) {
        // fully qualified destination: the source's folder plus the new name
        std::wstring const destination = dli.szFileName.substr(0, static_cast<size_t>(GetFilenameStr(dli.szFileName.data()) - dli.szFileName.data())) + fod.destination;
        std::wstring const sourceList = FileOpList(dli.szFileName);
        std::wstring const destinationList = FileOpList(destination);

        ZeroMemory(&shfos,sizeof(SHFILEOPSTRUCT));
        shfos.hwnd = hwnd;
        shfos.wFunc = FO_RENAME;
        shfos.pFrom = sourceList.c_str();
        shfos.pTo = destinationList.c_str();
        shfos.fFlags = FOF_ALLOWUNDO;

        if (SHFileOperation(&shfos) == 0) { // success, select renamed item
            SHFILEINFO shfi = {};
            // refresh directory view
            SendMessage(hwnd,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
            // get new display name
            SHGetFileInfo(destination.c_str(),0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
            DirList_SelectItem(hwndDirList,shfi.szDisplayName,destination.c_str());
        }

        return true;

    }

    else {
        return false;
    }

}


//=============================================================================
//
//  CopyMoveDlgProc()
//
//
INT_PTR CALLBACK CopyMoveDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static int cxClient;
    static int cyClient;
    static int mmiPtMaxY;
    static int mmiPtMinX;

    switch(umsg) {

        LPFILEOPDLGDATA lpfod;

    case WM_INITDIALOG: {
        RECT rc;
        WCHAR tch[64];
        int cGrip;
        //FARPROC fp;
        COMBOBOXINFO cbi;

        GetClientRect(hwnd,&rc);
        cxClient = rc.right - rc.left;
        cyClient = rc.bottom - rc.top;

        // Apply WS_THICKFRAME BEFORE computing borders so styles match
        SetWindowLongPtr(hwnd,GWL_STYLE,GetWindowLongPtr(hwnd,GWL_STYLE)|WS_THICKFRAME);
        SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);

        UINT const dpi = GetDpiForWindow(hwnd);
        AdjustWindowRectExForDpi(&rc,GetWindowLong(hwnd,GWL_STYLE),FALSE,GetWindowLong(hwnd,GWL_EXSTYLE),dpi);
        mmiPtMinX = rc.right-rc.left;
        mmiPtMaxY = rc.bottom-rc.top;

        if (Settings.cxCopyMoveDlg < mmiPtMinX) {
            Settings.cxCopyMoveDlg = mmiPtMinX;
        }
        SetWindowPos(hwnd,nullptr,0,0,Settings.cxCopyMoveDlg,mmiPtMaxY,SWP_NOZORDER|SWP_NOMOVE);

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        GetMenuString(GetSystemMenu(GetParent(hwnd),FALSE),SC_SIZE,tch,COUNTOF(tch),MF_BYCOMMAND);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_STRING|MF_ENABLED,SC_SIZE,tch);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_SEPARATOR,0,nullptr);

        SetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP2),GWL_STYLE,
                         GetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP2),GWL_STYLE)|SBS_SIZEGRIP|WS_CLIPSIBLINGS);

        cGrip = GetSystemMetricsForDpi(SM_CXHTHUMB,dpi);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP2),nullptr,cxClient-cGrip,
                     cyClient-cGrip,cGrip,cGrip,SWP_NOZORDER);

        MakeBitmapButton(hwnd,IDC_BROWSEDESTINATION,g_hInstance,IDB_OPEN);

        lpfod = reinterpret_cast<LPFILEOPDLGDATA>(lParam);
        SetWindowLongPtr(hwnd,DWLP_USER,reinterpret_cast<LONG_PTR>(lpfod));

        MRU_LoadToCombobox(GetDlgItem(hwnd,IDC_DESTINATION),L"Copy/Move MRU");
        SendDlgItemMessage(hwnd,IDC_DESTINATION,CB_SETCURSEL,0,0);

        SetDlgItemText(hwnd,IDC_SOURCE,lpfod->source.c_str());
        _LimitPathField(hwnd, IDC_DESTINATION, CB_LIMITTEXT);

        SendDlgItemMessage(hwnd,IDC_DESTINATION,CB_SETEXTENDEDUI,TRUE,0);

        if (lpfod->wFunc == FO_COPY) {
            CheckRadioButton(hwnd,IDC_FUNCCOPY,IDC_FUNCMOVE,IDC_FUNCCOPY);
        } else {
            CheckRadioButton(hwnd,IDC_FUNCCOPY,IDC_FUNCMOVE,IDC_FUNCMOVE);
        }

        cbi.cbSize = sizeof(COMBOBOXINFO);
        if (GetComboBoxInfo(GetDlgItem(hwnd,IDC_DESTINATION),&cbi)) {
            SHAutoComplete(cbi.hwndItem,SHACF_FILESYSTEM);
        }

        CenterDlgInParent(hwnd);
    }
    return TRUE;


    case WM_DESTROY: {
        RECT rc;
        GetWindowRect(hwnd,&rc);
        Settings.cxCopyMoveDlg = rc.right-rc.left;

        DeleteBitmapButton(hwnd,IDC_BROWSEDESTINATION);
    }
    return FALSE;


    case WM_SIZE: {
        RECT rc;

        int const dxClient = LOWORD(lParam) - cxClient;
        int const dyClient = HIWORD(lParam) - cyClient;
        cxClient = LOWORD(lParam);
        cyClient = HIWORD(lParam);

        GetWindowRect(GetDlgItem(hwnd,IDC_RESIZEGRIP2),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP2),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDC_RESIZEGRIP2),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDOK),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDOK),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDOK),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDCANCEL),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDCANCEL),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDCANCEL),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_SOURCE),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_SOURCE),nullptr,0,0,rc.right-rc.left+dxClient,rc.bottom-rc.top,SWP_NOZORDER|SWP_NOMOVE);
        InvalidateRect(GetDlgItem(hwnd,IDC_SOURCE),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_DESTINATION),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_DESTINATION),nullptr,0,0,rc.right-rc.left+dxClient,rc.bottom-rc.top,SWP_NOZORDER|SWP_NOMOVE);
        InvalidateRect(GetDlgItem(hwnd,IDC_DESTINATION),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_BROWSEDESTINATION),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_BROWSEDESTINATION),nullptr,rc.left+dxClient,rc.top,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDC_BROWSEDESTINATION),nullptr,TRUE);
    }
    return TRUE;

    case WM_DPICHANGED: {
        const RECT* rect = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    return TRUE;

    case WM_GETMINMAXINFO: {
        auto lpmmi = reinterpret_cast<LPMINMAXINFO>(lParam);
        lpmmi->ptMinTrackSize.x = mmiPtMinX;
        lpmmi->ptMinTrackSize.y = mmiPtMaxY;
        lpmmi->ptMaxTrackSize.y = mmiPtMaxY;
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_DESTINATION:
            EnableWindow(GetDlgItem(hwnd,IDOK),
                         (GetWindowTextLength(GetDlgItem(hwnd,IDC_DESTINATION)) ||
                          CB_ERR != SendDlgItemMessage(hwnd,IDC_DESTINATION,CB_GETCURSEL,0,0)));
            break;


        case IDC_BROWSEDESTINATION: {
            std::wstring folder = _GetDlgItemString(hwnd, IDC_DESTINATION);
            (void)Path_ExpandEnvironment(folder); // unexpanded on failure
            if (GetDirectory(hwnd,IDS_COPYMOVE,folder,folder.c_str(),true)) {
                SetDlgItemText(hwnd,IDC_DESTINATION,folder.c_str());
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);
        }
        break;


        case IDOK:

            /*text*/
            lpfod = reinterpret_cast<LPFILEOPDLGDATA>(GetWindowLongPtr(hwnd,DWLP_USER));
            lpfod->destination = _GetDlgItemString(hwnd, IDC_DESTINATION);
            if (!lpfod->destination.empty()) {

                /*wfunc*/ if (IsDlgButtonChecked(hwnd,IDC_FUNCCOPY)) {
                    lpfod->wFunc = FO_COPY;
                } else {
                    lpfod->wFunc = FO_MOVE;
                }

                EndDialog(hwnd,IDOK);
            }

            else
                EnableWindow(GetDlgItem(hwnd,IDOK),
                             (GetWindowTextLength(GetDlgItem(hwnd,IDC_DESTINATION)) ||
                              CB_ERR != SendDlgItemMessage(hwnd,IDC_DESTINATION,CB_GETCURSEL,0,0)));

            break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


// SHFileOperation's name mappings (FOF_WANTMAPPINGHANDLE); the SDK documents the layout but declares no type.
struct FileOpNameMappings {
    UINT uNumberOfMappings;
    LPSHNAMEMAPPINGW lpSHNameMapping;
};

// Runs a copy or move. With Clear Read-Only, clears the attribute of the result, under the name the
// operation chose when it renamed on collision: the top-level item's mapping has the shortest old path.
static void _CopyFileOperation(SHFILEOPSTRUCT& shfos, std::wstring const& destination)
{
    if (Settings.bClearReadOnly) {
        shfos.fFlags |= FOF_WANTMAPPINGHANDLE;
    }
    if (SHFileOperation(&shfos) == 0 && Settings.bClearReadOnly) {
        std::wstring result(destination);
        if (shfos.hNameMappings) {
            auto const mappings = static_cast<FileOpNameMappings const*>(shfos.hNameMappings);
            size_t shortest = SIZE_MAX;
            for (UINT i = 0; i < mappings->uNumberOfMappings; ++i) {
                SHNAMEMAPPINGW const& mapping = mappings->lpSHNameMapping[i];
                size_t const oldLength = wcsnlen(mapping.pszOldPath, static_cast<size_t>(mapping.cchOldPath));
                if (oldLength < shortest) {
                    shortest = oldLength;
                    result.assign(mapping.pszNewPath, wcsnlen(mapping.pszNewPath, static_cast<size_t>(mapping.cchNewPath)));
                }
            }
        }
        DWORD const attributes = GetFileAttributes(result.c_str());
        if ((attributes != INVALID_FILE_ATTRIBUTES) && (attributes & FILE_ATTRIBUTE_READONLY)) {
            SetFileAttributes(result.c_str(), attributes & ~FILE_ATTRIBUTE_READONLY);
        }
    }
    if (shfos.hNameMappings) {
        SHFreeNameMappings(shfos.hNameMappings);
    }
}


//=============================================================================
//
//  CopyMoveDlg()
//
//
bool CopyMoveDlg(HWND hwnd,UINT *wFunc)
{

    DLITEM dli;
    FILEOPDLGDATA fod;
    SHFILEOPSTRUCT shfos;

    fod.wFunc = *wFunc;

    dli.mask = DLI_FILENAME;
    if (DirList_GetItem(hwndDirList, -1, &dli) != -1) {
        fod.source = GetFilenameStr(dli.szFileName.data());
    } else {
        return false;
    }

    if (IDOK == ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_COPYMOVE),hwnd,CopyMoveDlgProc,reinterpret_cast<LPARAM>(&fod))) {
        // Save item
        MRU_AddOneItem(L"Copy/Move MRU",fod.destination.c_str());
        std::wstring destination(fod.destination);
        (void)Path_ExpandEnvironment(destination); // unexpanded on failure

        // the destination is always assumed to be a directory
        // if it doesn't exist, the source's file name is added
        std::wstring current;
        if (PathIsRelative(destination.c_str()) &&
                ReadRequiredSizeText(current, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
                    return GetCurrentDirectoryW(capacity, buffer);
                }) == ERROR_SUCCESS) {
            Path_AppendText(current, destination);
            destination.swap(current);
        }

        if (!PathIsDirectory(destination.c_str())) {
            Path_AppendText(destination, PathFindFileName(dli.szFileName.c_str()));
        }

        std::wstring const sourceList = FileOpList(dli.szFileName);
        std::wstring const destinationList = FileOpList(destination);
        ZeroMemory(&shfos,sizeof(SHFILEOPSTRUCT));
        shfos.hwnd = hwnd;
        shfos.wFunc = fod.wFunc;
        shfos.pFrom = sourceList.c_str();
        shfos.pTo = destinationList.c_str();
        shfos.fFlags = FOF_NO_CONNECTED_ELEMENTS | FOF_ALLOWUNDO;
        if (shfos.wFunc == FO_COPY && Settings.bRenameOnCollision) {
            shfos.fFlags |= FOF_RENAMEONCOLLISION;
        }
        _CopyFileOperation(shfos, destination);

        *wFunc = fod.wFunc; // save state for next call

        return true;
    }

    else {
        return false;
    }

}

INT_PTR CALLBACK OpenWithDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static int cxClient;
    static int cyClient;
    static int mmiPtMaxY;
    static int mmiPtMinX;

    switch(umsg) {

    case WM_INITDIALOG: {
        RECT rc;
        WCHAR tch[MAX_PATH];
        int cGrip;
        LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, const_cast<LPWSTR>(L""), -1, 0, 0, 0 };

        GetClientRect(hwnd,&rc);
        cxClient = rc.right - rc.left;
        cyClient = rc.bottom - rc.top;

        // Apply WS_THICKFRAME BEFORE computing borders so styles match
        SetWindowLongPtr(hwnd,GWL_STYLE,GetWindowLongPtr(hwnd,GWL_STYLE)|WS_THICKFRAME);
        SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);

        UINT const dpi = GetDpiForWindow(hwnd);
        AdjustWindowRectExForDpi(&rc,GetWindowLong(hwnd,GWL_STYLE),FALSE,GetWindowLong(hwnd,GWL_EXSTYLE),dpi);
        mmiPtMinX = rc.right-rc.left;
        mmiPtMaxY = rc.bottom-rc.top;

        if (Settings.cxOpenWithDlg < mmiPtMinX) {
            Settings.cxOpenWithDlg = mmiPtMinX;
        }
        if (Settings.cyOpenWithDlg < mmiPtMaxY) {
            Settings.cyOpenWithDlg = mmiPtMaxY;
        }
        SetWindowPos(hwnd,nullptr,0,0,Settings.cxOpenWithDlg,Settings.cyOpenWithDlg,SWP_NOZORDER|SWP_NOMOVE);

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        GetMenuString(GetSystemMenu(GetParent(hwnd),FALSE),SC_SIZE,tch,COUNTOF(tch),MF_BYCOMMAND);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_STRING|MF_ENABLED,SC_SIZE,tch);
        InsertMenu(GetSystemMenu(hwnd,FALSE),SC_CLOSE,MF_BYCOMMAND|MF_SEPARATOR,0,nullptr);

        SetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP3),GWL_STYLE,
                         GetWindowLongPtr(GetDlgItem(hwnd,IDC_RESIZEGRIP3),GWL_STYLE)|SBS_SIZEGRIP|WS_CLIPSIBLINGS);

        cGrip = GetSystemMetricsForDpi(SM_CXHTHUMB,dpi);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP3),nullptr,cxClient-cGrip,
                     cyClient-cGrip,cGrip,cGrip,SWP_NOZORDER);

        SetWindowLongPtr(hwnd,DWLP_USER,static_cast<LONG_PTR>(lParam));

        //SetExplorerTheme(GetDlgItem(hwnd,IDC_OPENWITHDIR));
        ListView_SetExtendedListViewStyle(GetDlgItem(hwnd,IDC_OPENWITHDIR),/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,&lvc);
        DirList_Init(GetDlgItem(hwnd,IDC_OPENWITHDIR),nullptr);
        DirList_Fill(GetDlgItem(hwnd,IDC_OPENWITHDIR), Settings.tchOpenWithDir.c_str(),DL_ALLOBJECTS,nullptr,false, flagNoFadeHidden,DS_NAME,false);
        DirList_StartIconThread(GetDlgItem(hwnd,IDC_OPENWITHDIR));
        ListView_SetItemState(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);

        MakeBitmapButton(hwnd,IDC_GETOPENWITHDIR,g_hInstance,IDB_OPEN);

        CenterDlgInParent(hwnd);
    }
    return TRUE;


    case WM_DESTROY: {
        RECT rc;

        DirList_Destroy(GetDlgItem(hwnd,IDC_OPENWITHDIR));
        DeleteBitmapButton(hwnd,IDC_GETOPENWITHDIR);

        GetWindowRect(hwnd,&rc);
        Settings.cxOpenWithDlg = rc.right-rc.left;
        Settings.cyOpenWithDlg = rc.bottom-rc.top;
    }
    return FALSE;


    case WM_SIZE: {
        RECT rc;

        int const dxClient = LOWORD(lParam) - cxClient;
        int const dyClient = HIWORD(lParam) - cyClient;
        cxClient = LOWORD(lParam);
        cyClient = HIWORD(lParam);

        GetWindowRect(GetDlgItem(hwnd,IDC_RESIZEGRIP3),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_RESIZEGRIP3),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDC_RESIZEGRIP3),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDOK),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDOK),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDOK),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDCANCEL),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDCANCEL),nullptr,rc.left+dxClient,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDCANCEL),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_OPENWITHDIR),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_OPENWITHDIR),nullptr,0,0,rc.right-rc.left+dxClient,rc.bottom-rc.top+dyClient,SWP_NOZORDER|SWP_NOMOVE);
        InvalidateRect(GetDlgItem(hwnd,IDC_OPENWITHDIR),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_GETOPENWITHDIR),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_GETOPENWITHDIR),nullptr,rc.left,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVSCW_AUTOSIZE_USEHEADER);
        InvalidateRect(GetDlgItem(hwnd,IDC_OPENWITHDIR),nullptr,TRUE);

        GetWindowRect(GetDlgItem(hwnd,IDC_OPENWITHDESCR),&rc);
        MapWindowPoints(nullptr,hwnd,reinterpret_cast<LPPOINT>(&rc),2);
        SetWindowPos(GetDlgItem(hwnd,IDC_OPENWITHDESCR),nullptr,rc.left,rc.top+dyClient,0,0,SWP_NOZORDER|SWP_NOSIZE);
        InvalidateRect(GetDlgItem(hwnd,IDC_OPENWITHDESCR),nullptr,TRUE);
    }
    return TRUE;

    case WM_DPICHANGED: {
        const RECT* rect = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    return TRUE;

    case WM_GETMINMAXINFO: {
        auto lpmmi = reinterpret_cast<LPMINMAXINFO>(lParam);
        lpmmi->ptMinTrackSize.x = mmiPtMinX;
        lpmmi->ptMinTrackSize.y = mmiPtMaxY;
        //lpmmi->ptMaxTrackSize.y = mmiPtMaxY;
    }
    return TRUE;


    case WM_NOTIFY: {
        auto pnmh = reinterpret_cast<LPNMHDR>(lParam);

        if (pnmh->idFrom == IDC_OPENWITHDIR) {
            switch(pnmh->code) {
            case LVN_GETDISPINFO:
                DirList_GetDispInfo(GetDlgItem(hwnd,IDC_OPENWITHDIR),lParam,flagNoFadeHidden);
                break;

            case LVN_DELETEITEM:
                DirList_DeleteItem(GetDlgItem(hwnd,IDC_OPENWITHDIR),lParam);
                break;

            case LVN_ITEMCHANGED: {
                NM_LISTVIEW *pnmlv = reinterpret_cast<NM_LISTVIEW*>(lParam);
                EnableWindow(GetDlgItem(hwnd,IDOK),(pnmlv->uNewState & LVIS_SELECTED));
            }
            break;

            case NM_DBLCLK:
                if (ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_OPENWITHDIR))) {
                    SendMessage(hwnd,WM_COMMAND,MAKELONG(IDOK,1),0);
                }
                break;
            }
        }
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_GETOPENWITHDIR: {
            std::wstring folder;
            if (GetDirectory(hwnd,IDS_OPENWITH,folder, Settings.tchOpenWithDir.c_str(),true)) {
                Settings.tchOpenWithDir = folder;
                DirList_Fill(GetDlgItem(hwnd,IDC_OPENWITHDIR), Settings.tchOpenWithDir.c_str(),DL_ALLOBJECTS,nullptr,false,flagNoFadeHidden,DS_NAME,false);
                DirList_StartIconThread(GetDlgItem(hwnd,IDC_OPENWITHDIR));
                ListView_EnsureVisible(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,FALSE);
                ListView_SetItemState(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(hwnd,IDC_OPENWITHDIR)),1);
        }
        break;


        case IDOK: {
            auto lpdli = reinterpret_cast<LPDLITEM>(GetWindowLongPtr(hwnd,DWLP_USER));
            lpdli->mask = DLI_FILENAME | DLI_TYPE;
            lpdli->ntype = DLE_NONE;
            DirList_GetItem(GetDlgItem(hwnd,IDC_OPENWITHDIR),(-1),lpdli);

            if (lpdli->ntype != DLE_NONE) {
                EndDialog(hwnd,IDOK);
            } else {
                MessageBeep(0);
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  OpenWithDlg()
//
//
bool OpenWithDlg(HWND hwnd,LPDLITEM lpdliParam)
{

    DLITEM dliOpenWith;
    dliOpenWith.mask = DLI_FILENAME;

    if (IDOK == ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_OPENWITH),hwnd,OpenWithDlgProc,reinterpret_cast<LPARAM>(&dliOpenWith))) {

        std::wstring destination;

        if (PathIsLnkToDirectory(dliOpenWith.szFileName.c_str(),destination)) {
            SHFILEOPSTRUCT shfos;

            Path_AppendText(destination, PathFindFileName(lpdliParam->szFileName.c_str()));
            std::wstring const sourceList = FileOpList(lpdliParam->szFileName);
            std::wstring const destinationList = FileOpList(destination);

            ZeroMemory(&shfos,sizeof(SHFILEOPSTRUCT));
            shfos.hwnd = hwnd;
            shfos.wFunc = FO_COPY;
            shfos.pFrom = sourceList.c_str();
            shfos.pTo = destinationList.c_str();
            shfos.fFlags = FOF_ALLOWUNDO;
            _CopyFileOperation(shfos, destination);

            return(true);
        }

        else {
            SHELLEXECUTEINFO sei = {};
            sei.cbSize = sizeof(SHELLEXECUTEINFO);
            sei.fMask = 0;
            sei.hwnd = hwnd;
            sei.lpVerb = nullptr;
            sei.lpFile = dliOpenWith.szFileName.c_str();
            sei.lpDirectory = Settings.szCurDir.c_str();
            sei.nShow = SW_SHOWNORMAL;

            // resolve links; a volume without 8.3 names keeps the blanks, so quote instead of shortening
            std::wstring target;
            if (!(PathIsLnkFile(lpdliParam->szFileName.c_str()) && PathGetLnkPath(lpdliParam->szFileName.c_str(), target))) {
                target = lpdliParam->szFileName;
            }
            std::wstring params;
            Path_AppendQuotedSpaces(params, target, false);
            sei.lpParameters = params.c_str();

            ShellExecuteEx(&sei);

            return(true);
        }
    }

    return(false);

}


//=============================================================================
//
//  NewDirDlgProc()
//
//
INT_PTR CALLBACK NewDirDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    switch(umsg) {

        LPFILEOPDLGDATA lpfod;

    case WM_INITDIALOG:
        lpfod = reinterpret_cast<LPFILEOPDLGDATA>(lParam);
        SetWindowLongPtr(hwnd,DWLP_USER,reinterpret_cast<LONG_PTR>(lpfod));

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        _LimitPathField(hwnd, IDC_NEWDIR, EM_LIMITTEXT);

        CenterDlgInParent(hwnd);
        return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_NEWDIR:
            EnableWindow(GetDlgItem(hwnd,IDOK),
                         GetWindowTextLength(GetDlgItem(hwnd,IDC_NEWDIR)));
            break;


        case IDOK:
            lpfod = reinterpret_cast<LPFILEOPDLGDATA>(GetWindowLongPtr(hwnd,DWLP_USER));
            lpfod->destination = _GetDlgItemString(hwnd, IDC_NEWDIR);
            EndDialog(hwnd,IDOK);
            break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  NewDirDlg()
//
//
bool NewDirDlg(HWND hwnd,std::wstring& newDir)
{

    FILEOPDLGDATA fod;

    if (IDOK == ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_NEWDIR),hwnd,NewDirDlgProc,reinterpret_cast<LPARAM>(&fod))) {
        newDir = fod.destination;

        return true;
    }

    else {
        return false;
    }

}


//=============================================================================
//
//  FindWinDlgProc()
//
//  Find target window helper dialog
//

INT_PTR CALLBACK FindWinDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static WCHAR *pTargetWndClassBuf;
    static HICON hIconCross1, hIconCross2;
    static HCURSOR hCursorCross;
    static bool bHasCapture;

    switch(umsg) {

    case WM_INITDIALOG:
        pTargetWndClassBuf = reinterpret_cast<WCHAR*>(lParam);
        hIconCross1 = LoadIcon(g_hInstance,MAKEINTRESOURCE(IDI_CROSS1));
        hIconCross2 = LoadIcon(g_hInstance,MAKEINTRESOURCE(IDI_CROSS2));
        hCursorCross = LoadCursor(g_hInstance,MAKEINTRESOURCE(IDC_CROSSHAIR));

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        CenterDlgInParent(hwnd);
        bHasCapture = false;
        return TRUE;

    case WM_CANCELMODE:
        ReleaseCapture();
        bHasCapture = false;
        break;

    case WM_LBUTTONDOWN: {
        POINT pt;
        pt.x = LOWORD(lParam);
        pt.y = HIWORD(lParam);
        if (GetDlgCtrlID((ChildWindowFromPoint(hwnd,pt))) == IDC_CROSSCURSOR) {
            SetCapture(hwnd);
            bHasCapture = true;
            SetCursor(hCursorCross);
            SendDlgItemMessage(hwnd,IDC_CROSSCURSOR,STM_SETICON,reinterpret_cast<WPARAM>(hIconCross2),0);
        }
    }
    break;

    case WM_LBUTTONUP: {
        WCHAR tch[256];

        SetCursor(LoadCursor(nullptr,IDC_ARROW));
        SendDlgItemMessage(hwnd,IDC_CROSSCURSOR,STM_SETICON,reinterpret_cast<WPARAM>(hIconCross1),0);
        ReleaseCapture();
        bHasCapture = false;

        EnableWindow(GetDlgItem(hwnd,IDOK),GetDlgItemText(hwnd,IDC_WINCLASS,tch,COUNTOF(tch)));
        if (IsWindowEnabled(GetDlgItem(hwnd,IDOK))) {
            PostMessage(hwnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetDlgItem(hwnd,IDOK)),1);
        }

        //if (GetDlgItemText(hwnd,IDC_WINMODULE,tch,COUNTOF(tch)))
        //  SetDlgItemText(GetParent(hwnd),IDC_TARGETPATH,tch);

        //if (GetDlgItemText(hwnd,IDC_WINCLASS,tch,COUNTOF(tch)))
        //{
        //  lstrcpyn(pTargetWndClassBuf,tch,256);
        //  PostMessage(hwnd,WM_CLOSE,0,0);
        //}
    }
    break;

    case WM_MOUSEMOVE: {
        HWND hwndFind;
        POINT pt;
        WCHAR tch[256];

        if (bHasCapture) {

            GetCursorPos(&pt);
            hwndFind = WindowFromPoint(pt);

            while (GetWindowLongPtr(hwndFind,GWL_STYLE) & WS_CHILD) {
                hwndFind = GetParent(hwndFind);
            }

            if (hwndFind != hwnd) {

                GetWindowText(hwndFind,tch,COUNTOF(tch));
                SetDlgItemText(hwnd,IDC_WINTITLE,tch);
                GetClassName(hwndFind,tch,COUNTOF(tch));
                SetDlgItemText(hwnd,IDC_WINCLASS,tch);

                std::wstring exeName;
                if (ExeNameFromWnd(hwndFind,exeName)) {
                    SetDlgItemText(hwnd,IDC_WINMODULE,exeName.c_str());
                } else {
                    SetDlgItemText(hwnd,IDC_WINMODULE,L"");
                }
            }

            else {
                SetDlgItemText(hwnd,IDC_WINTITLE,L"");
                SetDlgItemText(hwnd,IDC_WINCLASS,L"");
                SetDlgItemText(hwnd,IDC_WINMODULE,L"");
            }
        }
    }
    break;

    case WM_COMMAND:
        switch(LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL:
            if (bHasCapture) {
                ReleaseCapture();
                SendMessage(hwnd,WM_LBUTTONUP,0,0);
            } else {
                if (LOWORD(wParam) == IDOK) {
                    std::wstring module = _GetDlgItemString(hwnd, IDC_WINMODULE);
                    if (!module.empty()) {
                        (void)Path_RelativeToAppText(module, true, true, flagPortableMyDocs); // unchanged on failure
                        std::wstring quoted;
                        Path_AppendQuotedSpaces(quoted, module, false);
                        SetDlgItemText(GetParent(hwnd),IDC_TARGETPATH,quoted.c_str());
                    }

                    std::wstring const windowClass = _GetDlgItemString(hwnd, IDC_WINCLASS);
                    if (!windowClass.empty()) {
                        StringCchCopyN(pTargetWndClassBuf, 256, windowClass.c_str(), windowClass.size());
                    }
                }

                EndDialog(hwnd,IDOK);
            }
            break;
        }
        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  FindTargetDlgProc()
//
//  Select MiniPath target application
//


INT_PTR CALLBACK FindTargetDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static WCHAR szTargetWndClass[256] = { L'\0' };

    switch(umsg) {

    case WM_INITDIALOG: {
        HWND hwndToolTip;
        TOOLINFO ti;

        int i;

        // ToolTip for browse button
        hwndToolTip = CreateWindowEx(0,TOOLTIPS_CLASS,nullptr,0,0,0,0,0,hwnd,nullptr,g_hInstance,nullptr);

        ZeroMemory(&ti,sizeof(TOOLINFO));
        ti.cbSize   = sizeof(TOOLINFO);
        ti.uFlags   = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd     = hwnd;
        ti.uId      = reinterpret_cast<UINT_PTR>(GetDlgItem(hwnd,IDC_BROWSE));
        ti.hinst    = g_hInstance;
        ti.lpszText = reinterpret_cast<LPWSTR>(IDS_SEARCHEXE);

        if (!SendMessage(hwndToolTip,TTM_ADDTOOL,0,reinterpret_cast<LPARAM>(&ti))) {
            DestroyWindow(hwndToolTip);
        }

        //// ToolTip for find window button
        //hwndToolTip = CreateWindowEx(0,TOOLTIPS_CLASS,NULL,0,0,0,0,0,hwnd,
        //                             NULL,g_hInstance,NULL);

        //ZeroMemory(&ti,sizeof(TOOLINFO));
        //ti.cbSize   = sizeof(TOOLINFO);
        //ti.uFlags   = TTF_IDISHWND | TTF_SUBCLASS;
        //ti.hwnd     = hwnd;
        //ti.uId      = (UINT)GetDlgItem(hwnd,IDC_FINDWIN);
        //ti.hinst    = g_hInstance;
        //ti.lpszText = (LPWSTR)IDS_FINDWINTITLE;

        //if (!SendMessage(hwndToolTip,TTM_ADDTOOL,0,(LPARAM)&ti))
        //  DestroyWindow(hwndToolTip);

        if (g_hDlgIconSmall) {
            SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_hDlgIconSmall));
        }

        // Bitmap für den Browse-Button
        MakeBitmapButton(hwnd,IDC_BROWSE,g_hInstance,IDB_OPEN);
        //MakeBitmapButton(hwnd,IDC_FINDWIN,g_hInstance,IDB_BROWSE);

        // initialize edit controls
        _LimitPathField(hwnd, IDC_TARGETPATH, EM_LIMITTEXT);
        SHAutoComplete(GetDlgItem(hwnd,IDC_TARGETPATH),SHACF_FILESYSTEM|SHACF_URLMRU);

        SendDlgItemMessage(hwnd,IDC_DDEMSG,EM_LIMITTEXT,128,0);
        SendDlgItemMessage(hwnd,IDC_DDEAPP,EM_LIMITTEXT,128,0);
        SendDlgItemMessage(hwnd,IDC_DDETOPIC,EM_LIMITTEXT,128,0);

        LoadTargetParamsOnce();

        if (eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) {
            CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_TARGET);
        } else {
            CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_LAUNCH);
        }

        std::wstring target;
        Path_AppendQuotedSpaces(target, szTargetApplication, false);
        if (!szTargetApplicationParams.empty()) {
            target += L' ';
            target += szTargetApplicationParams;
        }
        SetDlgItemText(hwnd,IDC_TARGETPATH,target.c_str());

        if (eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) {
            i = std::clamp(static_cast<int>(eTargetApplicationMode),static_cast<int>(TargetAppMode::TAM_ALWAYS_RUN), static_cast<int>(TargetAppMode::TAM_SEND_DDE_MSG));
            CheckRadioButton(hwnd,IDC_ALWAYSRUN,IDC_USEDDE,IDC_ALWAYSRUN + i);
        }

        StringCchCopy(szTargetWndClass, COUNTOF(szTargetWndClass), szTargetApplicationWndClass.c_str());

        SetDlgItemText(hwnd,IDC_DDEMSG, szDDEMsg);
        SetDlgItemText(hwnd,IDC_DDEAPP, szDDEApp);
        SetDlgItemText(hwnd,IDC_DDETOPIC, szDDETopic);

        CenterDlgInParent(hwnd);

    }
    return TRUE;


    case WM_DESTROY:
        DeleteBitmapButton(hwnd,IDC_BROWSE);
        //DeleteBitmapButton(hwnd,IDC_FINDWIN);
        return FALSE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_BROWSE: {
            std::wstring file;
            std::wstring params;
            WCHAR szTitle[32];
            WCHAR szFilter[256];

            ExtractFirstArgument(_GetDlgItemString(hwnd, IDC_TARGETPATH).c_str(),file,params);
            (void)Path_AbsoluteFromAppText(file, true); // unchanged on failure

            GetLngString(IDS_SEARCHEXE,szTitle,COUNTOF(szTitle));
            GetLngString(IDS_FILTER_EXE,szFilter,COUNTOF(szFilter));
            PrepareFilterStr(szFilter);

            IFileOpenDialog *pfd = nullptr;
            HRESULT hr = CoCreateInstance(
                CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                IID_IFileOpenDialog, reinterpret_cast<void **>(&pfd));
            if (SUCCEEDED(hr)) {
                DWORD dwOptions = 0;
                pfd->GetOptions(&dwOptions);
                pfd->SetOptions(dwOptions
                    | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT
                    | FOS_PATHMUSTEXIST | FOS_SHAREAWARE | FOS_NODEREFERENCELINKS
                    | FOS_FORCEFILESYSTEM);

                pfd->SetTitle(szTitle);

                // Convert double-null filter to COMDLG_FILTERSPEC
                COMDLG_FILTERSPEC filterSpec[8];
                int filterCount = 0;
                LPCWSTR p = szFilter;
                while (*p && filterCount < COUNTOF(filterSpec)) {
                    filterSpec[filterCount].pszName = p;
                    p += wcslen(p) + 1;
                    if (*p == L'\0') break;
                    filterSpec[filterCount].pszSpec = p;
                    p += wcslen(p) + 1;
                    ++filterCount;
                }
                if (filterCount > 0) {
                    pfd->SetFileTypes(static_cast<UINT>(filterCount), filterSpec);
                }

                if (!file.empty()) {
                    pfd->SetFileName(file.c_str());
                }

                hr = pfd->Show(hwnd);
                if (SUCCEEDED(hr)) {
                    IShellItem *psiResult = nullptr;
                    hr = pfd->GetResult(&psiResult);
                    if (SUCCEEDED(hr)) {
                        LPWSTR pszPath = nullptr;
                        hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
                        if (SUCCEEDED(hr) && pszPath) {
                            std::wstring target(pszPath);
                            CoTaskMemFree(pszPath);
                            (void)Path_RelativeToAppText(target, true, true, flagPortableMyDocs); // unchanged on failure
                            std::wstring command;
                            Path_AppendQuotedSpaces(command, target, false);
                            if (!params.empty()) {
                                command += L' ';
                                command += params;
                            }
                            SetDlgItemText(hwnd,IDC_TARGETPATH,command.c_str());
                        }
                        psiResult->Release();
                    }
                }

                pfd->Release();
            }

            // set focus to edit control
            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);

            CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_TARGET);
        }
        break;


        //case IDC_COMMANDLINE:
        //  {
        //    BOOL bEnableOK = FALSE;
        //    WCHAR tchArgs[MAX_PATH * 2];

        //    if (GetDlgItemText(hwnd,IDC_COMMANDLINE,tchArgs,COUNTOF(tchArgs)))
        //      if (ExtractFirstArgument(tchArgs,tchArgs,NULL))
        //        if (StrIsNotEmpty(tchArgs))
        //          bEnableOK = TRUE;

        //    // OK Button enablen und disablen
        //    EnableWindow(GetDlgItem(hwnd,IDOK),bEnableOK);
        //  }
        //  break;


        case IDC_LAUNCH:
            CheckRadioButton(hwnd,IDC_ALWAYSRUN,IDC_USEDDE,0);
            break;


        case IDC_TARGET:
            CheckRadioButton(hwnd,IDC_ALWAYSRUN,IDC_USEDDE,IDC_ALWAYSRUN);
            break;


        case IDC_TARGETPATH:
            if (HIWORD(wParam) == EN_SETFOCUS) {
                CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_TARGET);
            }
            break;


        case IDC_ALWAYSRUN:
        case IDC_SENDDROPMSG:
        case IDC_USEDDE:
            CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_TARGET);
            break;


        case IDC_DDEMSG:
        case IDC_DDEAPP:
        case IDC_DDETOPIC:
            if (HIWORD(wParam) == EN_SETFOCUS) {
                CheckRadioButton(hwnd,IDC_ALWAYSRUN,IDC_USEDDE,IDC_USEDDE);
                CheckRadioButton(hwnd,IDC_LAUNCH,IDC_TARGET,IDC_TARGET);
            }
            break;


        case IDC_FINDWIN: {
            ShowWindow(hwnd, SW_HIDE);
            ShowWindow(hwndMain, SW_HIDE);

            ThemedDialogBoxParam(g_hLngResContainer, MAKEINTRESOURCE(IDD_FINDWIN), hwnd, FindWinDlgProc, reinterpret_cast<LPARAM>(szTargetWndClass));

            ShowWindow(hwndMain, SW_SHOWNORMAL);
            ShowWindow(hwnd, SW_SHOWNORMAL);

            CheckRadioButton(hwnd, IDC_ALWAYSRUN, IDC_USEDDE, IDC_SENDDROPMSG);
            CheckRadioButton(hwnd, IDC_LAUNCH, IDC_TARGET, IDC_TARGET);
        }
        return FALSE;


        case IDOK: {
            int i;
            auto const isEmpty = [hwnd](int nIDDlgItem) { return GetWindowTextLength(GetDlgItem(hwnd, nIDDlgItem)) == 0; };

            // input validation
            if ((IsDlgButtonChecked(hwnd, IDC_TARGET) && isEmpty(IDC_TARGETPATH)) ||
                    (IsDlgButtonChecked(hwnd, IDC_SENDDROPMSG) && StrIsEmpty(szTargetWndClass)) ||
                    (IsDlgButtonChecked(hwnd, IDC_USEDDE) &&
                     (isEmpty(IDC_DDEMSG) || isEmpty(IDC_DDEAPP) || isEmpty(IDC_DDETOPIC))))

            {
                ErrorMessage(1, IDS_ERR_INVALIDTARGET);
            }

            else {

                {
                    IniCacheSaveGuard const iniCache(g_wchIniFile.c_str());

                    LoadIniFileCache(g_wchIniFile.c_str());

                    const WCHAR* const TargetApp_Section = L"Target Application";

                    i = (BST_CHECKED == IsDlgButtonChecked(hwnd, IDC_LAUNCH));
                    eUseTargetApplication = ((i) ? UseTargetApp::UTA_UNDEFINED : UseTargetApp::UTA_LAUNCH_TARGET);
                    IniSectionSetInt(TargetApp_Section, L"UseTargetApplication", static_cast<int>(eUseTargetApplication));

                    if (eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) {
                        ExtractFirstArgument(_GetDlgItemString(hwnd, IDC_TARGETPATH).c_str(), szTargetApplication, szTargetApplicationParams);
                    } else {
                        szTargetApplication.clear();
                        szTargetApplicationParams.clear();
                    }
                    IniSectionSetString(TargetApp_Section, L"TargetApplicationPath", szTargetApplication.c_str());
                    IniSectionSetString(TargetApp_Section, L"TargetApplicationParams", szTargetApplicationParams.c_str());

                    if (eUseTargetApplication == UseTargetApp::UTA_UNDEFINED) {
                        eTargetApplicationMode = TargetAppMode::TAM_ALWAYS_RUN;
                        IniSectionSetInt(TargetApp_Section, L"TargetApplicationMode", static_cast<int>(eTargetApplicationMode));
                    } else {
                        if (BST_CHECKED == IsDlgButtonChecked(hwnd, IDC_ALWAYSRUN)) {
                            eTargetApplicationMode = TargetAppMode::TAM_ALWAYS_RUN;
                            IniSectionSetInt(TargetApp_Section, L"TargetApplicationMode", static_cast<int>(eTargetApplicationMode));
                        } else if (BST_CHECKED == IsDlgButtonChecked(hwnd, IDC_SENDDROPMSG)) {
                            eTargetApplicationMode = TargetAppMode::TAM_SEND_DROP_MSG;
                            IniSectionSetInt(TargetApp_Section, L"TargetApplicationMode", static_cast<int>(eTargetApplicationMode));
                        } else {
                            eTargetApplicationMode = TargetAppMode::TAM_SEND_DDE_MSG;
                            IniSectionSetInt(TargetApp_Section, L"TargetApplicationMode", static_cast<int>(eTargetApplicationMode));
                        }
                    }

                    if (BST_CHECKED == IsDlgButtonChecked(hwnd, IDC_SENDDROPMSG) && !i) {
                        szTargetApplicationWndClass = szTargetWndClass;
                        IniSectionSetString(TargetApp_Section, L"TargetApplicationWndClass", szTargetApplicationWndClass.c_str());
                    } else {
                        szTargetApplicationWndClass.clear();
                        IniSectionSetString(TargetApp_Section, L"TargetApplicationWndClass", szTargetApplicationWndClass.c_str());
                    }

                    i = (BST_CHECKED == IsDlgButtonChecked(hwnd, IDC_USEDDE));
                    if (i) {
                        GetDlgItemText(hwnd, IDC_DDEMSG, szDDEMsg, COUNTOF(szDDEMsg));
                    } else {
                        StringCchCopy(szDDEMsg, COUNTOF(szDDEMsg), L"");
                    }
                    IniSectionSetString(TargetApp_Section, L"DDEMessage", szDDEMsg);

                    if (i) {
                        GetDlgItemText(hwnd, IDC_DDEAPP, szDDEApp, COUNTOF(szDDEApp));
                    } else {
                        StringCchCopy(szDDEApp, COUNTOF(szDDEApp), L"");
                    }
                    IniSectionSetString(TargetApp_Section, L"DDEApplication", szDDEApp);

                    if (i) {
                        GetDlgItemText(hwnd, IDC_DDETOPIC, szDDETopic, COUNTOF(szDDETopic));
                    } else {
                        StringCchCopy(szDDETopic, COUNTOF(szDDETopic), L"");
                    }
                    IniSectionSetString(TargetApp_Section, L"DDETopic", szDDETopic);

                }
                EndDialog(hwnd, IDOK);
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        }

        return TRUE;

    }

    UNREFERENCED_PARAMETER(lParam);

    return FALSE;
}


//=============================================================================
//
//  ThemedMessageBox()
//
struct MSGBOXPARAM {
    LPCWSTR text;
    LPCWSTR title;
    UINT    type;
};

static bool _MsgBoxIsYesNo(UINT type)
{
    return (type & MB_TYPEMASK) == MB_YESNO;
}

static void _MsgBoxApplyDarkMode(HWND hwnd)
{
#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        bool const darkModeEnabled = CheckDarkModeEnabled();
        AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
        RefreshTitleBarThemeColor(hwnd);
        AllowDarkModeForButtons(hwnd, darkModeEnabled, { IDOK, IDYES, IDNO });
    }
#else
    (void)hwnd;
#endif
}

static INT_PTR CALLBACK _MsgBoxDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {
        auto const* const box = reinterpret_cast<const MSGBOXPARAM*>(lParam);
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(box->type));
        if (*box->title) {
            SetWindowText(hwnd, box->title);
        }

        LPCWSTR iconId = IDI_INFORMATION;
        switch (box->type & MB_ICONMASK) {
        case MB_ICONQUESTION:
            iconId = IDI_QUESTION;
            break;
        case MB_ICONEXCLAMATION:
            iconId = IDI_WARNING;
            break;
        case MB_ICONERROR:
            iconId = IDI_ERROR;
            break;
        default:
            break;
        }
        HWND const hIcon = GetDlgItem(hwnd, IDC_MSGBOXICON);
        RECT rcIcon;
        GetClientRect(hIcon, &rcIcon);
        HICON icon = nullptr;
        if (SUCCEEDED(LoadIconWithScaleDown(nullptr, iconId, rcIcon.right, rcIcon.bottom, &icon))) {
            SendMessage(hIcon, STM_SETICON, reinterpret_cast<WPARAM>(icon), 0);
        }

        // the text wraps at the template width; the dialog grows by the extra height
        HWND const hText = GetDlgItem(hwnd, IDC_MSGBOXTEXT);
        SetWindowText(hText, box->text);
        RECT rcText;
        GetWindowRect(hText, &rcText);
        int const textWidth = rcText.right - rcText.left;
        int const textHeight = rcText.bottom - rcText.top;
        HDC const hdc = GetDC(hText);
        HGDIOBJ const oldFont = SelectObject(hdc, reinterpret_cast<HFONT>(SendMessage(hText, WM_GETFONT, 0, 0)));
        RECT rcCalc = { 0, 0, textWidth, 0 };
        DrawText(hdc, box->text, -1, &rcCalc, DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS | DT_NOPREFIX | DT_EDITCONTROL);
        SelectObject(hdc, oldFont);
        ReleaseDC(hText, hdc);
        int const dy = std::max<int>(0, rcCalc.bottom - textHeight);
        SetWindowPos(hText, nullptr, 0, 0, textWidth, textHeight + dy, SWP_NOMOVE | SWP_NOZORDER);

        bool const yesNo = _MsgBoxIsYesNo(box->type);
        for (int const id : { IDOK, IDYES, IDNO }) {
            HWND const hBtn = GetDlgItem(hwnd, id);
            if ((id == IDOK) == yesNo) {
                ShowWindow(hBtn, SW_HIDE);
                EnableWindow(hBtn, FALSE);
                continue;
            }
            RECT rc;
            GetWindowRect(hBtn, &rc);
            MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&rc), 2);
            SetWindowPos(hBtn, nullptr, rc.left, rc.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }
        RECT rcDlg;
        GetWindowRect(hwnd, &rcDlg);
        SetWindowPos(hwnd, nullptr, 0, 0, rcDlg.right - rcDlg.left, rcDlg.bottom - rcDlg.top + dy, SWP_NOMOVE | SWP_NOZORDER);

        _MsgBoxApplyDarkMode(hwnd);
        CenterDlgInParent(hwnd);
        MessageBeep(box->type & MB_ICONMASK);

        int const defaultId = yesNo ? IDYES : IDOK;
        SendMessage(hwnd, DM_SETDEFID, static_cast<WPARAM>(defaultId), 0);
        SetFocus(GetDlgItem(hwnd, defaultId));
        return FALSE;
    }

    case WM_DESTROY: {
        auto const icon = reinterpret_cast<HICON>(SendDlgItemMessage(hwnd, IDC_MSGBOXICON, STM_GETICON, 0, 0));
        if (icon) {
            DestroyIcon(icon);
        }
        return FALSE;
    }

#ifdef D_NP3_WIN10_DARK_MODE
    CASE_WM_CTLCOLOR_SET:
        if (UseDarkMode()) {
            return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam));
        }
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        _MsgBoxApplyDarkMode(hwnd);
        InvalidateRect(hwnd, nullptr, TRUE);
        break;
#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        case IDYES:
        case IDNO:
            EndDialog(hwnd, LOWORD(wParam));
            return TRUE;
        case IDCANCEL: // Esc and the close box: No for a question, as the system box offers no cancel
            EndDialog(hwnd, _MsgBoxIsYesNo(static_cast<UINT>(GetWindowLongPtr(hwnd, DWLP_USER))) ? IDNO : IDOK);
            return TRUE;
        default:
            break;
        }
        break;

    default:
        break;
    }
    return FALSE;
}

int ThemedMessageBox(HWND hwnd, LPCWSTR text, LPCWSTR title, UINT type)
{
    MSGBOXPARAM box = { text, title, type };
    // the startup question comes before the language resources are loaded: use the built-in ones
    HINSTANCE const resources = g_hLngResContainer ? g_hLngResContainer : g_hInstance;
    return static_cast<int>(ThemedDialogBoxParam(resources, MAKEINTRESOURCE(IDD_MSGBOX), hwnd,
                                                 _MsgBoxDlgProc, reinterpret_cast<LPARAM>(&box)));
}


//=============================================================================
//
//  ErrorMessage()
//
int ErrorMessage(int iLevel, UINT uIdMsg, ...) {

    WCHAR szText[256 * 2] = { L'\0' };
    WCHAR szTitle[256 * 2] = { L'\0' };
    int iIcon;

    if (!GetLngString(uIdMsg, szText, COUNTOF(szText))) {
        return(0);
    }

    va_list args;
    va_start(args, uIdMsg);
    int const t = std::clamp(vswprintf_s(szTitle, COUNTOF(szTitle), szText, args), 0, 1023);
    va_end(args);
    szTitle[t] = L'\0';

    WCHAR* c = StrChr(szTitle, L'\n');
    if (c) {
        StringCchCopy(szText, COUNTOF(szText), (c + 1));
        *c = '\0';
    } else {
        StringCchCopy(szText, COUNTOF(szText), szTitle);
        StringCchCopy(szTitle, COUNTOF(szTitle), L"");
    }

    iIcon = (iLevel > 1) ? MB_ICONEXCLAMATION : MB_ICONINFORMATION;

    HWND focus = GetFocus();
    HWND hwnd = focus ? focus : hwndMain;

    return ThemedMessageBox(hwnd, szText, szTitle, MB_OK | iIcon);
}


//=============================================================================
//
//  MsgBoxLastError()
//
DWORD MsgBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID)
{
    // Retrieve the system error message for the last-error code
    if (!dwErrID) {
        dwErrID = GetLastError();
    }

    // deprecated:
    LANGID const langID = GetLangIdByLocaleName(g_UsedLngLocaleName);

    LPVOID lpMsgBuf = nullptr;
    FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        dwErrID,
        langID,
        reinterpret_cast<LPTSTR>(&lpMsgBuf),
        0, nullptr);

    if (lpMsgBuf) {
        // Display the error message and exit the process
        size_t const len = wcslen(static_cast<LPCWSTR>(lpMsgBuf)) + wcslen(lpszMessage) + 80;

        std::wstring displayBuf(len, L'\0');
        StringCchPrintf(displayBuf.data(), len, L"Error: '%s' failed with error id %d:\n%s.\n",
                        lpszMessage, dwErrID, static_cast<LPCWSTR>(lpMsgBuf));

        // center message box to main
        HWND focus = GetFocus();
        HWND hwnd = focus ? focus : hwndMain;

        ThemedMessageBox(hwnd, displayBuf.c_str(), L"MiniPath - ERROR", MB_OK | MB_ICONERROR);

        LocalFree(lpMsgBuf); // LocalAlloc()
    }
    return dwErrID;
}

// End of Dialogs.c
