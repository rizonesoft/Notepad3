// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* minipath.h                                                                  *
*   Global definitions and declarations                                       *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include <string>
#include "resource.h"
#include "MpDlapi.h"

//==== Main Window ============================================================
#define WC_MINIPATH L"MiniPath"

#define WS_MINIPATH (WS_OVERLAPPEDWINDOW ^ \
                    (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | \
                    (WS_CLIPCHILDREN | WS_POPUP)


//==== Data Type for WM_COPYDATA ==============================================
#define DATA_MINIPATH_PATHARG 0xFB30


//==== ComboBox Control =======================================================
//#define WC_COMBOBOX L"ComboBox"

#define WS_DRIVEBOX (WS_CHILD | \
                     /*WS_VISIBLE |*/ \
                     WS_CLIPSIBLINGS | \
                     WS_VSCROLL | \
                     CBS_DROPDOWNLIST)


//==== Listview Control =======================================================
#define WS_DIRLIST (WS_CHILD | \
                    WS_VISIBLE | \
                    WS_CLIPSIBLINGS | \
                    WS_CLIPCHILDREN | \
                    LVS_REPORT | \
                    LVS_NOCOLUMNHEADER | \
                    LVS_SHAREIMAGELISTS | \
                    LVS_AUTOARRANGE | \
                    LVS_SINGLESEL | \
                    LVS_SHOWSELALWAYS)


//==== Toolbar Style ==========================================================
#define WS_TOOLBAR (WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | \
                    TBSTYLE_TOOLTIPS | TBSTYLE_ALTDRAG | TBSTYLE_LIST | \
                    CCS_NODIVIDER | CCS_NOPARENTALIGN)


//==== ReBar Style ============================================================
#define WS_REBAR (WS_CHILD | /*WS_VISIBLE |*/ WS_CLIPCHILDREN | WS_BORDER | \
                  RBS_VARHEIGHT | RBS_BANDBORDERS /*| RBS_FIXEDORDER */ | \
                  CCS_NODIVIDER |/*CCS_NORESIZE | */CCS_NOPARENTALIGN)


//==== Ids ====================================================================
#define IDC_STATUSBAR 0x00A0
#define IDC_TOOLBAR   0x00A1
#define IDC_REBAR     0x00A2
#define IDC_DRIVEBOX  0xA000
#define IDC_DIRLIST   0xA001


//==== Statusbar ==============================================================
#define ID_FILEINFO   0
#define ID_MENUHELP 255


//==== Timer for Change Notifications =========================================
#define ID_TIMER 0xA000


//==== Callback Message from System Tray ======================================
#define WM_TRAYMESSAGE WM_USER


//==== TypeDefs ======================================
struct WININFO {
    int x;
    int y;
    int cx;
    int cy;
};


enum class UseTargetApp : int { UTA_UNDEFINED = 0,  UTA_LAUNCH_TARGET = 1, UTA_DEFINE_TARGET = 4 };
enum class TargetAppMode : int { TAM_ALWAYS_RUN = 0, TAM_SEND_DROP_MSG = 1, TAM_SEND_DDE_MSG = 2 };


// ----------------------------------------------------------------------------

struct SETTINGS_T {
    bool      bSaveSettings;
    bool      bNP3sFavoritesSettings;
    bool      bClearReadOnly;
    bool      bRenameOnCollision;
    bool      bSingleClick;
    bool      bTrackSelect;
    bool      bFullRowSelect;
    int       iStartupDir;
    int       iEscFunction;
    bool      bFocusEdit;
    bool      bAlwaysOnTop;
    bool      bTransparentMode;
    bool      bMinimizeToTray;
    bool      fUseRecycleBin;
    bool      fNoConfirmDelete;
    bool      bShowToolbar;
    bool      bShowStatusbar;
    bool      bShowDriveBox;
    int       cxGotoDlg;
    int       cxOpenWithDlg;
    int       cyOpenWithDlg;
    int       cxCopyMoveDlg;

    bool      bHasQuickview;

    bool      bNegFilter;
    bool      bDefCrNoFilt;
    bool      bDefCrFilter;
    COLORREF  crNoFilt;
    COLORREF  crFilter;
    COLORREF  crCustom[16];

    WININFO   wi;

    DWORD     dwFillMask;
    int       nSortFlags;
    bool      fSortRev;

    std::wstring szCurDir;
    std::wstring szQuickview;
    std::wstring szQuickviewParams;
    std::wstring tchFavoritesDir;
    std::wstring tchOpenWithDir;
    WCHAR     tchToolbarButtons[512];
    std::wstring tchToolbarBitmap;
    std::wstring tchToolbarBitmapHot;
    std::wstring tchToolbarBitmapDisabled;
    WCHAR     tchFilter[DL_FILTER_BUFSIZE];

};
using PSETTINGS_T = SETTINGS_T*;

extern SETTINGS_T Settings;
extern SETTINGS_T Defaults;


struct SETTINGS2_T {
    int      OpacityLevel;
    int      FocusLostOpacity;

};
using PSETTINGS2_T = SETTINGS2_T*;

extern SETTINGS2_T Settings2;


//==== Globals of minipath.cpp ================================================
extern HWND   hwndMain;
extern HWND   hwndDirList;
extern HICON  g_hDlgIconSmall;
extern std::wstring g_wchIniFile;
extern std::wstring g_wchIniFile2;
extern std::wstring g_wchNP3IniFile;
extern WCHAR  g_UsedLngLocaleName[LOCALE_NAME_MAX_LENGTH];
extern std::wstring lpFilterArg;

extern int flagNoReuseWindow;
extern int flagStartAsTrayIcon;
extern int flagPortableMyDocs;
extern int flagGotoFavorites;
extern int flagNoFadeHidden;
extern int flagToolbarLook;
extern int flagPosParam;

extern UseTargetApp  eUseTargetApplication;
extern TargetAppMode eTargetApplicationMode;
extern std::wstring szTargetApplication;
extern std::wstring szTargetApplicationParams;
extern std::wstring szTargetApplicationWndClass;
extern WCHAR szDDEMsg[256];
extern WCHAR szDDEApp[256];
extern WCHAR szDDETopic[256];


//==== Function Declarations ==================================================
bool InitApplication(HINSTANCE);
HWND InitInstance(HINSTANCE,LPCWSTR,int);
bool ActivatePrevInst();
void ShowNotifyIcon(HWND,bool);

bool ChangeDirectory(HWND,LPCWSTR,bool);
void ParseCommandLine();

bool DisplayPath(std::wstring_view,UINT);
bool DisplayLnkFile(LPCWSTR);

void LoadTargetParamsOnce(void);
void LaunchTarget(LPCWSTR,bool);
void SnapToTarget(HWND);
void SnapToDefaultPos(HWND);

LRESULT CALLBACK MainWndProc(HWND,UINT,WPARAM,LPARAM) noexcept;
LRESULT MsgCreate(HWND,WPARAM,LPARAM);
void    CreateBars(HWND,HINSTANCE);
void    MsgThemeChanged(HWND,WPARAM,LPARAM);
void    MsgSize(HWND,WPARAM,LPARAM);
void    MsgInitMenu(HWND,WPARAM,LPARAM);
LRESULT MsgCommand(HWND,WPARAM,LPARAM);
LRESULT MsgNotify(HWND,WPARAM,LPARAM);
LRESULT MsgDrawItem(HWND, WPARAM, LPARAM);


// deprecated
LANGID GetLangIdByLocaleName(LPCWSTR pLocaleName);

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer);
#endif

///   End of minipath.h   \\\
