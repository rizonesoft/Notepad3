// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* Helpers.h                                                                   *
*   Definitions for general helper functions and macros                       *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

#include <string>

extern HINSTANCE g_hInstance;
extern HMODULE   g_hLngResContainer;

#define COUNTOF(ar) ARRAYSIZE(ar)   //#define COUNTOF(ar) (sizeof(ar)/sizeof(ar[0]))
#define CSTRLEN(s)  (COUNTOF(s)-1)

// Clamp for bounds known only at run time: defined for lower > upper (returns lower), unlike std::clamp.
template <typename T>
constexpr T ClampAnyBounds(T x, T lower, T upper) noexcept
{
    return (x < lower) ? lower : ((x > upper) ? upper : x);
}

inline bool IsKeyDown(int key)
{
    return (((GetKeyState(key) >> 8) & 0xff) != 0);
}

inline LPWSTR StrEnd(LPWSTR pStart)
{
    return pStart + lstrlen(pStart);
}

void BeginWaitCursor();
void EndWaitCursor();

bool ExeNameFromWnd(HWND,std::wstring&);
//BOOL Is32bitExe(LPCWSTR);
bool PrivateIsAppThemed();
//BOOL SetExplorerTheme(HWND);
bool SetTheme(HWND,LPCWSTR);
bool BitmapMergeAlpha(HBITMAP,COLORREF);
bool BitmapAlphaBlend(HBITMAP,COLORREF,BYTE);
bool BitmapGrayScale(HBITMAP);

bool SetWindowPathTitle(HWND,LPCWSTR);
void CenterDlgInParent(HWND);
void MakeBitmapButton(HWND hwnd, int nCtlId, HINSTANCE hInstance, WORD uBmpId);
void DeleteBitmapButton(HWND,int);
void SetWindowTransparentMode(HWND hwnd, bool bTransparentMode, int iOpacityLevel);

inline LRESULT StatusSetSimple(HWND hwnd, bool b)
{
    return SendMessage(hwnd, SB_SIMPLE, static_cast<WPARAM>(b), 0);
}
bool StatusSetText(HWND,UINT,LPCWSTR);

int Toolbar_GetButtons(HWND,int,LPWSTR,int);
int Toolbar_SetButtons(HWND,int,LPCWSTR,void*,int);
void Toolbar_SetButtonImage(HWND,int,int);

LRESULT SendWMSize(HWND);

inline UINT DlgBtnChk(bool b)
{
    return b ? BST_CHECKED : BST_UNCHECKED;
}

inline BOOL EnableCmd(HMENU hmenu, UINT id, bool b)
{
    return EnableMenuItem(hmenu, id, b ? MF_BYCOMMAND | MF_ENABLED : MF_BYCOMMAND | MF_GRAYED);
}

inline DWORD CheckCmd(HMENU hmenu, UINT id, bool b)
{
    return CheckMenuItem(hmenu, id, b ? MF_BYCOMMAND | MF_CHECKED : MF_BYCOMMAND | MF_UNCHECKED);
}


inline bool Has_UTF16_BOM(const WCHAR* p)
{
    return (*p == 0xFEFF) || (*p == 0xFFFE); // reverse
}

int LoadLngStringW(UINT uID, LPWSTR lpBuffer, int nBufferMax);
int LoadLngStringA(UINT uID, LPSTR lpBuffer, int nBufferMax);
inline int GetLngString(UINT uID, LPWSTR lpBuffer, int nBufferMax) { return LoadLngStringW(uID, lpBuffer, nBufferMax); }
inline int GetLngStringA(UINT uID, LPSTR lpBuffer, int nBufferMax) { return LoadLngStringA(uID, lpBuffer, nBufferMax); }
int FormatLngStringW(LPWSTR, int, UINT, ...);
int FormatLngStringA(LPSTR, int, UINT, ...);

bool PathIsLnkFile(LPCWSTR);
bool PathGetLnkPath(LPCWSTR,std::wstring&);
bool PathIsLnkToDirectory(LPCWSTR,std::wstring&);
std::wstring NewLinkFileName(LPCWSTR,LPCWSTR);
bool PathCreateLnk(LPCWSTR,LPCWSTR);

bool TrimStringW(LPWSTR);
bool ExtractFirstArgument(LPCWSTR, std::wstring&, std::wstring&);

LPWSTR GetFilenameStr(LPWSTR);

void PrepareFilterStr(LPWSTR);
void StrTab2Space(LPWSTR);
bool SearchPathEx(LPCWSTR,std::wstring&);
int  FormatNumberStr(LPWSTR);

std::wstring GetDefaultFavoritesDir();
std::wstring FileOpList(std::wstring_view);
std::wstring SystemQuickviewPath();

HDROP CreateDropHandle(LPCWSTR);

bool DirList_IsFileSelected(HWND);

bool ExecDDECommand(LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR);

inline bool PathIsExistingFile(LPCWSTR pszPath)
{
    return (PathFileExists(pszPath) && !PathIsDirectory(pszPath));
}

inline LRESULT SendWMCommandEx(HWND hwnd, UINT id, UINT hi) { return SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, hi), 0); }
inline LRESULT SendWMCommand(HWND hwnd, UINT id) { return SendWMCommandEx(hwnd, id, 1); }
inline BOOL PostWMCommandEx(HWND hwnd, UINT id, UINT hi) { return PostMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, hi), 0); }
inline BOOL PostWMCommand(HWND hwnd, UINT id) { return PostWMCommandEx(hwnd, id, 1); }

//==== StrNextTok methods ===================
CHAR*  StrNextTokA(CHAR*, const CHAR*);
WCHAR* StrNextTokW(WCHAR*, const WCHAR*);
#if defined(UNICODE) || defined(_UNICODE)
#define StrNextTok StrNextTokW
#else
#define StrNextTok _StrNextTokA
#endif

//==== StrIs(Not)Empty() =============================================

inline bool StrIsEmpty(LPCSTR s)
{
    return ((s == nullptr) || (*s == '\0'));
}
inline bool StrIsEmpty(LPCWSTR s)
{
    return ((s == nullptr) || (*s == L'\0'));
}
inline bool StrIsNotEmpty(LPCSTR s) { return !StrIsEmpty(s); }
inline bool StrIsNotEmpty(LPCWSTR s) { return !StrIsEmpty(s); }

//==== Ordinal comparisons of identifiers =====================

inline bool StrEqualsOrdinalI(LPCWSTR s1, LPCWSTR s2)
{
    return CompareStringOrdinal(s1, -1, s2, -1, TRUE) == CSTR_EQUAL;
}

inline bool StrStartsWithOrdinalI(LPCWSTR s, LPCWSTR prefix)
{
    auto const n = static_cast<int>(wcslen(prefix));
    return (static_cast<int>(wcsnlen(s, n)) == n) && (CompareStringOrdinal(s, n, prefix, n, TRUE) == CSTR_EQUAL);
}


//==== History Functions ======================================================
inline constexpr int HISTORY_ITEMS = 50;


struct HISTORY {
    std::wstring psz[HISTORY_ITEMS]; // empty: no entry
    int  iCurItem;            // Current Item

};
using PHISTORY = HISTORY*;

extern HISTORY g_mHistory;

bool History_Init(PHISTORY);
bool History_Uninit(PHISTORY);
bool History_Add(PHISTORY,LPCWSTR);
bool History_Forward(PHISTORY,std::wstring&);
bool History_Back(PHISTORY,std::wstring&);
bool History_CanForward(PHISTORY);
bool History_CanBack(PHISTORY);
void History_UpdateToolbar(PHISTORY,HWND,int,int);

//==== MRU Functions ==========================================================
inline constexpr int MRU_MAXITEMS = 24;
inline constexpr int MRU_NOCASE    = 1;
inline constexpr int MRU_UTF8      = 2;

struct MRULIST {

    WCHAR  szRegKey[256];
    int   iFlags;
    int   iSize;
    std::wstring pszItems[MRU_MAXITEMS]; // empty: no entry

};
using PMRULIST = MRULIST*;
using LPMRULIST = MRULIST*;

LPMRULIST MRU_Create(LPCWSTR,int,int);
bool      MRU_Destroy(LPMRULIST);
bool      MRU_Add(LPMRULIST,LPCWSTR);
bool      MRU_Delete(LPMRULIST,int);
bool      MRU_Empty(LPMRULIST);
int       MRU_Count(LPMRULIST);
std::wstring MRU_Enum(LPMRULIST,int);
bool      MRU_Load(LPMRULIST);
bool      MRU_Save(LPMRULIST);
void      MRU_LoadToCombobox(HWND,LPCWSTR);
void      MRU_AddOneItem(LPCWSTR,LPCWSTR);

//==== Themed Dialogs =========================================================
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

bool GetThemedDialogFont(LPWSTR,WORD*);
DLGTEMPLATE* LoadThemedDialogTemplate(LPCTSTR,HINSTANCE);
// noexcept: an exception must not unwind through the dialog manager's frames.
using ThemedDlgProc = INT_PTR (CALLBACK*)(HWND, UINT, WPARAM, LPARAM) noexcept;
INT_PTR ThemedDialogBoxParam(HINSTANCE,LPCTSTR,HWND,ThemedDlgProc,LPARAM);
inline INT_PTR ThemedDialogBox(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent, ThemedDlgProc lpDialogFunc)
{
    return ThemedDialogBoxParam(hInstance, lpTemplate, hWndParent, lpDialogFunc, 0);
}

//==== MinimizeToTray Functions - see comments in Helpers.c ===================
bool GetDoAnimateMinimize(VOID);
VOID MinimizeWndToTray(HWND hWnd);
VOID RestoreWndFromTray(HWND hWnd);


#define rgbDarkBkgColorRef   (RGB(0x1F, 0x1F, 0x1F))
#define rgbDarkBtnFcColorRef (RGB(0x33, 0x33, 0x33))
#define rgbDarkTxtColorRef   (RGB(0xEF, 0xEF, 0xEF))

inline int SetModeBkColor(const HDC hdc, const bool bDarkMode)
{
    return SetBkColor(hdc, bDarkMode ? rgbDarkBkgColorRef : GetSysColor(COLOR_WINDOW));
}

inline int SetModeBtnFaceColor(const HDC hdc, const bool bDarkMode)
{
    return SetBkColor(hdc, bDarkMode ? rgbDarkBtnFcColorRef : GetSysColor(COLOR_BTNFACE));
}

inline COLORREF GetModeBkColor(const bool bDarkMode)
{
    return bDarkMode ? rgbDarkBkgColorRef : static_cast<COLORREF>(GetSysColor(COLOR_WINDOW));
}

inline COLORREF GetModeBtnfaceColor(const bool bDarkMode)
{
    return bDarkMode ? rgbDarkBtnFcColorRef : static_cast<COLORREF>(GetSysColor(COLOR_BTNFACE));
}


inline int SetModeTextColor(const HDC hdc, const bool bDarkMode)
{
    return SetTextColor(hdc, bDarkMode ? rgbDarkTxtColorRef : GetSysColor(COLOR_BTNTEXT));
}

inline COLORREF GetModeTextColor(const bool bDarkMode)
{
    return bDarkMode ? rgbDarkTxtColorRef : static_cast<COLORREF>(GetSysColor(COLOR_BTNTEXT));
}

extern HBRUSH  g_hbrDarkModeBkgBrush;
extern HBRUSH  g_hbrDarkModeBtnFcBrush;

inline INT_PTR SetDarkModeCtlColors(const HDC hdc)
{
    SetBkColor(hdc, rgbDarkBkgColorRef); // (!) non-button static controls
    SetTextColor(hdc, rgbDarkTxtColorRef);
    //~RECT rc;
    //~GetWindowRect(WindowFromDC(hdc), &rc);
    //~DrawEdge(hdc, &rc, EDGE_RAISED, BF_FLAT | BF_MONO);
    return reinterpret_cast<INT_PTR>(g_hbrDarkModeBkgBrush);
}

// std::terminate handler: names the failure and fails fast, keeping the crash report.
// std::set_terminate is per thread, so wWinMain and each thread entry install it.
void FatalTerminateHandler() noexcept;

// A diagnostic line on the debugger output; keeps the last error.
void DiagLog(const wchar_t* fmt, ...);

///   End of Helpers.h   \\\
