// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* minipath.c                                                                  *
*   Main application window functionality                                     *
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
#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
#define NOMINMAX 1
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <strsafe.h>
#include <pathcch.h>
#include <muiload.h>
#include <algorithm>
#include <exception>
#include <vector>

#include "dlapi.h"
#include "dialogs.h"
#include "config.h"
#include "..\..\src\DarkMode\DarkMode.h"
#include "minipath.h"
#include "resource.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Win32Buffer.h"

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "muiload.lib")
#pragma comment(lib, "psapi.lib")


SETTINGS_T Settings;
SETTINGS_T Defaults;
SETTINGS2_T Settings2;

//HICON     g_hDlgIcon128 = NULL;
HICON     g_hDlgIconBig = nullptr;
HICON     g_hDlgIconSmall = nullptr;

HBRUSH    g_hbrDarkModeBkgBrush = nullptr;
HBRUSH    g_hbrDarkModeBtnFcBrush = nullptr;

/******************************************************************************
*
* Local Variables for minipath.c
*
*/
static HWND      hwndStatus;
static HWND      hwndToolbar;
static HWND      hwndReBar;


constexpr int NUMTOOLBITMAPS  = 15;
constexpr int NUMINITIALTOOLS  = 6;

constexpr int TBFILTERBMP = 13;

TBBUTTON  tbbMainWnd[] = { {0,IDT_HISTORY_BACK,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {1,IDT_HISTORY_FORWARD,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {2,IDT_UPDIR,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {3,IDT_ROOT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {4,IDT_VIEW_FAVORITES,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {5,IDT_FILE_PREV,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {6,IDT_FILE_NEXT,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {7,IDT_FILE_RUN,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {8,IDT_FILE_QUICKVIEW,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {9,IDT_FILE_SAVEAS,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {10,IDT_FILE_COPYMOVE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {11,IDT_FILE_DELETE,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {12,IDT_FILE_DELETE2,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {13,IDT_VIEW_FILTER,TBSTATE_ENABLED,TBSTYLE_BUTTON,0,0},
    {0,0,0,TBSTYLE_SEP,0,0}
};

HWND      hwndDriveBox;
HWND      hwndDirList;

HWND      hwndMain;

HANDLE    hChangeHandle = INVALID_HANDLE_VALUE;

HISTORY   g_mHistory;

std::wstring g_wchIniFile;
std::wstring g_wchIniFile2;
std::wstring g_wchNP3IniFile;

int       nIdFocus = IDC_DIRLIST;
int       cyReBar;
int       cyReBarFrame;
int       cyDriveBoxFrame;

std::wstring lpPathArg;
std::wstring lpFilterArg;

UINT      wFuncCopyMove = FO_COPY;

UINT      msgTaskbarCreated = 0;

UseTargetApp eUseTargetApplication = UseTargetApp::UTA_DEFINE_TARGET;
TargetAppMode eTargetApplicationMode = TargetAppMode::TAM_ALWAYS_RUN;

std::wstring szTargetApplication;
std::wstring szTargetApplicationParams;
std::wstring szTargetApplicationWndClass;
WCHAR szDDEMsg[256] = L"";
WCHAR szDDEApp[256] = L"";
WCHAR szDDETopic[256] = L"";

bool bHasQuickview = false;

UINT16 g_uWinVer;

HINSTANCE            g_hInstance = nullptr;
HMODULE              g_hLngResContainer = nullptr;
WCHAR                g_UsedLngLocaleName[LOCALE_NAME_MAX_LENGTH] = { L'\0' };

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
static const WCHAR* const  g_tchAvailableLanguages = L"af-ZA be-BY de-DE el-GR en-GB en-US es-ES fi-FI fr-FR hi-IN hu-HU id-ID it-IT ja-JP ko-KR nl-NL pl-PL pt-BR pt-PT ru-RU sk-SK sv-SE tr-TR vi-VN zh-CN zh-TW";
#endif



//=============================================================================
//
// Flags
//
int flagNoReuseWindow   = 0;
int flagStartAsTrayIcon = 0;
int flagPortableMyDocs  = 0;
int flagGotoFavorites   = 0;
int flagNoFadeHidden    = 0;
int flagToolbarLook     = 0;
int flagPosParam        = 0;



// ============================================================================
// deprecated LCID/LANGID (!)  try to eliminate in future
// ----------------------------------------------------------------------------

inline int LangIDToLocaleName(const LANGID lngID, LPWSTR lpName_out, size_t cchName) {
    LCID const lcid = MAKELCID(lngID, SORT_DEFAULT);
    return LCIDToLocaleName(lcid, lpName_out, static_cast<int>(cchName), 0);
}

// ----------------------------------------------------------------------------
//
//  GetMUILanguageIndexByLocaleName
//
LANGID GetLangIdByLocaleName(LPCWSTR pLocaleName) {

    if (StrIsNotEmpty(pLocaleName)) {
        WCHAR wchLngLocalName[LOCALE_NAME_MAX_LENGTH];
        int res = ResolveLocaleName(pLocaleName, wchLngLocalName, COUNTOF(wchLngLocalName));
        if (res > 0) {
            // get LANGID
            DWORD value = 0;
            res = GetLocaleInfoEx(wchLngLocalName, LOCALE_ILANGUAGE | LOCALE_RETURN_NUMBER, reinterpret_cast<LPWSTR>(&value), sizeof(value) / sizeof(WCHAR));
            if (res > 0) {
                return static_cast<LANGID>(value);
            }
        }
    }
    return 1033; // (!) en-US, maybe not MUI_BASE_LNG_ID
}
// ============================================================================


//=============================================================================
//
//  _LngStrToMultiLngStr
//
//
static bool _LngStrToMultiLngStr(LPWSTR const pLngStr, LPWSTR pLngMultiStr, size_t cchLngMultiStrCnt) {

    bool rtnVal = true;

    size_t strLen = wcsnlen_s(pLngStr, STRSAFE_MAX_CCH);

    if ((strLen > 0) && pLngMultiStr && (cchLngMultiStrCnt > 0)) {

        WCHAR* lngMultiStrPtr = pLngMultiStr;
        WCHAR* last = pLngStr + (Has_UTF16_BOM(pLngStr) ? 1 : 0);
        while (last && rtnVal) {
            // make sure you validate the user input
            WCHAR* next = StrNextTok(last, L",; :");
            if (next) {
                *next = L'\0';
            }
            strLen = wcsnlen_s(last, LOCALE_NAME_MAX_LENGTH);
            if (strLen && IsValidLocaleName(last)) {
                lngMultiStrPtr[0] = L'\0';
                rtnVal &= SUCCEEDED(StringCchCatW(lngMultiStrPtr, (cchLngMultiStrCnt - (lngMultiStrPtr - pLngMultiStr)), last));
                lngMultiStrPtr += strLen + 1;
            }
            last = (next ? next + 1 : next);
        }
        // make sure there is a double null term for the multi-string
        if (rtnVal && (cchLngMultiStrCnt - (lngMultiStrPtr - pLngMultiStr))) {
            lngMultiStrPtr[0] = L'\0';
        }
        else { // fail and guard anyone whom might use the multi-string
            lngMultiStrPtr[0] = L'\0';
            lngMultiStrPtr[1] = L'\0';
        }
    }
    return rtnVal;
}


// fallback to buildin MUI_BASE_LNG_ID
inline HMODULE LangResourceInternalFallback() {
    StringCchCopy(g_UsedLngLocaleName, COUNTOF(g_UsedLngLocaleName), MUI_BASE_LNG_ID);
    LANGID const langID = GetLangIdByLocaleName(MUI_BASE_LNG_ID);
    SetThreadUILanguage(langID);
    InitMUILanguage(langID);
    return g_hInstance;
}


#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)

//=============================================================================
//
//  GetUserPreferredLanguage
//  ~~~ GetUserDefaultLocaleName(pszPrefLocaleName_out, int cchBuffer);
//
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer)
{
    ULONG numLngs = 0;
    DWORD cchLngsBuffer = 0;
    WCHAR wchLngLocalName[LOCALE_NAME_MAX_LENGTH] = { L'\0' };
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &numLngs, nullptr, &cchLngsBuffer)) {
        std::wstring lngsBuffer(cchLngsBuffer + 2, L'\0');
        if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &numLngs, lngsBuffer.data(), &cchLngsBuffer) && (numLngs > 0)) {
            // get the first (list ordered by preference)
            StringCchCopy(wchLngLocalName, COUNTOF(wchLngLocalName), lngsBuffer.c_str());
        }
        else {
            numLngs = 0;
        }
    }
    if (!numLngs) { // last try
        numLngs = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SNAME, reinterpret_cast<LPWSTR>(wchLngLocalName), COUNTOF(wchLngLocalName)) > 1 ? 1 : 0;
    }
    if (numLngs) {
        StringCchCopy(pszPrefLocaleName_out, cchBuffer, wchLngLocalName);
    }
    return numLngs > 0;
}

//=============================================================================
//
//  _LoadLanguageResources
//
static HMODULE _LoadLanguageResources(const WCHAR* localeName)
{
    bool const bLngAvailable = (StrStrI(g_tchAvailableLanguages, localeName) != nullptr);

    if (!bLngAvailable) {
        // ===  prevents "Preferred Language not available" next time  ===
        ErrorMessage(2, IDS_WARN_PREF_LNG_NOT_AVAIL, localeName);
        if (!g_wchIniFile.empty()) {
            IniFileSetString(g_wchIniFile.c_str(), L"Settings2", L"PreferredLanguageLocaleName", MUI_BASE_LNG_ID);
        }
        return LangResourceInternalFallback();
    }

    WCHAR tchAvailLngs[512] = { L'\0' };
    StringCchCopyW(tchAvailLngs, 512, g_tchAvailableLanguages);
    WCHAR tchUserLangMultiStrg[512] = { L'\0' };
    if (!_LngStrToMultiLngStr(tchAvailLngs, tchUserLangMultiStrg, 512)) {
#ifdef _DEBUG
        MsgBoxLastError(L"Trying to load Language resource!", ERROR_MUI_INVALID_LOCALE_NAME);
#endif
        return LangResourceInternalFallback();
    }

    // set the appropriate fallback list
    DWORD langCount = 0;
    // using SetProcessPreferredUILanguages is recommended for new applications (esp. multi-threaded applications)
    if (!SetThreadPreferredUILanguages(MUI_LANGUAGE_NAME, tchUserLangMultiStrg, &langCount) || (langCount == 0)) {
#ifdef _DEBUG
        MsgBoxLastError(L"Trying to set preferred Language!", ERROR_RESOURCE_LANG_NOT_FOUND);
#endif
        return LangResourceInternalFallback();
    }
    
    // deprecated:
    LANGID const langID = GetLangIdByLocaleName(localeName);
    SetThreadUILanguage(langID);

    // NOTES:
    // an application developer that makes the assumption the fallback list provided by the
    // system / OS is entirely sufficient may or may not be making a good assumption based  mostly on:
    // A. your choice of languages installed with your application
    // B. the languages on the OS at application install time
    // C. the OS users propensity to install/uninstall language packs
    // D. the OS users propensity to change language settings

    // obtains access to the proper resource container
    // for standard Win32 resource loading this is normally a PE module - use LoadLibraryEx

    bool const bIsInternalLng = (wcscmp(localeName, MUI_BASE_LNG_ID) == 0);

    HMODULE hLangResourceContainer = g_hInstance;
    if (!bIsInternalLng) {
        // absolute: the default DLL search path holds System32 only (see wWinMain)
        std::wstring lngDll(L"lng\\mplng.dll");
        hLangResourceContainer = (Path_AbsoluteFromAppText(lngDll, false) == ERROR_SUCCESS)
                                 ? LoadMUILibraryW(lngDll.c_str(), MUI_LANGUAGE_NAME, langID) : nullptr;
    }

    if (!hLangResourceContainer) {
        // ===  prevents "Preferred Language not available" next time  ===
        ErrorMessage(2, IDS_WARN_PREF_LNG_NOT_AVAIL, localeName);
        if (!g_wchIniFile.empty()) {
            IniFileSetString(g_wchIniFile.c_str(), L"Settings2", L"PreferredLanguageLocaleName", MUI_BASE_LNG_ID);
        }
        return LangResourceInternalFallback();
    }

    // MUI Language for common controls
    InitMUILanguage(langID);
    return hLangResourceContainer;
}

#endif  // HAVE_DYN_LOAD_LIBS_MUI_LNGS


//=============================================================================
//
//  WinMain()
//
//
int WINAPI wWinMain(HINSTANCE hInstance,HINSTANCE hPrevInst,LPWSTR lpCmdLine,int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInst);

    std::set_terminate(FatalTerminateHandler);

    // load DLLs only from System32 or by full path (DLL planting)
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    MSG    msg;
    HWND   hwnd;
    HACCEL hAcc;


    // Set global variable g_hInstance
    g_hInstance = hInstance;

    // Set the Windows version global variable
#pragma warning (push)
#pragma warning (disable : 4996 ) /* deprecated method */
#pragma message ("TODO: use #include <VersionHelpers.h> to replace GetVersion() ")
    g_uWinVer = LOWORD(GetVersion());
    g_uWinVer = MAKEWORD(HIBYTE(g_uWinVer),LOBYTE(g_uWinVer));
#pragma warning (pop)

    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX);

    // Command Line, Ini File and Flags
    InitDarkMode();
    InitDefaultSettings();
    ParseCommandLine();
    FindIniFile();
    TestIniFile();
    CreateIniFile();
    LoadFlags();

    // Try to activate another window
    if (ActivatePrevInst()) {
        return 0;
    }

    // Init OLE and Common Controls
    (void)OleInitialize(nullptr);

    INITCOMMONCONTROLSEX icex = { sizeof(INITCOMMONCONTROLSEX) };
    icex.dwICC = ICC_WIN95_CLASSES | ICC_COOL_CLASSES | ICC_BAR_CLASSES | ICC_USEREX_CLASSES | ICC_NATIVEFNTCTL_CLASS | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    msgTaskbarCreated = RegisterWindowMessage(L"TaskbarCreated");

    // Load Settings
    LoadSettings();

#ifdef D_NP3_WIN10_DARK_MODE
    SetDarkMode(IsDarkModeSupported() /* && Settings.WinThemeDarkMode*/); // settings
#endif

    g_hbrDarkModeBkgBrush = CreateSolidBrush(GetModeBkColor(UseDarkMode()));
    g_hbrDarkModeBtnFcBrush = CreateSolidBrush(GetModeBtnfaceColor(UseDarkMode()));


    // ----------------------------------------------------
    // MultiLingual
    //
#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)

    g_hLngResContainer = _LoadLanguageResources(g_UsedLngLocaleName);

#else

    g_hLngResContainer = LangResourceInternalFallback();

#endif

    // ----------------------------------------------------

    if (!InitApplication(hInstance)) {
        return FALSE;
    }

    hwnd = InitInstance(hInstance, lpCmdLine, nCmdShow);
    if (!hwnd) {
        return FALSE;
    }

    hAcc = LoadAccelerators(hInstance,MAKEINTRESOURCE(IDR_MAINWND));

    while (GetMessage(&msg,nullptr,0,0)) {
        if (!TranslateAccelerator(hwnd,hAcc,&msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    if (g_hLngResContainer != g_hInstance) {
        FreeMUILibrary(g_hLngResContainer);
    }
    OleUninitialize();

    return static_cast<int>(msg.wParam);
}


//=============================================================================
//
//  InitApplication()
//
//
bool InitApplication(HINSTANCE hInstance)
{
    UINT const dpi = GetDpiForSystem();
    // ICON_BIG
    int const cxb = GetSystemMetricsForDpi(SM_CXICON, dpi);
    int const cyb = GetSystemMetricsForDpi(SM_CYICON, dpi);
    // ICON_SMALL
    int const cxs = GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    int const cys = GetSystemMetricsForDpi(SM_CYSMICON, dpi);

    //UINT const fuLoad = LR_DEFAULTCOLOR | LR_SHARED;

    //if (!g_hDlgIcon128) {
    //  LoadIconWithScaleDown(hInstance, MAKEINTRESOURCE(IDR_MAINWND), 128, 128, &g_hDlgIcon128);
    //}
    if (!g_hDlgIconBig) {
        LoadIconWithScaleDown(hInstance, MAKEINTRESOURCE(IDR_MAINWND), cxb, cyb, &g_hDlgIconBig);
    }
    if (!g_hDlgIconSmall) {
        LoadIconWithScaleDown(hInstance, MAKEINTRESOURCE(IDR_MAINWND), cxs, cys, &g_hDlgIconSmall);
    }

    WNDCLASS wc;
    ZeroMemory(&wc, sizeof(WNDCLASS));

    wc.style         = CS_BYTEALIGNWINDOW;
    wc.lpfnWndProc   = static_cast<WNDPROC>(MainWndProc);
    wc.cbClsExtra    = 0;
    wc.cbWndExtra    = 0;
    wc.hInstance     = hInstance;
    wc.hIcon         = g_hDlgIconSmall;
    wc.hCursor       = LoadCursor(hInstance,IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_3DFACE+1);
    wc.lpszMenuName  = nullptr;
    wc.lpszClassName = WC_MINIPATH;

    return RegisterClass(&wc);

}


//=============================================================================
//
//  InitInstance()
//
//
HWND InitInstance(HINSTANCE hInstance,LPCWSTR pszCmdLine,int nCmdShow)
{
    UNREFERENCED_PARAMETER(pszCmdLine);

    WININFO wi = Settings.wi;

    RECT rc;
    rc.left = wi.x;
    rc.top = wi.y;
    rc.right = wi.x + wi.cx;
    rc.bottom = wi.y + wi.cy;
    RECT rc2;
    MONITORINFO mi;


    HMONITOR hMonitor = MonitorFromRect(&rc,MONITOR_DEFAULTTONEAREST);
    mi.cbSize = sizeof(mi);
    GetMonitorInfo(hMonitor,&mi);

    if (wi.x == CW_USEDEFAULT || wi.y == CW_USEDEFAULT ||
            wi.cx == CW_USEDEFAULT || wi.cy == CW_USEDEFAULT) {

        // default window position
        SystemParametersInfo(SPI_GETWORKAREA,0,&rc,0);
        wi.x = rc.left + 16;
        wi.y = rc.top + 16;
        wi.cx = 272;
        wi.cy = 640;
    }

    else {

        // fit window into working area of current monitor
        wi.x += (mi.rcWork.left - mi.rcMonitor.left);
        wi.y += (mi.rcWork.top - mi.rcMonitor.top);
        if (wi.x < mi.rcWork.left) {
            wi.x = mi.rcWork.left;
        }
        if (wi.y < mi.rcWork.top) {
            wi.y = mi.rcWork.top;
        }
        if (wi.x + wi.cx > mi.rcWork.right) {
            wi.x -= (wi.x + wi.cx - mi.rcWork.right);
            if (wi.x < mi.rcWork.left) {
                wi.x = mi.rcWork.left;
            }
            if (wi.x + wi.cx > mi.rcWork.right) {
                wi.cx = mi.rcWork.right - wi.x;
            }
        }
        if (wi.y + wi.cy > mi.rcWork.bottom) {
            wi.y -= (wi.y + wi.cy - mi.rcWork.bottom);
            if (wi.y < mi.rcWork.top) {
                wi.y = mi.rcWork.top;
            }
            if (wi.y + wi.cy > mi.rcWork.bottom) {
                wi.cy = mi.rcWork.bottom - wi.y;
            }
        }
        SetRect(&rc,wi.x,wi.y,wi.x+wi.cx,wi.y+wi.cy);
        if (!IntersectRect(&rc2,&rc,&mi.rcWork)) {
            wi.y = mi.rcWork.top + 16;
            wi.cy = mi.rcWork.bottom - mi.rcWork.top - 32;
            wi.cx = std::min(static_cast<int>(mi.rcWork.right - mi.rcWork.left - 32),wi.cy);
            wi.x = mi.rcWork.right - wi.cx - 16;
        }
    }

    hwndMain = CreateWindowEx(
                   0,
                   WC_MINIPATH,
                   L"MinPath",
                   WS_MINIPATH,
                   wi.x,
                   wi.y,
                   wi.cx,
                   wi.cy,
                   nullptr,
                   nullptr,
                   hInstance,
                   nullptr);

    if (Settings.bAlwaysOnTop) {
        SetWindowPos(hwndMain, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    }

    SetWindowTransparentMode(hwndMain, Settings.bTransparentMode, Settings2.OpacityLevel);

    if (!flagStartAsTrayIcon) {
        ShowWindow(hwndMain,nCmdShow);
        UpdateWindow(hwndMain);
    } else {
        ShowWindow(hwndMain,SW_HIDE);    // trick ShowWindow()
        ShowNotifyIcon(hwndMain,true);
    }

    // Pathname parameter
    if (!lpPathArg.empty()) {
        DisplayPath(lpPathArg.c_str(),IDS_ERR_CMDLINE);
    }

    // Use a startup directory
    else if (Settings.iStartupDir) {
        if (Settings.iStartupDir == 1) {
            std::wstring mruDirectory;
            if (IniFileGetString(g_wchIniFile.c_str(), L"Settings", L"MRUDirectory", L"", mruDirectory)) {
                DisplayPath(mruDirectory.c_str(),IDS_ERR_STARTUPDIR);
            } else {
                ErrorMessage(2,IDS_ERR_STARTUPDIR);
            }
        } else {
            DisplayPath(Settings.tchFavoritesDir.c_str(),IDS_ERR_STARTUPDIR);
        }
    }

    // Favorites
    else if (flagGotoFavorites) {
        DisplayPath(Settings.tchFavoritesDir.c_str(),IDS_ERR_FAVORITES);
    }

    // Update Dirlist
    if (!ListView_GetItemCount(hwndDirList)) {
        PostMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
    }

    Settings.wi = wi;

    return(hwndMain);
}


//=============================================================================
//
// _SetTargetAppMenuEntry()
//
// Change "Open" Context Menu Item
//
static void __fastcall _SetTargetAppMenuEntry(HMENU hMenu)
{
    if (!hMenu) {
        return;
    }

    LoadTargetParamsOnce();

    DLITEM dli = { DLI_ALL, L"", L"", DLE_NONE };
    DirList_GetItem(hwndDirList, -1, &dli);
    if (dli.ntype != DLE_DIR) {
        WCHAR wchMenuEntry[MAX_PATH] = { L'\0' };
        WCHAR wchTargetAppName[MAX_PATH] = { L'\0' };
        std::wstring_view name(PathFindFileName(szTargetApplication.c_str()));
        name.remove_suffix(wcslen(PathFindExtension(name.data())));
        StringCchCopyN(wchTargetAppName, COUNTOF(wchTargetAppName), name.data(), name.size());

        if ((eUseTargetApplication == UseTargetApp::UTA_DEFINE_TARGET) ||
                ((eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) && StrIsEmpty(wchTargetAppName))) {
            StringCchCopy(wchTargetAppName, COUNTOF(wchTargetAppName), L"...");
        }

        if (StrIsNotEmpty(wchTargetAppName)) {
            FormatLngStringW(wchMenuEntry, COUNTOF(wchMenuEntry), IDS_OPEN_FILE_WITH, wchTargetAppName);
            MENUITEMINFO menuitem;
            ZeroMemory(&menuitem, sizeof(MENUITEMINFO));
            menuitem.cbSize = sizeof(MENUITEMINFO);
            menuitem.fMask = MIIM_TYPE | MIIM_DATA;
            GetMenuItemInfo(hMenu, IDM_FILE_OPEN, FALSE, &menuitem);
            menuitem.dwTypeData = wchMenuEntry;
            SetMenuItemInfo(hMenu, IDM_FILE_OPEN, FALSE, &menuitem);
        }
    }
    SetMenuDefaultItem(GetSubMenu(hMenu, 0), IDM_FILE_OPEN, FALSE);
}





//=============================================================================
//
//  _MiniPathSaveFileDlg()
//
static bool _MiniPathSaveFileDlg(HWND hwnd, std::wstring& file,
                                  LPCWSTR lpFilter, LPCWSTR lpInitialDir,
                                  LPCWSTR lpTitle)
{
    IFileSaveDialog *pfd = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_IFileSaveDialog, reinterpret_cast<void **>(&pfd));
    if (FAILED(hr)) {
        return false;
    }

    DWORD dwOpts = 0;
    pfd->GetOptions(&dwOpts);
    pfd->SetOptions(dwOpts | FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST |
                            FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_NODEREFERENCELINKS);

    if (lpTitle && *lpTitle) {
        pfd->SetTitle(lpTitle);
    }

    // Convert double-null-terminated filter string to COMDLG_FILTERSPEC
    if (lpFilter && *lpFilter) {
        int count = 0;
        LPCWSTR p = lpFilter;
        while (*p) {
            p += lstrlenW(p) + 1;
            if (*p == L'\0') { break; }
            p += lstrlenW(p) + 1;
            ++count;
        }
        if (count > 0) {
            std::vector<COMDLG_FILTERSPEC> spec(static_cast<size_t>(count));
            p = lpFilter;
            size_t i = 0;
            while (*p && i < spec.size()) {
                spec[i].pszName = p;
                p += lstrlenW(p) + 1;
                spec[i].pszSpec = p;
                p += lstrlenW(p) + 1;
                ++i;
            }
            pfd->SetFileTypes(static_cast<UINT>(count), spec.data());
        }
    }

    if (lpInitialDir && *lpInitialDir) {
        IShellItem *psi = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(lpInitialDir, nullptr,
                IID_IShellItem, reinterpret_cast<void **>(&psi)))) {
            pfd->SetFolder(psi);
            psi->Release();
        }
    }

    if (!file.empty()) {
        LPCWSTR fn = PathFindFileName(file.c_str());
        if (fn && *fn) {
            pfd->SetFileName(fn);
        }
    }

    bool result = false;

    hr = pfd->Show(hwnd);

    if (SUCCEEDED(hr)) {
        IShellItem *psi = nullptr;
        if (SUCCEEDED(pfd->GetResult(&psi))) {
            LPWSTR path = nullptr;
            if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                file = path;
                CoTaskMemFree(path);
                result = true;
            }
            psi->Release();
        }
    }

    pfd->Release();
    return result;
}


//=============================================================================
//
//  _SetCurrentDirectoryOf()
//
//  Makes the directory of a full path current; a bare name leaves it unchanged.
//
static void _SetCurrentDirectoryOf(LPCWSTR path)
{
    std::wstring const directory(Path_DirectoryViewText(path));
    if (directory != path) {
        SetCurrentDirectory(directory.c_str());
    }
}


//=============================================================================
//
//  MainWndProc()
//
//  Messages are distributed to the MsgXXX-handlers
//
//
LRESULT CALLBACK MainWndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{

    static bool bShutdownOK;

    switch(umsg) {

    case WM_CREATE: {

#ifdef D_NP3_WIN10_DARK_MODE
        if (IsDarkModeSupported()) {
            AllowDarkModeForWindowEx(hwnd, CheckDarkModeEnabled());
            RefreshTitleBarThemeColor(hwnd);
        }
#endif

        // Init directory watching
        // iAutoRefreshRate is in 1/10 sec
        int const iAutoRefreshRate = IniFileGetInt(g_wchIniFile.c_str(), L"Settings2", L"AutoRefreshRate", 30);
        if (iAutoRefreshRate) {
            SetTimer(hwnd,ID_TIMER,(iAutoRefreshRate * 100),nullptr);
        }
        return MsgCreate(hwnd,wParam,lParam);
    }


    case WM_DESTROY:
    case WM_ENDSESSION:
        if (!bShutdownOK) {

            WINDOWPLACEMENT wndpl;

            // Terminate directory watching
            KillTimer(hwnd,ID_TIMER);
            if (hChangeHandle != INVALID_HANDLE_VALUE) {
                FindCloseChangeNotification(hChangeHandle);
                hChangeHandle = INVALID_HANDLE_VALUE;
            }

            // GetWindowPlacement
            wndpl.length = sizeof(WINDOWPLACEMENT);
            GetWindowPlacement(hwnd,&wndpl);

            Settings.wi.x = wndpl.rcNormalPosition.left;
            Settings.wi.y = wndpl.rcNormalPosition.top;
            Settings.wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
            Settings.wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;

            DirList_Destroy(hwndDirList);
            DragAcceptFiles(hwnd,FALSE);

            History_Uninit(&g_mHistory);

            // prepare save
            Toolbar_GetButtons(hwndToolbar, IDT_HISTORY_BACK, Settings.tchToolbarButtons, COUNTOF(Settings.tchToolbarButtons));

            SaveSettings(false);

            bShutdownOK = true;
        }
        if (umsg == WM_DESTROY) {
            PostQuitMessage(0);
        }
        break;

    case WM_DRAWITEM:
        return MsgDrawItem(hwnd, wParam, lParam);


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

    // Reinitialize theme-dependent values and resize windows
    case WM_THEMECHANGED:
        MsgThemeChanged(hwnd,wParam,lParam);
        break;

    // update colors of DirList manually
    case WM_SYSCOLORCHANGE: {
        LRESULT const lret = DefWindowProc(hwnd,umsg,wParam,lParam);

        if (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrFilter) ? GetModeTextColor(UseDarkMode()) : Settings.crFilter);
            ListView_RedrawItems(hwndDirList,0,ListView_GetItemCount(hwndDirList)-1);
        } else {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrNoFilt) ? GetModeTextColor(UseDarkMode()) : Settings.crNoFilt);
            ListView_RedrawItems(hwndDirList,0,ListView_GetItemCount(hwndDirList)-1);
        }

        return lret;
    }

    case WM_NCXBUTTONDOWN:
        switch (HIWORD(wParam)) {
        case XBUTTON1:
            return SendWMCommand(hwnd, IDT_HISTORY_BACK);
        case XBUTTON2:
            return SendWMCommand(hwnd, IDT_HISTORY_FORWARD);
        default:
            break;
        }
        return DefWindowProc(hwnd, umsg, wParam, lParam);

    case WM_NCLBUTTONDOWN:
    case WM_NCMOUSEMOVE:
    case WM_NCLBUTTONUP:
    case WM_NCRBUTTONDOWN:
    case WM_NCMBUTTONDOWN:
    case WM_NCRBUTTONUP:
    case WM_NCMBUTTONUP: {
        HWND const hwndTT = reinterpret_cast<HWND>(SendMessage(hwndToolbar,TB_GETTOOLTIPS,0,0));
        if (wParam != HTCAPTION) {
            SendMessage(hwndTT,TTM_POP,0,0);
            return DefWindowProc(hwnd,umsg,wParam,lParam);
        }

        MSG msg;
        msg.hwnd = hwnd;
        msg.message = umsg;
        msg.wParam = wParam;
        msg.lParam = lParam;
        msg.time = GetMessageTime();
        msg.pt.x = HIWORD(GetMessagePos());
        msg.pt.y = LOWORD(GetMessagePos());

        SendMessage(hwndTT,TTM_RELAYEVENT,0,reinterpret_cast<LPARAM>(&msg));
    }
    return DefWindowProc(hwnd,umsg,wParam,lParam);


    case WM_TIMER:
        // Check Change Notification Handle
        if (hChangeHandle != INVALID_HANDLE_VALUE && WAIT_OBJECT_0 == WaitForSingleObject(hChangeHandle,0)) {
            // Store information about currently selected item
            DLITEM dli;
            dli.mask  = DLI_ALL;
            dli.ntype = DLE_NONE;
            DirList_GetItem(hwndDirList,-1,&dli);

            FindNextChangeNotification(hChangeHandle);
            SendWMCommand(hwnd, IDM_VIEW_UPDATE);

            // must use SendMessage() !!
            if (dli.ntype != DLE_NONE) {
                DirList_SelectItem(hwndDirList,dli.szDisplayName.c_str(),dli.szFileName.c_str());
            }
        }
        break;


    case WM_SIZE:
        MsgSize(hwnd,wParam,lParam);
        break;


    case WM_DPICHANGED: {
            const RECT* rect = reinterpret_cast<RECT*>(lParam);
            SetWindowPos(hwnd, nullptr, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
            RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW);
        }
        return TRUE;


    case WM_SETFOCUS:
        SetFocus(GetDlgItem(hwnd, nIdFocus));
        break;

    case WM_ACTIVATE: {
        switch (LOWORD(wParam)) {
        case WA_INACTIVE: {
            int const opacity = Settings.bTransparentMode ? std::min(Settings2.OpacityLevel, Settings2.FocusLostOpacity) :
                                Settings2.FocusLostOpacity;
            SetWindowTransparentMode(hwnd, (opacity < 100), opacity);
        }
        break;
        case WA_CLICKACTIVE:
        // mouse click activation
        case WA_ACTIVE:
            SetWindowTransparentMode(hwnd, Settings.bTransparentMode, Settings2.OpacityLevel);
            break;
        default:
            break;
        }
    }
    return FALSE;

    case WM_DROPFILES: {
        auto hDrop = reinterpret_cast<HDROP>(wParam);

        if (IsIconic(hwnd)) {
            ShowWindow(hwnd,SW_RESTORE);
        }

        //SetForegroundWindow(hwnd);

        UINT const length = DragQueryFile(hDrop,0,nullptr,0);
        std::wstring dropped(length + 1, L'\0');
        dropped.resize(DragQueryFile(hDrop,0,dropped.data(),length + 1));
        DisplayPath(dropped.c_str(),IDS_ERR_DROP1);

        if (DragQueryFile(hDrop,static_cast<UINT>(-1),nullptr,0) > 1) {
            ErrorMessage(1,IDS_ERR_DROP2);
        }

        DragFinish(hDrop);
    }
    break;


    case WM_COPYDATA: {
        auto pcds = reinterpret_cast<PCOPYDATASTRUCT>(lParam);

        if (pcds->dwData == DATA_MINIPATH_PATHARG) {
            auto lpsz = static_cast<LPWSTR>(LocalAlloc(LPTR,pcds->cbData));
            if (lpsz) {
                CopyMemory(lpsz, pcds->lpData, pcds->cbData);

                DisplayPath(lpsz, IDS_ERR_CMDLINE);

                LocalFree(lpsz);
            }
        }
    }
    return TRUE;


    case WM_CONTEXTMENU: {
        int   imenu = 0;
        DWORD dwpts;
        int   const nID = GetDlgCtrlID(reinterpret_cast<HWND>(wParam));

        if (nID != IDC_DIRLIST && nID != IDC_DRIVEBOX &&
                nID != IDC_TOOLBAR && nID != IDC_STATUSBAR &&
                nID != IDC_REBAR) {
            return DefWindowProc(hwnd,umsg,wParam,lParam);
        }

        HMENU hmenu = LoadMenu(g_hLngResContainer,MAKEINTRESOURCE(IDR_MAINWND));
        _SetTargetAppMenuEntry(hmenu);

        switch(nID) {
        case IDC_DIRLIST:
            if (ListView_GetSelectedCount(hwndDirList)) {
                imenu = 0;
            } else {
                imenu = 1;
            }
            break;

        case IDC_DRIVEBOX:
            imenu = 2;
            break;

        case IDC_TOOLBAR:
        case IDC_STATUSBAR:
        case IDC_REBAR:
            imenu = 3;
            break;
        }

        dwpts = GetMessagePos();

        TrackPopupMenuEx(GetSubMenu(hmenu,imenu),
                         TPM_LEFTBUTTON | TPM_RIGHTBUTTON,
                         static_cast<int>(static_cast<short>(LOWORD(dwpts)))+1,static_cast<int>(static_cast<short>(HIWORD(dwpts)))+1,hwnd,nullptr);

        DestroyMenu(hmenu);
    }
    break;


    case WM_INITMENU:
        MsgInitMenu(hwnd,wParam,lParam);
        break;


    case WM_NOTIFY:
        return MsgNotify(hwnd,wParam,lParam);


    case WM_COMMAND:
        return MsgCommand(hwnd,wParam,lParam);


    case WM_PARENTNOTIFY:
        switch (LOWORD(wParam)) {
        case WM_XBUTTONDOWN:
            switch (HIWORD(wParam)) {
            case XBUTTON1:
                return SendWMCommand(hwnd, IDT_HISTORY_BACK);
            case XBUTTON2:
                return SendWMCommand(hwnd, IDT_HISTORY_FORWARD);
            default:
                break;
            }
            break;
        }
        break;


    case WM_SYSCOMMAND:
        switch (wParam) {
        case SC_MINIMIZE:
        case SC_MINIMIZE | 0x02:
            ShowOwnedPopups(hwnd,FALSE);
            if (!Settings.bMinimizeToTray) {
                return DefWindowProc(hwnd,umsg,wParam,lParam);
            } else {
                MinimizeWndToTray(hwnd);
                ShowNotifyIcon(hwnd,true);
            }
            break;

        case SC_RESTORE: {
            LRESULT const lrv = DefWindowProc(hwnd,umsg,wParam,lParam);
            ShowOwnedPopups(hwnd,TRUE);
            return(lrv);
        }

        case SC_ALWAYSONTOP:
            if (Settings.bAlwaysOnTop) {
                Settings.bAlwaysOnTop = false;
                SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
            } else {
                Settings.bAlwaysOnTop = true;
                SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
            }
            break;

        case SC_ABOUT:
            ThemedDialogBox(g_hLngResContainer,MAKEINTRESOURCE(IDD_ABOUT),hwnd,AboutDlgProc);
            break;

        default:
            return DefWindowProc(hwnd,umsg,wParam,lParam);
        }
        break;

#if 0
    // will only be send by ConboBox, _not_ by ComboBox_Ex_
    case WM_MEASUREITEM: {
        if (wParam == IDC_DRIVEBOX) {
            LPMEASUREITEMSTRUCT const lpmis = static_cast<LPMEASUREITEMSTRUCT>(lParam);
            HIMAGELIST const himl = static_cast<HIMAGELIST>(SendMessage(hwndDriveBox, CBEM_GETIMAGELIST, 0, 0));
            int cx, cy;
            if (ImageList_GetIconSize(himl, &cx, &cy)) {
                if (lpmis->itemHeight < static_cast<UINT>(cx + 8)) {
                    lpmis->itemHeight = static_cast<UINT>(cx + 8);
                }
            }
        }
    }
    return TRUE;
#endif

    case WM_TRAYMESSAGE:
        switch(lParam) {
        case WM_RBUTTONUP: {

            HMENU hMenu = LoadMenu(g_hLngResContainer,MAKEINTRESOURCE(IDR_MAINWND));
            HMENU hMenuPopup = GetSubMenu(hMenu,4);

            POINT pt;
            int iCmd;

            SetForegroundWindow(hwnd);

            GetCursorPos(&pt);
            SetMenuDefaultItem(hMenuPopup,IDM_TRAY_RESTORE,FALSE);
            iCmd = TrackPopupMenu(hMenuPopup,
                                  TPM_NONOTIFY|TPM_RETURNCMD|TPM_LEFTBUTTON|TPM_RIGHTBUTTON,
                                  pt.x,pt.y,0,hwnd,nullptr);

            PostMessage(hwnd,WM_NULL,0,0);

            DestroyMenu(hMenu);

            if (iCmd == IDM_TRAY_RESTORE) {
                ShowNotifyIcon(hwnd,false);
                RestoreWndFromTray(hwnd);
                ShowOwnedPopups(hwnd,TRUE);
            }

            else if (iCmd == IDM_TRAY_EXIT) {
                ShowNotifyIcon(hwnd,false);
                PostMessage(hwnd,WM_CLOSE,0,0);
            }
        }
        return TRUE;

        case WM_LBUTTONUP:
            ShowNotifyIcon(hwnd,false);
            RestoreWndFromTray(hwnd);
            ShowOwnedPopups(hwnd,TRUE);
            return TRUE;
        }
        break;


    default:
        if (umsg == msgTaskbarCreated) {
            if (!IsWindowVisible(hwnd)) {
                ShowNotifyIcon(hwnd,true);
            }
            return(0);
        }
        return DefWindowProc(hwnd,umsg,wParam,lParam);

    }

    return FALSE;
}


//=============================================================================
//
//  MsgCreate() - Handles WM_CREATE
//
//
LRESULT MsgCreate(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

    HWND hwndTT;
    TOOLINFO ti;

    LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, const_cast<LPWSTR>(L""), -1, 0, 0, 0 };

    HMENU hmenu;
    WCHAR  tch[64];
    MENUITEMINFO mii;

    HINSTANCE hInstance = (reinterpret_cast<LPCREATESTRUCT>(lParam))->hInstance;

    // Create Toolbar and Statusbar
    CreateBars(hwnd, hInstance);

    // --------------------------------------------------------------------------

    hwndDirList = CreateWindowEx(
                      WS_EX_CLIENTEDGE,
                      WC_LISTVIEW,
                      nullptr,
                      WS_DIRLIST,
                      0,0,0,0,
                      hwnd,
                      reinterpret_cast<HMENU>(IDC_DIRLIST),
                      hInstance,
                      nullptr);

    if (PrivateIsAppThemed()) {
        SetWindowLongPtr(hwndDirList,GWL_EXSTYLE,GetWindowLongPtr(hwndDirList,GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
        SetWindowPos(hwndDirList,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);
    }

    // Window Initialization
    InitWindowCommon(hwndDirList, true);

#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwndDirList, CheckDarkModeEnabled());
    }
#endif

    // DirList
    InitListView(hwndDirList);
    DirList_Init(hwndDirList, nullptr);
    ListView_SetExtendedListViewStyle(hwndDirList, LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    ListView_InsertColumn(hwndDirList, 0, &lvc);
    if (Settings.bTrackSelect)
        ListView_SetExtendedListViewStyleEx(hwndDirList,
                                            LVS_EX_TRACKSELECT | LVS_EX_ONECLICKACTIVATE,
                                            LVS_EX_TRACKSELECT | LVS_EX_ONECLICKACTIVATE);
    if (Settings.bFullRowSelect) {
        ListView_SetExtendedListViewStyleEx(hwndDirList,
                                            LVS_EX_FULLROWSELECT,
                                            LVS_EX_FULLROWSELECT);
        SetExplorerTheme(hwndDirList);
    }
    ListView_SetHoverTime(hwndDirList, 10);

    // --------------------------------------------------------------------------

    DWORD dwDriveBoxStyle = WS_DRIVEBOX;

    if (Settings.bShowDriveBox) {
        dwDriveBoxStyle |= WS_VISIBLE;
    }

    hwndDriveBox = CreateWindowExW(
                       0,
                       //~WC_COMBOBOX,
                       WC_COMBOBOXEX, // COMBOBOX as child
                       nullptr,
                       dwDriveBoxStyle,
                       0,0,0,GetSystemMetricsForDpi(SM_CYFULLSCREEN,GetDpiForWindow(hwnd)),
                       hwnd,
                       reinterpret_cast<HMENU>(IDC_DRIVEBOX),
                       hInstance,
                       nullptr);

    // Window Initialization
    InitWindowCommon(hwndDriveBox, true);

#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwndDriveBox, CheckDarkModeEnabled());
    }
#endif

    // DriveBox
    DriveBox_Init(hwndDriveBox);

    // --------------------------------------------------------------------------

    // Drag & Drop
    DragAcceptFiles(hwnd,TRUE);

    // --------------------------------------------------------------------------

    // History
    History_Init(&g_mHistory);
    History_UpdateToolbar(&g_mHistory,hwndToolbar,
                          IDT_HISTORY_BACK,IDT_HISTORY_FORWARD);

    // ToolTip with Current Directory
    ZeroMemory(&ti,sizeof(TOOLINFO));
    ti.cbSize = sizeof(TOOLINFO);
    ti.uFlags = TTF_IDISHWND;
    ti.hwnd = hwnd;
    ti.uId = reinterpret_cast<UINT_PTR>(hwnd);
    ti.lpszText = LPSTR_TEXTCALLBACK;

    hwndTT = reinterpret_cast<HWND>(SendMessage(hwndToolbar,TB_GETTOOLTIPS,0,0));
    SendMessage(hwndTT,TTM_ADDTOOL,0,reinterpret_cast<LPARAM>(&ti));

    // --------------------------------------------------------------------------

    // System Menu
    hmenu = GetSystemMenu(hwnd,FALSE);

    // Remove unwanted items
    DeleteMenu(hmenu,SC_RESTORE, MF_BYCOMMAND);
    DeleteMenu(hmenu,SC_MAXIMIZE,MF_BYCOMMAND);

    // Mofify the L"Minimize" item
    mii.cbSize = sizeof(MENUITEMINFO);
    mii.fMask = MIIM_ID;
    GetMenuItemInfo(hmenu,SC_MINIMIZE,FALSE,&mii);
    mii.wID = SC_MINIMIZE | 0x02;
    SetMenuItemInfo(hmenu,SC_MINIMIZE,FALSE,&mii);

    // Add specific items
    GetLngString(SC_ALWAYSONTOP,tch,COUNTOF(tch));
    InsertMenu(hmenu,SC_MOVE,MF_BYCOMMAND|MF_STRING|MF_ENABLED,SC_ALWAYSONTOP,tch);
    GetLngString(SC_ABOUT,tch,COUNTOF(tch));
    InsertMenu(hmenu,SC_CLOSE,MF_BYCOMMAND|MF_STRING|MF_ENABLED,SC_ABOUT,tch);
    InsertMenu(hmenu,SC_CLOSE,MF_BYCOMMAND|MF_SEPARATOR,0,nullptr);

    UNREFERENCED_PARAMETER(wParam);

    return FALSE;
}


//=============================================================================
//
//  _LoadBitmapFile()
//
static HBITMAP _LoadBitmapFile(LPCWSTR path)
{
    std::wstring file(path);
    (void)Path_AbsoluteFromAppText(file, false); // unchanged on failure

    if (!PathIsExistingFile(file.c_str())) {
        return nullptr;
    }
    auto const hbmp = static_cast<HBITMAP>(LoadImage(nullptr, file.c_str(), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION | LR_LOADFROMFILE));
    return hbmp;
}


//=============================================================================
//
//  CreateBars() - Create Toolbar and Statusbar
//
//
void CreateBars(HWND hwnd,HINSTANCE hInstance)
{

    RECT rc;
    BITMAP bmp;
    HBITMAP hbmp, hbmpCopy = nullptr;
    HIMAGELIST himl;
    bool bExternalBitmap = false;

    DWORD const dwToolbarStyle   = WS_TOOLBAR | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_ADJUSTABLE;
    DWORD const dwToolbarStyleEx = TBSTYLE_EX_DOUBLEBUFFER;
    DWORD dwStatusbarStyle = WS_CHILD | WS_CLIPSIBLINGS;
    DWORD dwReBarStyle = WS_REBAR;

    bool const bIsAppThemed = PrivateIsAppThemed();

    int i,n;
    WCHAR tchDesc[256];
    WCHAR tchIndex[256];

    if (Settings.bShowToolbar) {
        dwReBarStyle |= WS_VISIBLE;
    }

    hwndToolbar = CreateWindowEx(dwToolbarStyleEx,TOOLBARCLASSNAME,nullptr,dwToolbarStyle,
                                 0,0,0,0,hwnd,reinterpret_cast<HMENU>(IDC_TOOLBAR),hInstance,nullptr);


    InitWindowCommon(hwndToolbar, true);

#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwndToolbar, CheckDarkModeEnabled());
    }
#endif

    SendMessage(hwndToolbar,TB_BUTTONSTRUCTSIZE,static_cast<WPARAM>(sizeof(TBBUTTON)),0);

    // Add normal Toolbar Bitmap
    hbmp = nullptr;
    if (!Settings.tchToolbarBitmap.empty()) {
        hbmp = _LoadBitmapFile(Settings.tchToolbarBitmap.c_str());
    }
    if (hbmp) {
        bExternalBitmap = true;
    } else {
        hbmp = static_cast<HBITMAP>(LoadImage(hInstance,MAKEINTRESOURCE(IDR_MAINWND),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION));
        hbmpCopy = static_cast<HBITMAP>(CopyImage(hbmp,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION));
    }
    GetObject(hbmp,sizeof(BITMAP),&bmp);
    himl = ImageList_Create(bmp.bmWidth/NUMTOOLBITMAPS,bmp.bmHeight,ILC_COLOR32|ILC_MASK,0,0);
    ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
    DeleteObject(hbmp);
    SendMessage(hwndToolbar,TB_SETIMAGELIST,0,reinterpret_cast<LPARAM>(himl));

    // Optionally add hot Toolbar Bitmap
    hbmp = nullptr;
    if (!Settings.tchToolbarBitmapHot.empty()) {
        hbmp = _LoadBitmapFile(Settings.tchToolbarBitmapHot.c_str());
        if (hbmp) {
            GetObject(hbmp,sizeof(BITMAP),&bmp);
            himl = ImageList_Create(bmp.bmWidth/NUMTOOLBITMAPS,bmp.bmHeight,ILC_COLOR32|ILC_MASK,0,0);
            ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
            DeleteObject(hbmp);
            SendMessage(hwndToolbar,TB_SETHOTIMAGELIST,0,reinterpret_cast<LPARAM>(himl));
        }
    }

    // Optionally add disabled Toolbar Bitmap
    hbmp = nullptr;
    if (!Settings.tchToolbarBitmapDisabled.empty()) {
        hbmp = _LoadBitmapFile(Settings.tchToolbarBitmapDisabled.c_str());
        if (hbmp) {
            GetObject(hbmp,sizeof(BITMAP),&bmp);
            himl = ImageList_Create(bmp.bmWidth/NUMTOOLBITMAPS,bmp.bmHeight,ILC_COLOR32|ILC_MASK,0,0);
            ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
            DeleteObject(hbmp);
            SendMessage(hwndToolbar,TB_SETDISABLEDIMAGELIST,0,reinterpret_cast<LPARAM>(himl));
            bExternalBitmap = true;
        }
    }

    if (!bExternalBitmap) {
        bool fProcessed = false;
        if (flagToolbarLook == 1) {
            fProcessed = BitmapAlphaBlend(hbmpCopy,GetSysColor(COLOR_3DFACE),0x60);
        } else if (flagToolbarLook == 2) {
            fProcessed = BitmapGrayScale(hbmpCopy);
        }
        if (fProcessed) {
            himl = ImageList_Create(bmp.bmWidth/NUMTOOLBITMAPS,bmp.bmHeight,ILC_COLOR32|ILC_MASK,0,0);
            ImageList_AddMasked(himl,hbmpCopy,CLR_DEFAULT);
            SendMessage(hwndToolbar,TB_SETDISABLEDIMAGELIST,0,reinterpret_cast<LPARAM>(himl));
        }
    }
    if (hbmpCopy) {
        DeleteObject(hbmpCopy);
    }

    // Load toolbar labels
    {
        IniCacheResetGuard const iniCache;
        LoadIniFileCache(g_wchIniFile.c_str());
        const WCHAR* const ToolbarLabels_Section = L"Toolbar Labels";

        n = 0;
        for (i = 0; i < COUNTOF(tbbMainWnd); i++) {

            if (tbbMainWnd[i].fsStyle == TBSTYLE_SEP) {
                continue;
            } else {
                n++;
            }

            StringCchPrintf(tchIndex, COUNTOF(tchIndex), L"%02i", n);

            if (IniSectionGetString(ToolbarLabels_Section, tchIndex, L"", tchDesc, COUNTOF(tchDesc)) &&
                    !StrEqualsOrdinalI(tchDesc, L"(none)")) {

                tbbMainWnd[i].iString = SendMessage(hwndToolbar, TB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tchDesc));
                tbbMainWnd[i].fsStyle |= BTNS_AUTOSIZE | BTNS_SHOWTEXT;
            }

            else if ((n == 5 || n == 8) && !StrEqualsOrdinalI(tchDesc, L"(none)")) {

                GetLngString(42000 + n, tchDesc, COUNTOF(tchDesc));
                tbbMainWnd[i].iString = SendMessage(hwndToolbar, TB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tchDesc));
                tbbMainWnd[i].fsStyle |= BTNS_AUTOSIZE | BTNS_SHOWTEXT;
            }

            else {
                tbbMainWnd[i].fsStyle &= ~(BTNS_AUTOSIZE | BTNS_SHOWTEXT);
            }
        }
    }

    SendMessage(hwndToolbar,TB_SETEXTENDEDSTYLE,0,
                SendMessage(hwndToolbar,TB_GETEXTENDEDSTYLE,0,0) | TBSTYLE_EX_MIXEDBUTTONS);

    SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,reinterpret_cast<LPARAM>(tbbMainWnd));
    //SendMessage(hwndToolbar,TB_SAVERESTORE,FALSE,(LPARAM)lptbsp);
    if (Toolbar_SetButtons(hwndToolbar,IDT_HISTORY_BACK, Settings.tchToolbarButtons,tbbMainWnd,COUNTOF(tbbMainWnd)) == 0) {
        SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,reinterpret_cast<LPARAM>(tbbMainWnd));
    }
    SendMessage(hwndToolbar,TB_GETITEMRECT,0,reinterpret_cast<LPARAM>(&rc));
    //SendMessage(hwndToolbar,TB_SETINDENT,2,0);

    if (Settings.bShowStatusbar) {
        dwStatusbarStyle |= WS_VISIBLE;
    }

    //~hwndStatus = CreateStatusWindow(dwStatusbarStyle,NULL,hwnd,IDC_STATUSBAR);
    hwndStatus = CreateWindowEx(
                     WS_EX_COMPOSITED,          // => double-buffering avoids flickering
                     STATUSCLASSNAME,           // name of status bar class
                     nullptr,              // no text when first created
                     dwStatusbarStyle,          // creates a visible child window
                     0, 0, 0, 0,                // ignores size and position
                     hwnd,                      // handle to parent window
                     reinterpret_cast<HMENU>(IDC_STATUSBAR),      // child window identifier
                     hInstance,                 // handle to application instance
                     nullptr);                     // no window creation data

    InitWindowCommon(hwndStatus, true); // (!) themed = true : resize grip

#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwndStatus, CheckDarkModeEnabled());
    }
#endif


    // Create ReBar and add Toolbar
    hwndReBar = CreateWindowEx(WS_EX_TOOLWINDOW,REBARCLASSNAME,nullptr,dwReBarStyle,
                               0,0,0,0,hwnd,reinterpret_cast<HMENU>(IDC_REBAR),hInstance,nullptr);


    // Theme = false (!) ~ you cannot change a toolbar's color when a visual style is active
    InitWindowCommon(hwndReBar, !IsDarkModeSupported());

#ifdef D_NP3_WIN10_DARK_MODE
    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwndReBar, CheckDarkModeEnabled());
    }
#endif

    REBARINFO rbi;
    rbi.cbSize = sizeof(REBARINFO);
    rbi.fMask  = 0;
    rbi.himl   = nullptr;
    SendMessage(hwndReBar,RB_SETBARINFO,0,reinterpret_cast<LPARAM>(&rbi));

    REBARBANDINFO rbBand;
    rbBand.cbSize  = sizeof(REBARBANDINFO);
    rbBand.fMask   = RBBIM_COLORS /*| RBBIM_TEXT | RBBIM_BACKGROUND */ |
                     RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE /*| RBBIM_SIZE*/;
    rbBand.fStyle  = /*RBBS_CHILDEDGE | *//*RBBS_BREAK |*/ RBBS_FIXEDSIZE /*| RBBS_GRIPPERALWAYS*/;
    if (bIsAppThemed) {
        rbBand.fStyle |= RBBS_CHILDEDGE;
    }
    rbBand.hbmBack = nullptr;
    rbBand.lpText     = const_cast<LPWSTR>(L"Toolbar");
    rbBand.clrFore    = GetModeTextColor(UseDarkMode());
    rbBand.clrBack    = GetModeBkColor(UseDarkMode());
    rbBand.hwndChild  = hwndToolbar;
    rbBand.cxMinChild = (rc.right - rc.left) * COUNTOF(tbbMainWnd);
    rbBand.cyMinChild = (rc.bottom - rc.top) + 2 * rc.top;
    rbBand.cx         = 0;
    SendMessage(hwndReBar,RB_INSERTBAND,static_cast<WPARAM>(-1),reinterpret_cast<LPARAM>(&rbBand));

    SetWindowPos(hwndReBar,nullptr,0,0,0,0,SWP_NOZORDER);
    GetWindowRect(hwndReBar,&rc);
    cyReBar = rc.bottom - rc.top;

    cyReBarFrame = bIsAppThemed ? 0 : 2;
    cyDriveBoxFrame = bIsAppThemed ? 0 : 2;
}


//=============================================================================
//
//  MsgDrawItem() - Handles WM_DRAWITEM (needs SBT_OWNERDRAW)
//
//  https://docs.microsoft.com/en-us/windows/win32/controls/status-bars#owner-drawn-status-bars
//
LRESULT MsgDrawItem(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (LOWORD(wParam) == IDC_STATUSBAR) { // Statusbar SB_SETTEXT caused parent's WM_DRAWITEM message
        const auto* const pDIS = reinterpret_cast<const DRAWITEMSTRUCT* const>(lParam);

        int const partId = static_cast<int>(pDIS->itemID);
        if (partId == -1) {
            return FALSE;
        }

        HDC const hdc = pDIS->hDC;
        RECT const rc = pDIS->rcItem;

        //UINT const ctlId = pDIS->CtlID; // child window identifier
        //~int const stateId = (int)pDIS->itemState ~ don't use
        //~PAINTSTRUCT ps;
        //~BeginPaint(hWndItem, &ps); ~ not needed on WM_DRAWITEM

        //~SetModeBkColor(hdc, UseDarkMode());
        SetModeBtnFaceColor(hdc, UseDarkMode());
        SetModeTextColor(hdc, UseDarkMode());

#ifdef D_NP3_WIN10_DARK_MODE

        if (UseDarkMode()) {
            // overpaint part frames
            HWND const hWndItem = pDIS->hwndItem;
            int const bdh = GetSystemMetricsForDpi(SM_CYFRAME,GetDpiForWindow(hwnd));
            HDC const hdcFrm = GetWindowDC(hWndItem);
            RECT rcf = rc;
            for (int i = 1; i < bdh; ++i) {
                FrameRect(hdcFrm, &rcf, g_hbrDarkModeBtnFcBrush);
                rcf.left -= 1;
                rcf.top -= 1;
                rcf.bottom += 1;
                rcf.right += 1;
            }
            FrameRect(hdcFrm, &rcf, GetSysColorBrush(COLOR_3DDKSHADOW));
            ReleaseDC(hWndItem, hdcFrm);
        }

#endif

        auto const text = reinterpret_cast<LPCWSTR>(pDIS->itemData);
        ExtTextOut(hdc, rc.left + 1, rc.top + 1, ETO_OPAQUE | ETO_NUMERICSLOCAL, &rc, text, lstrlen(text), nullptr);

        //~EndPaint(hWndItem, &ps);
        return TRUE;
    }
    //else if (LOWORD(wParam) == IDC_DRIVEBOX) {} // (!) this is not available for ComboBox_Ex_
    return FALSE;
}


//=============================================================================
//
//  MsgThemeChanged() - Handles WM_THEMECHANGED
//
//
void MsgThemeChanged(HWND hwnd,WPARAM wParam,LPARAM lParam)
{
    auto hInstance = reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(GetWindowLongPtr(hwnd,GWLP_HINSTANCE)));

    //BOOL const bIsAppThemed = PrivateIsAppThemed();
    //if (Settings.bFullRowSelect)
    //  SetTheme(hwndDirList,L"Explorer");
    //else
    //  SetTheme(hwndDirList,L"Listview");

    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwnd, CheckDarkModeEnabled());
        RefreshTitleBarThemeColor(hwnd);
    }

    SetWindowLongPtr(hwndDirList, GWL_EXSTYLE, GetWindowLongPtr(hwndDirList, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
    SetWindowPos(hwndDirList, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE);
    SendMessage(hwndDirList, WM_THEMECHANGED, 0, 0);

    // recreate toolbar and statusbar
    WCHAR chStatus[255] = { 0 };
    SendMessage(hwndStatus,SB_GETTEXT,ID_FILEINFO,reinterpret_cast<LPARAM>(chStatus));

    // recreate toolbar and statusbar
    Toolbar_GetButtons(hwndToolbar,IDT_HISTORY_BACK, Settings.tchToolbarButtons,COUNTOF(Settings.tchToolbarButtons));

    DestroyWindow(hwndToolbar);
    DestroyWindow(hwndReBar);
    DestroyWindow(hwndStatus);
    CreateBars(hwnd,hInstance);

    RECT rc;
    GetClientRect(hwnd,&rc);
    SendMessage(hwnd,WM_SIZE,SIZE_RESTORED,MAKELONG(rc.right,rc.bottom));

    StatusSetText(hwndStatus,ID_FILEINFO,chStatus);

    UpdateWindow(hwnd);

    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);
}


//=============================================================================
//
//  MsgSize() - Handles WM_SIZE
//
//
void MsgSize(HWND hwnd,WPARAM wParam,LPARAM lParam)
{
    if (wParam == SIZE_MINIMIZED) {
        return;
    }

    int const x  = 0;
    int y  = 0;
    int const cx = LOWORD(lParam);
    int cy = HIWORD(lParam);

    RECT rc;
    if (Settings.bShowToolbar) {
        /*  SendMessage(hwndToolbar,WM_SIZE,0,0);
            GetWindowRect(hwndToolbar,&rc);
            y = (rc.bottom - rc.top);
            cy -= (rc.bottom - rc.top);*/

        //SendMessage(hwndToolbar,TB_GETITEMRECT,0,(LPARAM)&rc);
        SetWindowPos(hwndReBar,nullptr,0,0,LOWORD(lParam),cyReBar,SWP_NOZORDER);
        // the ReBar automatically sets the correct height
        // calling SetWindowPos() with the height of one toolbar button
        // causes the control not to temporarily use the whole client area
        // and prevents flickering

        GetWindowRect(hwndReBar,&rc);
        y = cyReBar + cyReBarFrame;    // define
        cy -= cyReBar + cyReBarFrame;  // border
    }

    if (Settings.bShowStatusbar) {
        SendMessage(hwndStatus,WM_SIZE,0,0);
        GetWindowRect(hwndStatus,&rc);
        cy -= (rc.bottom - rc.top);
    }

    HDWP hdwp = BeginDeferWindowPos(2);

    DeferWindowPos(hdwp,hwndDriveBox,nullptr,x,y,cx,std::max(cy,100),SWP_NOZORDER | SWP_NOACTIVATE);

    if (Settings.bShowDriveBox) {
        GetWindowRect(hwndDriveBox,&rc);
        y += (rc.bottom - rc.top) + cyDriveBoxFrame;
        cy -= (rc.bottom - rc.top) + cyDriveBoxFrame;
    }

    DeferWindowPos(hdwp,hwndDirList,nullptr,x,y,cx,cy, SWP_NOZORDER | SWP_NOACTIVATE);

    EndDeferWindowPos(hdwp);

    // Rebuild DirList Columns
    ListView_SetColumnWidth(hwndDirList,0,LVSCW_AUTOSIZE_USEHEADER);

    // Statusbar
    //GetClientRect(hwndStatus,&rc);
    int aWidth[1] = { 0 };
    aWidth[0] = -1;
    SendMessage(hwndStatus,SB_SETPARTS,COUNTOF(aWidth),reinterpret_cast<LPARAM>(aWidth));
    InvalidateRect(hwndStatus,nullptr,TRUE);
    StatusSetText(hwndStatus, ID_FILEINFO, L"");

    UNREFERENCED_PARAMETER(hwnd);
}


//=============================================================================
//
//  MsgInitMenu() - Handles WM_INITMENU
//
//
void MsgInitMenu(HWND hwnd,WPARAM wParam,LPARAM lParam)
{

    int i; // Helper
    DLITEM dli;
    auto hmenu = reinterpret_cast<HMENU>(wParam);

    i = (ListView_GetSelectedCount(hwndDirList));
    dli.mask = DLI_TYPE;
    dli.ntype = DLE_NONE;
    DirList_GetItem(hwndDirList,-1,&dli);

    EnableCmd(hmenu,IDM_FILE_LAUNCH,(i && dli.ntype == DLE_FILE));
    EnableCmd(hmenu,IDM_FILE_QUICKVIEW,(i && dli.ntype == DLE_FILE) && bHasQuickview);
    EnableCmd(hmenu,IDM_FILE_OPENWITH,i);
    EnableCmd(hmenu,IDM_FILE_CREATELINK,i);
    EnableCmd(hmenu,IDM_FILE_SAVEAS,(i && dli.ntype == DLE_FILE));
    EnableCmd(hmenu,IDM_FILE_COPYMOVE,i);
    EnableCmd(hmenu,IDM_FILE_DELETE,i);
    EnableCmd(hmenu,IDM_FILE_RENAME,i);

    i = (SendMessage(hwndDriveBox,CB_GETCURSEL,0,0) != CB_ERR);
    EnableCmd(hmenu,IDM_FILE_DRIVEPROP,i);

    CheckCmd(hmenu,IDM_VIEW_FOLDERS,(Settings.dwFillMask & DL_FOLDERS));
    CheckCmd(hmenu,IDM_VIEW_FILES,(Settings.dwFillMask & DL_NONFOLDERS));
    CheckCmd(hmenu,IDM_VIEW_HIDDEN,(Settings.dwFillMask & DL_INCLHIDDEN));

    EnableCmd(hmenu,IDM_VIEW_FILTERALL,(wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter));

    CheckCmd(hmenu,IDM_VIEW_TOOLBAR, Settings.bShowToolbar);
    EnableCmd(hmenu,IDM_VIEW_CUSTOMIZETB, Settings.bShowToolbar);
    CheckCmd(hmenu,IDM_VIEW_STATUSBAR, Settings.bShowStatusbar);
    CheckCmd(hmenu,IDM_VIEW_DRIVEBOX, Settings.bShowDriveBox);

    CheckMenuRadioItem(hmenu,IDM_SORT_NAME,IDM_SORT_DATE,
                       IDM_SORT_NAME + Settings.nSortFlags,MF_BYCOMMAND);

    CheckCmd(hmenu,IDM_SORT_REVERSE, Settings.fSortRev);

    CheckCmd(hmenu,SC_ALWAYSONTOP, Settings.bAlwaysOnTop);

    i = (!g_wchIniFile.empty() || !g_wchIniFile2.empty());
    EnableCmd(hmenu,IDM_VIEW_SAVESETTINGS,i);

    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);
}

#if 0
static LRESULT _HandleDriveBoxNotify(HWND hwnd, WPARAM wParam)
{
    LRESULT res = FALSE;
    switch (wParam) {
    case CBN_SELCHANGE:
        res = true;
        break;
    default:
        break;
    }

    /*
      const DRAWITEMSTRUCT* const pDIS = (const DRAWITEMSTRUCT* const)lParam;

      int const partId = (int)pDIS->itemID;
      if (partId == -1) {
        return FALSE;
      }

      HDC const hdc = pDIS->hDC;
      //RECT const rc = pDIS->rcItem;

      //UINT const ctlId = pDIS->CtlID; // child window identifier
      //~int const stateId = (int)pDIS->itemState ~ don't use

      //~PAINTSTRUCT ps;
      //~BeginPaint(hWndItem, &ps); ~ not needed on WM_DRAWITEM

      //~SetModeBkColor(hdc, UseDarkMode());
      SetModeBtnFaceColor(hdc, UseDarkMode());
      SetModeTextColor(hdc, UseDarkMode());

      //~EndPaint(hWndItem, &ps);
      return TRUE;
    */

    UNREFERENCED_PARAMETER(hwnd);
    return res;
}
#endif

//=============================================================================
//
//  MsgCommand() - Handles WM_COMMAND
//
//
LRESULT MsgCommand(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    //if ((HWND)lParam == hwndDriveBox) {
    //  // CBN_xxxx  notification from the child ComboBox within the ComboBoxEx control.
    //  return _HandleDriveBoxNotify(hwnd, wParam);
    //}

    switch(LOWORD(wParam)) {
    case IDC_DRIVEBOX:
        switch(HIWORD(wParam)) {
        case CBN_SETFOCUS:
            nIdFocus = IDC_DRIVEBOX;
            break;

        case CBN_CLOSEUP: {
            std::wstring drive;

            if (DriveBox_GetSelDrive(hwndDriveBox,drive,true)
                    && !PathIsSameRoot(Settings.szCurDir.c_str(),drive.c_str())) {
                if (!ChangeDirectory(hwnd,drive.c_str(),true)) {
                    ErrorMessage(2,IDS_ERR_CD);
                    DriveBox_SelectDrive(hwndDriveBox, Settings.szCurDir.c_str());
                }
            }
            SetFocus(hwndDirList);
        }
        break;
        }
        break;


    case IDM_FILE_OPEN: {
        DLITEM dli = { DLI_ALL, L"", L"", DLE_NONE };

        DirList_GetItem(hwndDirList,-1,&dli);

        switch(dli.ntype) {

        case DLE_DIR:
            if (!ChangeDirectory(hwnd,dli.szFileName.c_str(),true)) {
                ErrorMessage(2,IDS_ERR_CD);
            }
            break;

        case DLE_FILE:
            BeginWaitCursor();

            if (!PathIsLnkFile(dli.szFileName.c_str())) {
                LaunchTarget(dli.szFileName.c_str(),false);
            }

            else { // PathIsLinkFile()
                DWORD dwAttr;
                std::wstring target;

                if (PathGetLnkPath(dli.szFileName.c_str(),target)) {
                    dwAttr = GetFileAttributes(target.c_str());
                    if ((dwAttr == static_cast<DWORD>(-1)) || (dwAttr & FILE_ATTRIBUTE_DIRECTORY)) {
                        DisplayLnkFile(dli.szFileName.c_str());
                    } else
                        // Made sure link points to a file
                    {
                        LaunchTarget(target.c_str(),false);
                    }
                } else {
                    DisplayLnkFile(dli.szFileName.c_str());
                }
            }

            EndWaitCursor();
            break;

        }
    }
    break;


    case IDM_FILE_OPENNEW: {
        DLITEM dli;
        dli.mask = DLI_ALL;

        DirList_GetItem(hwndDirList,-1,&dli);

        if (dli.ntype == DLE_FILE) {
            BeginWaitCursor();

            if (!PathIsLnkFile(dli.szFileName.c_str())) {
                LaunchTarget(dli.szFileName.c_str(),true);
            }

            else { // PathIsLinkFile()
                DWORD dwAttr;
                std::wstring target;

                if (PathGetLnkPath(dli.szFileName.c_str(),target)) {
                    dwAttr = GetFileAttributes(target.c_str());
                    if ((dwAttr == static_cast<DWORD>(-1)) || (dwAttr & FILE_ATTRIBUTE_DIRECTORY)) {
                        DisplayLnkFile(dli.szFileName.c_str());
                    } else
                        // Made sure link points to a file
                    {
                        LaunchTarget(target.c_str(),true);
                    }
                } else {
                    DisplayLnkFile(dli.szFileName.c_str());
                }
            }

            EndWaitCursor();
        }

        else {
            MessageBeep(0);
        }
    }
    break;


    case IDM_FILE_RUN:
        RunDlg(hwnd);
        break;


    case IDM_FILE_LAUNCH: {
        DLITEM dli;

        if (!DirList_IsFileSelected(hwndDirList)) {
            MessageBeep(0);
            return(0);
        }

        dli.mask = DLI_FILENAME;
        if (DirList_GetItem(hwndDirList,-1,&dli) == -1) {
            break;
        }

        SHELLEXECUTEINFO sei = { 0 };
        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = 0;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = dli.szFileName.c_str();
        sei.lpParameters = nullptr;
        sei.lpDirectory = Settings.szCurDir.c_str();
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);
    }
    break;


    case IDM_FILE_QUICKVIEW: {
        DLITEM dli;

        if (!DirList_IsFileSelected(hwndDirList)) {
            MessageBeep(0);
            return(0);
        }

        dli.mask = DLI_FILENAME;
        if (DirList_GetItem(hwndDirList,-1,&dli) == -1) {
            break;
        }

        // a volume without 8.3 names keeps the blanks, so quote instead of shortening
        std::wstring target;
        if (!(PathIsLnkFile(dli.szFileName.c_str()) && PathGetLnkPath(dli.szFileName.c_str(),target))) {
            target = dli.szFileName;
        }
        std::wstring params;
        if (!Settings.szQuickviewParams.empty()) {
            params = Settings.szQuickviewParams + L' ';
        }
        Path_AppendQuotedSpaces(params, target, false);

        SHELLEXECUTEINFO sei = { 0 };
        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = 0;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = Settings.szQuickview.c_str();
        sei.lpParameters = params.c_str();
        sei.lpDirectory = Settings.szCurDir.c_str();
        sei.nShow = SW_SHOWNORMAL;

        ShellExecuteEx(&sei);
    }
    break;


    case IDM_FILE_OPENWITH: {
        DLITEM dli;

        if (!ListView_GetSelectedCount(hwndDirList)) {
            MessageBeep(0);
            return(0);
        }

        dli.mask = DLI_FILENAME;
        if (DirList_GetItem(hwndDirList,-1,&dli) == -1) {
            break;
        }

        OpenWithDlg(hwnd,&dli);
    }
    break;


    case IDM_FILE_GOTO:
        GotoDlg(hwnd);
        break;


    case IDM_FILE_NEW: {
        HANDLE       hFile;
        std::wstring newFile;
        WCHAR szFilter[128];
        WCHAR szTitle[32];

        GetLngString(IDS_FILTER_ALL,szFilter,COUNTOF(szFilter));
        PrepareFilterStr(szFilter);
        GetLngString(IDS_NEWFILE,szTitle,COUNTOF(szTitle));

        if (!_MiniPathSaveFileDlg(hwnd, newFile,
                szFilter, Settings.szCurDir.c_str(), szTitle)) {
            break;
        }

        hFile = CreateFile(newFile.c_str(),
                           GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr,
                           CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL,
                           nullptr);

        if (hFile != INVALID_HANDLE_VALUE) {
            SHFILEINFO shfi = {};

            CloseHandle(hFile);

            _SetCurrentDirectoryOf(newFile.c_str());

            // Select new file
            SendWMCommand(hwnd, IDM_VIEW_UPDATE);
            SHGetFileInfo(newFile.c_str(),0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
            if (!DirList_SelectItem(hwndDirList,shfi.szDisplayName,newFile.c_str())) {
                ListView_EnsureVisible(hwndDirList,0,FALSE);
            }
        }

        else {
            ErrorMessage(2,IDS_ERR_NEW);
        }
    }
    break;


    case IDM_FILE_NEWDIR: {

        std::wstring newDir;

        if (NewDirDlg(hwnd,newDir)) {
            if (!CreateDirectory(newDir.c_str(),nullptr)) {
                ErrorMessage(2,IDS_ERR_NEWDIR);
            }
        }

    }
    break;


    case IDM_FILE_CREATELINK: {
        DLITEM dli;
        std::wstring linkDestination;

        dli.mask = DLI_FILENAME;
        if (DirList_GetItem(hwndDirList,-1,&dli) == -1) {
            break;
        }

        if (GetDirectory(hwnd,IDS_CREATELINK,linkDestination,nullptr,false)) {
            if (!PathCreateLnk(linkDestination.c_str(),dli.szFileName.c_str())) {
                ErrorMessage(2,IDS_ERR_CREATELINK);
            }
        }
    }
    break;


    case IDM_FILE_SAVEAS: {
        DLITEM dli;
        std::wstring newFile;
        WCHAR tch[MAX_PATH];
        WCHAR szFilter[128];
        bool bSuccess = false;

        if (!DirList_IsFileSelected(hwndDirList)) {
            MessageBeep(0);
            return(0);
        }

        dli.mask = DLI_ALL;
        if (DirList_GetItem(hwndDirList,-1,&dli) == -1) {
            break;
        }

        newFile = dli.szFileName;
        GetLngString(IDS_FILTER_ALL,szFilter,COUNTOF(szFilter));
        PrepareFilterStr(szFilter);

        if (!_MiniPathSaveFileDlg(hwnd, newFile,
                szFilter, nullptr, nullptr)) {
            break;
        }

        BeginWaitCursor();

        FormatLngStringW(tch,COUNTOF(tch),IDS_SAVEFILE,dli.szDisplayName.c_str());
        StatusSetText(hwndStatus,ID_MENUHELP,tch);
        StatusSetSimple(hwndStatus,true);
        InvalidateRect(hwndStatus,nullptr,TRUE);
        UpdateWindow(hwndStatus);

        bSuccess = CopyFile(dli.szFileName.c_str(),newFile.c_str(),FALSE);

        if (!bSuccess) {
            ErrorMessage(2,IDS_ERR_SAVEAS1,dli.szDisplayName.c_str());
        }

        if (bSuccess && Settings.bClearReadOnly) {
            DWORD dwFileAttributes = GetFileAttributes(newFile.c_str());
            if (dwFileAttributes & FILE_ATTRIBUTE_READONLY) {
                dwFileAttributes &= ~FILE_ATTRIBUTE_READONLY;
                if (!SetFileAttributes(newFile.c_str(),dwFileAttributes)) {
                    ErrorMessage(2,IDS_ERR_SAVEAS2);
                }
            }
        }
        StatusSetSimple(hwndStatus,false);

        EndWaitCursor();
    }
    break;


    case IDM_FILE_COPYMOVE:
        if (ListView_GetSelectedCount(hwndDirList)) {
            CopyMoveDlg(hwnd,&wFuncCopyMove);
        } else {
            MessageBeep(0);
        }
        break;


    case IDM_FILE_DELETE:
    case IDM_FILE_DELETE2:
    case IDM_FILE_DELETE3: {
        DLITEM dli;
        int    iItem;
        SHFILEOPSTRUCT shfos;

        dli.mask = DLI_ALL;
        if ((iItem =DirList_GetItem(hwndDirList,-1,&dli)) == -1) {
            break;
        }

        std::wstring const sourceList = FileOpList(dli.szFileName);
        ZeroMemory(&shfos,sizeof(SHFILEOPSTRUCT));

        shfos.hwnd = hwnd;
        shfos.wFunc = FO_DELETE;
        shfos.pFrom = sourceList.c_str();
        shfos.pTo = nullptr;
        if (Settings.fUseRecycleBin && (LOWORD(wParam) != IDM_FILE_DELETE2)) {
            shfos.fFlags = FOF_ALLOWUNDO;
        }
        if (Settings.fNoConfirmDelete || LOWORD(wParam) == IDM_FILE_DELETE3) {
            shfos.fFlags |= FOF_NOCONFIRMATION;
        }

        SHFileOperation(&shfos);

        // Check if there are any changes in the directory, then update!
        if (hChangeHandle != INVALID_HANDLE_VALUE && WAIT_OBJECT_0 == WaitForSingleObject(hChangeHandle,0)) {
            SendWMCommand(hwnd, IDM_VIEW_UPDATE);
            if (iItem > 0) {
                iItem--;
            }
            iItem = std::min(iItem,ListView_GetItemCount(hwndDirList) - 1);
            ListView_SetItemState(hwndDirList,iItem,LVIS_FOCUSED,LVIS_FOCUSED);
            ListView_EnsureVisible(hwndDirList,iItem,FALSE);

            FindNextChangeNotification(hChangeHandle);
        }
    }
    break;


    case IDM_FILE_RENAME:
        if (ListView_GetSelectedCount(hwndDirList)) {
            RenameFileDlg(hwnd);
        } else {
            MessageBeep(0);
        }
        break;


    case IDM_FILE_PROPERTIES:
        if (!ListView_GetSelectedCount(hwndDirList)) {
            MessageBeep(0);
        } else {
            DirList_PropertyDlg(hwndDirList,-1);
        }
        break;


    case IDM_FILE_CHANGEDIR: {
        std::wstring folder;
        if (GetDirectory(hwnd,IDS_GETDIRECTORY,folder,nullptr,false)) {

            if (!ChangeDirectory(hwnd,folder.c_str(),true)) {
                ErrorMessage(2,IDS_ERR_CD);
            }

        }
    }
    break;


    case IDM_FILE_DRIVEPROP:
        DriveBox_PropertyDlg(hwndDriveBox);
        break;


    case IDM_VIEW_NEWWINDOW: {
        std::wstring moduleName;
        std::wstring parameters;

        MONITORINFO mi;
        HMONITOR hMonitor;
        WINDOWPLACEMENT wndpl;
        int x,y,cx,cy;
        WCHAR tch[64];

        if (!Path_GetModuleFilePathText(moduleName)) {
            break;
        }

        Path_AppendQuotedSpaces(parameters, Settings.szCurDir, false);

        parameters += L" -f";
        if (!g_wchIniFile.empty()) {
            parameters += L" \"";
            parameters += g_wchIniFile;
            parameters += L'"';
        } else {
            parameters += L'0';
        }

        parameters += L" -n";

        wndpl.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd,&wndpl);

        hMonitor = MonitorFromRect(&wndpl.rcNormalPosition,MONITOR_DEFAULTTONEAREST);
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(hMonitor,&mi);

        // offset new window position +10/+10
        x = wndpl.rcNormalPosition.left + 10;
        y = wndpl.rcNormalPosition.top  + 10;
        cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
        cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;

        // check if window fits monitor
        if ((x + cx) > mi.rcWork.right || (y + cy) > mi.rcWork.bottom) {
            x = mi.rcMonitor.left;
            y = mi.rcMonitor.top;
        }

        StringCchPrintf(tch, COUNTOF(tch), L" -p %i,%i,%i,%i", x, y, cx, cy);
        parameters += tch;

        ShellExecute(hwnd,nullptr,moduleName.c_str(),parameters.c_str(),nullptr,SW_SHOWNORMAL);
    }
    break;


    case IDM_VIEW_FOLDERS:
        if (Settings.dwFillMask & DL_FOLDERS) {
            Settings.dwFillMask &= (~DL_FOLDERS);
        } else {
            Settings.dwFillMask |= DL_FOLDERS;
        }
        SendWMCommand(hwnd, IDM_VIEW_UPDATE);
        ListView_EnsureVisible(hwndDirList,0,FALSE); // not done by update
        break;


    case IDM_VIEW_FILES:
        if (Settings.dwFillMask & DL_NONFOLDERS) {
            Settings.dwFillMask &= (~DL_NONFOLDERS);
        } else {
            Settings.dwFillMask |= DL_NONFOLDERS;
        }
        SendWMCommand(hwnd, IDM_VIEW_UPDATE);
        ListView_EnsureVisible(hwndDirList,0,FALSE); // not done by update
        break;


    case IDM_VIEW_HIDDEN:
        if (Settings.dwFillMask & DL_INCLHIDDEN) {
            Settings.dwFillMask &= (~DL_INCLHIDDEN);
        } else {
            Settings.dwFillMask |= DL_INCLHIDDEN;
        }
        SendWMCommand(hwnd, IDM_VIEW_UPDATE);
        ListView_EnsureVisible(hwndDirList,0,FALSE); // not done by update
        break;


    case IDM_VIEW_FILTER:
        if (GetFilterDlg(hwnd)) {
            // Store information about currently selected item
            DLITEM dli;
            dli.mask  = DLI_ALL;
            dli.ntype = DLE_NONE;
            DirList_GetItem(hwndDirList,-1,&dli);

            SendWMCommand(hwnd, IDM_VIEW_UPDATE);

            if (dli.ntype != DLE_NONE) {
                if (!DirList_SelectItem(hwndDirList,dli.szDisplayName.c_str(),dli.szFileName.c_str())) {
                    ListView_EnsureVisible(hwndDirList,0,FALSE);
                }
            }
        }
        Toolbar_SetButtonImage(hwndToolbar,IDT_VIEW_FILTER,
                               (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) ? TBFILTERBMP : TBFILTERBMP+1);
        break;


    case IDM_VIEW_FILTERALL:
        if (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) {
            DLITEM dli;

            StringCchCopy(Settings.tchFilter, COUNTOF(Settings.tchFilter), L"*.*");
            Settings.bNegFilter = false;

            // Store information about currently selected item
            dli.mask  = DLI_ALL;
            dli.ntype = DLE_NONE;
            DirList_GetItem(hwndDirList,-1,&dli);

            SendWMCommand(hwnd, IDM_VIEW_UPDATE);

            if (dli.ntype != DLE_NONE) {
                if (!DirList_SelectItem(hwndDirList,dli.szDisplayName.c_str(),dli.szFileName.c_str())) {
                    ListView_EnsureVisible(hwndDirList,0,FALSE);
                }
            }
        }
        Toolbar_SetButtonImage(hwndToolbar,IDT_VIEW_FILTER,TBFILTERBMP+1);
        break;


    case IDM_VIEW_UPDATE:
        ChangeDirectory(hwnd,nullptr,true);
        break;


    case IDM_VIEW_FAVORITES:
        // Goto Favorites Directory
        DisplayPath(Settings.tchFavoritesDir.c_str(),IDS_ERR_FAVORITES);
        break;


    case IDM_VIEW_EDITFAVORITES: {
        SHELLEXECUTEINFO sei = { 0 };
        sei.cbSize = sizeof(SHELLEXECUTEINFO);
        sei.fMask = 0;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = Settings.tchFavoritesDir.c_str();
        sei.lpParameters = nullptr;
        sei.lpDirectory = nullptr;
        sei.nShow = SW_SHOWNORMAL;

        // Run favorites directory
        ShellExecuteEx(&sei);
    }
    break;


    case IDM_VIEW_TOOLBAR:
        Settings.bShowToolbar = !Settings.bShowToolbar;
        ShowWindow(hwndReBar, Settings.bShowToolbar ? SW_SHOW : SW_HIDE);
        SendWMSize(hwnd);
        break;


    case IDM_VIEW_CUSTOMIZETB:
        SendMessage(hwndToolbar,TB_CUSTOMIZE,0,0);
        break;


    case IDM_VIEW_STATUSBAR:
        if (Settings.bShowStatusbar) {
            ShowWindow(hwndStatus,SW_HIDE);
            Settings.bShowStatusbar = false;
        } else {
            ShowWindow(hwndStatus,SW_SHOW);
            Settings.bShowStatusbar = true;
        }
        SendWMSize(hwnd);
        break;


    case IDM_VIEW_DRIVEBOX:
        if (Settings.bShowDriveBox) {
            ShowWindow(hwndDriveBox,SW_HIDE);
            Settings.bShowDriveBox = false;
            if (GetDlgCtrlID(GetFocus()) == IDC_DRIVEBOX) {
                SetFocus(hwndDirList);
            }
        } else {
            ShowWindow(hwndDriveBox,SW_SHOW);
            Settings.bShowDriveBox = true;
        }
        SendWMSize(hwnd);
        break;


    case IDM_VIEW_SAVESETTINGS: {
        bool bCreateFailure = false;

        if (g_wchIniFile.empty()) {
            if (!g_wchIniFile2.empty()) {
                g_wchIniFile = g_wchIniFile2;
                if (CreateIniFile()) {
                    g_wchIniFile2.clear();
                } else {
                    g_wchIniFile.clear(); // reset
                    bCreateFailure = true;
                }
            } else {
                break;
            }
        }

        if (!bCreateFailure) {
            if (IniFileSetString(g_wchIniFile.c_str(), L"Settings", L"WriteTest", L"ok")) {
                // prepare save
                Toolbar_GetButtons(hwndToolbar, IDT_HISTORY_BACK, Settings.tchToolbarButtons, COUNTOF(Settings.tchToolbarButtons));

                BeginWaitCursor();
                SaveSettings(true);
                EndWaitCursor();
                ErrorMessage(0,IDS_SAVESETTINGS);
            } else {
                ErrorMessage(2, IDS_ERR_INIWRITE);
            }
        } else {
            ErrorMessage(2, IDS_ERR_INICREATE);
        }
    }
    break;


    case IDM_VIEW_FINDTARGET:
        ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_FINDTARGET),hwnd,FindTargetDlgProc,0);
        break;


    case IDM_VIEW_OPTIONS:
        OptionsPropSheet(hwnd, g_hLngResContainer);
        bHasQuickview = PathIsExistingFile(Settings.szQuickview.c_str());
        break;


    case IDM_SORT_NAME:
        Settings.nSortFlags = DS_NAME;
        DirList_Sort(hwndDirList, Settings.nSortFlags, Settings.fSortRev);
        break;


    case IDM_SORT_SIZE:
        Settings.nSortFlags = DS_SIZE;
        DirList_Sort(hwndDirList, Settings.nSortFlags, Settings.fSortRev);
        break;


    case IDM_SORT_TYPE:
        Settings.nSortFlags = DS_TYPE;
        DirList_Sort(hwndDirList, Settings.nSortFlags, Settings.fSortRev);
        break;


    case IDM_SORT_DATE:
        Settings.nSortFlags = DS_LASTMOD;
        DirList_Sort(hwndDirList, Settings.nSortFlags, Settings.fSortRev);
        break;


    case IDM_SORT_REVERSE:
        Settings.fSortRev = !Settings.fSortRev;
        DirList_Sort(hwndDirList, Settings.nSortFlags, Settings.fSortRev);
        break;


    case IDM_POP_COPYNAME: {
        DLITEM  dli;
        HGLOBAL hData;
        LPWSTR   pData;

        dli.mask = DLI_FILENAME;
        DirList_GetItem(hwndDirList,-1,&dli);

        size_t const cchData = lstrlen(dli.szFileName.c_str()) + 1;
        hData = GlobalAlloc(GMEM_MOVEABLE|GMEM_DDESHARE, sizeof(WCHAR) * cchData);
        if (!hData) {
            break;
        }
        pData = static_cast<LPWSTR>(GlobalLock(hData));
        if (!pData) {
            GlobalFree(hData);
            break;
        }
        StringCchCopy(pData, cchData, dli.szFileName.c_str());
        GlobalUnlock(hData);

        // The clipboard owns the data only after SetClipboardData succeeds.
        bool owned = false;
        if (OpenClipboard(hwnd)) {
            EmptyClipboard();
            owned = (SetClipboardData(CF_UNICODETEXT,hData) != nullptr);
            CloseClipboard();
        }
        if (!owned) {
            GlobalFree(hData);
        }
    }
    break;


    case ACC_ESCAPE:
        if (SendMessage(hwndDriveBox,CB_GETDROPPEDSTATE,0,0)) {
            SendMessage(hwndDriveBox,CB_SHOWDROPDOWN,0,0);
        } else if (Settings.iEscFunction == 1) {
            SendMessage(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
        } else if (Settings.iEscFunction == 2) {
            PostMessage(hwnd,WM_CLOSE,0,0);
        }
        break;


    case ACC_NEXTCTL:
    case ACC_PREVCTL: {
        int nId = GetDlgCtrlID(GetFocus());

        if (LOWORD(wParam) == ACC_NEXTCTL) {
            if (++nId > IDC_DIRLIST) {
                nId = IDC_DRIVEBOX;
            }
        } else {
            if (--nId < IDC_DRIVEBOX) {
                nId = IDC_DIRLIST;
            }
        }
        if (nId == IDC_DRIVEBOX && !Settings.bShowDriveBox) {
            nId = IDC_DIRLIST;
        }

        SetFocus(GetDlgItem(hwnd,nId));

    }
    break;


    case ACC_TOGGLE_FOCUSEDIT:
        if (Settings.bFocusEdit) {
            Settings.bFocusEdit = false;
        } else {
            Settings.bFocusEdit = true;
        }
        break;


    case ACC_SWITCHTRANSPARENCY:
        Settings.bTransparentMode = !Settings.bTransparentMode;
        SetWindowTransparentMode(hwnd, Settings.bTransparentMode, Settings2.OpacityLevel);
        break;


    case ACC_GOTOTARGET: {
        DLITEM dli = { DLI_ALL, L"", L"", DLE_NONE };
        DirList_GetItem(hwndDirList,-1,&dli);

        if (dli.ntype == DLE_FILE) {

            if (PathIsLnkFile(dli.szFileName.c_str())) {

                std::wstring target;

                //SetFocus(hwndDirList);
                if (PathGetLnkPath(dli.szFileName.c_str(),target)) {
                    if (PathFileExists(target.c_str())) {
                        _SetCurrentDirectoryOf(target.c_str());
                        SendWMCommand(hwnd, IDM_VIEW_UPDATE);
                        if (!DirList_SelectItem(hwndDirList,nullptr,target.c_str())) {
                            ListView_EnsureVisible(hwndDirList,0,FALSE);
                        }
                    }
                }
            }
        }
    }
    break;


    case ACC_SELECTTARGET:
        ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_FINDTARGET),hwnd,FindTargetDlgProc,0);
        break;


    case ACC_FIRETARGET:
        LaunchTarget(L"",true);
        break;


    case ACC_SNAPTOTARGET:
        SnapToTarget(hwnd);
        break;


    case ACC_DEFAULTWINPOS:
        SnapToDefaultPos(hwnd);
        break;


    case ACC_SELECTINIFILE:
        if (!g_wchIniFile.empty()) {
            CreateIniFile();
            DisplayPath(g_wchIniFile.c_str(),IDS_ERR_INIOPEN);
        }
        break;


    case IDT_HISTORY_BACK:
        if (History_CanBack(&g_mHistory)) {
            std::wstring directory;
            History_Back(&g_mHistory,directory);
            if (!ChangeDirectory(hwnd,directory.c_str(),false)) {
                ErrorMessage(2,IDS_ERR_CD);
            }
        } else {
            MessageBeep(0);
        }
        History_UpdateToolbar(&g_mHistory,hwndToolbar,
                              IDT_HISTORY_BACK,IDT_HISTORY_FORWARD);
        break;


    case IDT_HISTORY_FORWARD:
        if (History_CanForward(&g_mHistory)) {
            std::wstring directory;
            History_Forward(&g_mHistory,directory);
            if (!ChangeDirectory(hwnd,directory.c_str(),false)) {
                ErrorMessage(2,IDS_ERR_CD);
            }
        } else {
            MessageBeep(0);
        }
        History_UpdateToolbar(&g_mHistory,hwndToolbar,
                              IDT_HISTORY_BACK,IDT_HISTORY_FORWARD);
        break;


    case IDT_UPDIR: {
        if (!PathIsRoot(Settings.szCurDir.c_str())) {
            if (!ChangeDirectory(hwnd,L"..",true)) {
                ErrorMessage(2,IDS_ERR_CD);
            }
        } else {
            MessageBeep(0);
        }
    }
    break;


    case IDT_ROOT: {
        if (!PathIsRoot(Settings.szCurDir.c_str())) {
            if (!ChangeDirectory(hwnd,L"\\",true)) {
                ErrorMessage(2,IDS_ERR_CD);
            }
        } else {
            MessageBeep(0);
        }
    }
    break;


    case IDT_VIEW_FAVORITES:
        SendWMCommand(hwnd, IDM_VIEW_FAVORITES);
        break;


    case IDT_FILE_NEXT: {
        DLITEM dli;
        std::wstring linkDirectory;

        int i,d;
        int const iItem = ListView_GetNextItem(hwndDirList,-1,LVNI_ALL | LVNI_FOCUSED);

        dli.ntype = DLE_NONE;
        dli.mask = DLI_TYPE | DLI_FILENAME;

        d = (ListView_GetSelectedCount(hwndDirList)) ? 1 : 0;

        for (i = iItem + d; DirList_GetItem(hwndDirList,i,&dli) != (-1); i++) {
            if (dli.ntype == DLE_FILE && !PathIsLnkToDirectory(dli.szFileName.c_str(),linkDirectory)) {
                break;
            }
        }

        if (dli.ntype != DLE_FILE) {
            for (i = 0; i <= iItem; i++) {
                DirList_GetItem(hwndDirList,i,&dli);
                if (dli.ntype == DLE_FILE && !PathIsLnkToDirectory(dli.szFileName.c_str(),linkDirectory)) {
                    break;
                }
            }
        }

        if (dli.ntype == DLE_FILE) {
            ListView_SetItemState(hwndDirList,i,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
            ListView_EnsureVisible(hwndDirList,i,FALSE);
            ListView_Update(hwndDirList,i);
            SendWMCommand(hwnd, IDM_FILE_OPEN);
        }

        else {
            MessageBeep(0);
        }
    }
    break;


    case IDT_FILE_PREV: {
        DLITEM dli;
        std::wstring linkDirectory;

        int i,d;
        int const iItem = ListView_GetNextItem(hwndDirList,-1,LVNI_ALL | LVNI_FOCUSED);

        dli.ntype = DLE_NONE;
        dli.mask = DLI_TYPE | DLI_FILENAME;

        d = (ListView_GetSelectedCount(hwndDirList) || iItem == 0) ? 1 : 0;

        for (i = iItem - d; i > (-1); i--) {
            DirList_GetItem(hwndDirList,i,&dli);
            if (dli.ntype == DLE_FILE && !PathIsLnkToDirectory(dli.szFileName.c_str(),linkDirectory)) {
                break;
            }
        }

        if (dli.ntype != DLE_FILE) {
            for (i = ListView_GetItemCount(hwndDirList) - 1; i >= iItem; i--) {
                DirList_GetItem(hwndDirList,i,&dli);
                if (dli.ntype == DLE_FILE && !PathIsLnkToDirectory(dli.szFileName.c_str(),linkDirectory)) {
                    break;
                }
            }
        }

        if (dli.ntype == DLE_FILE) {
            ListView_SetItemState(hwndDirList,i,LVIS_FOCUSED|LVIS_SELECTED,LVIS_FOCUSED|LVIS_SELECTED);
            ListView_EnsureVisible(hwndDirList,i,FALSE);
            ListView_Update(hwndDirList,i);
            SendWMCommand(hwnd, IDM_FILE_OPEN);
        }

        else {
            MessageBeep(0);
        }
    }
    break;


    case IDT_FILE_RUN:
        SendWMCommand(hwnd, IDM_FILE_RUN);
        break;


    case IDT_FILE_QUICKVIEW:
        if (DirList_IsFileSelected(hwndDirList)) {
            SendWMCommand(hwnd, IDM_FILE_QUICKVIEW);
        } else {
            MessageBeep(0);
        }
        break;


    case IDT_FILE_SAVEAS:
        if (DirList_IsFileSelected(hwndDirList)) {
            SendWMCommand(hwnd, IDM_FILE_SAVEAS);
        } else {
            MessageBeep(0);
        }
        break;


    case IDT_FILE_COPYMOVE:
        if (ListView_GetSelectedCount(hwndDirList)) {
            SendWMCommand(hwnd, IDM_FILE_COPYMOVE);
        } else {
            MessageBeep(0);
        }
        break;


    case IDT_FILE_DELETE:
        if (ListView_GetSelectedCount(hwndDirList)) {
            bool const fUseRecycleBin2 = Settings.fUseRecycleBin;
            Settings.fUseRecycleBin = true;
            SendWMCommand(hwnd, IDM_FILE_DELETE);
            Settings.fUseRecycleBin = fUseRecycleBin2;
        } else {
            MessageBeep(0);
        }
        break;


    case IDT_FILE_DELETE2:
        if (ListView_GetSelectedCount(hwndDirList)) {
            SendWMCommand(hwnd, IDM_FILE_DELETE2);
        } else {
            MessageBeep(0);
        }
        break;


    case IDT_VIEW_FILTER:
        SendWMCommand(hwnd, IDM_VIEW_FILTER);
        break;

    }

    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);

    return(0);
}


//=============================================================================
//
//  MsgNotify() - Handles WM_NOTIFY
//
//
LRESULT MsgNotify(HWND hwnd,WPARAM wParam,LPARAM lParam)
{
    auto pnmh = reinterpret_cast<LPNMHDR>(lParam);

    switch(pnmh->idFrom) {
    case IDC_DIRLIST:
        switch(pnmh->code) {

        case NM_SETFOCUS:
            nIdFocus = IDC_DIRLIST;
            break;

        case LVN_GETDISPINFO:
            DirList_GetDispInfo(hwndDirList,lParam,flagNoFadeHidden);
            break;

        case LVN_DELETEITEM:
            DirList_DeleteItem(hwndDirList,lParam);
            break;

        case LVN_BEGINDRAG:
        case LVN_BEGINRDRAG:
            DirList_DoDragDrop(hwndDirList,lParam);
            break;

        case LVN_ITEMCHANGED: {

            WCHAR tch[64],tchnum[64];
            WCHAR tchsize[64],tchdate[64],tchtime[64],tchattr[64];
            HANDLE hFile;
            WIN32_FIND_DATA fd;
            DLITEM dli;
            LONGLONG isize;
            FILETIME   ft;
            SYSTEMTIME st;

            NM_LISTVIEW *pnmlv = reinterpret_cast<NM_LISTVIEW*>(lParam);

            if ((pnmlv->uNewState & LVIS_SELECTED|LVIS_FOCUSED) !=
                    (pnmlv->uOldState & LVIS_SELECTED|LVIS_FOCUSED)) {

                if ((pnmlv->uNewState & LVIS_SELECTED)) {
                    dli.mask  = DLI_FILENAME;
                    dli.ntype = DLE_NONE;
                    DirList_GetItem(hwndDirList,-1,&dli);
                    DirList_GetItemEx(hwndDirList,-1,&fd);

                    if (fd.nFileSizeLow >= MAXDWORD) {
                        if ((hFile = FindFirstFile(dli.szFileName.c_str(),&fd)) != INVALID_HANDLE_VALUE) {
                            FindClose(hFile);
                        }
                    }

                    isize = ( (static_cast<LONGLONG>(fd.nFileSizeHigh)) << 32 ) + fd.nFileSizeLow;
                    StrFormatByteSize(isize,tchsize,COUNTOF(tchsize));

                    FileTimeToLocalFileTime(&fd.ftLastWriteTime,&ft);
                    FileTimeToSystemTime(&ft,&st);
                    GetDateFormat(LOCALE_USER_DEFAULT,DATE_SHORTDATE,&st,nullptr,tchdate,COUNTOF(tchdate));
                    GetTimeFormat(LOCALE_USER_DEFAULT,0,&st,nullptr,tchtime,COUNTOF(tchdate));

                    StringCchCopy(tchattr, COUNTOF(tchattr), (fd.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)?L"A":L"-");
                    StringCchCat(tchattr, COUNTOF(tchattr), (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY)?L"R":L"-");
                    StringCchCat(tchattr, COUNTOF(tchattr), (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)?L"H":L"-");
                    StringCchCat(tchattr, COUNTOF(tchattr), (fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)?L"S":L"-");

                    StringCchPrintf(tch, COUNTOF(tch), L"%s | %s %s | %s", tchsize, tchdate, tchtime, tchattr);
                }

                else {
                    StringCchPrintf(tchnum, COUNTOF(tchnum), L"%u", ListView_GetItemCount(hwndDirList));
                    FormatNumberStr(tchnum);
                    FormatLngStringW(tch,COUNTOF(tch),(wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter)?IDS_NUMFILES2:IDS_NUMFILES,tchnum);
                }

                StatusSetText(hwndStatus,ID_FILEINFO,tch);

            }
        }
        break;

        case NM_CLICK:

            if (Settings.bSingleClick && ListView_GetSelectedCount(hwndDirList)) {
                if (IsKeyDown(VK_MENU)) {
                    SendWMCommand(hwnd, IDM_FILE_PROPERTIES);
                } else if (IsKeyDown(VK_SHIFT)) {
                    SendWMCommand(hwnd, IDM_FILE_OPENNEW);
                } else {
                    SendWMCommand(hwnd, IDM_FILE_OPEN);
                }
            }
            break;

        case NM_DBLCLK:
        case NM_RETURN:

            if (IsKeyDown(VK_MENU)) {
                SendWMCommand(hwnd, IDM_FILE_PROPERTIES);
            } else if (IsKeyDown(VK_SHIFT)) {
                SendWMCommand(hwnd, IDM_FILE_OPENNEW);
            } else {
                SendWMCommand(hwnd, IDM_FILE_OPEN);
            }
            break;

        }
        break;


    case IDC_DRIVEBOX:
        switch(pnmh->code) {
        case CBEN_GETDISPINFO:
            DriveBox_GetDispInfo(hwndDriveBox,lParam);
            break;

        case CBEN_DELETEITEM:
            DriveBox_DeleteItem(hwndDriveBox,lParam);
            break;

        }
        break;


    case IDC_TOOLBAR:
        switch(pnmh->code) {
        case TBN_ENDADJUST:
            History_UpdateToolbar(&g_mHistory,hwndToolbar,
                                  IDT_HISTORY_BACK,IDT_HISTORY_FORWARD);
            Toolbar_SetButtonImage(hwndToolbar,IDT_VIEW_FILTER,
                                   (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) ? TBFILTERBMP : TBFILTERBMP+1);
            break;

        case TBN_QUERYDELETE:
        case TBN_QUERYINSERT:
            return TRUE;

        case TBN_GETBUTTONINFO: {
            if ((reinterpret_cast<LPTBNOTIFY>(lParam))->iItem < COUNTOF(tbbMainWnd)) {
                WCHAR tch[256] = { L'\0' };
                GetLngString(tbbMainWnd[(reinterpret_cast<LPTBNOTIFY>(lParam))->iItem].idCommand,tch,COUNTOF(tch));
                StringCchCopyN((reinterpret_cast<LPTBNOTIFY>(lParam))->pszText, (reinterpret_cast<LPTBNOTIFY>(lParam))->cchText, tch, COUNTOF(tch));
                CopyMemory(&(reinterpret_cast<LPTBNOTIFY>(lParam))->tbButton,&tbbMainWnd[(reinterpret_cast<LPTBNOTIFY>(lParam))->iItem],sizeof(TBBUTTON));
                return TRUE;
            }
        }
        return FALSE;

        case TBN_RESET: {
            int i;
            int const c = static_cast<int>(SendMessage(hwndToolbar,TB_BUTTONCOUNT,0,0));
            for (i = 0; i < c; i++) {
                SendMessage(hwndToolbar,TB_DELETEBUTTON,0,0);
            }
            if (Toolbar_SetButtons(hwndToolbar,IDT_HISTORY_BACK,L"1 2 3 4 5 0 8",tbbMainWnd,COUNTOF(tbbMainWnd)) == 0) {
                SendMessage(hwndToolbar,TB_ADDBUTTONS,NUMINITIALTOOLS,reinterpret_cast<LPARAM>(tbbMainWnd));
            }
            return(0);
        }

        case NM_CUSTOMDRAW: {
            auto const lpNMTBCustomDraw = reinterpret_cast<LPNMTBCUSTOMDRAW>(lParam);
            LRESULT res = CDRF_DODEFAULT;
            switch (lpNMTBCustomDraw->nmcd.dwDrawStage) {
            case CDDS_PREPAINT:
                res = CDRF_NOTIFYITEMDRAW;
                break;
            case CDDS_ITEMPREPAINT: {
                //~HDC const hdc = lpNMTBCustomDraw->nmcd.hdc;
                //~if (hdc) {
                //~  SetBkColor(hdc, GetModeBtnfaceColor(UseDarkMode()));
                //~  SetTextColor(hdc, GetModeTextColor(UseDarkMode()));
                //~}
                lpNMTBCustomDraw->clrBtnFace = GetModeBtnfaceColor(UseDarkMode());
                lpNMTBCustomDraw->clrText = GetModeTextColor(UseDarkMode());
                res = TBCDRF_USECDCOLORS;
            }
            break;
            default:
                break;
            }
            return res;
        }
        }
        break;


    default:
        switch(pnmh->code) {
        case TTN_NEEDTEXT: {
            WCHAR tch[256] = { L'\0' };
            if ((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->uFlags & TTF_IDISHWND) {
                PathCompactPathEx((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->szText, Settings.szCurDir.c_str(),
                                  COUNTOF((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->szText),0);
            } else {
                GetLngString(static_cast<UINT>(pnmh->idFrom),tch,COUNTOF(tch));
                StringCchCopyN((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->szText, 80, tch, COUNTOF(tch));
            }
        }
        break;

        }
        break;

    }

    UNREFERENCED_PARAMETER(wParam);

    return(0);
}


//=============================================================================
//
//  ChangeDirectory()
//
//
bool ChangeDirectory(HWND hwnd,LPCWSTR lpszNewDir,bool bUpdateHistory)
{

    bool fUpdate = false;

    if (lpszNewDir && !SetCurrentDirectory(lpszNewDir)) {
        return false;
    }

    if (!lpszNewDir) { // Update call
        std::wstring current;
        WCHAR szWinDir[MAX_PATH];

        // empty on failure, which reads as missing
        (void)ReadRequiredSizeText(current, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
            return GetCurrentDirectoryW(capacity, buffer);
        });
        if (!PathFileExists(current.c_str())) {
            (void)GetWindowsDirectory(szWinDir,COUNTOF(szWinDir));
            SetCurrentDirectory(szWinDir);
            ErrorMessage(2,IDS_ERR_CD);
        }

        fUpdate = true;
    }

    BeginWaitCursor();
    {

        WCHAR tch[256],tchnum[64];
        int cItems;

        int const iTopItem = ListView_GetTopIndex(hwndDirList);

        // on failure the previous directory stays
        (void)ReadRequiredSizeText(Settings.szCurDir, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
            return GetCurrentDirectoryW(capacity, buffer);
        });

        SetWindowPathTitle(hwnd, Settings.szCurDir.c_str());

        if (wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter) {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrFilter) ? GetModeTextColor(UseDarkMode()) : Settings.crFilter);
            Toolbar_SetButtonImage(hwndToolbar,IDT_VIEW_FILTER,TBFILTERBMP);
        } else {
            ListView_SetTextColor(hwndDirList,(Settings.bDefCrNoFilt) ? GetModeTextColor(UseDarkMode()) : Settings.crNoFilt);
            Toolbar_SetButtonImage(hwndToolbar,IDT_VIEW_FILTER,TBFILTERBMP+1);
        }

        cItems = DirList_Fill(hwndDirList, Settings.szCurDir.c_str(), Settings.dwFillMask,
                              Settings.tchFilter, Settings.bNegFilter,flagNoFadeHidden, Settings.nSortFlags, Settings.fSortRev);
        DirList_StartIconThread(hwndDirList);

        // Get long pathname
        DirList_GetLongPathName(hwndDirList, Settings.szCurDir); // unchanged on failure
        SetCurrentDirectory(Settings.szCurDir.c_str());

        if (cItems > 0) {
            ListView_SetItemState(hwndDirList,0,LVIS_FOCUSED,LVIS_FOCUSED);
        }

        // new directory -- scroll to 0,0
        if (!fUpdate) {
            ListView_EnsureVisible(hwndDirList,0,FALSE);
        } else {
            int const iJump = std::min(iTopItem + ListView_GetCountPerPage(hwndDirList),cItems - 1);
            ListView_EnsureVisible(hwndDirList,iJump,TRUE);
            ListView_EnsureVisible(hwndDirList,iTopItem,TRUE);
        }

        // setup new change notification handle
        if (hChangeHandle != INVALID_HANDLE_VALUE) {
            FindCloseChangeNotification(hChangeHandle);
        }
        hChangeHandle = FindFirstChangeNotification(Settings.szCurDir.c_str(),FALSE,
                        FILE_NOTIFY_CHANGE_FILE_NAME  | \
                        FILE_NOTIFY_CHANGE_DIR_NAME   | \
                        FILE_NOTIFY_CHANGE_ATTRIBUTES | \
                        FILE_NOTIFY_CHANGE_SIZE | \
                        FILE_NOTIFY_CHANGE_LAST_WRITE);

        DriveBox_Fill(hwndDriveBox);
        DriveBox_SelectDrive(hwndDriveBox, Settings.szCurDir.c_str());

        StringCchPrintf(tchnum, COUNTOF(tchnum), L"%u", cItems);
        FormatNumberStr(tchnum);
        FormatLngStringW(tch,COUNTOF(tch),(wcscmp(Settings.tchFilter,L"*.*") || Settings.bNegFilter)?IDS_NUMFILES2:IDS_NUMFILES,tchnum);
        StatusSetText(hwndStatus,ID_FILEINFO,tch);

        // Update History
        if (bUpdateHistory) {
            History_Add(&g_mHistory, Settings.szCurDir.c_str());
            History_UpdateToolbar(&g_mHistory,hwndToolbar,
                                  IDT_HISTORY_BACK,IDT_HISTORY_FORWARD);
        }

    }
    EndWaitCursor();

    return true;

}


//=============================================================================
//
//  ParseCommandLine()
//
//
void ParseCommandLine()
{

    LPWSTR lpCmdLine = GetCommandLine();
    std::wstring arg;
    std::wstring rest;

    if (StrIsEmpty(lpCmdLine)) {
        return;
    }

    // Good old console can also send args separated by Tabs
    StrTab2Space(lpCmdLine);

    // Start with 2nd argument
    ExtractFirstArgument(lpCmdLine, arg, rest);

    while (ExtractFirstArgument(rest.c_str(), arg, rest)) {

        // options
        if (arg.starts_with(L'/') || arg.starts_with(L'-')) {

            arg.erase(0, arg.find_first_not_of(L"-/"));
            arg.erase(arg.find_last_not_of(L"-/") + 1);
            CharUpper(arg.data());
            LPCWSTR const lp1 = arg.c_str();

            switch (*lp1) {

            case L'N':
                flagNoReuseWindow = 1;
                break;

            case L'I':
                flagStartAsTrayIcon = 1;
                break;

            case L'G':
                flagGotoFavorites = 1;
                break;

            case L'F':
                if (lp1[1] == L'0' || lp1[1] == L'O') {
                    g_wchIniFile = L"*?";
                } else {
                    bool const besideExe = lp1[1] == L'X'; // read before the argument replaces the option
                    if (ExtractFirstArgument(rest.c_str(), arg, rest)) {
                        g_wchIniFile = Path_UnQuoteSpacesView(arg);
                        if (besideExe) {
                            (void)Path_AbsoluteFromAppText(g_wchIniFile, true); // kept as given on failure
                        }
                    }
                }
                break;

            case L'P':
                if (lp1[1] == L'D' || lp1[1] == L'S') {
                    flagPosParam = 1;
                    Settings.wi.x = Settings.wi.y = Settings.wi.cx = Settings.wi.cy = CW_USEDEFAULT;
                } else if (ExtractFirstArgument(rest.c_str(), arg, rest)) {
                    int const itok =
                        swscanf_s(arg.c_str(),L"%i,%i,%i,%i",&Settings.wi.x,&Settings.wi.y,&Settings.wi.cx,&Settings.wi.cy);
                    if (itok == 4) { // scan successful
                        flagPosParam = 1;
                        if (Settings.wi.cx < 1) {
                            Settings.wi.cx = CW_USEDEFAULT;
                        }
                        if (Settings.wi.cy < 1) {
                            Settings.wi.cy = CW_USEDEFAULT;
                        }
                    }
                }
                break;

            case L'M':
                if (ExtractFirstArgument(rest.c_str(), arg, rest)) {
                    lpFilterArg = arg;
                }
                break;

            default:
                break;

            }

        }

        // pathname
        else {
            lpPathArg = arg;
        }

    }

}


//=============================================================================
//
//  DisplayPath()
//
//
bool DisplayPath(LPCWSTR lpPath,UINT uIdError)
{

    DWORD dwAttr;

    if (StrIsEmpty(lpPath)) {
        return false;
    }

    std::wstring path(lpPath);
    (void)Path_ExpandEnvironment(path); // unexpanded on failure

    std::wstring found;
    if (SearchPathEx(path.c_str(), found)) {
        path.swap(found);
    }
    if (PathIsLnkFile(path.c_str())) {
        return DisplayLnkFile(path.c_str());
    }
    dwAttr = GetFileAttributes(path.c_str());

    if (dwAttr != INVALID_FILE_ATTRIBUTES) {
        if (dwAttr & FILE_ATTRIBUTE_DIRECTORY) {
            if (!SetCurrentDirectory(path.c_str())) {
                ErrorMessage(2,uIdError);
                return false;
            } else {
                PostMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
                ListView_EnsureVisible(hwndDirList,0,FALSE);
                return true;
            }
        }

        else { // dwAttr & FILE_ATTRIBUTE_DIRECTORY
            SHFILEINFO shfi = {};
            SHGetFileInfo(path.c_str(),0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);

            _SetCurrentDirectoryOf(path.c_str());

            SendWMCommand(hwndMain, IDM_VIEW_UPDATE);

            if (!DirList_SelectItem(hwndDirList,shfi.szDisplayName,path.c_str())) {
                ListView_EnsureVisible(hwndDirList,0,FALSE);
            }

            return true;
        }
    }

    else { // dwAttr != (DWORD)(-1)
        ErrorMessage(2,uIdError);
        return false;
    }

}


//=============================================================================
//
//  DisplayLnkFile()
//
//
bool DisplayLnkFile(LPCWSTR pszLnkFile)
{

    DWORD dwAttr;
    std::wstring target;

    if (!PathGetLnkPath(pszLnkFile,target)) {
        // Select lnk-file if target is not available
        if (PathIsExistingFile(pszLnkFile)) {
            SHFILEINFO shfi = {};

            _SetCurrentDirectoryOf(pszLnkFile);

            // Select new file
            SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
            SHGetFileInfo(pszLnkFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
            if (!DirList_SelectItem(hwndDirList,shfi.szDisplayName,pszLnkFile)) {
                ListView_EnsureVisible(hwndDirList,0,FALSE);
            }
        }

        ErrorMessage(2,IDS_ERR_LNK_GETPATH);
        return false;
    }

    std::wstring found;
    if (SearchPathEx(target.c_str(), found)) {
        target.swap(found);
    }
    dwAttr = GetFileAttributes(target.c_str());

    if (dwAttr != INVALID_FILE_ATTRIBUTES) {
        if (dwAttr & FILE_ATTRIBUTE_DIRECTORY) {
            if (!SetCurrentDirectory(target.c_str())) {
                ErrorMessage(2,IDS_ERR_LNK_NOACCESS);
                return false;
            } else {
                PostMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
                ListView_EnsureVisible(hwndDirList,0,FALSE);
                return true;
            }
        }

        else { // dwAttr & FILE_ATTRIBUTE_DIRECTORY
            int  i;
            SHFILEINFO  shfi = {};
            LV_FINDINFO lvfi;

            // Current file is ShellLink, get dir and desc
            SHGetFileInfo(pszLnkFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);

            _SetCurrentDirectoryOf(pszLnkFile);

            lvfi.flags = LVFI_STRING;
            lvfi.psz   = shfi.szDisplayName;

            SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
            i = ListView_FindItem(hwndDirList,-1,&lvfi);

            // found item that is currently displayed
            if (i != -1) {
                ListView_SetItemState(hwndDirList,i,LVIS_SELECTED|LVIS_FOCUSED,
                                      LVIS_SELECTED|LVIS_FOCUSED);
                ListView_EnsureVisible(hwndDirList,i,FALSE);
            } else {
                ListView_EnsureVisible(hwndDirList,0,FALSE);
            }

            return true;
        }
    }

    // GetFileAttributes() failed
    else {
        // Select lnk-file if target is not available
        if (PathIsExistingFile(pszLnkFile)) {
            SHFILEINFO shfi = {};

            _SetCurrentDirectoryOf(pszLnkFile);

            // Select new file
            SendMessage(hwndMain,WM_COMMAND,MAKELONG(IDM_VIEW_UPDATE,1),0);
            SHGetFileInfo(pszLnkFile,0,&shfi,sizeof(SHFILEINFO),SHGFI_DISPLAYNAME);
            if (!DirList_SelectItem(hwndDirList,shfi.szDisplayName,pszLnkFile)) {
                ListView_EnsureVisible(hwndDirList,0,FALSE);
            }
        }

        ErrorMessage(2,IDS_ERR_LNK_NOACCESS);
        return false;
    }

}


/******************************************************************************
*
* ActivatePrevInst()
*
* Tries to find and activate an already open MiniPath Window
*
*
******************************************************************************/
BOOL CALLBACK EnumWndProc(HWND hwnd,LPARAM lParam) noexcept
{

    BOOL bContinue = TRUE;
    WCHAR szClassName[64];

    if (GetClassName(hwnd,szClassName,COUNTOF(szClassName)))

        if (StrEqualsOrdinalI(szClassName,WC_MINIPATH)) {

            *reinterpret_cast<HWND*>(lParam) = hwnd;

            if (IsWindowEnabled(hwnd)) {
                bContinue = FALSE;
            }

        }

    return(bContinue);

}

bool ActivatePrevInst()
{

    HWND hwnd = nullptr;
    COPYDATASTRUCT cds;

    if (flagNoReuseWindow || flagStartAsTrayIcon) {
        return(false);
    }

    EnumWindows(EnumWndProc,reinterpret_cast<LPARAM>(&hwnd));

    // Found a window
    if (hwnd != nullptr) {
        // Enabled
        if (IsWindowEnabled(hwnd)) {
            if (IsIconic(hwnd)) {
                ShowWindowAsync(hwnd,SW_RESTORE);
            }

            if (!IsWindowVisible(hwnd)) {
                SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONDBLCLK);
                SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONUP);
            }

            SetForegroundWindow(hwnd);

            if (!lpPathArg.empty()) {
                (void)Path_ExpandEnvironment(lpPathArg); // unexpanded on failure

                std::wstring current;
                if (PathIsRelative(lpPathArg.c_str()) &&
                        ReadRequiredSizeText(current, MAX_PATH, [](LPWSTR buffer, DWORD capacity) {
                            return GetCurrentDirectoryW(capacity, buffer);
                        }) == ERROR_SUCCESS) {
                    Path_AppendText(current, lpPathArg);
                    lpPathArg.swap(current);
                }
                cds.dwData = DATA_MINIPATH_PATHARG;
                cds.cbData = static_cast<DWORD>((lpPathArg.size() + 1) * sizeof(WCHAR));
                cds.lpData = lpPathArg.data();

                // Send lpPathArg to previous instance
                SendMessage(hwnd,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&cds));
            }
            return(true);
        }

        else { // IsWindowEnabled()
            WCHAR szBuf[256];
            WCHAR *c;

            // Prepare message
            GetLngString(IDS_ERR_PREVWINDISABLED,szBuf,COUNTOF(szBuf));
            c = StrChr(szBuf,L'\n');
            if (c) {
                *c = 0;
                c++;
            }

            // Ask...
            if (MessageBox(nullptr,c,szBuf,MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) == IDYES) {
                return(false);
            } else {
                return(true);
            }

        }
    }

    else {
        return(false);
    }

}


//=============================================================================
//
//  ShowNotifyIcon()
//
//
void ShowNotifyIcon(HWND hwnd,bool bAdd)
{
    static HICON hIcon = nullptr;
    if (!hIcon) {
        hIcon = static_cast<HICON>(LoadImage(g_hInstance, MAKEINTRESOURCE(IDR_MAINWND), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    }
    NOTIFYICONDATA nid;
    ZeroMemory(&nid,sizeof(NOTIFYICONDATA));
    nid.cbSize = sizeof(NOTIFYICONDATA);
    nid.hWnd = hwnd;
    nid.uID = 0;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYMESSAGE;
    nid.hIcon = hIcon;
    StringCchCopy(nid.szTip, COUNTOF(nid.szTip), L"MiniPath");

    if(bAdd) {
        Shell_NotifyIcon(NIM_ADD,&nid);
    } else {
        Shell_NotifyIcon(NIM_DELETE,&nid);
    }
}


WCHAR szGlobalWndClass[256] = L"";

BOOL CALLBACK EnumWndProc2(HWND hwnd,LPARAM lParam) noexcept
{

    BOOL bContinue = TRUE;
    WCHAR szClassName[64];

    if (GetClassName(hwnd,szClassName,COUNTOF(szClassName)))

        if (StrEqualsOrdinalI(szClassName,szGlobalWndClass)) {

            *reinterpret_cast<HWND*>(lParam) = hwnd;

            if (IsWindowEnabled(hwnd)) {
                bContinue = FALSE;
            }

        }

    return(bContinue);

}

void LoadTargetParamsOnce(void)
{
    static bool fLoaded;

    if (fLoaded) {
        return;
    }

    {
        IniCacheResetGuard const iniCache;
        LoadIniFileCache(g_wchIniFile.c_str());
        const WCHAR* const TargetApp_Section = L"Target Application";

        if (IniSectionGetInt(TargetApp_Section, L"UseTargetApplication", 0xFB) != 0xFB) {
            eUseTargetApplication = static_cast<UseTargetApp>(IniSectionGetInt(TargetApp_Section, L"UseTargetApplication", static_cast<int>(eUseTargetApplication)));
            eTargetApplicationMode = static_cast<TargetAppMode>(IniSectionGetInt(TargetApp_Section, L"TargetApplicationMode", static_cast<int>(eTargetApplicationMode)));
            IniSectionGetString(TargetApp_Section, L"TargetApplicationPath", szTargetApplication.c_str(), szTargetApplication);
            IniSectionGetString(TargetApp_Section, L"TargetApplicationParams", szTargetApplicationParams.c_str(), szTargetApplicationParams);
            IniSectionGetString(TargetApp_Section, L"TargetApplicationWndClass", szTargetApplicationWndClass.c_str(), szTargetApplicationWndClass);
            IniSectionGetString(TargetApp_Section, L"DDEMessage", szDDEMsg, szDDEMsg, COUNTOF(szDDEMsg));
            IniSectionGetString(TargetApp_Section, L"DDEApplication", szDDEApp, szDDEApp, COUNTOF(szDDEApp));
            IniSectionGetString(TargetApp_Section, L"DDETopic", szDDETopic, szDDETopic, COUNTOF(szDDETopic));
        } else if ((eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) && szTargetApplication.empty()) {
            eUseTargetApplication = UseTargetApp::UTA_LAUNCH_TARGET;
            eTargetApplicationMode = TargetAppMode::TAM_SEND_DROP_MSG;
            szTargetApplication = L"Notepad3.exe";
            szTargetApplicationParams.clear();
            szTargetApplicationWndClass = L"Notepad3";
            StringCchCopy(szDDEMsg, COUNTOF(szDDEMsg), L"");
            StringCchCopy(szDDEApp, COUNTOF(szDDEApp), L"");
            StringCchCopy(szDDETopic, COUNTOF(szDDETopic), L"");
        }
    }
    fLoaded = true;
}

//=============================================================================
//
//  LaunchTarget()
//
//  Launches the selected file in an existing target window
//  Runs target.exe if necessary
//
//
void LaunchTarget(LPCWSTR lpFileName,bool bOpenNew)
{

    HWND  hwnd  = nullptr;
    HDROP hDrop = nullptr;

    LoadTargetParamsOnce();

    if ((eUseTargetApplication == UseTargetApp::UTA_DEFINE_TARGET) || ((eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) && szTargetApplication.empty())) {
        ThemedDialogBoxParam(g_hLngResContainer,MAKEINTRESOURCE(IDD_FINDTARGET),hwndMain,FindTargetDlgProc,0);
        return;
    }

    if ((eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) && (eTargetApplicationMode == TargetAppMode::TAM_SEND_DROP_MSG)) {
        StringCchCopy(szGlobalWndClass, COUNTOF(szGlobalWndClass), szTargetApplicationWndClass.c_str());

        if (!bOpenNew) { // hwnd == NULL
            EnumWindows(EnumWndProc2,reinterpret_cast<LPARAM>(&hwnd));
        }

        // Found a window
        if (hwnd != nullptr && IsWindowEnabled(hwnd)) {
            if (IsIconic(hwnd)) {
                ShowWindowAsync(hwnd,SW_RESTORE);
            }

            if (Settings.bFocusEdit) {
                SetForegroundWindow(hwnd);
            }

            if (lpFileName) {
                hDrop = CreateDropHandle(lpFileName);
                PostMessage(hwnd,WM_DROPFILES,reinterpret_cast<WPARAM>(hDrop),static_cast<LPARAM>(0));
            }
        } else { // Either no window or disabled - run target.exe
            LPCWSTR lpParam;
            std::wstring target;

            if (hwnd) { // disabled window
                WCHAR szBuf[256];
                WCHAR *c;

                // Prepare message
                GetLngString(IDS_ERR_TARGETDISABLED,szBuf,COUNTOF(szBuf));
                c = StrChr(szBuf,L'\n');
                if (c) {
                    *c = 0;
                    c++;
                }

                // Ask...
                if (MessageBox(hwndMain,c,szBuf,
                               MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) == IDNO) {
                    return;
                }
            }

            if (PathIsLnkFile(lpFileName) &&
                    PathGetLnkPath(lpFileName,target)) {
                lpParam = target.c_str();
            } else {
                lpParam = lpFileName;
            }

            // a volume without 8.3 names keeps the blanks, so quote instead of shortening
            std::wstring params;
            if (!szTargetApplicationParams.empty()) {
                params = szTargetApplicationParams + L' ';
            }
            Path_AppendQuotedSpaces(params, lpParam, false);

            std::wstring targetFile(szTargetApplication);
            (void)Path_AbsoluteFromAppText(targetFile, true); // unchanged on failure: launched as configured

            //~if (!PathIsExistingFile(szFile)) {
            //~  if (!SearchPath(NULL,szTmp,NULL,COUNTOF(szFile),szFile,NULL)) {
            //~    GetModuleFileName(NULL,szFile,COUNTOF(szFile));
            //~    PathRemoveFileSpec(szFile);
            //~    PathAppend(szFile,szTmp);
            //~  }
            //~}

            SHELLEXECUTEINFO sei = { 0 };
            sei.cbSize = sizeof(SHELLEXECUTEINFO);
            sei.fMask = 0;
            sei.hwnd = hwndMain;
            sei.lpVerb = nullptr;
            sei.lpFile = targetFile.c_str();
            sei.lpParameters = params.c_str();
            sei.lpDirectory = Settings.szCurDir.c_str();
            sei.nShow = SW_SHOWNORMAL;

            ShellExecuteEx(&sei);
        }
    } else {
        LPCWSTR lpParam;
        std::wstring target;

        if ((eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) &&
                (eTargetApplicationMode == TargetAppMode::TAM_SEND_DDE_MSG) &&
                ExecDDECommand(lpFileName,szDDEMsg,szDDEApp,szDDETopic)) {
            return;
        }

        if ((eUseTargetApplication == UseTargetApp::UTA_UNDEFINED) && StrIsEmpty(lpFileName)) {
            return;
        }

        else {

            if (PathIsLnkFile(lpFileName) &&
                    PathGetLnkPath(lpFileName,target)) {
                lpParam = target.c_str();
            } else {
                lpParam = lpFileName;
            }

            std::wstring params;
            if (!szTargetApplicationParams.empty()) {
                params = szTargetApplicationParams + L' ';
            }
            Path_AppendQuotedSpaces(params, lpParam, false);

            std::wstring targetFile(szTargetApplication);

            //~if (PathIsRelative(szTmp)) {
            //~  PathAbsoluteFromApp(szTmp,szFile,COUNTOF(szFile),TRUE);
            //~  if (!PathIsExistingFile(szFile)) {
            //~    if (!SearchPath(NULL,szTmp,NULL,COUNTOF(szFile),szFile,NULL)) {
            //~      GetModuleFileName(NULL,szFile,COUNTOF(szFile));
            //~      PathRemoveFileSpec(szFile);
            //~      PathAppend(szFile,szTmp);
            //~    }
            //~  }
            //~}
            //~else {
            //~  lstrcpy(szFile, szTmp);
            //~}
            (void)Path_AbsoluteFromAppText(targetFile, true); // unchanged on failure: launched as configured

            SHELLEXECUTEINFO sei = { 0 };
            sei.cbSize = sizeof(SHELLEXECUTEINFO);
            sei.fMask = 0;
            sei.hwnd = hwndMain;
            sei.lpVerb = nullptr;
            if (eUseTargetApplication != UseTargetApp::UTA_UNDEFINED) {
                sei.lpFile = targetFile.c_str();
                sei.lpParameters = params.c_str();
            } else {
                sei.lpFile = lpParam;
                sei.lpParameters = nullptr;
            }
            sei.lpDirectory = Settings.szCurDir.c_str();
            sei.nShow = SW_SHOWNORMAL;

            ShellExecuteEx(&sei);
        }
    }

}


//=============================================================================
//
//  SnapToTarget()
//
//  Aligns minipath to either side of target window
//
//
void SnapToTarget(HWND hwnd)
{

    RECT rcOld,rcNew,rc2;
    int  cxScreen;
    HWND hwnd2;

    if (IniFileGetInt(g_wchIniFile.c_str(),L"Target Application",L"UseTargetApplication",0xFB) != 0xFB) {

        IniFileGetString(g_wchIniFile.c_str(), L"Target Application",L"TargetApplicationWndClass",
                         szTargetApplicationWndClass.c_str(),szTargetApplicationWndClass);

        if (szTargetApplicationWndClass.empty()) {
            return;
        }

        else {
            StringCchCopy(szGlobalWndClass, COUNTOF(szGlobalWndClass), szTargetApplicationWndClass.c_str());
        }
    } else {
        StringCchCopy(szGlobalWndClass, COUNTOF(szGlobalWndClass), L"Notepad3");
    }

    hwnd2 = nullptr;
    EnumWindows(EnumWndProc2,reinterpret_cast<LPARAM>(&hwnd2));

    // Found a window
    if (hwnd2 != nullptr) {
        if (IsIconic(hwnd2) || IsZoomed(hwnd2)) {
            SendMessage(hwnd2,WM_SYSCOMMAND,SC_RESTORE,0);
        }

        SetForegroundWindow(hwnd2);
        BringWindowToTop(hwnd2);

        SetForegroundWindow(hwnd);

        cxScreen = GetSystemMetricsForDpi(SM_CXSCREEN,GetDpiForWindow(hwnd));
        GetWindowRect(hwnd,&rcOld);
        GetWindowRect(hwnd2,&rc2);

        if (rc2.left > cxScreen - rc2.right) {
            rcNew.left = rc2.left - (rcOld.right - rcOld.left);
        }

        else {
            rcNew.left = rc2.right;
        }

        rcNew.top  = rc2.top;
        rcNew.right = rcNew.left + (rcOld.right - rcOld.left);
        rcNew.bottom = rcNew.top + (rcOld.bottom - rcOld.top);

        if (!EqualRect(&rcOld,&rcNew)) {

            if (GetDoAnimateMinimize()) {
                DrawAnimatedRects(hwnd,IDANI_CAPTION,&rcOld,&rcNew);
            }

            SetWindowPos(hwnd,nullptr,rcNew.left,rcNew.top,0,0,SWP_NOSIZE|SWP_NOZORDER);
        }
    }

}


//=============================================================================
//
//  SnapToDefaultPos()
//
//  Aligns minipath to the default window position on the current screen
//
//
void SnapToDefaultPos(HWND hwnd)
{
    WINDOWPLACEMENT wndpl;
    int x,y,cx,cy;
    RECT rcOld;

    GetWindowRect(hwnd,&rcOld);

    MONITORINFO mi = {0};
    mi.cbSize = sizeof(MONITORINFO);
    HMONITOR const hMonitor = MonitorFromRect(&rcOld, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfo(hMonitor,&mi);

    x = mi.rcWork.left + 16;
    y = mi.rcWork.top + 16;
    cx = 272;
    cy = 640;

    wndpl.length = sizeof(WINDOWPLACEMENT);
    wndpl.flags = WPF_ASYNCWINDOWPLACEMENT;
    wndpl.showCmd = SW_RESTORE;

    wndpl.rcNormalPosition.left = x;
    wndpl.rcNormalPosition.top = y;
    wndpl.rcNormalPosition.right = x + cx;
    wndpl.rcNormalPosition.bottom = y + cy;

    if (EqualRect(&rcOld,&wndpl.rcNormalPosition)) {
        x = mi.rcWork.right - cx - 16;
        wndpl.rcNormalPosition.left = x;
        wndpl.rcNormalPosition.right = x + cx;
    }

    if (GetDoAnimateMinimize()) {
        DrawAnimatedRects(hwnd,IDANI_CAPTION,&rcOld,&wndpl.rcNormalPosition);
        OffsetRect(&wndpl.rcNormalPosition,mi.rcMonitor.left - mi.rcWork.left,mi.rcMonitor.top - mi.rcWork.top);
    }

    SetWindowPlacement(hwnd, &wndpl); // 1st set correct screen (DPI Aware)
    SetWindowPlacement(hwnd, &wndpl); // 2nd resize position to correct DPI settings
}



///  End of minipath.c  \\\
