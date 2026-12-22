// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Dialogs.h                                                                   *
*   Definitions for Notepad3 dialog boxes                                     *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_DIALOGS_H_
#define _NP3_DIALOGS_H_

#include "TypeDefs.h"
#include <math.h>
#include <uxtheme.h>

#include "win/dlgs.h" // Windows Dialog API infos

#include "Scintilla.h"


// ----------------------------------------------------------------------------

inline constexpr int DIALOG_FONT_SIZE_INCR = 0; // will increase default dialog font size

inline HRESULT SetExplorerTheme(HWND hwnd) { return SetWindowTheme(hwnd, L"Explorer", nullptr); }

inline BOOL UpdateWindowEx(HWND hwnd)
{
    return RedrawWindow(hwnd, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_INTERNALPAINT /* | RDW_UPDATENOW */);
}

// additional InfoBoxLng() state (MB_CANCELTRYCONTINUE == 0x00000006L)
#define MB_FILECHANGEDNOTIFY 0x0000000EL

// ----------------------------------------------------------------------------

// === MinimizeToTray Functions - see comments in Dialogs.cpp  ===
bool HasDrawAnimation();
void MinimizeWndToTray(HWND hWnd);
void MinimizeWndToTaskbar(HWND hWnd);
void RestoreWndFromTray(HWND hWnd);
void RestoreWndFromTaskbar(HWND hWnd);


INT_PTR DisplayCmdLineHelp(HWND hwnd);
INT_PTR DisplayHelpDlgLng(HWND hwnd, UINT uidContent);
INT_PTR CALLBACK AboutDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept;
INT_PTR RunDlg(HWND hwnd,LPCWSTR lpstrDefault);
bool OpenWithDlg(HWND hwnd,LPCWSTR lpstrFile);
bool FavoritesDlg(HWND hwnd, std::wstring& path);
bool AddToFavDlg(HWND hwnd, LPCWSTR targetPath);
bool FileMRUDlg(HWND hwnd, std::wstring& filePath);
bool ShellRevealInExplorer(LPCWSTR path);
bool ChangeNotifyDlg(HWND hwnd);
bool ColumnWrapDlg(HWND hwnd,UINT uidDlg,UINT * iNumber);
bool WordWrapSettingsDlg(HWND hwnd,UINT uidDlg,int * iNumber);
bool LongLineSettingsDlg(HWND hwnd,UINT uidDlg, LPWSTR pColList);
bool TabSettingsDlg(HWND hwnd,UINT uidDlg,int * iNumber);
bool SelectDefEncodingDlg(HWND hwnd, cpi_enc_t* pidREncoding);
bool SelectEncodingDlg(HWND hwnd, cpi_enc_t* pidREncoding, bool bRecode);
bool SelectDefLineEndingDlg(HWND hwnd,LPARAM piOption);
bool WarnLineEndingDlg(HWND hwnd, EditFileIOStatus* fioStatus);
bool WarnIndentationDlg(HWND hwnd, EditFileIOStatus* fioStatus);
bool AutoSaveBackupSettingsDlg(HWND hwnd);

void            RelAdjustRectForDPI(LPRECT rc, const UINT oldDPI, const UINT newDPI);
void            MapRectClientToWndCoords(HWND hwnd, LPRECT rc);
bool            GetMonitorInfoFromRect(const LPRECT rc, MONITORINFO* hMonitorInfo);
void            WinInfoToScreenCoord(WININFO* pWinInfo);
WININFO         GetMyWindowPlacement(HWND hwnd, MONITORINFO* hMonitorInfo, const int offset, const bool bFullVisible);
bool            GetWindowRectEx(HWND hwnd, LPRECT pRect);
void            FitIntoMonitorGeometry(LPRECT pRect, WININFO* pWinInfo, SCREEN_MODE mode, bool bTopLeft);
WINDOWPLACEMENT WindowPlacementFromInfo(HWND hwnd, const WININFO* pWinInfo, SCREEN_MODE mode, UINT nCmdShow);
void            SnapToWinInfoPos(HWND hwnd, const WININFO winInfo, SCREEN_MODE mode, UINT nCmdShow);
void            RestorePrevScreenPos(HWND hwnd);

bool DialogNewWindow(HWND hwnd, bool bSaveBeforeOpen, LPCWSTR filePath, WININFO* wi);
void DialogFileBrowse(HWND hwnd);
void DialogGrepWin(HWND hwnd, LPCWSTR searchPattern);
void DialogAdminExe(HWND hwnd,bool);

LONG  InfoBoxLng(UINT uType, LPCWSTR lpstrSetting, UINT uidMsg, ...);
DWORD InfoBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID);
// Waits for the running file job: IDOK once it ended, IDCANCEL if the user gave it up.
INT_PTR FileJobWaitDlg(LPCWSTR path);
constexpr WORD INFOBOX_ANSW(LONG answ) noexcept { return LOWORD(answ); }
constexpr WORD INFOBOX_MODE(LONG answ) noexcept { return HIWORD(answ); }

inline bool IsYesOkay(INT_PTR answ) {
    return ((LOWORD(answ) == IDOK) || (LOWORD(answ) == IDYES));
}
inline bool IsRetryContinue(INT_PTR answ) {
    return ((LOWORD(answ) == IDRETRY) || (LOWORD(answ) == IDCONTINUE));
}
inline bool IsNoCancelClose(INT_PTR answ) {
    return ((LOWORD(answ) == IDNO) || (LOWORD(answ) == IDCANCEL) || (LOWORD(answ) == 0));
}

struct TITLEPROPS_T {
    int  iFormat;
    bool bPasteBoard;
    bool bIsElevated;
    bool bModified;
    bool bFileLocked;
    bool bFileChanged;
    bool bFileDeleted;
    bool bFileReadOnly;
    bool bViewOnly;
};

void SetWindowTitle(HWND hwnd, LPCWSTR filePath, TITLEPROPS_T properties, LPCWSTR lpszExcerpt, bool forceRedraw);

void SetAdditionalTitleInfo(LPCWSTR lpszAddTitleInfo);
void AppendAdditionalTitleInfo(LPCWSTR lpszAddTitleInfo);
void SetWindowTransparentMode(HWND hwnd, bool bTransparentMode, int iOpacityLevel);
void SetWindowLayoutRTL(HWND hwnd, bool bRTL);
void SetWindowReadingRTL(HWND hwnd, bool bRTL);

UINT ComboBox_GetTextLengthEx(HWND hDlg, int nIDDlgItem);
UINT ComboBox_GetCurSelEx(HWND hDlg, int nIDDlgItem);
void ComboBox_SetTextW(HWND hDlg, int nIDDlgItem, LPCWSTR wstr);
//void ComboBox_AddStringMB2W(HWND hDlg, int nIDDlgItem, LPCSTR lpString);

void  CenterDlgInParent(HWND hDlg, bool bLock);
void  GetDlgPos(HWND hDlg, LPINT xDlg, LPINT yDlg);
void  SetDlgPos(HWND hDlg, int xDlg, int yDlg);
POINT GetCenterOfDlgInParent(const RECT* const rcDlg, const HWND hParent);


inline void InitWindowCommon(HWND hwnd, bool bSetExplorerTheme)
{
    if (bSetExplorerTheme) {
        SetExplorerTheme(hwnd);
    } else {
        SetWindowTheme(hwnd, L"", L"");
    }
    SetWindowLayoutRTL(hwnd, Settings.DialogsLayoutRTL);
}


// resize dialog directions
enum class RSZ_DLG_DIR : int { RSZ_NONE = -1, RSZ_BOTH = 0, RSZ_ONLY_X = 1, RSZ_ONLY_Y = 2 };

void ResizeDlg_InitEx(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip, RSZ_DLG_DIR iDirection);

inline void ResizeDlg_Init0(HWND hwnd, int nIdGrip)
{
    ResizeDlg_InitEx(hwnd, 0, 0, nIdGrip, RSZ_DLG_DIR::RSZ_NONE);
}
inline void ResizeDlg_Init(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip)
{
    ResizeDlg_InitEx(hwnd, cxFrame, cyFrame, nIdGrip, RSZ_DLG_DIR::RSZ_BOTH);
}
inline void ResizeDlg_InitX(HWND hwnd, int cxFrame, int nIdGrip)
{
    ResizeDlg_InitEx(hwnd, cxFrame, 0, nIdGrip, RSZ_DLG_DIR::RSZ_ONLY_X);
}
inline void ResizeDlg_InitY(HWND hwnd, int cyFrame, int nIdGrip)
{
    ResizeDlg_InitEx(hwnd, 0, cyFrame, nIdGrip, RSZ_DLG_DIR::RSZ_ONLY_Y);
}
void ResizeDlg_Destroy(HWND hwnd, int* cxFrame, int* cyFrame);
void ResizeDlg_Size(HWND hwnd, LPARAM lParam, int* cx, int* cy);
void ResizeDlg_GetMinMaxInfo(HWND hwnd, LPARAM lParam);
void ResizeDlg_DPIChanged(HWND hwnd, const RECT* pNewRect, UINT newDpi);

#define MAX_RESIZEDLG_ATTR_COUNT	2
void ResizeDlg_SetAttr(HWND hwnd, int index, int value);
int ResizeDlg_GetAttr(HWND hwnd, int index);

void        ResizeDlg_InitY2Ex(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip, RSZ_DLG_DIR iDirection, int nCtlId1, int nCtlId2);
inline void ResizeDlg_InitY2(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip, int nCtlId1, int nCtlId2)
{
    ResizeDlg_InitY2Ex(hwnd, cxFrame, cyFrame, nIdGrip, RSZ_DLG_DIR::RSZ_BOTH, nCtlId1, nCtlId2);
}
int ResizeDlg_CalcDeltaY2(HWND hwnd, int dy, int cy, int nCtlId1, int nCtlId2);
void ResizeDlgCtl(HWND hwndDlg, int nCtlId, int dx, int dy);
HDWP DeferCtlPos(HDWP hdwp, HWND hwndDlg, int nCtlId, int dx, int dy, UINT uFlags);


// Takes ownership of hBmp and deletes the bitmap it replaces; pass NULL on WM_DESTROY.
void SetBitmapControl(HWND hwnd, int nCtrlId, HBITMAP hBmp);
void SetBitmapControlResample(HWND hwnd, int nCtrlId, HBITMAP hBmp, int width, int height);
void MakeBitmapButton(HWND hwnd, int nCtrlId, WORD uBmpId, int width, int height);
void MakeColorPickButton(HWND hwnd, int nCtrlId, HINSTANCE hInstance, COLORREF crColor);
void DeleteBitmapButton(HWND hwnd, int nCtrlId);

void StatusSetText(HWND hwnd, BYTE nPart, LPCWSTR lpszText);
void StatusSetTextID(HWND hwnd, BYTE nPart, UINT uID);

int Toolbar_GetButtons(HANDLE hwnd, int cmdBase, LPWSTR lpszButtons, int cchButtons);
int Toolbar_SetButtons(HANDLE hwnd, int cmdBase, LPCWSTR lpszButtons, LPCTBBUTTON ptbb, int ctbb);

    // ----------------------------------------------------------------------------

inline int GetDlgCtrlWidth(HWND hwndDlg, int nCtrlId)
{
    RECT rc;
    GetWindowRect(GetDlgItem(hwndDlg, nCtrlId), &rc);
    return (rc.right - rc.left);
}

inline int GetDlgCtrlHeight(HWND hwndDlg, int nCtrlId)
{
    RECT rc;
    GetWindowRect(GetDlgItem(hwndDlg, nCtrlId), &rc);
    return (rc.bottom - rc.top);
}

UINT GetCurrentPPI(HWND hwnd);

inline int ScaleIntByDPI(int val, unsigned dpi)
{
    return MulDiv(val, dpi, USER_DEFAULT_SCREEN_DPI);
}
inline int ScaleIntToDPI(HWND hwnd, int val)
{
    UINT const dpi = Scintilla_GetWindowDPI(hwnd);
    return ScaleIntByDPI(val, dpi);
}

inline int ScaleFloatByDPI(float fVal, unsigned dpi)
{
    return static_cast<int>(lroundf((fVal * dpi) / static_cast<float>(USER_DEFAULT_SCREEN_DPI)));
}
inline int ScaleFloatToDPI(HWND hwnd, float fVal)
{
    UINT const dpi = Scintilla_GetWindowDPI(hwnd);
    return ScaleFloatByDPI(fVal, dpi);
}

inline unsigned LargeIconDPI()
{
    return static_cast<unsigned>(MulDiv(USER_DEFAULT_SCREEN_DPI, Settings2.LargeIconScalePrecent, 100));
};

// ----------------------------------------------------------------------------

HBITMAP ConvertIconToBitmap(const HICON hIcon, const int cx, const int cy);
HBITMAP ResampleIconToBitmap(HWND hwnd, const HICON hIcon, const int cx, const int cy);
void    SetUACIcon(HWND hwnd, const HMENU hMenu, const UINT nItem);
void    SetWinIcon(HWND hwnd, const HMENU hMenu, const UINT nItem);
void    SetGrepWinIcon(HWND hwnd, const HMENU hMenu, const UINT nItem);
void    UpdateWindowLayoutForDPI(HWND hwnd, const RECT *pRC, const UINT dpi);
//#define HandleDpiChangedMessage(hW,wP,lP) { UINT dpi; dpi = LOWORD(wP); /*dpi = HIWORD(wP);*/ \
//                                            UpdateWindowLayoutForDPI(hW, (RECT*)lP, dpi); }

#  define BMP_RESAMPLE_FILTER STOCK_FILTER_LANCZOS8
//#define BMP_RESAMPLE_FILTER   STOCK_FILTER_QUADRATICBSPLINE
HBITMAP ResampleImageBitmap(HWND hwnd, HBITMAP hbmp, int width, int height);
LRESULT SendWMSize(HWND hwnd, RECT* rc);
void    UpdateUI(HWND hwnd);
// HFONT   CreateAndSetFontDlgItemDPI(HWND hdlg, const int idDlgItem, int fontSize, bool bold);

// ----------------------------------------------------------------------------

inline void SimpleBeep()
{
    if (!Settings.MuteMessageBeep) {
        MessageBeep(0xFFFFFFFF);
    }
}
inline void AttentionBeep(UINT uType)
{
    if (!Settings.MuteMessageBeep) {
        MessageBeep(uType & MB_ICONMASK);
    }
}
// A command that does not apply to a rectangular or multiple selection only beeps.
inline void SelectionModeBeep()
{
    SimpleBeep();
}

inline void DialogEnableControl(HWND hdlg, int id, bool b)
{
    HWND const hctrl = GetDlgItem(hdlg, id);
    if (!b && (GetFocus() == hctrl)) {
        SendMessage(hdlg, WM_NEXTDLGCTL, 0, false);
    }
    EnableWindow(hctrl, b);
}

inline bool IsDialogControlEnabled(HWND hdlg, int id)
{
    return IsWindowEnabled(GetDlgItem(hdlg, id));
}

// --- Themed Dialogs ---------------------------------------------------------

#ifndef DLGTEMPLATEEX
#pragma pack(push, 1)
struct DLGTEMPLATEEX {
    WORD      dlgVer;
    WORD      signature;
    DWORD     helpID;
    DWORD     exStyle;
    DWORD     style;
    WORD      cDlgItems;
    short     x;
    short     y;
    short     cx;
    short     cy;
};
#pragma pack(pop)
#endif

[[nodiscard]] bool GetLocaleDefaultUIFont(LANGID lang, LPWSTR lpFaceName, WORD* wSize);
bool GetThemedDialogFont(LPWSTR lpFaceName, WORD* wSize);
DLGTEMPLATE* LoadThemedDialogTemplate(LPCTSTR lpDialogTemplateID, HINSTANCE hInstance);
// noexcept: an exception must not unwind through the dialog manager's frames.
using ThemedDlgProc = INT_PTR (CALLBACK*)(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR ThemedDialogBoxParam(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent, ThemedDlgProc lpDialogFunc, LPARAM dwInitParam);
inline INT_PTR ThemedDialogBox(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent, ThemedDlgProc lpDialogFunc)
{
    return ThemedDialogBoxParam(hInstance, lpTemplate, hWndParent, lpDialogFunc, 0);
}
HWND    CreateThemedDialogParam(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent, ThemedDlgProc lpDialogFunc, LPARAM dwInitParam);
void    CleanupDlgResources();

// filePath: initial file name in, selection out; initialDir: non-null, "" selects a default.
bool OpenFileDlg(HWND hwnd, std::wstring& filePath, LPCWSTR initialDir);
bool SaveFileDlg(HWND hwnd, std::wstring& filePath, const std::wstring& initialDir);

// General-purpose IFileDialog wrappers (FOS_ option flags)
bool FileOpenDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir,
                              LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions);
bool FileSaveDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir,
                              LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions);


// --- Hook Procedures for Std-System Dialogs ---------------------------------

extern WCHAR FontSelTitle[128];
INT_PTR CALLBACK FontDialogHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam) noexcept; // LPCFHOOKPROC
INT_PTR CALLBACK ColorDialogHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam) noexcept; // LPCCHOOKPROC

// ----------------------------------------------------------------------------


#endif //_NP3_DIALOGS_H_
