// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Print.cpp                                                                   *
*   Scintilla Printing Functionality                                          *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
* Mostly taken from SciTE, (c) Neil Hodgson                                   *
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

#include <sdkddkver.h>
#if !defined(WINVER)
#define WINVER _WIN32_WINNT_WIN10
#endif
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#if !defined(NTDDI_VERSION)
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif
#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
#define NOMINMAX 1
#include <windows.h>

#include <commctrl.h>
#include <objbase.h>     // STDMETHOD — gates PRINTDLGEX / PRINTPAGERANGE in commdlg.h
#include <commdlg.h>

#include "Helpers.h"
#include "MuiLanguage.h"
#include "Dialogs.h"
#include "SciCall.h"
#include "DarkMode/DarkMode.h"



float Style_GetBaseFontSize();
void UpdateStatusbar(const bool bForceRedraw);

// Stored objects...
static HGLOBAL hDevMode = nullptr;
static HGLOBAL hDevNames = nullptr;

static void EditPrintInit();


static void _StatusUpdatePrintPage(int iPageNum)
{
    WCHAR tch[80] = { L'\0' };
    FormatLngStringW(tch,COUNTOF(tch),IDS_MUI_PRINTFILE,iPageNum);
    StatusSetText(Globals.hwndStatus, STATUS_HELP, tch);
    //InvalidateRect(Globals.hwndStatus,NULL,TRUE);
}


//=============================================================================
//
//  EditPrint() - Code from SciTE
//
bool EditPrint(HWND hwnd,LPCWSTR pszDocTitle,LPCWSTR pszPageFormat)
{
    // Don't print empty documents
    if (SciCall_GetLength() == 0) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_PRINT_EMPTY);
        return true;
    }
    constexpr COLORREF const colorBlack = RGB(0x00, 0x00, 0x00);
    constexpr COLORREF const colorWhite = RGB(0xFF, 0xFF, 0xFF);

    // Modern Common Print Dialog (Win2000+, property-sheet host).
    // PRINTDLGEX has no nFromPage/nToPage; page ranges live in lpPageRanges.
    // Single-range to match the existing downstream loop behaviour.
    PRINTPAGERANGE pageRanges[1] = { { 1, 0xffffU } };

    PRINTDLGEX pdlg = {};
    pdlg.lStructSize    = sizeof(PRINTDLGEX);
    pdlg.hwndOwner      = GetParent(hwnd);
    pdlg.hDevMode       = hDevMode;
    pdlg.hDevNames      = hDevNames;
    pdlg.hDC            = nullptr;
    pdlg.Flags          = PD_USEDEVMODECOPIES | PD_ALLPAGES | PD_RETURNDC | PD_NOCURRENTPAGE;
    pdlg.nPageRanges    = 0;        // no preset ranges; user picks land here
    pdlg.nMaxPageRanges = ARRAYSIZE(pageRanges);
    pdlg.lpPageRanges   = pageRanges;
    pdlg.nMinPage       = 1;
    pdlg.nMaxPage       = 0xffffU;
    pdlg.nCopies        = 1;
    pdlg.nStartPage     = START_PAGE_GENERAL;

    DocPos const startPos = SciCall_GetSelectionStart();
    DocPos const endPos = SciCall_GetSelectionEnd();

    if (startPos == endPos) {
        pdlg.Flags |= PD_NOSELECTION;
    } else {
        pdlg.Flags |= PD_SELECTION;
    }

    // |= 0 - Don't display dialog box, just use the default printer and options
    if (Flags.PrintFileAndLeave == 1) {
        pdlg.Flags |= PD_RETURNDEFAULT;
    }

    HRESULT const hr = PrintDlgEx(&pdlg);
    if (FAILED(hr) || (pdlg.dwResultAction == PD_RESULT_CANCEL)) {
        return true;
    }

    hDevMode = pdlg.hDevMode;
    hDevNames = pdlg.hDevNames;

    HDC const hdc = pdlg.hDC;

    // Resolve the (single) page range; downstream code reads these instead of
    // the legacy nFromPage/nToPage fields, which PRINTDLGEX does not have.
    DWORD const dwPageFrom = (pdlg.nPageRanges > 0) ? pdlg.lpPageRanges[0].nFromPage : 1U;
    DWORD const dwPageTo   = (pdlg.nPageRanges > 0) ? pdlg.lpPageRanges[0].nToPage   : 0xffffU;

    // Get printer resolution
    POINT ptDpi;
    ptDpi.x = GetDeviceCaps(hdc, LOGPIXELSX);    // dpi in X direction
    ptDpi.y = GetDeviceCaps(hdc, LOGPIXELSY);    // dpi in Y direction

    // Start by getting the physical page size (in device units).
    POINT ptPage;
    ptPage.x = GetDeviceCaps(hdc, PHYSICALWIDTH);   // device units
    ptPage.y = GetDeviceCaps(hdc, PHYSICALHEIGHT);  // device units

    // Get the dimensions of the unprintable
    // part of the page (in device units).
    RECT rectPhysMargins;
    rectPhysMargins.left = GetDeviceCaps(hdc, PHYSICALOFFSETX);
    rectPhysMargins.top = GetDeviceCaps(hdc, PHYSICALOFFSETY);

    // To get the right and lower unprintable area,
    // we take the entire width and height of the paper and
    // subtract everything else.
    rectPhysMargins.right = ptPage.x            // total paper width
                            - GetDeviceCaps(hdc, HORZRES) // printable width
                            - rectPhysMargins.left;        // left unprintable margin

    rectPhysMargins.bottom = ptPage.y            // total paper height
                             - GetDeviceCaps(hdc, VERTRES)  // printable height
                             - rectPhysMargins.top;        // right unprintable margin

    // At this point, rectPhysMargins contains the widths of the
    // unprintable regions on all four sides of the page in device units.

    EditPrintInit();

    RECT rectMargins;
    // Take in account the page setup given by the user (if one value is not null)
    if (Settings.PrintMargin.left != 0 || Settings.PrintMargin.right != 0 ||
            Settings.PrintMargin.top != 0 || Settings.PrintMargin.bottom != 0) {
        // Convert the hundredths of millimeters (HiMetric) or
        // thousandths of inches (HiEnglish) margin values
        // from the Page Setup dialog to device units.
        // (There are 2540 hundredths of a mm in an inch.)
        WCHAR localeInfo[SMALL_BUFFER];
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IMEASURE, localeInfo, COUNTOF(localeInfo));

        RECT rectSetup;
        if (localeInfo[0] == L'0') {  // Metric system. L'1' is US System
            rectSetup.left = MulDiv (Settings.PrintMargin.left, ptDpi.x, 2540);
            rectSetup.top = MulDiv (Settings.PrintMargin.top, ptDpi.y, 2540);
            rectSetup.right  = MulDiv(Settings.PrintMargin.right, ptDpi.x, 2540);
            rectSetup.bottom  = MulDiv(Settings.PrintMargin.bottom, ptDpi.y, 2540);
        } else {
            rectSetup.left  = MulDiv(Settings.PrintMargin.left, ptDpi.x, 1000);
            rectSetup.top  = MulDiv(Settings.PrintMargin.top, ptDpi.y, 1000);
            rectSetup.right  = MulDiv(Settings.PrintMargin.right, ptDpi.x, 1000);
            rectSetup.bottom  = MulDiv(Settings.PrintMargin.bottom, ptDpi.y, 1000);
        }

        // Don't reduce margins below the minimum printable area
        rectMargins.left  = std::max<long>(rectPhysMargins.left, rectSetup.left);
        rectMargins.top  = std::max<long>(rectPhysMargins.top, rectSetup.top);
        rectMargins.right  = std::max<long>(rectPhysMargins.right, rectSetup.right);
        rectMargins.bottom  = std::max<long>(rectPhysMargins.bottom, rectSetup.bottom);
    } else {
        rectMargins.left  = rectPhysMargins.left;
        rectMargins.top  = rectPhysMargins.top;
        rectMargins.right  = rectPhysMargins.right;
        rectMargins.bottom  = rectPhysMargins.bottom;
    }

    // rectMargins now contains the values used to shrink the printable
    // area of the page.

    // Convert device coordinates into logical coordinates
    DPtoLP(hdc, reinterpret_cast<LPPOINT>(&rectMargins), 2);
    DPtoLP(hdc, reinterpret_cast<LPPOINT>(&rectPhysMargins), 2);

    // Convert page size to logical units and we're done!
    DPtoLP(hdc, static_cast<LPPOINT>(&ptPage), 1);

    int headerLineHeight = MulDiv(8, ptDpi.y, 72);

    HFONT fontHeader = CreateFont(headerLineHeight,
                                  0, 0, 0,
                                  FW_BOLD,
                                  0,
                                  0,
                                  0, 0, 0,
                                  0, 0, 0,
                                  L"Arial");

    SelectObject(hdc, fontHeader);

    TEXTMETRIC tm;
    GetTextMetrics(hdc, &tm);
    headerLineHeight = tm.tmHeight + tm.tmExternalLeading;

    if (Settings.PrintHeader == 3) {
        headerLineHeight = 0;
    }

    int footerLineHeight = MulDiv(7,ptDpi.y, 72);
    HFONT fontFooter = CreateFont(footerLineHeight,
                                  0, 0, 0,
                                  FW_REGULAR,
                                  0,
                                  0,
                                  0, 0, 0,
                                  0, 0, 0,
                                  L"Arial");

    SelectObject(hdc, fontFooter);
    GetTextMetrics(hdc, &tm);
    footerLineHeight = tm.tmHeight + tm.tmExternalLeading;

    if (Settings.PrintFooter == 1) {
        footerLineHeight = 0;
    }

    DOCINFO di = { sizeof(DOCINFO), nullptr, nullptr, nullptr, 0 };
    di.lpszDocName = pszDocTitle;
    di.lpszOutput = nullptr;
    di.lpszDatatype = nullptr;
    di.fwType = 0;
    if (StartDoc(hdc, &di) < 0) {
        DeleteDC(hdc);
        if (fontHeader) {
            DeleteObject(fontHeader);
        }
        if (fontFooter) {
            DeleteObject(fontFooter);
        }
        return false;
    }

    // Get current date...
    WCHAR dateString[MIDSZ_BUFFER] = { L'\0' };
    SYSTEMTIME st;
    GetLocalTime(&st);
    GetDateFormat(LOCALE_USER_DEFAULT,DATE_SHORTDATE,&st,nullptr,dateString,MIDSZ_BUFFER);

    // Get current time...
    if (Settings.PrintHeader == 0) {
        WCHAR timeString[SMALL_BUFFER] = { L'\0' };
        GetTimeFormat(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&st,nullptr,timeString,SMALL_BUFFER);
        StringCchCat(dateString,COUNTOF(dateString),L" ");
        StringCchCat(dateString,COUNTOF(dateString),timeString);
    }

    // Set print color mode
    constexpr int const printColorModes[6] = {
        SC_PRINT_NORMAL,
        SC_PRINT_INVERTLIGHT,
        SC_PRINT_BLACKONWHITE,
        SC_PRINT_COLOURONWHITE,
        SC_PRINT_COLOURONWHITEDEFAULTBG,
        SC_PRINT_SCREENCOLOURS
    };

    SciCall_SetPrintColourMode(printColorModes[Settings.PrintColorMode]);
    //SendMessage(hwnd, SCI_SETPRINTWRAPMODE, SC_WRAP_WORD, 0); // default: SC_WRAP_WORD

    // Set print magnification (convert NP3 percent to Scintilla additive points)
    auto const printZoomLevel = static_cast<int>((static_cast<__int64>(NP3_ZOOM_BASE_FONT_SIZE) * (Settings.PrintZoom - 100) + 5000) / 10000);
    SciCall_SetPrintMagnification(printZoomLevel);

    DocPos const lengthDocMax = SciCall_GetTextLength();
    DocPos lengthDoc = lengthDocMax;
    DocPos lengthPrinted = 0;

    // Requested to print selection
    if (pdlg.Flags & PD_SELECTION) {
        if (startPos > endPos) {
            lengthPrinted = endPos;
            lengthDoc = startPos;
        } else {
            lengthPrinted = startPos;
            lengthDoc = endPos;
        }

        if (lengthPrinted < 0) {
            lengthPrinted = 0;
        }
        if (lengthDoc > lengthDocMax) {
            lengthDoc = lengthDocMax;
        }
    }

    // We must substract the physical margins from the printable area
    struct Sci_RangeToFormat frPrint = { nullptr };
    frPrint.hdc = hdc;
    frPrint.hdcTarget = hdc;
    frPrint.rc.left = rectMargins.left - rectPhysMargins.left;
    frPrint.rc.top = rectMargins.top - rectPhysMargins.top;
    frPrint.rc.right = ptPage.x - rectMargins.right - rectPhysMargins.left;
    frPrint.rc.bottom = ptPage.y - rectMargins.bottom - rectPhysMargins.top;
    frPrint.rcPage.left = 0;
    frPrint.rcPage.top = 0;
    frPrint.rcPage.right = ptPage.x - rectPhysMargins.left - rectPhysMargins.right - 1;
    frPrint.rcPage.bottom = ptPage.y - rectPhysMargins.top - rectPhysMargins.bottom - 1;
    frPrint.rc.top += headerLineHeight + headerLineHeight / 2;
    frPrint.rc.bottom -= footerLineHeight + footerLineHeight / 2;

    // Print each page
    int pageNum = 1;
    WCHAR pageString[32] = { L'\0' };

    while (lengthPrinted < lengthDoc) {
        bool const printPage = (!(pdlg.Flags & PD_PAGENUMS) ||
                          ((static_cast<DWORD>(pageNum) >= dwPageFrom) && (static_cast<DWORD>(pageNum) <= dwPageTo)));

        StringCchPrintf(pageString,COUNTOF(pageString),pszPageFormat,pageNum);

        if (printPage) {

            // Show wait cursor...
            SciCall_SetCursor(SC_CURSORWAIT);

            // Display current page number in Statusbar
            _StatusUpdatePrintPage(pageNum);

            StartPage(hdc);

            SetTextColor(hdc, colorBlack);
            SetBkColor(hdc, colorWhite);
            SelectObject(hdc, fontHeader);
            UINT const ta = SetTextAlign(hdc, TA_BOTTOM);
            RECT rcw = {frPrint.rc.left, frPrint.rc.top - headerLineHeight - headerLineHeight / 2,
                        frPrint.rc.right, frPrint.rc.top - headerLineHeight / 2
                       };
            rcw.bottom = rcw.top + headerLineHeight;

            if (Settings.PrintHeader < 3) {
                ExtTextOut(hdc, frPrint.rc.left + 5, frPrint.rc.top - headerLineHeight / 2,
                           /*ETO_OPAQUE*/0, &rcw, pszDocTitle,
                           static_cast<UINT>(StringCchLenW(pszDocTitle,0)), nullptr);
            }

            // Print date in header
            if (Settings.PrintHeader == 0 || Settings.PrintHeader == 1) {
                SIZE sizeInfo;
                SelectObject(hdc,fontFooter);
                GetTextExtentPoint32(hdc,dateString,static_cast<int>(StringCchLenW(dateString,COUNTOF(dateString))),&sizeInfo);
                ExtTextOut(hdc, frPrint.rc.right - 5 - sizeInfo.cx, frPrint.rc.top - headerLineHeight / 2,
                           /*ETO_OPAQUE*/0, &rcw, dateString,
                           static_cast<UINT>(StringCchLenW(dateString,COUNTOF(dateString))), nullptr);
            }

            if (Settings.PrintHeader < 3) {
                SetTextAlign(hdc, ta);
                HPEN pen = CreatePen(0, 1, RGB(0,0,0));
                auto const penOld = static_cast<HPEN>(SelectObject(hdc, pen));
                MoveToEx(hdc, frPrint.rc.left, frPrint.rc.top - headerLineHeight / 4, nullptr);
                LineTo(hdc, frPrint.rc.right, frPrint.rc.top - headerLineHeight / 4);
                SelectObject(hdc, penOld);
                DeleteObject(pen);
            }
        }

        frPrint.chrg.cpMin = static_cast<DocPosCR>(lengthPrinted);
        frPrint.chrg.cpMax = static_cast<DocPosCR>(lengthDoc);

        lengthPrinted = static_cast<int>(SciCall_FormatRange(printPage, &frPrint));

        if (printPage) {
            SetTextColor(hdc, colorBlack);
            SetBkColor(hdc, colorWhite);
            SelectObject(hdc, fontFooter);
            UINT const ta = SetTextAlign(hdc, TA_TOP);
            RECT const rcw = {frPrint.rc.left, frPrint.rc.bottom + footerLineHeight / 2,
                        frPrint.rc.right, frPrint.rc.bottom + footerLineHeight + footerLineHeight / 2
                       };

            if (Settings.PrintFooter == 0) {
                SIZE sizeFooter;
                GetTextExtentPoint32(hdc,pageString,static_cast<int>(StringCchLenW(pageString,COUNTOF(pageString))),&sizeFooter);
                ExtTextOut(hdc, frPrint.rc.right - 5 - sizeFooter.cx, frPrint.rc.bottom + footerLineHeight / 2,
                           /*ETO_OPAQUE*/0, &rcw, pageString,
                           static_cast<UINT>(StringCchLenW(pageString,COUNTOF(pageString))), nullptr);

                SetTextAlign(hdc, ta);
                HPEN pen = ::CreatePen(0, 1, RGB(0,0,0));
                auto const penOld = static_cast<HPEN>(SelectObject(hdc, pen));
                SetBkColor(hdc, colorWhite);
                MoveToEx(hdc, frPrint.rc.left, frPrint.rc.bottom + footerLineHeight / 4, nullptr);
                LineTo(hdc, frPrint.rc.right, frPrint.rc.bottom + footerLineHeight / 4);
                SelectObject(hdc, penOld);
                DeleteObject(pen);
            }

            EndPage(hdc);
        }
        pageNum++;

        if ((pdlg.Flags & PD_PAGENUMS) && (static_cast<DWORD>(pageNum) > dwPageTo)) {
            break;
        }
    }

    SciCall_FormatRange(false, nullptr);

    EndDoc(hdc);
    DeleteDC(hdc);
    if (fontHeader) {
        DeleteObject(fontHeader);
    }
    if (fontFooter) {
        DeleteObject(fontFooter);
    }

    // Remove wait cursor...
    {
        POINT pt;
        SciCall_SetCursor(SC_CURSORNORMAL);
        GetCursorPos(&pt);
        SetCursorPos(pt.x, pt.y);
    }

    // Restore status bar to normal display - fixes #5313
    UpdateStatusbar(true);

    return true;
}


//=============================================================================
//
//  LPSETUPHOOKPROC LPSetupHookProc() - Code from SciTE
//
//  Custom controls: 30 Zoom
//                   31 Spin
//                   32 Header
//                   33 Footer
//                   34 Colors
//
static UINT_PTR CALLBACK _LPSetupHookProc(HWND hwnd, UINT uiMsg, WPARAM wParam, LPARAM lParam) noexcept
{
    UNREFERENCED_PARAMETER(lParam);

    switch (uiMsg) {
    case WM_INITDIALOG: {
        WCHAR tch[512];
        WCHAR *p1 = nullptr, *p2 = nullptr;

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            SetExplorerTheme(GetDlgItem(hwnd, IDC_PRINTER));
            int const ctl[] = { 30, 31, 32, 33, 34, cmb2, cmb3, 1037, 1038, 1056, 1057, 1072, 1073, 1074, 1075, 1076, 1089, 1090,
                                1102, 1103, 1104, 1105,         // margin labels
                                1155, 1156, 1157, 1158,         // margin edits
                                1080, 1081, 1082,               // preview rects
                                IDC_STATIC, IDC_STATIC2, IDC_STATIC3, IDC_STATIC4, IDC_STATIC5, IDC_STATIC6
                              };
            for (int const i : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, i), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        UDACCEL const acc[1] = { { 0, 10 } };
        SendDlgItemMessage(hwnd, 30, EM_LIMITTEXT, 4, 0);
        SendDlgItemMessage(hwnd, 31, UDM_SETACCEL, 1, reinterpret_cast<WPARAM>(acc));
        SendDlgItemMessage(hwnd, 31, UDM_SETRANGE32, NP3_MIN_ZOOM_PERCENT, NP3_MAX_ZOOM_PERCENT);
        SendDlgItemMessage(hwnd, 31, UDM_SETPOS32, 0, Settings.PrintZoom);

        // Set header options
        GetLngString(IDS_MUI_PRINT_HEADER, tch, COUNTOF(tch));
        StringCchCat(tch, COUNTOF(tch), L"|");
        p1 = tch;
        p2 = StrChr(p1, L'|');
        while (p2) {
            *p2++ = L'\0';
            if (*p1) {
                SendDlgItemMessage(hwnd, 32, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p1));
            }
            p1 = p2;
            p2 = StrChr(p1, L'|'); // next
        }
        SendDlgItemMessage(hwnd, 32, CB_SETCURSEL, static_cast<WPARAM>(Settings.PrintHeader), 0);

        // Set footer options
        GetLngString(IDS_MUI_PRINT_FOOTER, tch, COUNTOF(tch));
        StringCchCat(tch, COUNTOF(tch), L"|");
        p1 = tch;
        p2 = StrChr(p1, L'|');
        while (p2) {
            *p2++ = L'\0';
            if (*p1) {
                SendDlgItemMessage(hwnd, 33, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p1));
            }
            p1 = p2;
            p2 = StrChr(p1, L'|'); // next
        }
        SendDlgItemMessage(hwnd, 33, CB_SETCURSEL, static_cast<WPARAM>(Settings.PrintFooter), 0);

        // Set color options
        GetLngString(IDS_MUI_PRINT_COLOR, tch, COUNTOF(tch));
        StringCchCat(tch, COUNTOF(tch), L"|");
        p1 = tch;
        p2 = StrChr(p1, L'|');
        while (p2) {
            *p2++ = L'\0';
            if (*p1) {
                SendDlgItemMessage(hwnd, 34, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p1));
            }
            p1 = p2;
            p2 = StrChr(p1, L'|'); // next
        }
        SendDlgItemMessage(hwnd, 34, CB_SETCURSEL, static_cast<LPARAM>(Settings.PrintColorMode), 0);

        // Make combos handier
        SendDlgItemMessage(hwnd, 32, CB_SETEXTENDEDUI, true, 0);
        SendDlgItemMessage(hwnd, 33, CB_SETEXTENDEDUI, true, 0);
        SendDlgItemMessage(hwnd, 34, CB_SETEXTENDEDUI, true, 0);
        SendDlgItemMessage(hwnd, 1137, CB_SETEXTENDEDUI, true, 0);
        SendDlgItemMessage(hwnd, 1138, CB_SETEXTENDEDUI, true, 0);

        SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
    }
    break;

    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        break;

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

            int const ctl[] = { IDOK, IDCANCEL, IDC_PRINTER,
                                30, 31, 32, 33, 34,         // custom: zoom, spin, header, footer, color
                                1137, 1138,                 // standard: paper size, source combos
                                1155, 1156, 1157, 1158      // standard: margin edits
                              };
            for (int const id : ctl) {
                HWND const hCtl = GetDlgItem(hwnd, id);
                AllowDarkModeForWindowEx(hCtl, darkModeEnabled);
                SendMessage(hCtl, WM_THEMECHANGED, 0, 0);
            }
            UpdateWindowEx(hwnd);
        }
        break;

#endif
    case WM_COMMAND:
        if (IsYesOkay(wParam)) {
            BOOL bError = FALSE;
            auto const iZoom = static_cast<int>(SendDlgItemMessage(hwnd, 31, UDM_GETPOS32, 0, reinterpret_cast<LPARAM>(&bError)));
            Settings.PrintZoom = bError ? Defaults.PrintZoom : iZoom;
            Settings.PrintHeader = static_cast<int>(SendDlgItemMessage(hwnd, 32, CB_GETCURSEL, 0, 0));
            Settings.PrintFooter = static_cast<int>(SendDlgItemMessage(hwnd, 33, CB_GETCURSEL, 0, 0));
            Settings.PrintColorMode = static_cast<int>(SendDlgItemMessage(hwnd, 34, CB_GETCURSEL, 0, 0));
        } else if (LOWORD(wParam) == IDC_PRINTER) {
            PostWMCommand(hwnd, 1026);
        }
        break;

    default:
        break;
    }
    return FALSE;
}


void EditPrintSetup(HWND hwnd)
{
    DLGTEMPLATE* const pDlgTemplate = LoadThemedDialogTemplate(MAKEINTRESOURCE(IDD_MUI_PAGESETUP),Globals.hLngResContainer);

    PAGESETUPDLG pdlg = { sizeof(PAGESETUPDLG) };
    pdlg.Flags = PSD_ENABLEPAGESETUPHOOK | PSD_ENABLEPAGESETUPTEMPLATEHANDLE;
    pdlg.lpfnPageSetupHook = _LPSetupHookProc;
    pdlg.hPageSetupTemplate = pDlgTemplate;
    pdlg.hwndOwner = GetParent(hwnd);
    pdlg.hInstance = Globals.hInstance;

    EditPrintInit();

    if (Settings.PrintMargin.left != 0 || Settings.PrintMargin.right != 0 ||
            Settings.PrintMargin.top != 0 || Settings.PrintMargin.bottom != 0) {
        pdlg.Flags |= PSD_MARGINS;

        pdlg.rtMargin.left = Settings.PrintMargin.left;
        pdlg.rtMargin.top = Settings.PrintMargin.top;
        pdlg.rtMargin.right = Settings.PrintMargin.right;
        pdlg.rtMargin.bottom = Settings.PrintMargin.bottom;
    }

    pdlg.hDevMode = hDevMode;
    pdlg.hDevNames = hDevNames;

    if (PageSetupDlg(&pdlg)) {

        Settings.PrintMargin.left = pdlg.rtMargin.left;
        Settings.PrintMargin.top = pdlg.rtMargin.top;
        Settings.PrintMargin.right = pdlg.rtMargin.right;
        Settings.PrintMargin.bottom = pdlg.rtMargin.bottom;

        hDevMode = pdlg.hDevMode;
        hDevNames = pdlg.hDevNames;
    }

    FreeMem(pDlgTemplate);
}


//=============================================================================
//
//  EditPrintInit() - Setup default page margin if no values from registry
//
static void EditPrintInit()
{
    if (Settings.PrintMargin.left  <= -1 || Settings.PrintMargin.top    <= -1 ||
            Settings.PrintMargin.right <= -1 || Settings.PrintMargin.bottom <= -1) {
        WCHAR localeInfo[3];
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IMEASURE, localeInfo, 3);
        LONG const _margin = (localeInfo[0] == L'0') ? 2000L : 1000L;  // Metric system. L'1' is US System
        Settings.PrintMargin = { _margin, _margin, _margin, _margin };
    }
}

#if 0
#include <fcntl.h>
#include <io.h>
//#include <iostream>
//#include <fstream>

void RedirectIOToConsole()
{
    int hConHandle;
    intptr_t lStdHandle;
    CONSOLE_SCREEN_BUFFER_INFO coninfo;
    FILE *fp;

    // allocate a console for this app
    AllocConsole();
    // set the screen buffer to be big enough to let us scroll text
    GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &coninfo);
    coninfo.dwSize.Y = 500;
    SetConsoleScreenBufferSize(GetStdHandle(STD_OUTPUT_HANDLE), coninfo.dwSize);

    // redirect unbuffered STDOUT to the console
    lStdHandle = static_cast<intptr_t>(GetStdHandle(STD_OUTPUT_HANDLE));
    hConHandle = _open_osfhandle(lStdHandle, _O_TEXT);
    fp = _fdopen(hConHandle, "w");
    *stdout = *fp;
    setvbuf(stdout, nullptr, _IONBF, 0);

    // redirect unbuffered STDIN to the console
    lStdHandle = static_cast<intptr_t>(GetStdHandle(STD_INPUT_HANDLE));
    hConHandle = _open_osfhandle(lStdHandle, _O_TEXT);
    fp = _fdopen(hConHandle, "r");
    *stdin = *fp;
    setvbuf(stdin, nullptr, _IONBF, 0);

    // redirect unbuffered STDERR to the console
    lStdHandle = static_cast<intptr_t>(GetStdHandle(STD_ERROR_HANDLE));
    hConHandle = _open_osfhandle(lStdHandle, _O_TEXT);
    fp = _fdopen(hConHandle, "w");
    *stderr = *fp;
    setvbuf(stderr, nullptr, _IONBF, 0);

    // make cout, wcout, cin, wcin, wcerr, cerr, wclog and clog point to console as well
    std::ios::sync_with_stdio();
}
#endif

// End of Print.cpp
