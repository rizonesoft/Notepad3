// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Dialogs.h                                                                   *
*   Definitions for metapath dialog boxes                                     *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include <uxtheme.h>

bool GetDirectory(HWND,int,std::wstring&,LPCWSTR,bool);

INT_PTR CALLBACK RunDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR RunDlg(HWND);

INT_PTR CALLBACK GotoDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR GotoDlg(HWND);

INT_PTR CALLBACK AboutDlgProc(HWND,UINT,WPARAM,LPARAM) noexcept;
INT_PTR OptionsPropSheet(HWND, HINSTANCE);

INT_PTR CALLBACK GetFilterDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
bool GetFilterDlg(HWND);

INT_PTR CALLBACK RenameFileDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
bool RenameFileDlg(HWND);

INT_PTR CALLBACK CopyMoveDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
bool CopyMoveDlg(HWND, UINT*);

INT_PTR CALLBACK OpenWithDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
bool OpenWithDlg(HWND, LPDLITEM);

INT_PTR CALLBACK NewDirDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
bool NewDirDlg(HWND,std::wstring&);

INT_PTR CALLBACK FindWinDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR CALLBACK FindTargetDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;

// A message box on the IDD_MSGBOX template that follows dark mode; type: MB_OK or MB_YESNO and an MB_ICON* value.
int  ThemedMessageBox(HWND hwnd, LPCWSTR text, LPCWSTR title, UINT type);
int  ErrorMessage(int, UINT, ...);
DWORD MsgBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID);

inline HRESULT SetExplorerTheme(HWND hwnd) { return SetWindowTheme(hwnd, L"Explorer", nullptr); }

inline void InitWindowCommon(HWND hwnd, bool bSetExplorerTheme)
{
    if (bSetExplorerTheme) {
        SetExplorerTheme(hwnd);
    } else {
        SetWindowTheme(hwnd, L"", L"");
    }
    //SetWindowLayoutRTL(hwnd, Settings.DialogsLayoutRTL);
}


// End of Dialogs.h
