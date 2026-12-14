// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Dialogs.cpp                                                                 *
*   Notepad3 dialog boxes implementation                                      *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include "Helpers.h"

#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <shlobj.h>

#include <cassert>
#include <cstring>

#include <string>
#include <vector>

#include "tinyexprcpp/np3tinyexpr.h"
#include "Resample.h"

#pragma warning( push )
#pragma warning( disable : 4201) // union/struct w/o name
#include <richedit.h>
#pragma warning( pop )


#include "VersionEx.h"
#include "PathLib.h"
#include "Dlapi.h"
#include "Encoding.h"
#include "Styles.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"
#include "Dialogs.h"

//=============================================================================

#define OIC_SAMPLE          32512
#define OIC_HAND            32513
#define OIC_QUES            32514
#define OIC_BANG            32515
#define OIC_NOTE            32516
#define OIC_WINLOGO         32517
#define OIC_WARNING         OIC_BANG
#define OIC_ERROR           OIC_HAND
#define OIC_INFORMATION     OIC_NOTE
#define OIC_SHIELD          32518


#ifndef TMT_MSGBOXFONT
#define TMT_MSGBOXFONT 805
#endif

//=============================================================================
//
//  GetParentOrDesktop()
//
HWND GetParentOrDesktop(HWND hDlg)
{
    if (!hDlg) {
        return GetDesktopWindow();
    }
    HWND const hParent = GetParent(hDlg);
    return hParent ? hParent : GetDesktopWindow();
}


//=============================================================================
//
//  _InfoBoxLngDlgProc()
//
//

struct INFOBOXLNG {
    UINT    uType;
    LPCWSTR lpstrMessage;
    LPWSTR  lpstrSetting;
    bool    bDisableCheckBox;
};
using LPINFOBOXLNG = INFOBOXLNG*;

// Map (MB_TYPEMASK | MB_DEFMASK) → control ID of the requested default button per InfoBox dialog template (IDD_MUI_INFOBOX..INFOBOX7). Returns 0 for unmapped styles (e.g. MB_FILECHANGEDNOTIFY) so the caller can fall back to the template's resource default.
static int _InfoBoxLng_GetDefaultBtnId(UINT uType)
{
    UINT const btnType = uType & MB_TYPEMASK;
    UINT const defBtn  = uType & MB_DEFMASK;

    switch (btnType) {
    case MB_OK:
        return IDOK;
    case MB_YESNO:
        return (defBtn == MB_DEFBUTTON2) ? IDNO : IDYES;
    case MB_OKCANCEL:
        return (defBtn == MB_DEFBUTTON2) ? IDCANCEL : IDOK;
    case MB_YESNOCANCEL:
        switch (defBtn) {
        case MB_DEFBUTTON2: return IDNO;
        case MB_DEFBUTTON3: return IDCANCEL;
        default:            return IDOK; // template uses IDOK for "Yes"
        }
    case MB_RETRYCANCEL:
        return (defBtn == MB_DEFBUTTON2) ? IDCANCEL : IDRETRY;
    case MB_ABORTRETRYIGNORE:
        switch (defBtn) {
        case MB_DEFBUTTON2: return IDRETRY;
        case MB_DEFBUTTON3: return IDIGNORE;
        default:            return IDABORT;
        }
    case MB_CANCELTRYCONTINUE:
        switch (defBtn) {
        case MB_DEFBUTTON2: return IDRETRY; // template uses IDRETRY for "Try Again"
        case MB_DEFBUTTON3: return IDCONTINUE;
        default:            return IDCANCEL;
        }
    default:
        return 0;
    }
}

static INT_PTR CALLBACK _InfoBoxLngDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static HICON   hBoxIcon = nullptr;
    static UINT dpi = USER_DEFAULT_SCREEN_DPI;

    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        auto const lpMsgBox = reinterpret_cast<LPINFOBOXLNG>(lParam);

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            for (int btn = IDOK; btn <= IDCONTINUE; ++btn) {
                HWND const hBtn = GetDlgItem(hwnd, btn);
                if (hBtn) {
                    SetExplorerTheme(hBtn);
                }
            }
            SetWindowTheme(GetDlgItem(hwnd, IDC_INFOBOXCHECK), L"", L"");
        }
#endif

        switch (lpMsgBox->uType & MB_ICONMASK) {
        case MB_ICONQUESTION:
            hBoxIcon = Globals.hIconMsgQuest;
            break;
        case MB_ICONWARNING:  // = MB_ICONEXCLAMATION
            hBoxIcon = Globals.hIconMsgWarn;
            break;
        case MB_ICONERROR:  // = MB_ICONSTOP, MB_ICONHAND
            hBoxIcon = Globals.hIconMsgError;
            break;
        case MB_ICONSHIELD:
            hBoxIcon = Globals.hIconMsgShield;
            break;
        case MB_USERICON:
            hBoxIcon = Globals.hIconMsgUser;
            break;
        case MB_ICONINFORMATION:  // = MB_ICONASTERISK
        default:
            hBoxIcon = Globals.hIconMsgInfo;
            break;
        }

        dpi = Scintilla_GetWindowDPI(hwnd);
        int const scxb = Scintilla_GetSystemMetricsForDpi(SM_CXICON, dpi);
        int const scyb = Scintilla_GetSystemMetricsForDpi(SM_CYICON, dpi);

        HBITMAP const hIconBmp = ResampleIconToBitmap(hwnd, hBoxIcon, scxb, scyb);
        if (hIconBmp) {
            SetBitmapControl(hwnd, IDC_INFOBOXICON, hIconBmp);
        }

        //UINT const tabStopDist[3] = { 4, 4, 8 };
        //SendMessage(GetDlgItem(hwnd, IDC_INFOBOXTEXT), EM_SETTABSTOPS, 3, (LPARAM)tabStopDist);

        // --- Dynamic dialog sizing ---
        // Unified path for single- and multi-line messages: naturalWidth is the widest extent
        // honouring authored \n breaks (no wrap), and the aspect-ratio loop grows the wrap
        // width up to that ceiling. Authored \n's keep multi-line shape; long lines without
        // internal breaks word-wrap to a balanced ~3:1 aspect instead of stretching to the
        // screen budget.
        // Always inserts ~one line of breathing room between message text and buttons; reclaims
        // that band when the checkbox is hidden and the template puts it between text and buttons.
        {
            HWND const hWndText = GetDlgItem(hwnd, IDC_INFOBOXTEXT);

            RECT rcText;
            GetWindowRect(hWndText, &rcText);
            MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&rcText), 2);
            int const origTextWidth  = rcText.right - rcText.left;
            int const origTextHeight = rcText.bottom - rcText.top;
            int const textBottomY    = rcText.top + origTextHeight;

            RECT rcDlg;
            GetWindowRect(hwnd, &rcDlg);
            int const origDlgWidth  = rcDlg.right - rcDlg.left;
            int const origDlgHeight = rcDlg.bottom - rcDlg.top;

            RECT rcWork;
            SystemParametersInfo(SPI_GETWORKAREA, 0, &rcWork, 0);
            int const maxDlgWidth  = MulDiv(rcWork.right - rcWork.left, 70, 100);
            int const maxDlgHeight = MulDiv(rcWork.bottom - rcWork.top, 70, 100);
            int const maxTextWidth = origTextWidth + std::max<int>(0, maxDlgWidth - origDlgWidth);

            HDC hdc = GetDC(hWndText);
            auto hFont = reinterpret_cast<HFONT>(SendMessage(hWndText, WM_GETFONT, 0, 0));
            auto hOldFont = static_cast<HFONT>(SelectObject(hdc, hFont));

            // Font line height — used by the descender floor, growStep, and safety margin.
            int lineHeight = 0;
            {
                RECT rcLh = { 0, 0, 0, 0 };
                DrawText(hdc, L"Mg", -1, &rcLh, DT_CALCRECT | DT_NOPREFIX | DT_SINGLELINE);
                lineHeight = (rcLh.bottom > 0) ? rcLh.bottom : 14;
            }

            // naturalWidth: widest authored line. No DT_SINGLELINE (would collapse \n into one
            // huge synthetic line) and no DT_WORDBREAK — only \n acts as a break here, so
            // .right is the longest unbroken line in the source text.
            int naturalWidth = 0;
            {
                RECT rcNat = { 0, 0, 0, 0 };
                DrawText(hdc, lpMsgBox->lpstrMessage, -1, &rcNat,
                         DT_CALCRECT | DT_NOPREFIX | DT_EXPANDTABS);
                naturalWidth = rcNat.right;
            }

            // Wrapped baseline at template width (DT_WORDBREAK respects \n AND wraps long lines).
            int targetWidth = origTextWidth;
            int targetHeight = 0;
            {
                RECT rcCalc = { 0, 0, targetWidth, 0 };
                DrawText(hdc, lpMsgBox->lpstrMessage, -1, &rcCalc,
                         DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS | DT_NOPREFIX | DT_EDITCONTROL);
                targetHeight = rcCalc.bottom;
            }

            // Grow width in steps until aspect ≈ 3:1 or limits hit. naturalWidth caps growth:
            // there's no benefit going wider than the widest unbroken authored line.
            int const growStep = std::max<int>(origTextWidth / 4, lineHeight * 2);
            while (targetWidth < maxTextWidth && targetWidth < naturalWidth &&
                   (targetHeight * 3) > targetWidth) {
                int newWidth = targetWidth + growStep;
                if (newWidth > maxTextWidth) newWidth = maxTextWidth;
                if (newWidth > naturalWidth) newWidth = naturalWidth;
                if (newWidth <= targetWidth) break;
                targetWidth = newWidth;
                RECT rcCalc = { 0, 0, targetWidth, 0 };
                DrawText(hdc, lpMsgBox->lpstrMessage, -1, &rcCalc,
                         DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS | DT_NOPREFIX | DT_EDITCONTROL);
                targetHeight = rcCalc.bottom;
            }

            // SS_EDITCONTROL has a small internal margin and DT_CALCRECT can under-count tab
            // expansion vs the rendered control by a pixel or two per wrapped line. Half a line
            // of vertical safety absorbs the cumulative drift on long messages.
            targetHeight += lineHeight / 2;

            SelectObject(hdc, hOldFont);
            ReleaseDC(hWndText, hdc);

            // Allow the text region to shrink, but keep at least ~1.25 line heights so descenders aren't clipped.
            int const minTextHeight = lineHeight + lineHeight / 4;
            if (targetHeight < minTextHeight) {
                targetHeight = minTextHeight;
            }

            int deltaX = targetWidth  - origTextWidth;
            int deltaY = targetHeight - origTextHeight;

            int extraGap = lineHeight; // one blank line between text and buttons

            // Probe template positions of buttons and checkbox so we can detect
            // INFOBOX4-style layouts where the checkbox sits between text and buttons,
            // and reclaim that band when the checkbox is hidden.
            int const buttonIDs[] = { IDOK, IDYES, IDNO, IDCANCEL, IDABORT, IDRETRY,
                                      IDIGNORE, IDTRYAGAIN, IDCONTINUE, IDCLOSE };
            int buttonTopTpl = INT_MAX;
            for (auto const buttonId : buttonIDs) {
                HWND const h = GetDlgItem(hwnd, buttonId);
                if (h) {
                    RECT r;
                    GetWindowRect(h, &r);
                    MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&r), 2);
                    if (r.top < buttonTopTpl) buttonTopTpl = r.top;
                }
            }

            int checkboxTopTpl = INT_MAX, checkboxBottomTpl = INT_MAX;
            HWND const hChkProbe = GetDlgItem(hwnd, IDC_INFOBOXCHECK);
            if (hChkProbe) {
                RECT r;
                GetWindowRect(hChkProbe, &r);
                MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&r), 2);
                checkboxTopTpl    = r.top;
                checkboxBottomTpl = r.bottom;
            }

            bool const checkboxInGapZone = (buttonTopTpl != INT_MAX) &&
                                           (checkboxTopTpl    >  textBottomY) &&
                                           (checkboxBottomTpl <= buttonTopTpl);
            // Reclaim the whole template band: the buttons' shift adds extraGap back, leaving one blank line.
            int vReclaim = 0;
            if (lpMsgBox->bDisableCheckBox && checkboxInGapZone) {
                vReclaim = buttonTopTpl - textBottomY;
            }

            if (origDlgWidth + deltaX > maxDlgWidth) {
                deltaX = maxDlgWidth - origDlgWidth;
            }
            int netExtra = extraGap - vReclaim;
            if (origDlgHeight + deltaY + netExtra > maxDlgHeight) {
                int overflow = (origDlgHeight + deltaY + netExtra) - maxDlgHeight;
                int const gapShrink = std::min<int>(overflow, extraGap);
                extraGap -= gapShrink;
                overflow -= gapShrink;
                if (overflow > 0) {
                    deltaY -= overflow;
                }
                netExtra = extraGap - vReclaim;
            }

            // Resize text region.
            SetWindowPos(hWndText, nullptr, 0, 0,
                         origTextWidth  + deltaX,
                         origTextHeight + deltaY,
                         SWP_NOMOVE | SWP_NOZORDER);

            // Buttons: shift right by deltaX (right-anchored), and down by
            // (deltaY + extraGap - vReclaim) for any control whose template top is
            // at or below the text region (controls above the text bottom keep deltaY only).
            for (auto const buttonId : buttonIDs) {
                HWND const hCtl = GetDlgItem(hwnd, buttonId);
                if (hCtl) {
                    RECT rc;
                    GetWindowRect(hCtl, &rc);
                    MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&rc), 2);
                    int const yShift = (rc.top >= textBottomY)
                                           ? (deltaY + extraGap - vReclaim)
                                           : deltaY;
                    SetWindowPos(hCtl, nullptr, rc.left + deltaX, rc.top + yShift, 0, 0,
                                 SWP_NOSIZE | SWP_NOZORDER);
                }
            }
            // Checkbox: left-anchored. Skip when hidden — vReclaim already collapsed its band.
            if (!lpMsgBox->bDisableCheckBox) {
                HWND const hChk = GetDlgItem(hwnd, IDC_INFOBOXCHECK);
                if (hChk) {
                    RECT rc;
                    GetWindowRect(hChk, &rc);
                    MapWindowPoints(HWND_DESKTOP, hwnd, reinterpret_cast<LPPOINT>(&rc), 2);
                    int const yShift = (rc.top >= textBottomY)
                                           ? (deltaY + extraGap - vReclaim)
                                           : deltaY;
                    SetWindowPos(hChk, nullptr, rc.left, rc.top + yShift, 0, 0,
                                 SWP_NOSIZE | SWP_NOZORDER);
                }
            }

            SetWindowPos(hwnd, nullptr, 0, 0,
                         origDlgWidth  + deltaX,
                         origDlgHeight + deltaY + netExtra,
                         SWP_NOMOVE | SWP_NOZORDER);
        }

        SetDlgItemText(hwnd, IDC_INFOBOXTEXT, lpMsgBox->lpstrMessage);

        if (lpMsgBox->bDisableCheckBox) {
            DialogEnableControl(hwnd, IDC_INFOBOXCHECK, false);
            ShowWindow(GetDlgItem(hwnd, IDC_INFOBOXCHECK), SW_HIDE);
        }

        CenterDlgInParent(hwnd, true);
        AttentionBeep(lpMsgBox->uType);

        // Custom dialog templates don't honor MB_DEFBUTTON* automatically: DM_SETDEFID relocates the BS_DEFPUSHBUTTON border + Enter target
        // SetFocus moves keyboard focus. Helper maps (style, defbutton) → control ID
        // returns 0 for unknown styles so we fall through to the template's resource default.
        int const defFocusId = _InfoBoxLng_GetDefaultBtnId(lpMsgBox->uType);
        if (defFocusId) {
            HWND const hDefBtn = GetDlgItem(hwnd, defFocusId);
            if (hDefBtn) {
                SendMessage(hwnd, DM_SETDEFID, static_cast<WPARAM>(defFocusId), 0);
                SetFocus(hDefBtn);
                return FALSE;
            }
        }
    }
    return TRUE;


    case WM_DPICHANGED: {
        dpi = LOWORD(wParam);
        int const scxb = Scintilla_GetSystemMetricsForDpi(SM_CXICON, dpi);
        int const scyb = Scintilla_GetSystemMetricsForDpi(SM_CYICON, dpi);
        HBITMAP const hIconBmp = ResampleIconToBitmap(hwnd, hBoxIcon, scxb, scyb);
        if (hIconBmp) {
            SetBitmapControl(hwnd, IDC_INFOBOXICON, hIconBmp);
        }
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
    }
    return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, LOWORD(IDCLOSE));
        break;

    case WM_DESTROY:
        SetBitmapControl(hwnd, IDC_INFOBOXICON, nullptr);
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            for (int btn = IDOK; btn <= IDCONTINUE; ++btn) {
                HWND const hBtn = GetDlgItem(hwnd, btn);
                if (hBtn) {
                    AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                    SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
                }
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND: {
        auto const lpMsgBox = reinterpret_cast<LPINFOBOXLNG>(GetWindowLongPtr(hwnd, DWLP_USER));
        switch (LOWORD(wParam)) {
        // Persistable button set (WRITE side) — must agree with InfoBoxLng() READ switch and IDC_INFOBOXCHECK ENABLE list
        // divergence yields "saved but never replayed" answers.
        case IDYES:
        case IDNO:
        case IDOK:
        case IDRETRY:
        case IDTRYAGAIN:
        case IDIGNORE:
        case IDCONTINUE:
            if (IsButtonChecked(hwnd, IDC_INFOBOXCHECK) && StrIsNotEmpty(lpMsgBox->lpstrSetting) && Globals.bCanSaveIniFile) {
                IniFileSetLong(Paths.IniFile.c_str(), Constants.SectionSuppressedMessages, lpMsgBox->lpstrSetting, LOWORD(wParam));
            }
            [[fallthrough]]; // buttons to be disabled
        case IDABORT:
        case IDCLOSE:
        case IDCANCEL:
            EndDialog(hwnd, LOWORD(wParam));
            break;

        case IDC_INFOBOXCHECK: {
            // Persistable button set (ENABLE side) — disable only non-persistable controls
            // so the user picks an answer the WRITE/READ sides round-trip.
            // No WM_NEXTDLGCTL: moving focus onto a pushbutton would override DM_SETDEFID's
            // visual default border. Leaving focus on the checkbox preserves it.
            bool const isChecked = IsButtonChecked(hwnd, IDC_INFOBOXCHECK);
            DialogEnableControl(hwnd, IDABORT, !isChecked);
            DialogEnableControl(hwnd, IDCLOSE, !isChecked);
            DialogEnableControl(hwnd, IDCANCEL, !isChecked);
        }
        break;

        default:
            break;
        }
    }
    return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  InfoBoxLng()
//
//

LONG InfoBoxLng(UINT uType, LPCWSTR lpstrSetting, UINT uidMsg, ...)
{
    int const iMode = StrIsEmpty(lpstrSetting) ? 0 : IniFileGetLong(Paths.IniFile.c_str(), Constants.SectionSuppressedMessages, lpstrSetting, 0);

    if (Settings.DialogsLayoutRTL) {
        uType |= MB_RTLREADING;
    }

    // Persistable button set (READ side) — must include every value the WM_COMMAND WRITE list can store
    // saved values not listed here fall into `default:` and are silently deleted on next call.
    switch (iMode) {
    case IDOK:
    case IDYES:
    case IDNO:
    case IDRETRY:
    case IDTRYAGAIN:
    case IDIGNORE:
    case IDCONTINUE:
        return MAKELONG(iMode, iMode);

    case 0:
    // no entry found
    case -1:
        // disable "Don't display again" check-box
        break;

    default:
        if (Globals.bCanSaveIniFile) {
            IniFileDelete(Paths.IniFile.c_str(), Constants.SectionSuppressedMessages, lpstrSetting, false);
        }
        break;
    }

    constexpr int INFOBOX_MSG_BUFFER = 4096; // accommodates long help/error strings; LARGE_BUFFER (512) was truncating
    WCHAR wchMessage[INFOBOX_MSG_BUFFER];
    if (!GetLngString(uidMsg, wchMessage, COUNTOF(wchMessage))) {
        return MAKELONG(0, iMode);
    }

    INFOBOXLNG msgBox = { 0 };
    msgBox.uType = uType;
    std::wstring message(COUNTOF(wchMessage), L'\0');
    msgBox.lpstrMessage = message.c_str();

    // Use va_list (not the &uidMsg+1 stack-walk hack): on Windows ARM64 the first 8
    // varargs are in registers X0–X7, not at &uidMsg+1, so the old code read garbage and
    // typically fell through to the no-args branch — leaving literal "%s" in the message.
    va_list args = nullptr;
    va_start(args, uidMsg);
    StringCchVPrintfW(message.data(), COUNTOF(wchMessage), wchMessage, args);
    va_end(args);

    bool bLastError = false;
    switch (uidMsg) {
    case IDS_MUI_ERR_LOADFILE:
    case IDS_MUI_ERR_SAVEFILE:
    case IDS_MUI_CREATEINI_FAIL:
    case IDS_MUI_WRITEINI_FAIL:
    case IDS_MUI_EXPORT_FAIL:
    case IDS_MUI_ERR_ELEVATED_RIGHTS:
    case IDS_MUI_FILELOCK_ERROR:
        bLastError = true;
        break;
    default:
        //bLastError = false;
        break;
    }

    if (bLastError) {
        LPVOID lpMsgBuf = nullptr;
        if (Globals.dwLastError != ERROR_SUCCESS) {
            FormatMessage(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                Globals.dwLastError,
                GetLangIdByLocaleName(Globals.CurrentLngLocaleName),
                reinterpret_cast<LPWSTR>(&lpMsgBuf), 0,
                nullptr);

            Globals.dwLastError = ERROR_SUCCESS; // reset;
        }

        if (lpMsgBuf) {
            StringCchCat(message.data(), COUNTOF(wchMessage), L"\n\n");
            StringCchCat(message.data(), COUNTOF(wchMessage), static_cast<LPCWSTR>(lpMsgBuf));
            LocalFree(lpMsgBuf);
            lpMsgBuf = nullptr;
        }

        WCHAR const wcht = *CharPrev(message.c_str(), StrEndW(message.c_str(), COUNTOF(wchMessage)));
        if (IsCharAlphaNumeric(wcht) || wcht == '"' || wcht == '\'') {
            StringCchCat(message.data(), COUNTOF(wchMessage), L".");
        }
    }

    msgBox.lpstrSetting = const_cast<LPWSTR>(lpstrSetting);
    msgBox.bDisableCheckBox = (!Globals.bCanSaveIniFile || StrIsEmpty(lpstrSetting) || (iMode < 0)) ? true : false;

    int idDlg = IDD_MUI_INFOBOX;

    switch (uType & MB_TYPEMASK) {

    case MB_OK:    // one push button : OK. This is the default.
        idDlg = IDD_MUI_INFOBOX;
        break;

    case MB_YESNO: // contains two push buttons : Yes and No.
        idDlg = IDD_MUI_INFOBOX2;
        break;

    case MB_OKCANCEL:  // contains two push buttons : OK and Cancel.
        idDlg = IDD_MUI_INFOBOX3;
        break;

    case MB_YESNOCANCEL:  // contains three push buttons : Yes, No, and Cancel.
        idDlg = IDD_MUI_INFOBOX4;
        break;

    case MB_RETRYCANCEL:  // contains two push buttons : Retry and Cancel.
        idDlg = IDD_MUI_INFOBOX5;
        break;

    case MB_ABORTRETRYIGNORE:   // three push buttons : Abort, Retry, and Ignore.
        idDlg = IDD_MUI_INFOBOX6;
        break;
    // Use this message box type instead of MB_ABORTRETRYIGNORE.
    case MB_CANCELTRYCONTINUE:  // three push buttons : Cancel, Try Again, Continue.
        idDlg = IDD_MUI_INFOBOX7;
        break;

    case MB_FILECHANGEDNOTIFY:
        idDlg = IDD_MUI_INFOBOX_FILECHANGED;
        break;
    
    default:
        idDlg = IDD_MUI_INFOBOX;
        break;
    }

    HWND focus = GetFocus();
    HWND hwnd = focus ? focus : Globals.hwndMain;

    INT_PTR const answer = ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(idDlg), hwnd, _InfoBoxLngDlgProc, reinterpret_cast<LPARAM>(&msgBox));
    return MAKELONG(answer, iMode);
}


//=============================================================================
//
//  InfoBoxLastError()
//
DWORD InfoBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID)
{
    if (!dwErrID) {
        dwErrID = GetLastError();
    }

    LPVOID lpMsgBuf = nullptr;
    FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        dwErrID,
        GetLangIdByLocaleName(Globals.CurrentLngLocaleName),
        reinterpret_cast<LPWSTR>(&lpMsgBuf),
        0, nullptr);

    if (lpMsgBuf) {
        size_t const len = StringCchLenW(static_cast<LPCWSTR>(lpMsgBuf), 0) + StringCchLenW(lpszMessage, 0) + 160;
        auto const lpDisplayBuf = static_cast<LPWSTR>(AllocMem(len * sizeof(WCHAR), HEAP_ZERO_MEMORY));

        if (lpDisplayBuf) {
            WCHAR msgFormat[128] = { L'\0' };
            GetLngString(IDS_MUI_ERR_DLG_FORMAT, msgFormat, COUNTOF(msgFormat));
            StringCchPrintf(lpDisplayBuf, len, msgFormat, lpszMessage, static_cast<LPCWSTR>(lpMsgBuf), dwErrID);

            INFOBOXLNG msgBox = { 0 };
            msgBox.uType = MB_OK | MB_ICONERROR | (Settings.DialogsLayoutRTL ? MB_RTLREADING : 0);
            msgBox.lpstrMessage = lpDisplayBuf;
            msgBox.lpstrSetting = nullptr;
            msgBox.bDisableCheckBox = true;

            HWND const focus = GetFocus();
            HWND const hwnd = focus ? focus : Globals.hwndMain;
            ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_INFOBOX),
                                 hwnd, _InfoBoxLngDlgProc, reinterpret_cast<LPARAM>(&msgBox));
            FreeMem(lpDisplayBuf);
        }
        LocalFree(lpMsgBuf);
    }
    return dwErrID;
}


/*

  MinimizeToTray - Copyright 2000 Matthew Ellis <m.t.ellis@bigfoot.com>

  Changes made by flo:
   - Commented out: #include "stdafx.h"
   - Moved variable declaration: APPBARDATA appBarData;

*/

// MinimizeToTray
//
// A couple of routines to show how to make it produce a custom caption
// animation to make it look like we are minimizing to and maximizing
// from the system tray
//
// These routines are public domain, but it would be nice if you dropped
// me a line if you use them!
//
// 1.0 29.06.2000 Initial version
// 1.1 01.07.2000 The window retains it's place in the Z-order of windows
//     when minimized/hidden. This means that when restored/shown, it doen't
//     always appear as the foreground window unless we call SetForegroundWindow
//
// Copyright 2000 Matthew Ellis <m.t.ellis@bigfoot.com>
/*#include "stdafx.h"*/

// Odd. VC++6 winuser.h has IDANI_CAPTION defined (as well as IDANI_OPEN and
// IDANI_CLOSE), but the Platform SDK only has IDANI_OPEN...

// I don't know what IDANI_OPEN or IDANI_CLOSE do. Trying them in this code
// produces nothing. Perhaps they were intended for window opening and closing
// like the MAC provides...
#ifndef IDANI_OPEN
#define IDANI_OPEN 1
#endif
#ifndef IDANI_CLOSE
#define IDANI_CLOSE 2
#endif
#ifndef IDANI_CAPTION
#define IDANI_CAPTION 3
#endif

#define DEFAULT_RECT_WIDTH 150
#define DEFAULT_RECT_HEIGHT 30

// Returns the rect of where we think the system tray is. This will work for
// all current versions of the shell. If explorer isn't running, we try our
// best to work with a 3rd party shell. If we still can't find anything, we
// return a rect in the lower right hand corner of the screen
static bool GetTrayWndRect(LPRECT lpTrayRect) {
    APPBARDATA appBarData;
    // First, we'll use a quick hack method. We know that the taskbar is a window
    // of class Shell_TrayWnd, and the status tray is a child of this of class
    // TrayNotifyWnd. This provides us a window rect to minimize to. Note, however,
    // that this is not guaranteed to work on future versions of the shell. If we
    // use this method, make sure we have a backup!
    HWND hShellTrayWnd = FindWindowEx(nullptr, nullptr, TEXT("Shell_TrayWnd"), nullptr);
    if (hShellTrayWnd) {
        HWND hTrayNotifyWnd = FindWindowEx(hShellTrayWnd, nullptr, TEXT("TrayNotifyWnd"), nullptr);
        if (hTrayNotifyWnd) {
            GetWindowRect(hTrayNotifyWnd, lpTrayRect);
            return true;
        }
    }

    // OK, we failed to get the rect from the quick hack. Either explorer isn't
    // running or it's a new version of the shell with the window class names
    // changed (how dare Microsoft change these undocumented class names!) So, we
    // try to find out what side of the screen the taskbar is connected to. We
    // know that the system tray is either on the right or the bottom of the
    // taskbar, so we can make a good guess at where to minimize to
    /*APPBARDATA appBarData;*/
    appBarData.cbSize = sizeof(appBarData);
    if (SHAppBarMessage(ABM_GETTASKBARPOS, &appBarData)) {
        // We know the edge the taskbar is connected to, so guess the rect of the
        // system tray. Use various fudge factor to make it look good
        switch (appBarData.uEdge) {
        case ABE_LEFT:
        case ABE_RIGHT:
            // We want to minimize to the bottom of the taskbar
            lpTrayRect->top = appBarData.rc.bottom - 100;
            lpTrayRect->bottom = appBarData.rc.bottom - 16;
            lpTrayRect->left = appBarData.rc.left;
            lpTrayRect->right = appBarData.rc.right;
            break;

        case ABE_TOP:
        case ABE_BOTTOM:
            // We want to minimize to the right of the taskbar
            lpTrayRect->top = appBarData.rc.top;
            lpTrayRect->bottom = appBarData.rc.bottom;
            lpTrayRect->left = appBarData.rc.right - 100;
            lpTrayRect->right = appBarData.rc.right - 16;
            break;
        }

        return true;
    }

    // Blimey, we really aren't in luck. It's possible that a third party shell
    // is running instead of explorer. This shell might provide support for the
    // system tray, by providing a Shell_TrayWnd window (which receives the
    // messages for the icons) So, look for a Shell_TrayWnd window and work out
    // the rect from that. Remember that explorer's taskbar is the Shell_TrayWnd,
    // and stretches either the width or the height of the screen. We can't rely
    // on the 3rd party shell's Shell_TrayWnd doing the same, in fact, we can't
    // rely on it being any size. The best we can do is just blindly use the
    // window rect, perhaps limiting the width and height to, say 150 square.
    // Note that if the 3rd party shell supports the same configuraion as
    // explorer (the icons hosted in NotifyTrayWnd, which is a child window of
    // Shell_TrayWnd), we would already have caught it above
    hShellTrayWnd = FindWindowEx(nullptr, nullptr, TEXT("Shell_TrayWnd"), nullptr);
    if (hShellTrayWnd) {
        GetWindowRect(hShellTrayWnd, lpTrayRect);
        if (lpTrayRect->right - lpTrayRect->left > DEFAULT_RECT_WIDTH) {
            lpTrayRect->left = lpTrayRect->right - DEFAULT_RECT_WIDTH;
        }
        if (lpTrayRect->bottom - lpTrayRect->top > DEFAULT_RECT_HEIGHT) {
            lpTrayRect->top = lpTrayRect->bottom - DEFAULT_RECT_HEIGHT;
        }
        return true;
    }

    // OK. Haven't found a thing. Provide a default rect based on the current work area
    SystemParametersInfo(SPI_GETWORKAREA, 0, lpTrayRect, 0);
    lpTrayRect->left = lpTrayRect->right - DEFAULT_RECT_WIDTH;
    lpTrayRect->top = lpTrayRect->bottom - DEFAULT_RECT_HEIGHT;
    return false;
}


// Check to see if the system animation has been enabled/disabled
bool HasDrawAnimation()
{
    ANIMATIONINFO ai = { sizeof(ANIMATIONINFO), 0 };
    SystemParametersInfo(SPI_GETANIMATION, sizeof(ai), &ai, 0);
    return ai.iMinAnimate;
}

void MinimizeWndToTaskbar(HWND hWnd)
{
    ShowWindow(hWnd, SW_MINIMIZE);
}

void MinimizeWndToTray(HWND hWnd)
{
    MinimizeWndToTaskbar(hWnd);

    if (HasDrawAnimation()) {
        // Get the rect of the window. It is safe to use the rect of the whole
        // window - DrawAnimatedRects will only draw the caption
        RECT rcMiniMized;
        GetTrayWndRect(&rcMiniMized);
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hWnd, &wp);
        // Get the system to draw our animation for us
        Sleep(100);  // but give SW_MINIMIZE some time to do its stuff
        DrawAnimatedRects(hWnd, IDANI_CAPTION, &wp.rcNormalPosition, &rcMiniMized);
    }

    // Add the tray icon. If we add it before the call to DrawAnimatedRects,
    // the taskbar gets erased, but doesn't get redrawn until DAR finishes.
    // This looks untidy, so call the functions in this order
    ShowNotifyIcon(hWnd, true);
    SetNotifyIconTitle(hWnd);

    // Hide the window
    ShowWindow(hWnd, SW_HIDE);
    Globals.bMinimizedToTray = true;
}


void RestoreWndFromTaskbar(HWND hWnd)
{
    ShowWindow(hWnd, SW_RESTORE);
    SetActiveWindow(hWnd);
    SetForegroundWindow(hWnd);
}


void RestoreWndFromTray(HWND hWnd)
{
    ShowWindow(hWnd, SW_SHOW);

    if (HasDrawAnimation()) {
        // Get the rect of the tray and the window. Note that the window rect
        // is still valid even though the window is hidden
        RECT rcMiniMized;
        GetTrayWndRect(&rcMiniMized);
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hWnd, &wp);
        DrawAnimatedRects(hWnd, IDANI_CAPTION, &rcMiniMized, &wp.rcNormalPosition);
    }

    // Show the window, and make sure we're the foreground window
    RestoreWndFromTaskbar(hWnd);

    // Remove the tray icon. As described above, remove the icon after the
    // call to DrawAnimatedRects, or the taskbar will not refresh itself
    // properly until DAR finished
    ShowNotifyIcon(hWnd, false);
    Globals.bMinimizedToTray = false;
}



//=============================================================================
//
//  DisplayCmdLineHelp() / DisplayHelpDlgLng()
//
struct HELPDLG_PARAM {
    LPCWSTR pszCaption;
    LPCWSTR pszBody;
};
using LPHELPDLG_PARAM = HELPDLG_PARAM*;

static INT_PTR CALLBACK _HelpDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        auto const p = reinterpret_cast<LPHELPDLG_PARAM>(lParam);

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
        }
#endif

        if (p && p->pszCaption) {
            SetWindowText(hwnd, p->pszCaption);
        }
        SetDlgItemText(hwnd, IDC_CMDLINEHELP, (p && p->pszBody) ? p->pszBody : L"");
        CenterDlgInParent(hwnd, false);
    }
    return TRUE;

    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            for (int btn = IDOK; btn <= IDCONTINUE; ++btn) {
                HWND const hBtn = GetDlgItem(hwnd, btn);
                if (hBtn) {
                    AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                    SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
                }
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL:
        case IDYES:
        case IDNO:
            EndDialog(hwnd, LOWORD(wParam));
            break;
        }
        return TRUE;

    default:
        break;
    }
    return FALSE;
}

INT_PTR DisplayCmdLineHelp(HWND hwnd)
{
    WCHAR szBody[4096] = { L'\0' };
    GetLngString(IDS_MUI_CMDLINEHELP, szBody, COUNTOF(szBody));
    HELPDLG_PARAM param = { nullptr, szBody };
    return ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_CMDLINEHELP), hwnd, _HelpDlgProc, reinterpret_cast<LPARAM>(&param));
}

INT_PTR DisplayHelpDlgLng(HWND hwnd, UINT uidContent)
{
    WCHAR szBuf[4096] = { L'\0' };
    if (!GetLngString(uidContent, szBuf, COUNTOF(szBuf))) {
        return 0;
    }
    LPCWSTR pszCaption = nullptr;
    LPCWSTR pszBodyRaw = szBuf;
    LPWSTR const sep = wcsstr(szBuf, L"\n\n");
    if (sep) {
        *sep = L'\0';
        pszCaption = szBuf;
        pszBodyRaw = sep + 2;
    }
    // EDIT controls (ES_MULTILINE) need CRLF; resource strings use bare \n.
    std::wstring body;
    for (size_t i = 0; pszBodyRaw[i]; ++i) {
        WCHAR const c = pszBodyRaw[i];
        if (c == L'\n' && (i == 0 || pszBodyRaw[i - 1] != L'\r')) {
            body.push_back(L'\r');
        }
        body.push_back(c);
    }
    HELPDLG_PARAM param = { pszCaption, body.c_str() };
    return ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_CMDLINEHELP), hwnd, _HelpDlgProc, reinterpret_cast<LPARAM>(&param));
}


/*
//=============================================================================
//
//  _LoadStringEx()
//
static DWORD _LoadStringEx(UINT nResId, LPCTSTR pszRsType, LPSTR strOut)
{
  LPTSTR pszResId = MAKEINTRESOURCE(nResId);

  if (Globals.hInstance == NULL)
    return FALSEL;

  HRSRC hRsrc = FindResource(Globals.hInstance, pszResId, pszRsType);

  if (hRsrc == NULL) {
    return FALSEL;
  }

  HGLOBAL hGlobal = LoadResource(Globals.hInstance, hRsrc);

  if (hGlobal == NULL) {
    return FALSEL;
  }

  const BYTE* pData = (const BYTE*)LockResource(hGlobal);

  if (pData == NULL) {
    FreeResource(hGlobal);
    return FALSEL;
  }

  DWORD dwSize = SizeofResource(Globals.hInstance, hRsrc);

  if (strOut) {
    memcpy(strOut, (LPCSTR)pData, dwSize);
  }

  UnlockResource(hGlobal);

  FreeResource(hGlobal);

  return dwSize;
}

*/

//=============================================================================
//
//  (EditStreamCallback)
//  _LoadRtfCallback() RTF edit control StreamIn's callback function
//
static DWORD CALLBACK _LoadRtfCallback(
    DWORD_PTR dwCookie,  // (in) pointer to the string
    LPBYTE pbBuff,       // (in) pointer to the destination buffer
    LONG cb,             // (in) size in bytes of the destination buffer
    LONG FAR* pcb        // (out) number of bytes transfered
) noexcept
{
    auto* pstr = reinterpret_cast<LPSTR*>(dwCookie);
    LONG const len = static_cast<LONG>(StringCchLenA(*pstr,0));

    if (len < cb) {
        *pcb = len;
        memcpy_s(pbBuff, cb, reinterpret_cast<LPCSTR>(*pstr), *pcb);
        *pstr += len;
        //*pstr = '\0';
    } else {
        *pcb = cb;
        memcpy_s(pbBuff, cb, reinterpret_cast<LPCSTR>(*pstr), *pcb);
        *pstr += cb;
    }
    return FALSE;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  AboutDlgProc()
//
INT_PTR CALLBACK AboutDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static HFONT hVersionFont = nullptr;
    static char pAboutResource[8192] = { '\0' };
    static char const* pAboutInfo = nullptr;
    static UINT dpi = USER_DEFAULT_SCREEN_DPI;

    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        //~InitWindowCommon(hwnd, true);
        //~SetWindowLayoutRTL(hwnd, Settings.DialogsLayoutRTL);
        SetExplorerTheme(hwnd);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_COPYVERSTRG));
        }
#endif

        dpi = Scintilla_GetWindowDPI(hwnd);

        SetDlgItemText(hwnd, IDC_VERSION, _W(_STRG(VERSION_FILEVERSION_LONG)));
        SetDlgItemText(hwnd, IDC_SCI_VERSION, VERSION_SCIVERSION L", " VERSION_LXIVERSION L", ID='" _W(_STRG(VERSION_COMMIT_ID)) L"'");
        SetDlgItemText(hwnd, IDC_COPYRIGHT, _W(VERSION_LEGALCOPYRIGHT));
        SetDlgItemText(hwnd, IDC_AUTHORNAME, _W(VERSION_AUTHORNAME));
        SetDlgItemText(hwnd, IDC_COMPILER, VERSION_COMPILER);

        WCHAR wch[256] = { L'\0' };
        if (GetDlgItem(hwnd, IDC_WEBPAGE) == nullptr) {
            SetDlgItemText(hwnd, IDC_WEBPAGE2, _W(VERSION_WEBPAGEDISPLAY));
            ShowWindow(GetDlgItem(hwnd, IDC_WEBPAGE2), SW_SHOWNORMAL);
        } else {
            StringCchPrintf(wch, COUNTOF(wch), L"<A>%s</A>", _W(VERSION_WEBPAGEDISPLAY));
            SetDlgItemText(hwnd, IDC_WEBPAGE, wch);
        }
        GetLngString(IDS_MUI_TRANSL_AUTHOR, wch, COUNTOF(wch));
        SetDlgItemText(hwnd, IDC_TRANSL_AUTH, wch);

        // --- Rich Edit Control ---
        //SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETBKGNDCOLOR, 0, (LPARAM)GetBackgroundColor(hwnd));
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(GetSysColor(COLOR_BTNFACE)));
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SHOWSCROLLBAR, SB_VERT, TRUE);
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETZOOM, 1, 1); //, 0, 0); // OFF

        DWORD const styleFlags = SES_EXTENDBACKCOLOR; // | SES_HYPERLINKTOOLTIPS;
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETEDITSTYLE, static_cast<WPARAM>(styleFlags), static_cast<LPARAM>(styleFlags));
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_AUTOURLDETECT,
            static_cast<WPARAM>(AURL_ENABLEURL|AURL_ENABLEEAURLS|AURL_ENABLETELNO), reinterpret_cast<LPARAM>("http:https:"));

        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETEVENTMASK, 0, static_cast<LPARAM>(ENM_LINK)); // link click

        //~if (StrIsEmpty(pAboutResource)) { ~ maybe language resource changed, so reload
        char pAboutRes[4096];
        StringCchCopyA(pAboutResource, COUNTOF(pAboutResource), "");
        GetLngStringA(IDS_MUI_ABOUT_RTF_0, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_DEV, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_1, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_CONTRIBS, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_2, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_LIBS, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_3, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_ACKNOWLEDGES, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_4, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_MORE, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_5, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_LICENSES, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        GetLngStringA(IDS_MUI_ABOUT_RTF_6, pAboutRes, COUNTOF(pAboutRes));
        StringCchCatA(pAboutResource, COUNTOF(pAboutResource), pAboutRes);
        //~}

        CenterDlgInParent(hwnd, false);

        auto const hFont = reinterpret_cast<HFONT>(SendDlgItemMessage(hwnd, IDC_SCI_VERSION, WM_GETFONT, 0, 0));
        if (hFont) {
            LOGFONT lf = { 0 };
            GetObject(hFont, sizeof(LOGFONT), &lf);
            lf.lfHeight = MulDiv(lf.lfHeight, 3, 2);
            lf.lfWeight = FW_BOLD;
            //lf.lfUnderline = true;
            if (hVersionFont) {
                DeleteObject(hVersionFont);
            }
            hVersionFont = CreateFontIndirectW(&lf);
            SendDlgItemMessageW(hwnd, IDC_VERSION, WM_SETFONT, reinterpret_cast<WPARAM>(hVersionFont), true);
        }

        // render rich-edit control text again
        if (!StrIsEmpty(pAboutResource)) {
            pAboutInfo              = pAboutResource;
            EDITSTREAM editStreamIn = {reinterpret_cast<DWORD_PTR>(&pAboutInfo), 0, _LoadRtfCallback};
            if (UseDarkMode()) {
                SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(RGB(0x80, 0x80, 0x80)));
            }
            SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_STREAMIN, SF_RTF, reinterpret_cast<LPARAM>(&editStreamIn));
        }
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SHOWSCROLLBAR, SB_HORZ, static_cast<LPARAM>(dpi > USER_DEFAULT_SCREEN_DPI));

        // RichEdit-Ctrl DPI-BUG: it initially uses the DPI setting of
        // the main(1) screen instead it's current parent window screen DPI
        UINT const dpiPrime = Scintilla_GetWindowDPI(nullptr);
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETZOOM, static_cast<WPARAM>(dpi), static_cast<LPARAM>(dpiPrime));

        int const width  = ScaleIntByDPI(136, dpi);
        int const height = ScaleIntByDPI(41, dpi);
        auto   hBmp   = static_cast<HBITMAP>(LoadImage(Globals.hInstance, MAKEINTRESOURCE(IDR_RIZBITMAP), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        SetBitmapControlResample(hwnd, IDC_RIZONEBMP, hBmp, width, height);
    }
    break;

    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;

    case WM_DESTROY:
        SetBitmapControl(hwnd, IDC_RIZONEBMP, nullptr);
        if (hVersionFont) {
            DeleteObject(hVersionFont);
            hVersionFont = nullptr;
        }
        break;

    case WM_DPICHANGED: {
        dpi = LOWORD(wParam);
        //dpi.y = HIWORD(wParam);

        // render rich-edit control text again
        if (!StrIsEmpty(pAboutResource)) {
            pAboutInfo              = pAboutResource;
            EDITSTREAM editStreamIn = {reinterpret_cast<DWORD_PTR>(&pAboutInfo), 0, _LoadRtfCallback};
            if (UseDarkMode()) {
                SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(RGB(0xA0,0xA0,0xA0)));
            }
            SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_STREAMIN, SF_RTF, reinterpret_cast<LPARAM>(&editStreamIn));
        }
        SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SHOWSCROLLBAR, SB_HORZ, static_cast<LPARAM>(dpi > USER_DEFAULT_SCREEN_DPI));
        //~SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_SETZOOM, (WPARAM)dpi.y, (LPARAM)USER_DEFAULT_SCREEN_DPI);

        int const width  = ScaleIntByDPI(136, dpi);
        int const height = ScaleIntByDPI(41, dpi);
        auto   hBmp   = static_cast<HBITMAP>(LoadImage(Globals.hInstance, MAKEINTRESOURCE(IDR_RIZBITMAP), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        SetBitmapControlResample(hwnd, IDC_RIZONEBMP, hBmp, width, height);

        auto const hFont = reinterpret_cast<HFONT>(SendDlgItemMessage(hwnd, IDC_SCI_VERSION, WM_GETFONT, 0, 0));
        if (hFont) {
            LOGFONT lf = { 0 };
            GetObject(hFont, sizeof(LOGFONT), &lf);
            lf.lfHeight = MulDiv(lf.lfHeight, 3, 2);
            lf.lfWeight = FW_BOLD;
            //lf.lfUnderline = true;
            if (hVersionFont) {
                DeleteObject(hVersionFont);
            }
            hVersionFont = CreateFontIndirectW(&lf);
            SendDlgItemMessageW(hwnd, IDC_VERSION, WM_SETFONT, reinterpret_cast<WPARAM>(hVersionFont), true);
        }

        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
    }
    break;

#ifdef D_NP3_WIN10_DARK_MODE

        //case WM_ERASEBKGND:
        //  if (UseDarkMode()) {
        //    HDC const hdc = (HDC)wParam;
        //    SelectObject((HDC)wParam, Globals.hbrDarkModeBkgBrush);
        //    RECT rc;
        //    GetClientRect(hwnd, &rc);
        //    SetMapMode(hdc, MM_ANISOTROPIC);
        //    SetWindowExtEx(hdc, 100, 100, NULL);
        //    SetViewportExtEx(hdc, rc.right, rc.bottom, NULL);
        //    FillRect(hdc, &rc, Globals.hbrDarkModeBkgBrush);
        //  }
        //  return TRUE;

CASE_WM_CTLCOLOR_SET:
    return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
    break;


    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;


    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDC_COPYVERSTRG };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC const hdc = GetDC(hwnd);  // ClientArea
        if (hdc) {
            BeginPaint(hwnd, &ps);
            SetMapMode(hdc, MM_TEXT);

            int const   iconSize  = 128;
            int const   dpiWidth  = ScaleIntByDPI(iconSize, dpi);
            int const   dpiHeight = ScaleIntByDPI(iconSize, dpi);
            HICON const hicon     = (dpiHeight > 128) ? Globals.hDlgIcon256 : Globals.hDlgIcon128;
            if (hicon) {
                //RECT rc = {0};
                //MapWindowPoints(GetDlgItem(hwnd, IDC_INFO_GROUPBOX), hwnd, (LPPOINT)&rc, 2);
                DrawIconEx(hdc, ScaleIntByDPI(10, dpi), ScaleIntByDPI(10, dpi), hicon, dpiWidth, dpiHeight, 0, nullptr, DI_NORMAL);
            }

            ReleaseDC(hwnd, hdc);
            EndPaint(hwnd, &ps);
        }
    }
    return FALSE;


    case WM_NOTIFY: {
        auto pnmhdr = reinterpret_cast<LPNMHDR>(lParam);
        switch (pnmhdr->code) {
        case NM_CLICK:
        case NM_RETURN: {
            switch (pnmhdr->idFrom) {
            case IDC_WEBPAGE:
                ShellExecute(hwnd, L"open", L"https://rizonesoft.com", nullptr, nullptr, SW_SHOWNORMAL);
                break;

            default:
                break;
            }
        }
        break;

        case EN_LINK: { // hyperlink from RichEdit Ctrl
            auto* penLink = reinterpret_cast<ENLINK *>(lParam);
            if (penLink->msg == WM_LBUTTONDOWN) {
                WCHAR hLink[256] = { L'\0' };
                TEXTRANGE txtRng = {};
                txtRng.chrg = penLink->chrg;
                txtRng.lpstrText = hLink;
                SendDlgItemMessage(hwnd, IDC_RICHEDITABOUT, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&txtRng));
                ShellExecute(hwnd, L"open", hLink, nullptr, nullptr, SW_SHOWNORMAL);
            }
        }
        break;
        }
    }
    break;

    case WM_SETCURSOR: {
        if ((LOWORD(lParam) == HTCLIENT) &&
                (GetDlgCtrlID(reinterpret_cast<HWND>(wParam)) == IDC_RIZONEBMP)) {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            SetWindowLongPtr(hwnd, DWLP_MSGRESULT, static_cast<LONG_PTR>(true));
            return TRUE;
        }
    }
    break;

    case WM_COMMAND:

        switch (LOWORD(wParam)) {
        case IDC_RIZONEBMP:
            ShellExecute(hwnd, L"open", _W(VERSION_WEBPAGEDISPLAY), nullptr, nullptr, SW_SHOWNORMAL);
            break;

        case IDC_COPYVERSTRG: {
            WCHAR wchBuf[128] = { L'\0' };
            WCHAR wchBuf2[128] = { L'\0' };
            WCHAR wchVerInfo[2048] = { L'\0' };

            int ResX = 0, ResY = 0;
            GetCurrentMonitorResolution(Globals.hwndMain, &ResX, &ResY);

            // --------------------------------------------------------------------

            StringCchCopy(wchVerInfo, COUNTOF(wchVerInfo), _W(_STRG(VERSION_FILEVERSION_LONG)) L" (" _W(_STRG(VERSION_COMMIT_ID)) L")");
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n" VERSION_COMPILER);

            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n");
            GetWinVersionString(wchBuf, COUNTOF(wchBuf));
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            bool const bDarkModeSupported = IsDarkModeSupported();
            bool const bIsThemeEnabled = ShouldAppsUseDarkModeEx();
            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\nWindows Colors 'Dark-Mode' Theme is %s.", 
                bDarkModeSupported ? (bIsThemeEnabled ?  L"SUPPORTED and SELECTED" : L"SUPPORTED but NOT SELECTED") : L"NO SUPPORTED");
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n" VERSION_SCIVERSION);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n" VERSION_LXIVERSION);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n" VERSION_PCRE2);

            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), (IsProcessElevated() ? L"\n- Process is elevated." : L"\n- Process is not elevated"));
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), (IsUserInAdminGroup() ? L"\n- User is in Admin-Group." : L"\n- User is not in Admin-Group"));

            StringCchCopy(wchBuf, COUNTOF(wchBuf), MUI_BASE_LNG_ID);
            #if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
                for (unsigned lng = 0; lng < MuiLanguages_CountOf(); ++lng) {
                if (IsMUILanguageActive(lng)) {
                    StringCchCopy(wchBuf, COUNTOF(wchBuf), GetMUILocaleNameByIndex(lng));
                    break;
                }
            }
            #endif

            StringCchPrintf(wchBuf2, ARRAYSIZE(wchBuf2), L"\n- Locale -> %s (CP:'%s')",
                            wchBuf, g_Encodings[CPI_ANSI_DEFAULT].wchLabel);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf2);

            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Default Encoding -> '%s'", Encoding_GetLabel(Settings.DefaultEncoding));
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);
            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Current Encoding -> '%s'", Encoding_GetLabel(Encoding_GetCurrent()));
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            if (bDarkModeSupported && bIsThemeEnabled) {
                StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Dark-Mode enabled -> %s", CheckDarkModeEnabled() ? L"YES" : L"NO");
                StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);
            }

            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Screen-Resolution -> %i x %i [pix]", ResX, ResY);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Display-DPI -> %i x %i  (Scale: %i%%).", dpi, dpi, ScaleIntToDPI(hwnd, 100));
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            RECT rcMain = { 0 };
            GetWindowRect(Globals.hwndMain, &rcMain);
            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Main-Window -> top-left (%i, %i), size %i x %i [pix]",
                rcMain.top, rcMain.left, rcMain.right - rcMain.left, rcMain.bottom - rcMain.top);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Rendering-Technology -> '%s'", Settings.RenderingTechnology ? L"DIRECT-WRITE" : L"GDI");
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"\n- Zoom -> %i%%.", NP3_GetZoomPercent());
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf);

            Style_GetLexerDisplayName(Style_GetCurrentLexerPtr(), wchBuf, COUNTOF(wchBuf));
            StringCchPrintf(wchBuf2, ARRAYSIZE(wchBuf2), L"\n- Current Lexer -> '%s'", wchBuf);
            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), wchBuf2);

            StringCchCat(wchVerInfo, COUNTOF(wchVerInfo), L"\n");

            // --------------------------------------------------------------------

            SetClipboardText(Globals.hwndMain, wchVerInfo, StringCchLenW(wchVerInfo,0));
        }
        break;

        case IDOK:
        case IDCANCEL:
            EndDialog(hwnd, IDOK);
            break;
        }
        return TRUE;
    }
    return FALSE;
}



// Strips the last path component; keeps the backslash of a drive root ("C:\foo" -> "C:\").
static void _GetParentDirText(std::wstring& path)
{
    std::wstring_view const parent = Path_DirectoryViewText(path.c_str());
    bool const driveOnly = parent.size() == 2 && parent[1] == L':';
    path.resize(parent.size()); // a prefix of path, so shrinking does not allocate
    if (driveOnly) { path.push_back(L'\\'); }
}


//=============================================================================
//
//  RunDlgProc()
//
static INT_PTR CALLBACK RunDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_SEARCHEXE));
        }
#endif

        // MakeBitmapButton(hwnd,IDC_SEARCHEXE,IDB_OPEN, -1, -1);
        SendDlgItemMessage(hwnd, IDC_COMMANDLINE, EM_LIMITTEXT, CMDLN_LENGTH_LIMIT - 1, 0);
        SetDlgItemText(hwnd, IDC_COMMANDLINE, reinterpret_cast<LPCWSTR>(lParam));
        SHAutoComplete(GetDlgItem(hwnd, IDC_COMMANDLINE), SHACF_FILESYSTEM);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;

    case WM_DESTROY:
        DeleteBitmapButton(hwnd, IDC_SEARCHEXE);
        return FALSE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_SEARCHEXE };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:

        switch (LOWORD(wParam)) {

        case IDC_SEARCHEXE: {
            DWORD const error = [&]() -> DWORD {
                int const length = GetWindowTextLength(GetDlgItem(hwnd, IDC_COMMANDLINE));
                if (length > CMDLN_LENGTH_LIMIT) {
                    return ERROR_INSUFFICIENT_BUFFER;
                }
                std::wstring command;
                DWORD const readError = ReadTruncatingText(command, static_cast<size_t>(length), [hwnd](LPWSTR buffer, int capacity) {
                    return static_cast<int>(GetDlgItemText(hwnd, IDC_COMMANDLINE, buffer, capacity));
                });
                if (readError != ERROR_SUCCESS) {
                    return readError;
                }
                DWORD const expansionError = Path_ExpandEnvironment(command);
                if (expansionError != ERROR_SUCCESS) {
                    return expansionError;
                }
                if (command.size() >= INT_MAX) {
                    return ERROR_INSUFFICIENT_BUFFER;
                }
                size_t const capacity = command.size() + 1;
                std::wstring args(capacity, L'\0');
                ExtractFirstArgument(command.c_str(), command.data(), args.data(), static_cast<int>(capacity));
                command.resize(wcslen(command.c_str()));
                std::wstring filter(EXTENSIONS_FILTER_BUFFER, L'\0');
                int const filterLength = GetLngString(IDS_MUI_FILTER_EXE, filter.data(), static_cast<int>(filter.size()));
                if (!filterLength || filterLength >= static_cast<int>(filter.size()) - 1) {
                    return ERROR_INSUFFICIENT_BUFFER;
                }
                PrepareFilterStr(filter.data());

                if (FileOpenDlg(hwnd, command, L"", filter.c_str(), nullptr,
                        FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
                        FOS_DONTADDTORECENT | FOS_SHAREAWARE | FOS_NODEREFERENCELINKS)) {
                    if (command.empty()) {
                        return ERROR_INVALID_NAME;
                    }
                    std::wstring result = L"\"";
                    result += command;
                    result += L"\"";
                    if (args[0]) {
                        result += L" ";
                        result += args.c_str(); // c_str() cuts at the terminator; the buffer is padded
                    }
                    if (result.size() > CMDLN_LENGTH_LIMIT) {
                        return ERROR_INSUFFICIENT_BUFFER;
                    }
                    if (!SetDlgItemText(hwnd, IDC_COMMANDLINE, result.c_str())) {
                        return ERROR_INVALID_WINDOW_HANDLE;
                    }
                }
                return ERROR_SUCCESS;
            }();
            if (error != ERROR_SUCCESS) {
                DiagLog(L"Run dialog browse preparation failed: %lu\n", error);
            }
            PostMessage(hwnd, WM_NEXTDLGCTL, 1, 0);
        }
        break;


        case IDC_COMMANDLINE: {
            bool bEnableOK = false;
            int const length = GetWindowTextLength(GetDlgItem(hwnd, IDC_COMMANDLINE));
            if (length > 0 && length <= CMDLN_LENGTH_LIMIT) {
                std::wstring command(length + 1, L'\0');
                GetDlgItemText(hwnd, IDC_COMMANDLINE, command.data(), static_cast<int>(command.size()));
                ExtractFirstArgument(command.c_str(), command.data(), nullptr, static_cast<int>(command.size()));
                bEnableOK = command[0] != L'\0';
            }
            DialogEnableControl(hwnd, IDOK, bEnableOK);
        }
        break;


        case IDOK: {
            DWORD const error = [&]() -> DWORD {
                HWND const commandEdit = GetDlgItem(hwnd, IDC_COMMANDLINE);
                int const textLength = GetWindowTextLength(commandEdit);
                if (textLength > CMDLN_LENGTH_LIMIT) {
                    return ERROR_INSUFFICIENT_BUFFER;
                }
                if (!textLength) {
                    return ERROR_SUCCESS;
                }
                std::wstring command;
                DWORD const readError = ReadTruncatingText(command, static_cast<size_t>(textLength), [hwnd](LPWSTR buffer, int capacity) {
                    return static_cast<int>(GetDlgItemText(hwnd, IDC_COMMANDLINE, buffer, capacity));
                });
                if (readError != ERROR_SUCCESS) {
                    return readError;
                }
                DWORD const expansionError = Path_ExpandCommandLine(command);
                if (expansionError != ERROR_SUCCESS) {
                    return expansionError;
                }
                if (command.size() >= INT_MAX) {
                    return ERROR_INSUFFICIENT_BUFFER;
                }
                size_t const capacity = command.size() + 1;
                std::wstring args(capacity, L'\0');
                ExtractFirstArgument(command.c_str(), command.data(), args.data(), static_cast<int>(capacity));
                if (command[0] == L'\0') {
                    return ERROR_INVALID_NAME;
                }

                LPCWSTR executable = command.c_str();
                std::wstring modulePath;
                bool const bQuickExit = StrEqualsOrdinalI(executable, _W(SAPPNAME)) ||
                                        StrEqualsOrdinalI(executable, _W(SAPPNAME) L".exe");
                if (bQuickExit) {
                    if (!Path_GetModuleFilePathText(modulePath)) {
                        return ERROR_FILE_NOT_FOUND;
                    }
                    executable = modulePath.c_str();
                }
                bool const hasDirectory = !Paths.CurrentFile.empty();
                std::wstring directory;
                if (hasDirectory) {
                    directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
                    if (directory.size() == 2 && directory[1] == L':') {
                        directory.push_back(L'\\');
                    }
                }

                SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
                sei.fMask = SEE_MASK_DEFAULT;
                sei.hwnd = hwnd;
                sei.lpVerb = nullptr;
                sei.lpFile = executable;
                sei.lpParameters = args.c_str();
                sei.lpDirectory = hasDirectory ? directory.c_str() : nullptr;
                sei.nShow = SW_SHOWNORMAL;
                if (bQuickExit) {
                    sei.fMask |= SEE_MASK_NOZONECHECKS;
                }
                if (ShellExecuteExW(&sei)) {
                    EndDialog(hwnd, IDOK);
                } else {
                    PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(commandEdit), 1);
                }
                return ERROR_SUCCESS;
            }();
            if (error != ERROR_SUCCESS) {
                DiagLog(L"Run dialog command preparation failed: %lu\n", error);
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }

        return TRUE;

    }

    return FALSE;

}


//=============================================================================
//
//  RunDlg()
//
INT_PTR RunDlg(HWND hwnd,LPCWSTR lpstrDefault)
{
    return ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_RUN), hwnd, RunDlgProc, reinterpret_cast<LPARAM>(lpstrDefault));
}


//=============================================================================
//
//  OpenWithDlgProc()
//
static bool _BrowseDirectorySetting(HWND hwnd, LPCWSTR title, std::wstring& directory, LPCWSTR context)
{
    DWORD const error = Path_BrowseDirectoryText(hwnd, title, directory);
    if (error == ERROR_SUCCESS) { return true; }
    if (error != ERROR_CANCELLED) { InfoBoxLastError(context, error); }
    return false;
}

static INT_PTR CALLBACK OpenWithDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static HWND hwndLV = nullptr;

    switch(umsg) {
    case WM_INITDIALOG: {

        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_GETOPENWITHDIR));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        ResizeDlg_Init(hwnd, Settings.OpenWithDlgSizeX, Settings.OpenWithDlgSizeY, IDC_RESIZEGRIP);

        WCHAR emptyColumn[] = L"";
        LVCOLUMN lvc = { LVCF_FMT | LVCF_TEXT, LVCFMT_LEFT, 0, emptyColumn, -1, 0, 0, 0 };

        hwndLV = GetDlgItem(hwnd, IDC_OPENWITHDIR);
        InitWindowCommon(hwndLV, true);
        InitListView(hwndLV); // DarkMode

        ListView_SetExtendedListViewStyle(hwndLV, /*LVS_EX_FULLROWSELECT|*/ LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        ListView_InsertColumn(hwndLV, 0, &lvc);
        if (!DirList_Init(hwndLV, nullptr)) {
            DWORD const error = GetLastError();
            EndDialog(hwnd, IDCANCEL);
            InfoBoxLastError(L"OpenWithDlg", error);
            return TRUE;
        }
        if (DirList_Fill(hwndLV, Settings.OpenWithDir.c_str(), DL_ALLOBJECTS, nullptr, false, Flags.NoFadeHidden, DS_NAME, false) < 0) {
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
        }
        DirList_StartIconThread(hwndLV);
        ListView_SetItemState(hwndLV, 0, LVIS_FOCUSED, LVIS_FOCUSED);

        MakeBitmapButton(hwnd,IDC_GETOPENWITHDIR,IDB_OPEN, -1, -1);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;

    case WM_DESTROY:
        DirList_Destroy(hwndLV);
        hwndLV = nullptr;
        DeleteBitmapButton(hwnd,IDC_GETOPENWITHDIR);
        ResizeDlg_Destroy(hwnd,&Settings.OpenWithDlgSizeX,&Settings.OpenWithDlgSizeY);
        return FALSE;


    case WM_SIZE: {
        int dx = 0, dy = 0;
        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        HDWP hdwp = BeginDeferWindowPos(5);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_OPENWITHDIR,dx,dy,SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_GETOPENWITHDIR,0,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_OPENWITHDESCR,0,dy,SWP_NOSIZE);
        EndDeferWindowPos(hdwp);

        ListView_SetColumnWidth(hwndLV, 0, LVSCW_AUTOSIZE_USEHEADER);
    }
    return TRUE;


    case WM_GETMINMAXINFO:
        ResizeDlg_GetMinMaxInfo(hwnd, lParam);
        return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_RESIZEGRIP };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            SendMessage(hwndLV, WM_THEMECHANGED, 0, 0);

            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_NOTIFY: {
        auto pnmh = reinterpret_cast<LPNMHDR>(lParam);

        if (pnmh->idFrom == IDC_OPENWITHDIR) {
            switch(pnmh->code) {
            case LVN_GETDISPINFO:
                DirList_GetDispInfo(hwndLV, lParam, Flags.NoFadeHidden);
                break;

            case LVN_DELETEITEM:
                DirList_DeleteItem(hwndLV, lParam);
                break;

            case LVN_ITEMCHANGED: {
                NM_LISTVIEW *pnmlv = reinterpret_cast<NM_LISTVIEW*>(lParam);
                DialogEnableControl(hwnd,IDOK,(pnmlv->uNewState & LVIS_SELECTED));
            }
            break;

            case NM_DBLCLK:
                if (ListView_GetSelectedCount(hwndLV)) {
                    SendWMCommand(hwnd, IDOK);
                }
                break;
            }
        }
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_GETOPENWITHDIR: {
            WCHAR szTitle[MIDSZ_BUFFER] = { L'\0' };
            GetLngString(IDS_MUI_OPENWITH, szTitle, COUNTOF(szTitle));
            if (_BrowseDirectorySetting(hwnd, szTitle, Settings.OpenWithDir, L"OpenWithDlg")) {
                if (DirList_Fill(hwndLV, Settings.OpenWithDir.c_str(), DL_ALLOBJECTS, nullptr, false, Flags.NoFadeHidden, DS_NAME, false) < 0) {
                    EndDialog(hwnd, IDCANCEL);
                    return TRUE;
                }
                DirList_StartIconThread(hwndLV);
                ListView_EnsureVisible(hwndLV, 0, false);
                ListView_SetItemState(hwndLV, 0, LVIS_FOCUSED, LVIS_FOCUSED);
            }
            PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(hwndLV), 1);
        }
        break;

        case IDOK: {
            auto lpdli = reinterpret_cast<LPDLITEM>(GetWindowLongPtr(hwnd,DWLP_USER));
            lpdli->mask = DLI_FILENAME | DLI_TYPE;
            lpdli->ntype = DLE_NONE;
            DirList_GetItem(hwndLV, (-1), lpdli);

            if (lpdli->ntype != DLE_NONE) {
                EndDialog(hwnd,IDOK);
            } else {
                SimpleBeep();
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
bool OpenWithDlg(HWND hwnd, LPCWSTR lpstrFile)
{
    std::wstring params(lpstrFile ? lpstrFile : L"");
    std::wstring const currentFile(!Paths.CurrentFile.empty() ? Paths.CurrentFile.c_str() : L"");
    std::wstring filename(PATHLONG_MAX_CCH, L'\0');
    DLITEM dliOpenWith = { 0 };
    dliOpenWith.mask = DLI_FILENAME;
    dliOpenWith.pthFileName = filename.data();
    WCHAR chDispayName[MAX_PATH_EXPLICIT] = { L'\0' };
    Path_GetDisplayNamePath(chDispayName, COUNTOF(chDispayName), params.c_str(), nullptr, true);
    dliOpenWith.strDisplayName = chDispayName;

    if (!IsYesOkay(ThemedDialogBoxParam(Globals.hLngResContainer,MAKEINTRESOURCE(IDD_MUI_OPENWITH),
                                       hwnd,OpenWithDlgProc,reinterpret_cast<LPARAM>(&dliOpenWith)))) {
        return false;
    }
    filename.resize(wcslen(filename.c_str()));
    if (!Path_ResolveShortcutText(filename) || !Path_ResolveShortcutText(params)) {
        InfoBoxLastError(L"OpenWithDlg", ERROR_GEN_FAILURE);
        return false;
    }
    if (params.empty() || params.front() != L'"') {
        params.insert(params.begin(), L'"');
        params.push_back(L'"');
    }
    std::wstring const directory(Path_DirectoryViewText(currentFile.c_str()));
    SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
    sei.fMask = SEE_MASK_DEFAULT;
    sei.hwnd = hwnd;
    sei.lpFile = filename.c_str();
    sei.lpParameters = params.c_str();
    sei.lpDirectory = currentFile.empty() ? nullptr : directory.c_str();
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei);
}


//=============================================================================
//
//  FavoritesDlgProc()
//
static INT_PTR CALLBACK FavoritesDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static HWND hwndLV = nullptr;

    switch(umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_GETFAVORITESDIR));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        ResizeDlg_Init(hwnd, Settings.FavoritesDlgSizeX, Settings.FavoritesDlgSizeY, IDC_RESIZEGRIP);

        WCHAR emptyColumn[] = L"";
        LVCOLUMN lvc = { LVCF_FMT | LVCF_TEXT, LVCFMT_LEFT, 0, emptyColumn, -1, 0, 0, 0 };

        hwndLV = GetDlgItem(hwnd, IDC_FAVORITESDIR);
        InitWindowCommon(hwndLV, true);
        InitListView(hwndLV); // DarkMode

        ListView_SetExtendedListViewStyle(hwndLV,/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(hwndLV,0,&lvc);
        if (!DirList_Init(hwndLV, nullptr)) {
            DWORD const error = GetLastError();
            EndDialog(hwnd, IDCANCEL);
            InfoBoxLastError(L"FavoritesDlg", error);
            return TRUE;
        }
        if (DirList_Fill(hwndLV,Settings.FavoritesDir.c_str(),DL_ALLOBJECTS,nullptr,false,Flags.NoFadeHidden,DS_NAME,false) < 0) {
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
        }
        DirList_StartIconThread(hwndLV);
        ListView_SetItemState(hwndLV,0,LVIS_FOCUSED,LVIS_FOCUSED);

        MakeBitmapButton(hwnd,IDC_GETFAVORITESDIR,IDB_OPEN, -1, -1);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;


    case WM_DESTROY:
        DirList_Destroy(hwndLV);
        hwndLV = nullptr;
        DeleteBitmapButton(hwnd,IDC_GETFAVORITESDIR);
        ResizeDlg_Destroy(hwnd,&Settings.FavoritesDlgSizeX,&Settings.FavoritesDlgSizeY);
        return FALSE;


    case WM_SIZE: {
        int dx = 0, dy = 0;
        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        HDWP hdwp = BeginDeferWindowPos(5);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_FAVORITESDIR,dx,dy,SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_GETFAVORITESDIR,0,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_FAVORITESDESCR,0,dy,SWP_NOSIZE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(hwndLV,0,LVSCW_AUTOSIZE_USEHEADER);
    }
    return TRUE;


    case WM_GETMINMAXINFO:
        ResizeDlg_GetMinMaxInfo(hwnd,lParam);
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_RESIZEGRIP };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            SendMessage(hwndLV, WM_THEMECHANGED, 0, 0);

            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_NOTIFY: {
        auto pnmh = reinterpret_cast<LPNMHDR>(lParam);

        if (pnmh->idFrom == IDC_FAVORITESDIR) {
            switch(pnmh->code) {
            case LVN_GETDISPINFO:
                DirList_GetDispInfo(hwndLV, lParam, Flags.NoFadeHidden);
                break;

            case LVN_DELETEITEM:
                DirList_DeleteItem(hwndLV, lParam);
                break;

            case LVN_ITEMCHANGED: {
                NM_LISTVIEW *pnmlv = reinterpret_cast<NM_LISTVIEW*>(lParam);
                DialogEnableControl(hwnd,IDOK,(pnmlv->uNewState & LVIS_SELECTED));
            }
            break;

            case NM_DBLCLK:
                if (ListView_GetSelectedCount(GetDlgItem(hwnd, IDC_FAVORITESDIR))) {
                    SendWMCommand(hwnd, IDOK);
                }
                break;
            }
        }
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {

        case IDC_GETFAVORITESDIR: {
            WCHAR szTitle[SMALL_BUFFER] = { L'\0' };
            GetLngString(IDS_MUI_FAVORITES, szTitle, COUNTOF(szTitle));
            if (_BrowseDirectorySetting(hwnd, szTitle, Settings.FavoritesDir, L"FavoritesDlg")) {
                if (DirList_Fill(hwndLV,Settings.FavoritesDir.c_str(),DL_ALLOBJECTS,nullptr,false,Flags.NoFadeHidden,DS_NAME,false) < 0) {
                    EndDialog(hwnd, IDCANCEL);
                    return TRUE;
                }
                DirList_StartIconThread(hwndLV);
                ListView_EnsureVisible(hwndLV,0,false);
                ListView_SetItemState(hwndLV,0,LVIS_FOCUSED,LVIS_FOCUSED);
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(hwndLV),1);
        }
        break;

        case IDOK: {
            auto lpdli = reinterpret_cast<LPDLITEM>(GetWindowLongPtr(hwnd,DWLP_USER));
            lpdli->mask = DLI_FILENAME | DLI_TYPE;
            lpdli->ntype = DLE_NONE;
            DirList_GetItem(hwndLV,(-1),lpdli);

            if (lpdli->ntype != DLE_NONE) {
                EndDialog(hwnd,IDOK);
            } else {
                SimpleBeep();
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
//  FavoritesDlg()
//
bool FavoritesDlg(HWND hwnd, std::wstring& path)
{
    std::wstring filename(PATHLONG_MAX_CCH, L'\0');
    DLITEM dliFavorite = { 0 };
    dliFavorite.mask = DLI_FILENAME;
    dliFavorite.pthFileName = filename.data();
    if (IsYesOkay(ThemedDialogBoxParam(Globals.hLngResContainer,MAKEINTRESOURCE(IDD_MUI_FAVORITES),
                                       hwnd,FavoritesDlgProc,reinterpret_cast<LPARAM>(&dliFavorite)))) {
        filename.resize(wcslen(filename.c_str()));
        path.swap(filename);
        return true;
    }
    return false;
}


//=============================================================================
//
//  AddToFavDlgProc()
//
//  Controls: IDC_ADDFAV_FILES Edit
//
static INT_PTR CALLBACK AddToFavDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {

    case WM_INITDIALOG: {

        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        
        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_ADDFAV_FILES));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        ResizeDlg_InitX(hwnd, Settings.AddToFavDlgSizeX, IDC_RESIZEGRIP);

        auto const name = reinterpret_cast<const std::wstring*>(GetWindowLongPtr(hwnd, DWLP_USER));

        SendDlgItemMessage(hwnd, IDC_ADDFAV_FILES, EM_LIMITTEXT, INTERNET_MAX_URL_LENGTH, 0); // max
        SetDlgItemTextW(hwnd, IDC_ADDFAV_FILES, name->c_str());

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;


    case WM_DESTROY:
        ResizeDlg_Destroy(hwnd, &Settings.AddToFavDlgSizeX, nullptr);
        return FALSE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        break;


    case WM_SIZE: {
        int dx = 0;
        ResizeDlg_Size(hwnd, lParam, &dx, nullptr);
        HDWP hdwp = BeginDeferWindowPos(4);
        hdwp = DeferCtlPos(hdwp, hwnd, IDOK, dx, 0, SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp, hwnd, IDCANCEL, dx, 0, SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp, hwnd, IDC_FAVORITESDESCR, dx, 0, SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp, hwnd, IDC_ADDFAV_FILES, dx, 0, SWP_NOMOVE);
        EndDeferWindowPos(hdwp);
        InvalidateRect(GetDlgItem(hwnd, IDC_FAVORITESDESCR), nullptr, TRUE);
    }
    return TRUE;


    case WM_GETMINMAXINFO:
        ResizeDlg_GetMinMaxInfo(hwnd, lParam);
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_RESIZEGRIP };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {

        case IDC_ADDFAV_FILES:
            DialogEnableControl(hwnd, IDOK, GetWindowTextLength(GetDlgItem(hwnd, IDC_ADDFAV_FILES)));
            break;

        case IDOK: {
            auto const name = reinterpret_cast<std::wstring*>(GetWindowLongPtr(hwnd, DWLP_USER));
            HWND const hwndName = GetDlgItem(hwnd, IDC_ADDFAV_FILES);
            if (ReadTruncatingText(*name, static_cast<size_t>(GetWindowTextLengthW(hwndName)), [hwndName](LPWSTR buffer, int capacity) {
                    return GetWindowTextW(hwndName, buffer, capacity);
                }) != ERROR_SUCCESS) {
                name->clear();
            }
            EndDialog(hwnd, IDOK);
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  AddToFavDlg()
//
bool AddToFavDlg(HWND hwnd, LPCWSTR targetPath)
{
    // The modal dialog can dispatch messages that replace the caller's buffer.
    std::wstring const target(targetPath ? targetPath : L"");
    WCHAR szDisplayName[INTERNET_MAX_URL_LENGTH] = { L'\0' };
    Path_GetDisplayNamePath(szDisplayName, COUNTOF(szDisplayName), target.c_str(), nullptr, true);
    std::wstring name(szDisplayName);

    INT_PTR const iResult = ThemedDialogBoxParam(
        Globals.hLngResContainer,
        MAKEINTRESOURCE(IDD_MUI_ADDTOFAV),
        hwnd,
        AddToFavDlgProc, reinterpret_cast<LPARAM>(&name));

    if (IsYesOkay(iResult)) {
        name.append(L".lnk");
        if (!Path_CreateFavLnkPath(name.c_str(), target.c_str(), Settings.FavoritesDir.c_str())) {
            InfoBoxLng(MB_ICONWARNING,nullptr,IDS_MUI_FAV_FAILURE);
            return false;
        }
        InfoBoxLng(MB_ICONINFORMATION, nullptr, IDS_MUI_FAV_SUCCESS);
        return true;
    }
    return false;
}


//=============================================================================
//
//  FileMRUDlgProc()
//
//
static void* FileMRUCreateIconInput(LPCWSTR path)
{
    if (!path) { return nullptr; }
    return new std::wstring(path);
}

static void FileMRULookupIcon(void* input, bool noFadeHidden, LVITEMW* result)
{
    LPCWSTR const path = static_cast<std::wstring*>(input)->c_str();
    bool const unc = Path_IsValidUNCPath(path);
    SHFILEINFO info = {};
    UINT flags = SHGFI_SMALLICON | SHGFI_SYSICONINDEX;
    DWORD_PTR imageList = 0;
    if (unc || !IsExistingFile(Path_GetFileAttributesPath(path))) {
        flags |= SHGFI_USEFILEATTRIBUTES;
        imageList = SHGetFileInfoW(Path_FindFileNamePath(path), FILE_ATTRIBUTE_NORMAL, &info, sizeof(info), flags);
    } else {
        flags |= SHGFI_ATTRIBUTES | SHGFI_ATTR_SPECIFIED;
        info.dwAttributes = SFGAO_LINK | SFGAO_SHARE;
        imageList = SHGetFileInfoW(path, 0, &info, sizeof(info), flags);
    }
    result->mask = LVIF_STATE;
    result->stateMask = LVIS_OVERLAYMASK | LVIS_CUT;
    if (imageList) {
        result->mask |= LVIF_IMAGE;
        result->iImage = info.iIcon;
        if (!(flags & SHGFI_USEFILEATTRIBUTES)) {
            if (info.dwAttributes & SFGAO_LINK) {
                result->state |= INDEXTOOVERLAYMASK(2);
            } else if (info.dwAttributes & SFGAO_SHARE) {
                result->state |= INDEXTOOVERLAYMASK(1);
            }
        }
    }
    if (!noFadeHidden && !unc) {
        DWORD const attr = Path_GetFileAttributesPath(path);
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) {
            result->state |= LVIS_CUT;
        }
    }
}

static void FileMRUFreeIconInput(void* input) { delete static_cast<std::wstring*>(input); }

//=============================================================================
//
//  Shell helpers (Explorer integration)
//
//  SHParseDisplayName() / ShellExecute() don't reliably accept the \\?\ long-path prefix.
//  Strip it for shell-API use: \\?\C:\… -> C:\…, \\?\UNC\server\share -> \\server\share.
//
static DWORD _PathForShell(LPCWSTR path, std::wstring& result)
{
    if (!path) { return ERROR_INVALID_PARAMETER; }
    std::wstring prepared(path);
    if (prepared.starts_with(L"\\\\?\\")) {
        if (StrStartsWithOrdinalI(prepared.c_str() + 4, L"UNC\\")) {
            prepared.replace(0, 8, L"\\\\");
        } else {
            prepared.erase(0, 4);
        }
    }
    result.swap(prepared);
    return ERROR_SUCCESS;
}

// Opens Explorer with the given file or folder selected (in its parent folder).
static bool _ShellRevealInExplorer(LPCWSTR path, DWORD* preparationError)
{
    std::wstring shellPath;
    *preparationError = _PathForShell(path, shellPath);
    if (*preparationError != ERROR_SUCCESS) { return false; }

    PIDLIST_ABSOLUTE pidl = nullptr;
    SHParseDisplayName(shellPath.c_str(), nullptr, &pidl, SFGAO_BROWSABLE | SFGAO_FILESYSTEM, nullptr);
    if (pidl) {
        SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
        ILFree(pidl);
        return true;
    }
    return false;
}

bool ShellRevealInExplorer(LPCWSTR path)
{
    DWORD error = ERROR_SUCCESS;
    bool const result = _ShellRevealInExplorer(path, &error);
    if (error != ERROR_SUCCESS) { InfoBoxLastError(L"ShellRevealInExplorer", error); }
    return result;
}

// Opens the given (existing) folder in Explorer.
static bool _ShellOpenFolderInExplorer(HWND hwnd, LPCWSTR directory, DWORD* preparationError)
{
    std::wstring shellPath;
    *preparationError = _PathForShell(directory, shellPath);
    if (*preparationError != ERROR_SUCCESS) { return false; }
    return (reinterpret_cast<INT_PTR>(ShellExecuteW(hwnd, L"explore", shellPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32);
}


//=============================================================================
//
//  FileMRU helpers
//
struct FileMRUDialogData {
    std::wstring* output;
    HWND list;
    unsigned long generation;
    bool closed;
    bool ready;
};

static FileMRUDialogData* _FileMRU_Data(HWND hwnd)
{
    return reinterpret_cast<FileMRUDialogData*>(GetWindowLongPtr(hwnd, DWLP_USER));
}

// Replaces path (in/out) by its nearest existing parent directory.
static bool _FindExistingParentDir(std::wstring& path)
{
    for (;;) {
        size_t const len = path.size();
        _GetParentDirText(path);
        if (path.empty() || (path.size() >= len)) {
            return false; // no progress (root reached)
        }
        if (IsExistingDirectory(Path_GetFileAttributesPath(path.c_str()))) {
            return true;
        }
    }
}

static DWORD _FileMRU_ReadEntry(int index, std::wstring& text)
{
    if (index < 0 || index >= MRU_Count(Globals.pFileMRU)) { return ERROR_GEN_FAILURE; }
    std::wstring entry = MRU_Enum(Globals.pFileMRU, index);
    if (entry.size() > PATHLONG_MAX_CCH) { return ERROR_INSUFFICIENT_BUFFER; }
    text.swap(entry);
    return ERROR_SUCCESS;
}

// Gets the absolute path of the selected MRU list entry; output is unchanged on failure.
static DWORD _FileMRU_GetSelectedPath(HWND hwndLV, std::wstring& output, int* selected)
{
    int const item = ListView_GetNextItem(hwndLV, -1, LVNI_ALL | LVNI_SELECTED);
    if (item < 0) { return ERROR_NOT_FOUND; }
    std::wstring buffer(PATHLONG_MAX_CCH + 2, L'\0');
    LV_ITEM lvi = { 0 };
    lvi.mask = LVIF_TEXT;
    lvi.pszText = buffer.data();
    lvi.cchTextMax = static_cast<int>(buffer.size());
    lvi.iItem = item;
    if (!ListView_GetItem(hwndLV, &lvi) || !lvi.pszText) { return ERROR_GEN_FAILURE; }
    size_t const length = wcsnlen_s(lvi.pszText, buffer.size());
    if (length >= buffer.size() - 1) { return ERROR_INSUFFICIENT_BUFFER; }
    std::wstring path(Path_UnQuoteSpacesView(std::wstring_view(lvi.pszText, length)));
    if (path.empty() || Path_AbsoluteFromAppText(path, true) != ERROR_SUCCESS) {
        return ERROR_GEN_FAILURE;
    }
    output.swap(path);
    if (selected) { *selected = item; }
    return ERROR_SUCCESS;
}

static void _FileMRU_ContextMenu(HWND hwnd, HWND hwndLV, LPARAM lParam)
{
    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };

    if (lParam == static_cast<LPARAM>(-1)) { // keyboard invoked (Shift+F10 / menu key)
        int const item = ListView_GetNextItem(hwndLV, -1, LVNI_SELECTED);
        RECT rc = { 0 };
        if ((item < 0) || !ListView_GetItemRect(hwndLV, item, &rc, LVIR_LABEL)) {
            return;
        }
        pt.x = rc.left;
        pt.y = rc.bottom;
        ClientToScreen(hwndLV, &pt);
    } else {
        LVHITTESTINFO lvhti = {};
        lvhti.pt = pt;
        ScreenToClient(hwndLV, &lvhti.pt);
        int const item = ListView_HitTest(hwndLV, &lvhti);
        if (item < 0) {
            return;
        }
        ListView_SetItemState(hwndLV, item, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
    }

    HMENU const hMenu = CreatePopupMenu();
    if (!hMenu) {
        return;
    }
    static const struct {
        UINT idCmd;
        UINT idStr;
    } items[] = {
        { IDC_MRU_OPEN_FOLDER, IDS_MUI_MRU_OPEN_FOLDER },
        { IDC_MRU_BROWSE_RENAMED, IDS_MUI_MRU_BROWSE_RENAMED },
        { 0, 0 }, // separator
        { IDC_MRU_COPY_FULLPATH, IDS_MUI_MRU_COPY_FULLPATH },
        { IDC_MRU_COPY_DIRPATH, IDS_MUI_MRU_COPY_DIRPATH },
        { IDC_MRU_COPY_FILENAME, IDS_MUI_MRU_COPY_FILENAME },
    };
    for (auto const& item : items) {
        if (item.idCmd == 0) {
            AppendMenu(hMenu, MF_SEPARATOR, 0, nullptr);
        } else {
            WCHAR szMenu[128] = { L'\0' };
            GetLngString(item.idStr, szMenu, COUNTOF(szMenu));
            AppendMenu(hMenu, MF_STRING, item.idCmd, szMenu);
        }
    }
    TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(hMenu);
}

// Handles the context menu commands; returns true if the dialog has to be closed with IDOK.
static bool _FileMRU_HandleContextCmd(HWND hwnd, HWND hwndLV, UINT idCmd)
{
    FileMRUDialogData* const data = _FileMRU_Data(hwnd);
    if (!data || data->closed) { return false; }
    if (!data->ready) {
        InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY);
        return false;
    }
    unsigned long const generation = data->generation;
    bool bLoadNew = false;
    int  item     = -1;

    std::wstring path;
    DWORD const selected = _FileMRU_GetSelectedPath(hwndLV, path, &item);
    if (data->closed || data->generation != generation) {
        if (!data->closed) { InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY); }
        return false;
    }
    if (selected == ERROR_SUCCESS) {

        switch (idCmd) {
        case IDC_MRU_OPEN_FOLDER: {
            WIN32_FILE_ATTRIBUTE_DATA attributes;
            DWORD error = Path_QueryAttributesPath(path.c_str(), &attributes);
            if (error != ERROR_SUCCESS) {
                InfoBoxLastError(L"FileMRUDlg", error);
                break;
            }
            if (IsExistingFile(attributes.dwFileAttributes) && _ShellRevealInExplorer(path.c_str(), &error)) {
                break;
            }
            if (error != ERROR_SUCCESS) {
                InfoBoxLastError(L"FileMRUDlg", error);
                break;
            }
            if (!_FindExistingParentDir(path) || !_ShellOpenFolderInExplorer(hwnd, path.c_str(), &error)) {
                if (error != ERROR_SUCCESS) {
                    InfoBoxLastError(L"FileMRUDlg", error);
                    break;
                }
                MessageBeep(MB_ICONHAND);
            }
        } break;

        case IDC_MRU_BROWSE_RENAMED: {
            if (!_FindExistingParentDir(path)) {
                path.clear(); // let OpenFileDlg choose a reasonable directory
            }
            std::wstring renamed;
            if (OpenFileDlg(hwnd, renamed, path.c_str()) && !renamed.empty()) {
                if (data->closed || data->generation != generation) {
                    if (!data->closed) { InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY); }
                    break;
                }
                data->output->swap(renamed);
                // don't remove myself
                int iCur = 0;
                if (!MRU_FindPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), &iCur)) {
                    iCur = -1;
                }
                if (iCur != item) {
                    MRU_Delete(Globals.pFileMRU, item);
                }
                bLoadNew = true;
            }
        } break;

        case IDC_MRU_COPY_FULLPATH:
        case IDC_MRU_COPY_DIRPATH: {
            if (idCmd == IDC_MRU_COPY_DIRPATH) {
                _GetParentDirText(path);
            }
            std::wstring shellPath;
            DWORD const error = _PathForShell(path.c_str(), shellPath);
            if (error != ERROR_SUCCESS) {
                InfoBoxLastError(L"FileMRUDlg", error);
                break;
            }
            SetClipboardText(hwnd, shellPath.c_str(), shellPath.size());
        } break;

        case IDC_MRU_COPY_FILENAME: {
            LPCWSTR const pszName = Path_FindFileNamePath(path.c_str());
            SetClipboardText(hwnd, pszName, StringCchLenW(pszName, 0));
        } break;

        default:
            break;
        }
    } else if (selected != ERROR_NOT_FOUND) {
        InfoBoxLastError(L"FileMRUDlg", selected);
    }
    return bLoadNew;
}

static void _FileMRU_UpdateView(HWND hwnd, HWND hwndLV)
{
    FileMRUDialogData* const data = _FileMRU_Data(hwnd);
    if (!data || data->closed) { return; }
    unsigned long const generation = ++data->generation;
    data->ready = false;
    ListIconTask_Cancel(hwndLV);
    BOOL const cleared = ListView_DeleteAllItems(hwndLV);
    if (data->closed || data->generation != generation) { return; }
    if (!cleared) {
        DialogEnableControl(hwnd, IDOK, false);
        if (data->closed || data->generation != generation) { return; }
        DialogEnableControl(hwnd, IDC_REMOVE, false);
        DiagLog(L"File MRU refresh failed: list could not be cleared\n");
        return;
    }
    DWORD error = ERROR_SUCCESS;
    std::vector<std::wstring> entries;
    int const mruCount = MRU_Count(Globals.pFileMRU);
    for (int i = 0; i < mruCount; ++i) {
        std::wstring text;
        error = _FileMRU_ReadEntry(i, text);
        if (error != ERROR_SUCCESS) { break; }
        entries.push_back(std::move(text));
    }

    if (error == ERROR_SUCCESS) {
        SHFILEINFO shfi = {};
        SHGetFileInfo(L"Icon", FILE_ATTRIBUTE_NORMAL, &shfi, sizeof(SHFILEINFO),
                      SHGFI_SMALLICON | SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES);
        if (data->closed || data->generation != generation) { return; }
        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            LV_ITEM lvi = { 0 };
            lvi.mask = LVIF_TEXT | LVIF_IMAGE;
            lvi.iItem = i;
            lvi.iImage = shfi.iIcon;
            lvi.pszText = entries[i].data();
            int const inserted = ListView_InsertItem(hwndLV, &lvi);
            if (data->closed || data->generation != generation) { return; }
            if (inserted != i) {
                error = ERROR_GEN_FAILURE;
                break;
            }
        }
    }
    if (error == ERROR_SUCCESS) {
        UINT const count = ListView_GetItemCount(hwndLV);
        if (data->closed || data->generation != generation) { return; }
        if (count != entries.size()) {
            error = ERROR_GEN_FAILURE;
        } else {
            if (count > 0) {
                UINT const idx = ListView_GetTopIndex(hwndLV);
                if (data->closed || data->generation != generation) { return; }
                ListView_SetColumnWidth(hwndLV, idx, LVSCW_AUTOSIZE_USEHEADER);
                if (data->closed || data->generation != generation) { return; }
                ListView_SetItemState(hwndLV, ((count > 1) ? idx + 1 : idx),
                                      LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
                if (data->closed || data->generation != generation) { return; }
            }
            DialogEnableControl(hwnd, IDOK, (count > 0));
            if (data->closed || data->generation != generation) { return; }
            DialogEnableControl(hwnd, IDC_REMOVE, (count > 0));
            if (data->closed || data->generation != generation) { return; }

            ListIconTask* const task = ListIconTask_Create(hwndLV, Flags.NoFadeHidden, FileMRULookupIcon, FileMRUFreeIconInput);
            if (task) {
                for (int i = 0; i < static_cast<int>(count); ++i) {
                    ListIconTask_SetInput(task, i, FileMRUCreateIconInput(entries[i].c_str()));
                }
                ListIconTask_Start(task);
            } else if (count > 0) {
                DiagLog(L"File MRU icon task unavailable\n");
            }
            data->ready = true;
        }
    }
    if (error != ERROR_SUCCESS) {
        ListView_DeleteAllItems(hwndLV);
        if (data->closed || data->generation != generation) { return; }
        DialogEnableControl(hwnd, IDOK, false);
        if (data->closed || data->generation != generation) { return; }
        DialogEnableControl(hwnd, IDC_REMOVE, false);
        DiagLog(L"File MRU refresh failed: %lu\n", error);
    }
}

static void _FileMRU_HandleSelection(HWND hwnd, HWND hwndLV, UINT command)
{
    FileMRUDialogData* const data = _FileMRU_Data(hwnd);
    if (!data || data->closed) { return; }
    if (!data->ready) {
        InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY);
        return;
    }
    unsigned long const generation = data->generation;
    if (!ListView_GetSelectedCount(hwndLV)) { return; }
    std::wstring path;
    int item = -1;
    DWORD const error = _FileMRU_GetSelectedPath(hwndLV, path, &item);
    if (data->closed || data->generation != generation) {
        if (!data->closed) { InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY); }
        return;
    }
    if (error != ERROR_SUCCESS) {
        if (error != ERROR_NOT_FOUND) { InfoBoxLastError(L"FileMRUDlg", error); }
        return;
    }
    bool removal = (command == IDC_REMOVE);
    if (!removal) {
        // A failed query must not offer to remove an entry that may exist.
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        DWORD const queried = Path_QueryAttributesPath(path.c_str(), &attributes);
        if (queried != ERROR_SUCCESS) {
            InfoBoxLastError(path.c_str(), queried);
            return;
        }
        removal = !IsExistingFile(attributes.dwFileAttributes);
    }
    if (removal) {
        int current = 0;
        if (!MRU_FindPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), &current)) { current = -1; }
        LONG const answer = IsYesOkay(command) ? InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_ERR_MRUDLG)
                            : ((current == item) ? IDNO : IDYES);
        if (data->closed || data->generation != generation) {
            if (!data->closed) { InfoBoxLastError(L"FileMRUDlg", ERROR_RETRY); }
            return;
        }
        if (IsYesOkay(answer)) { MRU_Delete(Globals.pFileMRU, item); }
    } else {
        data->output->swap(path);
        EndDialog(hwnd, IDOK);
    }
    if (!data->closed && data->generation == generation) {
        SendWMCommand(hwnd, IDC_FILEMRU_UPDATE_VIEW);
    }
}


static INT_PTR CALLBACK FileMRUDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    FileMRUDialogData* const data = (umsg == WM_INITDIALOG)
        ? reinterpret_cast<FileMRUDialogData*>(lParam) : _FileMRU_Data(hwnd);
    HWND hwndLV = data ? data->list : nullptr;
    
    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_REMOVE));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_SAVEMRU, IDC_PRESERVECARET, IDC_REMEMBERSEARCHPATTERN, IDC_AUTOLOAD_MRU_FILE, IDC_STATIC };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        // sync with other instances
        if (Settings.SaveRecentFiles && Globals.bCanSaveIniFile) {
            if (MRU_MergeSave(Globals.pFileMRU, true, Flags.RelativeFileMRU, Flags.PortableMyDocs)) {
                MRU_Load(Globals.pFileMRU, true);
            }
        }

        hwndLV = GetDlgItem(hwnd, IDC_FILEMRU);
        data->list = hwndLV;
        InitWindowCommon(hwndLV, true);
        InitListView(hwndLV); // DarkMode

        ResizeDlg_Init(hwnd, Settings.FileMRUDlgSizeX, Settings.FileMRUDlgSizeY, IDC_RESIZEGRIP);

        SHFILEINFO shfi = {};
        WCHAR emptyColumn[] = L"";
        LVCOLUMN lvc = { LVCF_FMT | LVCF_TEXT, LVCFMT_LEFT, 0, emptyColumn, -1, 0, 0, 0 };

        ListView_SetImageList(hwndLV,
                              reinterpret_cast<HIMAGELIST>(SHGetFileInfo(L"C:\\", FILE_ATTRIBUTE_DIRECTORY,
                                      &shfi, sizeof(SHFILEINFO), SHGFI_SMALLICON | SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES)),
                              LVSIL_SMALL);

        ListView_SetImageList(hwndLV,
                              reinterpret_cast<HIMAGELIST>(SHGetFileInfo(L"C:\\", FILE_ATTRIBUTE_DIRECTORY,
                                      &shfi, sizeof(SHFILEINFO), SHGFI_LARGEICON | SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES)),
                              LVSIL_NORMAL);

        ListView_SetExtendedListViewStyle(hwndLV, /*LVS_EX_FULLROWSELECT|*/ LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        ListView_InsertColumn(hwndLV, 0, &lvc);

        // Update view
        SendWMCommand(hwnd, IDC_FILEMRU_UPDATE_VIEW);

        CheckDlgButton(hwnd, IDC_SAVEMRU, SetBtn(Settings.SaveRecentFiles));
        CheckDlgButton(hwnd, IDC_PRESERVECARET, SetBtn(Settings.PreserveCaretPos));
        CheckDlgButton(hwnd, IDC_REMEMBERSEARCHPATTERN, SetBtn(Settings.SaveFindReplace));
        CheckDlgButton(hwnd, IDC_AUTOLOAD_MRU_FILE, SetBtn(Settings.AutoLoadMRUFile));

        DialogEnableControl(hwnd, IDC_PRESERVECARET, Settings.SaveRecentFiles);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;

    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;

    case WM_DESTROY: {
        if (data) {
            data->closed = true;
            data->ready = false;
            ++data->generation;
        }
        ListIconTask_Cancel(hwndLV);

        if (Settings.SaveRecentFiles) {
            MRU_Save(Globals.pFileMRU); // last instance on save wins
        }

        Settings.SaveRecentFiles  = IsButtonChecked(hwnd, IDC_SAVEMRU);
        Settings.PreserveCaretPos = IsButtonChecked(hwnd, IDC_PRESERVECARET);
        Settings.SaveFindReplace  = IsButtonChecked(hwnd, IDC_REMEMBERSEARCHPATTERN);
        Settings.AutoLoadMRUFile  = IsButtonChecked(hwnd, IDC_AUTOLOAD_MRU_FILE);

        ResizeDlg_Destroy(hwnd, &Settings.FileMRUDlgSizeX, &Settings.FileMRUDlgSizeY);

    }
    return FALSE;

    case WM_SIZE: {
        int dx = 0, dy = 0;
        ResizeDlg_Size(hwnd, lParam, &dx, &dy);
        HDWP hdwp = BeginDeferWindowPos(8);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDOK, dx, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDCANCEL, dx, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_REMOVE, dx, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_FILEMRU, dx, dy, SWP_NOMOVE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_SAVEMRU, 0, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_PRESERVECARET, 0, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_REMEMBERSEARCHPATTERN, 0, dy, SWP_NOSIZE);
        hdwp      = DeferCtlPos(hdwp, hwnd, IDC_AUTOLOAD_MRU_FILE, 0, dy, SWP_NOSIZE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(hwndLV, 0, LVSCW_AUTOSIZE_USEHEADER);
    }
    return TRUE;

    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;

    case WM_GETMINMAXINFO:
        ResizeDlg_GetMinMaxInfo(hwnd, lParam);
        return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_REMOVE, IDC_RESIZEGRIP };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            SendMessage(hwndLV, WM_THEMECHANGED, 0, 0);

            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_CONTEXTMENU:
        if (reinterpret_cast<HWND>(wParam) == hwndLV) {
            _FileMRU_ContextMenu(hwnd, hwndLV, lParam);
            return TRUE;
        }
        break;

    case WM_NOTIFY: {
        switch (wParam) {
        case IDC_REMOVE:
            switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {
            case BCN_DROPDOWN: {
                const NMBCDROPDOWN* pDropDown = reinterpret_cast<NMBCDROPDOWN*>(lParam);
                // Get screen coordinates of the button.
                POINT pt = { 0, 0 };
                pt.x = pDropDown->rcButton.left;
                pt.y = pDropDown->rcButton.bottom;
                ClientToScreen(pDropDown->hdr.hwndFrom, &pt);
                // Create a menu and add items.
                HMENU hSplitMenu = CreatePopupMenu();
                if (!hSplitMenu) {
                    break;
                }
                if (pDropDown->hdr.hwndFrom == GetDlgItem(hwnd, IDC_REMOVE)) {
                    WCHAR szMenu[80] = {L'\0'};
                    GetLngString(IDS_CLEAR_ALL, szMenu, COUNTOF(szMenu));
                    AppendMenu(hSplitMenu, MF_STRING, IDC_CLEAR_LIST, szMenu);
                }

                // Display the menu.
                TrackPopupMenu(hSplitMenu, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(hSplitMenu);
                return TRUE;
            }
            break;

            default:
                break;
            }
            break;

        case IDC_FILEMRU:
            if ((reinterpret_cast<LPNMHDR>(lParam))->idFrom == IDC_FILEMRU) {
                switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {
                case NM_DBLCLK:
                    SendWMCommand(hwnd, IDOK);
                    break;

                case LVN_GETDISPINFO: {
                    // Icons are supplied by the list icon task.
                }
                break;

                case LVN_ITEMCHANGED:
                case LVN_DELETEITEM: {
                    UINT const cnt = ListView_GetSelectedCount(hwndLV);
                    DialogEnableControl(hwnd, IDOK, (cnt > 0));
                    // can't discard current file (its myself)
                    int cur = 0;
                    if (!MRU_FindPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), &cur)) {
                        cur = -1;
                    }
                    int const item = ListView_GetNextItem(hwndLV, -1, LVNI_ALL | LVNI_SELECTED);
                    DialogEnableControl(hwnd, IDC_REMOVE, (cnt > 0) && (cur != item));
                }
                break;
                }
            }
            break;

        default:
            break;
        }
    }
    return TRUE;

    case WM_COMMAND:

        switch (LOWORD(wParam)) {
        case IDC_FILEMRU_UPDATE_VIEW: {
            _FileMRU_UpdateView(hwnd, hwndLV);
        }
        break;

        case IDC_FILEMRU:
            break;

        case IDC_MRU_OPEN_FOLDER:
        case IDC_MRU_BROWSE_RENAMED:
        case IDC_MRU_COPY_FULLPATH:
        case IDC_MRU_COPY_DIRPATH:
        case IDC_MRU_COPY_FILENAME:
            if (_FileMRU_HandleContextCmd(hwnd, hwndLV, LOWORD(wParam))) {
                EndDialog(hwnd, IDOK);
            }
            break;

        case IDC_SAVEMRU: {
            bool const bSaveMRU = IsButtonChecked(hwnd, IDC_SAVEMRU);
            DialogEnableControl(hwnd, IDC_PRESERVECARET, bSaveMRU);
        }
        break;

        case IDOK:
        case IDC_REMOVE: {
            _FileMRU_HandleSelection(hwnd, hwndLV, LOWORD(wParam));
        }
        break;

        case IDC_CLEAR_LIST:
            ListView_DeleteAllItems(hwndLV);
            MRU_Empty(Globals.pFileMRU, !Paths.CurrentFile.empty(), Globals.bCanSaveIniFile);
            SendWMCommand(hwnd, IDC_FILEMRU_UPDATE_VIEW);
            break;

        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  FileMRUDlg()
//
//
bool FileMRUDlg(HWND hwnd, std::wstring& filePath)
{
    FileMRUDialogData data = { &filePath, nullptr, 0, false, false };
    return (IsYesOkay(ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_FILEMRU),
                      hwnd, FileMRUDlgProc, reinterpret_cast<LPARAM>(&data))));
}


//=============================================================================
//
//  ChangeNotifyDlgProc()
//
//  Controls: IDC_RADIO_BTN_A Radio Button (None)
//            IDC_RADIO_BTN_B Radio Button (Indicator Silent)
//            IDC_RADIO_BTN_C Radio Button (Display Message)
//            IDC_RADIO_BTN_D Radio Button (Auto-Reload)
//            IDC_RADIO_BTN_E Radio Button (Exclusive Lock)
//            IDC_CHECK_BOX_A Check Box    (Reset on New)
//            IDC_CHECK_BOX_B Check Box    (Monitoring Log)
//

static INT_PTR CALLBACK ChangeNotifyDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static FILE_WATCHING_MODE s_FWM = FILE_WATCHING_MODE::FWM_NO_INIT;
    static bool s_wasMonitoring = false;

    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_RADIO_BTN_A, IDC_RADIO_BTN_B, IDC_RADIO_BTN_C, IDC_RADIO_BTN_D, IDC_RADIO_BTN_E, IDC_CHECK_BOX_A, IDC_CHECK_BOX_B, -1 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif
        if (s_FWM == FILE_WATCHING_MODE::FWM_NO_INIT) {
            s_FWM = Settings.FileWatchingMode;
        }
        s_wasMonitoring = FileWatching.MonitoringLog;
        CheckDlgButton(hwnd, IDC_CHECK_BOX_A, SetBtn(Settings.ResetFileWatching));
        CheckDlgButton(hwnd, IDC_CHECK_BOX_B, SetBtn(FileWatching.MonitoringLog));

        // Mutually exclusive with Clipboard Monitoring — disable the
        // "Monitoring Log" checkbox while the pasteboard is active.
        if (IsPasteBoardActive()) {
            EnableItem(hwnd, IDC_CHECK_BOX_B, FALSE);
        }

        if (FileWatching.MonitoringLog) {
            CheckRadioButton(hwnd, IDC_RADIO_BTN_A, IDC_RADIO_BTN_E, IDC_RADIO_BTN_C);
            EnableItem(hwnd, IDC_RADIO_BTN_A, FALSE);
            EnableItem(hwnd, IDC_RADIO_BTN_B, FALSE);
            EnableItem(hwnd, IDC_RADIO_BTN_C, FALSE);
            EnableItem(hwnd, IDC_RADIO_BTN_D, FALSE);
            EnableItem(hwnd, IDC_RADIO_BTN_E, FALSE);
            EnableItem(hwnd, IDC_CHECK_BOX_A, FALSE);
        } else {
            s_FWM = FileWatching.FileWatchingMode;
            CheckRadioButton(hwnd, IDC_RADIO_BTN_A, IDC_RADIO_BTN_E, IDC_RADIO_BTN_A + static_cast<int>(s_FWM));
        }
        
        SetDlgItemInt(hwnd, IDC_FILE_CHECK_INTERVAL, static_cast<UINT>(FileWatching.FileCheckInterval), FALSE);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;

    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_RADIO_BTN_A, IDC_RADIO_BTN_B, IDC_RADIO_BTN_C, IDC_RADIO_BTN_D, IDC_RADIO_BTN_E, IDC_CHECK_BOX_A, IDC_CHECK_BOX_B };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {

        case IDC_CHECK_BOX_A:
            if (!IsButtonChecked(hwnd, IDC_CHECK_BOX_A)) {
                CheckRadioButton(hwnd, IDC_RADIO_BTN_A, IDC_RADIO_BTN_E, IDC_RADIO_BTN_A + static_cast<int>(s_FWM));
            }
            break;


        case IDC_CHECK_BOX_B:
            if (IsButtonChecked(hwnd, IDC_CHECK_BOX_B)) {
                CheckRadioButton(hwnd, IDC_RADIO_BTN_A, IDC_RADIO_BTN_E, IDC_RADIO_BTN_C);
                EnableItem(hwnd, IDC_RADIO_BTN_A, FALSE);
                EnableItem(hwnd, IDC_RADIO_BTN_B, FALSE);
                EnableItem(hwnd, IDC_RADIO_BTN_C, FALSE);
                EnableItem(hwnd, IDC_RADIO_BTN_D, FALSE);
                EnableItem(hwnd, IDC_RADIO_BTN_E, FALSE);
                EnableItem(hwnd, IDC_CHECK_BOX_A, FALSE);
            } else {
                CheckRadioButton(hwnd, IDC_RADIO_BTN_A, IDC_RADIO_BTN_E, IDC_RADIO_BTN_A + static_cast<int>(s_FWM));
                EnableItem(hwnd, IDC_RADIO_BTN_A, TRUE);
                EnableItem(hwnd, IDC_RADIO_BTN_B, TRUE);
                EnableItem(hwnd, IDC_RADIO_BTN_C, TRUE);
                EnableItem(hwnd, IDC_RADIO_BTN_D, TRUE);
                EnableItem(hwnd, IDC_RADIO_BTN_E, TRUE);
                EnableItem(hwnd, IDC_CHECK_BOX_A, TRUE);
            }
            break;


        case IDC_FILE_CHECK_INTERVAL: {
            BOOL       bTranslated = FALSE;
            UINT const fChkIntv = GetDlgItemInt(hwnd, IDC_FILE_CHECK_INTERVAL, &bTranslated, FALSE);
            if (bTranslated) {
                LONG64 const clampedFCIValue = std::clamp<long long>(static_cast<LONG64>(fChkIntv), 0, MAX_FC_POLL_INTERVAL);
                if (clampedFCIValue != fChkIntv) {
                    SetDlgItemInt(hwnd, IDC_FILE_CHECK_INTERVAL, static_cast<UINT>(clampedFCIValue), FALSE);
                }
            }
            else {
                SetDlgItemInt(hwnd, IDC_FILE_CHECK_INTERVAL, static_cast<UINT>(Settings2.FileCheckInterval), FALSE);
            }}
            break;


        case IDOK: {
                if (IsButtonChecked(hwnd, IDC_RADIO_BTN_A)) {
                    s_FWM = FILE_WATCHING_MODE::FWM_DONT_CARE;
                }
                else if (IsButtonChecked(hwnd, IDC_RADIO_BTN_B)) {
                    s_FWM = FILE_WATCHING_MODE::FWM_INDICATORSILENT;
                }
                else if (IsButtonChecked(hwnd, IDC_RADIO_BTN_C)) {
                    s_FWM = FILE_WATCHING_MODE::FWM_MSGBOX;
                }
                else if (IsButtonChecked(hwnd, IDC_RADIO_BTN_D)) {
                    s_FWM = FILE_WATCHING_MODE::FWM_AUTORELOAD;
                }
                else if (IsButtonChecked(hwnd, IDC_RADIO_BTN_E)) {
                    s_FWM = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
                }

                bool const wantMonitoring = IsButtonChecked(hwnd, IDC_CHECK_BOX_B);

                Settings.ResetFileWatching = IsButtonChecked(hwnd, IDC_CHECK_BOX_A);

                if (!wantMonitoring) {
                    FileWatching.FileWatchingMode = s_FWM;
                }
                if (!Settings.ResetFileWatching) {
                    Settings.FileWatchingMode = s_FWM;
                }

                BOOL       bTranslated = FALSE;
                UINT const fChkIntv = GetDlgItemInt(hwnd, IDC_FILE_CHECK_INTERVAL, &bTranslated, FALSE);
                if (bTranslated) {
                    LONG64 const newFCIValue = std::clamp<long long>(static_cast<LONG64>(fChkIntv), MIN_FC_POLL_INTERVAL, MAX_FC_POLL_INTERVAL);
                    if (newFCIValue != Settings2.FileCheckInterval) {
                        FileWatching.FileCheckInterval = Settings2.FileCheckInterval = newFCIValue;
                        if (Globals.bCanSaveIniFile) {
                            IniFileSetLong(Paths.IniFile.c_str(), Constants.Settings2_Section, L"FileCheckInterval", static_cast<long>(newFCIValue));
                        }
                    }
                }

                if (s_wasMonitoring && !wantMonitoring) {
                    // Turning monitoring OFF — toggle handler restores Settings.FileWatchingMode
                    PostWMCommand(Globals.hwndMain, IDM_VIEW_CHASING_DOCTAIL);
                }
                else if (wantMonitoring) {
                    // Turning ON, or re-entering (settings changed while monitoring)
                    FileWatching.MonitoringLog = false;
                    PostWMCommand(Globals.hwndMain, IDM_VIEW_CHASING_DOCTAIL);
                }

                EndDialog(hwnd, IDOK);
            }
            break;


        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  ChangeNotifyDlg()
//
bool ChangeNotifyDlg(HWND hwnd)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCEW(IDD_MUI_CHANGENOTIFY),
                              hwnd,
                              ChangeNotifyDlgProc,
                              0);

    return IsYesOkay(iResult);

}


//=============================================================================
//
//  ColumnWrapDlgProc()
//
//  Controls: Edit IDC_COLUMNWRAP
//
static INT_PTR CALLBACK ColumnWrapDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        UINT const uiNumber = *(reinterpret_cast<UINT*>(lParam));
        SetDlgItemInt(hwnd, IDC_COLUMNWRAP, uiNumber, false);
        SendDlgItemMessage(hwnd, IDC_COLUMNWRAP, EM_LIMITTEXT, 15, 0);
        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:

        switch (LOWORD(wParam)) {

        case IDOK: {
            BOOL fTranslated = FALSE;
            UINT const iNewNumber = GetDlgItemInt(hwnd, IDC_COLUMNWRAP, &fTranslated, FALSE);
            if (fTranslated) {
                UINT* piNumber = reinterpret_cast<UINT*>(GetWindowLongPtr(hwnd, DWLP_USER));
                *piNumber = iNewNumber;

                EndDialog(hwnd, IDOK);
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, IDC_COLUMNWRAP)), 1);
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  ColumnWrapDlg()
//
bool ColumnWrapDlg(HWND hwnd,UINT uidDlg, UINT *iNumber)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCE(uidDlg),
                              hwnd,
                              ColumnWrapDlgProc,reinterpret_cast<LPARAM>(iNumber));

    return IsYesOkay(iResult);

}


//=============================================================================
//
//  WordWrapSettingsDlgProc()
//
//  Controls: 100 Combo
//            101 Combo
//            102 Combo
//            103 Combo
//            200 Text
//            201 Text
//            202 Text
//            203 Text
//
static INT_PTR CALLBACK WordWrapSettingsDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {

    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { 100, 101, 102, 103, -1 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        WCHAR tch[512];
        for (int i = 0; i < 4; i++) {
            GetDlgItemText(hwnd, 200 + i, tch, COUNTOF(tch));
            StringCchCat(tch, COUNTOF(tch), L"|");
            WCHAR const* p1 = tch;
            WCHAR* p2 = StrChr(p1, L'|');
            while (p2) {
                *p2++ = L'\0';
                if (*p1) {
                    SendDlgItemMessage(hwnd, 100 + i, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p1));
                }
                p1 = p2;
                p2 = StrChr(p1, L'|');
            }
            SendDlgItemMessage(hwnd, 100 + i, CB_SETEXTENDEDUI, true, 0);
        }
        SendDlgItemMessage(hwnd, 100, CB_SETCURSEL, static_cast<WPARAM>(Settings.WordWrapIndent), 0);
        SendDlgItemMessage(hwnd, 101, CB_SETCURSEL, static_cast<WPARAM>(Settings.ShowWordWrapSymbols ? Settings.WordWrapSymbols % 10 : 0), 0);
        SendDlgItemMessage(hwnd, 102, CB_SETCURSEL, static_cast<WPARAM>(Settings.ShowWordWrapSymbols ? ((Settings.WordWrapSymbols % 100) - (Settings.WordWrapSymbols % 10)) / 10 : 0), 0);
        SendDlgItemMessage(hwnd, 103, CB_SETCURSEL, static_cast<WPARAM>(Settings.WordWrapMode), 0);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:

        switch (LOWORD(wParam)) {

        case IDOK: {
            int iSel = static_cast<int>(SendDlgItemMessage(hwnd, 100, CB_GETCURSEL, 0, 0));
            Settings.WordWrapIndent = iSel;

            Settings.ShowWordWrapSymbols = false;
            iSel = static_cast<int>(SendDlgItemMessage(hwnd, 101, CB_GETCURSEL, 0, 0));
            int const iSel2 = static_cast<int>(SendDlgItemMessage(hwnd, 102, CB_GETCURSEL, 0, 0));
            if (iSel > 0 || iSel2 > 0) {
                Settings.ShowWordWrapSymbols = true;
                Settings.WordWrapSymbols = iSel + iSel2 * 10;
            }

            iSel = static_cast<int>(SendDlgItemMessage(hwnd, 103, CB_GETCURSEL, 0, 0));
            Settings.WordWrapMode = iSel;

            EndDialog(hwnd, IDOK);
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }
        return TRUE;

    }
    return FALSE;
}


//=============================================================================
//
//  WordWrapSettingsDlg()
//
bool WordWrapSettingsDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCE(uidDlg),
                              hwnd,
                              WordWrapSettingsDlgProc,reinterpret_cast<LPARAM>(iNumber));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  LongLineSettingsDlgProc()
//  MIDSZ_BUFFER
//
static INT_PTR CALLBACK LongLineSettingsDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {

    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR, IDC_STATIC };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        auto pszColumnList = reinterpret_cast<LPWSTR>(lParam);
        SetDlgItemText(hwnd, IDC_MULTIEDGELINE, pszColumnList);
        SendDlgItemMessage(hwnd, IDC_MULTIEDGELINE, EM_LIMITTEXT, MIDSZ_BUFFER - 1, 0);

        BOOL fTranslated = FALSE;
        /*UINT const iCol = */ GetDlgItemInt(hwnd, IDC_MULTIEDGELINE, &fTranslated, FALSE);
        if (fTranslated) {
            switch (Settings.LongLineMode) {
            case EDGE_BACKGROUND:
                CheckRadioButton(hwnd, IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR, IDC_BACKGRDCOLOR);
                break;
            default:
                CheckRadioButton(hwnd, IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR, IDC_SHOWEDGELINE);
                break;
            }
        } else {
            CheckRadioButton(hwnd, IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR, IDC_SHOWEDGELINE);
            DialogEnableControl(hwnd, IDC_SHOWEDGELINE, false);
            DialogEnableControl(hwnd, IDC_BACKGRDCOLOR, false);
        }
        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:

        switch (LOWORD(wParam)) {

        case IDC_MULTIEDGELINE: {
            BOOL fTranslated = FALSE;
            /*UINT const iCol = */ GetDlgItemInt(hwnd, IDC_MULTIEDGELINE, &fTranslated, FALSE);
            if (fTranslated) {
                DialogEnableControl(hwnd, IDC_SHOWEDGELINE, true);
                DialogEnableControl(hwnd, IDC_BACKGRDCOLOR, true);
                CheckRadioButton(hwnd, IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR,
                                 (Settings.LongLineMode == EDGE_LINE) ? IDC_SHOWEDGELINE : IDC_BACKGRDCOLOR);
            } else {
                DialogEnableControl(hwnd, IDC_SHOWEDGELINE, false);
                DialogEnableControl(hwnd, IDC_BACKGRDCOLOR, false);
                CheckRadioButton(hwnd, IDC_SHOWEDGELINE, IDC_BACKGRDCOLOR, IDC_SHOWEDGELINE);
            }
        }
        break;

        case IDC_SHOWEDGELINE:
        case IDC_BACKGRDCOLOR:
            if (IsDialogControlEnabled(hwnd, IDC_SHOWEDGELINE)) {
                Settings.LongLineMode = IsButtonChecked(hwnd, IDC_SHOWEDGELINE) ? EDGE_LINE : EDGE_BACKGROUND;
            }
            break;

        case IDOK: {
            WCHAR wchColumnList[MIDSZ_BUFFER];
            GetDlgItemText(hwnd, IDC_MULTIEDGELINE, wchColumnList, MIDSZ_BUFFER);

            bool const bOkay = true; // TODO: parse list OK
            if (bOkay) {
                auto pszColumnList = reinterpret_cast<LPWSTR>(GetWindowLongPtr(hwnd, DWLP_USER));
                StringCchCopy(pszColumnList, MIDSZ_BUFFER, wchColumnList);
                Settings.LongLineMode = IsButtonChecked(hwnd, IDC_SHOWEDGELINE) ? EDGE_LINE : EDGE_BACKGROUND;
                EndDialog(hwnd, IDOK);
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, IDC_MULTIEDGELINE)), 1);
            }
        }
        break;


        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  LongLineSettingsDlg()
//
bool LongLineSettingsDlg(HWND hwnd,UINT uidDlg, LPWSTR pColList)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                                Globals.hLngResContainer,
                                MAKEINTRESOURCE(uidDlg),
                                hwnd,
                                LongLineSettingsDlgProc, reinterpret_cast<LPARAM>(pColList));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  TabSettingsDlgProc()
//
//  Controls: 100 Edit
//            101 Edit
//            102 Check
//            103 Check
//            104 Check
//

static INT_PTR CALLBACK TabSettingsDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    switch(umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_TAB_AS_SPC, IDC_TAB_BACKTAB_INDENTS_ALWAYS, IDC_TAB_INDENTS, IDC_BACKTAB_INDENTS,
                                IDC_WARN_INCONSISTENT_INDENTS, IDC_AUTO_DETECT_INDENTS, IDC_STATIC, IDC_STATIC2, IDC_STATIC3
                              };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        SetDlgItemInt(hwnd, IDC_TAB_WIDTH, Globals.fvCurFile.iTabWidth, false);
        SendDlgItemMessage(hwnd,IDC_TAB_WIDTH,EM_LIMITTEXT,15,0);

        SetDlgItemInt(hwnd,IDC_INDENT_DEPTH, Globals.fvCurFile.iIndentWidth,false);
        SendDlgItemMessage(hwnd,IDC_INDENT_DEPTH,EM_LIMITTEXT,15,0);

        CheckDlgButton(hwnd,IDC_TAB_AS_SPC, SetBtn(Globals.fvCurFile.bTabsAsSpaces));
        CheckDlgButton(hwnd,IDC_TAB_BACKTAB_INDENTS_ALWAYS, SetBtn(Settings.TabBackspaceAlwaysIndents));
        CheckDlgButton(hwnd,IDC_TAB_INDENTS, SetBtn(Globals.fvCurFile.bTabIndents));
        CheckDlgButton(hwnd,IDC_BACKTAB_INDENTS, SetBtn(Settings.BackspaceUnindents));
        CheckDlgButton(hwnd,IDC_WARN_INCONSISTENT_INDENTS, SetBtn(Settings.WarnInconsistentIndents));
        CheckDlgButton(hwnd,IDC_AUTO_DETECT_INDENTS, SetBtn(Settings.AutoDetectIndentSettings));

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:

        switch(LOWORD(wParam)) {
        case IDOK: {
            BOOL fTranslated1 = FALSE, fTranslated2 = FALSE;
            int const _iNewTabWidth = GetDlgItemInt(hwnd, IDC_TAB_WIDTH, &fTranslated1, FALSE);
            int const _iNewIndentWidth = GetDlgItemInt(hwnd, IDC_INDENT_DEPTH, &fTranslated2, FALSE);

            if (fTranslated1 && fTranslated2) {
                Settings.TabWidth = _iNewTabWidth;
                Globals.fvCurFile.iTabWidth = _iNewTabWidth;

                Settings.IndentWidth = _iNewIndentWidth;
                Globals.fvCurFile.iIndentWidth = _iNewIndentWidth;

                bool const _bTabsAsSpaces = IsButtonChecked(hwnd, IDC_TAB_AS_SPC);
                Settings.TabsAsSpaces = _bTabsAsSpaces;
                Globals.fvCurFile.bTabsAsSpaces = _bTabsAsSpaces;

                Settings.TabBackspaceAlwaysIndents = IsButtonChecked(hwnd, IDC_TAB_BACKTAB_INDENTS_ALWAYS);

                bool const _bTabIndents = IsButtonChecked(hwnd, IDC_TAB_INDENTS);
                Settings.TabIndents = _bTabIndents;
                Globals.fvCurFile.bTabIndents = _bTabIndents;

                Settings.BackspaceUnindents = IsButtonChecked(hwnd, IDC_BACKTAB_INDENTS);

                Settings.WarnInconsistentIndents = IsButtonChecked(hwnd, IDC_WARN_INCONSISTENT_INDENTS);
                Settings.AutoDetectIndentSettings = IsButtonChecked(hwnd, IDC_AUTO_DETECT_INDENTS);
                EndDialog(hwnd, IDOK);
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, (fTranslated1) ? IDC_INDENT_DEPTH : IDC_TAB_WIDTH)), 1);
            }
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        default:
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  TabSettingsDlg()
//
bool TabSettingsDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCE(uidDlg),
                              hwnd,
                              TabSettingsDlgProc,reinterpret_cast<LPARAM>(iNumber));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  SelectDefEncodingDlgProc()
//
//
struct ENCODEDLG {
    bool       bRecodeOnly;
    cpi_enc_t  idEncoding;
    int        cxDlg;
    int        cyDlg;
};
using PENCODEDLG = ENCODEDLG*;

static INT_PTR CALLBACK SelectDefEncodingDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static cpi_enc_t s_iEnc;
    static bool s_bUseAsFallback;
    static bool s_bLoadASCIIasUTF8;

    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //~SetExplorerTheme(GetDlgItem(hwnd, IDC_ENCODINGLIST)); ~ OWNERDRAWN -> WM_DRAWITEM
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_ENCODINGLIST, IDC_USEASREADINGFALLBACK, IDC_ASCIIASUTF8,
                                IDC_NFOASOEM, IDC_ENCODINGFROMFILEVARS, IDC_NOUNICODEDETECTION, IDC_NOANSICPDETECTION,
                                IDC_ANSI_CONFIDENCE_LEVEL, IDC_STATIC, IDC_STATIC2
                              };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        auto const pdd  = reinterpret_cast<PENCODEDLG>(lParam);
        auto hbmp = static_cast<HBITMAP>(LoadImage(Globals.hInstance, MAKEINTRESOURCE(IDB_ENCODING), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        hbmp = ResampleImageBitmap(hwnd, hbmp, -1, -1);

        HIMAGELIST himl = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 0, 0);
        ImageList_AddMasked(himl, hbmp, CLR_DEFAULT);
        DeleteObject(hbmp);
        SendDlgItemMessage(hwnd, IDC_ENCODINGLIST, CBEM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));
        SendDlgItemMessage(hwnd, IDC_ENCODINGLIST, CB_SETEXTENDEDUI, true, 0);
        //SendDlgItemMessage(hwnd, IDC_ENCODINGLIST, CBEM_SETEXTENDEDSTYLE, 0, CBES_EX_TEXTENDELLIPSIS);

        Encoding_AddToComboboxEx(GetDlgItem(hwnd, IDC_ENCODINGLIST), pdd->idEncoding, false);

        Encoding_GetFromComboboxEx(GetDlgItem(hwnd, IDC_ENCODINGLIST), &s_iEnc);
        s_bLoadASCIIasUTF8 = Settings.LoadASCIIasUTF8;
        s_bUseAsFallback = Encoding_HasASCII7Bit(s_iEnc) ? Settings.UseDefaultForFileEncoding : false;

        DialogEnableControl(hwnd, IDC_USEASREADINGFALLBACK, Encoding_HasASCII7Bit(s_iEnc));
        CheckDlgButton(hwnd, IDC_USEASREADINGFALLBACK, SetBtn(s_bUseAsFallback));

        CheckDlgButton(hwnd, IDC_ASCIIASUTF8, SetBtn(s_bLoadASCIIasUTF8));
        CheckDlgButton(hwnd, IDC_NFOASOEM, SetBtn(Settings.LoadNFOasOEM));
        CheckDlgButton(hwnd, IDC_ENCODINGFROMFILEVARS, SetBtn(!Settings.NoEncodingTags));
        CheckDlgButton(hwnd, IDC_NOUNICODEDETECTION, SetBtn(!Settings.SkipUnicodeDetection));
        CheckDlgButton(hwnd, IDC_NOANSICPDETECTION, SetBtn(!Settings.SkipANSICodePageDetection));

        SendDlgItemMessage(hwnd, IDC_ANSI_CONFIDENCE_LEVEL, EM_LIMITTEXT, 3, 0);
        SendDlgItemMessage(hwnd, IDC_ANSI_CONFIDENCE_SPIN, UDM_SETRANGE32, 0, 100);
        SendDlgItemMessage(hwnd, IDC_ANSI_CONFIDENCE_SPIN, UDM_SETPOS32, 0, Settings.AnalyzeReliableConfidenceLevel);
        DialogEnableControl(hwnd, IDC_ANSI_CONFIDENCE_LEVEL, !Settings.SkipANSICodePageDetection);
        DialogEnableControl(hwnd, IDC_ANSI_CONFIDENCE_SPIN, !Settings.SkipANSICodePageDetection);

        CenterDlgInParent(hwnd, false);

        WCHAR wchTitle[256] = { L'\0' };
        GetWindowText(hwnd, wchTitle, COUNTOF(wchTitle));
        WCHAR wchTitleEx[256] = { L'\0' };
        StringCchPrintf(wchTitleEx, COUNTOF(wchTitleEx), L"%s  OS-CP: %s", wchTitle, g_Encodings[CPI_ANSI_DEFAULT].wchLabel);
        SetWindowText(hwnd, wchTitleEx);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


    case WM_DESTROY: {
        // A ComboBoxEx does not destroy its image list.
        auto const himl = reinterpret_cast<HIMAGELIST>(SendDlgItemMessage(hwnd, IDC_ENCODINGLIST, CBEM_GETIMAGELIST, 0, 0));
        if (himl) {
            ImageList_Destroy(himl);
        }
    }
    return FALSE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

    case WM_DRAWITEM: {
        /// TODO: migrate: currently "ComboBoxEx32" control is used, instead of COMBOBOX control
        /// "ComboBoxEx32" does not support WM_DRAWITEM (OwnerDrawn)
        /// see https://docs.microsoft.com/en-us/windows/win32/controls/comboboxex-control-reference
        /// vs
        /// https://docs.microsoft.com/en-us/windows/win32/controls/create-an-owner-drawn-combo-box
        ///
        if (LOWORD(wParam) == IDC_ENCODINGLIST) {
            const auto *const pDIS = reinterpret_cast<const DRAWITEMSTRUCT *const>(lParam);
            //HWND const hWndItem = pDIS->hwndItem;
            HDC const hdc = pDIS->hDC;
            //RECT const rc = pDIS->rcItem;
            SetModeBkColor(hdc, UseDarkMode());
            SetModeTextColor(hdc, UseDarkMode());
        }
    }
    break;

#endif


    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_ENCODINGLIST:
        case IDC_USEASREADINGFALLBACK:
        case IDC_ASCIIASUTF8: {
            Encoding_GetFromComboboxEx(GetDlgItem(hwnd, IDC_ENCODINGLIST), &s_iEnc);

            s_bUseAsFallback = Encoding_HasASCII7Bit(s_iEnc) ? IsButtonChecked(hwnd, IDC_USEASREADINGFALLBACK) : false;
            s_bLoadASCIIasUTF8 = IsButtonChecked(hwnd, IDC_ASCIIASUTF8);

            DialogEnableControl(hwnd, IDC_USEASREADINGFALLBACK, Encoding_HasASCII7Bit(s_iEnc));
            CheckDlgButton(hwnd, IDC_USEASREADINGFALLBACK, SetBtn(s_bUseAsFallback));

            DialogEnableControl(hwnd, IDC_ASCIIASUTF8, true);
            CheckDlgButton(hwnd, IDC_ASCIIASUTF8, SetBtn(s_bLoadASCIIasUTF8));

            if (s_iEnc == CPI_UTF8) {
                if (s_bUseAsFallback) {
                    s_bLoadASCIIasUTF8 = true;
                    DialogEnableControl(hwnd, IDC_ASCIIASUTF8, false);
                    CheckDlgButton(hwnd, IDC_ASCIIASUTF8, SetBtn(s_bLoadASCIIasUTF8));
                }
            } else if (s_iEnc == CPI_ANSI_DEFAULT) {
                if (s_bUseAsFallback) {
                    s_bLoadASCIIasUTF8 = false;
                    DialogEnableControl(hwnd, IDC_ASCIIASUTF8, false);
                    CheckDlgButton(hwnd, IDC_ASCIIASUTF8, SetBtn(s_bLoadASCIIasUTF8));
                }
            }

        }
        break;

        case IDC_NOANSICPDETECTION: {
            bool const bAnsiCpEnabled = IsButtonChecked(hwnd, IDC_NOANSICPDETECTION);
            DialogEnableControl(hwnd, IDC_ANSI_CONFIDENCE_LEVEL, bAnsiCpEnabled);
            DialogEnableControl(hwnd, IDC_ANSI_CONFIDENCE_SPIN, bAnsiCpEnabled);
        }
        break;

        case IDOK: {
            auto pdd = reinterpret_cast<PENCODEDLG>(GetWindowLongPtr(hwnd, DWLP_USER));
            if (Encoding_GetFromComboboxEx(GetDlgItem(hwnd, IDC_ENCODINGLIST), &pdd->idEncoding)) {
                if (pdd->idEncoding < 0) {
                    InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_ENCODINGNA);
                    EndDialog(hwnd, IDCANCEL);
                } else {
                    Settings.UseDefaultForFileEncoding = IsButtonChecked(hwnd, IDC_USEASREADINGFALLBACK);
                    Settings.LoadASCIIasUTF8 = IsButtonChecked(hwnd, IDC_ASCIIASUTF8);
                    Settings.LoadNFOasOEM = IsButtonChecked(hwnd, IDC_NFOASOEM);
                    Settings.NoEncodingTags = !IsButtonChecked(hwnd, IDC_ENCODINGFROMFILEVARS);
                    Settings.SkipUnicodeDetection = !IsButtonChecked(hwnd, IDC_NOUNICODEDETECTION);
                    Settings.SkipANSICodePageDetection = !IsButtonChecked(hwnd, IDC_NOANSICPDETECTION);
                    Settings.AnalyzeReliableConfidenceLevel = std::clamp<int>(static_cast<int>(SendDlgItemMessage(hwnd, IDC_ANSI_CONFIDENCE_SPIN, UDM_GETPOS32, 0, 0)), 0, 100);
                    EndDialog(hwnd, IDOK);
                }
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, IDC_ENCODINGLIST)), 1);
            }
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  SelectDefEncodingDlg()
//
bool SelectDefEncodingDlg(HWND hwnd, cpi_enc_t* pidREncoding)
{
    ENCODEDLG dd = {};
    dd.bRecodeOnly = false;
    dd.idEncoding = *pidREncoding;

    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCE(IDD_MUI_DEFENCODING),
                              hwnd,
                              SelectDefEncodingDlgProc,
                              reinterpret_cast<LPARAM>(&dd));

    if (IsYesOkay(iResult)) {
        *pidREncoding = dd.idEncoding;
        return true;
    }
    return false;
}


//=============================================================================
//
//  SelectEncodingDlgProc()
//
//
static INT_PTR CALLBACK SelectEncodingDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static HWND hwndLV = nullptr;

    switch(umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        auto const pdd = reinterpret_cast<PENCODEDLG>(lParam);
        WCHAR emptyColumn[] = L"";
        LVCOLUMN lvc = { LVCF_FMT | LVCF_TEXT, LVCFMT_LEFT, 0, emptyColumn, -1, 0, 0, 0 };
        ResizeDlg_Init(hwnd, pdd->cxDlg, pdd->cyDlg, IDC_RESIZEGRIP);

        hwndLV = GetDlgItem(hwnd, IDC_ENCODINGLIST);
        InitWindowCommon(hwndLV, true);
        InitListView(hwndLV);

        auto hbmp = static_cast<HBITMAP>(LoadImage(Globals.hInstance,MAKEINTRESOURCE(IDB_ENCODING),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION));
        hbmp = ResampleImageBitmap(hwnd, hbmp, -1, -1);

        // The list view (no LVS_SHAREIMAGELISTS) destroys its image list.
        HIMAGELIST const himl = ImageList_Create(16,16,ILC_COLOR32|ILC_MASK,0,0);
        ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
        DeleteObject(hbmp);
        ListView_SetImageList(hwndLV, himl, LVSIL_SMALL);

        ListView_SetExtendedListViewStyle(hwndLV,/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(hwndLV,0,&lvc);

        Encoding_AddToListView(hwndLV,pdd->idEncoding,pdd->bRecodeOnly);

        ListView_SetColumnWidth(hwndLV,0,LVSCW_AUTOSIZE_USEHEADER);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


    case WM_CLOSE:
        EndDialog(hwnd, IDCLOSE);
        break;


    case WM_DESTROY: {
        auto pdd = reinterpret_cast<PENCODEDLG>(GetWindowLongPtr(hwnd, DWLP_USER));
        ResizeDlg_Destroy(hwnd, &pdd->cxDlg, &pdd->cyDlg);
    }
    return FALSE;


    case WM_SIZE: {
        int dx = 0, dy = 0;
        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        HDWP hdwp = BeginDeferWindowPos(3);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_ENCODINGLIST,dx,dy,SWP_NOMOVE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(hwndLV, 0, LVSCW_AUTOSIZE_USEHEADER);
    }
    return TRUE;


    case WM_GETMINMAXINFO:
        ResizeDlg_GetMinMaxInfo(hwnd,lParam);
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_RESIZEGRIP };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            SendMessage(hwndLV, WM_THEMECHANGED, 0, 0);

            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_NOTIFY: {
        if ((reinterpret_cast<LPNMHDR>(lParam))->idFrom == IDC_ENCODINGLIST) {

            switch ((reinterpret_cast<LPNMHDR>(lParam))->code) {

            case NM_DBLCLK:
                SendWMCommand(hwnd, IDOK);
                break;

            case LVN_ITEMCHANGED:
            case LVN_DELETEITEM: {
                int const i = ListView_GetNextItem(hwndLV,-1,LVNI_ALL | LVNI_SELECTED);
                DialogEnableControl(hwnd,IDOK,i != -1);
            }
            break;
            }
        }
    }
    return TRUE;


    case WM_COMMAND:

        switch(LOWORD(wParam)) {
        case IDOK: {
            auto pdd = reinterpret_cast<PENCODEDLG>(GetWindowLongPtr(hwnd, DWLP_USER));
            if (Encoding_GetFromListView(hwndLV, &pdd->idEncoding)) {
                if (pdd->idEncoding < 0) {
                    InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_ENCODINGNA);
                    EndDialog(hwnd, IDCANCEL);
                } else {
                    EndDialog(hwnd, IDOK);
                }
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(hwndLV), 1);
            }
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        default:
            break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  SelectEncodingDlg()
//
bool SelectEncodingDlg(HWND hwnd, cpi_enc_t* pidREncoding, bool bRecode)
{
    ENCODEDLG dd = {};
    dd.bRecodeOnly = bRecode;
    dd.idEncoding = *pidREncoding;
    dd.cxDlg = bRecode ? Settings.RecodeDlgSizeX : Settings.EncodingDlgSizeX;
    dd.cyDlg = bRecode ? Settings.RecodeDlgSizeY : Settings.EncodingDlgSizeY;

    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCE(bRecode ? IDD_MUI_RECODE : IDD_MUI_ENCODING),
                              hwnd,
                              SelectEncodingDlgProc,
                              reinterpret_cast<LPARAM>(&dd));

    if (bRecode) {
        Settings.RecodeDlgSizeX = dd.cxDlg;
        Settings.RecodeDlgSizeY = dd.cyDlg;
    }
    else {
        Settings.EncodingDlgSizeX = dd.cxDlg;
        Settings.EncodingDlgSizeY = dd.cyDlg;
    }

    if (IsYesOkay(iResult)) {
        *pidREncoding = dd.idEncoding;
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  SelectDefLineEndingDlgProc()
//
//
static INT_PTR CALLBACK SelectDefLineEndingDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    switch(umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));
        SetDialogIconNP3(hwnd);

        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_EOLMODELIST, IDC_WARN_INCONSISTENT_EOLS, IDC_CONSISTENT_EOLS, IDC_AUTOSTRIPBLANKS, IDC_STATIC };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        int const iOption = *(reinterpret_cast<int*>(lParam));

        // Load options
        WCHAR wch[256] = { L'\0' };
        for (int i = 0; i < 3; i++) {
            GetLngString(IDS_EOL_WIN+i,wch,COUNTOF(wch));
            SendDlgItemMessage(hwnd, IDC_EOLMODELIST,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(wch));
        }

        SendDlgItemMessage(hwnd, IDC_EOLMODELIST,CB_SETCURSEL,iOption,0);
        SendDlgItemMessage(hwnd, IDC_EOLMODELIST,CB_SETEXTENDEDUI,true,0);

        CheckDlgButton(hwnd,IDC_WARN_INCONSISTENT_EOLS, SetBtn(Settings.WarnInconsistEOLs));
        CheckDlgButton(hwnd,IDC_CONSISTENT_EOLS, SetBtn(Settings.FixLineEndings));
        CheckDlgButton(hwnd,IDC_AUTOSTRIPBLANKS, SetBtn(Settings.FixTrailingBlanks));

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


    case WM_DPICHANGED:
        ResizeDlg_DPIChanged(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:
        switch(LOWORD(wParam)) {
        case IDOK: {
            int* piOption = reinterpret_cast<int*>(GetWindowLongPtr(hwnd, DWLP_USER));
            *piOption = static_cast<int>(SendDlgItemMessage(hwnd,IDC_EOLMODELIST,CB_GETCURSEL,0,0));
            Settings.WarnInconsistEOLs = IsButtonChecked(hwnd,IDC_WARN_INCONSISTENT_EOLS);
            Settings.FixLineEndings = IsButtonChecked(hwnd,IDC_CONSISTENT_EOLS);
            Settings.FixTrailingBlanks = IsButtonChecked(hwnd,IDC_AUTOSTRIPBLANKS);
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
//  SelectDefLineEndingDlg()
//
bool SelectDefLineEndingDlg(HWND hwnd, LPARAM piOption)
{
    INT_PTR const iResult = ThemedDialogBoxParam(Globals.hLngResContainer,
                            MAKEINTRESOURCE(IDD_MUI_DEFEOLMODE),
                            hwnd,
                            SelectDefLineEndingDlgProc,
                            piOption);

    return IsYesOkay(iResult);
}



//=============================================================================
//
//  WarnLineEndingDlgProc()
//
//
static INT_PTR CALLBACK WarnLineEndingDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {
        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            SetWindowTheme(GetDlgItem(hwnd, IDC_WARN_INCONSISTENT_EOLS), L"", L""); // remove theme for BS_AUTORADIOBUTTON
        }
#endif

        const EditFileIOStatus* const fioStatus = reinterpret_cast<EditFileIOStatus*>(lParam);
        int const iEOLMode = fioStatus->iEOLMode;

        // Load options
        WCHAR wch[128];
        for (int i = 0; i < 3; i++) {
            GetLngString(IDS_MUI_EOLMODENAME_CRLF + i, wch, COUNTOF(wch));
            SendDlgItemMessage(hwnd, IDC_EOLMODELIST, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wch));
        }

        SendDlgItemMessage(hwnd, IDC_EOLMODELIST, CB_SETCURSEL, iEOLMode, 0);
        SendDlgItemMessage(hwnd, IDC_EOLMODELIST, CB_SETEXTENDEDUI, TRUE, 0);

        WCHAR tchFmt[128];
        for (int i = 0; i < 3; ++i) {
            WCHAR tchLn[32];
            StringCchPrintf(tchLn, COUNTOF(tchLn), DOCPOSFMTW, fioStatus->eolCount[i]);
            FormatNumberStr(tchLn, COUNTOF(tchLn), 0);
            GetDlgItemText(hwnd, IDC_EOL_SUM_CRLF + i, tchFmt, COUNTOF(tchFmt));
            StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchLn);
            SetDlgItemText(hwnd, IDC_EOL_SUM_CRLF + i, wch);
        }

        CheckDlgButton(hwnd, IDC_WARN_INCONSISTENT_EOLS, SetBtn(Settings.WarnInconsistEOLs));
        CenterDlgInParent(hwnd, false);

        AttentionBeep(MB_ICONEXCLAMATION);
    }
    return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
    return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
    break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
        case IDCANCEL: {
            auto* status = reinterpret_cast<EditFileIOStatus*>(GetWindowLongPtr(hwnd, DWLP_USER));
            const int iEOLMode = static_cast<int>(SendDlgItemMessage(hwnd, IDC_EOLMODELIST, CB_GETCURSEL, 0, 0));
            status->iEOLMode = iEOLMode;
            Settings.WarnInconsistEOLs = IsButtonChecked(hwnd, IDC_WARN_INCONSISTENT_EOLS);
            EndDialog(hwnd, LOWORD(wParam));
        }
        break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  WarnLineEndingDlg()
//
bool WarnLineEndingDlg(HWND hwnd, EditFileIOStatus* fioStatus)
{
    INT_PTR const iResult = ThemedDialogBoxParam(Globals.hLngResContainer,
                                MAKEINTRESOURCE(IDD_MUI_WARNLINEENDS),
                                hwnd,
                                WarnLineEndingDlgProc,
                                reinterpret_cast<LPARAM>(fioStatus));
    return IsYesOkay(iResult);
}


//=============================================================================
//
//  WarnIndentationDlgProc()
//
static INT_PTR CALLBACK WarnIndentationDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch (umsg) {
    case WM_INITDIALOG: {

        SetWindowLongPtr(hwnd, DWLP_USER, static_cast<LONG_PTR>(lParam));

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_INDENT_BY_SPCS, IDC_INDENT_BY_TABS, IDC_WARN_INCONSISTENT_INDENTS,
                                IDC_STATIC, IDC_STATIC2
                              };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        const EditFileIOStatus* const fioStatus = reinterpret_cast<EditFileIOStatus*>(lParam);

        WCHAR wch[128];
        WCHAR tchFmt[128];
        WCHAR tchCnt[64];

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), L"%i", Globals.fvCurFile.iTabWidth);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_WIDTH_TAB, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_WIDTH_TAB, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), L"%i", Globals.fvCurFile.iIndentWidth);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_WIDTH_SPC, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_WIDTH_SPC, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), DOCPOSFMTW, fioStatus->indentCount[I_TAB_LN]);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_SUM_TAB, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_SUM_TAB, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), DOCPOSFMTW, fioStatus->indentCount[I_SPC_LN]);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_SUM_SPC, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_SUM_SPC, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), DOCPOSFMTW, fioStatus->indentCount[I_MIX_LN]);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_SUM_MIX, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_SUM_MIX, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), DOCPOSFMTW, fioStatus->indentCount[I_TAB_MOD_X]);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_TAB_MODX, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_TAB_MODX, wch);

        StringCchPrintf(tchCnt, COUNTOF(tchCnt), DOCPOSFMTW, fioStatus->indentCount[I_SPC_MOD_X]);
        FormatNumberStr(tchCnt, COUNTOF(tchCnt), 0);
        GetDlgItemText(hwnd, IDC_INDENT_SPC_MODX, tchFmt, COUNTOF(tchFmt));
        StringCchPrintf(wch, COUNTOF(wch), tchFmt, tchCnt);
        SetDlgItemText(hwnd, IDC_INDENT_SPC_MODX, wch);

        CheckDlgButton(hwnd, Globals.fvCurFile.bTabsAsSpaces ? IDC_INDENT_BY_SPCS : IDC_INDENT_BY_TABS, true);
        CheckDlgButton(hwnd, IDC_WARN_INCONSISTENT_INDENTS, SetBtn(Settings.WarnInconsistentIndents));
        CenterDlgInParent(hwnd, false);

        AttentionBeep(MB_ICONEXCLAMATION);
    }
    return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

CASE_WM_CTLCOLOR_SET:
    return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
    break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK: {
            auto* fioStatus = reinterpret_cast<EditFileIOStatus*>(GetWindowLongPtr(hwnd, DWLP_USER));
            fioStatus->iGlobalIndent = IsButtonChecked(hwnd, IDC_INDENT_BY_TABS) ? I_TAB_LN : I_SPC_LN;
            Settings.WarnInconsistentIndents = IsButtonChecked(hwnd, IDC_WARN_INCONSISTENT_INDENTS);
            EndDialog(hwnd, IDOK);
        }
        break;

        case IDCANCEL: {
            auto* fioStatus = reinterpret_cast<EditFileIOStatus*>(GetWindowLongPtr(hwnd, DWLP_USER));
            fioStatus->iGlobalIndent = I_MIX_LN;
            Settings.WarnInconsistentIndents = IsButtonChecked(hwnd, IDC_WARN_INCONSISTENT_INDENTS);
            EndDialog(hwnd, IDCANCEL);
        }
        break;
        }
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  WarnIndentationDlg()
//
bool WarnIndentationDlg(HWND hwnd, EditFileIOStatus* fioStatus)
{
    INT_PTR const iResult = ThemedDialogBoxParam(Globals.hLngResContainer,
                                MAKEINTRESOURCE(IDD_MUI_WARNINDENTATION),
                                hwnd,
                                WarnIndentationDlgProc,
                                reinterpret_cast<LPARAM>(fioStatus));
    return IsYesOkay(iResult);
}



//=============================================================================
//
//  AutoSaveBackupSettingsDlgProc()
//
static INT_PTR CALLBACK AutoSaveBackupSettingsDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    UNREFERENCED_PARAMETER(lParam);

    switch (umsg) {
    case WM_INITDIALOG: {

        //SetWindowLongPtr(hwnd, DWLP_USER, (LONG_PTR)lParam);

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_AS_BACKUP_OPENFOLDER));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { IDC_AUTOSAVE_ENABLE, IDC_AUTOSAVE_INTERVAL, IDC_AUTOSAVE_SUSPEND, IDC_AUTOSAVE_SHUTDOWN,
                IDC_AS_BACKUP_ENABLE, IDC_AS_BACKUP_AUTOSAVE, IDC_AS_BACKUP_SIDEBYSIDE, IDC_STATIC, IDC_STATIC2, IDC_STATIC3 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        CheckDlgButton(hwnd, IDC_AUTOSAVE_ENABLE, SetBtn(Settings.AutoSaveOptions & ASB_Periodic));
        CheckDlgButton(hwnd, IDC_AUTOSAVE_SUSPEND, SetBtn(Settings.AutoSaveOptions & ASB_Suspend));
        CheckDlgButton(hwnd, IDC_AUTOSAVE_SHUTDOWN, SetBtn(Settings.AutoSaveOptions & ASB_Shutdown));

        DialogEnableControl(hwnd, IDC_STATIC2, IsButtonChecked(hwnd, IDC_AUTOSAVE_ENABLE));
        DialogEnableControl(hwnd, IDC_AUTOSAVE_INTERVAL, IsButtonChecked(hwnd, IDC_AUTOSAVE_ENABLE));

        CheckDlgButton(hwnd, IDC_AS_BACKUP_ENABLE, SetBtn(Settings.AutoSaveOptions & ASB_Backup));
        CheckDlgButton(hwnd, IDC_AS_BACKUP_AUTOSAVE, SetBtn(Settings.AutoSaveOptions & ASB_OnAutoSave));
        CheckDlgButton(hwnd, IDC_AS_BACKUP_SIDEBYSIDE, SetBtn(Settings.AutoSaveOptions & ASB_SideBySide));

        DialogEnableControl(hwnd, IDC_AS_BACKUP_AUTOSAVE, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));
        DialogEnableControl(hwnd, IDC_AS_BACKUP_SIDEBYSIDE, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));
        DialogEnableControl(hwnd, IDC_AS_BACKUP_OPENFOLDER, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));

        WCHAR      wch[32];
        const UINT seconds = Settings.AutoSaveInterval / 1000;
        const UINT milliseconds = Settings.AutoSaveInterval % 1000;
        if (milliseconds) {
            StringCchPrintf(wch, COUNTOF(wch), L"%u.%03u", seconds, milliseconds);
        }
        else {
            StringCchPrintf(wch, COUNTOF(wch), L"%u", seconds);
        }
        SetDlgItemText(hwnd, IDC_AUTOSAVE_INTERVAL, wch);

        CenterDlgInParent(hwnd, false);
    }
    return TRUE;


#ifdef D_NP3_WIN10_DARK_MODE

    CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hwnd, darkModeEnabled);
            RefreshTitleBarThemeColor(hwnd);

            int const buttons[] = { IDOK, IDCANCEL, IDC_AS_BACKUP_OPENFOLDER };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hwnd, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif


    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK: {
            int options = ASB_None;
            options |= IsButtonChecked(hwnd, IDC_AUTOSAVE_ENABLE) ? ASB_Periodic : ASB_None;
            options |= IsButtonChecked(hwnd, IDC_AUTOSAVE_SUSPEND) ? ASB_Suspend : ASB_None;
            options |= IsButtonChecked(hwnd, IDC_AUTOSAVE_SHUTDOWN) ? ASB_Shutdown : ASB_None;

            options |= IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE) ? ASB_Backup : ASB_None;
            options |= IsButtonChecked(hwnd, IDC_AS_BACKUP_SIDEBYSIDE) ? ASB_OnAutoSave : ASB_None;
            options |= IsButtonChecked(hwnd, IDC_AS_BACKUP_SIDEBYSIDE) ? ASB_SideBySide : ASB_None;

            Settings.AutoSaveOptions = static_cast<AutoSaveBackupOptions>(options);

            char chInterval[32];
            GetDlgItemTextA(hwnd, IDC_AUTOSAVE_INTERVAL, chInterval, COUNTOF(chInterval));
            auto const result = np3::tinyexpr::evaluate(chInterval, false);
            auto interval = static_cast<float>(result.value);
            if (result.error) {
                WCHAR wch[32];
                GetDlgItemText(hwnd, IDC_AUTOSAVE_INTERVAL, wch, COUNTOF(wch));
                StrToFloatEx(wch, &interval);
            }
            Settings.AutoSaveInterval = std::clamp<int>(f2int(interval * 1000.0f), 2000, USER_TIMER_MAXIMUM);
            EndDialog(hwnd, IDOK);
        } break;

        case IDC_AS_BACKUP_OPENFOLDER: {
            WCHAR szTitle[SMALL_BUFFER] = { L'\0' };
            GetLngString(IDS_MUI_FAVORITES, szTitle, COUNTOF(szTitle));
            std::wstring directory(Paths.WorkingDirectory);
            DWORD const error = Path_BrowseDirectoryText(hwnd, szTitle, directory);
            if (error == ERROR_SUCCESS) {
                InfoBoxLng(MB_ICONINFORMATION, nullptr, IDS_MUI_LOADFILE, directory.c_str());
                // change dir
            }
            else if (error != ERROR_CANCELLED) {
                InfoBoxLastError(L"Path_BrowseDirectoryText", error);
            }
        } break;

        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        case IDC_AUTOSAVE_ENABLE:
            DialogEnableControl(hwnd, IDC_STATIC2, IsButtonChecked(hwnd, IDC_AUTOSAVE_ENABLE));
            DialogEnableControl(hwnd, IDC_AUTOSAVE_INTERVAL, IsButtonChecked(hwnd, IDC_AUTOSAVE_ENABLE));
            break;

        case IDC_AS_BACKUP_ENABLE:
            DialogEnableControl(hwnd, IDC_AS_BACKUP_AUTOSAVE, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));
            DialogEnableControl(hwnd, IDC_AS_BACKUP_SIDEBYSIDE, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));
            DialogEnableControl(hwnd, IDC_AS_BACKUP_OPENFOLDER, IsButtonChecked(hwnd, IDC_AS_BACKUP_ENABLE));
            break;

        default:
            return FALSE;
        }
        return TRUE;

    }
    return FALSE;
}


bool AutoSaveBackupSettingsDlg(HWND hwnd)
{
    INT_PTR const iResult = ThemedDialogBoxParam(Globals.hLngResContainer,
                                MAKEINTRESOURCE(IDD_MUI_AUTOSAVE_BACKUP),
                                hwnd, 
                                AutoSaveBackupSettingsDlgProc,
                                0);

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  RelAdjustRectForDPI()
//
void RelAdjustRectForDPI(LPRECT rc, const UINT oldDPI, const UINT newDPI) {
    if (oldDPI == newDPI) { return; }
    float const scale = static_cast<float>(newDPI) / static_cast<float>(oldDPI != 0 ? oldDPI : 1);
    LONG const oldWidth = (rc->right - rc->left);
    LONG const oldHeight = (rc->bottom - rc->top);
    LONG const newWidth = lroundf(static_cast<float>(oldWidth) * scale);
    LONG const newHeight = lroundf(static_cast<float>(oldHeight) * scale);
    rc->left -= (newWidth - oldWidth) >> 1;
    rc->right = rc->left + newWidth;
    rc->top -= (newHeight - oldHeight) >> 1;
    rc->bottom = rc->top + newHeight;
}


//=============================================================================
//
//  MapRectClientToWndCoords()
//
void MapRectClientToWndCoords(HWND hwnd, LPRECT rc)
{
    // map to screen (left-top as point)
    MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(rc), 2);

    RECT scrc;
    GetWindowRect(hwnd, &scrc);

    // map to window coords by substracting the window coord origin in screen coords.
    OffsetRect(rc, -scrc.left, -scrc.top);
}


//=============================================================================
//
//  GetMonitorInfoFromRect()
//
bool GetMonitorInfoFromRect(const LPRECT rc, MONITORINFO *hMonitorInfo) {

    bool result = false;
    if (hMonitorInfo) {
        HMONITOR const hMonitor = MonitorFromRect(rc, MONITOR_DEFAULTTONEAREST);
        ZeroMemory(hMonitorInfo, sizeof(MONITORINFO));
        hMonitorInfo->cbSize = sizeof(MONITORINFO);
        if (!GetMonitorInfo(hMonitor, hMonitorInfo)) {
            RECT _rc = { 0, 0, 0, 0 };
            if (SystemParametersInfo(SPI_GETWORKAREA, 0, &_rc, 0) != 0) {
                hMonitorInfo->rcWork = _rc;
                SetRect(&(hMonitorInfo->rcMonitor), 0, 0, _rc.right, _rc.bottom);
                result = true;
            }
        } else {
            result = true;
        }
    }
    return result;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  WinInfoToScreenCoord()
//
void WinInfoToScreenCoord(WININFO *pWinInfo) {
    if (pWinInfo) {
        MONITORINFO mi = { sizeof(MONITORINFO) };
        RECT rc = { 0 };
        RectFromWinInfo(pWinInfo, &rc);
        if (GetMonitorInfoFromRect(&rc, &mi)) {
            pWinInfo->x += (mi.rcWork.left - mi.rcMonitor.left);
            pWinInfo->y += (mi.rcWork.top - mi.rcMonitor.top);
        }
    }
}


//=============================================================================
//
//  GetWindowRectEx()
//
bool GetWindowRectEx(HWND hwnd, LPRECT pRect) {

    bool bMainWndTray = false;
    if (Globals.hwndMain == hwnd) {
        bMainWndTray = Settings.MinimizeToTray && Globals.bMinimizedToTray;
    }
    bool const res = bMainWndTray ? GetTrayWndRect(pRect) : GetWindowRect(hwnd, pRect);

    WINDOWPLACEMENT wndpl = { sizeof(WINDOWPLACEMENT) };
    GetWindowPlacement(hwnd, &wndpl);

    switch (wndpl.showCmd) {
    case SW_HIDE:
    case SW_SHOWMINIMIZED:
        if (res) {
            POINT pt = { 0 };
            GetCursorPos(&pt);
            pRect->left = pRect->right = pt.x;
            pRect->top = pRect->bottom = pt.y;
            return res;
        }
        break;

    case SW_SHOWMAXIMIZED:
    case SW_MAX: {
        MONITORINFO mi = { sizeof(MONITORINFO) };
        GetMonitorInfoFromRect(pRect, &mi);
        *pRect = mi.rcWork;
    } break;

    default:
        break;
    }
    return res;
}


//=============================================================================
//
//  FitIntoMonitorGeometry()
//
void FitIntoMonitorGeometry(LPRECT pRect, WININFO *pWinInfo, SCREEN_MODE mode, bool bTopLeft) {

    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfoFromRect(pRect, &mi);

    if (mode == SCREEN_MODE::SCR_FULL_SCREEN) {
        SetRect(pRect, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom);
        // monitor coord -> screen coord
        pWinInfo->x = mi.rcMonitor.left - (mi.rcWork.left - mi.rcMonitor.left);
        pWinInfo->y = mi.rcMonitor.top - (mi.rcWork.top - mi.rcMonitor.top);
        pWinInfo->cx = (mi.rcMonitor.right - mi.rcMonitor.left);
        pWinInfo->cy = (mi.rcMonitor.bottom - mi.rcMonitor.top);
        pWinInfo->max = true;
        //~pWinInfo->dpi = Scintilla_GetWindowDPI(hwnd); // don't change
    } else {
        WININFO wi = *pWinInfo;
        WinInfoToScreenCoord(&wi);

        // expand allowed bounds by DWM extended frame (invisible border)
        // so Aero-snapped positions are not clipped
        int const cxBorder = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
        int const cyBorder = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
        RECT rcAllow = mi.rcWork;
        InflateRect(&rcAllow, cxBorder, cyBorder);

        // fit into area
        if (wi.x < rcAllow.left) {
            wi.x = rcAllow.left;
        }
        if (wi.y < rcAllow.top) {
            wi.y = rcAllow.top;
        }
        if (bTopLeft && (((wi.x + wi.cx) > rcAllow.right) || 
                         ((wi.y + wi.cy) > rcAllow.bottom))) {
            wi.y = rcAllow.top;
            wi.x = rcAllow.left;
        } else {
            if ((wi.x + wi.cx) > rcAllow.right) {
                wi.x -= (wi.x + wi.cx - rcAllow.right);
                if (wi.x < rcAllow.left) {
                    wi.x = rcAllow.left;
                }
                if ((wi.x + wi.cx) > rcAllow.right) {
                    wi.cx = rcAllow.right - wi.x;
                }
            }
            if ((wi.y + wi.cy) > rcAllow.bottom) {
                wi.y -= (wi.y + wi.cy - rcAllow.bottom);
                if (wi.y < rcAllow.top) {
                    wi.y = rcAllow.top;
                }
                if ((wi.y + wi.cy) > rcAllow.bottom) {
                    wi.cy = rcAllow.bottom - wi.y;
                }
            }
        }
        RectFromWinInfo(&wi, pRect);
        // screen coord -> work area coord
        pWinInfo->x = wi.x - (mi.rcWork.left - mi.rcMonitor.left);
        pWinInfo->y = wi.y - (mi.rcWork.top - mi.rcMonitor.top);
        pWinInfo->cx = wi.cx;
        pWinInfo->cy = wi.cy;
        //~pWinInfo->dpi = Scintilla_GetWindowDPI(hwnd); // don't change
    }
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  GetMyWindowPlacement()
//
WININFO GetMyWindowPlacement(HWND hwnd, MONITORINFO *hMonitorInfo, const int offset, const bool bFullVisible) {
    RECT rc;
    GetWindowRect(hwnd, &rc);

    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfoFromRect(&rc, &mi);

    // set monitor info
    if (hMonitorInfo) {
        if (hMonitorInfo->cbSize == mi.cbSize) {
            *hMonitorInfo = mi;
        } else {
            GetMonitorInfoFromRect(&rc, hMonitorInfo);
        }
    }

    WINDOWPLACEMENT wndpl = { sizeof(WINDOWPLACEMENT) };
    GetWindowPlacement(hwnd, &wndpl);

    // corrections in case of aero snapped position
    if (SW_SHOWNORMAL == wndpl.showCmd) {
        LONG const width = rc.right - rc.left;
        LONG const height = rc.bottom - rc.top;
        rc.left -= (mi.rcWork.left - mi.rcMonitor.left);
        rc.right = rc.left + width;
        rc.top -= (mi.rcWork.top - mi.rcMonitor.top);
        rc.bottom = rc.top + height;
        wndpl.rcNormalPosition = rc;
    }

    WININFO wi = { 0 };
    wi.x = wndpl.rcNormalPosition.left + offset;
    wi.y = wndpl.rcNormalPosition.top + offset;
    wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
    wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
    wi.max = (hwnd ? IsZoomed(hwnd) : false) || (wndpl.flags & WPF_RESTORETOMAXIMIZED);
    wi.zoom = hwnd ? NP3_GetZoomPercent() : NP3_DEFAULT_ZOOM;
    wi.dpi = Scintilla_GetWindowDPI(hwnd);

    if (bFullVisible) {
        RECT rci;
        RectFromWinInfo(&wi, &rci);
        FitIntoMonitorGeometry(&rci, &wi, SCREEN_MODE::SCR_NORMAL, false);
    }
    return wi;
}


//=============================================================================
//
//  WindowPlacementFromInfo()
//
//
WINDOWPLACEMENT WindowPlacementFromInfo(HWND hwnd, const WININFO* pWinInfo, SCREEN_MODE mode, UINT nCmdShow)
{
    WINDOWPLACEMENT wndpl = {0};
    wndpl.length = sizeof(WINDOWPLACEMENT);
    wndpl.flags = WPF_ASYNCWINDOWPLACEMENT;

    WININFO winfo = INIT_WININFO;
    if (pWinInfo) {
        winfo = *pWinInfo;
        if (Settings2.LaunchInstanceFullVisible) {
            RECT rc = { 0 };
            RectFromWinInfo(pWinInfo, &rc);
            FitIntoMonitorGeometry(&rc, &winfo, mode, false);
        }
        if (pWinInfo->max) {
            wndpl.flags &= WPF_RESTORETOMAXIMIZED;
        }
    } else {
        RECT rc = { 0 };
        if (hwnd) {
            GetWindowRect(hwnd, &rc);
        }
        else {
            GetWindowRect(GetDesktopWindow(), &rc);
        }
        if (Settings2.LaunchInstanceFullVisible) {
            FitIntoMonitorGeometry(&rc, &winfo, mode, false);
        } else {
            WinInfoFromRect(&rc, &winfo);
        }
    }
    wndpl.showCmd = nCmdShow;
    RectFromWinInfo(&winfo, &(wndpl.rcNormalPosition));
    return wndpl;
}

//=============================================================================
//
//  SnapToWinInfoPos()
//  Aligns Notepad3 to the given window position on the screen
//
static bool s_bPrevFullScreenFlag = false;

void SnapToWinInfoPos(HWND hwnd, const WININFO winInfo, SCREEN_MODE mode, UINT nCmdShow)
{
    if (!hwnd) {
        return;
    }
    static bool            s_bPrevShowTitlebar = true;
    static bool            s_bPrevShowMenubar = true;
    static bool            s_bPrevShowToolbar = true;
    static bool            s_bPrevShowStatusbar = true;
    static bool            s_bPrevAlwaysOnTop = false;
    static WINDOWPLACEMENT s_wndplPrev = { 0 };
    s_wndplPrev.length = sizeof(WINDOWPLACEMENT);

    DWORD const dwRmvFScrStyle = WS_OVERLAPPEDWINDOW | WS_BORDER;

    DWORD const dwStyle = GetWindowLong(hwnd, GWL_STYLE);
    RECT  rcCurrent;
    GetWindowRect(hwnd, &rcCurrent);

    if ((mode == SCREEN_MODE::SCR_NORMAL) || s_bPrevFullScreenFlag) {
        SetWindowLong(hwnd, GWL_STYLE, dwStyle | dwRmvFScrStyle);
        if (s_bPrevFullScreenFlag) {
            SetWindowPlacement(hwnd, &s_wndplPrev); // 1st set correct screen (DPI Aware)
            SetWindowPlacement(hwnd, &s_wndplPrev); // 2nd resize position to correct DPI settings
            Settings.ShowTitlebar = s_bPrevShowTitlebar;
            Settings.ShowMenubar = s_bPrevShowMenubar;
            Settings.ShowToolbar = s_bPrevShowToolbar;
            Settings.ShowStatusbar = s_bPrevShowStatusbar;
            Settings.AlwaysOnTop = s_bPrevAlwaysOnTop;
        }
        else {
            WINDOWPLACEMENT wndpl = WindowPlacementFromInfo(hwnd, &winInfo, mode, nCmdShow);
            if (HasDrawAnimation() && wndpl.showCmd) {
                DrawAnimatedRects(hwnd, IDANI_CAPTION, &rcCurrent, &wndpl.rcNormalPosition);
            } else {
                ShowWindow(hwnd, SW_HIDE);
            }
            SetWindowPlacement(hwnd, &wndpl); // 1st set correct screen (DPI Aware)
            RelAdjustRectForDPI(&wndpl.rcNormalPosition, winInfo.dpi, Scintilla_GetWindowDPI(hwnd));
            SetWindowPlacement(hwnd, &wndpl); // 2nd resize position to correct DPI settings
            ShowWindow(hwnd, wndpl.showCmd);
        }
        SetWindowPos(hwnd, Settings.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        s_bPrevFullScreenFlag = false;
    }
    else { // full screen mode
        s_bPrevShowTitlebar = Settings.ShowTitlebar;
        s_bPrevShowMenubar = Settings.ShowMenubar;
        s_bPrevShowToolbar = Settings.ShowToolbar;
        s_bPrevShowStatusbar = Settings.ShowStatusbar;
        s_bPrevAlwaysOnTop = Settings.AlwaysOnTop;
        GetWindowPlacement(hwnd, &s_wndplPrev);
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowLong(hwnd, GWL_STYLE, dwStyle & ~dwRmvFScrStyle);
        WINDOWPLACEMENT const wndpl = WindowPlacementFromInfo(hwnd, nullptr, mode, nCmdShow);
        if (HasDrawAnimation() && wndpl.showCmd) {
            DrawAnimatedRects(hwnd, IDANI_CAPTION, &rcCurrent, &wndpl.rcNormalPosition);
        } else {
            ShowWindow(hwnd, SW_HIDE);
        }
        SetWindowPlacement(hwnd, &wndpl);
        SetWindowPos(hwnd, HWND_TOPMOST, mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        ShowWindow(hwnd, wndpl.showCmd);
        Settings.ShowTitlebar = Settings.ShowMenubar = Settings.ShowToolbar = Settings.ShowStatusbar = false;
        Settings.AlwaysOnTop = true;
        s_bPrevFullScreenFlag = true;
    }
    SetMenu(hwnd, (Settings.ShowMenubar ? Globals.hMainMenu : nullptr));
    DrawMenuBar(hwnd);
    ShowWindow(Globals.hwndRebar, (Settings.ShowToolbar ? SW_RESTORE : SW_HIDE));

    UpdateUI(hwnd);
}


//=============================================================================
//
//  RestorePrevScreenPos()
//
void RestorePrevScreenPos(HWND hwnd)
{
    if (hwnd == Globals.hwndMain) {
        if (s_bPrevFullScreenFlag) {
            SendWMCommand(hwnd, CMD_FULLSCRWINPOS);
        }
    }
}


//=============================================================================
//
//  DialogNewWindow()
//
static void _PrepareNewWindowArguments(HWND hwnd, LPCWSTR filePath, WININFO* wi, std::wstring& result)
{
    WCHAR wch[SMALL_BUFFER + 32] = { L'\0' }; // fits -appid="<AppUserModelID>"
    StringCchPrintf(wch, COUNTOF(wch), L"-appid=\"%s\"", Settings2.AppUserModelID);
    std::wstring parameters = wch;
    auto const appendQuotedPath = [&parameters](LPCWSTR text) {
        bool const needsQuotes = text[0] != L'"';
        if (needsQuotes) { parameters += L'"'; }
        parameters += text;
        if (needsQuotes) { parameters += L'"'; }
    };

    StringCchPrintf(wch, COUNTOF(wch), L" -sysmru=\"%i\"", (Flags.ShellUseSystemMRU ? 1 : 0));
    parameters += wch;
    if (!Paths.IniFile.empty()) {
        parameters += L" -f ";
        appendQuotedPath(Paths.IniFile.c_str());
    } else {
        parameters += L" -f0";
    }
    parameters += Flags.bSingleFileInstance ? L" -ns" : L" -n";

    if (!Flags.bStickyWindowPosition) { // sticky: new instance takes the frozen INI placement
        WININFO const _wi = wi ? *wi : GetMyWindowPlacement(hwnd, nullptr, Settings2.LaunchInstanceWndPosOffset, Settings2.LaunchInstanceFullVisible);
        StringCchPrintf(wch, COUNTOF(wch), L" -pos " WINDOWPOS_STRGFORMAT L",%i", _wi.x, _wi.y, _wi.cx, _wi.cy, _wi.dpi, static_cast<int>(_wi.max), _wi.zoom);
        parameters += wch;
    }

    if (StrIsNotEmpty(filePath)) {
        parameters += L" ";
        appendQuotedPath(filePath);
    }
    result.swap(parameters);
}

bool DialogNewWindow(HWND hwnd, bool bSaveBeforeOpen, LPCWSTR filePath, WININFO* wi)
{
    if (bSaveBeforeOpen && !FileSave(FSF_Ask)) {
        return false;
    }
    std::wstring executable;
    if (!Path_GetModuleFilePathText(executable)) {
        InfoBoxLastError(L"DialogNewWindow", ERROR_FILE_NOT_FOUND);
        return false;
    }
    std::wstring parameters;
    _PrepareNewWindowArguments(hwnd, filePath, wi, parameters);
    SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
    sei.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOZONECHECKS;
    sei.hwnd = hwnd;
    sei.lpVerb = nullptr;
    sei.lpFile = executable.c_str();
    sei.lpParameters = parameters.c_str();
    sei.lpDirectory = Paths.WorkingDirectory.c_str();
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei);
}


//=============================================================================
//
//  DialogFileBrowse()
//
//
void DialogFileBrowse(HWND hwnd)
{
    DWORD const error = [&]() -> DWORD {
        std::wstring params(PATHLONG_MAX_CCH, L'\0');
        std::wstring exe(PATHLONG_MAX_CCH, L'\0');
        if (!Settings2.FileBrowserPath.empty()) {
            if (Settings2.FileBrowserPath.size() >= PATHLONG_MAX_CCH) {
                return ERROR_INSUFFICIENT_BUFFER;
            }
            ExtractFirstArgument(Settings2.FileBrowserPath.c_str(), exe.data(), params.data(), PATHLONG_MAX_CCH);
            exe.resize(wcslen(exe.c_str()));
            if (Path_ExpandToolSetting(exe) != ERROR_SUCCESS) {
                return ERROR_INVALID_DATA;
            }
        }
        else {
            exe.clear();
        }
        params.resize(wcslen(params.c_str()));
        if (StrStrIW(exe.c_str(), L"explorer.exe") && params.empty()) {
            SendWMCommand(hwnd, IDM_FILE_EXPLORE_DIR);
            return ERROR_SUCCESS;
        }
        if (exe.empty()) { exe.assign(Constants.FileBrowserMiniPath); }
        if (Path_IsRelativePath(exe.c_str())) {
            std::wstring browser(Paths.ModuleDirectory);
            Path_AppendText(browser, exe.c_str());
            if (IsExistingFile(Path_GetFileAttributesPath(browser.c_str()))) { exe.swap(browser); }
        }
        if (!Paths.CurrentFile.empty()) {
            if (!params.empty()) { params.push_back(L' '); }
            Path_AppendQuotedSpaces(params, Paths.CurrentFile, true);
            if (params.size() >= PATHLONG_MAX_CCH) { return ERROR_INSUFFICIENT_BUFFER; }
        }
        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOZONECHECKS;
        sei.hwnd = hwnd;
        sei.lpFile = exe.c_str();
        sei.lpParameters = params.c_str();
        sei.nShow = SW_SHOWNORMAL;
        ShellExecuteExW(&sei);
        if (reinterpret_cast<INT_PTR>(sei.hInstApp) < 32) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_BROWSE);
        }
        return ERROR_SUCCESS;
    }();
    if (error != ERROR_SUCCESS) { InfoBoxLastError(L"DialogFileBrowse", error); }
}


//=============================================================================
//
//  DialogGrepWin() - Prerequisites
//
//

struct grepWin_t {
    const WCHAR* const key;
    const WCHAR* const val;
};

static grepWin_t grepWinIniSettings[] = {
    { L"AllSize",           L"0" },
    { L"CheckForUpdates",   L"0" },
    { L"CreateBackup",      L"1" },
    { L"DateLimit",         L"0" },
    { L"IncludeBinary",     L"0" },
    { L"IncludeHidden",     L"1" },
    { L"IncludeSubfolders", L"1" },
    { L"IncludeSystem",     L"1" },
    { L"onlyone",           L"1" },
    { L"showcontent",       L"1" },
    { L"Size",           L"2000" },
    { L"UseFileMatchRegex", L"0" },
    { L"UTF8",              L"1" }
};

static void _PrepareGrepWinArguments(bool portableApps, bool iniExists, LPCWSTR options,
    LPCWSTR searchPattern, LPCWSTR iniPath, std::wstring_view searchDir, std::wstring& result)
{
    std::wstring args = portableApps ? L"/content " : L"/portable /content ";
    args += options;
    if (!portableApps && iniExists) {
        args += L" /searchini:\"";
        args += iniPath;
        args += L"\" /name:\"np3cmds\"";
    }
    else {
        args += L" /searchfor:\"";
        LPCWSTR p = searchPattern ? searchPattern : L"";
        while (*p) {
            size_t slashes = 0;
            while (*p == L'\\') {
                ++slashes;
                ++p;
            }
            if (*p == L'"' || !*p) {
                args.append(slashes, L'\\');
            }
            args.append(slashes, L'\\');
            if (*p == L'"') {
                args += L'\\';
            }
            if (*p) {
                args += *p++;
            }
        }
        args += L'"';
    }
    args += L" /searchpath:\"";
    args += searchDir;
    args += L'"';
    result.swap(args);
}

// Leaves language unchanged on failure.
static DWORD _PrepareGrepWinLanguagePath(std::wstring& language, LPCWSTR directory, bool portableApps)
{
    assert(directory);
    if (!portableApps) { return Path_CanonicalizeText(language, directory); }
    std::wstring base(directory);
    Path_AppendText(base, L"App");
    Path_AppendText(base, L"GrepWin");
    return Path_CanonicalizeText(language, base.c_str());
}

static DWORD _UpdateGrepWinLanguage(LPCWSTR section, LPCWSTR defaultLanguage, LPCWSTR directory, bool portableApps)
{
    std::wstring text(PATHLONG_MAX_CCH + 1, L'\0');
    size_t const length = IniSectionGetString(section, L"languagefile", defaultLanguage ? defaultLanguage : L"",
                                              text.data(), text.size());
    // The INI reader can omit a trailing high surrogate, hiding one code unit.
    if (length >= PATHLONG_MAX_CCH - 1) { return ERROR_INSUFFICIENT_BUFFER; }
    text.resize(length);
    if (text.empty()) {
        IniSectionDelete(section, L"languagefile", false);
    }
    else if (defaultLanguage) {
        DWORD const error = _PrepareGrepWinLanguagePath(text, directory, portableApps);
        if (error != ERROR_SUCCESS) {
            return error;
        }
        IniSectionSetString(section, L"languagefile", text.c_str());
    }
    return ERROR_SUCCESS;
}

static bool _PrepareGrepWinEditorCommand(std::wstring& command)
{
    std::wstring result;
    if (!Path_GetModuleFilePathText(result)) { return false; }
    result += L" /g %line% - %path%";
    command.swap(result);
    return true;
}

void DialogGrepWin(HWND hwnd, LPCWSTR searchPattern)
{
    std::wstring exe;
    std::wstring options;
    exe.resize(PATHLONG_MAX_CCH);
    options.resize(PATHLONG_MAX_CCH);
    // find grepWin executable
    if (!Settings2.GrepWinPath.empty()) {
        if (Settings2.GrepWinPath.size() >= PATHLONG_MAX_CCH) {
            InfoBoxLastError(L"DialogGrepWin", ERROR_INSUFFICIENT_BUFFER);
            return;
        }
        ExtractFirstArgument(Settings2.GrepWinPath.c_str(), exe.data(), options.data(), PATHLONG_MAX_CCH);
    }
    exe.resize(wcslen(exe.c_str()));
    options.resize(wcslen(options.c_str()));
    if (exe.empty()) {
        // 1st: side-by-side in module directory
        exe.assign(Paths.ModuleDirectory);
        Path_AppendText(exe, L"grepWin");
        Path_AppendText(exe, Constants.FileSearchGrepWin);
    }
    // A failed query is reported rather than read as a missing executable or INI file.
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD queried = Path_QueryAttributesPath(exe.c_str(), &attributes);
    if (queried != ERROR_SUCCESS) {
        InfoBoxLastError(L"DialogGrepWin", queried);
        return;
    }
    if (!IsExistingFile(attributes.dwFileAttributes)) {
        // 2nd: %APPDATA%\Rizonesoft\Notepad3\grepWin\<exe>
        std::wstring appdata;
        DWORD const error = Path_GetKnownFolderText(FOLDERID_RoamingAppData, appdata);
        if (error == ERROR_OUTOFMEMORY || error == ERROR_INSUFFICIENT_BUFFER) {
            InfoBoxLastError(L"DialogGrepWin", error);
            return;
        }
        if (error == ERROR_SUCCESS) {
            Path_AppendText(appdata, L"Rizonesoft");
            Path_AppendText(appdata, L"Notepad3");
            Path_AppendText(appdata, L"grepWin");
            Path_AppendText(appdata, Constants.FileSearchGrepWin);
            queried = Path_QueryAttributesPath(appdata.c_str(), &attributes);
            if (queried == ERROR_SUCCESS && IsExistingFile(attributes.dwFileAttributes)) {
                exe.swap(appdata);
            }
        }
        if (queried != ERROR_SUCCESS) {
            InfoBoxLastError(L"DialogGrepWin", queried);
            return;
        }
    }

    // working (grepwin.ini) directory
    std::wstring const grepWinDir(Path_DirectoryViewText(exe.c_str()));

    // detect PortableApps installation (grepWinPortable.exe launcher)
    LPCWSTR const wchExeFileName = Path_FindFileNamePath(exe.c_str());
    bool const bIsPortableApps = (wchExeFileName && *wchExeFileName)
        && StrEqualsOrdinalI(wchExeFileName, L"grepWinPortable.exe");


    WIN32_FILE_ATTRIBUTE_DATA exeAttributes;
    DWORD const exeQueried = Path_QueryAttributesPath(exe.c_str(), &exeAttributes);
    if (exeQueried != ERROR_SUCCESS) {
        InfoBoxLastError(L"DialogGrepWin", exeQueried);
    }
    else if (!IsExistingFile(exeAttributes.dwFileAttributes)) {

        InfoBoxLng(MB_ICONWARNING, nullptr, bIsPortableApps ? IDS_MUI_ERR_GREPWIN_PORTAPPS : IDS_MUI_ERR_GREPWIN);

    }
    else {

        // path to grepWin INI-File, based in the executable's directory
        std::wstring grepWinIniPath(grepWinDir);
        if (bIsPortableApps) {
            // PortableApps layout: <app-root>\Data\settings\grepwin.ini
            Path_AppendText(grepWinIniPath, L"Data");
            Path_AppendText(grepWinIniPath, L"settings");
        }
        Path_AppendText(grepWinIniPath, L"grepwin.ini");

        
        // INI-File sections for cmdln settings
        const WCHAR* const np3cmdSection = L"np3cmds";

        // create/modify grepWin INI-File
        ResetIniFileCache();

        if (CreateIniFile(grepWinIniPath.c_str(), nullptr) && LoadIniFileCache(grepWinIniPath.c_str())) {

            // =================================================================
            // preserve [global] user settings from last call
            // =================================================================
            const WCHAR* const globalSection = L"global";

            WCHAR value[SMALL_BUFFER];
            for (auto const& setting : grepWinIniSettings) {
                IniSectionGetString(globalSection, setting.key, setting.val, value, COUNTOF(value));
                IniSectionSetString(globalSection, setting.key, value);
            }

            // get grepWin language
            int lngIdx = -1;
            if (bIsPortableApps) {
                for (unsigned i = 0; i < grepWinLangPortApps_CountOf(); ++i) {
                    if (IsSameLocale(grepWinLangFileNamePortableApps[i].localename, Globals.CurrentLngLocaleName)) {
                        lngIdx = i;
                        break;
                    }
                }
            }
            else {
                for (unsigned i = 0; i < grepWinLang_CountOf(); ++i) {
                    if (IsSameLocale(grepWinLangFileName[i].localename, Globals.CurrentLngLocaleName)) {
                        lngIdx = i;
                        break;
                    }
                }
            }

            LPCWSTR const defaultLanguage = (lngIdx < 0) ? nullptr :
                (bIsPortableApps ? grepWinLangFileNamePortableApps[lngIdx].localename : grepWinLangFileName[lngIdx].localename);
            DWORD const languageError = _UpdateGrepWinLanguage(globalSection, defaultLanguage, grepWinDir.c_str(), bIsPortableApps);
            if (languageError != ERROR_SUCCESS) {
                ResetIniFileCache();
                InfoBoxLastError(L"DialogGrepWin", languageError);
                return;
            }

            IniSectionSetInt(globalSection, L"darkmode", UseDarkMode() ? 1 : 0);

            int const iCaseSens = IniSectionGetInt(globalSection, L"CaseSensitive", ((Settings.EFR_Data.fuFlags & SCFIND_MATCHCASE) != 0) ? 1 : 0);
            IniSectionSetInt(globalSection, L"CaseSensitive", iCaseSens);
            int const iWholeWord = IniSectionGetInt(globalSection, L"WholeWords", ((Settings.EFR_Data.fuFlags & SCFIND_WHOLEWORD) != 0) ? 1 : 0);
            IniSectionSetInt(globalSection, L"WholeWords", iWholeWord);
            int const iUseRegex = IniSectionGetInt(globalSection, L"UseRegex", Settings.EFR_Data.bRegExprSearch ? 1 : 0);
            IniSectionSetInt(globalSection, L"UseRegex", iUseRegex);
            int const idotMLn = IniSectionGetInt(globalSection, L"DotMatchesNewline", ((Settings.EFR_Data.fuFlags & SCFIND_DOT_MATCH_ALL) != 0) ? (Settings.EFR_Data.bRegExprSearch) : 0);
            IniSectionSetInt(globalSection, L"DotMatchesNewline", idotMLn);

            // Notepad3 path (for grepWin's EditorCmd)
            // If grepWin adds a column placeholder, extend /g to use line,column.
            std::wstring editorcmd;
            if (!_PrepareGrepWinEditorCommand(editorcmd)) {
                ResetIniFileCache();
                InfoBoxLastError(L"DialogGrepWin", ERROR_PATH_NOT_FOUND);
                return;
            }
            IniSectionSetString(globalSection, L"editorcmd", editorcmd.c_str());


            // =================================================================
            // [np3cmds]
            // =================================================================
            
            // search pattern
            if (StrIsNotEmpty(searchPattern))
                IniSectionSetString(np3cmdSection, L"searchfor", searchPattern);
            else {
                IniSectionSetString(np3cmdSection, L"searchfor", Settings.EFR_Data.chFindPattern.c_str());
                IniSectionSetString(np3cmdSection, L"replacewith", Settings.EFR_Data.chReplaceTemplate.c_str());
            }

            options += ((Settings.EFR_Data.fuFlags & SCFIND_MATCHCASE) != 0) ? L" /i:no " : L" /i:yes";
            options += ((Settings.EFR_Data.fuFlags & SCFIND_DOT_MATCH_ALL) != 0) ? L" /n:yes" : L" /n:no";
            options += ((Settings.EFR_Data.fuFlags & SCFIND_WHOLEWORD) != 0) ? L" /wholewords:yes" : L" /wholewords:no";
            options += Settings.EFR_Data.bRegExprSearch ? L" /regex:yes" : L" /regex:no";


            // =================================================================
            // [settings]
            // =================================================================
            const WCHAR* const settingsSection = L"settings";

            int const iEscClose = IniSectionGetInt(settingsSection, L"escclose", (Settings.EscFunction == 2) ? 1 : 0);
            IniSectionSetInt(settingsSection, L"escclose", iEscClose);
            int const iBackupInFolder = IniSectionGetInt(settingsSection, L"backupinfolder", 1);
            IniSectionSetInt(settingsSection, L"backupinfolder", iBackupInFolder);


            // =================================================================
            // [export]
            // =================================================================
            const WCHAR* const exportSection = L"export";
            int const          iExpPaths = IniSectionGetInt(exportSection, L"paths", 1);
            IniSectionSetInt(exportSection, L"paths", iExpPaths);
            int const iExpLnNums = IniSectionGetInt(exportSection, L"linenumbers", 1);
            IniSectionSetInt(exportSection, L"linenumbers", iExpLnNums);
            int const iExpContent = IniSectionGetInt(exportSection, L"linecontent", 1);
            IniSectionSetInt(exportSection, L"linecontent", iExpContent);

            SaveIniFileCache(grepWinIniPath.c_str());
            ResetIniFileCache();
        }

        // search directory
        WIN32_FILE_ATTRIBUTE_DATA iniAttributes;
        DWORD const iniQueried = Path_QueryAttributesPath(grepWinIniPath.c_str(), &iniAttributes);
        if (iniQueried != ERROR_SUCCESS) {
            InfoBoxLastError(L"DialogGrepWin", iniQueried);
            return;
        }
        bool const iniExists = IsExistingFile(iniAttributes.dwFileAttributes);
        std::wstring_view const searchDir = !Paths.CurrentFile.empty()
            ? Path_DirectoryViewText(Paths.CurrentFile.c_str()) : std::wstring_view(Paths.WorkingDirectory.c_str()); // c_str() cuts at an embedded NUL
        std::wstring params;
        _PrepareGrepWinArguments(bIsPortableApps, iniExists, options.c_str(),
            searchPattern, grepWinIniPath.c_str(), searchDir, params);

        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOZONECHECKS;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = exe.c_str();
        sei.lpParameters = params.c_str();
        sei.lpDirectory = grepWinDir.c_str();
        sei.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&sei) || reinterpret_cast<INT_PTR>(sei.hInstApp) < 32) {
            InfoBoxLng(MB_ICONWARNING, nullptr, bIsPortableApps ? IDS_MUI_ERR_GREPWIN_PORTAPPS : IDS_MUI_ERR_GREPWIN);
        }
    }
}


//=============================================================================
//
//  DialogAdminExe()
//
//
void DialogAdminExe(HWND hwnd, bool bExecInstaller)
{
    SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
    sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOZONECHECKS;
    sei.hwnd = hwnd;
    sei.lpDirectory = Paths.WorkingDirectory.c_str();
    sei.nShow = SW_SHOWNORMAL;
    if (!bExecInstaller) {
        sei.lpFile = VERSION_UPDATE_CHECK;
        ShellExecuteExW(&sei);
        return;
    }
    if (Settings2.AdministrationTool.empty()) { return; }

    std::wstring const tool = Settings2.AdministrationTool;
    std::wstring exe;
    DWORD error = ReadRequiredSizeText(exe, MAX_PATH, [&tool](LPWSTR buffer, DWORD capacity) {
        return SearchPathW(nullptr, tool.c_str(), L".exe", capacity, buffer, nullptr);
    });
    bool found = (error == ERROR_SUCCESS);
    if (error != ERROR_SUCCESS && error != ERROR_INSUFFICIENT_BUFFER) {
        if (Path_GetAppDirectoryText(exe) && !exe.empty()) {
            Path_AppendText(exe, tool.c_str());
            found = IsExistingFile(Path_GetFileAttributesPath(exe.c_str()));
            error = ERROR_SUCCESS;
        }
        else {
            error = ERROR_PATH_NOT_FOUND;
        }
    }
    if (error != ERROR_SUCCESS) {
        InfoBoxLastError(L"DialogAdminExe", error);
        return;
    }
    if (found) {
        sei.lpFile = exe.c_str();
        if (ShellExecuteExW(&sei)) { return; }
    }
    // the tool is missing or does not start
    if (IsYesOkay(InfoBoxLng(MB_OKCANCEL, Constants.SuppressKey.NoAdminTool, IDS_MUI_ERR_ADMINEXE))) {
        sei.lpFile = VERSION_UPDATE_CHECK;
        ShellExecuteExW(&sei);
    }
}

// ============================================================================
// some Helpers
// ============================================================================


//=============================================================================
//
//  SetWindowTitle()
//
bool s_bFreezeAppTitle = false; // extern visible

static std::wstring s_wchAdditionalTitleInfo;

void SetAdditionalTitleInfo(LPCWSTR lpszAddTitleInfo)
{
    s_wchAdditionalTitleInfo.assign(lpszAddTitleInfo ? lpszAddTitleInfo : L"");
}

void AppendAdditionalTitleInfo(LPCWSTR lpszAddTitleInfo)
{
    if (lpszAddTitleInfo) {
        s_wchAdditionalTitleInfo.append(lpszAddTitleInfo);
    }
}

static WCHAR        s_szUntitled[80] = { L'\0' };
static const WCHAR* pszMod = DOCMODDIFYD;
static const WCHAR* pszSep = L" - ";

static WCHAR  s_wchCachedDisplayName[80] = { L'\0' };
static std::wstring s_wchCachedFilePath;

// ----------------------------------------------------------------------------

void SetWindowTitle(HWND hwnd, LPCWSTR filePath, const TITLEPROPS_T properties, LPCWSTR lpszExcerpt, bool forceRedraw)
{
    static TITLEPROPS_T s_properties = { 0 };
    static WCHAR        s_compTitleExcerpt[MIDSZ_BUFFER] = { L'\0' };

    bool bExcerptChanged = false;
    bool bFilePathChanged = false;
    size_t const filePathLength = filePath ? wcslen(filePath) : 0;

    if (s_bFreezeAppTitle) {
        return;
    }
    if (!forceRedraw) {
        if (s_properties.iFormat != properties.iFormat) {
            forceRedraw = true;
        }
        else if (s_properties.bPasteBoard != properties.bPasteBoard) {
            forceRedraw = true;
        }
        else if (s_properties.bIsElevated != properties.bIsElevated) {
            forceRedraw = true;
        }
        else if (s_properties.bModified != properties.bModified) {
            forceRedraw = true;
        }
        else if (s_properties.bFileLocked != properties.bFileLocked) {
            forceRedraw = true;
        }
        else if (s_properties.bFileChanged != properties.bFileChanged) {
            forceRedraw = true;
        }
        else if (s_properties.bFileDeleted != properties.bFileDeleted) {
            forceRedraw = true;
        }
        else if (s_properties.bFileReadOnly != properties.bFileReadOnly || s_properties.bViewOnly != properties.bViewOnly) {
            forceRedraw = true;
        }
    }
    for (size_t i = 0; i < COUNTOF(s_compTitleExcerpt); ++i) {
        if (s_compTitleExcerpt[i] != lpszExcerpt[i]) {
            forceRedraw = true;
            bExcerptChanged = true;
            break;
        }
    }
    // assuming path is normalized (for speed)
    if (s_wchCachedFilePath.empty() || filePathLength == 0 ||
        !StrEqualsOrdinalI(s_wchCachedFilePath, std::wstring_view(filePath, filePathLength))) {
        forceRedraw = true;
        bFilePathChanged = true;
    }

    if (!forceRedraw) {
        return;
    }

    const bool bRebuildDisplayName = bFilePathChanged || bExcerptChanged ||
        (s_properties.iFormat >= 2 && properties.iFormat < 2);

    // save current state
    s_properties = properties;

    if (bExcerptChanged) {
        StringCchCopy(s_compTitleExcerpt, COUNTOF(s_compTitleExcerpt), lpszExcerpt);
    }
    if (bFilePathChanged) {
        if (filePathLength > 0) {
            s_wchCachedFilePath.assign(filePath, filePathLength);
        }
        else {
            s_wchCachedFilePath.clear();
        }
    }


    WCHAR szAppName[SMALL_BUFFER] = { L'\0' };
    if (properties.bPasteBoard) {
        FormatLngStringW(szAppName, COUNTOF(szAppName), IDS_MUI_APPTITLE_PASTEBOARD, _W(SAPPNAME));
    }
    else if (properties.bIsElevated) {
        WCHAR szElevatedAppName[SMALL_BUFFER] = { L'\0' };
        FormatLngStringW(szElevatedAppName, COUNTOF(szElevatedAppName), IDS_MUI_APPTITLE_ELEVATED, _W(SAPPNAME));
        StringCchCopy(szAppName, COUNTOF(szAppName), szElevatedAppName);
    }
    else {
        StringCchCopy(szAppName, COUNTOF(szAppName), _W(SAPPNAME));
    }

    if (StrIsEmpty(s_szUntitled)) {
        GetLngString(IDS_MUI_UNTITLED, s_szUntitled, COUNTOF(s_szUntitled));
    }

    WCHAR szTitle[MIDSZ_BUFFER] = { L'\0' };

    if (properties.bModified) {
        StringCchCat(szTitle, COUNTOF(szTitle), pszMod);
    }
    if (properties.bFileChanged) {
        if (properties.bFileDeleted) {
            StringCchCatN(szTitle, COUNTOF(szTitle), Settings2.FileDeletedIndicator, COUNTOF(Settings2.FileDeletedIndicator));
        }
        else {
            StringCchCatN(szTitle, COUNTOF(szTitle), Settings2.FileChangedIndicator, COUNTOF(Settings2.FileChangedIndicator));
        }
        StringCchCat(szTitle, COUNTOF(szTitle), L" ");
    }

    const WCHAR* const pwszModeIndicator = properties.bFileReadOnly
        ? Settings2.FileReadOnlyIndicator
        : (properties.bViewOnly ? Settings2.DocViewOnlyIndicator : nullptr);
    if (StrIsNotEmpty(pwszModeIndicator)) {
        const size_t cchTitle = StringCchLenW(szTitle, COUNTOF(szTitle));
        if (cchTitle > 0 && szTitle[cchTitle - 1] != L' ') {
            StringCchCat(szTitle, COUNTOF(szTitle), L" ");
        }
        StringCchCat(szTitle, COUNTOF(szTitle), pwszModeIndicator);
        StringCchCat(szTitle, COUNTOF(szTitle), L" ");
    }

    if (StrIsNotEmpty(lpszExcerpt)) {
        WCHAR szExcrptFmt[32] = { L'\0' };
        WCHAR szExcrptQuot[SMALL_BUFFER] = { L'\0' };
        GetLngString(IDS_MUI_TITLEEXCERPT, szExcrptFmt, COUNTOF(szExcrptFmt));

        // shorten a long excerpt so the formatted result fits and the closing quote is kept
        WCHAR szExcrpt[SMALL_BUFFER] = { L'\0' };
        size_t const cchFmt = StringCchLenW(szExcrptFmt, COUNTOF(szExcrptFmt));
        size_t const cchMax = COUNTOF(szExcrptQuot) - 1 - ((cchFmt > 2) ? (cchFmt - 2) : 0); // format is < 32 chars, so cchMax >= 96
        StringCchCopyN(szExcrpt, COUNTOF(szExcrpt), lpszExcerpt, cchMax);
        if (StringCchLenW(lpszExcerpt, 0) > cchMax) {
            StringCchCopy(&szExcrpt[cchMax - 3], 4, L"..."); // also overwrites a possibly cut surrogate pair
        }

        StringCchPrintf(szExcrptQuot, COUNTOF(szExcrptQuot), szExcrptFmt, szExcrpt);
        StringCchCat(szTitle, COUNTOF(szTitle), szExcrptQuot);
    }
    else if (filePathLength > 0) {

        if (properties.iFormat < 2) {
            if (bRebuildDisplayName) {
                Path_GetDisplayNamePath(s_wchCachedDisplayName, COUNTOF(s_wchCachedDisplayName), filePath, s_szUntitled, true);
            }
            StringCchCat(szTitle, COUNTOF(szTitle), s_wchCachedDisplayName);
            if (properties.iFormat == 1) {
                std::wstring_view const directory = Path_DirectoryViewText(
                    s_wchCachedFilePath.empty() ? filePath : s_wchCachedFilePath.c_str());
                StringCchCat(szTitle, COUNTOF(szTitle), L" [");
                StringCchCatNW(szTitle, COUNTOF(szTitle), directory.data(), directory.size());
                StringCchCat(szTitle, COUNTOF(szTitle), L"]");
            }
        }
        else {
            StringCchCat(szTitle, COUNTOF(szTitle), filePath);
        }
    }
    else {
        s_wchCachedDisplayName[0] = L'\0';
        StringCchCat(szTitle, COUNTOF(szTitle), s_szUntitled);
    }

    if (properties.bFileLocked) {
        WCHAR wchModeEx[64] = { L'\0' };
        GetLngString(IDS_MUI_FILELOCKED, wchModeEx, COUNTOF(wchModeEx));
        StringCchCat(szTitle, COUNTOF(szTitle), L" ");
        StringCchCat(szTitle, COUNTOF(szTitle), wchModeEx);
    }

    StringCchCat(szTitle, COUNTOF(szTitle), pszSep);
    StringCchCat(szTitle, COUNTOF(szTitle), szAppName);

    // UCHARDET
    if (!s_wchAdditionalTitleInfo.empty()) {
        StringCchCat(szTitle, COUNTOF(szTitle), pszSep);
        StringCchCat(szTitle, COUNTOF(szTitle), s_wchAdditionalTitleInfo.c_str());
    }

    SetWindowText(hwnd, szTitle);
}


//=============================================================================
//
//  SetWindowTransparentMode()
//
void SetWindowTransparentMode(HWND hwnd, bool bTransparentMode, int iOpacityLevel)
{
    const DWORD exStyle = GetWindowExStyle(hwnd);
    if (bTransparentMode) {
        SetWindowExStyle(hwnd, exStyle | WS_EX_LAYERED);
        BYTE const bAlpha = static_cast<BYTE>(MulDiv(iOpacityLevel, 255, 100));
        SetLayeredWindowAttributes(hwnd, 0, bAlpha, LWA_ALPHA);
    } else {
        SetWindowExStyle(hwnd, exStyle & ~WS_EX_LAYERED);
    }
}


//=============================================================================
//
//  SetWindowLayoutRTL()
//
void SetWindowLayoutRTL(HWND hwnd, bool bRTL)
{
    DWORD const exStyle = GetWindowExStyle(hwnd);
    if (bRTL) {
        SetWindowExStyle(hwnd, exStyle | WS_EX_LAYOUTRTL);
    } else {
        SetWindowExStyle(hwnd, exStyle & ~WS_EX_LAYOUTRTL);
    }
}


//=============================================================================
//
//  SetWindowReadingRTL()
//
void SetWindowReadingRTL(HWND hwnd, bool bRTL)
{
    DWORD const exStyle = GetWindowExStyle(hwnd);
    if (bRTL) {
        SetWindowExStyle(hwnd, exStyle | WS_EX_RTLREADING);
    } else {
        SetWindowExStyle(hwnd, exStyle & ~WS_EX_RTLREADING);
    }
}


//=============================================================================
//
//  Combo box text helpers
//

UINT ComboBox_GetTextLengthEx(HWND hDlg, int nIDDlgItem)
{
    return static_cast<UINT>(ComboBox_GetTextLength(GetDlgItem(hDlg, nIDDlgItem)));
}

UINT ComboBox_GetCurSelEx(HWND hDlg, int nIDDlgItem) {
    return static_cast<UINT>(ComboBox_GetCurSel(GetDlgItem(hDlg, nIDDlgItem)));
}

void ComboBox_SetTextW(HWND hDlg, int nIDDlgItem, LPCWSTR wstr)
{
    ComboBox_SetText(GetDlgItem(hDlg, nIDDlgItem), wstr ? wstr : L"");
}

#if 0
void ComboBox_AddStringMB2W(HWND hDlg, int nIDDlgItem, LPCSTR lpString)
{
    int const len = MultiByteToWideChar(CP_UTF8, 0, lpString, -1, nullptr, 0) + 1;
    wchar_t* const buf = AllocMem(len * sizeof(wchar_t), HEAP_ZERO_MEMORY);
    MultiByteToWideChar(CP_UTF8, 0, lpString, -1, buf, len);
    ComboBox_AddString(GetDlgItem(hDlg, nIDDlgItem), buf);
    FreeMem(buf);
}
#endif



//=============================================================================
//
//  GetCenterOfDlgInParent()
//
POINT GetCenterOfDlgInParent(const RECT* const rcDlg, const HWND hParent)
{
    RECT rcParent = { 0 };
    GetWindowRectEx(hParent, &rcParent);

    HMONITOR const hMonitor = MonitorFromRect(&rcParent, MONITOR_DEFAULTTONEAREST);
    MONITORINFO    mi = { sizeof(MONITORINFO) };
    GetMonitorInfo(hMonitor, &mi);

    WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
    if (GetWindowPlacement(hParent, &wp)) {
        rcParent = (wp.showCmd == SW_MAXIMIZE) ? mi.rcWork : wp.rcNormalPosition;
    }

    int const xMin = mi.rcWork.left;
    int const xMax = (mi.rcWork.right) - (rcDlg->right - rcDlg->left);
    int const yMin = mi.rcWork.top;
    int const yMax = (mi.rcWork.bottom) - (rcDlg->bottom - rcDlg->top);

    int const x = rcParent.left + (((rcParent.right - rcParent.left) - (rcDlg->right - rcDlg->left)) >> 1);
    int const y = rcParent.top + (((rcParent.bottom - rcParent.top) - (rcDlg->bottom - rcDlg->top)) >> 1);

    POINT ptRet = { 0, 0 };
    ptRet.x = ClampAnyBounds<int>(x, xMin, xMax);
    ptRet.y = ClampAnyBounds<int>(y, yMin, yMax);
    return ptRet;
}


//=============================================================================
//
//  CenterDlgInParent()
//
void CenterDlgInParent(HWND hDlg, bool bLock)
{
    if (!hDlg) { return; }

    HWND const hParentWnd = GetParentOrDesktop(hDlg);

    RECT rcDlg = { 0 };
    GetWindowRect(hDlg, &rcDlg);
    POINT const ptTopLeft = GetCenterOfDlgInParent(&rcDlg, hParentWnd);

    SetWindowPos(hDlg, nullptr, ptTopLeft.x, ptTopLeft.y, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    SetForegroundWindow(hDlg);
    if (bLock) {
        LockSetForegroundWindow(LSFW_LOCK);
    }
}


//=============================================================================
//
//  GetDlgPos()
//
void GetDlgPos(HWND hDlg, LPINT xDlg, LPINT yDlg)
{
    if (!hDlg) {
        return;
    }

    UINT const dpi = Scintilla_GetWindowDPI(hDlg);

    RECT rcDlg;
    GetWindowRect(hDlg, &rcDlg);

    HWND const hParent = GetParent(hDlg);
    RECT rcParent;
    GetWindowRect(hParent, &rcParent);

    // return positions relative to parent window (normalized DPI)
    if (xDlg) {
        *xDlg = MulDiv((rcDlg.left - rcParent.left), USER_DEFAULT_SCREEN_DPI, (dpi ? dpi : USER_DEFAULT_SCREEN_DPI));
    }
    if (yDlg) {
        *yDlg = MulDiv((rcDlg.top - rcParent.top), USER_DEFAULT_SCREEN_DPI, (dpi ? dpi : USER_DEFAULT_SCREEN_DPI));
    }
}


//=============================================================================
//
//  SetDlgPos()
//
void SetDlgPos(HWND hDlg, int xDlg, int yDlg)
{
    if (!hDlg) {
        return;
    }

    UINT const dpi = Scintilla_GetWindowDPI(hDlg);

    RECT rcDlg;
    GetWindowRect(hDlg, &rcDlg);

    HWND const hParent = GetParent(hDlg);
    RECT rcParent;
    GetWindowRect(hParent, &rcParent);

    HMONITOR const hMonitor = MonitorFromRect(&rcParent, MONITOR_DEFAULTTONEAREST);

    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfo(hMonitor, &mi);

    int const xMin = mi.rcWork.left;
    int const yMin = mi.rcWork.top;

    int const xMax = (mi.rcWork.right) - (rcDlg.right - rcDlg.left);
    int const yMax = (mi.rcWork.bottom) - (rcDlg.bottom - rcDlg.top);

    // desired positions relative to parent window (normalized DPI)
    int const x = rcParent.left + MulDiv(xDlg, dpi, USER_DEFAULT_SCREEN_DPI);
    int const y = rcParent.top + MulDiv(yDlg, dpi, USER_DEFAULT_SCREEN_DPI);

    SetWindowPos(hDlg, nullptr, ClampAnyBounds<int>(x, xMin, xMax), ClampAnyBounds<int>(y, yMin, yMax), 0, 0, SWP_NOZORDER | SWP_NOSIZE);
}


//=============================================================================
//
// Resize Dialog Helpers()
//
// KNOWN ISSUE: DPI round-trip drift on resizable dialogs
//
// When a resizable dialog is moved between monitors with different DPI,
// stored dimensions (cxClient, cyClient, mmiPtMin/Max, attrs) are kept
// in the init-DPI coordinate space.  ResizeDlg_Size and
// ResizeDlg_GetMinMaxInfo convert them on-the-fly via MulDiv(value,
// currentDpi, pm->dpi).  Because MulDiv rounds to nearest integer,
// repeated DPI transitions accumulate rounding errors:
//
//   96 DPI → 120 DPI → 96 DPI:
//     300 → MulDiv(300,120,96)=375 → MulDiv(375,96,120)=300  (exact)
//   96 DPI → 144 DPI → 96 DPI:
//     301 → MulDiv(301,144,96)=451 → MulDiv(451,96,144)=300  (off by 1)
//
// After many round-trips the dialog may grow or shrink by a few pixels
// and control layout can shift.  ResizeDlg_DPIChanged does NOT update
// pm->dpi, so every conversion is relative to the original init DPI —
// this avoids compounding drift within a single DPI stay but cannot
// eliminate the MulDiv rounding error across transitions.
//
// A full fix would require scaling all bookkeeping values in
// ResizeDlg_DPIChanged (pm->dpi, mmiPtMin/Max, attrs) to the new DPI
// while leaving cxClient/cyClient unscaled, so that ResizeDlg_Size
// computes correct deltas.  However, this was tested and worsened
// layout transitions in practice — needs further investigation.
 
#define RESIZEDLG_PROP_KEY	L"ResizeDlg"
#define MAX_RESIZEDLG_ATTR_COUNT	2

struct RESIZEDLG {
    RSZ_DLG_DIR direction;
    UINT dpi;
    int cxClient;
    int cyClient;
    int mmiPtMinX;
    int mmiPtMinY;
    int mmiPtMaxX;	// only Y direction
    int mmiPtMaxY;	// only X direction
    HWND hwndGrip;
    int cGrip;
    int attrs[MAX_RESIZEDLG_ATTR_COUNT];
};
using PRESIZEDLG = RESIZEDLG*;

using LPCRESIZEDLG = const RESIZEDLG*;

void ResizeDlg_InitEx(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip, RSZ_DLG_DIR iDirection)
{
    auto* const pm = static_cast<RESIZEDLG*>(AllocMem(sizeof(RESIZEDLG), HEAP_ZERO_MEMORY));
    if (pm) {
        pm->direction = iDirection;
        pm->dpi = Scintilla_GetWindowDPI(hwnd);

        RECT rc;
        GetClientRect(hwnd, &rc);
        pm->cxClient = rc.right - rc.left;
        pm->cyClient = rc.bottom - rc.top;

        // Apply the target style BEFORE computing sizes so borders match
        const DWORD style = (pm->direction == RSZ_DLG_DIR::RSZ_NONE) ? (GetWindowStyle(hwnd) & ~WS_THICKFRAME) : (GetWindowStyle(hwnd) | WS_THICKFRAME);
        SetWindowStyle(hwnd, style);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);

        Scintilla_AdjustWindowRectForDpi(reinterpret_cast<LPWRECT>(&rc), style, GetWindowExStyle(hwnd), pm->dpi);

        pm->mmiPtMinX = rc.right - rc.left;
        pm->mmiPtMinY = rc.bottom - rc.top;

        // only one direction
        switch (iDirection) {
        case RSZ_DLG_DIR::RSZ_ONLY_X:
            pm->mmiPtMaxY = pm->mmiPtMinY;
            break;
        case RSZ_DLG_DIR::RSZ_ONLY_Y:
            pm->mmiPtMaxX = pm->mmiPtMinX;
            break;
        default:
            break;
        }

        cxFrame = std::max<int>(cxFrame, pm->mmiPtMinX);
        cyFrame = std::max<int>(cyFrame, pm->mmiPtMinY);

        SetProp(hwnd, RESIZEDLG_PROP_KEY, reinterpret_cast<HANDLE>(pm));

        SetWindowPos(hwnd, nullptr, 0, 0, cxFrame, cyFrame, SWP_NOZORDER | SWP_NOMOVE);

        WCHAR wch[MIDSZ_BUFFER];
        GetMenuString(GetSystemMenu(GetParent(hwnd), FALSE), SC_SIZE, wch, COUNTOF(wch), MF_BYCOMMAND);
        InsertMenu(GetSystemMenu(hwnd, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_STRING | MF_ENABLED, SC_SIZE, wch);
        InsertMenu(GetSystemMenu(hwnd, FALSE), SC_CLOSE, MF_BYCOMMAND | MF_SEPARATOR, 0, nullptr);

        if (pm->direction != RSZ_DLG_DIR::RSZ_NONE) {
            pm->hwndGrip = GetDlgItem(hwnd, nIdGrip);
            if (pm->hwndGrip) {
                SetWindowStyle(pm->hwndGrip, GetWindowStyle(pm->hwndGrip) | SBS_SIZEGRIP | WS_CLIPSIBLINGS);
                pm->cGrip = Scintilla_GetSystemMetricsForDpi(SM_CXHTHUMB, pm->dpi);
                GetClientRect(hwnd, &rc);
                pm->cxClient = rc.right - rc.left;
                pm->cyClient = rc.bottom - rc.top;
                SetWindowPos(pm->hwndGrip, nullptr, pm->cxClient - pm->cGrip, pm->cyClient - pm->cGrip, pm->cGrip, pm->cGrip, SWP_NOZORDER);
            }
        }
    }
}


void ResizeDlg_Destroy(HWND hwnd, int* cxFrame, int* cyFrame)
{
    auto const pm = static_cast<PRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));

    RECT rc;
    GetWindowRect(hwnd, &rc);
    if (cxFrame) {
        *cxFrame = (rc.right - rc.left);
    }
    if (cyFrame) {
        *cyFrame = (rc.bottom - rc.top);
    }
    RemoveProp(hwnd, RESIZEDLG_PROP_KEY);
    FreeMem(pm);
}

void ResizeDlg_Size(HWND hwnd, LPARAM lParam, int* cx, int* cy)
{
    auto pm = static_cast<PRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
    if (pm) {
        const int cxClient = LOWORD(lParam);
        const int cyClient = HIWORD(lParam);
        const UINT dpi = Scintilla_GetWindowDPI(hwnd);
        const UINT old = pm->dpi;
        if (cx) {
            *cx = cxClient - MulDiv(pm->cxClient, dpi, old);
        }
        if (cy) {
            *cy = cyClient - MulDiv(pm->cyClient, dpi, old);
        }
        // store in original DPI.
        pm->cxClient = MulDiv(cxClient, old, dpi);
        pm->cyClient = MulDiv(cyClient, old, dpi);
        // position size grip absolutely at bottom-right corner
        if (pm->hwndGrip) {
            SetWindowPos(pm->hwndGrip, nullptr, cxClient - pm->cGrip, cyClient - pm->cGrip, pm->cGrip, pm->cGrip, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
}

void ResizeDlg_GetMinMaxInfo(HWND hwnd, LPARAM lParam)
{
    auto pm = static_cast<LPCRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
    auto lpmmi = reinterpret_cast<LPMINMAXINFO>(lParam);
    UINT const dpi = Scintilla_GetWindowDPI(hwnd);
    UINT const old = pm->dpi;

    lpmmi->ptMinTrackSize.x = MulDiv(pm->mmiPtMinX, dpi, old);
    lpmmi->ptMinTrackSize.y = MulDiv(pm->mmiPtMinY, dpi, old);

    // only one direction
    switch (pm->direction) {
    case RSZ_DLG_DIR::RSZ_ONLY_X:
        lpmmi->ptMaxTrackSize.y = MulDiv(pm->mmiPtMaxY, dpi, old);
        break;

    case RSZ_DLG_DIR::RSZ_ONLY_Y:
        lpmmi->ptMaxTrackSize.x = MulDiv(pm->mmiPtMaxX, dpi, old);
        break;
    }
}

void ResizeDlg_DPIChanged(HWND hwnd, const RECT* pNewRect, UINT newDpi)
{
    auto pm = static_cast<PRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
    if (pm) {
        UINT const oldDpi = pm->dpi;

        // Clamp suggested rect to scaled minimum (SetWindowPos doesn't enforce WM_GETMINMAXINFO)
        RECT rc = *pNewRect;
        int const newMinX = MulDiv(pm->mmiPtMinX, newDpi, oldDpi);
        int const newMinY = MulDiv(pm->mmiPtMinY, newDpi, oldDpi);
        if ((rc.right - rc.left) < newMinX) {
            rc.right = rc.left + newMinX;
        }
        if ((rc.bottom - rc.top) < newMinY) {
            rc.bottom = rc.top + newMinY;
        }

        // Update grip size for new DPI
        if (pm->hwndGrip) {
            pm->cGrip = Scintilla_GetSystemMetricsForDpi(SM_CXHTHUMB, newDpi);
        }

        UpdateWindowLayoutForDPI(hwnd, &rc, newDpi);
    } else {
        UpdateWindowLayoutForDPI(hwnd, pNewRect, newDpi);
    }
}


void ResizeDlg_SetAttr(HWND hwnd, int index, int value)
{
    if (index < MAX_RESIZEDLG_ATTR_COUNT) {
        auto pm = static_cast<PRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
        pm->attrs[index] = value;
    }
}

int ResizeDlg_GetAttr(HWND hwnd, int index)
{
    if (index < MAX_RESIZEDLG_ATTR_COUNT) {
        const auto pm = static_cast<LPCRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
        return pm->attrs[index];
    }
    return FALSE;
}

void ResizeDlg_InitY2Ex(HWND hwnd, int cxFrame, int cyFrame, int nIdGrip, RSZ_DLG_DIR iDirection, int nCtlId1, int nCtlId2)
{
    const int hMin1 = GetDlgCtrlHeight(hwnd, nCtlId1);
    const int hMin2 = GetDlgCtrlHeight(hwnd, nCtlId2);
    ResizeDlg_InitEx(hwnd, cxFrame, cyFrame, nIdGrip, iDirection);
    auto pm = static_cast<PRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
    pm->attrs[0] = hMin1;
    pm->attrs[1] = hMin2;
}

int ResizeDlg_CalcDeltaY2(HWND hwnd, int dy, int cy, int nCtlId1, int nCtlId2)
{
    if (dy == 0) {
        return FALSE;
    }
    if (dy > 0) {
        return MulDiv(dy, cy, 100);
    }
    const auto pm = static_cast<LPCRESIZEDLG>(GetProp(hwnd, RESIZEDLG_PROP_KEY));
    UINT const dpi = Scintilla_GetWindowDPI(hwnd);
    int const hMinX = MulDiv(pm->attrs[0], dpi, pm->dpi);
    int const hMinY = MulDiv(pm->attrs[1], dpi, pm->dpi);
    int const h1 = GetDlgCtrlHeight(hwnd, nCtlId1);
    int const h2 = GetDlgCtrlHeight(hwnd, nCtlId2);
    // cy + h1 >= hMin1			cy >= hMin1 - h1
    // dy - cy + h2 >= hMin2	cy <= dy + h2 - hMin2
    int const cyMin = hMinX - h1;
    int const cyMax = dy + h2 - hMinY;
    cy = dy - MulDiv(dy, 100 - cy, 100);
    cy = ClampAnyBounds<int>(cy, cyMin, cyMax);
    return cy;
}


HDWP DeferCtlPos(HDWP hdwp, HWND hwndDlg, int nCtlId, int dx, int dy, UINT uFlags)
{
    HWND const hwndCtl = GetDlgItem(hwndDlg, nCtlId);
    RECT rc;
    GetWindowRect(hwndCtl, &rc);
    MapWindowPoints(nullptr, hwndDlg, reinterpret_cast<LPPOINT>(& rc), 2);
    if (uFlags & SWP_NOSIZE) {
        return DeferWindowPos(hdwp, hwndCtl, nullptr, rc.left + dx, rc.top + dy, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    }
    return DeferWindowPos(hdwp, hwndCtl, nullptr, 0, 0, rc.right - rc.left + dx, rc.bottom - rc.top + dy, SWP_NOZORDER | SWP_NOMOVE);
}


void ResizeDlgCtl(HWND hwndDlg, int nCtlId, int dx, int dy)
{
    HWND const hwndCtl = GetDlgItem(hwndDlg, nCtlId);
    RECT rc;
    GetWindowRect(hwndCtl, &rc);
    MapWindowPoints(nullptr, hwndDlg, reinterpret_cast<LPPOINT>(&rc), 2);
    SetWindowPos(hwndCtl, nullptr, 0, 0, rc.right - rc.left + dx, rc.bottom - rc.top + dy, SWP_NOZORDER | SWP_NOMOVE);
    InvalidateRect(hwndCtl, nullptr, TRUE);
}


//=============================================================================
//
//  SetBitmapControl()
//
void SetBitmapControl(HWND hwnd, int nCtrlId, HBITMAP hBmp)
{
    auto const hBmpOld = reinterpret_cast<HBITMAP>(SendDlgItemMessage(hwnd, nCtrlId, STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(hBmp)));
    if (hBmpOld && (hBmpOld != hBmp)) {
        DeleteObject(hBmpOld);
    }
    // The control copies a bitmap with alpha pixels and then displays only the copy (STM_SETIMAGE).
    if (hBmp && (reinterpret_cast<HBITMAP>(SendDlgItemMessage(hwnd, nCtrlId, STM_GETIMAGE, IMAGE_BITMAP, 0)) != hBmp)) {
        DeleteObject(hBmp);
    }
}


//=============================================================================
//
//  SetBitmapControlResample()
//  if width|height <= 0 : scale bitmap to current dpi
//
void SetBitmapControlResample(HWND hwnd, int nCtrlId, HBITMAP hBmp, int width, int height)
{
    if ((width ==  0) || (height == 0)) {
        width  = GetDlgCtrlWidth(hwnd, nCtrlId);
        height = GetDlgCtrlHeight(hwnd, nCtrlId);
    }
    hBmp = ResampleImageBitmap(hwnd, hBmp, width, height);

    SetBitmapControl(hwnd, nCtrlId, hBmp);
}


//=============================================================================
//
//  MakeBitmapButton()
//  if width|height <= 0 : scale bitmap to current dpi
//
void MakeBitmapButton(HWND hwnd, int nCtrlId, WORD uBmpId, int width, int height)
{
    HWND const hwndCtrl = GetDlgItem(hwnd, nCtrlId);
    if ((width == 0) || (height == 0)) {
        width  = GetDlgCtrlWidth(hwnd, nCtrlId);
        height = GetDlgCtrlHeight(hwnd, nCtrlId);
    }
    auto hBmp = static_cast<HBITMAP>(LoadImage(Globals.hInstance, MAKEINTRESOURCE(uBmpId), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    hBmp         = ResampleImageBitmap(hwnd, hBmp, width, height);

    HIMAGELIST himlOld = nullptr;
    BUTTON_IMAGELIST bi = {};
    if (SendMessage(hwndCtrl, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&bi))) {
        himlOld = bi.himl;
    }

    BITMAP bmp = { 0 };
    GetObject(hBmp, sizeof(BITMAP), &bmp);
    bi.himl = ImageList_Create(bmp.bmWidth, bmp.bmHeight, ILC_COLOR32 | ILC_MASK, 1, 0);
    ImageList_AddMasked(bi.himl, hBmp, CLR_DEFAULT);

    DeleteObject(hBmp);

    SetRect(&bi.margin, 0, 0, 0, 0);
    bi.uAlign = BUTTON_IMAGELIST_ALIGN_CENTER;
    SendMessage(hwndCtrl, BCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(&bi));

    if (himlOld) {
        ImageList_Destroy(himlOld);
    }
}


//=============================================================================
//
//  MakeColorPickButton()
//
void MakeColorPickButton(HWND hwnd, int nCtrlId, HINSTANCE hInstance, COLORREF crColor)
{
    HWND const hwndCtl = GetDlgItem(hwnd, nCtrlId);
    HIMAGELIST himlOld = nullptr;
    COLORMAP colormap[2] = { {0,0}, {0,0} };

    BUTTON_IMAGELIST bi = {};
    if (SendMessage(hwndCtl, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&bi))) {
        himlOld = bi.himl;
    }

    COLORREF const MASK_NONE = RGB(0x00, 0x00, 0x00);
    COLORREF const MASK_FULL = RGB(0xFF, 0xFF, 0xFF);
    COLORREF const CNTRST = RGB(0xFF, 0xFF, 0xFE);

    if (IsWindowEnabled(hwndCtl) && (crColor != COLORREF_MAX)) {
        colormap[0].from = MASK_NONE;
        colormap[0].to = GetSysColor(COLOR_3DSHADOW);
    } else {
        colormap[0].from = MASK_NONE;
        colormap[0].to = MASK_FULL;
    }

    if (IsWindowEnabled(hwndCtl) && (crColor != COLORREF_MAX)) {
        if (crColor == MASK_FULL) { crColor = CNTRST; }
        colormap[1].from = MASK_FULL;
        colormap[1].to = crColor;
    } else {
        colormap[1].from = MASK_FULL;
        colormap[1].to = MASK_FULL;
    }

    HBITMAP hBmp = CreateMappedBitmap(hInstance, IDB_PICK, 0, colormap, 2);

    BITMAP bmp = { 0 };
    GetObject(hBmp, sizeof(BITMAP), &bmp);
    bi.himl = ImageList_Create(bmp.bmWidth, bmp.bmHeight, ILC_COLORDDB | ILC_MASK, 1, 0);
    ImageList_AddMasked(bi.himl, hBmp, MASK_FULL);
    DeleteObject(hBmp);

    SetRect(&bi.margin, 0, 0, 4, 0);
    bi.uAlign = BUTTON_IMAGELIST_ALIGN_RIGHT;

    SendMessage(hwndCtl, BCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(&bi));
    InvalidateRect(hwndCtl, nullptr, TRUE);

    if (himlOld) {
        ImageList_Destroy(himlOld);
    }
}


//=============================================================================
//
//  DeleteBitmapButton()
//
void DeleteBitmapButton(HWND hwnd, int nCtrlId)
{
    HWND const hwndCtl = GetDlgItem(hwnd, nCtrlId);
    BUTTON_IMAGELIST bi = {};
    if (SendMessage(hwndCtl, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&bi))) {
        ImageList_Destroy(bi.himl);
    }
}


//=============================================================================
//
//  StatusOwnerDrawText()
//
void StatusSetText(HWND hwnd, BYTE nPart, LPCWSTR lpszText)
{
    if (lpszText) {
        bool const bSimplSB = (nPart == SB_SIMPLEID);
        if (bSimplSB) {
            int aSingleSect[1] = { -1 };
            SendMessage(hwnd, SB_SETPARTS, static_cast<WPARAM>(1), reinterpret_cast<LPARAM>(aSingleSect));
        }
        DWORD const wParam = (bSimplSB ? 0 : nPart) | SBT_OWNERDRAW;
        SendMessage(hwnd, SB_SETTEXT, static_cast<WPARAM>(wParam), reinterpret_cast<LPARAM>(lpszText));
    }
}

//=============================================================================
//
//  StatusSetTextID()
//
void StatusSetTextID(HWND hwnd, BYTE nPart, UINT uID)
{
    bool const bSimplSB = (nPart == SB_SIMPLEID);
    if (bSimplSB) {
        int aSingleSect[1] = { -1 };
        SendMessage(hwnd, SB_SETPARTS, static_cast<WPARAM>(1), reinterpret_cast<LPARAM>(aSingleSect));
    }
    DWORD const wParam = (bSimplSB ? 0 : nPart) | SBT_OWNERDRAW;
    if (!uID) {
        SendMessage(hwnd, SB_SETTEXT, static_cast<WPARAM>(wParam), reinterpret_cast<LPARAM>(L""));
    } else {
        WCHAR szText[MIDSZ_BUFFER] = { L'\0' };
        if (!GetLngString(uID, szText, COUNTOF(szText))) {
            SendMessage(hwnd, SB_SETTEXT, static_cast<WPARAM>(wParam), reinterpret_cast<LPARAM>(L""));
        } else {
            SendMessage(hwnd, SB_SETTEXT, static_cast<WPARAM>(wParam), reinterpret_cast<LPARAM>(szText));
        }
    }
}


//=============================================================================
//
//  Toolbar_Get/SetButtons()
//
int Toolbar_GetButtons(HANDLE hwnd, int cmdBase, LPWSTR lpszButtons, int cchButtons)
{
    WCHAR tchButtons[512] = { L'\0' };
    WCHAR tchItem[32] = { L'\0' };

    StringCchCopy(tchButtons, COUNTOF(tchButtons), L"");
    int const cnt = std::min<int>(50, static_cast<int>(SendMessage(static_cast<HWND>(hwnd), TB_BUTTONCOUNT, 0, 0)));

    for (int i = 0; i < cnt; i++) {
        TBBUTTON tbb = { 0 };
        SendMessage(static_cast<HWND>(hwnd), TB_GETBUTTON, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&tbb));
        StringCchPrintf(tchItem, COUNTOF(tchItem), L"%i ",
                        (tbb.idCommand == 0) ? 0 : tbb.idCommand - cmdBase + 1);
        StringCchCat(tchButtons, COUNTOF(tchButtons), tchItem);
    }
    TrimSpcW(tchButtons);
    StringCchCopyN(lpszButtons, cchButtons, tchButtons, COUNTOF(tchButtons));
    return cnt;
}


int Toolbar_SetButtons(HANDLE hwnd, int cmdBase, LPCWSTR lpszButtons, LPCTBBUTTON ptbb, int ctbb)
{
    WCHAR tchButtons[MIDSZ_BUFFER];
    ZeroMemory(tchButtons, COUNTOF(tchButtons) * sizeof(tchButtons[0]));
    StringCchCopyN(tchButtons, COUNTOF(tchButtons), lpszButtons, COUNTOF(tchButtons) - 2);
    TrimSpcW(tchButtons);
    WCHAR *p = StrStr(tchButtons, L"  ");
    while (p) {
        MoveMemory(static_cast<WCHAR*>(p), static_cast<WCHAR*>(p) + 1, (StringCchLenW(p,0) + 1) * sizeof(WCHAR));
        p = StrStr(tchButtons, L"  ");  // next
    }
    int const c = static_cast<int>(SendMessage(static_cast<HWND>(hwnd), TB_BUTTONCOUNT, 0, 0));
    for (int i = 0; i < c; i++) {
        SendMessage(static_cast<HWND>(hwnd), TB_DELETEBUTTON, 0, 0);
    }
    for (WCHAR& ch : tchButtons) {
        if (ch == L' ') {
            ch = 0;
        }
    }
    p = tchButtons;
    while (*p) {
        int iCmd = 0;
        //if (swscanf_s(p, L"%i", &iCmd) == 1) {
        if (StrToIntEx(p, STIF_DEFAULT, &iCmd)) {
            iCmd = (iCmd == 0) ? 0 : iCmd + cmdBase - 1;
            for (int i = 0; i < ctbb; i++) {
                if (ptbb[i].idCommand == iCmd) {
                    SendMessage(static_cast<HWND>(hwnd), TB_ADDBUTTONS, static_cast<WPARAM>(1), reinterpret_cast<LPARAM>(&ptbb[i]));
                    break;
                }
            }
        }
        p = StrEndW(p,0) + 1;
    }
    return(static_cast<int>(SendMessage(static_cast<HWND>(hwnd), TB_BUTTONCOUNT, 0, 0)));
}

//=============================================================================
//
//  GetCurrentPPI()
//  (font size) points per inch
//
UINT GetCurrentPPI(HWND hwnd) {
    HDC const hDC = GetDC(hwnd);
    UINT ppi = 0;
    //ppi.x = std::max<unsigned int>(GetDeviceCaps(hDC, LOGPIXELSX), USER_DEFAULT_SCREEN_DPI);
    ppi = std::max<unsigned int>(GetDeviceCaps(hDC, LOGPIXELSY), USER_DEFAULT_SCREEN_DPI);
    ReleaseDC(hwnd, hDC);
    return ppi;
}


/*

Themed Dialogs
Modify dialog templates to use current theme font
Based on code of MFC helper class CDialogTemplate

*/
static inline bool IsChineseTraditionalSubLang(LANGID subLang)
{
    return subLang == SUBLANG_CHINESE_TRADITIONAL || subLang == SUBLANG_CHINESE_HONGKONG || subLang == SUBLANG_CHINESE_MACAU;
}

bool GetLocaleDefaultUIFont(LANGID lang, LPWSTR lpFaceName, WORD* wSize)
{
    LPCWSTR font = lpFaceName;
    LANGID const subLang = SUBLANGID(lang);
    switch (PRIMARYLANGID(lang)) {
    default:
    case LANG_ENGLISH:
        font   = L"Segoe UI";
        *wSize = 9;
        break;
    case LANG_CHINESE:
        font   = IsChineseTraditionalSubLang(subLang) ? L"Microsoft JhengHei UI" : L"Microsoft YaHei UI";
        *wSize = 9;
        break;
    case LANG_JAPANESE:
        font   = L"Yu Gothic UI";
        *wSize = 9;
        break;
    case LANG_KOREAN:
        font   = L"Malgun Gothic";
        *wSize = 9;
        break;
    }
    bool const isAvail = IsFontAvailable(font);
    if (isAvail) {
        StringCchCopy(lpFaceName, LF_FACESIZE, font);
    }
    return isAvail;
}


bool GetThemedDialogFont(LPWSTR lpFaceName, WORD* wSize)
{
    // deprecated:
    LANGID const langID = GetLangIdByLocaleName(Globals.CurrentLngLocaleName);
    bool bSucceed = GetLocaleDefaultUIFont(langID, lpFaceName, wSize);

    if (!bSucceed) {
        if (IsAppThemed()) {
            unsigned const iLogPixelsY = GetCurrentPPI(nullptr) - DIALOG_FONT_SIZE_INCR;

            HTHEME hTheme = OpenThemeData(nullptr, L"WINDOWSTYLE;WINDOW");
            if (hTheme) {
                LOGFONT lf;
                if (S_OK == GetThemeSysFont(hTheme, TMT_MSGBOXFONT, &lf)) {
                    if (lf.lfHeight < 0) {
                        lf.lfHeight = -lf.lfHeight;
                    }
                    *wSize = static_cast<WORD>(MulDiv(lf.lfHeight, 72, iLogPixelsY));
                    if (*wSize < 9) {
                        *wSize = 9;
                    }
                    StringCchCopy(lpFaceName, LF_FACESIZE, lf.lfFaceName);
                    bSucceed = true;
                }
                CloseThemeData(hTheme);
            }
        }

        if (!bSucceed) {
            unsigned const iLogPixelsY = GetCurrentPPI(nullptr) - DIALOG_FONT_SIZE_INCR;

            NONCLIENTMETRICS ncm = { 0 };
            ncm.cbSize = sizeof(NONCLIENTMETRICS) - sizeof(ncm.iPaddedBorderWidth);
            if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0, Scintilla_GetWindowDPI(nullptr))) {
                if (ncm.lfMessageFont.lfHeight < 0) {
                    ncm.lfMessageFont.lfHeight = -ncm.lfMessageFont.lfHeight;
                }
                *wSize = static_cast<WORD>(MulDiv(ncm.lfMessageFont.lfHeight, 72, iLogPixelsY));
                if (*wSize < 9) {
                    *wSize = 9;
                }
                StringCchCopy(lpFaceName, LF_FACESIZE, ncm.lfMessageFont.lfFaceName);
                bSucceed = true;
            }
        }
    }

    return bSucceed;
}


static inline bool DialogTemplate_IsDialogEx(const DLGTEMPLATE* pTemplate)
{
    return (reinterpret_cast<const DLGTEMPLATEEX*>(pTemplate))->signature == 0xFFFF;
}

static inline bool DialogTemplate_HasFont(const DLGTEMPLATE* pTemplate)
{
    return (DS_SETFONT &
            (DialogTemplate_IsDialogEx(pTemplate) ? (reinterpret_cast<const DLGTEMPLATEEX*>(pTemplate))->style : pTemplate->style));
}

static inline size_t DialogTemplate_FontAttrSize(bool bDialogEx)
{
    return (sizeof(WORD) * (bDialogEx ? 3 : 1));
}


static inline BYTE* DialogTemplate_GetFontSizeField(DLGTEMPLATE* pTemplate)
{

    bool const bDialogEx = DialogTemplate_IsDialogEx(pTemplate);
    WORD* pw = nullptr;

    if (bDialogEx) {
        pw = reinterpret_cast<WORD*>(reinterpret_cast<DLGTEMPLATEEX*>(pTemplate) + 1);
    } else {
        pw = reinterpret_cast<WORD*>(pTemplate + 1);
    }

    if (*pw == WORD_MAX) {
        pw += 2;
    } else
        while (*pw++) {}

    if (*pw == WORD_MAX) {
        pw += 2;
    } else
        while (*pw++) {}

    while (*pw++) {}

    return reinterpret_cast<BYTE*>(pw);
}


DLGTEMPLATE* LoadThemedDialogTemplate(LPCTSTR lpDialogTemplateID, HINSTANCE hInstance)
{
    HRSRC const hRsrc = FindResource(hInstance, lpDialogTemplateID, RT_DIALOG);
    if (!hRsrc) {
        return nullptr;
    }

    HGLOBAL const hRsrcMem = LoadResource(hInstance, hRsrc);
    DLGTEMPLATE const* const pRsrcMem = hRsrcMem ? static_cast<DLGTEMPLATE*>(LockResource(hRsrcMem)) : nullptr;
    if (!pRsrcMem) {
        return nullptr;
    }

    auto const  dwTemplateSize = static_cast<size_t>(SizeofResource(hInstance, hRsrc));
    DLGTEMPLATE* const pTemplate = dwTemplateSize ? static_cast<DLGTEMPLATE*>(AllocMem(dwTemplateSize + LF_FACESIZE * 2, HEAP_ZERO_MEMORY)) : nullptr;

    if (!pTemplate) {
        UnlockResource(hRsrcMem);
        FreeResource(hRsrcMem);
        return nullptr;
    }

    CopyMemory(reinterpret_cast<BYTE*>(pTemplate), pRsrcMem, dwTemplateSize);
    UnlockResource(hRsrcMem);
    FreeResource(hRsrcMem);

    WCHAR wchFaceName[LF_FACESIZE] = {L'\0'};
    WORD  wFontSize = 0;
    if (!GetThemedDialogFont(wchFaceName, &wFontSize)) {
        return (pTemplate);
    }

    bool const bDialogEx = DialogTemplate_IsDialogEx(pTemplate);
    bool const bHasFont = DialogTemplate_HasFont(pTemplate);
    size_t const cbFontAttr = DialogTemplate_FontAttrSize(bDialogEx);

    if (bDialogEx) {
        (reinterpret_cast<DLGTEMPLATEEX*>(pTemplate))->style |= DS_SHELLFONT;
    } else {
        pTemplate->style |= DS_SHELLFONT;
    }

    size_t const cbNew = cbFontAttr + ((StringCchLenW(wchFaceName, COUNTOF(wchFaceName)) + 1) * sizeof(WCHAR));
    BYTE const* const pbNew = reinterpret_cast<BYTE*>(wchFaceName);

    BYTE* pb = DialogTemplate_GetFontSizeField(pTemplate);
    size_t const cbOld = (bHasFont ? cbFontAttr + 2 * (StringCchLenW(reinterpret_cast<WCHAR*>(pb + cbFontAttr), 0) + 1) : 0);

    BYTE const* const pOldControls = reinterpret_cast<BYTE*>((reinterpret_cast<DWORD_PTR>(pb) + cbOld + 3) & ~static_cast<DWORD_PTR>(3));
    BYTE* const pNewControls = reinterpret_cast<BYTE*>((reinterpret_cast<DWORD_PTR>(pb) + cbNew + 3) & ~static_cast<DWORD_PTR>(3));

    WORD const nCtrl = (bDialogEx ? (reinterpret_cast<DLGTEMPLATEEX*>(pTemplate))->cDlgItems : pTemplate->cdit);

    if (cbNew != cbOld && nCtrl > 0) {
        MoveMemory(pNewControls, pOldControls, (dwTemplateSize - (pOldControls - reinterpret_cast<BYTE*>(pTemplate))));
    }

    *reinterpret_cast<WORD*>(pb) = wFontSize;
    MoveMemory(pb + cbFontAttr, pbNew, static_cast<size_t>(cbNew - cbFontAttr));

    return pTemplate;
}


INT_PTR ThemedDialogBoxParam(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent,
                             ThemedDlgProc lpDialogFunc, LPARAM dwInitParam)
{
    DLGTEMPLATE* const pDlgTemplate = LoadThemedDialogTemplate(lpTemplate, hInstance);
    INT_PTR const ret = DialogBoxIndirectParam(hInstance, pDlgTemplate, hWndParent, lpDialogFunc, dwInitParam);
    if (pDlgTemplate) {
        FreeMem(pDlgTemplate);
    }
    return ret;
}


HWND CreateThemedDialogParam(HINSTANCE hInstance, LPCTSTR lpTemplate, HWND hWndParent,
                             ThemedDlgProc lpDialogFunc, LPARAM dwInitParam)
{
    DLGTEMPLATE* const pDlgTemplate = LoadThemedDialogTemplate(lpTemplate, hInstance);
    HWND const hwnd = CreateDialogIndirectParam(hInstance, pDlgTemplate, hWndParent, lpDialogFunc, dwInitParam);
    if (pDlgTemplate) {
        FreeMem(pDlgTemplate);
    }
    return hwnd;
}


//=============================================================================
//
//  _GetIconInfo()
//
static void _GetIconInfo(HICON hIcon, int* width, int* height, WORD* bitsPerPix)
{
    ICONINFO info = {0};
    if (!GetIconInfo(hIcon, &info)) {
        return;
    }
    if (info.hbmColor) {
        BITMAP bmp = {0};
        if (GetObject(info.hbmColor, sizeof(bmp), &bmp) > 0) {
            if (width) {
                *width = static_cast<int>(bmp.bmWidth);
            }
            if (height) {
                *height = static_cast<int>(bmp.bmHeight);
            }
            if (bitsPerPix) {
                *bitsPerPix = bmp.bmBitsPixel;
            }
        }
    } else if (info.hbmMask) {
        // Icon has no color plane, image data stored in mask
        BITMAP bmp = {0};
        if (GetObject(info.hbmMask, sizeof(bmp), &bmp) > 0) {
            if (width) {
                *width = static_cast<int>(bmp.bmWidth);
            }
            if (height) {
                *height = static_cast<int>(bmp.bmHeight > 1);
            }
            if (bitsPerPix) {
                *bitsPerPix = 1;
            }
        }
    }
    if (info.hbmColor) {
        DeleteObject(info.hbmColor);
    }
    if (info.hbmMask) {
        DeleteObject(info.hbmMask);
    }
}


//=============================================================================
//
//  ConvertIconToBitmap()
//  cx/cy = 0  =>  use resource width/height
//
HBITMAP ConvertIconToBitmap(const HICON hIcon, int cx, int cy)
{
    int wdc = cx;
    int hdc = cy;
    if ((cx <= 0) || (cy <= 0)) {
        _GetIconInfo(hIcon, &wdc, &hdc, nullptr);
        cx = cy = 0;
    }

    HDC     const hScreenDC = GetDC(nullptr);
    HBITMAP const hbmpTmp   = CreateCompatibleBitmap(hScreenDC, wdc, hdc);
    HDC     const hMemDC    = CreateCompatibleDC(hScreenDC);
    auto const hOldBmp   = static_cast<HBITMAP>(SelectObject(hMemDC, hbmpTmp)); // assign
    DrawIconEx(hMemDC, 0, 0, hIcon, wdc, hdc, 0, nullptr, DI_NORMAL /*&~DI_DEFAULTSIZE*/);
    SelectObject(hMemDC, hOldBmp); // restore

    UINT    const copyFlags = LR_COPYDELETEORG | LR_COPYRETURNORG | LR_DEFAULTSIZE | LR_CREATEDIBSECTION;
    auto const hDibBmp   = static_cast<HBITMAP>(CopyImage(reinterpret_cast<HANDLE>(hbmpTmp), IMAGE_BITMAP, cx, cy, copyFlags));

    DeleteDC(hMemDC);
    ReleaseDC(nullptr, hScreenDC);
    return hDibBmp;
}

//=============================================================================
//
//  ResampleIconToBitmap()
//
HBITMAP ResampleIconToBitmap(HWND hwnd, const HICON hIcon, const int cx, const int cy)
{
    //~return ConvertIconToBitmap(hwnd, hIcon, cx, cy);
    HBITMAP const hBmp = ConvertIconToBitmap(hIcon, 0, 0);
    return ResampleImageBitmap(hwnd, hBmp, cx, cy);
}

//=============================================================================
//
//  _MakeMenuIcon()
//
static MENUITEMINFO _MakeMenuIcon(const HICON hIcon, const UINT dpi)
{
    int const scx = Scintilla_GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    int const scy = Scintilla_GetSystemMetricsForDpi(SM_CYSMICON, dpi);
    MENUITEMINFO mii = { 0 };
    mii.cbSize = sizeof(MENUITEMINFO);
    mii.fMask = MIIM_BITMAP;
    mii.hbmpItem = ConvertIconToBitmap(hIcon, scx, scy);
    return mii;
}


//=============================================================================
//
//  SetUACIcon()
//
void SetUACIcon(HWND hwnd, const HMENU hMenu, const UINT nItem)
{
    static UINT dpi = 0; // (!) initially, to force first calculation 
    static MENUITEMINFO mii = { 0 };

    UINT const cur_dpi = Scintilla_GetWindowDPI(hwnd);

    if (dpi != cur_dpi) {
        if (mii.hbmpItem) {
            DeleteObject(mii.hbmpItem);
        }
        mii = _MakeMenuIcon(Globals.hIconMsgShield, cur_dpi);
        dpi = cur_dpi;
    }
    SetMenuItemInfo(hMenu, nItem, FALSE, &mii);
}


//=============================================================================
//
//  SetWinIcon()
//
void SetWinIcon(HWND hwnd, const HMENU hMenu, const UINT nItem)
{
    static UINT dpi = 0; // (!) initially, to force first calculation 
    static MENUITEMINFO mii = { 0 };

    UINT const cur_dpi = Scintilla_GetWindowDPI(hwnd);

    if (dpi != cur_dpi) {
        if (mii.hbmpItem) {
            DeleteObject(mii.hbmpItem);
        }
        mii = _MakeMenuIcon(Globals.hIconMsgWinCmd, cur_dpi);
        dpi = cur_dpi;
    }
    SetMenuItemInfo(hMenu, nItem, FALSE, &mii);
}


//=============================================================================
//
//  SetGrepWinIcon()
//
void SetGrepWinIcon(HWND hwnd, const HMENU hMenu, const UINT nItem)
{
    static UINT dpi = 0; // (!) initially, to force first calculation 
    static MENUITEMINFO mii = { 0 };

    UINT const cur_dpi = Scintilla_GetWindowDPI(hwnd);

    if (dpi != cur_dpi) {
        if (mii.hbmpItem) {
            DeleteObject(mii.hbmpItem);
        }
        mii = _MakeMenuIcon(Globals.hIconGrepWinNP3, cur_dpi);
        dpi = cur_dpi;
    }
    SetMenuItemInfo(hMenu, nItem, FALSE, &mii);
}


//=============================================================================
//
//  UpdateWindowLayoutForDPI()
//

#define USE_RECT_FOR_WIN_POS true

void UpdateWindowLayoutForDPI(HWND hwnd, const RECT *pNewRect, const UINT dpi)
{
    UINT const uWndFlags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED; //~ SWP_NOMOVE | SWP_NOSIZE | SWP_NOREPOSITION

    if (pNewRect && (USE_RECT_FOR_WIN_POS || (dpi == 0))) {
        SetWindowPos(hwnd, nullptr, pNewRect->left, pNewRect->top, 
            (pNewRect->right - pNewRect->left), (pNewRect->bottom - pNewRect->top), uWndFlags);
    } else {
        RECT rc = { 0 };
        GetWindowRect(hwnd, &rc);
        //~MapWindowPoints(NULL, hWnd, (LPPOINT)&rc, 2);
        UINT const _dpi = (dpi < (USER_DEFAULT_SCREEN_DPI >> 2)) ? Scintilla_GetWindowDPI(hwnd) : dpi;
        Scintilla_AdjustWindowRectForDpi(reinterpret_cast<LPWRECT>(&rc), GetWindowStyle(hwnd), GetWindowExStyle(hwnd), _dpi);
        SetWindowPos(hwnd, nullptr, rc.left, rc.top, (rc.right - rc.left), (rc.bottom - rc.top), uWndFlags);
    }
    RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ERASE | RDW_INTERNALPAINT | RDW_ALLCHILDREN | RDW_UPDATENOW);
}


//=============================================================================
//
//  ResampleImageBitmap()  (resample_delete_orig)
//  if width|height <= 0 : scale bitmap to current dpi
//
HBITMAP ResampleImageBitmap(HWND hwnd, HBITMAP hbmp, int width, int height)
{
    if (hbmp) {
        BITMAP bmp = { 0 };
        if (GetObject(hbmp, sizeof(BITMAP), &bmp)) {
            if ((width <= 0) || (height <= 0)) {
                UINT const dpi = Scintilla_GetWindowDPI(hwnd);
                width  = ScaleIntByDPI(bmp.bmWidth, dpi);
                height = ScaleIntByDPI(bmp.bmHeight, dpi);
            }
            if ((static_cast<LONG>(width) != bmp.bmWidth) || (static_cast<LONG>(height) != bmp.bmHeight)) {
#if TRUE
                HDC const hdc   = GetDC(hwnd);
                HBITMAP   hCopy = CreateResampledBitmap(hdc, hbmp, width, height, BMP_RESAMPLE_FILTER);
                ReleaseDC(hwnd, hdc);
#else
                HBITMAP hCopy = CopyImage(hbmp, IMAGE_BITMAP, width, height, LR_CREATEDIBSECTION | LR_COPYRETURNORG | LR_COPYDELETEORG);
#endif
                if (hCopy && (hCopy != hbmp)) {
                    DeleteObject(hbmp);
                    hbmp = hCopy;
                }
            }
        }
    }
    return hbmp;
}


//=============================================================================
//
//  SendWMSize()
//
LRESULT SendWMSize(HWND hwnd, RECT* rc)
{
    if (rc) {
        return SendMessage(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(rc->right, rc->bottom));
    }
    RECT wndrc;
    GetClientRect(hwnd, &wndrc);
    return SendMessage(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(wndrc.right, wndrc.bottom));
}

//=============================================================================
//
//  UpdateUI()
//
void UpdateUI(HWND hwnd)
{
    SendWMSize(hwnd, nullptr);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}


//=============================================================================
//
//  FontDialogHookProc()
//
WCHAR FontSelTitle[128];

INT_PTR CALLBACK FontDialogHookProc(
    HWND hdlg,     // handle to the dialog box window
    UINT uiMsg,    // message identifier
    WPARAM wParam, // message parameter
    LPARAM lParam  // message parameter
) noexcept {
    UNREFERENCED_PARAMETER(wParam);

    switch (uiMsg) {

    case WM_INITDIALOG: {

        if (Globals.hDlgIconSmall) {
            SendMessage(hdlg, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(Globals.hDlgIconSmall));
        }

        InitWindowCommon(hdlg, true);

#ifdef D_NP3_WIN10_DARK_MODE

        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hdlg, IDOK));
            SetExplorerTheme(GetDlgItem(hdlg, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { grp1, grp2, chx1, chx2, cmb1, cmb2, cmb3, cmb4, cmb5, stc1, stc2, stc3, stc4, stc5, stc6, stc7 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hdlg, ctlId), L"", L""); // remove theme
            }
        }
#endif
        //WCHAR buf[32] = { L'\0' };
        //SendMessage(GetDlgItem(hdlg, stc5), WM_GETTEXT, (WPARAM)30, (LPARAM)buf);
        //SendMessage(GetDlgItem(hdlg, stc5), WM_SETTEXT, 0, (LPARAM)buf);



        const CHOOSEFONT *const pChooseFont = (reinterpret_cast<CHOOSEFONT *>(lParam));
        if (pChooseFont) {
            SendMessage(hdlg, WM_CHOOSEFONT_SETFLAGS, 0, static_cast<LPARAM>(pChooseFont->Flags));
            if (pChooseFont->lCustData) {
                SetWindowText(hdlg, reinterpret_cast<WCHAR *>(pChooseFont->lCustData));
            }
            const LOGFONT *const pLogFont = (static_cast<LOGFONT *>(pChooseFont->lpLogFont));
            if (pLogFont) {
                // fill font name selector
                SendMessage(hdlg, WM_CHOOSEFONT_SETLOGFONT, 0, reinterpret_cast<LPARAM>(pLogFont));
            }
        }

        CenterDlgInParent(hdlg, false);

        PostMessage(hdlg, WM_THEMECHANGED, 0, 0);
    } break;

#ifdef D_NP3_WIN10_DARK_MODE

    CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hdlg, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hdlg, darkModeEnabled);
            RefreshTitleBarThemeColor(hdlg);
            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hdlg, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
        }
        UpdateWindowEx(hdlg);
        break;

#endif

    case WM_DPICHANGED: {
        ResizeDlg_DPIChanged(hdlg, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        int const ctl[] = { cmb1, cmb2, cmb3, cmb4, cmb5 };
        for (auto const ctlId : ctl) {
            auto const hFont = reinterpret_cast<HFONT>(SendMessage(GetDlgItem(hdlg, ctlId), WM_GETFONT, 0, 0));
            SendMessage(GetDlgItem(hdlg, ctlId), WM_SETFONT, reinterpret_cast<WPARAM>(hFont), MAKELPARAM(TRUE, 0));
        }
        return TRUE;
    }

    default:
        break;
    }
    return 0; // Allow the default handler a chance to process
}



//=============================================================================
//
//  ColorDialogHookProc()
//
INT_PTR CALLBACK ColorDialogHookProc(
    HWND hdlg,     // handle to the dialog box window
    UINT uiMsg,    // message identifier
    WPARAM wParam, // message parameter
    LPARAM lParam  // message parameter
) noexcept {
    UNREFERENCED_PARAMETER(wParam);

    switch (uiMsg) {

    case WM_INITDIALOG: {

        if (Globals.hDlgIconSmall) {
            SendMessage(hdlg, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(Globals.hDlgIconSmall));
        }

        InitWindowCommon(hdlg, true);

#ifdef D_NP3_WIN10_DARK_MODE

        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hdlg, IDOK));
            SetExplorerTheme(GetDlgItem(hdlg, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hdlg, COLOR_ADD));
            SetExplorerTheme(GetDlgItem(hdlg, COLOR_MIX));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { COLOR_RAINBOW, COLOR_LUMSCROLL, COLOR_CURRENT, IDC_STATIC };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hdlg, ctlId), L"", L""); // remove theme
            }
        }
#endif

        const CHOOSECOLOR *const pChooseColor = (reinterpret_cast<CHOOSECOLOR *>(lParam));
        if (pChooseColor && pChooseColor->lCustData) {
            POINT const pt = *reinterpret_cast<POINT*>(pChooseColor->lCustData);
            SetWindowPos(hdlg, nullptr, pt.x, pt.y, 0, 0, (SWP_NOZORDER | SWP_NOSIZE | SWP_HIDEWINDOW) & ~SWP_SHOWWINDOW);
            WININFO const wi = GetMyWindowPlacement(hdlg, nullptr, 0, true);
            SetWindowPos(hdlg, nullptr, wi.x, wi.y, wi.cx, wi.cy, SWP_NOZORDER | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetForegroundWindow(hdlg);
        } else {
            CenterDlgInParent(hdlg, false);
        }

        PostMessage(hdlg, WM_THEMECHANGED, 0, 0);
    } 
    break;


#ifdef D_NP3_WIN10_DARK_MODE

    CASE_WM_CTLCOLOR_SET:
        return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
        break;

    case WM_SETTINGCHANGE:
        if (IsDarkModeSupported() && IsColorSchemeChangeMessage(lParam)) {
            SendMessage(hdlg, WM_THEMECHANGED, 0, 0);
        }
        break;

    case WM_THEMECHANGED:
        if (IsDarkModeSupported()) {
            bool const darkModeEnabled = CheckDarkModeEnabled();
            AllowDarkModeForWindowEx(hdlg, darkModeEnabled);
            RefreshTitleBarThemeColor(hdlg);
            int const buttons[] = { IDOK, IDCANCEL };
            for (auto const buttonId : buttons) {
                HWND const hBtn = GetDlgItem(hdlg, buttonId);
                AllowDarkModeForWindowEx(hBtn, darkModeEnabled);
                SendMessage(hBtn, WM_THEMECHANGED, 0, 0);
            }
        }
        UpdateWindowEx(hdlg);
        break;

#endif

    case WM_DPICHANGED: {
        ResizeDlg_DPIChanged(hdlg, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        int const ctl[] = { COLOR_ADD, COLOR_MIX, IDOK, IDCANCEL };
        for (auto const ctlId : ctl) {
            auto const hFont = reinterpret_cast<HFONT>(SendMessage(GetDlgItem(hdlg, ctlId), WM_GETFONT, 0, 0));
            SendMessage(GetDlgItem(hdlg, ctlId), WM_SETFONT, reinterpret_cast<WPARAM>(hFont), MAKELPARAM(TRUE, 0));
        }
        return TRUE;
    }

    default:
        break;
    }
    return 0; // Allow the default handler a chance to process
}


//=============================================================================
//
//  CleanupDlgResources()
//
void CleanupDlgResources()
{
    std::wstring().swap(s_wchAdditionalTitleInfo);
    std::wstring().swap(s_wchCachedFilePath);
}


//=============================================================================
//
//  _CanonicalizeInitialDir()
//  An empty initial directory falls back to the current file's directory, the default
//  directories or the working directory; a missing (or unwritable) result to Documents.
//
static DWORD _CanonicalizeInitialDir(LPCWSTR initialDir, std::wstring& directory, bool bMustBeWritable)
{
    assert(initialDir);
    if (!*initialDir) {
        if (!Paths.CurrentFile.empty()) {
            directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
        }
        else if (!Settings.DefaultDirectoryOverride.empty()) {
            directory.assign(Settings.DefaultDirectoryOverride);
        }
        else if (!Settings2.DefaultDirectory.empty()) {
            directory.assign(Settings2.DefaultDirectory);
        }
        else {
            directory.assign(Paths.WorkingDirectory);
        }
        (void)Path_CanonicalizeText(directory, Paths.ModuleDirectory.c_str());
    }
    else {
        directory.assign(initialDir);
        if (Path_IsRelativePath(initialDir)) {
            (void)Path_AbsoluteFromAppText(directory, true);
        }
        else {
            (void)Path_CanonicalizeText(directory, Paths.ModuleDirectory.c_str());
        }
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        DWORD const queried = Path_QueryAttributesPath(directory.c_str(), &attributes);
        if (queried == ERROR_OUTOFMEMORY) { return queried; }
        if (queried == ERROR_SUCCESS && IsExistingFile(attributes.dwFileAttributes)) {
            directory.resize(Path_DirectoryViewText(directory.c_str()).size());
        }
    }
    // A failed query or an unavailable Documents folder falls back; an allocation failure is reported.
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD error = Path_QueryAttributesPath(directory.c_str(), &attributes);
    if (error == ERROR_OUTOFMEMORY) { return error; }
    if (error != ERROR_SUCCESS || !IsExistingDirectory(attributes.dwFileAttributes)) {
        error = Path_GetKnownFolderText(FOLDERID_Documents, directory);
    }
    if (bMustBeWritable && !Path_IsDirectoryWritablePath(directory.c_str())) {
        error = Path_GetKnownFolderText(FOLDERID_Documents, directory);
    }
    if (error == ERROR_OUTOFMEMORY || error == ERROR_INSUFFICIENT_BUFFER) { return error; }
    return ERROR_SUCCESS;
}

// Without other defaults, the Open dialog starts in the most recent file's existing directory.
static DWORD _ResolveOpenInitialDir(LPCWSTR initialDir, std::wstring& directory)
{
    assert(initialDir);
    if (!*initialDir && Paths.CurrentFile.empty() &&
        Settings.DefaultDirectoryOverride.empty() && Settings2.DefaultDirectory.empty() &&
        Settings.SaveRecentFiles && MRU_Count(Globals.pFileMRU) > 0) {
        std::wstring file;
        DWORD const error = _FileMRU_ReadEntry(0, file);
        if (error != ERROR_SUCCESS) { return error; }
        std::wstring recent(Path_UnQuoteSpacesView(file));
        if (!file.empty()) {
            (void)Path_AbsoluteFromAppText(recent, true);
            _GetParentDirText(recent);
        }
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        DWORD const queried = Path_QueryAttributesPath(recent.c_str(), &attributes);
        if (queried == ERROR_OUTOFMEMORY) { return queried; }
        if (queried == ERROR_SUCCESS && IsExistingDirectory(attributes.dwFileAttributes)) {
            return _CanonicalizeInitialDir(recent.c_str(), directory, false);
        }
    }
    return _CanonicalizeInitialDir(initialDir, directory, false);
}


// ============================================================================
//
//  _ConvertFilterStrToSpec()
//  Converts a double-null-terminated filter string ("Desc\0*.ext\0...\0\0")
//  into a COMDLG_FILTERSPEC array. Pointers reference directly into lpFilter.
//  Caller must free the returned array with FreeMem().
//
static int _ConvertFilterStrToSpec(LPCWSTR lpFilter, COMDLG_FILTERSPEC **ppSpec)
{
    *ppSpec = nullptr;
    if (!lpFilter || *lpFilter == L'\0') {
        return 0;
    }
    // first pass: count pairs
    int count = 0;
    LPCWSTR p = lpFilter;
    while (*p) {
        p += lstrlenW(p) + 1; // skip name
        if (*p == L'\0') {
            break; // malformed: odd entry
        }
        p += lstrlenW(p) + 1; // skip spec
        ++count;
    }
    if (count == 0) {
        return 0;
    }
    auto *spec = static_cast<COMDLG_FILTERSPEC *>(AllocMem(
        count * sizeof(COMDLG_FILTERSPEC), HEAP_ZERO_MEMORY));
    if (!spec) {
        return 0;
    }
    // second pass: fill pairs
    p = lpFilter;
    int i = 0;
    while (*p && i < count) {
        spec[i].pszName = p;
        p += lstrlenW(p) + 1;
        spec[i].pszSpec = p;
        p += lstrlenW(p) + 1;
        ++i;
    }
    *ppSpec = spec;
    return count;
}



// ============================================================================
//
//  _ShowFileOpenDialog()
//
static bool _ShowFileOpenDialog(
    HWND hwndOwner,
    std::wstring& filePath,
    LPCWSTR lpInitialDir,
    LPCWSTR lpFilter,
    LPCWSTR lpDefExt,
    DWORD dwFosOptions)
{
    bool result = false;
    DWORD error = ERROR_SUCCESS;

    IFileOpenDialog *pfd = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_IFileOpenDialog, reinterpret_cast<void **>(&pfd));
    if (FAILED(hr)) {
        return false;
    }

    DWORD dwOptions = 0;
    pfd->GetOptions(&dwOptions);
    pfd->SetOptions(dwOptions | dwFosOptions);

    COMDLG_FILTERSPEC *filterSpec = nullptr;
    int const filterCount = _ConvertFilterStrToSpec(lpFilter, &filterSpec);
    if (filterCount > 0) {
        pfd->SetFileTypes(static_cast<UINT>(filterCount), filterSpec);
    }

    if (lpDefExt && *lpDefExt) {
        pfd->SetDefaultExtension(lpDefExt);
    }

    if (lpInitialDir && *lpInitialDir) {
        IShellItem *psiDir = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(lpInitialDir, nullptr,
                IID_IShellItem, reinterpret_cast<void **>(&psiDir)))) {
            pfd->SetFolder(psiDir);
            psiDir->Release();
        }
    }

    if (!filePath.empty()) {
        LPCWSTR fileName = Path_FindFileNamePath(filePath.c_str());
        if (fileName && *fileName) {
            pfd->SetFileName(fileName);
        }
    }

    hr = pfd->Show(hwndOwner);

    if (SUCCEEDED(hr)) {
        IShellItem *psiResult = nullptr;
        hr = pfd->GetResult(&psiResult);
        if (SUCCEEDED(hr) && psiResult) {
            LPWSTR pszPath = nullptr;
            hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
            if (SUCCEEDED(hr) && pszPath) {
                std::wstring selectedPath(pszPath);
                filePath.swap(selectedPath);
                result = true;
            } else {
                error = hr == E_OUTOFMEMORY ? ERROR_OUTOFMEMORY : ERROR_GEN_FAILURE;
            }
            CoTaskMemFree(pszPath);
            psiResult->Release();
        } else {
            error = hr == E_OUTOFMEMORY ? ERROR_OUTOFMEMORY : ERROR_GEN_FAILURE;
        }
    }

    if (filterSpec) {
        FreeMem(filterSpec);
    }
    pfd->Release();
    if (error != ERROR_SUCCESS) {
        InfoBoxLastError(L"OpenFileDlg", error);
    }
    return result;
}


// ============================================================================
//
//  _ShowFileSaveDialog()
//
static bool _ShowFileSaveDialog(
    HWND hwndOwner,
    std::wstring& filePath,
    LPCWSTR lpInitialDir,
    LPCWSTR lpFilter,
    LPCWSTR lpDefExt,
    DWORD dwFosOptions)
{
    bool result = false;
    DWORD error = ERROR_SUCCESS;

    IFileSaveDialog *pfd = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_IFileSaveDialog, reinterpret_cast<void **>(&pfd));
    if (FAILED(hr)) {
        return false;
    }

    DWORD dwOptions = 0;
    pfd->GetOptions(&dwOptions);
    pfd->SetOptions(dwOptions | dwFosOptions);

    COMDLG_FILTERSPEC *filterSpec = nullptr;
    int const filterCount = _ConvertFilterStrToSpec(lpFilter, &filterSpec);
    if (filterCount > 0) {
        pfd->SetFileTypes(static_cast<UINT>(filterCount), filterSpec);
    }

    if (lpDefExt && *lpDefExt) {
        pfd->SetDefaultExtension(lpDefExt);
    }

    if (lpInitialDir && *lpInitialDir) {
        IShellItem *psiDir = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(lpInitialDir, nullptr,
                IID_IShellItem, reinterpret_cast<void **>(&psiDir)))) {
            pfd->SetFolder(psiDir);
            psiDir->Release();
        }
    }

    if (!filePath.empty()) {
        LPCWSTR fileName = Path_FindFileNamePath(filePath.c_str());
        if (fileName && *fileName) {
            pfd->SetFileName(fileName);
        }
    }

    hr = pfd->Show(hwndOwner);

    if (SUCCEEDED(hr)) {
        IShellItem *psiResult = nullptr;
        hr = pfd->GetResult(&psiResult);
        if (SUCCEEDED(hr) && psiResult) {
            LPWSTR pszPath = nullptr;
            hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
            if (SUCCEEDED(hr) && pszPath) {
                std::wstring selectedPath(pszPath);
                filePath.swap(selectedPath);
                result = true;
            } else {
                error = hr == E_OUTOFMEMORY ? ERROR_OUTOFMEMORY : ERROR_GEN_FAILURE;
            }
            CoTaskMemFree(pszPath);
            psiResult->Release();
        } else {
            error = hr == E_OUTOFMEMORY ? ERROR_OUTOFMEMORY : ERROR_GEN_FAILURE;
        }
    }

    if (filterSpec) {
        FreeMem(filterSpec);
    }
    pfd->Release();
    if (error != ERROR_SUCCESS) {
        InfoBoxLastError(L"SaveFileDlg", error);
    }
    return result;
}


// ============================================================================
//
//  FileOpenDlg()  /  FileSaveDlg()
//  General-purpose IFileDialog wrappers for use across modules.
//  An empty initial directory leaves the dialog's own default.
//
bool FileOpenDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir,
                              LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions)
{
    if (!lpInitialDir) {
        assert("FileOpenDlg: lpInitialDir must be non-null" && false);
        return false;
    }
    return _ShowFileOpenDialog(hwnd, filePath, lpInitialDir, lpFilter, lpDefExt, dwFosOptions);
}

bool FileSaveDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir,
                              LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions)
{
    if (!lpInitialDir) {
        assert("FileSaveDlg: lpInitialDir must be non-null" && false);
        return false;
    }
    return _ShowFileSaveDialog(hwnd, filePath, lpInitialDir, lpFilter, lpDefExt, dwFosOptions);
}

// ============================================================================
//
//  OpenFileDlg()
//  An empty initial directory selects a reasonable default.
//
bool OpenFileDlg(HWND hwnd, std::wstring& filePath, LPCWSTR initialDir)
{
    if (!initialDir) {
        assert("OpenFileDlg: initialDir must be non-null" && false);
        return false;
    }
    WCHAR szDefExt[64] = { L'\0' };
    WCHAR szFilter[EXTENSIONS_FILTER_BUFFER];
    Style_GetFileFilterStr(szFilter, COUNTOF(szFilter), szDefExt, COUNTOF(szDefExt), false);

    std::wstring directory;
    DWORD const directoryError = _ResolveOpenInitialDir(initialDir, directory);
    if (directoryError != ERROR_SUCCESS) {
        InfoBoxLastError(L"OpenFileDlg", directoryError);
        return false;
    }

    LPCWSTR defExt = StrIsNotEmpty(szDefExt) ? szDefExt : Settings2.DefaultExtension;
    LPCWSTR initDir = directory.empty() ? nullptr : directory.c_str();

    return _ShowFileOpenDialog(hwnd, filePath, initDir, szFilter, defExt,
                               FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST |
                               FOS_DONTADDTORECENT | FOS_SHAREAWARE);
}

// ============================================================================
//
//  SaveFileDlg()
//  An empty initial directory selects a reasonable default.
//
bool SaveFileDlg(HWND hwnd, std::wstring& filePath, const std::wstring& initialDir)
{
    WCHAR szDefExt[64] = { L'\0' };
    WCHAR szFilter[EXTENSIONS_FILTER_BUFFER];
    Style_GetFileFilterStr(szFilter, COUNTOF(szFilter), szDefExt, COUNTOF(szDefExt), true);

    std::wstring directory;
    DWORD const directoryError = _CanonicalizeInitialDir(initialDir.c_str(), directory, true);
    if (directoryError != ERROR_SUCCESS) {
        InfoBoxLastError(L"SaveFileDlg", directoryError);
        return false;
    }

    LPCWSTR defExt = StrIsNotEmpty(szDefExt) ? szDefExt : Settings2.DefaultExtension;
    LPCWSTR initDir = directory.empty() ? nullptr : directory.c_str();

    return _ShowFileSaveDialog(hwnd, filePath, initDir, szFilter, defExt,
                               FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST |
                               FOS_DONTADDTORECENT);
}





#if FALSE
//=============================================================================
//
//  CreateAndSetFontDlgItemDPI()
//
HFONT CreateAndSetFontDlgItemDPI(HWND hdlg, const int idDlgItem, int fontSize, bool bold)
{
    NONCLIENTMETRICSW ncm = {0};
    ncm.cbSize            = sizeof(NONCLIENTMETRICSW);
    if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICSW), &ncm, 0, Scintilla_GetWindowDPI(hdlg))) {
        HDC const hdcSys = GetDC(nullptr);
        UINT const dpiSys = Scintilla_GetWindowDPI(nullptr);
        UINT const dpiDlg = Scintilla_GetWindowDPI(hdlg);
        if (fontSize <= 0) {
            fontSize = (ncm.lfMessageFont.lfHeight < 0) ? -ncm.lfMessageFont.lfHeight : ncm.lfMessageFont.lfHeight;
            if (fontSize == 0) {
                fontSize = 9;
            }
        }
        fontSize <<= 10; // precision
        fontSize = MulDiv(fontSize, USER_DEFAULT_SCREEN_DPI, dpiSys.y); // correction
        fontSize = ScaleIntByDPI(fontSize, dpiDlg);
        ncm.lfMessageFont.lfHeight = -(MulDiv(fontSize, GetDeviceCaps(hdcSys, LOGPIXELSY), 72) >> 10);
        ncm.lfMessageFont.lfWeight = bold ? FW_BOLD : FW_REGULAR;
        HFONT const hFont = CreateFontIndirectW(&ncm.lfMessageFont);
        if (idDlgItem > 0) {
            SendDlgItemMessageW(hdlg, idDlgItem, WM_SETFONT, static_cast<WPARAM>(hFont), true);
        }
        ReleaseDC(hdlg, hdcSys);
        return hFont;
    }
    return nullptr;
}
#endif


//=============================================================================

#if FALSE
void Handle_WM_PAINT(HWND hwnd)
{
    static HFONT hVersionFont = nullptr;

    PAINTSTRUCT ps;

    // Get a paint DC for current window.
    // Paint DC contains the right scaling to match
    // the monitor DPI where the window is located.
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rect;
    GetClientRect(hwnd, &rect);

    UINT cx = (rect.right - rect.left);
    UINT cy = (rect.bottom - rect.top);

    // Create a compatible bitmap using paint DC.
    // Compatible bitmap will be properly scaled in size internally and
    // transparently to the app to match current monitor DPI where
    // the window is located.
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, cx, cy);

    // Create a compatible DC, even without a bitmap selected,
    // compatible DC will inherit the paint DC GDI scaling
    // matching the window monitor DPI.
    HDC memDC = CreateCompatibleDC(hdc);

    // Selecting GDI scaled compatible bitmap in the
    // GDI scaled compatible DC.
    HBITMAP oldBitmap = static_cast<HBITMAP>(SelectObject(memDC, memBitmap));

    // Setting some properties in the compatible GDI scaled DC.
    if (hVersionFont) {
        DeleteObject(hVersionFont);
    }
    hVersionFont = GetStockObject(DEFAULT_GUI_FONT);

    SetTextColor(memDC, GetSysColor(COLOR_INFOTEXT));
    SetBkMode(memDC, TRANSPARENT);
    SelectObject(memDC, hVersionFont);

    // Drawing content on the compatible GDI scaled DC.
    // If the monitor DPI was 150% or 200%, text internally will
    // be draw at next integral scaling value, in current example
    // 200%.
    DrawText(memDC, ctx.balloonText, -1, &rect,
             DT_NOCLIP | DT_LEFT | DT_NOPREFIX | DT_WORDBREAK);

    // Copying the content back from compatible DC to paint DC.
    // Since both compatible DC and paint DC are GDI scaled,
    // content is copied without any stretching thus preserving
    // the quality of the rendering.
    BitBlt(hdc, 0, 0, cx, cy, memDC, 0, 0, 0);

    // Cleanup.
    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);

    // At this time the content is presented to the screen.
    // DWM (Desktop Window Manager) will scale down if required the
    // content to actual monitor DPI.
    // If the monitor DPI is already an integral one, for example 200%,
    // there would be no DWM down scaling.
    // If the monitor DPI is 150%, DWM will scale down rendered content
    // from 200% to 150%.
    // While not a perfect solution, it's better to scale-down content
    // instead of scaling-up since a lot of the details will be preserved
    // during scale-down.
    // The end result is that with GDI Scaling enabled, the content will
    // look less blurry on screen and in case of monitors with DPI setting
    // set to an integral value (200%, 300%) the vector based and text
    // content will be rendered natively at the monitor DPI looking crisp
    // on screen.

    EndPaint(hwnd, &ps);
}
#endif

//=============================================================================

//  End of Dialogs.cpp

