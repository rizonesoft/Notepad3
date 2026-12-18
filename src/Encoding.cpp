// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Encoding.c                                                                  *
*   Handling and Helpers for File Encoding                                    *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                                             *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/


#include "TargetVersion.h"
#include "Helpers.h"

#include <shellapi.h>
#include <commctrl.h>
#include <cstdlib>
#include <cassert>
#include <algorithm>

#include "Encoding.h"
#include "MuiLanguage.h"

#include "Scintilla.h"


// ============================================================================

// Supported Encodings
WCHAR wchANSI[16] = { L'\0' };
WCHAR wchOEM[16] = { L'\0' };


// special WideCharToMultiByte() encodings (set dwFlags=0 to avoid ERROR_INVALID_FLAGS)
const UINT uCodePageMBCS[] = {
    42,                                                                   // (Symbol)
    50220, 50221, 50222, 50225, 50227, 50229,                             // (Chinese, Japanese, Korean)
    52936,                                                                // (GB2312)
    54936,                                                                // (GB18030)
    57002, 57003, 57004, 57005, 57006, 57007, 57008, 57009, 57010, 57011, // (ISCII)
    65000,                                                                // (UTF-7)
    65001                                                                 // (UTF-8)
};

// ============================================================================


DWORD Encoding_GetWCMBFlagsByCodePage(const UINT codePage)
{
    DWORD flags = WC_NO_BEST_FIT_CHARS;
    for (auto const mbcsCodePage : uCodePageMBCS) {
        if (codePage == mbcsCodePage) {
            flags = 0UL;
            break;
        }
    }
    return flags;
}
// ============================================================================


cpi_enc_t Encoding_Current(cpi_enc_t iEncoding)
{
    static cpi_enc_t CurrentEncoding = CPI_NONE;

    if (iEncoding >= CPI_NONE) {
        if (Encoding_IsValid(iEncoding)) {
            CurrentEncoding = iEncoding;
        } else {
            CurrentEncoding = CPI_ANSI_DEFAULT;
        }
    }
    return CurrentEncoding;
}
// ============================================================================


cpi_enc_t Encoding_Forced(cpi_enc_t iEncoding)
{
    static cpi_enc_t SourceEncoding = CPI_NONE;

    if (iEncoding >= 0) {
        if (Encoding_IsValid(iEncoding)) {
            SourceEncoding = iEncoding;
        } else {
            SourceEncoding = Settings.DefaultEncoding;
        }
    } else if (iEncoding == CPI_NONE) {
        SourceEncoding = CPI_NONE;
    }
    return SourceEncoding;
}
// ============================================================================


cpi_enc_t  Encoding_SrcWeak(cpi_enc_t iSrcWeakEnc)
{
    static cpi_enc_t SourceWeakEncoding = CPI_NONE;

    if (iSrcWeakEnc >= 0) {
        if (Encoding_IsValid(iSrcWeakEnc)) {
            SourceWeakEncoding = iSrcWeakEnc;
        } else {
            SourceWeakEncoding = Settings.DefaultEncoding;
        }
    } else if (iSrcWeakEnc == CPI_NONE) {
        SourceWeakEncoding = CPI_NONE;
    }
    return SourceWeakEncoding;
}
// ============================================================================


void Encoding_InitDefaults()
{
    UINT const ansiCP = CodePageFromCharSet(ANSI_CHARSET);
    ChangeEncodingCodePage(CPI_ANSI_DEFAULT, ansiCP); // set ANSI system CP ()
    assert(g_Encodings[CPI_ANSI_DEFAULT].uCodePage == ansiCP);
    StringCchPrintf(wchANSI, COUNTOF(wchANSI), L" (CP-%u)", ansiCP);

    Globals.bIsCJKInputCodePage = IsDBCSCodePage(Scintilla_InputCodePage());

    for (cpi_enc_t i = CPI_UTF7 + 1; i < Encoding_CountOf(); ++i) {
        if (Encoding_IsValid(i) && (g_Encodings[i].uCodePage == g_Encodings[CPI_ANSI_DEFAULT].uCodePage)) {
            g_Encodings[i].uFlags |= NCP_ANSI;
            if (g_Encodings[i].uFlags & NCP_EXTERNAL_8BIT) {
                g_Encodings[CPI_ANSI_DEFAULT].uFlags |= NCP_EXTERNAL_8BIT;
            }
            break;
        }
    }

    ChangeEncodingCodePage(CPI_OEM, GetOEMCP()); // set OEM system CP
    StringCchPrintf(wchOEM, COUNTOF(wchOEM), L" (CP-%u)", g_Encodings[CPI_OEM].uCodePage);

    for (cpi_enc_t i = CPI_UTF7 + 1; i < Encoding_CountOf(); ++i) {
        if (Encoding_IsValid(i) && (g_Encodings[i].uCodePage == g_Encodings[CPI_OEM].uCodePage)) {
            g_Encodings[i].uFlags |= NCP_OEM;
            if (g_Encodings[i].uFlags & NCP_EXTERNAL_8BIT) {
                g_Encodings[CPI_OEM].uFlags |= NCP_EXTERNAL_8BIT;
            }
            break;
        }
    }

    // multi byte character sets
    for (cpi_enc_t i = 0; i < Encoding_CountOf(); ++i) {
        for (auto const codePage : uCodePageMBCS) {
            if (g_Encodings[i].uCodePage == codePage) {
                g_Encodings[i].uFlags |= NCP_MBCS;
            }
        }
    }

    Globals.DOSEncoding = CPI_OEM;
    // Try to set the DOS encoding to DOS-437 if the default OEMCP is not DOS-437
    if (g_Encodings[Globals.DOSEncoding].uCodePage != 437) {
        for (cpi_enc_t cpi = CPI_UTF7 + 1; cpi < Encoding_CountOf(); ++cpi) {
            if (Encoding_IsValid(cpi) && (g_Encodings[cpi].uCodePage == 437)) {
                Globals.DOSEncoding = cpi;
                break;
            }
        }
    }

}
// ============================================================================


int Encoding_MapIniSetting(bool bLoad, int iSetting)
{
    if (bLoad) {
        switch (iSetting) {
        case -1:
            return CPI_NONE;
        case  0:
            return CPI_ANSI_DEFAULT;
        case  1:
            return CPI_UNICODEBOM;
        case  2:
            return CPI_UNICODEBEBOM;
        case  3:
            return CPI_UTF8;
        case  4:
            return CPI_UTF8SIGN;
        case  5:
            return CPI_OEM;
        case  6:
            return CPI_UNICODE;
        case  7:
            return CPI_UNICODEBE;
        case  8:
            return CPI_UTF7;
        default: {
            for (cpi_enc_t i = CPI_UTF7 + 1; i < Encoding_CountOf(); i++) {
                if ((g_Encodings[i].uCodePage == static_cast<UINT>(iSetting)) && Encoding_IsValid(i)) {
                    return static_cast<int>(i);
                }
            }
            return Settings.DefaultEncoding;
        }
        }
    } else { // save
        switch (iSetting) {
        case CPI_NONE:
            return -1;
        case CPI_ANSI_DEFAULT:
            return  0;
        case CPI_UNICODEBOM:
            return  1;
        case CPI_UNICODEBEBOM:
            return  2;
        case CPI_UTF8:
            return  3;
        case CPI_UTF8SIGN:
            return  4;
        case CPI_OEM:
            return  5;
        case CPI_UNICODE:
            return  6;
        case CPI_UNICODEBE:
            return  7;
        case CPI_UTF7:
            return  8;
        default:
            if (Encoding_IsValid(static_cast<cpi_enc_t>(iSetting))) {
                return static_cast<int>(g_Encodings[iSetting].uCodePage);
            }
            return Settings.DefaultEncoding;
        }
    }
}
// ============================================================================


cpi_enc_t Encoding_MapSignature(cpi_enc_t iUni)
{
    if (iUni == CPI_UTF8SIGN) {
        return CPI_UTF8;
    }
    if (iUni == CPI_UNICODEBOM) {
        return CPI_UNICODE;
    }
    if (iUni == CPI_UNICODEBEBOM) {
        return CPI_UNICODEBE;
    }
    return iUni;
}
// ============================================================================


void Encoding_SetLabel(cpi_enc_t iEncoding)
{
    WCHAR wch1[128] = { L'\0' };
    GetLngString(g_Encodings[iEncoding].idsName, wch1, COUNTOF(wch1));

    // point to correct label in list
    WCHAR const* pwsz = StrChr(wch1, L';');
    if (pwsz) {
        pwsz = StrChr(CharNext(pwsz), L';');
        if (pwsz) {
            pwsz = CharNext(pwsz);
        }
    }
    if (!pwsz) {
        pwsz = wch1;
    }

    WCHAR wch2[128] = { L'\0' };
    StringCchCopyN(wch2, COUNTOF(wch2), pwsz, COUNTOF(wch1));

    if (Encoding_IsSystemANSI_CP(iEncoding)) {
        StringCchCatN(wch2, COUNTOF(wch2), wchANSI, COUNTOF(wchANSI));
    } else if (Encoding_IsSystemOEM(iEncoding)) {
        StringCchCatN(wch2, COUNTOF(wch2), wchOEM, COUNTOF(wchOEM));
    }

    StringCchCopyN(g_Encodings[iEncoding].wchLabel, COUNTOF(g_Encodings[iEncoding].wchLabel), wch2, COUNTOF(wch2));
}
// ============================================================================


cpi_enc_t Encoding_MatchW(LPCWSTR pwszTest)
{
    char tchTest[256] = { '\0' };
    WideCharToMultiByteEx(CP_ACP, 0, pwszTest, -1, tchTest, COUNTOF(tchTest), nullptr, nullptr);
    return Encoding_MatchA(tchTest);
}
// ============================================================================


cpi_enc_t Encoding_MatchA(const char *pchTest)
{
    char chTestLC[256];
    chTestLC[0] = ',';
    chTestLC[1] = '\0';
    StringCchCatA(chTestLC, 256, pchTest);
    CharLowerA(chTestLC);
    StringCchCatA(chTestLC, 256, ","); // parsing incl. comma
    for (cpi_enc_t cpiEncId = 0; cpiEncId < Encoding_CountOf(); cpiEncId++) {
        if (StrStrIA(g_Encodings[cpiEncId].pszParseNames, chTestLC)) {
            CPINFO cpi;
            if ((g_Encodings[cpiEncId].uFlags & NCP_INTERNAL) ||
                    (IsValidCodePage(g_Encodings[cpiEncId].uCodePage) &&
                     GetCPInfo(g_Encodings[cpiEncId].uCodePage, &cpi))) {
                return cpiEncId;
            }
            return CPI_NONE;
        }
    }
    return CPI_NONE;
}
// ============================================================================



cpi_enc_t Encoding_GetByCodePage(const UINT codepage)
{
    for (cpi_enc_t cpi = 0; cpi < Encoding_CountOf(); cpi++) {
        if (codepage == g_Encodings[cpi].uCodePage) {
            return cpi;
        }
    }
    return CPI_ANSI_DEFAULT;
}
// ============================================================================


bool Encoding_IsValid(cpi_enc_t iTestEncoding)
{
    CPINFO cpi;
    if (Encoding_IsValidIdx(iTestEncoding)) {
        if ((g_Encodings[iTestEncoding].uFlags & NCP_INTERNAL) ||
                (IsValidCodePage(g_Encodings[iTestEncoding].uCodePage) &&
                 GetCPInfo(g_Encodings[iTestEncoding].uCodePage, &cpi))) {
            return true;
        }
    }
    return false;
}
// ============================================================================


struct ENCODINGENTRY {
    cpi_enc_t id;
    WCHAR     wch[256];
};
using PENCODINGENTRY = ENCODINGENTRY*;

// for std::stable_sort: equal display names keep table order
static bool CmpEncoding(const ENCODINGENTRY& e1, const ENCODINGENTRY& e2)
{
    return StrCompareLinguistic(e1.wch, e2.wch, NORM_IGNORECASE) < 0;
}
// ============================================================================


void Encoding_AddToListView(HWND hwnd, cpi_enc_t idSel, bool bRecodeOnly)
{
    int iSelItem = -1;
    WCHAR wchBuf[256] = { L'\0' };

    auto const pEE = static_cast<PENCODINGENTRY>(AllocMem(Encoding_CountOf() * sizeof(ENCODINGENTRY), HEAP_ZERO_MEMORY));
    if (pEE) {
        for (cpi_enc_t i = 0; i < Encoding_CountOf(); i++) {
            pEE[i].id = i;
            GetLngString(g_Encodings[i].idsName, pEE[i].wch, COUNTOF(pEE[i].wch));
        }
        std::stable_sort(pEE, pEE + Encoding_CountOf(), CmpEncoding);

        LVITEM lvi = {};
        lvi.mask = LVIF_PARAM | LVIF_TEXT | LVIF_IMAGE;
        lvi.pszText = wchBuf;

        for (int i = 0; i < Encoding_CountOf(); i++) {
            cpi_enc_t const id = pEE[i].id;
            if (!bRecodeOnly || (g_Encodings[id].uFlags & NCP_RECODE)) {
                lvi.iItem = ListView_GetItemCount(hwnd);

                WCHAR *pwsz = StrChr(pEE[i].wch, L';');
                if (pwsz) {
                    StringCchCopyN(wchBuf, COUNTOF(wchBuf), CharNext(pwsz), COUNTOF(wchBuf));
                    pwsz = StrChr(wchBuf, L';');
                    if (pwsz) {
                        *pwsz = 0;
                    }
                } else {
                    StringCchCopyN(wchBuf, COUNTOF(wchBuf), pEE[i].wch, COUNTOF(wchBuf));
                }

                if (Encoding_IsSystemANSI_CP(id)) {
                    StringCchCatN(wchBuf, COUNTOF(wchBuf), wchANSI, COUNTOF(wchANSI));
                } else if (Encoding_IsSystemOEM(id)) {
                    StringCchCatN(wchBuf, COUNTOF(wchBuf), wchOEM, COUNTOF(wchOEM));
                }

                if (Encoding_IsValid(id)) {
                    lvi.iImage = 0;
                } else {
                    lvi.iImage = 1;
                }

                lvi.lParam = static_cast<LPARAM>(id);
                ListView_InsertItem(hwnd, &lvi);

                if (idSel == id) {
                    iSelItem = lvi.iItem;
                }
            }
        }
        FreeMem(pEE);
    }
    if (iSelItem != -1) {
        ListView_SetItemState(hwnd, iSelItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(hwnd, iSelItem, false);
    } else {
        ListView_SetItemState(hwnd, 0, LVIS_FOCUSED, LVIS_FOCUSED);
        ListView_EnsureVisible(hwnd, 0, false);
    }
}
// ============================================================================


bool Encoding_GetFromListView(HWND hwnd, cpi_enc_t* pidEncoding)
{
    LVITEM lvi = {};
    lvi.iItem = ListView_GetNextItem(hwnd, -1, LVNI_ALL | LVNI_SELECTED);
    lvi.iSubItem = 0;
    lvi.mask = LVIF_PARAM;

    if (ListView_GetItem(hwnd, &lvi)) {
        if (Encoding_IsValid(static_cast<cpi_enc_t>(lvi.lParam))) {
            *pidEncoding = static_cast<cpi_enc_t>(lvi.lParam);
        } else {
            *pidEncoding = CPI_NONE;
        }
        return true;
    }
    return false;
}
// ============================================================================


void Encoding_AddToComboboxEx(HWND hwnd, cpi_enc_t idSel, bool bRecodeOnly)
{
    int iSelItem = -1;
    WCHAR wchBuf[256] = { L'\0' };

    auto const pEE = static_cast<PENCODINGENTRY>(AllocMem(Encoding_CountOf() * sizeof(ENCODINGENTRY), HEAP_ZERO_MEMORY));
    if (pEE) {
        for (cpi_enc_t i = 0; i < Encoding_CountOf(); i++) {
            pEE[i].id = i;
            GetLngString(g_Encodings[i].idsName, pEE[i].wch, COUNTOF(pEE[i].wch));
        }
        std::stable_sort(pEE, pEE + Encoding_CountOf(), CmpEncoding);

        COMBOBOXEXITEM cbei = {};
        cbei.mask = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_LPARAM;
        cbei.pszText = wchBuf;
        cbei.cchTextMax = COUNTOF(wchBuf);
        cbei.iImage = 0;
        cbei.iSelectedImage = 0;

        for (int i = 0; i < Encoding_CountOf(); i++) {
            cpi_enc_t const id = pEE[i].id;
            if (!bRecodeOnly || (g_Encodings[id].uFlags & NCP_RECODE)) {
                cbei.iItem = SendMessage(hwnd, CB_GETCOUNT, 0, 0);

                WCHAR *pwsz = StrChr(pEE[i].wch, L';');
                if (pwsz) {
                    StringCchCopyN(wchBuf, COUNTOF(wchBuf), CharNext(pwsz), COUNTOF(wchBuf));
                    pwsz = StrChr(wchBuf, L';');
                    if (pwsz) {
                        *pwsz = 0;
                    }
                } else {
                    StringCchCopyN(wchBuf, COUNTOF(wchBuf), pEE[i].wch, COUNTOF(wchBuf));
                }

                if (Encoding_IsSystemANSI_CP(id)) {
                    StringCchCatN(wchBuf, COUNTOF(wchBuf), wchANSI, COUNTOF(wchANSI));
                } else if (id == CPI_OEM) {
                    StringCchCatN(wchBuf, COUNTOF(wchBuf), wchOEM, COUNTOF(wchOEM));
                }

                cbei.iImage = (Encoding_IsValid(id) ? 0 : 1);
                cbei.lParam = static_cast<LPARAM>(id);
                SendMessage(hwnd, CBEM_INSERTITEM, 0, reinterpret_cast<LPARAM>(&cbei));

                if (idSel == id) {
                    iSelItem = static_cast<int>(cbei.iItem);
                }
            }
        }
        FreeMem(pEE);
    }
    if (iSelItem != -1) {
        SendMessage(hwnd, CB_SETCURSEL, static_cast<WPARAM>(iSelItem), 0);
    }
}
// ============================================================================


bool Encoding_GetFromComboboxEx(HWND hwnd, cpi_enc_t* pidEncoding)
{
    COMBOBOXEXITEM cbei = {};
    cbei.iItem = SendMessage(hwnd, CB_GETCURSEL, 0, 0);
    cbei.mask = CBEIF_LPARAM;

    if (SendMessage(hwnd, CBEM_GETITEM, 0, reinterpret_cast<LPARAM>(&cbei))) {
        if (Encoding_IsValid(static_cast<cpi_enc_t>(cbei.lParam))) {
            *pidEncoding = static_cast<cpi_enc_t>(cbei.lParam);
        } else {
            *pidEncoding = -1;
        }
        return true;
    }
    return false;
}
// ============================================================================


UINT Encoding_GetCodePage(const cpi_enc_t iEncoding)
{
    return (iEncoding >= 0) ? g_Encodings[iEncoding].uCodePage : CP_ACP;
}
// ----------------------------------------------------------------------------

bool Encoding_IsDefault(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_DEFAULT) != 0) : (iEncoding == CPI_ASCII_7BIT);
}
// ----------------------------------------------------------------------------

bool Encoding_HasASCII7Bit(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_ASCII_7BIT) != 0) : (iEncoding == CPI_ASCII_7BIT);
}
// ----------------------------------------------------------------------------

bool Encoding_IsSystemANSI_CP(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_ANSI) != 0) : (iEncoding == CPI_ASCII_7BIT);
}
// ----------------------------------------------------------------------------

bool Encoding_IsSystemOEM(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_OEM) != 0) : (iEncoding == CPI_ASCII_7BIT);
}
// ----------------------------------------------------------------------------

bool Encoding_MaybeUTF8(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_UTF8) != 0) : (iEncoding == CPI_ASCII_7BIT);
}
// ----------------------------------------------------------------------------

bool Encoding_IsUTF8_SIGN(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_UTF8_SIGN) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_MaybeUTF8_NO_SIGN(const cpi_enc_t iEncoding)
{
    return  (Encoding_MaybeUTF8(iEncoding) && !Encoding_IsUTF8_SIGN(iEncoding));
}
// ----------------------------------------------------------------------------

bool Encoding_IsMBCS(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_MBCS) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsUNICODE(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_UNICODE) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsUNICODE_BOM(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_UNICODE_BOM) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsUNICODE_REVERSE(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_UNICODE_REVERSE) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsINTERNAL(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_INTERNAL) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsEXTERNAL_8BIT(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_EXTERNAL_8BIT) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsRECODE(const cpi_enc_t iEncoding)
{
    return  (iEncoding >= 0) ? ((g_Encodings[iEncoding].uFlags & NCP_RECODE) != 0) : false;
}
// ----------------------------------------------------------------------------

bool Encoding_IsCJK(const cpi_enc_t iEncoding)
{
    UINT const codePage = Encoding_GetCodePage(iEncoding);
    switch (codePage) {
    case 932:
    case 936:
    case 949:
    case 950:
    case 951:
    case 1361:
    case 10001:
    case 10002:
    case 10003:
    case 10008:
    case 20000:
    case 20932:
    case 20936:
    case 50220:
    case 50225:
    case 51949:
    case 52936:
    case 54936:
        return true;
    default:
        break;
    }
    return false;
}
// ============================================================================
// ============================================================================


void Encoding_SetDefaultFlag(const cpi_enc_t iEncoding)
{
    if (iEncoding >= 0) {
        g_Encodings[iEncoding].uFlags |= NCP_DEFAULT;
    }
}
// ----------------------------------------------------------------------------


const WCHAR* Encoding_GetLabel(const cpi_enc_t iEncoding)
{
    return (iEncoding >= 0) ? g_Encodings[iEncoding].wchLabel : nullptr;
}
// ----------------------------------------------------------------------------


const char* Encoding_GetParseNames(const cpi_enc_t iEncoding)
{
    return (iEncoding >= 0) ? g_Encodings[iEncoding].pszParseNames : nullptr;
}
// ----------------------------------------------------------------------------


int Encoding_GetNameA(const cpi_enc_t iEncoding, char* buffer, size_t cch)
{
    if (iEncoding >= 0) {
        const char* p = Encoding_GetParseNames(iEncoding);
        if (p && *p) {
            ++p;
            const char* q = StrChrA(p, ',');
            if (q && *q) {
                StringCchCopyNA(buffer, cch, p, (q - p));
                return static_cast<int>(std::min<size_t>((q - p), cch));
            }
        }
    }
    return 0;
}
// ----------------------------------------------------------------------------


int Encoding_GetNameW(const cpi_enc_t iEncoding, LPWSTR buffer, size_t cwch)
{
    char tmpbuffer[256] = { '\0' };
    Encoding_GetNameA(iEncoding, tmpbuffer, 256);
    return static_cast<int>(MultiByteToWideCharEx(Encoding_SciCP, 0, tmpbuffer, -1, buffer, cwch));
}
// ----------------------------------------------------------------------------


bool Has_UTF32_LE_BOM(const char* pBuf, size_t cnt)
{
    // UTF-32 LE BOM: FF FE 00 00
    return (pBuf && cnt >= 4 &&
            static_cast<unsigned char>(pBuf[0]) == 0xFF && static_cast<unsigned char>(pBuf[1]) == 0xFE &&
            static_cast<unsigned char>(pBuf[2]) == 0x00 && static_cast<unsigned char>(pBuf[3]) == 0x00);
}
// ----------------------------------------------------------------------------

bool Has_UTF32_BE_BOM(const char* pBuf, size_t cnt)
{
    // UTF-32 BE BOM: 00 00 FE FF
    return (pBuf && cnt >= 4 &&
            static_cast<unsigned char>(pBuf[0]) == 0x00 && static_cast<unsigned char>(pBuf[1]) == 0x00 &&
            static_cast<unsigned char>(pBuf[2]) == 0xFE && static_cast<unsigned char>(pBuf[3]) == 0xFF);
}
// ----------------------------------------------------------------------------

bool Has_UTF32_BOM(const char* pBuf, size_t cnt)
{
    return (Has_UTF32_LE_BOM(pBuf, cnt) || Has_UTF32_BE_BOM(pBuf, cnt));
}
// ----------------------------------------------------------------------------

bool Has_UTF16_LE_BOM(const char* pBuf, size_t cnt)
{
    if (!pBuf || cnt < 2 || Has_UTF32_LE_BOM(pBuf, cnt)) {
        return false; // UTF-32 LE BOM starts with FF FE — must not match as UTF-16 LE
    }
    return (static_cast<unsigned char>(pBuf[0]) == 0xFF && static_cast<unsigned char>(pBuf[1]) == 0xFE);
}
// ----------------------------------------------------------------------------

bool Has_UTF16_BE_BOM(const char* pBuf, size_t cnt)
{
    if (!pBuf || cnt < 2) {
        return false;
    }
    return (static_cast<unsigned char>(pBuf[0]) == 0xFE && static_cast<unsigned char>(pBuf[1]) == 0xFF);
}
// ----------------------------------------------------------------------------

bool Has_UTF16_BOM(const char* pBuf, size_t cnt)
{
    return (Has_UTF16_LE_BOM(pBuf, cnt) || Has_UTF16_BE_BOM(pBuf, cnt));
}
// ----------------------------------------------------------------------------

// ============================================================================

// ============================================================================


// Copyright (c) 2008-2010 Bjoern Hoehrmann <bjoern@hoehrmann.de>
// See http://bjoern.hoehrmann.de/utf-8/decoder/dfa/ for details.

// Single-pass strict UTF-8 scan. NUL bytes are processed as valid U+0000 so that one scan
// yields everything the detection needs:
//   return value / *pbWithNulls : valid UTF-8 without / with NUL bytes (mutually exclusive)
//   *pbHasNullBytes             : buffer contains 0x00 (also reported for invalid UTF-8)
//   *pbIsASCII                  : only 0x01-0x7F bytes (pure 7-bit text)
bool IsValidUTF8(const char* pTest, size_t nLength, bool* pbIsASCII, bool* pbHasNullBytes, bool* pbWithNulls)
{
    constexpr unsigned int UTF8_ACCEPT = 0;
    constexpr unsigned int UTF8_REJECT = 12;

    static const unsigned char utf8_dfa[] = {
        // The first part of the table maps bytes to character classes that
        // to reduce the size of the transition table and create bitmasks.
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,  9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,9,
        7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,  7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
        8,8,2,2,2,2,2,2,2,2,2,2,2,2,2,2,  2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,
        10,3,3,3,3,3,3,3,3,3,3,3,3,4,3,3, 11,6,6,6,5,8,8,8,8,8,8,8,8,8,8,8,

        // The second part is a transition table that maps a combination
        // of a state of the automaton and a character class to a state.
        0,12,24,36,60,96,84,12,12,12,48,72, 12,12,12,12,12,12,12,12,12,12,12,12,
        12, 0,12,12,12,12,12, 0,12, 0,12,12, 12,24,12,12,12,12,12,24,12,24,12,12,
        12,12,12,12,12,12,12,24,12,12,12,12, 12,24,12,12,12,12,12,12,12,24,12,12,
        12,12,12,12,12,12,12,36,12,36,12,12, 12,36,12,12,12,12,12,36,12,36,12,12,
        12,36,12,12,12,12,12,12,12,12,12,12,
    };

    const auto* pt = reinterpret_cast<const unsigned char*>(pTest);
    const unsigned char* const end = pt + nLength;

    unsigned int state = UTF8_ACCEPT;
    bool bNonASCII = false;
    bool bHasNull = false;
    bool bValid = true;

    while (pt < end) {
        // fast path: 8 ASCII bytes at once (only between multi-byte sequences)
        if ((state == UTF8_ACCEPT) && (static_cast<size_t>(end - pt) >= sizeof(uint64_t))) {
            uint64_t v = 0;
            memcpy(&v, pt, sizeof(v));
            if ((v & 0x8080808080808080ULL) == 0) {
                if (((v - 0x0101010101010101ULL) & ~v & 0x8080808080808080ULL) != 0) {
                    bHasNull = true;
                }
                pt += sizeof(v);
                continue;
            }
        }
        unsigned char const c = *pt++;
        if (c == 0) {
            bHasNull = true;
        } else if (c & 0x80) {
            bNonASCII = true;
        }
        state = utf8_dfa[256 + state + utf8_dfa[c]];
        if (state == UTF8_REJECT) {
            bValid = false;
            if (!bHasNull && (pt < end)) {
                bHasNull = (memchr(pt, 0, static_cast<size_t>(end - pt)) != nullptr); // UTF-16 detection needs this
            }
            break;
        }
    }
    bValid = bValid && (state == UTF8_ACCEPT);

    if (pbIsASCII) { *pbIsASCII = bValid && !bNonASCII && !bHasNull; }
    if (pbHasNullBytes) { *pbHasNullBytes = bHasNull; }
    if (pbWithNulls) { *pbWithNulls = bValid && bHasNull; }
    return bValid && !bHasNull;
}

// ----------------------------------------------------------------------------
// https://stackoverflow.com/questions/342409/how-do-i-base64-encode-decode-in-c
// ----------------------------------------------------------------------------

 /**
 * Base64 encoding/decoding (RFC1341)
 * Copyright (c) 2005, Jouni Malinen <j@w1.fi>
 *
 * This software may be distributed under the terms of the BSD license.
 * base64_encode - Base64 encode
 * @src: Data to be encoded
 * @len: Length of the data to be encoded
 * @out_len: Pointer to output length variable, or %NULL if not used
 * Returns: Allocated buffer of out_len bytes of encoded data,
 * or %NULL on failure
 *
 * Caller is responsible for freeing the returned buffer. Returned buffer is
 * nul terminated to make it easier to use as a C string. The nul terminator is
 * not included in out_len.
 */

static const unsigned char _Base64Table[65] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

unsigned char * Encoding_Base64Encode(const unsigned char *src, size_t len, size_t *out_len) {

    unsigned char *out = nullptr, *pos = nullptr;
    const unsigned char *end = nullptr, *in = nullptr;
    size_t olen = 0;

    olen = len * 4 / 3 + 4; /* 3-byte blocks to 4-byte */
    olen++;                 /* nul termination */
    if (olen < len) {
        return nullptr; /* integer overflow */
    }
    out = static_cast<unsigned char*>(AllocMem(olen, HEAP_ZERO_MEMORY));
    if (!out) {
        return nullptr;
    }

    end = src + len;
    in = src;
    pos = out;
    while (end - in >= 3) {
        *pos++ = _Base64Table[in[0] >> 2];
        *pos++ = _Base64Table[((in[0] & 0x03) << 4) | (in[1] >> 4)];
        *pos++ = _Base64Table[((in[1] & 0x0F) << 2) | (in[2] >> 6)];
        *pos++ = _Base64Table[in[2] & 0x3F];
        in += 3;
    }

    if (end - in) {
        *pos++ = _Base64Table[in[0] >> 2];
        if (end - in == 1) {
            *pos++ = _Base64Table[(in[0] & 0x03) << 4];
            *pos++ = '=';
        } else {
            *pos++ = _Base64Table[((in[0] & 0x03) << 4) | (in[1] >> 4)];
            *pos++ = _Base64Table[(in[1] & 0x0F) << 2];
        }
        *pos++ = '=';
    }
    *pos = '\0';
    if (out_len) {
        *out_len = pos - out;
    }
    return out;
}


// ----------------------------------------------------------------------------
// https://stackoverflow.com/questions/180947/base64-decode-snippet-in-c/13935718
// ----------------------------------------------------------------------------
// Decoder by Polfosol
// ----------------------------------------------------------------------------

static const unsigned char _Base64Index[256] = { 
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 62, 63, 62, 62, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61,  0,  0,  0,  0,  0,  0,
     0,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,  0,  0,  0,  0, 63,
     0, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51 };


unsigned char * Encoding_Base64Decode(const unsigned char *src, const size_t len, size_t *out_len) {

	const unsigned char *p = src;
    int const pad = len > 0 && (len % 4 || p[len - 1] == '=');

    size_t const L = ((len + 3) / 4 - pad) * 4;
    size_t const tail = len - L; // the last, padded or short group: up to two bytes
    size_t const olen = L / 4 * 3 + (pad ? 2 : 0);

    auto * out = static_cast<unsigned char*>(AllocMem(olen, HEAP_ZERO_MEMORY));
    if (!out) {
        return nullptr;
    }

    size_t j = 0;
    for (size_t i = 0; i < L; i += 4) {
        unsigned const n = _Base64Index[p[i]] << 18 | 
                           _Base64Index[p[i + 1]] << 12 | 
                           _Base64Index[p[i + 2]] << 6 | 
                           _Base64Index[p[i + 3]];
        out[j++] = static_cast<unsigned char>(n >> 16);
        out[j++] = static_cast<unsigned char>(n >> 8 & 0xFF);
        out[j++] = static_cast<unsigned char>(n & 0xFF);
    }
    if (pad && (tail >= 2)) { // a single character carries no whole byte
        unsigned n = _Base64Index[p[L]] << 18 | _Base64Index[p[L + 1]] << 12;
        out[j++] = static_cast<unsigned char>(n >> 16);
        if (tail >= 3 && p[L + 2] != '=') {
            n |= _Base64Index[p[L + 2]] << 6;
            out[j++] = static_cast<unsigned char>(n >> 8 & 0xFF);
        }
    }
    if (out_len) {
        *out_len = j;
    }
    return out;
}

// ============================================================================




