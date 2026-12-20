/******************************************************************************
* encoding: UTF-8                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* DarkMode.cpp                                                                *
*   Win10 DarkMode support                                                    *
*   Based on code from win32-darkmode by Richard Yu                           *
*            https://github.com/ysc3839/win32-darkmode/tree/delayload         *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
#define DBG_NEW new (_NORMAL_BLOCK, __FILE__, __LINE__)
// Replace _NORMAL_BLOCK with _CLIENT_BLOCK if you want the
// allocations to be of _CLIENT_BLOCK type
#else
#define DBG_NEW new
#endif

#include "../TargetVersion.h"
#define NOMINMAX
#include <Windows.h>
#include <VersionHelpers.h> // IWYU pragma: keep (the vendored IatHook.hpp and ListViewUtil.hpp use it)

#ifdef D_NP3_WIN10_DARK_MODE
#include <CommCtrl.h> // IWYU pragma: keep (the vendored IatHook.hpp and ListViewUtil.hpp use it)
#include <Uxtheme.h>
#include <WindowsX.h> // IWYU pragma: keep (the vendored IatHook.hpp and ListViewUtil.hpp use it)
#include <Vssym32.h> // IWYU pragma: keep (the vendored IatHook.hpp and ListViewUtil.hpp use it)
#endif
#include <cstdint> // IWYU pragma: keep (the vendored IatHook.hpp and ListViewUtil.hpp use it)

#define USE_DWMAPI 0
#include "DarkMode.h"

#ifdef D_NP3_WIN10_DARK_MODE
#include "IatHook.hpp"
#endif

#include "ListViewUtil.hpp" // IWYU pragma: keep (defines InitListView and InitTreeView)

#if USE_DWMAPI
#include <Dwmapi.h>
#pragma comment(lib, "Dwmapi.lib")
#endif // USE_DWMAPI

// ----------------------------------------------------------------------------

#ifdef D_NP3_WIN10_DARK_MODE

#define kSystemLibraryLoadFlags LOAD_LIBRARY_SEARCH_SYSTEM32

// ============================================================================

// https://docs.microsoft.com/en-us/windows-insider/flight-hub/
// https://docs.microsoft.com/en-US/windows-insider/active-dev-branch

// ============================================================================


extern "C" {
    // --- NtDll.dll ---
    NTSYSAPI VOID NTAPI RtlGetNtVersionNumbers(_Out_ LPDWORD major, _Out_ LPDWORD minor, _Out_ LPDWORD build);
}

DWORD GetWindowsBuildNumber(LPDWORD major, LPDWORD minor)
{
    static DWORD _dwWindowsBuildNumber = 0;
    static DWORD _major = 0, _minor = 0;
    if (!_dwWindowsBuildNumber) {
        RtlGetNtVersionNumbers(&_major, &_minor, &_dwWindowsBuildNumber);
        _dwWindowsBuildNumber &= ~0xF0000000;
    }
    if (major) {
        *major = _major;
    }
    if (minor) {
        *minor = _minor;
    }
    return _dwWindowsBuildNumber;
}
// ============================================================================


enum class IMMERSIVE_HC_CACHE_MODE {
    IHCM_USE_CACHED_VALUE,
    IHCM_REFRESH
};

// Insider 18334
enum class PreferredAppMode {
    Default,
    AllowDark,
    ForceDark,
    ForceLight,
    Max
};


enum WINDOWCOMPOSITIONATTRIB {
    WCA_UNDEFINED = 0,
    WCA_NCRENDERING_ENABLED = 1,
    WCA_NCRENDERING_POLICY = 2,
    WCA_TRANSITIONS_FORCEDISABLED = 3,
    WCA_ALLOW_NCPAINT = 4,
    WCA_CAPTION_BUTTON_BOUNDS = 5,
    WCA_NONCLIENT_RTL_LAYOUT = 6,
    WCA_FORCE_ICONIC_REPRESENTATION = 7,
    WCA_EXTENDED_FRAME_BOUNDS = 8,
    WCA_HAS_ICONIC_BITMAP = 9,
    WCA_THEME_ATTRIBUTES = 10,
    WCA_NCRENDERING_EXILED = 11,
    WCA_NCADORNMENTINFO = 12,
    WCA_EXCLUDED_FROM_LIVEPREVIEW = 13,
    WCA_VIDEO_OVERLAY_ACTIVE = 14,
    WCA_FORCE_ACTIVEWINDOW_APPEARANCE = 15,
    WCA_DISALLOW_PEEK = 16,
    WCA_CLOAK = 17,
    WCA_CLOAKED = 18,
    WCA_ACCENT_POLICY = 19,
    WCA_FREEZE_REPRESENTATION = 20,
    WCA_EVER_UNCLOAKED = 21,
    WCA_VISUAL_OWNER = 22,
    WCA_HOLOGRAPHIC = 23,
    WCA_EXCLUDED_FROM_DDA = 24,
    WCA_PASSIVEUPDATEMODE = 25,
    WCA_USEDARKMODECOLORS = 26,
    WCA_LAST = 27
};
// ============================================================================


struct WINDOWCOMPOSITIONATTRIBDATA {
    WINDOWCOMPOSITIONATTRIB Attrib;
    PVOID pvData;
    SIZE_T cbData;
};
// ============================================================================



// Undocumented exports, looked up at run time: a direct import of a missing ordinal would stop the loader.
// --- User32.dll ---
using fnSetWindowCompositionAttribute = BOOL(WINAPI *)(HWND hWnd, WINDOWCOMPOSITIONATTRIBDATA *data);
// --- UxTheme.dll, by ordinal (1809 17763) ---
using fnShouldAppsUseDarkMode = bool(WINAPI *)(); // ordinal 132
using fnAllowDarkModeForWindow = bool(WINAPI *)(HWND hWnd, bool allow); // ordinal 133
using fnAllowDarkModeForApp = bool(WINAPI *)(bool allow); // ordinal 135, before 1903 18362
using fnSetPreferredAppMode = PreferredAppMode(WINAPI *)(PreferredAppMode appMode); // ordinal 135, from 1903 18362
using fnFlushMenuThemes = void(WINAPI *)(); // ordinal 136
using fnRefreshImmersiveColorPolicyState = void(WINAPI *)(); // ordinal 104
using fnIsDarkModeAllowedForWindow = bool(WINAPI *)(HWND hWnd); // ordinal 137
using fnGetIsImmersiveColorUsingHighContrast = bool(WINAPI *)(IMMERSIVE_HC_CACHE_MODE mode); // ordinal 106
using fnOpenNcThemeData = HTHEME(WINAPI *)(HWND hWnd, LPCWSTR pszClassList); // ordinal 49

static fnSetWindowCompositionAttribute s_pfnSetWindowCompositionAttribute = nullptr;
static fnShouldAppsUseDarkMode s_pfnShouldAppsUseDarkMode = nullptr;
static fnAllowDarkModeForWindow s_pfnAllowDarkModeForWindow = nullptr;
static FARPROC s_pfnOrdinal135 = nullptr; // AllowDarkModeForApp or SetPreferredAppMode, by build
static fnFlushMenuThemes s_pfnFlushMenuThemes = nullptr;
static fnRefreshImmersiveColorPolicyState s_pfnRefreshImmersiveColorPolicyState = nullptr;
static fnIsDarkModeAllowedForWindow s_pfnIsDarkModeAllowedForWindow = nullptr;
static fnGetIsImmersiveColorUsingHighContrast s_pfnGetIsImmersiveColorUsingHighContrast = nullptr;
static fnOpenNcThemeData s_pfnOpenNcThemeData = nullptr;

// The ordinals are only valid from this build on; all of them must resolve.
static bool _LoadDarkModeApi(DWORD major, DWORD buildNumber)
{
    if (major < 10 || buildNumber < 17763) { // Win10 v1809
        return false;
    }
    HMODULE const hUser32 = GetModuleHandleW(L"user32.dll");
    HMODULE const hUxTheme = LoadLibraryExW(L"uxtheme.dll", nullptr, kSystemLibraryLoadFlags); // kept for the process lifetime
    if (!hUser32 || !hUxTheme) {
        return false;
    }
    auto const ordinal = [hUxTheme](WORD n) { return GetProcAddress(hUxTheme, MAKEINTRESOURCEA(n)); };
    s_pfnSetWindowCompositionAttribute = reinterpret_cast<fnSetWindowCompositionAttribute>(GetProcAddress(hUser32, "SetWindowCompositionAttribute"));
    s_pfnShouldAppsUseDarkMode = reinterpret_cast<fnShouldAppsUseDarkMode>(ordinal(132));
    s_pfnAllowDarkModeForWindow = reinterpret_cast<fnAllowDarkModeForWindow>(ordinal(133));
    s_pfnOrdinal135 = ordinal(135);
    s_pfnFlushMenuThemes = reinterpret_cast<fnFlushMenuThemes>(ordinal(136));
    s_pfnRefreshImmersiveColorPolicyState = reinterpret_cast<fnRefreshImmersiveColorPolicyState>(ordinal(104));
    s_pfnIsDarkModeAllowedForWindow = reinterpret_cast<fnIsDarkModeAllowedForWindow>(ordinal(137));
    s_pfnGetIsImmersiveColorUsingHighContrast = reinterpret_cast<fnGetIsImmersiveColorUsingHighContrast>(ordinal(106));
    s_pfnOpenNcThemeData = reinterpret_cast<fnOpenNcThemeData>(ordinal(49));
    return s_pfnSetWindowCompositionAttribute && s_pfnShouldAppsUseDarkMode && s_pfnAllowDarkModeForWindow && s_pfnOrdinal135 &&
           s_pfnFlushMenuThemes && s_pfnRefreshImmersiveColorPolicyState && s_pfnIsDarkModeAllowedForWindow &&
           s_pfnGetIsImmersiveColorUsingHighContrast && s_pfnOpenNcThemeData;
}
// ============================================================================

// Requires a successful _LoadDarkModeApi().
static void _AllowDarkModeForApp(bool allow)
{
    if (GetWindowsBuildNumber(nullptr, nullptr) < 18362) {
        reinterpret_cast<fnAllowDarkModeForApp>(s_pfnOrdinal135)(allow);
    } else {
        reinterpret_cast<fnSetPreferredAppMode>(s_pfnOrdinal135)(allow ? PreferredAppMode::AllowDark : PreferredAppMode::Default);
    }
}
// ============================================================================


bool IsHighContrast()
{
    HIGHCONTRASTW highContrast = { sizeof(HIGHCONTRASTW) };

    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(HIGHCONTRASTW), &highContrast, FALSE) ? (highContrast.dwFlags & HCF_HIGHCONTRASTON) : false;
}
// ============================================================================


static bool s_bDarkModeSupported = false;

bool IsDarkModeSupported()
{
    return s_bDarkModeSupported;
}
// ============================================================================


static bool s_UserSetDarkMode = false;

bool CheckDarkModeEnabled()
{
    return s_UserSetDarkMode && s_bDarkModeSupported && !IsHighContrast();
}
// ============================================================================


bool ShouldAppsUseDarkModeEx()
{
    return s_bDarkModeSupported ? (s_pfnShouldAppsUseDarkMode() && !IsHighContrast()) : false;
}
// ============================================================================


bool AllowDarkModeForWindowEx(HWND hWnd, bool allow)
{
    return s_bDarkModeSupported ? s_pfnAllowDarkModeForWindow(hWnd, allow) : false;
}
// ============================================================================


void AllowDarkModeForButtons(HWND hDlg, bool allow, std::initializer_list<int> buttonIds)
{
    for (int const buttonId : buttonIds) {
        HWND const hBtn = GetDlgItem(hDlg, buttonId);
        if (!hBtn) {
            continue;
        }
        AllowDarkModeForWindowEx(hBtn, allow);
        SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
    }
}
// ============================================================================


void RefreshTitleBarThemeColor(HWND hWnd)
{
    if (!s_bDarkModeSupported) {
        return;
    }

    BOOL dark = FALSE;
    if (s_pfnIsDarkModeAllowedForWindow(hWnd) &&
            s_pfnShouldAppsUseDarkMode() &&
            !IsHighContrast()) {
        dark = TRUE;
    }
#if USE_DWMAPI
    if (SUCCEEDED(DwmSetWindowAttribute(hWnd, 20, &dark, sizeof(dark)))) {
        return;
    }
    DwmSetWindowAttribute(hWnd, 19, &dark, sizeof(dark));
#else  // USE_DWMAPI
    DWORD const buildNum = GetWindowsBuildNumber(nullptr, nullptr);
    if (buildNum < 18362) {
        SetPropW(hWnd, L"UseImmersiveDarkModeColors", reinterpret_cast<HANDLE>(static_cast<INT_PTR>(dark)));
    } else {
        WINDOWCOMPOSITIONATTRIBDATA data = { WCA_USEDARKMODECOLORS, &dark, sizeof(dark) };
        s_pfnSetWindowCompositionAttribute(hWnd, &data);
    }
#endif // USE_DWMAPI
}
// ============================================================================


bool IsColorSchemeChangeMessage(LPARAM lParam)
{
    bool is = false;
    if (s_bDarkModeSupported) {
        if (lParam && CompareStringOrdinal(reinterpret_cast<LPCWCH>(lParam), -1, L"ImmersiveColorSet", -1, TRUE) == CSTR_EQUAL) {
            s_pfnRefreshImmersiveColorPolicyState();
            is = true;
        }
        s_pfnGetIsImmersiveColorUsingHighContrast(IMMERSIVE_HC_CACHE_MODE::IHCM_REFRESH);
    }
    return is;
}
// ============================================================================


bool IsColorSchemeChangeMessageMsg(UINT message, LPARAM lParam)
{
    return (message == WM_SETTINGCHANGE) ? IsColorSchemeChangeMessage(lParam) : false;
}
// ============================================================================


void AllowDarkModeForAppEx(bool allow)
{
    if (s_bDarkModeSupported) {
        _AllowDarkModeForApp(allow);
    }
}
// ============================================================================


static void FixDarkScrollBar(bool bDarkMode)
{
    HMODULE hComctl = LoadLibraryExW(L"comctl32.dll", nullptr, kSystemLibraryLoadFlags);
    if (hComctl) {
        auto addr = FindDelayLoadThunkInModule(hComctl, "uxtheme.dll", 49); // OpenNcThemeData
        if (addr) {
            DWORD oldProtect = 0;
            if (VirtualProtect(addr, sizeof(IMAGE_THUNK_DATA), PAGE_READWRITE, &oldProtect)) {
                auto MyOpenThemeData = [](HWND hWnd, LPCWSTR classList) -> HTHEME {
                    if (wcscmp(classList, L"ScrollBar") == 0)
                    {
                        hWnd = nullptr;
                        classList = L"Explorer::ScrollBar";
                    }
                    return s_pfnOpenNcThemeData(hWnd, classList);
                };
                if (bDarkMode) {
                    addr->u1.Function = reinterpret_cast<ULONG_PTR>(static_cast<fnOpenNcThemeData>(MyOpenThemeData));
                } else {
                    addr->u1.Function = reinterpret_cast<ULONG_PTR>(s_pfnOpenNcThemeData);
                }
                VirtualProtect(addr, sizeof(IMAGE_THUNK_DATA), oldProtect, &oldProtect);
            }
        }
        FreeLibrary(hComctl);
    }
}
// ============================================================================


void SetDarkMode(bool bEnableDarkMode)
{
    s_UserSetDarkMode = bEnableDarkMode;

    DWORD major = 0;
    DWORD const buildNumber = GetWindowsBuildNumber(&major, nullptr);
    if (buildNumber) {
        static bool const s_bApiLoaded = _LoadDarkModeApi(major, buildNumber);
        if (s_bApiLoaded) {

            _AllowDarkModeForApp(s_UserSetDarkMode);

            s_pfnRefreshImmersiveColorPolicyState();

            s_bDarkModeSupported = s_pfnShouldAppsUseDarkMode() && !IsHighContrast(); // (!) after RefreshImmersiveColorPolicyState()

            s_pfnFlushMenuThemes();

            FixDarkScrollBar(s_UserSetDarkMode);
        }
    }
}
// ============================================================================

#else // NO DarkMode support

void SetDarkMode(bool bEnableDarkMode)
{
    (void)(bEnableDarkMode);
}

#endif

void ReleaseDarkMode() { }

// ============================================================================


#if FALSE
//=============================================================================
//
//  OwnerDrawItem() - Handles WM_DRAWITEM
//  https://docs.microsoft.com/en-us/windows/win32/controls/status-bars#owner-drawn-status-bars
//
extern "C" LRESULT OwnerDrawTextItem(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    (void)(hwnd);
    (void)(wParam); // sender control

    const DRAWITEMSTRUCT *const pDIS = static_cast<const DRAWITEMSTRUCT *const>(lParam);

    //UINT const ctlId = pDIS->CtlID;
    //int const partId = (int)pDIS->itemID;
    //int const stateId = (int)pDIS->itemState;
    //LPCWSTR const data = (LPCWSTR)(pDIS->itemData);

    //~PAINTSTRUCT ps;
    //~BeginPaint(hWndItem, &ps); ~ not needed on WM_DRAWITEM

    HDC const hdc = pDIS->hDC;

#ifdef D_NP3_WIN10_DARK_MODE
    //HTHEME const hTheme = OpenThemeData(hWndSB, L"BUTTON");
    //if (hTheme) {
    SetBkColor(hdc, UseDarkMode() ? Settings2.DarkModeBkgColor : GetSysColor(COLOR_BTNFACE));
    //DrawEdge(hdc, &rc, EDGE_RAISED, BF_RECT);
    //DrawThemeEdge(hTheme, hdc, partId, stateId, &rc, EDGE_RAISED, BF_RECT, NULL);
    SetTextColor(hdc, UseDarkMode() ? Settings2.DarkModeTxtColor : GetSysColor(COLOR_BTNTEXT));
    //  CloseThemeData(hTheme);
    //}
#else
    SetBkColor(hdc, GetSysColor(COLOR_BTNFACE));
    SetTextColor(hdc, GetSysColor(COLOR_BTNTEXT));
#endif

    WCHAR text[256] = { L'\0' };
    HWND const hWndItem = pDIS->hwndItem;
    int const len = static_cast<int>(SendMessage(hWndItem, WM_GETTEXT, ARRAYSIZE(text), static_cast<LPARAM>(text)));

    RECT rc = pDIS->rcItem;
    ExtTextOut(hdc, rc.left + 2, rc.top + 2, ETO_OPAQUE | ETO_NUMERICSLOCAL, &rc, text, len, nullptr);

    //~EndPaint(hWndItem, &ps);
    return TRUE;
}
// ============================================================================
#endif

#if FALSE
//=============================================================================
//
//  OwnerDrawItem() - Handles WM_DRAWITEM
//  https://docs.microsoft.com/en-us/windows/win32/controls/status-bars#owner-drawn-status-bars
//
extern "C" LRESULT OwnerDrawTextItem(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    (void)(hwnd);
    (void)(wParam); // sender control

    const DRAWITEMSTRUCT *const pDIS = static_cast<const DRAWITEMSTRUCT *const>(lParam);

    //UINT const ctlId = pDIS->CtlID;
    //LPCWSTR const data = (LPCWSTR)(pDIS->itemData);

    //~PAINTSTRUCT ps;
    //~BeginPaint(hWndItem, &ps); ~ not needed on WM_DRAWITEM

    HWND const hwndButton = pDIS->hwndItem;
    HTHEME const hTheme = OpenThemeData(hwndButton, L"Button");
    if (hTheme) {
        RECT rc;
        GetWindowRect(hwndButton, &rc);

        HDC const hdc = pDIS->hDC;
        int const partId = BS_AUTORADIOBUTTON; // (int)pDIS->partID;
        int const stateId = BST_UNCHECKED;     // (int)pDIS->itemState;
        HRESULT hr = DrawThemeBackground(hTheme, hdc, partId, stateId, &rc, 0);
        RECT rcContent = {};
        if (SUCCEEDED(hr)) {
            hr = GetThemeBackgroundContentRect(hTheme, hdc, partId, stateId, &rc, &rcContent);
        }
        if (SUCCEEDED(hr)) {
            WCHAR szButtonText[255];
            int const len = GetWindowText(hwndButton, szButtonText, ARRAYSIZE(szButtonText));
            hr = DrawThemeText(hTheme, hdc, partId, stateId, szButtonText, len, DT_LEFT | DT_VCENTER | DT_SINGLELINE, 0, &rcContent);
        }
        CloseThemeData(hTheme);
        //~EndPaint(hWndItem, &ps);
        return SUCCEEDED(hr);
    }
    //~EndPaint(hWndItem, &ps);
    return FALSE;
}
// ============================================================================
#endif

