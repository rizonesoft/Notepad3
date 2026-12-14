// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Edit.cpp                                                                    *
*   Text File Editing Helper Stuff                                            *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include "tinyexprcpp/np3tinyexpr.h"
#include <algorithm>
#include <random>
#include <string>
#include <vector>


#include "Helpers.h"

#include <shlwapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <shellapi.h>
#include <ctime>
#include <cmath>
#include <cerrno>

#include "Styles.h"
#include "Dialogs.h"
#include "crypto/crypto.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"

#include "SciCall.h"

#include "Edit.h"



#ifndef LCMAP_TITLECASE
#define LCMAP_TITLECASE  0x00000300  // Title Case Letters bit mask
#endif

static char DelimChars[ANSI_CHAR_BUFFER] = { '\0' };
static char DelimCharsAccel[ANSI_CHAR_BUFFER] = { '\0' };
static char WordCharsDefault[ANSI_CHAR_BUFFER] = { '\0' };
static char WhiteSpaceCharsDefault[ANSI_CHAR_BUFFER] = { '\0' };
static char PunctuationCharsDefault[ANSI_CHAR_BUFFER] = { '\0' };
static char WordCharsAccelerated[ANSI_CHAR_BUFFER] = { '\0' };
static char WhiteSpaceCharsAccelerated[ANSI_CHAR_BUFFER] = { '\0' };
static char PunctuationCharsAccelerated[1] = { '\0' }; // empty!

static WCHAR W_DelimChars[ANSI_CHAR_BUFFER] = { L'\0' };
static WCHAR W_DelimCharsAccel[ANSI_CHAR_BUFFER] = { L'\0' };
static WCHAR W_WhiteSpaceCharsDefault[ANSI_CHAR_BUFFER] = { L'\0' };
static WCHAR W_WhiteSpaceCharsAccelerated[ANSI_CHAR_BUFFER] = { L'\0' };

static char AutoCompleteFillUpChars[64] = { '\0' };
static bool s_ACFillUpCharsHaveNewLn = false;

// Default Codepage and Character Set
#define W_AUTOC_WORD_ANSI1252 L"#$%&@0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyzÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖØÙÚÛÜÝÞßàáâãäåæçèéêëìíîïðñòóôõöøùúûüýþÿ"
static char AutoCompleteWordCharSet[ANSI_CHAR_BUFFER] = { L'\0' };


static LPCWSTR const s_pColorRegEx = L"#([0-9a-fA-F]){8}|#([0-9a-fA-F]){6}"; // ARGB, RGBA, RGB
static LPCWSTR const s_pColorRegEx_Tr = L"#([0-9a-fA-F]){8}";                // no RGB search (BGRA)

static LPCWSTR const s_pUnicodeRegEx = L"(\\\\[uU|xX]([0-9a-fA-F]){4}|\\\\[xX]([0-9a-fA-F]){2})+";

// https://mathiasbynens.be/demo/url-regex : @stephenhay
//#define HYPLNK_REGEX_FULL   L"\\b(?:(?:https?|ftp|file)://|www\\.|ftp\\.)[^\\s/$.?#].[^\\s]*"

// using  Gruber's  Liberal Regex Pattern for All URLs (https://gist.github.com/gruber/249502)
/// => unfortunately to slow to use as scanner
//#define HYPLNK_REGEX_FULL   L"(?i)\\b((?:[a-z][\\w-]+:(?:/{1,3}|[a-z0-9%])|www\\d{0,3}[.]|[a-z0-9.\\-]+[.][a-z]{2,4}/)"\
//                            L"(?:[^\\s()<>]+|\\(([^\\s()<>]+|(\\([^\\s()<>]+\\)))*\\))+"\
//                            L"(?:\\(([^\\s()<>]+|(\\([^\\s()<>]+\\)))*\\)|[^\\s`!()\\[\\]{};:'\".,<>?«»“”‘’]))"

// --- pretty fast ---
// https://www.regular-expressions.info/unicode.html
// \p{L} :  any kind of letter from any language
// \p{N} :  any kind of numeric character in any script
// \p{S} :  math symbols, currency signs, dingbats, box-drawing characters, etc.

// ---  URL valid codepoints  ---
//~#define HYPLNK_REGEX_VALID_CDPT    "\\p{L}\\p{N}\\p{Sc}\\p{So}\\*\\[\\];^°+§&@#/%=~_|'"
// URL valid codepoints w/o square-brackets
#define HYPLNK_REGEX_VALID_CDPT "\\p{L}\\p{N}\\p{Sc}\\p{So}\\*;^°+§&@#/%=~_|'"

#define HYPLNK_REGEX_FULL   "\\b(?:(?:https?|ftp)://|file:///|file://|mailto:|www\\.|ftp\\.)"\
                            "(?:\\([-" HYPLNK_REGEX_VALID_CDPT "?!:,.]*+\\)|[-" HYPLNK_REGEX_VALID_CDPT "?!:,.])*"\
                            "(?:\\([-" HYPLNK_REGEX_VALID_CDPT "?!:,.]*+\\)|[-" HYPLNK_REGEX_VALID_CDPT "])"

// Bare-path-with-line-spec detection. Conservative (Approach B): only paths
// followed by a digit suffix `:N`, `:N:M`, or `(N)` are detected — that's a
// strong signal the token is a file reference (compiler error, log entry,
// build output) rather than a noun in prose. Avoids the false-positive
// risk of hotspotting any drive-letter substring.
//
// Prefix arms: drive letter, UNC `\\host\share\`, or relative `.\`/`..\`.
// Leading lookbehind prevents accidental matches inside identifiers (e.g. a
// stray `xC:\foo:42` wouldn't start at the `C`). Body chars exclude the
// token-boundary set [\s'`"<>|*,;].
#define HYPLNK_REGEX_FILEREF "(?<![A-Za-z0-9_])"\
                             "(?:[A-Za-z]:[\\\\/]|\\\\\\\\[^\\s\\\\/]+\\\\[^\\s\\\\/]+\\\\|\\.{1,2}[\\\\/])"\
                             "[^\\s'`\"<>|*,;]+"\
                             "(?::\\d+(?::\\d+)?|\\(\\d+\\))"

static LPCSTR const s_pUrlRegExA = HYPLNK_REGEX_FULL;
static LPCWSTR const s_pUrlRegEx = _W(HYPLNK_REGEX_FULL);
static LPCWSTR const s_pFileRefRegEx = _W(HYPLNK_REGEX_FILEREF);

// ----------------------------------------------------------------------------

enum AlignMask {
    ALIGN_LEFT = 0,
    ALIGN_RIGHT = 1,
    ALIGN_CENTER = 2,
    ALIGN_JUSTIFY = 3,
    ALIGN_JUSTIFY_EX = 4
};

enum SortOrderMask {
    SORT_ASCENDING   = 0x001,
    SORT_DESCENDING  = 0x002,
    SORT_SHUFFLE     = 0x004,
    SORT_UNITEDUP    = 0x008,
    SORT_REMDUP      = 0x010,
    SORT_UNIQUNIQ    = 0x020,
    SORT_REMZEROLEN  = 0x040,
    SORT_REMWSPACELN = 0x080,
    SORT_NOCASE      = 0x100,
    SORT_LOGICAL     = 0x200,
    SORT_LEXICOGRAPH = 0x400,
    SORT_COLUMN      = 0x800
};


//=============================================================================
//
//  EditReplaceSelection()
//
void EditReplaceSelection(const char* text, bool bForceSel)
{
    UndoTransActionBegin();
    bool const bSelWasEmpty = SciCall_IsSelectionEmpty();
    DocPos const posSelBeg = SciCall_GetSelectionStart();
    SciCall_ReplaceSel(text);
    if (bForceSel || !bSelWasEmpty) {
        SciCall_SetSel(posSelBeg, SciCall_GetCurrentPos());
    }
    EndUndoTransAction();
}


//=============================================================================
//
//  EditSetWordDelimiter()
//
void EditInitWordDelimiter(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    ZeroMemory(WordCharsDefault, COUNTOF(WordCharsDefault));
    ZeroMemory(WhiteSpaceCharsDefault, COUNTOF(WhiteSpaceCharsDefault));
    ZeroMemory(PunctuationCharsDefault, COUNTOF(PunctuationCharsDefault));
    ZeroMemory(WordCharsAccelerated, COUNTOF(WordCharsAccelerated));
    ZeroMemory(WhiteSpaceCharsAccelerated, COUNTOF(WhiteSpaceCharsAccelerated));
    //ZeroMemory(PunctuationCharsAccelerated, COUNTOF(PunctuationCharsAccelerated)); // empty!

    // 1st get/set defaults
    SciCall_GetWordChars(WordCharsDefault);
    SciCall_GetWhiteSpaceChars(WhiteSpaceCharsDefault);
    SciCall_GetPunctuationChars(PunctuationCharsDefault);

    // default word delimiter chars are whitespace & punctuation & line ends
    const char* lineEnds = "\r\n";
    StringCchCopyA(DelimChars, COUNTOF(DelimChars), WhiteSpaceCharsDefault);
    StringCchCatA(DelimChars, COUNTOF(DelimChars), PunctuationCharsDefault);
    StringCchCatA(DelimChars, COUNTOF(DelimChars), lineEnds);

    // 2nd get user settings

    char whitesp[ANSI_CHAR_BUFFER*2] = { '\0' };
    if (StrIsNotEmpty(Settings2.ExtendedWhiteSpaceChars)) {
        WideCharToMultiByte(Encoding_SciCP, 0, Settings2.ExtendedWhiteSpaceChars, -1, whitesp, static_cast<int>(COUNTOF(whitesp)), nullptr, nullptr);
    }

    // 3rd set accelerated arrays

    // init with default
    StringCchCopyA(WhiteSpaceCharsAccelerated, COUNTOF(WhiteSpaceCharsAccelerated), WhiteSpaceCharsDefault);

    // add only 7-bit-ASCII chars to accelerated whitespace list
    size_t const wsplen = StringCchLenA(whitesp, ANSI_CHAR_BUFFER);
    for (size_t i = 0; i < wsplen; i++) {
        if (whitesp[i] & 0x7F) {
            if (!StrChrA(WhiteSpaceCharsAccelerated, whitesp[i])) {
                StringCchCatNA(WhiteSpaceCharsAccelerated, COUNTOF(WhiteSpaceCharsAccelerated), &(whitesp[i]), 1);
            }
        }
    }

    // construct word char array
    StringCchCopyA(WordCharsAccelerated, COUNTOF(WordCharsAccelerated), WordCharsDefault); // init
    // add punctuation chars not listed in white-space array
    size_t const pcdlen = StringCchLenA(PunctuationCharsDefault, ANSI_CHAR_BUFFER);
    for (size_t i = 0; i < pcdlen; i++) {
        if (!StrChrA(WhiteSpaceCharsAccelerated, PunctuationCharsDefault[i])) {
            StringCchCatNA(WordCharsAccelerated, COUNTOF(WordCharsAccelerated), &(PunctuationCharsDefault[i]), 1);
        }
    }

    // construct accelerated delimiters
    StringCchCopyA(DelimCharsAccel, COUNTOF(DelimCharsAccel), WhiteSpaceCharsDefault);
    StringCchCatA(DelimCharsAccel, COUNTOF(DelimCharsAccel), lineEnds);

    if (StrIsNotEmpty(Settings2.AutoCompleteFillUpChars)) {
        WideCharToMultiByte(Encoding_SciCP, 0, Settings2.AutoCompleteFillUpChars, -1, AutoCompleteFillUpChars, static_cast<int>(COUNTOF(AutoCompleteFillUpChars)), nullptr, nullptr);
        UnSlashA(AutoCompleteFillUpChars, Encoding_SciCP);

        s_ACFillUpCharsHaveNewLn = false;
        int i = 0;
        while (AutoCompleteFillUpChars[i]) {
            if ((AutoCompleteFillUpChars[i] == '\r') || (AutoCompleteFillUpChars[i] == '\n')) {
                s_ACFillUpCharsHaveNewLn = true;
                break;
            }
            ++i;
        }
    }
    SciCall_AutoCSetFillups(AutoCompleteFillUpChars);

    if (StrIsNotEmpty(Settings2.AutoCompleteWordCharSet)) {
        WideCharToMultiByte(Encoding_SciCP, 0, Settings2.AutoCompleteWordCharSet, -1, AutoCompleteWordCharSet, static_cast<int>(COUNTOF(AutoCompleteWordCharSet)), nullptr, nullptr);
        Globals.bUseLimitedAutoCCharSet = true;
    } else {
        WideCharToMultiByte(Encoding_SciCP, 0, W_AUTOC_WORD_ANSI1252, -1, AutoCompleteWordCharSet, static_cast<int>(COUNTOF(AutoCompleteWordCharSet)), nullptr, nullptr);
        Globals.bUseLimitedAutoCCharSet = false;
    }

    // construct wide char arrays
    MultiByteToWideChar(Encoding_SciCP, 0, DelimChars, -1, W_DelimChars, static_cast<int>(COUNTOF(W_DelimChars)));
    MultiByteToWideChar(Encoding_SciCP, 0, DelimCharsAccel, -1, W_DelimCharsAccel, static_cast<int>(COUNTOF(W_DelimCharsAccel)));
    MultiByteToWideChar(Encoding_SciCP, 0, WhiteSpaceCharsDefault, -1, W_WhiteSpaceCharsDefault, static_cast<int>(COUNTOF(W_WhiteSpaceCharsDefault)));
    MultiByteToWideChar(Encoding_SciCP, 0, WhiteSpaceCharsAccelerated, -1, W_WhiteSpaceCharsAccelerated, static_cast<int>(COUNTOF(W_WhiteSpaceCharsAccelerated)));
}

bool EditContainsWordDelimiter(LPCSTR text, size_t length)
{
    const char* const delims = Settings.AccelWordNavigation ? DelimCharsAccel : DelimChars;
    for (size_t i = 0; i < length && text[i]; ++i) {
        if (StrChrIA(delims, text[i])) {
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  EditSetNewText()
//
extern bool s_bFreezeAppTitle;

static void _PrepareDocBuffer(HWND hwnd)
{
    SciCall_Cancel();
    UpdateDocumentReadOnlyState();
    EditClearAllBookMarks(hwnd);
    EditClearAllOccurrenceMarkers(hwnd);
    SciCall_SetScrollWidth(1);
    SciCall_SetXOffset(0);
    FileVars_Apply(&Globals.fvCurFile);
    Sci_SetWrapModeEx(SC_WRAP_NONE);
}

void EditSetNewText(HWND hwnd, const char* lpstrText, DocPosU lenText, bool bClearUndoHistory, bool bReload)
{
    if (!lpstrText) {
        lenText = 0;
    }
    s_bFreezeAppTitle = true;


    // clear markers, flags and positions
    if (FocusedView.HideNonMatchedLines) {
        EditToggleView(hwnd);
    }

    // before any preparation: an undo transaction must not span the document swap
    EditSetDocumentOptions(hwnd, lenText);

    if (Flags.bHugeFileLoadState)
    {
        UndoRedoReset();
        _PrepareDocBuffer(hwnd);
        EditSetDocumentBuffer(lpstrText, lenText, bReload);
    }
    else {
        if (bClearUndoHistory) {
            UndoRedoReset();
        }
        _PrepareDocBuffer(hwnd);
        UndoTransActionBegin();
        EditSetDocumentBuffer(lpstrText, lenText, bReload);
        EndUndoTransAction();
    }
    s_bFreezeAppTitle = false;
}


//=============================================================================
//
//  EditReInterpretText()
//  memory ownership transfered to caller
//
static LPCH EditReInterpretText(LPCCH pchSource, const int szSrc, cpi_enc_t fromCP, cpi_enc_t asCP, int *plen_out) {

    int cmbch = 0;
    LPCH pchConvText = nullptr;

    int cwch = MultiByteToWideChar(Encoding_GetCodePage(fromCP), 0, pchSource, szSrc, nullptr, 0);
    auto* const pwchText = static_cast<WCHAR*>(AllocMem((static_cast<size_t>(cwch) + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
    if (pwchText) {
        cwch = MultiByteToWideChar(Encoding_GetCodePage(fromCP), 0, pchSource, szSrc, pwchText, cwch);
        cmbch = WideCharToMultiByte(Encoding_GetCodePage(asCP), 0, pwchText, cwch, nullptr, 0, nullptr, nullptr);
        pchConvText = static_cast<LPCH>(AllocMem(static_cast<size_t>(cmbch) + 1, HEAP_ZERO_MEMORY));
        if (pchConvText) {
            cmbch = WideCharToMultiByte(Encoding_GetCodePage(asCP), 0, pwchText, cwch, pchConvText, cmbch, nullptr, nullptr);
        } else {
            cmbch = 0;
        }
        FreeMem(pwchText);
    }
    if (plen_out) {
        *plen_out = cmbch;
    }
    return pchConvText;
}

//=============================================================================
//
//  EditConvertText()
//  MultiBytes(Sci) -> WideChar(destination) -> Sci(MultiByte)
//
bool EditConvertText(HWND hwnd, cpi_enc_t encSource, cpi_enc_t encDest)
{
    if ((encSource == encDest) || (Encoding_SciCP == encDest)) {
        return true;
    }
    if (!(Encoding_IsValid(encSource) && Encoding_IsValid(encDest))) {
        return false;
    }

    DocPos const length = SciCall_GetTextLength();

    if (length <= 0) {
        EditSetNewText(hwnd, "", 0, false, false);
        Encoding_Current(encDest);
        return true;
    }
    bool ok = false;
    // a failed size query (0) stops the conversion before its buffer is allocated
    DWORD dwConvError = ERROR_SUCCESS;
    auto const sizeQuery = [&dwConvError](ptrdiff_t size) {
        if (size == 0) {
            dwConvError = GetLastError();
        }
        return size;
    };
    LimitNotifyEvents();

    // moves the gap within Scintilla so that the text of the document is stored consecutively and
    // ensure there is a NUL character after the text
    const char* const pDoc = SciCall_GetCharacterPointer();

    // get text as wide char
    ptrdiff_t cbwText = sizeQuery(MultiByteToWideCharEx(Encoding_SciCP, 0, pDoc, -1, nullptr, 0));
    HeapMemPtr<WCHAR[]> pwchText(cbwText ? static_cast<WCHAR*>(AllocMem(cbwText * sizeof(WCHAR), HEAP_ZERO_MEMORY)) : nullptr);
    if (pwchText) {
        MultiByteToWideCharEx(Encoding_SciCP, 0, pDoc, -1, pwchText.get(), cbwText);
        // convert wide char to destination multibyte
        UINT const cpDst = Encoding_GetCodePage(encDest);
        ptrdiff_t cbText = sizeQuery(WideCharToMultiByteEx(cpDst, 0, pwchText.get(), -1, nullptr, 0, nullptr, nullptr));
        HeapMemPtr<char[]> pchText(cbText ? static_cast<char*>(AllocMem(cbText * sizeof(char), HEAP_ZERO_MEMORY)) : nullptr);
        if (pchText) {
            WideCharToMultiByteEx(cpDst, 0, pwchText.get(), -1, pchText.get(), cbText, nullptr, nullptr);
            // re-code to wide char
            cbwText = sizeQuery(MultiByteToWideCharEx(cpDst, 0, pchText.get(), -1, nullptr, 0));
            // a failed reallocation leaves the block with its owner
            auto* const pwchGrown = cbwText ? static_cast<WCHAR*>(ReAllocGrowMem(pwchText.get(), cbwText * sizeof(WCHAR), HEAP_ZERO_MEMORY)) : nullptr;
            if (pwchGrown) {
                (void)pwchText.release();
                pwchText.reset(pwchGrown);
                MultiByteToWideCharEx(cpDst, 0, pchText.get(), -1, pwchText.get(), cbwText);
                // convert to Scintilla format
                cbText = sizeQuery(WideCharToMultiByteEx(Encoding_SciCP, 0, pwchText.get(), -1, nullptr, 0, nullptr, nullptr));
                auto* const pchGrown = cbText ? static_cast<char*>(ReAllocGrowMem(pchText.get(), cbText * sizeof(char), HEAP_ZERO_MEMORY)) : nullptr;
                if (pchGrown) {
                    (void)pchText.release();
                    pchText.reset(pchGrown);
                    WideCharToMultiByteEx(Encoding_SciCP, 0, pwchText.get(), -1, pchText.get(), cbText, nullptr, nullptr);
                    pwchText.reset();
                    DocLn const  vis1stLine = SciCall_GetFirstVisibleLine();
                    DocPos const curPos = SciCall_GetCurrentPos();
                    EditSetNewText(hwnd, pchText.get(), (cbText - 1), true, false);
                    Encoding_Current(encDest);
                    Style_ResetCurrentLexer(hwnd);
                    SciCall_GotoPos(curPos);
                    SciCall_SetFirstVisibleLine(vis1stLine);
                    ok = true;
                }
            }
        }
    }
    RestoreNotifyEvents();
    if (dwConvError != ERROR_SUCCESS) {
        InfoBoxLastError(L"EditConvertText", dwConvError);
    }
    return ok;
}


//=============================================================================
//
//  EditSetNewEncoding()
//
bool EditSetNewEncoding(HWND hwnd, cpi_enc_t iNewEncoding, bool bSupressWarning)
{
    cpi_enc_t const iCurrentEncoding = Encoding_GetCurrent();

    if (iCurrentEncoding != iNewEncoding) {

        // suppress recoding message for certain encodings
        UINT const currentCP = Encoding_GetCodePage(iCurrentEncoding);
        UINT const targetCP  = Encoding_GetCodePage(iNewEncoding);
        if (((currentCP == 936) && ((targetCP == 52936) || (targetCP == 54936))) || (((currentCP == 52936) || (currentCP == 54936)) && (targetCP == 936))) {
            bSupressWarning = true;
        }

        if (Sci_IsDocEmpty()) {
            bool const doNewEncoding = (Sci_HaveUndoRedoHistory() && !bSupressWarning) ?
                                       IsYesOkay(InfoBoxLng(MB_YESNO, Constants.SuppressKey.MsgConv2, IDS_MUI_ASK_ENCODING2)) : true;

            if (doNewEncoding) {
                return EditConvertText(hwnd, iCurrentEncoding, iNewEncoding);
            }
        } else {

            if (!bSupressWarning) {
                bool const bIsCurANSI   = Encoding_IsSystemANSI_CP(iCurrentEncoding);
                bool const bIsTargetUTF = Encoding_MaybeUTF8(iNewEncoding) || Encoding_IsUNICODE(iNewEncoding);
                bSupressWarning         = bIsCurANSI && bIsTargetUTF;
            }

            bool const doNewEncoding = (!bSupressWarning) ? IsYesOkay(InfoBoxLng(MB_YESNO, Constants.SuppressKey.MsgConv1, IDS_MUI_ASK_ENCODING)) : true;
            if (doNewEncoding) {
                return EditConvertText(hwnd, iCurrentEncoding, iNewEncoding);
            }
        }
    }
    return false;
}


//=============================================================================
//
//  EditIsRecodingNeeded()
//
bool EditIsRecodingNeeded(WCHAR* pszText, int cchLen)
{
    if ((pszText == nullptr) || (cchLen < 1)) {
        return false;
    }

    UINT const codepage = Encoding_GetCodePage(Encoding_GetCurrent());

    if ((codepage == CP_UTF7) || (codepage == CP_UTF8)) {
        return false;
    }

    DWORD dwFlags = Encoding_GetWCMBFlagsByCodePage(codepage);
    if (dwFlags != 0) {
        dwFlags |= (WC_COMPOSITECHECK | WC_DEFAULTCHAR);
    }

    bool  const useNullParams = Encoding_IsMBCS(Encoding_GetCurrent()) ? true : false;

    BOOL bDefaultCharsUsed = FALSE;
    ptrdiff_t cch = 0;
    if (useNullParams) {
        cch = WideCharToMultiByteEx(codepage, 0, pszText, cchLen, nullptr, 0, nullptr, nullptr);
    } else {
        cch = WideCharToMultiByteEx(codepage, dwFlags, pszText, cchLen, nullptr, 0, nullptr, &bDefaultCharsUsed);
    }

    if (useNullParams && (cch == 0)) {
        if (GetLastError() != ERROR_NO_UNICODE_TRANSLATION) {
            cch = cchLen;    // don't care
        }
    }

    bool const bSuccess = ((cch >= cchLen) && (cch != 0xFFFD)) ? true : false;

    return (!bSuccess || bDefaultCharsUsed);
}



//=============================================================================
//
//  EditGetSelectedText()
//
size_t EditGetSelectedText(LPWSTR pwchBuffer, size_t wchCount)
{
    if (!pwchBuffer || (wchCount == 0)) {
        return FALSE;
    }
    size_t const selLen = SciCall_GetSelText(nullptr);
    if (0 < selLen) {
        char* const pszText = static_cast<char*>(AllocMem((selLen + 1), HEAP_ZERO_MEMORY));
        if (pszText) {
            SciCall_GetSelText(pszText);
            auto const count = static_cast<size_t>(MultiByteToWideChar(Encoding_SciCP, 0, pszText, -1, pwchBuffer, static_cast<int>(wchCount)));
            FreeMem(pszText);
            return count;
        }
    }
    if (wchCount > 0) {
        pwchBuffer[0] = L'\0';
        return 1;
    }
    return 0;
}



//=============================================================================
//
//  EditGetClipboardText()
//
char* EditGetClipboardText(HWND hwnd, bool bCheckEncoding, int* pLineCount, int* pLenLastLn)
{
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(GetParent(hwnd))) {
        char* const pEmpty = static_cast<char*>(AllocMem(1, HEAP_ZERO_MEMORY));
        return pEmpty;
    }

    // get clipboard
    HANDLE hmem = GetClipboardData(CF_UNICODETEXT);
    auto* pwch = static_cast<WCHAR*>(GlobalLock(hmem));
    int const wlen = static_cast<int>(StringCchLenW(pwch,0));

    if (bCheckEncoding && EditIsRecodingNeeded(pwch,wlen)) {
        const DocPos iPos = SciCall_GetCurrentPos();
        const DocPos iAnchor = SciCall_GetAnchor();

        // switch encoding to universal UTF-8 codepage
        SendWMCommand(Globals.hwndMain, IDM_ENCODING_UTF8);

        // restore and adjust selection
        if (iPos > iAnchor) {
            SciCall_SetSel(iAnchor, iPos);
        } else {
            SciCall_SetSel(iPos, iAnchor);
        }
        EditFixPositions();
    }

    // translate to SCI editor component codepage (default: UTF-8)
    char* pmch = nullptr;
    ptrdiff_t mlen = 0;
    bool bConverted = false;
    if (wlen > 0) {
        mlen = WideCharToMultiByteEx(Encoding_SciCP, 0, pwch, wlen, nullptr, 0, nullptr, nullptr);
        pmch = static_cast<char*>(AllocMem(mlen + 1, HEAP_ZERO_MEMORY));
        if (pmch && (mlen != 0)) {
            bConverted = (WideCharToMultiByteEx(Encoding_SciCP, 0, pwch, wlen, pmch, SizeOfMem(pmch), nullptr, nullptr) != 0);
        }
    } else {
        pmch = static_cast<char*>(AllocMem(1, HEAP_ZERO_MEMORY));
    }

    // clipboard data is no longer needed - release it on every path
    GlobalUnlock(hmem);
    CloseClipboard();

    if (!bConverted) {
        return pmch; // empty or failed conversion
    }

    int lineCount = 0;
    int lenLastLine = 0;

    if (SciCall_GetPasteConvertEndings()) {
        char* ptmp = static_cast<char*>(AllocMem((mlen+1)*2, HEAP_ZERO_MEMORY));
        if (ptmp) {
            char  const*s = pmch;
            char *d = ptmp;
            int const eolmode = SciCall_GetEOLMode();
            for (ptrdiff_t i = 0; (i <= mlen) && (*s != '\0'); ++i, ++lenLastLine) {
                if (*s == '\n' || *s == '\r') {
                    if (eolmode == SC_EOL_CR) {
                        *d++ = '\r';
                    } else if (eolmode == SC_EOL_LF) {
                        *d++ = '\n';
                    } else { // eolmode == SC_EOL_CRLF
                        *d++ = '\r';
                        *d++ = '\n';
                    }
                    if ((*s == '\r') && (i + 1 < mlen) && (*(s + 1) == '\n')) {
                        i++;
                        s++;
                    }
                    s++;
                    ++lineCount;
                    lenLastLine = 0;
                } else {
                    *d++ = *s++;
                }
            }
            *d = '\0';
            int const mlen2 = static_cast<int>(d - ptmp);

            FreeMem(pmch);
            pmch = static_cast<char*>(AllocMem(static_cast<size_t>(mlen2) + 1LL, HEAP_ZERO_MEMORY));
            if (pmch) {
                StringCchCopyA(pmch, SizeOfMem(pmch), ptmp);
            }
            FreeMem(ptmp);
        }
    } else {
        // count lines only
        char  const*s = pmch;
        for (ptrdiff_t i = 0; (i <= mlen) && (*s != '\0'); ++i, ++lenLastLine) {
            if (*s == '\n' || *s == '\r') {
                if ((*s == '\r') && (i + 1 < mlen) && (*(s + 1) == '\n')) {
                    i++;
                    s++;
                }
                s++;
                ++lineCount;
                lenLastLine = 0;
            }
        }
    }

    if (pLineCount) {
        *pLineCount = lineCount;
    }

    if (pLenLastLn) {
        *pLenLastLn = lenLastLine;
    }

    return pmch;
}


//=============================================================================
//
//  EditGetClipboardW()
//
void EditGetClipboardW(LPWSTR pwchBuffer, size_t wchLength)
{
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(Globals.hwndMain)) {
        return;
    }

    HANDLE const hmem = GetClipboardData(CF_UNICODETEXT);
    if (hmem) {
        const auto* const pwch = static_cast<const WCHAR*>(GlobalLock(hmem));
        if (pwch) {
            StringCchCopyW(pwchBuffer, wchLength, pwch);
        }
        GlobalUnlock(hmem);
    }
    CloseClipboard();
}


//=============================================================================
//
//  EditSetClipboardText()
//
bool EditSetClipboardText(HWND hwnd, const char* pszText, size_t cchText)
{
    if (!pszText || cchText == 0) {
        EditClearClipboard(hwnd);
        return true;
    }

    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        SciCall_CopyText(static_cast<DocPos>(cchText), pszText);
        return true;
    }

    WCHAR*          pszTextW = nullptr;
    ptrdiff_t const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(cchText), nullptr, 0);
    if (cchTextW > 0) {
        pszTextW = static_cast<WCHAR*>(AllocMem((cchTextW + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
        if (pszTextW) {
            MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(cchText), pszTextW, static_cast<int>(cchTextW + 1));
            pszTextW[cchTextW] = L'\0';
        }
    }

    if (pszTextW) {
        SetClipboardText(GetParent(hwnd), pszTextW, cchTextW);
        FreeMem(pszTextW);
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditAppendToClipboard() - (append current linebreak too - even if empty)
//
bool EditAppendToClipboard(HWND hwnd, const char* pszText, size_t cchText)
{
    bool            res = false;
    ptrdiff_t const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(cchText), nullptr, 0);
    HeapMemPtr<WCHAR[]> const pszTextW(static_cast<WCHAR*>(AllocMem((cchTextW + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY)));
    if (!pszTextW) {
        return res;
    }
    MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(cchText), pszTextW.get(), static_cast<int>(cchTextW + 1));
    pszTextW[cchTextW] = L'\0';

    HWND const hwndParent = GetParent(hwnd);
    if (!OpenClipboard(hwndParent)) {
        return res;
    }

    HANDLE const hOld = GetClipboardData(CF_UNICODETEXT);
    const auto* pszOld = static_cast<const WCHAR*>(GlobalLock(hOld));

    WCHAR pszSep[3] = { L'\0' };
    Sci_GetCurrentEOL_W(pszSep);

    size_t const cchNewText = cchTextW + StringCchLenW(pszOld, 0) + StringCchLenW(pszSep, 0);

    // Copy Clip & add line break
    HeapMemPtr<WCHAR[]> const pszNewTextW(static_cast<WCHAR*>(AllocMem((cchNewText + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY)));
    if (pszNewTextW) {
        if (pszOld) { StringCchCopy(pszNewTextW.get(), (cchNewText + 1), pszOld); }
        StringCchCat(pszNewTextW.get(), (cchNewText + 1), pszSep);
    }
    GlobalUnlock(hOld);
    CloseClipboard();

    // Add New
    if (pszNewTextW) {
        StringCchCat(pszNewTextW.get(), (cchNewText + 1), pszTextW.get());
        res = SetClipboardText(hwndParent, pszNewTextW.get(), cchNewText);
    }

    return res;
}



//=============================================================================
//
//  EditClearClipboard()
//
bool EditClearClipboard(HWND hwnd)
{
    bool ok = false;
    if (OpenClipboard(GetParent(hwnd))) {
        ok = EmptyClipboard();
        CloseClipboard();
    }
    return ok;
}


//=============================================================================
//
//  EditSwapClipboard()
//
bool EditSwapClipboard(HWND hwnd, bool bSkipUnicodeCheck)
{
    int lineCount = 0;
    int lenLastLine = 0;
    char* const pClip = EditGetClipboardText(hwnd, !bSkipUnicodeCheck, &lineCount, &lenLastLine);
    if (!pClip) {
        return false; // recoding canceled
    }
    auto const clipLen = static_cast<DocPos>(StringCchLenA(pClip,0));

    DocPos const iCurPos = SciCall_GetCurrentPos();
    DocPos const iAnchorPos = SciCall_GetAnchor();

    size_t const len = SciCall_GetSelText(nullptr);
    char* const pszText = (len > 0) ? static_cast<char*>(AllocMem((len + 1), HEAP_ZERO_MEMORY)) : nullptr;
    if ((len > 0) && !pszText) {
        FreeMem(pClip);
        return false;
    }

    LimitNotifyEvents();
    UndoTransActionBegin();

    if (len > 0) {
        SciCall_GetSelText(pszText);
        SciCall_Paste();  //~SciCall_ReplaceSel(pClip);
        EditSetClipboardText(hwnd, pszText, len);
    } else {
        SciCall_Paste();  //~SciCall_ReplaceSel(pClip);
        SciCall_Clear();
    }
    FreeMem(pszText);

    EndUndoTransAction();
    RestoreNotifyEvents();

    if (!Sci_IsMultiOrRectangleSelection()) {
        //~UndoTransActionBegin();
        if (iCurPos < iAnchorPos) {
            EditSetSelectionEx(iCurPos + clipLen, iCurPos, -1, -1);
        } else {
            EditSetSelectionEx(iAnchorPos, iAnchorPos + clipLen, -1, -1);
        }
        //~EndUndoTransAction();
    } else {
        // TODO: restore rectangular selection in case of swap clipboard
    }

    FreeMem(pClip);
    return true;
}



//=============================================================================
//
//  EditCopyRangeAppend()
//
bool EditCopyRangeAppend(HWND hwnd, DocPos posBegin, DocPos posEnd, bool bAppend)
{
    if (posBegin > posEnd) {
        swapos(&posBegin, &posEnd);
    }
    DocPos const length = (posEnd - posBegin);
    if (!length) {
        return true;
    }

    const char* const pszText = SciCall_GetRangePointer(posBegin, length);

    bool res = false;
    if (bAppend) {
        res = EditAppendToClipboard(hwnd, pszText, length);
    }
    else {
        res = EditSetClipboardText(hwnd, pszText, length);
    }
    return res;
}


//=============================================================================
//
// EditDetectEOLMode() - moved here to handle Unicode files correctly
// by zufuliu (https://github.com/zufuliu/notepad2)
//
void EditDetectEOLMode(LPCSTR lpData, size_t cbData, EditFileIOStatus* const status)
{
    if (!lpData || (cbData == 0)) {
        return;
    }

    /* '\r' and '\n' is not reused (e.g. as trailing byte in DBCS) by any known encoding,
    it's safe to check whole data byte by byte.*/

    DocLn lineCountCRLF = 0;
    DocLn lineCountCR = 0;
    DocLn lineCountLF = 0;

    const auto* ptr = reinterpret_cast<const uint8_t*>(lpData);
    // No NULL-terminated requirement for *ptr == '\n'
    const uint8_t* const end = reinterpret_cast<const uint8_t*>(lpData) + cbData - 1;

    uint32_t const mask = (1 << '\r') | (1 << '\n');
    do {
        // skip to line end
        uint8_t ch = 0;
        while (ptr < end && ((ch = *ptr++) > '\r' || ((mask >> ch) & 1) == 0)) {
            // nop
        }
        switch (ch) {
        case '\n':
            ++lineCountLF;
            break;
        case '\r':
            if (*ptr == '\n') {
                ++ptr;
                ++lineCountCRLF;
            } else {
                ++lineCountCR;
            }
            break;
        }
    } while (ptr < end);

    if (ptr == end) {
        switch (*ptr) {
        case '\n':
            ++lineCountLF;
            break;
        case '\r':
            ++lineCountCR;
            break;
        }
    }

    // values must kept in same order as SC_EOL_CRLF(0), SC_EOL_CR(1), SC_EOL_LF(2)
    DocLn const linesMax = std::max<DocLn>(std::max<DocLn>(lineCountCRLF, lineCountCR), lineCountLF);
    DocLn linesCount[3] = { 0, 0, 0 };
    linesCount[SC_EOL_CRLF] = lineCountCRLF;
    linesCount[SC_EOL_CR] = lineCountCR;
    linesCount[SC_EOL_LF] = lineCountLF;

    int iEOLMode = status->iEOLMode;
    if (linesMax != linesCount[iEOLMode]) {
        if (linesMax == linesCount[SC_EOL_CRLF]) {
            iEOLMode = SC_EOL_CRLF;
        } else if (linesMax == linesCount[SC_EOL_CR]) {
            iEOLMode = SC_EOL_CR;
        } else {
            iEOLMode = SC_EOL_LF;
        }
    }
    status->iEOLMode = iEOLMode;

    status->bInconsistentEOLs = 1 < ((!!lineCountCRLF) + (!!lineCountCR) + (!!lineCountLF));
    status->eolCount[SC_EOL_CRLF] = lineCountCRLF;
    status->eolCount[SC_EOL_CR] = lineCountCR;
    status->eolCount[SC_EOL_LF] = lineCountLF;
}


//=============================================================================
//
// EditIndentationCount() - check indentation consistency
//
void EditIndentationStatistic(HWND hwnd, EditFileIOStatus* const status)
{
    UNREFERENCED_PARAMETER(hwnd);

    int const tabWidth = Globals.fvCurFile.iTabWidth;
    int const indentWidth = Globals.fvCurFile.iIndentWidth;
    DocLn const lineCount = SciCall_GetLineCount();

    status->indentCount[I_TAB_LN] = 0;
    status->indentCount[I_SPC_LN] = 0;
    status->indentCount[I_MIX_LN] = 0;
    status->indentCount[I_TAB_MOD_X] = 0;
    status->indentCount[I_SPC_MOD_X] = 0;

    if (Flags.bHugeFileLoadState) {
        return;
    }

    for (DocLn line = 0; line < lineCount; ++line) {
        DocPos const lineStartPos = SciCall_PositionFromLine(line);
        DocPos const lineIndentBeg = SciCall_GetLineIndentPosition(line);
        DocPos const lineIndentDepth = SciCall_GetLineIndentation(line);

        int tabCount = 0;
        int blankCount = 0;
        int subSpcCnt = 0;
        DocPos const indentLen = (lineIndentBeg - lineStartPos);
        const char* const pIndent = (indentLen > 0) ? SciCall_GetRangePointer(lineStartPos, indentLen) : nullptr;
        for (DocPos i = 0; i < indentLen; ++i) {
            char const ch = pIndent[i];
            switch (ch) {
            case 0x09: // tab
                ++tabCount;
                break;
            case 0x20: // space
                ++subSpcCnt;
                if ((indentWidth > 0) && (subSpcCnt >= indentWidth)) {
                    ++blankCount;
                    subSpcCnt = 0;
                }
                break;
            default:
                break;
            }
        }

        // analyze
        if (tabCount || blankCount) {
            if ((tabWidth > 0) && (lineIndentDepth % tabWidth)) {
                ++(status->indentCount[I_TAB_MOD_X]);
            }
            if ((indentWidth > 0) && (lineIndentDepth % indentWidth)) {
                ++(status->indentCount[I_SPC_MOD_X]);
            }
        }
        if (tabCount && blankCount) {
            ++(status->indentCount[I_MIX_LN]);
        } else if (tabCount) {
            ++(status->indentCount[I_TAB_LN]);
        } else if (blankCount) {
            ++(status->indentCount[I_SPC_LN]);
        }
    }
}


//=============================================================================
//
//  EditLoadFile()::StatDisplLoadFile()
//
static inline WCHAR* StatDisplLoadFile(LPCWSTR path)
{
    static WCHAR wchMsg[128];
    WCHAR        wchFName[64];
    Path_GetDisplayNamePath(wchFName, COUNTOF(wchFName), path, L"...", true);
    FormatLngStringW(wchMsg, COUNTOF(wchMsg), IDS_MUI_LOADFILE, wchFName);
    return wchMsg;
}

//----------------------------------------------------------------------------
//
//  ConvertToSciCPAndSetText() - Convert from source codepage to Scintilla's
//  UTF-8 via intermediate UTF-16, then set as editor text.
//  On success: updates *ppData/*pcbData with new buffer, returns true.
//  On failure: frees its own buffers, leaves *ppData/*pcbData untouched, returns false
//  with the error in GetLastError().
//
static bool ConvertToSciCPAndSetText(
    HWND hwnd,
    UINT uCodePage,
    char** ppData,
    size_t* pcbData,
    bool bClearUndoHistory,
    bool bReloadFile,
    EditFileIOStatus* const status)
{
    // Idempotent on failure: *ppData / *pcbData are left untouched if either Win32
    // conversion call returns 0, so the caller can retry with a different code page
    // (some IANA code pages — e.g. ISO-8859-10/CP 28600 — pass IsValidCodePage but
    // fail MultiByteToWideChar at runtime when the NLS file isn't installed).
    size_t const cbData = *pcbData;
    HeapMemPtr<WCHAR[]> lpDataWide(static_cast<LPWSTR>(AllocMem(cbData * 2 + 16, HEAP_ZERO_MEMORY)));
    if (!lpDataWide) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return false;
    }

    ptrdiff_t const cbDataWide = MultiByteToWideCharEx(uCodePage, 0, *ppData, cbData,
                                     lpDataWide.get(), (SizeOfMem(lpDataWide.get()) / sizeof(WCHAR)));
    if (cbDataWide == 0) {
        return false;
    }

    HeapMemPtr<char[]> newData(static_cast<char*>(AllocMem(cbDataWide * 3 + 16, HEAP_ZERO_MEMORY)));
    if (!newData) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return false;
    }
    ptrdiff_t const newCb = WideCharToMultiByteEx(Encoding_SciCP, 0, lpDataWide.get(), cbDataWide,
                                                  newData.get(), SizeOfMem(newData.get()), nullptr, nullptr);
    if (newCb == 0) {
        return false;
    }
    lpDataWide.reset();

    FreeMem(*ppData);
    *ppData = newData.release();
    *pcbData = static_cast<size_t>(newCb);

    EditSetNewText(hwnd, *ppData, *pcbData, bClearUndoHistory, bReloadFile);
    EditDetectEOLMode(*ppData, *pcbData, status);
    return true;
}

//----------------------------------------------------------------------------
//
//  EditLoadFile()
//
static bool s_bLoadingFile = false;

bool EditIsLoadingFile()
{
    return s_bLoadingFile;
}

bool EditLoadFile(
    HWND hwnd,
    LPCWSTR path,
    EditFileIOStatus* const status,
    FileLoadFlags fLoadFlags,
    bool bClearUndoHistory)
{
    if (!path || !status) {
        assert("EditLoadFile: path and status must be non-null (FileIO checks the path)" && false);
        return false;
    }
    status->iEncoding = Settings.DefaultEncoding;
    status->bUnicodeErr = false;
    status->bMaybeBinary = false;
    status->bUTF8WithNul = false;
    status->bUnknownExt = false;
    status->bEncryptedRaw = false;
    status->hasLoadedFileSnapshot = false;
    status->bOutOfMemory = false;
    status->bTextDiscarded = false;
    Flags.bHugeFileLoadState = false;

    bool       bReadSuccess = false;
    bool const bReloadFile = (fLoadFlags & FLF_Reload);

    SciCall_SetStatus(SC_STATUS_OK);  // a failure status at observe: then stems from this load
    s_bLoadingFile = true;
    BeginWaitCursor(false, L"");  // structural only: opens LimitNotifyEvents() block

    HANDLE const hFile = Path_CreateFilePath(path,
                                    GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr,
                                    OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
                                    nullptr);

    Globals.dwLastError = GetLastError();

    {
    if (!IS_VALID_HANDLE(hFile)) {
        Encoding_Forced(CPI_NONE);
        goto observe;
    }

    // calculate buffer size and limits

    LARGE_INTEGER liFileSize = {};
    bool const hasWriteTime = GetFileTime(hFile, nullptr, nullptr, &status->loadedFileSnapshot.ftLastWriteTime);
    bool const okay = GetFileSizeEx(hFile, &liFileSize);
    ///DWORD const fileSizeMB = (DWORD)liFileSize.HighPart * (DWORD_MAX >> 20) + (liFileSize.LowPart >> 20);

    bool const bCacheWholeDocument = okay && ((liFileSize.HighPart == 0) && (liFileSize.LowPart <= static_cast<DWORD>(2 * (1<<20))));
    SciCall_SetLayoutCache(bCacheWholeDocument ? SC_CACHE_DOCUMENT : SC_CACHE_PAGE); // beware of memory consumption !

    // TODO: Optimization ?
    // SCI_SETCHARACTERCATEGORYOPTIMIZATION(int countCharacters)
    // SCI_GETCHARACTERCATEGORYOPTIMIZATION → int
    // SCI_SETIDLESTYLING(int idleStyling)

    bool const bLargerThan2GB = okay && ((liFileSize.HighPart > 0) || (liFileSize.LowPart >= static_cast<DWORD>(INT32_MAX))); // 'int'
    if (!okay || bLargerThan2GB) {
        if (!okay) {
            Globals.dwLastError = GetLastError();
            CloseHandle(hFile);
            goto observe;
        } else {
#ifdef _WIN64
            // can only handle ASCII/UTF-8 of this size
            Encoding_Forced(CPI_UTF8);
            // @@@ TODO: Scintilla can't handle files larger than 4GB :-( yet (2020-02-25)
            // bool const bFileTooBig = (liFileSize.HighPart > 0); // > DWORD_MAX
            bool const bFileTooBig = bLargerThan2GB; // limitation: WideCharToMultiByte() / MultiByteToWideChar()
#else
            bool const bFileTooBig = true; // _WIN32: file size < 2GB only
#endif
            if (bFileTooBig) {
                // refuse to handle files of that size
                WCHAR sizeStr[64] = { L'\0' };
                StrFormatByteSizeEx(liFileSize.QuadPart, SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, sizeStr, COUNTOF(sizeStr));
                InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_ERR_FILE_TOO_LARGE, sizeStr);
                CloseHandle(hFile);
                Encoding_Forced(CPI_NONE);
                Flags.bHugeFileLoadState = true;
                goto observe;
            }
        }
    }

    auto const fileSize = static_cast<size_t>(liFileSize.QuadPart);

    // Check if a warning message should be displayed for large files
    size_t const fileSizeWarning = static_cast<size_t>(Settings2.FileLoadWarningMB) << 20;
    if ((fileSizeWarning != 0ULL) && (fileSizeWarning <= fileSize)) {
        WCHAR sizeStr[64] = { L'\0' };
        StrFormatByteSizeEx(liFileSize.QuadPart, SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, sizeStr, COUNTOF(sizeStr));
        WCHAR sizeWarnStr[64] = { L'\0' };
        StrFormatByteSizeEx(fileSizeWarning, SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, sizeWarnStr, COUNTOF(sizeWarnStr));
        Flags.bHugeFileLoadState = true;
        if (!IsYesOkay(InfoBoxLng(MB_YESNO, Constants.SuppressKey.MsgFileSizeWarning, IDS_MUI_WARN_LOAD_BIG_FILE, sizeStr, sizeWarnStr))) {
            CloseHandle(hFile);
            Encoding_Forced(CPI_NONE);
            goto observe;
        }
    }

    // activate wait cursor now that file size is known
    if (Flags.bHugeFileLoadState) {
        SciCall_SetCursor(SC_CURSORWAIT);
        SciCall_SetVScrollbar(false);
        SciCall_SetHScrollbar(false);
        StatusSetText(Globals.hwndStatus, STATUS_HELP, StatDisplLoadFile(path));
    }

    // check for unknown file/extension
    status->bUnknownExt = false;
    if (!Style_HasLexerForExt(path)) {
        if (!IsYesOkay(InfoBoxLng(MB_YESNO, Constants.SuppressKey.MsgFileUnknownExt, IDS_MUI_WARN_UNKNOWN_EXT, Path_FindFileNamePath(path)))) {
            CloseHandle(hFile);
            Encoding_Forced(CPI_NONE);
            status->bUnknownExt = true;
            goto observe;
        }
    }

    // new document text buffer
    char* lpData = static_cast<char*>(AllocMem(fileSize + 2ULL, HEAP_ZERO_MEMORY));
    if (!lpData) {
        Globals.dwLastError = GetLastError();
        CloseHandle(hFile);
        Encoding_Forced(CPI_NONE);
        status->bOutOfMemory = true;
        goto observe;
    }

    size_t cbData = 0LL;
    int const readFlag = ReadAndDecryptFile(hwnd, hFile, fileSize, reinterpret_cast<void **>(&lpData), &cbData);
    Globals.dwLastError = GetLastError();

    CloseHandle(hFile);
    status->loadedFileSnapshot.nFileSizeHigh = static_cast<DWORD>(liFileSize.HighPart);
    status->loadedFileSnapshot.nFileSizeLow = liFileSize.LowPart;
    status->hasLoadedFileSnapshot = hasWriteTime;

    bReadSuccess = ((readFlag & DECRYPT_FATAL_ERROR) || (readFlag & DECRYPT_FREAD_FAILED)) ? false : true;

    if ((readFlag & DECRYPT_CANCELED_NO_PASS) || (readFlag & DECRYPT_WRONG_PASS)) {
        bReadSuccess = IsYesOkay(InfoBoxLng(MB_OKCANCEL, Constants.SuppressKey.MsgNoOrWrongPassphrase, IDS_MUI_NOPASS));
        if (!bReadSuccess) {
            Encoding_Forced(CPI_NONE);
            FreeMem(lpData);
            goto observe;
        } else {
            status->bEncryptedRaw =  true;
        }
    }
    if (!bReadSuccess) {
        Encoding_Forced(CPI_NONE);
        FreeMem(lpData);
        goto observe;
    }
    
    if (cbData == 0) {
        FileVars_GetFromData(nullptr, 0, &Globals.fvCurFile); // init-reset
        status->iEOLMode = Settings.DefaultEOLMode;
        EditSetNewText(hwnd, "", 0, false, false);
        SciCall_SetEOLMode(Settings.DefaultEOLMode);
        Encoding_Forced(CPI_NONE);
        FreeMem(lpData);
        goto observe;
    }

    // force very large file to be ASCII/UTF-8 (!) - Scintilla can't handle it otherwise
    if (bLargerThan2GB) {
        bool const bIsUTF8Sig = IsUTF8Signature(lpData);
        Encoding_Forced(bIsUTF8Sig ? CPI_UTF8SIGN : CPI_UTF8);

        FileVars_GetFromData(nullptr, 0, &Globals.fvCurFile); // init-reset
        status->iEncoding = Encoding_Forced(CPI_GET);
        status->iEOLMode = Settings.DefaultEOLMode;

        if (bIsUTF8Sig) {
            EditSetNewText(hwnd, UTF8StringStart(lpData), cbData - 3, bClearUndoHistory, bReloadFile);
        } else {
            EditSetNewText(hwnd, lpData, cbData, bClearUndoHistory, bReloadFile);
        }
        SciCall_SetEOLMode(Settings.DefaultEOLMode);

        FreeMem(lpData);
        goto observe;
    }

    // --------------------------------------------------------------------------

    ENC_DET_T const encDetection = Encoding_DetectEncoding(path, lpData, cbData,
        Settings.UseDefaultForFileEncoding ? Settings.DefaultEncoding : CPI_ANSI_DEFAULT,
        (fLoadFlags & FLF_SkipUnicodeDetect), (fLoadFlags & FLF_SkipANSICPDetection), (fLoadFlags & FLF_ForceEncDetection));

    bool const bEncEnforced = !Encoding_IsNONE(encDetection.forcedEncoding);

    // --------------------------------------------------------------------------

    if (encDetection.bIsUTF32) {
        // UTF-32 is converted to UTF-8 (saving will write UTF-8)
        bool const bBE = encDetection.bIsReverse;
        const unsigned char* const pSrc = reinterpret_cast<const unsigned char*>(lpData) + (encDetection.bHasBOM ? 4 : 0);
        size_t const cntUnits = (cbData - (encDetection.bHasBOM ? 4 : 0)) / 4;

        HeapMemPtr<WCHAR[]> lpwStr(static_cast<LPWSTR>(AllocMem((cntUnits * 2 + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY)));
        if (!lpwStr) {
            Globals.dwLastError = ERROR_NOT_ENOUGH_MEMORY;
            status->bOutOfMemory = true;
            FreeMem(lpData);
            bReadSuccess = false;
            goto observe;
        }
        status->bUnicodeErr = ((cbData - (encDetection.bHasBOM ? 4 : 0)) & 3) != 0;
        size_t cchWide = 0;
        for (size_t i = 0; i < cntUnits; ++i) {
            const unsigned char* const u = pSrc + (i * 4);
            uint32_t cp = bBE ? ((static_cast<uint32_t>(u[0]) << 24) | (static_cast<uint32_t>(u[1]) << 16) | (static_cast<uint32_t>(u[2]) << 8) | u[3])
                              : ((static_cast<uint32_t>(u[3]) << 24) | (static_cast<uint32_t>(u[2]) << 16) | (static_cast<uint32_t>(u[1]) << 8) | u[0]);
            if ((cp > 0x10FFFF) || ((cp >= 0xD800) && (cp <= 0xDFFF))) {
                cp = 0xFFFD;
                status->bUnicodeErr = true;
            }
            if (cp >= 0x10000) {
                cp -= 0x10000;
                lpwStr[cchWide++] = static_cast<WCHAR>(0xD800 + (cp >> 10));
                lpwStr[cchWide++] = static_cast<WCHAR>(0xDC00 + (cp & 0x3FF));
            } else {
                lpwStr[cchWide++] = static_cast<WCHAR>(cp);
            }
            status->bUTF8WithNul = status->bUTF8WithNul || (cp == 0);
        }

        HeapMemPtr<char[]> lpDataUTF8(static_cast<char*>(AllocMem((cchWide * 3) + 2, HEAP_ZERO_MEMORY)));
        if (!lpDataUTF8) {
            Globals.dwLastError = ERROR_NOT_ENOUGH_MEMORY;
            status->bOutOfMemory = true;
            FreeMem(lpData);
            bReadSuccess = false;
            goto observe;
        }
        ptrdiff_t const convCnt = WideCharToMultiByteEx(Encoding_SciCP, 0, lpwStr.get(), static_cast<ptrdiff_t>(cchWide), lpDataUTF8.get(), SizeOfMem(lpDataUTF8.get()), nullptr, nullptr);
        lpwStr.reset();
        if (cchWide && !convCnt) {
            Globals.dwLastError = ERROR_NO_UNICODE_TRANSLATION;
            FreeMem(lpData);
            bReadSuccess = false;
            goto observe;
        }

        status->iEncoding = encDetection.bHasBOM ? CPI_UTF8SIGN : CPI_UTF8;
        status->bMaybeBinary = status->bMaybeBinary || status->bUTF8WithNul;
        FileVars_GetFromData(lpDataUTF8.get(), convCnt, &Globals.fvCurFile);
        EditSetNewText(hwnd, lpDataUTF8.get(), convCnt, bClearUndoHistory, bReloadFile);
        EditDetectEOLMode(lpDataUTF8.get(), convCnt, status);
        lpDataUTF8.reset();
        FreeMem(lpData);
        if (Flags.bDevDebugMode) {
            SetAdditionalTitleInfo(Encoding_GetTitleInfo());
        }
        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgUTF32Unsupported, IDS_MUI_WARN_UTF32_CONVERTED);
        goto observe;
    }

    // --------------------------------------------------------------------------

    if (Flags.bDevDebugMode) {
#if TRUE
        SetAdditionalTitleInfo(Encoding_GetTitleInfo());
#else
        DocPos const iPos = SciCall_PositionFromLine(SciCall_GetFirstVisibleLine());
        int const iXOff = SciCall_GetXOffset();
        SciCall_SetXOffset(0);
        SciCall_CallTipShow(iPos, Encoding_GetTitleInfoA());
        SciCall_SetXOffset(iXOff);
#endif
        WCHAR wchBuf[128] = { L'\0' };
        if (bEncEnforced) {
            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L" - ForcedEncoding='%s'", g_Encodings[encDetection.forcedEncoding].wchLabel);
            AppendAdditionalTitleInfo(wchBuf);
        }
        if (!Encoding_IsNONE(encDetection.fileVarEncoding) && FileVars_IsValidEncoding(&Globals.fvCurFile)) {
            StringCchPrintf(wchBuf, COUNTOF(wchBuf), L" - FilEncTag='%s'",
                            g_Encodings[FileVars_GetEncoding(&Globals.fvCurFile)].wchLabel);
            AppendAdditionalTitleInfo(wchBuf);
        }
        StringCchPrintf(wchBuf, ARRAYSIZE(wchBuf), L" - OS-CP='%s'", g_Encodings[CPI_ANSI_DEFAULT].wchLabel);
        AppendAdditionalTitleInfo(wchBuf);
    }

    // --------------------------------------------------------------------------
    // ===  UNICODE  ( UTF-16LE / UTF-16BE or UTF-8 ) ===
    // --------------------------------------------------------------------------

    if (Encoding_IsUNICODE(encDetection.Encoding))
    {
        // ===  UTF-8 ? ===
        bool const bForcedUTF8 = Encoding_MaybeUTF8(encDetection.forcedEncoding); // ~ don't || encDetection.bIsUTF8Sig here !
        bool const bAnalysisUTF8 = Encoding_MaybeUTF8(encDetection.Encoding);

        // The detected family decides the decoder. A failed validity check or skipped
        // unicode detection must never turn UTF-8 data into (garbage) UTF-16: such data
        // falls back to the ANSI codepage conversion below.
        bool const bIsUTF8Family = bForcedUTF8 || (!bEncEnforced && (encDetection.bIsUTF8Sig || bAnalysisUTF8));

        // stray NUL bytes are valid U+0000 characters
        bool const bValidUTF8 = encDetection.bValidUTF8 || encDetection.bUTF8WithNulls;
        bool const bSkipUTF8 = !bForcedUTF8 && !encDetection.bIsUTF8Sig && (fLoadFlags & FLF_SkipUnicodeDetect);

        if (bIsUTF8Family) {

            if (encDetection.bIsUTF8Sig) {
                EditSetNewText(hwnd, UTF8StringStart(lpData), cbData - 3, bClearUndoHistory, bReloadFile);
                status->iEncoding = CPI_UTF8SIGN;
                EditDetectEOLMode(UTF8StringStart(lpData), cbData - 3, status);
                status->bUTF8WithNul = encDetection.bUTF8WithNulls;
            }
            else if (bValidUTF8 && !bSkipUTF8) {
                EditSetNewText(hwnd, lpData, cbData, bClearUndoHistory, bReloadFile);
                status->iEncoding = CPI_UTF8;
                EditDetectEOLMode(lpData, cbData, status);
                status->bUTF8WithNul = encDetection.bUTF8WithNulls;
            }
            else {
                // UTF-8 was detected but the byte sequence does not pass strict UTF-8
                // validation (or unicode detection is to be skipped) — pushing it to
                // Scintilla as UTF-8 would silently corrupt the document.
                // Fall back to ANSI codepage conversion.
                status->iEncoding = CPI_ANSI_DEFAULT;
                UINT const uCodePage = Encoding_GetCodePage(CPI_ANSI_DEFAULT);
                if (!ConvertToSciCPAndSetText(hwnd, uCodePage, &lpData, &cbData,
                                              bClearUndoHistory, bReloadFile, status)) {
                    Globals.dwLastError = GetLastError();
                    FreeMem(lpData);
                    bReadSuccess = false;
                    goto observe;
                }
            }
            // stray NUL bytes in text: no reliable inconsistent EOL / indentation checks
            status->bMaybeBinary = status->bMaybeBinary || status->bUTF8WithNul;
        }
        else { // ===  UNICODE NON UTF-8 ===

            status->iEncoding = encDetection.bHasBOM ? (encDetection.bIsReverse ? CPI_UNICODEBEBOM : CPI_UNICODEBOM) : (encDetection.bIsReverse ? CPI_UNICODEBE : CPI_UNICODE);

            if (encDetection.bIsReverse) {
                SwabEx(lpData, lpData, cbData);
            }

            char* const lpDataUTF8 = static_cast<char*>(AllocMem((cbData * 3) + 2, HEAP_ZERO_MEMORY));
            if (!lpDataUTF8) {
                Globals.dwLastError = ERROR_NOT_ENOUGH_MEMORY;
                status->bOutOfMemory = true;
                FreeMem(lpData);
                bReadSuccess = false;
                goto observe;
            }

            ptrdiff_t const wcharCount = cbData / sizeof(WCHAR);
            ptrdiff_t const cchWideChar = encDetection.bHasBOM ? (wcharCount - 1) : wcharCount;
            LPCWSTR const   lpwStr = encDetection.bHasBOM ? reinterpret_cast<LPWSTR>(lpData) + 1 : reinterpret_cast<LPWSTR>(lpData);

            ptrdiff_t convCnt = WideCharToMultiByteEx(Encoding_SciCP, 0, lpwStr, cchWideChar, lpDataUTF8, SizeOfMem(lpDataUTF8), nullptr, nullptr);

            if (convCnt == 0) {
                convCnt = WideCharToMultiByteEx(CP_ACP, 0, lpwStr, cchWideChar, lpDataUTF8, SizeOfMem(lpDataUTF8), nullptr, nullptr);
                status->bUnicodeErr = true;
            }
            if ((cchWideChar > 0) && (convCnt == 0)) {
                Globals.dwLastError = GetLastError();
                FreeMem(lpDataUTF8);
                FreeMem(lpData);
                bReadSuccess = false;
                goto observe;
            }

            FileVars_GetFromData(lpDataUTF8, convCnt, &Globals.fvCurFile);
            EditSetNewText(hwnd, lpDataUTF8, convCnt, bClearUndoHistory, bReloadFile);
            EditDetectEOLMode(lpDataUTF8, convCnt, status);
            FreeMem(lpDataUTF8);
        }

    } else { // ===  ALL OTHERS  ===

        // Encoding detection failed — treat as binary via ANSI codepage
        if (Encoding_IsNONE(encDetection.Encoding)) {
            status->iEncoding = CPI_ANSI_DEFAULT;
            status->bMaybeBinary = true;
            UINT const uCodePage = Encoding_GetCodePage(CPI_ANSI_DEFAULT);
            if (!ConvertToSciCPAndSetText(hwnd, uCodePage, &lpData, &cbData,
                                           bClearUndoHistory, bReloadFile, status)) {
                Globals.dwLastError = GetLastError();
                bReadSuccess = false;
            }
            status->iEOLMode = Settings.DefaultEOLMode;
            FreeMem(lpData);
            goto observe;
        }

        status->iEncoding = encDetection.Encoding;

        // UCHARDET was called but returned no result — file is likely binary
        if (Encoding_IsEXTERNAL_8BIT(status->iEncoding) && encDetection.bIsAnalyzed && Encoding_IsNONE(encDetection.analyzedEncoding)) {
            status->bMaybeBinary = true;
        }

        UINT const uCodePage = Encoding_GetCodePage(encDetection.Encoding);

        if (Encoding_IsEXTERNAL_8BIT(status->iEncoding) || encDetection.bHasNullBytes) {
            // EXTERNAL_8BIT needs codepage conversion; null-byte data must also be
            // converted to avoid raw nulls in Scintilla (e.g. UTF-8 ANSI codepage
            // systems where CPI_ANSI_DEFAULT lacks NCP_EXTERNAL_8BIT).
            if (!ConvertToSciCPAndSetText(hwnd, uCodePage, &lpData, &cbData,
                                          bClearUndoHistory, bReloadFile, status)) {
                // Some IANA-listed code pages (e.g. ISO-8859-10 / CP 28600) appear in
                // g_Encodings and pass IsValidCodePage but lack the NLS file on most
                // Windows installs, so MultiByteToWideChar returns 0 at runtime. Retry
                // with the system ANSI default before giving up — preserves the file
                // load instead of showing a misleading "Error loading" dialog.
                UINT const fallbackCP = Encoding_GetCodePage(CPI_ANSI_DEFAULT);
                if ((fallbackCP != uCodePage) &&
                    ConvertToSciCPAndSetText(hwnd, fallbackCP, &lpData, &cbData,
                                             bClearUndoHistory, bReloadFile, status)) {
                    status->iEncoding = CPI_ANSI_DEFAULT;
                } else {
                    FreeMem(lpData);
                    bReadSuccess = false;
                    goto observe;
                }
            }
        } else {
            EditSetNewText(hwnd, lpData, cbData, bClearUndoHistory, bReloadFile);
            EditDetectEOLMode(lpData, cbData, status);
        }
    }

    SciCall_SetCharacterCategoryOptimization(Encoding_IsCJK(encDetection.analyzedEncoding) ? 0x10000 : 0x1000);

    FreeMem(lpData);
    }

observe:

    // Scintilla catches out-of-memory and reports it only in the status;
    // a partial document must not be saved over a file.
    if (bReadSuccess && Sci_IsStatusFailure()) {
        status->bOutOfMemory = (SciCall_GetStatus() == SC_STATUS_BADALLOC);
        status->bTextDiscarded = true;
        EditSetNewText(hwnd, "", 0, true, false);
        bReadSuccess = false;
    }
    s_bLoadingFile = false;

    Encoding_Forced(CPI_NONE);
    EndWaitCursor();
    return bReadSuccess;
}


//=============================================================================
//
//  EditSaveFile()
//
static bool _PrepareAtomicSaveTemporaryFile(LPCWSTR file, LPWSTR tempFile)
{
    std::wstring const directory(Path_DirectoryViewText(file));
    return !directory.empty() && GetTempFileNameW(directory.c_str(), L"NP3", 0, tempFile);
}

bool EditSaveFile(
    HWND hwnd,
    LPCWSTR path,
    EditFileIOStatus * const status,
    FileSaveFlags fSaveFlags,
    bool bPreserveTimeStamp)
{
    if (!path || !status) {
        assert("EditSaveFile: path and status must be non-null (FileIO checks the path)" && false);
        return false;
    }
    bool bWriteSuccess = false;
    status->bCancelDataLoss = false;

    WCHAR wchFName[64];
    Path_GetDisplayNamePath(wchFName, COUNTOF(wchFName), path, L"...", true);
    WCHAR wchMsg[128];
    FormatLngStringW(wchMsg, COUNTOF(wchMsg), IDS_MUI_SAVEFILE, wchFName);

    BeginWaitCursor(true, wchMsg);

    // --- pre-process Scintilla buffer before opening the file ---
    // (these are CPU-bound operations that don't need the file handle;
    //  doing them here minimizes the time the file is held open)
    // an auto-save leaves the document as it is
    if (!(fSaveFlags & FSF_AutoSave)) {

        // ensure consistent line endings
        if (Settings.FixLineEndings) {
            EditEnsureConsistentLineEndings(hwnd);
        }

        // strip trailing blanks
        if (Settings.FixTrailingBlanks && EditHasTrailingBlanks()) {
            EditStripLastCharacter(hwnd, true, true);
        }
    }

    // --- Atomic save setup ---
    // When enabled, write to a temp file first, then atomically replace the target.
    // This minimizes the time the target file is locked and prevents data loss on crash.
    // Skip atomic save at Windows shutdown or suspend (speed is critical there).
    bool const bAtomicSave = Settings2.AtomicFileSave && !(fSaveFlags & FSF_ShutDown);

    FILETIME modTime = {0};
    bool bHaveModTime = false;
    WCHAR wchTempFile[MAX_PATH_EXPLICIT + 1] = { L'\0' };
    bool bUseTempFile = false;

    if (bAtomicSave) {
        // Briefly open original file read-only to capture modification time
        HANDLE hOrig = Path_CreateFilePath(path,
                                    GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
        if (IS_VALID_HANDLE(hOrig)) {
            bHaveModTime = GetFileTime(hOrig, nullptr, nullptr, &modTime);
            CloseHandle(hOrig);
        }
        // If file doesn't exist yet (new file), that's OK — no modTime to capture

        // Create temp file in same directory as target (ensures same-volume rename)
        bUseTempFile = _PrepareAtomicSaveTemporaryFile(path, wchTempFile);
    }

    ///~ FlushFileBuffers() in WriteFileXL() provides the durability guarantee
    ///~ as a single sync point after all writes complete.
    ///~ (!) FILE_FLAG_NO_BUFFERING needs sector-size aligned buffer layout
    DWORD const dwWriteAttributes = FILE_ATTRIBUTE_NORMAL;
    HANDLE hFile = INVALID_HANDLE_VALUE;

    // SCI_GETCHARACTERPOINTER can allocate; fail before a direct write truncates the file.
    const char* const pchDoc = SciCall_GetCharacterPointer();
    if (!pchDoc) {
        Globals.dwLastError = ERROR_NOT_ENOUGH_MEMORY;
        if (bUseTempFile) {
            DeleteFileW(wchTempFile);
        }
        goto observe;
    }

    if (bUseTempFile) {
        // Open the temp file created by GetTempFileNameW
        hFile = CreateFileW(wchTempFile,
                            GENERIC_READ | GENERIC_WRITE,
                            0, // exclusive access to temp file
                            nullptr, TRUNCATE_EXISTING,
                            dwWriteAttributes, nullptr);
        Globals.dwLastError = GetLastError();
        if (!IS_VALID_HANDLE(hFile)) {
            // Temp file open failed — fall back to direct write
            DeleteFileW(wchTempFile);
            bUseTempFile = false;
        }
    }

    if (!bUseTempFile) {
        // Direct write to target file (original behavior / fallback)
        hFile = Path_CreateFilePath(path,
                            GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE,
                            nullptr, OPEN_ALWAYS,
                            dwWriteAttributes, nullptr);
        Globals.dwLastError = GetLastError();

        // failure could be due to missing attributes (2k/XP)
        if (!IS_VALID_HANDLE(hFile)) {
            DWORD dwSpecialAttributes = Path_GetFileAttributesPath(path);
            if (dwSpecialAttributes != INVALID_FILE_ATTRIBUTES) {
                dwSpecialAttributes &= (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
                hFile = Path_CreateFilePath(path,
                                    GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_ALWAYS,
                                    dwWriteAttributes | dwSpecialAttributes, nullptr);
                Globals.dwLastError = GetLastError();
            }
        }
    }

    {
    if (!IS_VALID_HANDLE(hFile)) {
        goto observe;
    }

    if (!bHaveModTime) {
        // Capture modTime from the file handle (direct-write path or new file)
        if (!GetFileTime(hFile, nullptr, nullptr, &modTime)) {
            CloseHandle(hFile);
            hFile = INVALID_HANDLE_VALUE;
            if (bUseTempFile) {
                DeleteFileW(wchTempFile);
                bUseTempFile = false;
            }
            goto observe;
        }
        bHaveModTime = true;
    }

    // get text length in bytes
    DocPos const cbData = SciCall_GetTextLength();
    size_t bytesWritten = 0ULL;

    // files larger than 2GB will be forced stored as ASCII/UTF-8
    if (cbData >= static_cast<DocPos>(INT32_MAX)) {
        Encoding_Current(CPI_UTF8);
        Encoding_Forced(CPI_UTF8);
        status->iEncoding = Encoding_Forced(CPI_GET);
    }

    // A failed write truncates the file only once the data to write is ready.
    if (cbData >= DWORD_MAX) {
        Globals.dwLastError = ERROR_FILE_TOO_LARGE;
    } else if (cbData <= 0) {
        bWriteSuccess = SetEndOfFile(hFile);
        Globals.dwLastError = GetLastError();
    } else {

        if (Encoding_MaybeUTF8(status->iEncoding)) {
            const char* bom = nullptr;
            DocPos bomoffset = 0;
            if (Encoding_IsUTF8_SIGN(status->iEncoding)) {
                bom = "\xEF\xBB\xBF";
                bomoffset = 3; // in char
            }

            if (IsEncryptionRequired() && (cbData < (static_cast<DocPos>(INT32_MAX) - 1 - bomoffset))) {
                char* const lpData = static_cast<char*>(AllocMem(cbData + 1 + bomoffset, HEAP_ZERO_MEMORY)); //fix: +bom
                if (lpData) {
                    if (bom) {
                        CopyMemory(lpData, bom, bomoffset);
                    }
                    SciCall_GetText(cbData, &lpData[bomoffset]);
                    SetEndOfFile(hFile);
                    bWriteSuccess = EncryptAndWriteFile(hwnd, hFile, reinterpret_cast<BYTE *>(lpData), static_cast<size_t>(cbData + bomoffset), &bytesWritten);
                    Globals.dwLastError = GetLastError();
                    FreeMem(lpData);
                } else {
                    Globals.dwLastError = GetLastError();
                }
            } else { // raw data handling of UTF-8 or >2GB file size
                DWORD dwBytesWritten = 0;
                SetEndOfFile(hFile);
                bool const bomWritten = !bom ||
                    (WriteFile(hFile, bom, static_cast<DWORD>(bomoffset), &dwBytesWritten, nullptr) && (dwBytesWritten == static_cast<DWORD>(bomoffset)));
                bWriteSuccess = bomWritten && WriteFileXL(hFile, pchDoc, cbData, &bytesWritten);
                Globals.dwLastError = GetLastError();
            }
        }

        else if (Encoding_IsUNICODE(status->iEncoding)) { // UTF-16LE/BE_(BOM)
            const char* bom = nullptr;
            DocPos bomoffset = 0;
            if (Encoding_IsUNICODE_BOM(status->iEncoding)) {
                bom = "\xFF\xFE";
                bomoffset = 1; // in wide-char
            }

            auto const lpDataWide = static_cast<LPWSTR>(AllocMem((cbData+1+bomoffset) * 2, HEAP_ZERO_MEMORY));
            if (lpDataWide) {
                if (bom) {
                    CopyMemory(reinterpret_cast<char*>(lpDataWide), bom, bomoffset * 2);
                }
                ptrdiff_t const cchConverted = MultiByteToWideCharEx(Encoding_SciCP, 0, pchDoc, cbData,
                                                     &lpDataWide[bomoffset], ((SizeOfMem(lpDataWide) / sizeof(WCHAR)) - bomoffset));
                if (cchConverted > 0) {
                    ptrdiff_t const cbDataWide = bomoffset + cchConverted;
                    if (Encoding_IsUNICODE_REVERSE(status->iEncoding)) {
                        SwabEx(reinterpret_cast<char*>(lpDataWide), reinterpret_cast<char*>(lpDataWide), cbDataWide * sizeof(WCHAR));
                    }
                    SetEndOfFile(hFile);
                    bWriteSuccess = EncryptAndWriteFile(hwnd, hFile, reinterpret_cast<BYTE *>(lpDataWide), cbDataWide * sizeof(WCHAR), &bytesWritten);
                }
                Globals.dwLastError = GetLastError();
                FreeMem(lpDataWide);
            } else {
                Globals.dwLastError = GetLastError();
            }
        }

        else if (Encoding_IsEXTERNAL_8BIT(status->iEncoding)) {
            BOOL bCancelDataLoss = FALSE;
            UINT const uCodePage = Encoding_GetCodePage(status->iEncoding);
            bool const isUTF_7_or_8 = ((uCodePage == CPI_UTF7) || (uCodePage == CPI_UTF8));

            HeapMemPtr<WCHAR[]> lpDataWide(static_cast<LPWSTR>(AllocMem((cbData+1) * 2, HEAP_ZERO_MEMORY)));
            if (lpDataWide) {
                auto const cbDataWide = static_cast<size_t>(MultiByteToWideCharEx(Encoding_SciCP, 0, pchDoc, cbData,
                                          lpDataWide.get(), (SizeOfMem(lpDataWide.get()) / sizeof(WCHAR))));

                // dry conversion run
                DWORD const dwFlags = Encoding_GetWCMBFlagsByCodePage(uCodePage);
                auto const cbSizeNeeded = static_cast<size_t>(WideCharToMultiByteEx(uCodePage, dwFlags, lpDataWide.get(), cbDataWide, nullptr, 0, nullptr, nullptr));
                size_t const cbDataNew = std::max<size_t>(cbSizeNeeded, cbDataWide);

                HeapMemPtr<char[]> const lpData(static_cast<char*>(AllocMem(cbDataNew + 1, HEAP_ZERO_MEMORY)));
                if (lpData) {
                    size_t cbDataConverted = 0ULL;

                    if (Encoding_IsMBCS(status->iEncoding)) {
                        cbDataConverted = static_cast<size_t>(WideCharToMultiByteEx(uCodePage, dwFlags, lpDataWide.get(), cbDataWide,
                                          lpData.get(), SizeOfMem(lpData.get()), nullptr, nullptr));
                    } else {
                        cbDataConverted = static_cast<size_t>(WideCharToMultiByteEx(uCodePage, dwFlags, lpDataWide.get(), cbDataWide,
                                          lpData.get(), SizeOfMem(lpData.get()), nullptr, isUTF_7_or_8 ? nullptr : &bCancelDataLoss));
                    }

                    lpDataWide.reset();

                    if (cbDataConverted == 0) {
                        Globals.dwLastError = GetLastError();
                    } else if (!bCancelDataLoss || IsYesOkay(InfoBoxLng(MB_OKCANCEL, Constants.SuppressKey.MsgConv3, IDS_MUI_ERR_UNICODE2))) {
                        SetEndOfFile(hFile);
                        bWriteSuccess = EncryptAndWriteFile(hwnd, hFile, reinterpret_cast<BYTE *>(lpData.get()), cbDataConverted, &bytesWritten);
                        Globals.dwLastError = GetLastError();
                    } else {
                        bWriteSuccess = false;
                        status->bCancelDataLoss = true;
                    }
                } else {
                    Globals.dwLastError = GetLastError();
                }
            } else {
                Globals.dwLastError = GetLastError();
            }
        }

        else {
            if (IsEncryptionRequired()) {
                char* const lpData = static_cast<char*>(AllocMem((cbData + 1), HEAP_ZERO_MEMORY));
                if (lpData) {
                    SciCall_GetText(cbData, lpData);
                    SetEndOfFile(hFile);
                    bWriteSuccess = EncryptAndWriteFile(hwnd, hFile, reinterpret_cast<BYTE *>(lpData), static_cast<DWORD>(cbData), &bytesWritten);
                    Globals.dwLastError = GetLastError();
                    FreeMem(lpData);
                } else {
                    Globals.dwLastError = GetLastError();
                }
            } else {
                SetEndOfFile(hFile);
                bWriteSuccess = WriteFileXL(hFile, pchDoc, cbData, &bytesWritten);
            }
        }
    }

    if (bPreserveTimeStamp && bHaveModTime) {
        SetFileTime(hFile, nullptr, nullptr, &modTime);
    }

    CloseHandle(hFile);
    hFile = INVALID_HANDLE_VALUE;

    // --- Atomic replace: swap temp file into target path ---
    if (bUseTempFile) {
        if (bWriteSuccess) {
            bool bReplaced = false;

            // Try ReplaceFileW first — preserves ACLs, alternate data streams, creation time
            // A failed query tries ReplaceFile too: only a missing target needs the move.
            WIN32_FILE_ATTRIBUTE_DATA original;
            if (Path_QueryAttributesPath(path, &original) != ERROR_SUCCESS ||
                original.dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
                bReplaced = Path_ReplaceFilePath(path, wchTempFile);
            }

            if (!bReplaced) {
                // Fallback: MoveFileExW (works for new files or when ReplaceFileW is unsupported)
                bReplaced = Path_MoveFileExPath(wchTempFile, path,
                                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
            }

            if (!bReplaced) {
                Globals.dwLastError = GetLastError();
                DeleteFileW(wchTempFile);
                bWriteSuccess = false;
            }
        } else {
            // Write to temp failed — clean up temp file
            DeleteFileW(wchTempFile);
        }
    }

    if (bWriteSuccess && (!(fSaveFlags & (FSF_SaveCopy | FSF_AutoSave)) || (fSaveFlags & FSF_EndSession))) {
        SetSaveDone();
    }
    }

observe:

    EndWaitCursor();

    return bWriteSuccess;
}


//=============================================================================
//
//  EditInvertCase()
//
void EditInvertCase(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    UndoTransActionBegin();

    bool const bIsRectSel = SciCall_IsSelectionRectangle();
    DocPos selAnchorMainPos = 0, selCaretMainPos = 0;
    DocPos vSpcAnchorMainPos = 0, vSpcCaretMainPos = 0;
    if (bIsRectSel) {
        selAnchorMainPos  = SciCall_GetRectangularSelectionAnchor();
        selCaretMainPos   = SciCall_GetRectangularSelectionCaret();
        vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
        vSpcCaretMainPos  = SciCall_GetRectangularSelectionCaretVirtualSpace();
    }

    DocPosU const selCount = SciCall_GetSelections();
    for (DocPosU s = 0; s < selCount; ++s) {
        DocPos const selStart = SciCall_GetSelectionNStart(s);
        DocPos const selEnd = SciCall_GetSelectionNEnd(s);
        DocPos const selByteLen = selEnd - selStart;
        if (selByteLen <= 0) {
            continue;
        }

        char* pszText = static_cast<char*>(AllocMem(selByteLen + 1, HEAP_ZERO_MEMORY));
        auto pszTextW = static_cast<LPWSTR>(AllocMem((selByteLen + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
        if (pszText && pszTextW) {
            StringCchCopyNA(pszText, selByteLen + 1, SciCall_GetRangePointer(selStart, selByteLen), selByteLen);
            int const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(selByteLen), pszTextW, static_cast<int>(selByteLen + 1));

            bool bChanged = false;
            for (int i = 0; i < cchTextW; i++) {
                if (IsCharUpperW(pszTextW[i])) {
                    pszTextW[i] = LOWORD(CharLowerW(reinterpret_cast<LPWSTR>(static_cast<LONG_PTR>(MAKELONG(pszTextW[i], 0)))));
                    bChanged = true;
                } else if (IsCharLowerW(pszTextW[i])) {
                    pszTextW[i] = LOWORD(CharUpperW(reinterpret_cast<LPWSTR>(static_cast<LONG_PTR>(MAKELONG(pszTextW[i], 0)))));
                    bChanged = true;
                }
            }

            if (bChanged) {
                int const cbNew = WideCharToMultiByte(Encoding_SciCP, 0, pszTextW, cchTextW, pszText, static_cast<int>(selByteLen + 1), nullptr, nullptr);
                SciCall_SetTargetRange(selStart, selEnd);
                Sci_ReplaceTargetTestChgHist(cbNew, pszText);
            }
        }
        FreeMem(pszText);
        FreeMem(pszTextW);
    }

    if (bIsRectSel) {
        SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
        if (vSpcAnchorMainPos > 0) {
            SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
        }
        SciCall_SetRectangularSelectionCaret(selCaretMainPos);
        if (vSpcCaretMainPos > 0) {
            SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
        }
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  EditTitleCase()
//
void EditTitleCase(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    UndoTransActionBegin();

    bool const bIsRectSel = SciCall_IsSelectionRectangle();
    DocPos selAnchorMainPos = 0, selCaretMainPos = 0;
    DocPos vSpcAnchorMainPos = 0, vSpcCaretMainPos = 0;
    if (bIsRectSel) {
        selAnchorMainPos  = SciCall_GetRectangularSelectionAnchor();
        selCaretMainPos   = SciCall_GetRectangularSelectionCaret();
        vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
        vSpcCaretMainPos  = SciCall_GetRectangularSelectionCaretVirtualSpace();
    }

    DocPosU const selCount = SciCall_GetSelections();
    for (DocPosU s = 0; s < selCount; ++s) {
        DocPos const selStart = SciCall_GetSelectionNStart(s);
        DocPos const selEnd = SciCall_GetSelectionNEnd(s);
        DocPos const selByteLen = selEnd - selStart;
        if (selByteLen <= 0) {
            continue;
        }

        char* pszText = static_cast<char*>(AllocMem(selByteLen + 1, HEAP_ZERO_MEMORY));
        auto pszTextW = static_cast<LPWSTR>(AllocMem((selByteLen + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
        if (pszText && pszTextW) {
            StringCchCopyNA(pszText, selByteLen + 1, SciCall_GetRangePointer(selStart, selByteLen), selByteLen);
            int const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(selByteLen), pszTextW, static_cast<int>(selByteLen + 1));

            bool bChanged = false;
            auto pszMappedW = static_cast<LPWSTR>(AllocMem((selByteLen + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
            if (pszMappedW) {
                // first make lower case, before applying TitleCase
                if (LCMapString(LOCALE_SYSTEM_DEFAULT, (LCMAP_LINGUISTIC_CASING | LCMAP_LOWERCASE), pszTextW, cchTextW, pszMappedW, static_cast<int>(selByteLen + 1))) {
                    if (LCMapString(LOCALE_SYSTEM_DEFAULT, LCMAP_TITLECASE, pszMappedW, cchTextW, pszTextW, static_cast<int>(selByteLen + 1))) {
                        bChanged = true;
                    }
                }
                FreeMem(pszMappedW);
            }

            if (bChanged) {
                int const cbNew = WideCharToMultiByte(Encoding_SciCP, 0, pszTextW, cchTextW, pszText, static_cast<int>(selByteLen + 1), nullptr, nullptr);
                SciCall_SetTargetRange(selStart, selEnd);
                Sci_ReplaceTargetTestChgHist(cbNew, pszText);
            }
        }
        FreeMem(pszText);
        FreeMem(pszTextW);
    }

    if (bIsRectSel) {
        SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
        if (vSpcAnchorMainPos > 0) {
            SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
        }
        SciCall_SetRectangularSelectionCaret(selCaretMainPos);
        if (vSpcCaretMainPos > 0) {
            SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
        }
    }

    EndUndoTransAction();
}

//=============================================================================
//
//  EditSentenceCase()
//
void EditSentenceCase(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    UndoTransActionBegin();

    bool const bIsRectSel = SciCall_IsSelectionRectangle();
    DocPos selAnchorMainPos = 0, selCaretMainPos = 0;
    DocPos vSpcAnchorMainPos = 0, vSpcCaretMainPos = 0;
    if (bIsRectSel) {
        selAnchorMainPos  = SciCall_GetRectangularSelectionAnchor();
        selCaretMainPos   = SciCall_GetRectangularSelectionCaret();
        vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
        vSpcCaretMainPos  = SciCall_GetRectangularSelectionCaretVirtualSpace();
    }

    DocPosU const selCount = SciCall_GetSelections();
    for (DocPosU s = 0; s < selCount; ++s) {
        DocPos const selStart = SciCall_GetSelectionNStart(s);
        DocPos const selEnd = SciCall_GetSelectionNEnd(s);
        DocPos const selByteLen = selEnd - selStart;
        if (selByteLen <= 0) {
            continue;
        }

        char* pszText = static_cast<char*>(AllocMem(selByteLen + 1, HEAP_ZERO_MEMORY));
        auto pszTextW = static_cast<LPWSTR>(AllocMem((selByteLen + 1) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
        if (pszText && pszTextW) {
            StringCchCopyNA(pszText, selByteLen + 1, SciCall_GetRangePointer(selStart, selByteLen), selByteLen);
            int const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(selByteLen), pszTextW, static_cast<int>(selByteLen + 1));

            bool bChanged = false;
            bool bNewSentence = true;
            for (int i = 0; i < cchTextW; i++) {
                if (StrChr(L".;!?\r\n", pszTextW[i])) {
                    bNewSentence = true;
                } else {
                    if (IsCharAlphaNumericW(pszTextW[i])) {
                        if (bNewSentence) {
                            if (IsCharLowerW(pszTextW[i])) {
                                pszTextW[i] = LOWORD(CharUpperW(reinterpret_cast<LPWSTR>(static_cast<LONG_PTR>(MAKELONG(pszTextW[i], 0)))));
                                bChanged = true;
                            }
                            bNewSentence = false;
                        } else {
                            if (IsCharUpperW(pszTextW[i])) {
                                pszTextW[i] = LOWORD(CharLowerW(reinterpret_cast<LPWSTR>(static_cast<LONG_PTR>(MAKELONG(pszTextW[i], 0)))));
                                bChanged = true;
                            }
                        }
                    }
                }
            }

            if (bChanged) {
                int const cbNew = WideCharToMultiByte(Encoding_SciCP, 0, pszTextW, cchTextW, pszText, static_cast<int>(selByteLen + 1), nullptr, nullptr);
                SciCall_SetTargetRange(selStart, selEnd);
                Sci_ReplaceTargetTestChgHist(cbNew, pszText);
            }
        }
        FreeMem(pszText);
        FreeMem(pszTextW);
    }

    if (bIsRectSel) {
        SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
        if (vSpcAnchorMainPos > 0) {
            SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
        }
        SciCall_SetRectangularSelectionCaret(selCaretMainPos);
        if (vSpcCaretMainPos > 0) {
            SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
        }
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  EditURLEncode()
//
void EditURLEncode(const bool isPathConvert)
{
    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    //DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelLen = SciCall_GetSelText(nullptr);
    bool const bStraightSel = (SciCall_GetAnchor() <= SciCall_GetCurrentPos());

    const char* const pszText = reinterpret_cast<const char*>(SciCall_GetRangePointer(iSelStart, iSelLen));

    // A failed conversion leaves the selection unchanged.
    std::wstring textW;
    if (ReadConvertedText(textW, static_cast<size_t>(iSelLen), [pszText, iSelLen](LPWSTR buffer, int capacity) {
            return MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(iSelLen), buffer, capacity);
        }) != ERROR_SUCCESS) {
        return;
    }
    StrTrim(textW.data(), L" \r\n\t");
    textW.resize(wcslen(textW.c_str()));

    std::wstring escapedW(textW.size() * 3 + 1, L'\0'); // enough for ASCII; UrlEscape reports a larger need
    auto cchEscapedW = static_cast<DWORD>(escapedW.size());
    if (isPathConvert) {
        if (FAILED(PathCreateFromUrl(textW.c_str(), escapedW.data(), &cchEscapedW, 0))) {
            escapedW = textW; // no op
        } else {
            escapedW.resize(cchEscapedW);
        }
        if (escapedW.find(L' ') != std::wstring::npos) {
            escapedW = L"\"" + escapedW + L"\""; // quote paths with spaces in
        }
    } else {
        HRESULT result = UrlEscapeEx(textW.c_str(), escapedW.data(), &cchEscapedW, true);
        if (result == E_POINTER) { // cchEscapedW holds the required size
            escapedW.assign(cchEscapedW, L'\0');
            result = UrlEscapeEx(textW.c_str(), escapedW.data(), &cchEscapedW, true);
        }
        if (FAILED(result)) {
            return;
        }
        escapedW.resize(cchEscapedW);
    }

    std::string escaped;
    if (!escapedW.empty()) {
        int const size = WideCharToMultiByte(Encoding_SciCP, 0, escapedW.c_str(), static_cast<int>(escapedW.size()), nullptr, 0, nullptr, nullptr);
        if (size <= 0) {
            return;
        }
        escaped.assign(static_cast<size_t>(size), '\0');
        if (WideCharToMultiByte(Encoding_SciCP, 0, escapedW.c_str(), static_cast<int>(escapedW.size()), escaped.data(), size, nullptr, nullptr) != size) {
            return;
        }
    }
    auto const cchEscapedEnc = static_cast<DocPos>(escaped.size());

    UndoTransActionBegin();

    SciCall_TargetFromSelection();
    Sci_ReplaceTargetTestChgHist(cchEscapedEnc, escaped.c_str());

    Sci_SetStreamSelection(iSelStart, iSelStart + cchEscapedEnc, bStraightSel);

    EndUndoTransAction();
}


//=============================================================================
//
//  EditURLDecode()
//
void EditURLDecode(const bool isPathConvert)
{
    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    //DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelLen = SciCall_GetSelText(nullptr);
    bool const bStraightSel = (SciCall_GetAnchor() <= SciCall_GetCurrentPos());

    const char* const pszText = SciCall_GetRangePointer(iSelStart, iSelLen);

    std::wstring textW(static_cast<size_t>(iSelLen) + 1, L'\0');
    LPWSTR const pszTextW = textW.data();

    /*int cchTextW =*/MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(iSelLen), pszTextW, static_cast<int>(iSelLen + 1));

    size_t const cchUnescaped = iSelLen * 3 + 1;
    std::string unescaped(cchUnescaped, '\0');
    char* const pszUnescaped = unescaped.data();
    std::wstring unescapedW(cchUnescaped, L'\0');
    LPWSTR const pszUnescapedW = unescapedW.data();

    auto cchUnescapedW = static_cast<DWORD>(cchUnescaped);
    if (isPathConvert) {
        StrTrim(pszTextW, L"\\/ \"'");
        if (FAILED(UrlCreateFromPath(pszTextW, pszUnescapedW, &cchUnescapedW, 0))) {
            StringCchCopy(pszUnescapedW, cchUnescaped, pszTextW); // no op
            cchUnescapedW = static_cast<DWORD>(StringCchLenW(pszUnescapedW, INTERNET_MAX_URL_LENGTH));
        }
    } else if (FAILED(UrlUnescapeEx(pszTextW, pszUnescapedW, &cchUnescapedW))) {
        return; // the selection stays unchanged
    }

    int const cchUnescapedDec = WideCharToMultiByte(Encoding_SciCP, 0, pszUnescapedW, cchUnescapedW,
                                pszUnescaped, static_cast<int>(cchUnescaped), nullptr, nullptr);

    // can URL be found by Hyperlink pattern matching ?
    int matchLen = 0;
    ptrdiff_t const pos = RegExFind(s_pUrlRegExA, pszUnescaped, false, &matchLen);
    bool const bIsValidConversion = isPathConvert ? ((pos >= 0) && (cchUnescapedDec == matchLen)) : true;

    if (bIsValidConversion) {

        UndoTransActionBegin();

        SciCall_TargetFromSelection();
        Sci_ReplaceTargetTestChgHist(cchUnescapedDec, pszUnescaped);

        Sci_SetStreamSelection(iSelStart, iSelStart + cchUnescapedDec, bStraightSel);

        EndUndoTransAction();
    }
}


//=============================================================================
//
//  EditReplaceAllChr()
//  search and replace chars must not be empty
//
void EditReplaceAllChr(const WCHAR chSearch, const WCHAR chReplace) {

    if (SciCall_IsSelectionEmpty() || (chSearch == L'\0') || (chReplace == L'\0')) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelLen = SciCall_GetSelText(nullptr);
    bool const bStraightSel = (SciCall_GetAnchor() <= SciCall_GetCurrentPos());

    const char* pchText = SciCall_GetRangePointer(iSelStart, iSelLen);

    int const    reqsize = MultiByteToWideChar(Encoding_SciCP, 0, pchText, static_cast<int>(iSelLen), nullptr, 0);
    std::wstring textW(static_cast<size_t>(reqsize) + 1, L'\0');
    LPWSTR const pwchText = textW.data();
    MultiByteToWideChar(Encoding_SciCP, 0, pchText, static_cast<int>(iSelLen), pwchText, reqsize);

    StrReplChrW(pwchText, chSearch, chReplace);

    int const cchRepl = WideCharToMultiByte(Encoding_SciCP, 0, pwchText, reqsize, nullptr, 0, nullptr, nullptr);
    std::string replace(static_cast<size_t>(cchRepl) + 1, '\0');
    char* const pchReplace = replace.data();
    WideCharToMultiByte(Encoding_SciCP, 0, pwchText, reqsize, pchReplace, cchRepl, nullptr, nullptr);

    UndoTransActionBegin();

    SciCall_TargetFromSelection();
    Sci_ReplaceTargetTestChgHist(cchRepl, pchReplace);

    Sci_SetStreamSelection(iSelStart, iSelEnd, bStraightSel);

    EndUndoTransAction();
}


//=============================================================================
//
//  EditBase64Code()
//  Base64 encoding is within 7-bit-ASCII identical to UTF-8 code-page
//
void EditBase64Code(HWND hwnd, const bool bEncode, cpi_enc_t cpi) {

    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }
    bool const bDecode = !bEncode;
    UINT const codePage = Encoding_GetCodePage(cpi);

    DocPos const iSelStart = SciCall_GetSelectionStart();
    //DocPos const iSelEnd = SciCall_GetSelectionEnd();
    bool const bStraightSel = (SciCall_GetAnchor() <= SciCall_GetCurrentPos());

    size_t iSelLen = SciCall_GetSelText(nullptr);
    char*  pchText = SciCall_GetRangePointer(iSelStart, static_cast<DocPos>(iSelLen));
    HeapMemPtr<char[]> reinterpreted;

    if (bEncode && (codePage != Encoding_SciCP)) {
        int new_size = 0;
        reinterpreted.reset(static_cast<char*>(EditReInterpretText(pchText, static_cast<int>(iSelLen), Enc_SciCPI, cpi, &new_size)));
        pchText = reinterpreted.get();
        iSelLen = static_cast<size_t>(new_size);
    }
    if (iSelLen == 0) {
        return;
    }

    size_t base64Size = 0;
    HeapMemPtr<char[]> pBase64CodedTxt(reinterpret_cast<char*>(bEncode ? Encoding_Base64Encode(reinterpret_cast<unsigned char*>(pchText), iSelLen, &base64Size) :
                                               Encoding_Base64Decode(reinterpret_cast<unsigned char*>(pchText), iSelLen, &base64Size)));
    reinterpreted.reset();

    if (bDecode && (codePage != Encoding_SciCP)) {
        // don't care if input is really a valid Base64 encoded byte-stream
        int new_size = 0;
        pBase64CodedTxt.reset(static_cast<char *>(EditReInterpretText(pBase64CodedTxt.get(), static_cast<int>(base64Size), cpi, Enc_SciCPI, &new_size)));
        base64Size = static_cast<size_t>(new_size);
    }

    UndoTransActionBegin();

    SciCall_TargetFromSelection();
    DocPos const len = (base64Size ? Sci_ReplaceTargetTestChgHist(base64Size, pBase64CodedTxt.get()) : Sci_ReplaceTargetTestChgHist(0, ""));

    Sci_SetStreamSelection(iSelStart, iSelStart + len, bStraightSel);

    EndUndoTransAction();
}



//=============================================================================
//
//  EditEscapeCChars()
//
static void _ReplaceCCharsInUndo(HWND hwnd, EDITFINDREPLACE* replacements)
{
    UndoTransActionBegin();
    for (int i = 0; i < 3; ++i) {
        EditReplaceAllInSelection(hwnd, &replacements[i], false);
    }
    EndUndoTransAction();
}

static void _EditCChars(HWND hwnd, bool escape)
{
    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    EDITFINDREPLACE replacements[] = { INIT_EFR_DATA, INIT_EFR_DATA, INIT_EFR_DATA };
    LPCWSTR const plain[] = { L"\\", L"\"", L"\'" };
    LPCWSTR const escaped[] = { L"\\\\", L"\\\"", L"\\\'" };
    for (size_t i = 0; i < COUNTOF(replacements); ++i) {
        replacements[i].hwnd = hwnd;
        replacements[i].chFindPattern = escape ? plain[i] : escaped[i];
        replacements[i].chReplaceTemplate = escape ? escaped[i] : plain[i];
    }
    _ReplaceCCharsInUndo(hwnd, replacements);
}

void EditEscapeCChars(HWND hwnd) {
    _EditCChars(hwnd, true);
}

//=============================================================================
//
//  EditUnescapeCChars()
//
void EditUnescapeCChars(HWND hwnd) {
    _EditCChars(hwnd, false);
}


//=============================================================================
//
// EditChar2Hex()
//
void EditChar2Hex(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    bool const bSelEmpty = SciCall_IsSelectionEmpty();

    DocPos const iAnchorPos = bSelEmpty ? SciCall_GetCurrentPos() : SciCall_GetAnchor();
    DocPos const iCurPos = bSelEmpty ? SciCall_PositionAfter(iAnchorPos) : SciCall_GetCurrentPos();
    if (iAnchorPos == iCurPos) {
        return;
    }

    if (bSelEmpty) {
        SciCall_SetSelection(iCurPos, iAnchorPos);
    }
    DocPos const count = SciCall_GetSelText(nullptr);

    char const uesc = 'u';
    //???char const uesc = (LEXER == CSHARP) ? 'x' : 'u';  // '\xn[n][n][n]' - variable length version
    //switch (Style_GetCurrentLexerPtr()->lexerID)
    //{
    //  case SCLEX_CPP:
    //    uesc = 'x';
    //  default:
    //    break;
    //}

    size_t const alloc = (count + 1) * (2 + MAX_ESCAPE_HEX_DIGIT) + 1;
    std::string text(alloc, '\0');
    char* const ch = text.data();
    std::wstring textW(alloc, L'\0');
    WCHAR* const wch = textW.data();

    SciCall_GetSelText(ch);
    int const nchars = static_cast<DocPos>(MultiByteToWideChar(Encoding_SciCP, 0, ch, -1, wch, static_cast<int>(alloc))) - 1; // '\0'
    SecureZeroMemory(ch, alloc);

    for (int i = 0, j = 0; i < nchars; ++i) {
        if (wch[i] <= 0xFF) {
            StringCchPrintfA(&ch[j], (alloc - j), "\\x%02X", (wch[i] & 0xFF));  // \xhh
            j += 4;
        } else {
            StringCchPrintfA(ch + j, (alloc - j), "\\%c%04X", uesc, wch[i]);  // \uhhhh \xhhhh
            j += 6;
        }
    }

    UndoTransActionBegin();

    SciCall_ReplaceSel(ch);

    auto const iReplLen = static_cast<DocPos>(StringCchLenA(ch, alloc));

    if (!bSelEmpty) {
        if (iCurPos < iAnchorPos) {
            EditSetSelectionEx(iCurPos + iReplLen, iCurPos, -1, -1);
        } else if (iCurPos > iAnchorPos) {
            EditSetSelectionEx(iAnchorPos, iAnchorPos + iReplLen, -1, -1);
        } else { // empty selection
            EditSetSelectionEx(iCurPos + iReplLen, iCurPos + iReplLen, -1, -1);
        }
    }

    EndUndoTransAction();
}

//=============================================================================
//
// EditHex2Char()
//
void EditHex2Char(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iCurPos = SciCall_GetCurrentPos();
    DocPos const iAnchorPos = SciCall_GetAnchor();
    DocPos const count = SciCall_GetSelText(nullptr);
    if (count <= 0) {
        return;
    }

    size_t const alloc = (count + 1) * (2 + MAX_ESCAPE_HEX_DIGIT) + 1;
    std::string text(alloc, '\0');
    char* const ch = text.data();

    SciCall_GetSelText(ch);

    int const cch = Hex2Char(ch, static_cast<int>(alloc));

    UndoTransActionBegin();
    SciCall_ReplaceSel(ch);
    if (iCurPos < iAnchorPos) {
        EditSetSelectionEx(iCurPos + cch, iCurPos, -1, -1);
    } else {
        EditSetSelectionEx(iAnchorPos, iAnchorPos + cch, -1, -1);
    }
    EndUndoTransAction();
}


//=============================================================================
//
//  _FindEnclosingOpenBrace() - scan backwards to find an opening brace whose
//  Scintilla match encloses the given range.  Returns brace position or -1.
//
static DocPos _FindEnclosingOpenBrace(DocPos iStartPos, DocPos iEndPos)
{
    // UTF-8: all bytes of a multi-byte sequence are >= 0x80, so a plain byte scan can't hit a brace.
    // Other code pages (DBCS trail bytes may equal brace chars) must step by character.
    const char* const pDoc = ((iStartPos > 0) && (SciCall_GetCodePage() == SC_CP_UTF8)) ? SciCall_GetRangePointer(0, iStartPos) : nullptr;

    DocPos iPos = iStartPos;
    while (iPos > 0) {
        char ch = '\0';
        if (pDoc) {
            ch = pDoc[--iPos];
        } else {
            iPos = SciCall_PositionBefore(iPos);
            ch = SciCall_GetCharAt(iPos);
        }
        if (ch == '(' || ch == '[' || ch == '{') {
            if (SciCall_BraceMatch(iPos) >= iEndPos) {
                return iPos;
            }
        }
    }
    return static_cast<DocPos>(-1);
}


//=============================================================================
//
//  EditFindMatchingBrace()
//
void EditFindMatchingBrace()
{
    bool bIsAfter = false;
    auto iBracePos = static_cast<DocPos>(-1);
    auto iMatchingBracePos = static_cast<DocPos>(-1);
    const DocPos iCurPos = SciCall_GetCurrentPos();
    const char c = SciCall_GetCharAt(iCurPos);
    if (StrChrA(NP3_BRACES_TO_MATCH, c)) {
        iBracePos = iCurPos;
        iMatchingBracePos = SciCall_BraceMatch(iCurPos);
    } else { // Try one before
        const DocPos iPosBefore = SciCall_PositionBefore(iCurPos);
        const char cb = SciCall_GetCharAt(iPosBefore);
        if (StrChrA(NP3_BRACES_TO_MATCH, cb)) {
            iBracePos = iPosBefore;
            iMatchingBracePos = SciCall_BraceMatch(iPosBefore);
        }
        bIsAfter = true;
    }

    if (iMatchingBracePos != static_cast<DocPos>(-1)) {
        iMatchingBracePos = bIsAfter ? iMatchingBracePos : SciCall_PositionAfter(iMatchingBracePos);
        if (SciCall_GetSelectionStart() != SciCall_GetSelectionEnd()) {
            // Preserve the selection: pivot it so the caret moves to the matching
            // brace while the old caret position becomes the new anchor.
            UndoTransActionBegin();
            EditSetSelectionEx(iCurPos, iMatchingBracePos, -1, -1);
            EndUndoTransAction();
        } else {
            Sci_GotoPosChooseCaret(iMatchingBracePos);
        }
    } else if (iBracePos != static_cast<DocPos>(-1)) {
        // At a brace but no match — orphan brace
        SciCall_BraceBadLight(iBracePos);
        ShowBraceMatchCallTip(iBracePos, IDS_MUI_UNMATCHED_BRACE);
    } else {
        // Not at a brace — search backwards for enclosing opener
        const DocPos iEnclosing = _FindEnclosingOpenBrace(iCurPos, iCurPos);
        if (iEnclosing != static_cast<DocPos>(-1)) {
            Sci_GotoPosChooseCaret(iEnclosing);
        } else {
            // No enclosing brace found at all
            ShowBraceMatchCallTip(iCurPos, IDS_MUI_NO_ENCLOSING_BRACE);
        }
    }
}


//=============================================================================
//
//  EditSelectToMatchingBrace()
//
void EditSelectToMatchingBrace()
{
    bool bIsAfter = false;
    auto iBracePos = static_cast<DocPos>(-1);
    DocPos iMatchingBracePos = -1;
    const DocPos iCurPos = SciCall_GetCurrentPos();
    const char c = SciCall_GetCharAt(iCurPos);
    if (StrChrA(NP3_BRACES_TO_MATCH, c)) {
        iBracePos = iCurPos;
        iMatchingBracePos = SciCall_BraceMatch(iCurPos);
    } else { // Try one before
        const DocPos iPosBefore = SciCall_PositionBefore(iCurPos);
        const char cb = SciCall_GetCharAt(iPosBefore);
        if (StrChrA(NP3_BRACES_TO_MATCH, cb)) {
            iBracePos = iPosBefore;
            iMatchingBracePos = SciCall_BraceMatch(iPosBefore);
        }
        bIsAfter = true;
    }

    // When the caret sits on an opening brace that is also the start of an existing
    // selection, the user wants to expand outward to the next enclosing pair — not
    // toggle the anchor to the closing brace.
    const bool bIsOpeningBrace = (c == '(' || c == '[' || c == '{');
    const bool bSelStartsHere  = (SciCall_GetSelectionStart() == iCurPos) &&
                                 (SciCall_GetSelectionEnd()   != iCurPos);
    const bool bExpandOutward  = (!bIsAfter && bIsOpeningBrace && bSelStartsHere);

    if (iMatchingBracePos != static_cast<DocPos>(-1) && !bExpandOutward) {
        UndoTransActionBegin();
        if (bIsAfter) {
            EditSetSelectionEx(iCurPos, iMatchingBracePos, -1, -1);
        } else {
            EditSetSelectionEx(iCurPos, SciCall_PositionAfter(iMatchingBracePos), -1, -1);
        }
        EndUndoTransAction();
    } else if (iBracePos != static_cast<DocPos>(-1) && !bExpandOutward) {
        // At a brace but no match — orphan brace
        SciCall_BraceBadLight(iBracePos);
        ShowBraceMatchCallTip(iBracePos, IDS_MUI_UNMATCHED_BRACE);
    } else {
        // Find enclosing brace pair and select (or expand outward past current selection)
        const DocPos iSelStart = SciCall_GetSelectionStart();
        const DocPos iSelEnd = SciCall_GetSelectionEnd();
        const bool bHasSelection = (iSelStart != iSelEnd);

        DocPos const iSearchFrom = bHasSelection ? iSelStart : iCurPos;
        const DocPos iEnclosing = _FindEnclosingOpenBrace(iSearchFrom, bHasSelection ? iSelEnd : iSearchFrom);

        if (iEnclosing != static_cast<DocPos>(-1)) {
            const DocPos iMatch = SciCall_BraceMatch(iEnclosing);
            if (iMatch != static_cast<DocPos>(-1)) {
                UndoTransActionBegin();
                EditSetSelectionEx(iEnclosing, SciCall_PositionAfter(iMatch), -1, -1);
                EndUndoTransAction();
            }
        } else {
            // No enclosing brace found at all
            ShowBraceMatchCallTip(iCurPos, IDS_MUI_NO_ENCLOSING_BRACE);
        }
    }
}


//=============================================================================
//
//  EditModifyNumber() — shared helpers
//

static unsigned int _BumpUInt(unsigned int n, bool bInc)
{
    if (bInc && n < UINT_MAX) {
        return n + 1;
    }
    if (!bInc && n > 0) {
        return n - 1;
    }
    return n;
}

// Parse [s, end) as base-N unsigned. Rejects partial consumption and any
// value that doesn't fit in unsigned int.
static bool _ParseUInt32(const char *s, const char *end, int base, unsigned int *out)
{
    errno = 0;
    char *e = nullptr;
    unsigned long long const ull = strtoull(s, &e, base);
    if (e != end || errno == ERANGE || ull > UINT_MAX) {
        return false;
    }
    *out = static_cast<unsigned int>(ull);
    return true;
}


//  Per-radix helpers. Each receives a NUL-terminated, whitespace-trimmed
//  body and a bInc flag (true = +1, false = -1). On a clean format-
//  preserving transform it writes the new body into out and returns true;
//  on rejection (wrong format, > UINT_MAX, etc.) it returns false and
//  EditModifyNumber tries the next radix or the TinyExpr fallback.

static bool _ModifyDec(const char *s, bool bInc, char *out, size_t outSz)
{
    const char *p = s;
    while (*p >= '0' && *p <= '9') {
        ++p;
    }
    if (p == s || *p != '\0' || (p - s) > 64) {
        return false;
    }
    unsigned int n = 0;
    if (!_ParseUInt32(s, p, 10, &n)) {
        return false;
    }
    StringCchPrintfA(out, outSz, "%0*u", static_cast<int>(p - s), _BumpUInt(n, bInc));
    return true;
}

static bool _ModifyHex(const char *s, bool bInc, char *out, size_t outSz)
{
    if (s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        return false;
    }
    bool const bUppercasePrefix = (s[1] == 'X');
    const char *const pDig = s + 2;
    const char *p = pDig;
    while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F')) {
        ++p;
    }
    if (p == pDig || *p != '\0' || (p - pDig) > 64) {
        return false;
    }
    unsigned int n = 0;
    if (!_ParseUInt32(pDig, p, 16, &n)) {
        return false;
    }

    // Digit case: any letter in the digit run wins; if none (e.g. "0x9",
    // "0x42"), fall back to the prefix case.
    bool bUppercaseDigits = bUppercasePrefix;
    for (const char *q = p - 1; q >= pDig; --q) {
        if (*q >= 'a' && *q <= 'f') { bUppercaseDigits = false; break; }
        if (*q >= 'A' && *q <= 'F') { bUppercaseDigits = true;  break; }
    }

    char digits[80];
    StringCchPrintfA(digits, COUNTOF(digits), bUppercaseDigits ? "%0*X" : "%0*x", static_cast<int>(p - pDig), _BumpUInt(n, bInc));
    StringCchPrintfA(out, outSz, bUppercasePrefix ? "0X%s" : "0x%s", digits);
    return true;
}

static bool _ModifyBin(const char *s, bool bInc, char *out, size_t outSz)
{
    if (s[0] != '0' || (s[1] != 'b' && s[1] != 'B')) {
        return false;
    }
    bool const bUppercasePrefix = (s[1] == 'B');
    const char *const pBits = s + 2;
    const char *p = pBits;
    while (*p == '0' || *p == '1') {
        ++p;
    }
    if (p == pBits || *p != '\0' || (p - pBits) > 32) {
        return false;
    }

    unsigned int n = 0;
    for (const char *q = pBits; q < p; ++q) {
        n = (n << 1) | static_cast<unsigned int>(*q - '0');
    }
    n = _BumpUInt(n, bInc);

    int const iOrigBits = static_cast<int>(p - pBits);
    int iMinBits = 1;
    for (unsigned int tmp = n; tmp > 1u; tmp >>= 1) {
        ++iMinBits;
    }
    int const iOutBits = (iMinBits > iOrigBits) ? iMinBits : iOrigBits;
    if (static_cast<size_t>(iOutBits + 3) > outSz) {
        return false;
    }
    out[0] = '0';
    out[1] = bUppercasePrefix ? 'B' : 'b';
    for (int i = 0; i < iOutBits; ++i) {
        out[2 + i] = ((n >> (iOutBits - 1 - i)) & 1u) ? '1' : '0';
    }
    out[2 + iOutBits] = '\0';
    return true;
}


//=============================================================================
//
//  EditModifyNumber()
//
//  Ctrl+Alt+[+/-] on a selection. Tries each format-preserving path
//  (decimal / hex / binary), falls back to TinyExpr-wrapped arithmetic
//  for expressions, floats and negatives. Outer whitespace from the
//  original selection is re-emitted around the new value. Re-selects
//  the result so the user can press the hotkey again to keep changing.
//
void EditModifyNumber(HWND hwnd, bool bIncrease)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }
    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (static_cast<DocPos>(SciCall_GetSelText(nullptr)) > 4096) {
        return;
    }

    char szSel[4096] = { '\0' };
    SciCall_GetSelText(szSel);
    size_t const iSelLen = strlen(szSel);

    // Trim outer whitespace (preserved around the new value).
    size_t iLeadWS = 0;
    while (szSel[iLeadWS] == ' ' || szSel[iLeadWS] == '\t') {
        ++iLeadWS;
    }
    size_t iBodyEnd = iSelLen;
    while (iBodyEnd > iLeadWS && (szSel[iBodyEnd - 1] == ' ' || szSel[iBodyEnd - 1] == '\t')) {
        --iBodyEnd;
    }
    if (iBodyEnd == iLeadWS) {
        return; // whitespace-only selection
    }
    size_t const iTrailWS = iSelLen - iBodyEnd;

    // NUL-poke szSel so helpers see a zero-terminated trimmed view.
    char const chSaved = szSel[iBodyEnd];
    szSel[iBodyEnd] = '\0';
    const char *const pTrimmed = szSel + iLeadWS;

    char chBody[256] = { '\0' };
    bool const bHandled = _ModifyDec(pTrimmed, bIncrease, chBody, COUNTOF(chBody))
                 || _ModifyHex(pTrimmed, bIncrease, chBody, COUNTOF(chBody))
                 || _ModifyBin(pTrimmed, bIncrease, chBody, COUNTOF(chBody));

    if (!bHandled) {
        char szExpr[4128];
        // the newline ends a trailing // comment in the selection
        StringCchPrintfA(szExpr, COUNTOF(szExpr), "(%s\n)%s", pTrimmed, bIncrease ? "+1" : "-1");

        auto const result = np3::tinyexpr::evaluate(szExpr, false);
        double const dResult = result.value;
        if (result.error != 0 || !isfinite(dResult)) {
            return; // silent no-op
        }
        if (fabs(dResult) <= 9.2233720368547758e18 && dResult == static_cast<double>(static_cast<long long>(dResult))) {
            StringCchPrintfA(chBody, COUNTOF(chBody), "%lld", static_cast<long long>(dResult));
        } else {
            StringCchPrintfA(chBody, COUNTOF(chBody), "%.15g", dResult);
        }
    }
    szSel[iBodyEnd] = chSaved; // restore trailing-ws char for the compose step

    // Compose: <leading ws><new body><trailing ws>.
    size_t const iBodyOutLen = strlen(chBody);
    char szFinal[4256];
    if (iLeadWS + iBodyOutLen + iTrailWS >= COUNTOF(szFinal)) {
        EditReplaceSelection(chBody, false); // pathological size: drop ws
        return;
    }
    memcpy(szFinal, szSel, iLeadWS);
    memcpy(szFinal + iLeadWS, chBody, iBodyOutLen);
    memcpy(szFinal + iLeadWS + iBodyOutLen, szSel + iBodyEnd, iTrailWS);
    szFinal[iLeadWS + iBodyOutLen + iTrailWS] = '\0';

    EditReplaceSelection(szFinal, false);
}


//=============================================================================
//
//  _GetCurrentDateTimeString()
//
static void _GetCurrentDateTimeString(LPWSTR pwchDateTimeStrg, size_t cchBufLen, bool bShortFmt)
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    const WCHAR* const confFormat = bShortFmt ? Settings2.DateTimeFormat : Settings2.DateTimeLongFormat;

    if (StrIsNotEmpty(pwchDateTimeStrg) || StrIsNotEmpty(confFormat)) {
        WCHAR wchTemplate[MIDSZ_BUFFER] = {L'\0'};
        StringCchCopyW(wchTemplate, COUNTOF(wchTemplate), StrIsNotEmpty(pwchDateTimeStrg) ? pwchDateTimeStrg : confFormat);

        struct tm sst = { 0 };
        sst.tm_isdst = -1;
        sst.tm_sec = static_cast<int>(st.wSecond);
        sst.tm_min = static_cast<int>(st.wMinute);
        sst.tm_hour = static_cast<int>(st.wHour);
        sst.tm_mday = static_cast<int>(st.wDay);
        sst.tm_mon = static_cast<int>(st.wMonth) - 1;
        sst.tm_year = static_cast<int>(st.wYear) - 1900;
        sst.tm_wday = static_cast<int>(st.wDayOfWeek);
        mktime(&sst);
        size_t const cnt = wcsftime(pwchDateTimeStrg, cchBufLen, wchTemplate, &sst);
        if (cnt == 0) {
            StringCchCopy(pwchDateTimeStrg, cchBufLen, wchTemplate);
        }

    } else { // use configured Language Locale DateTime Format

        WCHAR wchTime[SMALL_BUFFER] = { L'\0' };
        WCHAR wchDate[SMALL_BUFFER] = { L'\0' };
        WCHAR wchFormat[SMALL_BUFFER] = { L'\0' };

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
        if (Settings.PreferredLocale4DateFmt) {
            EnsureLanguageDLLsChecked();
        }
#endif
        LPCWSTR const pLocaleName = Settings.PreferredLocale4DateFmt ? Settings2.PreferredLanguageLocaleName : LOCALE_NAME_USER_DEFAULT;

        GetLocaleInfoEx(pLocaleName, (bShortFmt ? LOCALE_SSHORTDATE : LOCALE_SLONGDATE), wchFormat, COUNTOF(wchFormat));
        GetDateFormatEx(pLocaleName, DATE_AUTOLAYOUT, &st, wchFormat, wchDate, COUNTOF(wchDate), nullptr);
        StrDelChrW(wchDate, L"\x200E"); // clear off the Left-to-Right Mark (LRM)

        LPCWSTR const tfmt = bShortFmt ? nullptr : wchFormat;
        if (tfmt) {
            GetLocaleInfoEx(pLocaleName, LOCALE_STIMEFORMAT, wchFormat, COUNTOF(wchFormat));
        }
        GetTimeFormatEx(pLocaleName, (bShortFmt ? TIME_NOSECONDS : 0), &st, tfmt, wchTime, COUNTOF(wchTime));
        StrDelChrW(wchTime, L"\x200E"); // clear off the Left-to-Right Mark (LRM)

        StringCchPrintf(pwchDateTimeStrg, cchBufLen, L"%s %s", wchTime, wchDate);
    }
}

static void _GetCurrentTimeStamp(LPWSTR pwchDateTimeStrg, size_t cchBufLen, bool bShortFmt)
{
    if (StrIsEmpty(pwchDateTimeStrg)) {
        // '%s' is not allowd pattern of wcsftime(), so it must be string format
        PCWSTR p = StrStr(Settings2.TimeStampFormat, L"%s");
        if (p && !StrStr(p + 2, L"%s")) {
            WCHAR wchDateTime[SMALL_BUFFER] = {L'\0'};
            _GetCurrentDateTimeString(wchDateTime, COUNTOF(wchDateTime), bShortFmt);
            StringCchPrintfW(pwchDateTimeStrg, cchBufLen, Settings2.TimeStampFormat, wchDateTime);
            return;
        }
        // use configuration
        StringCchCopyW(pwchDateTimeStrg, cchBufLen, Settings2.TimeStampFormat);
    }
    _GetCurrentDateTimeString(pwchDateTimeStrg, cchBufLen, bShortFmt);
}


//=============================================================================
//
//  EditInsertDateTimeStrg()
//


void EditInsertDateTimeStrg(bool bShortFmt, bool bTimestampFmt)
{
    //~~~UndoTransActionBegin();

    WCHAR wchDateTime[SMALL_BUFFER] = { L'\0' };
    char  chTimeStamp[MIDSZ_BUFFER] = {'\0'};

    if (bTimestampFmt) {
        _GetCurrentTimeStamp(wchDateTime, COUNTOF(wchDateTime), bShortFmt);
    } else {
        StringCchCopyW(wchDateTime, COUNTOF(wchDateTime), bShortFmt ? Settings2.DateTimeFormat : Settings2.DateTimeLongFormat);
        _GetCurrentDateTimeString(wchDateTime, COUNTOF(wchDateTime), bShortFmt);
    }
    WideCharToMultiByte(Encoding_SciCP, 0, wchDateTime, -1, chTimeStamp, COUNTOF(chTimeStamp), nullptr, nullptr);
    EditReplaceSelection(chTimeStamp, false);

    //~~~EndUndoTransAction();
}


//=============================================================================
//
//  EditUpdateTimestamps()
//
void EditUpdateTimestamps()
{
    WCHAR wchReplaceStrg[MIDSZ_BUFFER] = { L'\0' };
    _GetCurrentTimeStamp(wchReplaceStrg, COUNTOF(wchReplaceStrg), true); // DateTimeFormat

    EDITFINDREPLACE efrTS_L = INIT_EFR_DATA;
    efrTS_L.hwnd = Globals.hwndEdit;
    efrTS_L.fuFlags = (SCFIND_REGEXP | SCFIND_POSIX);
    efrTS_L.chFindPattern = Settings2.TimeStampRegEx;
    efrTS_L.chReplaceTemplate = wchReplaceStrg;

    if (!SciCall_IsSelectionEmpty()) {
        EditReplaceAllInSelection(Globals.hwndEdit, &efrTS_L, true);
    } else {
        EditReplaceAll(Globals.hwndEdit, &efrTS_L, true);
    }
}


//=============================================================================
//
//  EditTabsToSpaces()
//
void EditTabsToSpaces(int nTabWidth,bool bOnlyIndentingWS)
{
    if (SciCall_IsSelectionEmpty()) {
        return;    // no selection
    }

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos iCurPos    = SciCall_GetCurrentPos();
    DocPos iAnchorPos = SciCall_GetAnchor();

    DocPos const iSelStart = SciCall_GetSelectionStart();
    //DocLn iLine = SciCall_LineFromPosition(iSelStart);
    //iSelStart = SciCall_PositionFromLine(iLine);   // re-base selection to start of line
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelCount = (iSelEnd - iSelStart);


    const char* pszText = SciCall_GetRangePointer(iSelStart, iSelCount);

    std::wstring textW(static_cast<size_t>(iSelCount) + 1, L'\0');
    LPWSTR const pszTextW = textW.data();

    ptrdiff_t const cchTextW = MultiByteToWideCharEx(Encoding_SciCP,0,pszText,iSelCount,pszTextW,iSelCount+1);
    if (cchTextW == 0) {
        InfoBoxLastError(L"EditTabsToSpaces", GetLastError());
        return;
    }

    std::wstring convW(static_cast<size_t>(cchTextW) * nTabWidth + 1, L'\0');
    LPWSTR const pszConvW = convW.data();

    // the expanded text can exceed INT_MAX characters
    ptrdiff_t cchConvW = 0;

    // Contributed by Homam
    // Thank you very much!
    ptrdiff_t i = 0;
    bool bIsLineStart = true;
    bool bModified = false;
    for (ptrdiff_t iTextW = 0; iTextW < cchTextW; iTextW++) {
        WCHAR const w = pszTextW[iTextW];
        if (w == L'\t' && (!bOnlyIndentingWS || bIsLineStart)) {
            for (int j = 0; j < nTabWidth - i % nTabWidth; j++) {
                pszConvW[cchConvW++] = L' ';
            }
            i = 0;
            bModified = true;
        } else {
            i++;
            if (w == L'\n' || w == L'\r') {
                i = 0;
                bIsLineStart = true;
            } else if (w != L' ') {
                bIsLineStart = false;
            }
            pszConvW[cchConvW++] = w;
        }
    }

    if (bModified) {
        std::string text2(static_cast<size_t>(cchConvW) * 3, '\0');
        ptrdiff_t const cchConvM = WideCharToMultiByteEx(Encoding_SciCP,0,pszConvW,cchConvW,
                             text2.data(),text2.size(),nullptr,nullptr);
        if (cchConvM == 0) {
            InfoBoxLastError(L"EditTabsToSpaces", GetLastError());
            return;
        }

        if (iCurPos < iAnchorPos) {
            iCurPos = iSelStart;
            iAnchorPos = iSelStart + cchConvM;
        } else {
            iAnchorPos = iSelStart;
            iCurPos = iSelStart + cchConvM;
        }

        UndoTransActionBegin();
        SciCall_SetTargetRange(iSelStart, iSelEnd);
        Sci_ReplaceTargetTestChgHist(cchConvM, text2.c_str());
        EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);
        EndUndoTransAction();
    }
}


//=============================================================================
//
//  EditSpacesToTabs()
//
void EditSpacesToTabs(int nTabWidth,bool bOnlyIndentingWS)
{
    if (SciCall_IsSelectionEmpty()) {
        return;    // no selection
    }

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos iCurPos = SciCall_GetCurrentPos();
    DocPos iAnchorPos = SciCall_GetAnchor();

    DocPos const iSelStart = SciCall_GetSelectionStart();
    //DocLn iLine = SciCall_LineFromPosition(iSelStart);
    //iSelStart = SciCall_PositionFromLine(iLine);   // re-base selection to start of line
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelCount = (iSelEnd - iSelStart);

    const char* pszText = SciCall_GetRangePointer(iSelStart, iSelCount);

    std::wstring textW(static_cast<size_t>(iSelCount) + 1, L'\0');
    LPWSTR const pszTextW = textW.data();

    ptrdiff_t const cchTextW = MultiByteToWideCharEx(Encoding_SciCP,0,pszText,iSelCount,pszTextW,iSelCount+1);
    if (cchTextW == 0) {
        InfoBoxLastError(L"EditSpacesToTabs", GetLastError());
        return;
    }

    std::wstring convW(static_cast<size_t>(cchTextW) + 1, L'\0');
    LPWSTR const pszConvW = convW.data();

    int cchConvW = 0;

    // Contributed by Homam
    // Thank you very much!
    int i = 0;
    int j = 0;
    bool bIsLineStart = true;
    bool bModified = false;
    WCHAR space[256] = { L'\0' };
    for (int iTextW = 0; iTextW < cchTextW; iTextW++) {
        WCHAR const w = pszTextW[iTextW];
        if ((w == L' ' || w == L'\t') && (!bOnlyIndentingWS || bIsLineStart)) {
            space[j++] = w;
            if (j == nTabWidth - i % nTabWidth || w == L'\t') {
                if (j > 1 || pszTextW[iTextW+1] == L' ' || pszTextW[iTextW+1] == L'\t') {
                    pszConvW[cchConvW++] = L'\t';
                } else {
                    pszConvW[cchConvW++] = w;
                }
                i = j = 0;
                bModified = bModified || (w != pszConvW[cchConvW-1]);
            }
        } else {
            i += j + 1;
            if (j > 0) {
                //space[j] = '\0';
                for (int t = 0; t < j; t++) {
                    pszConvW[cchConvW++] = space[t];
                }
                j = 0;
            }
            if (w == L'\n' || w == L'\r') {
                i = 0;
                bIsLineStart = true;
            } else {
                bIsLineStart = false;
            }
            pszConvW[cchConvW++] = w;
        }
    }
    if (j > 0) {
        for (int t = 0; t < j; t++) {
            pszConvW[cchConvW++] = space[t];
        }
    }

    if (bModified || cchConvW != cchTextW) {
        std::string text2(static_cast<size_t>(cchConvW) * 3, '\0');
        ptrdiff_t const cchConvM = WideCharToMultiByteEx(Encoding_SciCP,0,pszConvW,cchConvW,
                             text2.data(),text2.size(),nullptr,nullptr);
        if (cchConvM == 0) {
            InfoBoxLastError(L"EditSpacesToTabs", GetLastError());
            return;
        }

        if (iAnchorPos > iCurPos) {
            iCurPos = iSelStart;
            iAnchorPos = iSelStart + cchConvM;
        } else {
            iAnchorPos = iSelStart;
            iCurPos = iSelStart + cchConvM;
        }

        UndoTransActionBegin();
        SciCall_SetTargetRange(iSelStart, iSelEnd);
        Sci_ReplaceTargetTestChgHist(cchConvM, text2.c_str());
        EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);
        EndUndoTransAction();
    }
}



//=============================================================================
//
//  _EditMoveLines()
//
static void  _EditMoveLines(bool bMoveUp)
{
    if (Sci_IsMultiSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELMULTI);
        return;
    }

    DocLn const  iBegLine = SciCall_LineFromPosition(SciCall_GetSelectionStart());
    DocPos const iSelEnd  = SciCall_GetSelectionEnd();
    DocLn const  iEndLine = SciCall_LineFromPosition(iSelEnd);

    bool const   bIsRectSel = SciCall_IsSelectionRectangle();

    DocPos const iSelAnchor = bIsRectSel ? SciCall_GetRectangularSelectionAnchor() : SciCall_GetAnchor();
    DocPos const iSelCaret  = bIsRectSel ? SciCall_GetRectangularSelectionCaret() : SciCall_GetCurrentPos();

    DocPos const iAnchorVS = SciCall_GetRectangularSelectionAnchorVirtualSpace();
    DocPos const iCaretVS  = SciCall_GetRectangularSelectionCaretVirtualSpace();

    DocLn const anchorLine = SciCall_LineFromPosition(iSelAnchor);
    DocLn const caretLine  = SciCall_LineFromPosition(iSelCaret);

    DocLn lastLine = Sci_GetLastDocLineNumber();

    if (Sci_GetNetLineLength(lastLine) == 0) {
        if (SciCall_PositionFromLine(iEndLine) < iSelEnd) {
            --lastLine;
        }
    }


    bool const bCanMove = bMoveUp ? (iBegLine > 0) : (iEndLine < lastLine);
    if (bCanMove) {

        //bool const bForwardSelection = (iSelAnchor <= iSelCaret);
        int const direction = (bMoveUp ? -1 : 1);

        DocPos const iAnchorChCount = SciCall_CountCharacters(SciCall_PositionFromLine(anchorLine), iSelAnchor);
        DocPos const iCaretChCount = SciCall_CountCharacters(SciCall_PositionFromLine(caretLine), iSelCaret);

        UndoTransActionBegin();

        if (bMoveUp)
            SciCall_MoveSelectedLinesUp();
        else
            SciCall_MoveSelectedLinesDown();

        DocPos const newSelAnchor = SciCall_PositionRelative(SciCall_PositionFromLine(anchorLine + direction), iAnchorChCount);
        DocPos const newSelCaret = SciCall_PositionRelative(SciCall_PositionFromLine(caretLine + direction), iCaretChCount);

        if (!bIsRectSel)
            SciCall_SetSel(newSelAnchor, newSelCaret);
        else {
            SciCall_SetRectangularSelectionAnchor(newSelAnchor);
            SciCall_SetRectangularSelectionCaret(newSelCaret);
            SciCall_SetRectangularSelectionAnchorVirtualSpace(iAnchorVS);
            SciCall_SetRectangularSelectionCaretVirtualSpace(iCaretVS);
        }

        EndUndoTransAction();
    }
}


//=============================================================================
//
//  EditMoveUp()
//
void EditMoveUp(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    _EditMoveLines(true);
}


//=============================================================================
//
//  EditMoveDown()
//
void EditMoveDown(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    _EditMoveLines(false);
}


//=============================================================================
//
//  EditSetCaretToSelectionStart()
//
bool EditSetCaretToSelectionStart()
{
    DocPos const c = SciCall_GetSelectionNCaret(0) + SciCall_GetSelectionNCaretVirtualSpace(0);
    DocPos const s = SciCall_GetSelectionNStart(0) + SciCall_GetSelectionNStartVirtualSpace(0);
    bool const bSwap = (c != s);
    if (bSwap) {
        size_t const n = SciCall_GetSelections();
        for (size_t i = 0; i < n; ++i) {
            SciCall_SwapMainAnchorCaret();
            SciCall_RotateSelection();
        }
    }
    return bSwap;
}

//=============================================================================
//
//  EditSetCaretToSelectionEnd()
//
bool EditSetCaretToSelectionEnd()
{
    DocPos const c = SciCall_GetSelectionNCaret(0) + SciCall_GetSelectionNCaretVirtualSpace(0);
    DocPos const e = SciCall_GetSelectionNEnd(0) + SciCall_GetSelectionNEndVirtualSpace(0);
    bool const bSwap = (c != e);
    if (bSwap) {
        size_t const n = SciCall_GetSelections();
        for (size_t i = 0; i < n; ++i) {
            SciCall_SwapMainAnchorCaret();
            SciCall_RotateSelection();
        }
    }
    return bSwap;
}


//=============================================================================
//
//  EditCutLines()
//

void EditCutLines(HWND hwnd, const bool bMSBehavSelEmpty)
{
    if (!Sci_IsMultiOrRectangleSelection())
    {
        bool const bInLastLine = Sci_InLastLine();
        bool const bIsLineEmpty = Sci_GetNetLineLength(Sci_GetCurrentLineNumber()) == 0;
        UndoTransActionBegin();
        if (SciCall_IsSelectionEmpty() && bMSBehavSelEmpty) {
            //? SciCall_CutAllowLine(); - does it the same as CopyAllowLine() + LineDelete()?
            SciCall_CopyAllowLine(); // (!) VisualStudio behavior
            // On Windows, an extra "MSDEVLineSelect" marker is added to the clipboard
            // which is then used in SCI_PASTE to paste the whole line before the current line.
            SciCall_LineDelete();
        } else {
            SciCall_LineCut();
        }
        if (bInLastLine) {
            SciCall_DeleteBack();
            SciCall_Home();
        }
        EndUndoTransAction();
        if (bInLastLine && bIsLineEmpty) {
            EditClearClipboard(hwnd);
            EditAppendToClipboard(hwnd, "", 0); // adds EOL
        }
        return;
    }

    DocPos const iRestorePos = Sci_GetLineStartPosition(SciCall_GetSelectionStart());
    bool const   bSelRectangle = SciCall_IsSelectionRectangle();

    DocLn const rect_beg = SciCall_LineFromPosition(SciCall_GetSelectionStart());
    DocLn const rect_end = SciCall_LineFromPosition(SciCall_GetSelectionEnd());

    std::vector<DocLn> lines;
    if (bSelRectangle) {
        for (DocLn l = rect_beg; l <= rect_end; ++l) {
            lines.push_back(l);
        }
    } else {
        DocPosU const selCount = SciCall_GetSelections();
        for (DocPosU s = 0; s < selCount; ++s) {
            DocLn const seln_beg = SciCall_LineFromPosition(SciCall_GetSelectionNStart(s));
            DocLn const seln_end = SciCall_LineFromPosition(SciCall_GetSelectionNEnd(s));
            for (DocLn l = seln_beg; l <= seln_end; ++l) {
                lines.push_back(l);
            }
        }
        std::ranges::sort(lines);
    }

    if (bSelRectangle) {
        EditCopyRangeAppend(hwnd, SciCall_PositionFromLine(rect_beg), SciCall_PositionFromLine(rect_end + 1), false);
    } else if (!lines.empty()) {
        EditClearClipboard(hwnd); // prepare appending
    }

    DocLn prevLn = -1;
    DocLn delCnt = 0;

    UndoTransActionBegin();

    for (DocLn const ln : lines) {
        if (prevLn != ln) { // overlapping selections repeat lines
            DocLn const  del_ln = ln - delCnt;
            DocPos const posLn = SciCall_PositionFromLine(del_ln);
            if (!bSelRectangle) {
                EditCopyRangeAppend(hwnd, posLn, SciCall_GetLineEndPosition(del_ln), true);
            }
            SciCall_SetAnchor(posLn);
            SciCall_SetCurrentPos(posLn);
            SciCall_LineDelete();
            ++delCnt;
            prevLn = ln;
        }
    }

    EndUndoTransAction();

    Sci_GotoPosChooseCaret(iRestorePos);
}



//=============================================================================
//
//  EditCopyMultiSelection()
//
void EditCopyMultiSelection(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    if (SciCall_IsSelectionEmpty()) {
        return;
    }
    if (Sci_IsMultiSelection()) {
        if (Settings2.CopyMultiSelectionSeparator[0] == L'\x01') {
            // not set → use current EOL
            char pchSep[3] = { '\0' };
            Sci_GetCurrentEOL_A(pchSep);
            SciCall_SetCopySeparator(pchSep);
        } else {
            // use configured separator (may be empty)
            char chSep[MICRO_BUFFER * 2] = { '\0' };
            WideCharToMultiByte(Encoding_SciCP, 0, Settings2.CopyMultiSelectionSeparator, -1, chSep, COUNTOF(chSep), nullptr, nullptr);
            SciCall_SetCopySeparator(chSep);
        }
    }
    SciCall_Copy();
}



//=============================================================================
//
//  EditModifyLines()
//
#define EXPR_BEG  "${"
#define EXPR_BEG0 "${0"
#define EXPR_END  "}"

// Keep C++ expression owners outside the function containing the SEH undo guard.
static void _EditModifyLinesImpl(const PENCLOSESELDATA pEnclData, DocPos iResetPos,
                                 DocPos iAnchorPos, DocLn iResetLine, DocPos iResetOffset)
{
    bool const bSelEmpty = SciCall_IsSelectionEmpty();
    if (bSelEmpty) {
        SciCall_SelectAll();
    }

    bool const bHasPrefixPattern = StrIsNotEmpty(pEnclData->pwsz1);
    bool const bHasAppendPattern = StrIsNotEmpty(pEnclData->pwsz2);

    char mszPrefix1[ENCLDATA_SIZE * 3] = { '\0' };
    char mszAppend1[ENCLDATA_SIZE * 3] = { '\0' };
    char mszPrefix2[ENCLDATA_SIZE * 3] = { '\0' };
    char mszAppend2[ENCLDATA_SIZE * 3] = { '\0' };

    // No UTF-8 multi-byte character will have a string terminator byte ('\0'), so handle as char 
    if (bHasPrefixPattern) {
        WideCharToMultiByteEx(Encoding_SciCP, 0, pEnclData->pwsz1, -1, mszPrefix1, COUNTOF(mszPrefix1), nullptr, nullptr); 
    }
    if (bHasAppendPattern) {
        WideCharToMultiByteEx(Encoding_SciCP, 0, pEnclData->pwsz2, -1, mszAppend1, COUNTOF(mszAppend1), nullptr, nullptr);
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocLn const  iStartLine = SciCall_LineFromPosition(iSelStart);
    DocLn _iEndLine = SciCall_LineFromPosition(iSelEnd);
    if (iSelEnd <= SciCall_PositionFromLine(_iEndLine)) {
        if ((_iEndLine - iStartLine) >= 1) {
            --_iEndLine;
        }
    }
    DocLn const iEndLine = _iEndLine;

    char  pszPrefixNumPad[2] = { '\0', '\0' };
    char  pszAppendNumPad[2] = { '\0', '\0' };

    char  mszTinyExprPre[ENCLDATA_SIZE] = { '\0' };
    char  mszTinyExprPost[ENCLDATA_SIZE] = { '\0' };
    const char* const teErrMsgPreFmt = EXPR_BEG "%s%s<???>" EXPR_END;  // TE_INT_FMT
    const char* const teErrMsgPostFmt = EXPR_BEG "%s%s<???>" EXPR_END; // TE_INT_FMT
    char mszTEMsgPre[ENCLDATA_SIZE + 32] = { '\0' };
    char mszTEMsgPost[ENCLDATA_SIZE + 32] = { '\0' };

    bool bPrefixNum = false;

    if (!StrIsEmpty(mszPrefix1)) {
        char* p = strstr(mszPrefix1, EXPR_BEG);
        while (!bPrefixNum && p) {
            char* q = p + CONSTSTRGLEN(EXPR_BEG);
            char const* t = q;
            q = strstr(q, EXPR_END);
            if (q) {
                bPrefixNum = true;
                pszPrefixNumPad[0] = strstr(p, EXPR_BEG0) ? '0' : '\0';
                if (pszPrefixNumPad[0] == '0') {
                    ++t;
                }
                *q = '\0'; // terminate tinyexpr
                StringCchCopyA(mszTinyExprPre, COUNTOF(mszTinyExprPre), t);
                StringCchCopyA(mszPrefix2, COUNTOF(mszPrefix2), q + CONSTSTRGLEN(EXPR_END));
                *p = '\0'; // mszPrefix1 terminate
                p = strstr(q, EXPR_BEG); // next
            }
            else {
                p = nullptr; // err
            }
        }
    }

    bool  bAppendNum = false;

    if (!StrIsEmpty(mszAppend1)) {
        char* p = strstr(mszAppend1, EXPR_BEG);
        while (!bAppendNum && p) {
            char* q = p + CONSTSTRGLEN(EXPR_BEG);
            char const* t = q;
            q = strstr(q, EXPR_END);
            if (q) {
                bAppendNum = true;
                pszAppendNumPad[0] = strstr(p, EXPR_BEG0) ? '0' : '\0';
                if (pszAppendNumPad[0] == '0') {
                    ++t;
                }
                *q = '\0'; // terminate tinyexpr
                StringCchCopyA(mszTinyExprPost, COUNTOF(mszTinyExprPost), t);
                StringCchCopyA(mszAppend2, COUNTOF(mszAppend2), q + CONSTSTRGLEN(EXPR_END));
                *p = '\0'; // mszAppend1 terminate
                p = strstr(q, EXPR_BEG); // next
            }
            else {
                p = nullptr; // err
            }
        }
    }

    // calculate min/max field width (assuming steadily growing or falling tinyexpr(linenum))

    double      L = 0.0, I = 0.0, N = 1.0;
    np3::tinyexpr::Expression pTinyExprPre;
    np3::tinyexpr::Expression pTinyExprPost;
    np3::tinyexpr::Binding const vars[] = { { "L", &L }, { "I", &I }, { "N", &N } };

    int iNumWidthPre = 1;
    if (bPrefixNum)
    {
        std::intptr_t err = 0;
        pTinyExprPre = np3::tinyexpr::Expression::compile(mszTinyExprPre, vars, err);

        if (pTinyExprPre) {
            L = static_cast<double>(iStartLine + 1ll);
            I = 0.0;
            N = I + 1.0;
            DocLn vmin = d2lnc(pTinyExprPre.evaluate());
            DocLn vmax = vmin;
            for (DocLn ln = iStartLine + 2; ln <= iEndLine + 1; ++ln) {
                L = static_cast<double>(ln);
                I += 1.0;
                N += 1.0;
                DocLn const vres = d2lnc(pTinyExprPre.evaluate());
                if (vres < vmin)
                    vmin = vres;
                else if (vres > vmax)
                    vmax = vres;
            }
            if (vmin < 0ll) {
                ++iNumWidthPre; // signed
                vmin *= -1ll;
                if (vmax < 0ll)
                    vmax *= -1ll;
                vmax = std::max<DocLn>(vmax, vmin);
            }
            for (DocLn i = vmax; i >= 10ll; i = i / 10ll) {
                ++iNumWidthPre;
            }
        }
        else {
            char const ch = mszTinyExprPre[err];
            mszTinyExprPre[err] = '\0';
            StringCchPrintfA(mszTEMsgPre, COUNTOF(mszTEMsgPre), teErrMsgPreFmt, pszPrefixNumPad, mszTinyExprPre);
            mszTinyExprPre[err] = ch;
        }
    }

    int iNumWidthPost = 1;
    if (bAppendNum)
    {
        std::intptr_t err = 0;
        pTinyExprPost = np3::tinyexpr::Expression::compile(mszTinyExprPost, vars, err);

        if (pTinyExprPost) {
            L = static_cast<double>(iStartLine + 1ll);
            I = 0.0;
            N = I + 1.0;
            DocLn vmin = d2lnc(pTinyExprPost.evaluate());
            DocLn vmax = vmin;
            for (DocLn ln = iStartLine + 2; ln <= iEndLine + 1; ++ln) {
                L = static_cast<double>(ln);
                I += 1.0;
                N += 1.0;
                DocLn const vres = d2lnc(pTinyExprPost.evaluate());
                if (vres < vmin)
                    vmin = vres;
                else if (vres > vmax)
                    vmax = vres;
            }
            if (vmin < 0ll) {
                ++iNumWidthPost; // signed
                vmin *= -1ll;
                if (vmax < 0ll)
                    vmax *= -1ll;
                vmax = std::max<DocLn>(vmax, vmin);
            }
            for (DocLn i = vmax; i >= 10ll; i = i / 10ll) {
                ++iNumWidthPost;
            }
        }
        else {
            char const ch = mszTinyExprPost[err];
            mszTinyExprPost[err] = '\0';
            StringCchPrintfA(mszTEMsgPost, COUNTOF(mszTEMsgPost), teErrMsgPostFmt, pszAppendNumPad, mszTinyExprPost);
            mszTinyExprPost[err] = ch;
        }
    }

    // --- generate numbering ---

    char tchFormatPre[32] = { '\0' };
    if (pTinyExprPre) {
#ifdef _WIN64
        StringCchPrintfA(tchFormatPre, COUNTOF(tchFormatPre), "%%%s%illi", pszPrefixNumPad, iNumWidthPre);
#else
        StringCchPrintfA(tchFormatPre, COUNTOF(tchFormatPre), "%%%s%ii", pszPrefixNumPad, iNumWidthPre);
#endif
    }
    char tchFormatPost[32] = { '\0' };
    if (pTinyExprPost) {
#ifdef _WIN64
        StringCchPrintfA(tchFormatPost, COUNTOF(tchFormatPost), "%%%s%illi", pszAppendNumPad, iNumWidthPost);
#else
        StringCchPrintfA(tchFormatPost, COUNTOF(tchFormatPost), "%%%s%ii", pszAppendNumPad, iNumWidthPost);
#endif
    }
    char mszInsert[(ENCLDATA_SIZE << 1) * 3] = { '\0' };

    DocPos prefixInsertLen = 0;

    for (DocLn iLine = iStartLine, count = 0; iLine <= iEndLine; ++iLine, ++count) {

        if (bHasPrefixPattern) {

            StringCchCopyA(mszInsert, COUNTOF(mszInsert), mszPrefix1);
            if (bPrefixNum) {
                DocLn iPrefixNum = iLine + 1ll;
                if (pTinyExprPre) {
                    L = static_cast<double>(iPrefixNum);
                    I = static_cast<double>(count);
                    N = I + 1.0;
                    iPrefixNum = d2lnc(pTinyExprPre.evaluate());
                    StringCchPrintfA(mszTEMsgPre, COUNTOF(mszTEMsgPre), tchFormatPre, iPrefixNum);
                }
                StringCchCatA(mszInsert, COUNTOF(mszInsert), mszTEMsgPre);
            }
            StringCchCatA(mszInsert, COUNTOF(mszInsert), mszPrefix2);

            DocPos const iPos = SciCall_PositionFromLine(iLine);
            SciCall_SetTargetRange(iPos, iPos);
            SciCall_ReplaceTarget(-1, mszInsert);
            if (iLine == iResetLine) {
                prefixInsertLen = StringCchLenA(mszInsert, COUNTOF(mszInsert));
            }
        }

        if (bHasAppendPattern) {

            StringCchCopyA(mszInsert, COUNTOF(mszInsert), mszAppend1);
            if (bAppendNum) {
                DocLn iAppendNum = iLine + 1ll;
                if (pTinyExprPost) {
                    L = static_cast<double>(iAppendNum);
                    I = static_cast<double>(count);
                    N = I + 1.0;
                    iAppendNum = d2lnc(pTinyExprPost.evaluate());
                    StringCchPrintfA(mszTEMsgPost, COUNTOF(mszTEMsgPost), tchFormatPost, iAppendNum);
                }
                StringCchCatA(mszInsert, COUNTOF(mszInsert), mszTEMsgPost);
            }
            StringCchCatA(mszInsert, COUNTOF(mszInsert), mszAppend2);

            DocPos const iPos = SciCall_GetLineEndPosition(iLine);
            SciCall_SetTargetRange(iPos, iPos);
            SciCall_ReplaceTarget(-1, mszInsert);
        }
    }

    pTinyExprPre = {};
    pTinyExprPost = {};

    // extend selection to start of first line
    // the above code is not required when last line has been excluded
    if (bSelEmpty) {
        DocPos const newPos = SciCall_PositionFromLine(iResetLine) + iResetOffset + prefixInsertLen;
        EditSetSelectionEx(newPos, newPos, -1, -1);
    }
    else {
        if (iResetPos < iAnchorPos) {
            EditSetSelectionEx(SciCall_PositionFromLine(iEndLine + 1), SciCall_PositionFromLine(iStartLine), -1, -1);
        } else {
            EditSetSelectionEx(SciCall_PositionFromLine(iStartLine), SciCall_PositionFromLine(iEndLine + 1), -1, -1);
        }
    }

}

void EditModifyLines(const PENCLOSESELDATA pEnclData) {
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iResetPos = SciCall_GetCurrentPos();
    DocPos const iAnchorPos = SciCall_GetAnchor();
    DocLn const iResetLine = SciCall_LineFromPosition(iResetPos);
    DocPos const iResetOffset = iResetPos - SciCall_PositionFromLine(iResetLine);

    UndoTransActionBegin();
    _EditModifyLinesImpl(pEnclData, iResetPos, iAnchorPos, iResetLine, iResetOffset);
    EndUndoTransAction();
}


//=============================================================================
//
//  EditIndentBlock()
//
void EditIndentBlock(HWND hwnd, int cmd, bool bFormatIndentation, bool bForceAll)
{
    bool const bLineIndent = (cmd == SCI_LINEINDENT) || (cmd == SCI_LINEDEDENT);

    if ((cmd != SCI_TAB) && (cmd != SCI_BACKTAB) && !bLineIndent) {
        SendMessage(hwnd, cmd, 0, 0);
        return;
    }
    if (!bForceAll && Sci_IsMultiOrRectangleSelection()) {
        SendMessage(hwnd, cmd, 0, 0);
        return;
    }

    UndoTransActionBegin()

    if (bForceAll) {
        SciCall_SelectAll();
    }

    DocPos const iCurPos = SciCall_GetCurrentPos();
    DocPos const iAnchorPos = SciCall_GetAnchor();

    DocLn const iCurLine = SciCall_LineFromPosition(iCurPos);
    DocLn const iAnchorLine = SciCall_LineFromPosition(iAnchorPos);
    bool const  bSingleLine = Sci_IsSelectionSingleLine();
    bool const  bCompleteLineSel = !SciCall_IsSelectionEmpty() && Sci_IsCompleteLineSelected();

    bFormatIndentation = bFormatIndentation || bCompleteLineSel;

    DocPos iDiffCurrent = 0;
    DocPos iDiffAnchor = 0;
    bool bFixStart = false;

    if (bSingleLine) {
        if (bFormatIndentation) {
            SciCall_VCHome();
            if (SciCall_PositionFromLine(iCurLine) == SciCall_GetCurrentPos()) {
                SciCall_VCHome();
            }
            iDiffCurrent = (iCurPos - SciCall_GetCurrentPos());
        }
    } else {
        iDiffCurrent = (SciCall_GetLineEndPosition(iCurLine) - iCurPos);
        iDiffAnchor = (SciCall_GetLineEndPosition(iAnchorLine) - iAnchorPos);
        if (iCurPos < iAnchorPos) {
            bFixStart = (SciCall_PositionFromLine(iCurLine) == SciCall_GetCurrentPos());
        } else {
            bFixStart = (SciCall_PositionFromLine(iAnchorLine) == SciCall_GetAnchor());
        }
    }

    if (bLineIndent) {
        // SCI_LINEINDENT/SCI_LINEDEDENT always operate on whole lines
        SendMessage(hwnd, cmd, 0, 0);
    } else if (cmd == SCI_TAB) {
        bool const bTabIndents = SciCall_GetTabIndents();
        SciCall_SetTabIndents(bFormatIndentation ? true : bTabIndents);
        SciCall_Tab();
        if (bFormatIndentation) {
            SciCall_SetTabIndents(bTabIndents);
        }
    } else { // SCI_BACKTAB
        bool const bBSpUnindents = SciCall_GetBackSpaceUnIndents();
        SciCall_SetBackSpaceUnIndents(bFormatIndentation ? true : bBSpUnindents);
        SciCall_BackTab();
        if (bFormatIndentation) {
            SciCall_SetBackSpaceUnIndents(bBSpUnindents);
        }
    }

    if (!bForceAll) {
        if (bSingleLine) {
            if (bFormatIndentation) {
                if (bCompleteLineSel) {
                    if (iCurPos < iAnchorPos) {
                        EditSetSelectionEx(SciCall_GetLineEndPosition(iCurLine), SciCall_PositionFromLine(iCurLine), -1, -1);
                    } else {
                        EditSetSelectionEx(SciCall_PositionFromLine(iCurLine), SciCall_GetLineEndPosition(iCurLine), -1, -1);
                    }
                }
                else {
                    EditSetSelectionEx(SciCall_GetCurrentPos() + iDiffCurrent + (iAnchorPos - iCurPos), SciCall_GetCurrentPos() + iDiffCurrent, -1, -1);
                }
            }
        } else { // on multiline indentation, anchor and current positions are moved to line begin resp. end
            if (bFixStart) {
                if (iCurPos < iAnchorPos) {
                    iDiffCurrent = SciCall_GetLineEndPosition(iCurLine) - SciCall_PositionFromLine(iCurLine);
                } else {
                    iDiffAnchor = SciCall_GetLineEndPosition(iAnchorLine) - SciCall_PositionFromLine(iAnchorLine);
                }
            }
            EditSetSelectionEx(SciCall_GetLineEndPosition(iAnchorLine) - iDiffAnchor, SciCall_GetLineEndPosition(iCurLine) - iDiffCurrent, -1, -1);
        }
    } else {
        Sci_ScrollChooseCaret();
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  _LineEndWithoutTrailingBlanks() - end position of a line's content w/o trailing blanks
//
static DocPos _LineEndWithoutTrailingBlanks(const DocPos iStartPos, const DocPos iEndPos)
{
    DocPos n = (iEndPos - iStartPos);
    if (n > 0) {
        const char* const pLine = SciCall_GetRangePointer(iStartPos, n); // valid until next doc modification
        while ((n > 0) && IsBlankCharA(pLine[n - 1])) {
            --n;
        }
    }
    return (iStartPos + n);
}


//=============================================================================
//
//  EditAlignText()
//
void EditAlignText(int nMode)
{
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos iCurPos = SciCall_GetCurrentPos();
    DocPos iAnchorPos = SciCall_GetAnchor();

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();

    DocLn const iLineStart = SciCall_LineFromPosition(iSelStart);
    DocLn const _lnend = SciCall_LineFromPosition(iSelEnd);
    DocLn const iLineEnd = (iSelEnd <= SciCall_PositionFromLine(_lnend)) ? (_lnend - 1) : _lnend;

    DocPos const iCurCol = SciCall_GetColumn(iCurPos);
    DocPos const iAnchorCol = SciCall_GetColumn(iAnchorPos);

    if (iLineEnd <= iLineStart) {
        return;
    }

    int iMinIndent = INT_MAX;
    DocPos iMaxLength = 0;

    for (DocLn iLine = iLineStart; iLine <= iLineEnd; iLine++) {

        DocPos iLineEndPos = SciCall_GetLineEndPosition(iLine);
        const DocPos iLineIndentPos = SciCall_GetLineIndentPosition(iLine);

        if (iLineIndentPos != iLineEndPos) {
            int const iIndentCol = SciCall_GetLineIndentation(iLine);
            DocPos const iLineStartPos = SciCall_PositionFromLine(iLine);
            iLineEndPos = _LineEndWithoutTrailingBlanks(iLineStartPos, iLineEndPos);
            const DocPos iEndCol = SciCall_GetColumn(iLineEndPos);

            iMinIndent = std::min<int>(iMinIndent, iIndentCol);
            iMaxLength = std::max<DocPos>(iMaxLength, iEndCol);
        }
    }

    size_t const iBufCount = (iMaxLength + 3) * 3;
    std::string newLine(iBufCount, '\0');
    std::wstring lineW(iBufCount, L'\0');
    std::wstring newLineW(iBufCount, L'\0');
    std::vector<PWCHAR> words(iBufCount, nullptr);
    char* const chNewLineBuf = newLine.data();
    WCHAR* const wchLineBuf = lineW.data();
    WCHAR* const wchNewLineBuf = newLineW.data();
    PWCHAR* const pWords = words.data();

    UndoTransActionBegin();

    for (DocLn iLine = iLineStart; iLine <= iLineEnd; iLine++) {
        DocPos const iStartPos = SciCall_PositionFromLine(iLine);
        DocPos const iEndPos = SciCall_GetLineEndPosition(iLine);
        DocPos const iIndentPos = SciCall_GetLineIndentPosition(iLine);

        if ((iIndentPos == iEndPos) && (iEndPos > 0)) {
            SciCall_SetTargetRange(iStartPos, iEndPos);
            Sci_ReplaceTargetTestChgHist(0, "");
        } else {
            int iWords = 0;
            int iWordsLength = 0;
            DocPos const cchLine = SciCall_LineLength(iLine);
            auto const cwch = static_cast<DocPos>(MultiByteToWideCharEx(Encoding_SciCP, 0,
                                SciCall_GetRangePointer(iStartPos, cchLine),
                                cchLine, wchLineBuf, iBufCount));
            wchLineBuf[cwch] = L'\0';
            StrTrim(wchLineBuf, L"\r\n\t ");

            WCHAR* p = wchLineBuf;
            while (*p) {
                if ((*p != L' ') && (*p != L'\t')) {
                    pWords[iWords++] = p++;
                    iWordsLength++;
                    while (*p && (*p != L' ') && (*p != L'\t')) {
                        p++;
                        iWordsLength++;
                    }
                } else {
                    *p++ = L'\0';
                }
            }

            if (iWords > 0) {

                if (nMode == ALIGN_JUSTIFY || nMode == ALIGN_JUSTIFY_EX) {

                    bool bNextLineIsBlank = false;
                    if (nMode == ALIGN_JUSTIFY_EX) {
                        if (SciCall_GetLineCount() <= iLine + 1) {
                            bNextLineIsBlank = true;
                        } else {
                            DocPos const iLineEndPos = SciCall_GetLineEndPosition(iLine + 1);
                            DocPos const iLineIndentPos = SciCall_GetLineIndentPosition(iLine + 1);
                            if (iLineIndentPos == iLineEndPos) {
                                bNextLineIsBlank = true;
                            }
                        }
                    }

                    if (iWords > 1 && iWordsLength >= 2 &&
                            ((nMode != ALIGN_JUSTIFY_EX || !bNextLineIsBlank || iLineStart == iLineEnd) ||
                             (bNextLineIsBlank && iWordsLength > (iMaxLength - iMinIndent) * 0.75))) {
                        int const iGaps = iWords - 1;
                        DocPos const iSpacesPerGap = (iMaxLength - iMinIndent - iWordsLength) / iGaps;
                        DocPos const iExtraSpaces = (iMaxLength - iMinIndent - iWordsLength) % iGaps;

                        DocPos const length = iMaxLength * 3;
                        StringCchCopy(wchNewLineBuf, iBufCount, pWords[0]);
                        p = StrEndW(wchNewLineBuf, iBufCount);

                        for (int i = 1; i < iWords; i++) {
                            for (int j = 0; j < iSpacesPerGap; j++) {
                                *p++ = L' ';
                                *p = 0;
                            }
                            if (i > iGaps - iExtraSpaces) {
                                *p++ = L' ';
                                *p = 0;
                            }
                            StringCchCat(p, (length - StringCchLenW(wchNewLineBuf, iBufCount)), pWords[i]);
                            p = StrEndW(p, 0);
                        }
                    } else {
                        StringCchCopy(wchNewLineBuf, iBufCount, pWords[0]);
                        p = StrEndW(wchNewLineBuf, iBufCount);

                        for (int i = 1; i < iWords; i++) {
                            *p++ = L' ';
                            *p = 0;
                            StringCchCat(p, (iBufCount - StringCchLenW(wchNewLineBuf, iBufCount)), pWords[i]);
                            p = StrEndW(p, 0);
                        }
                    }

                    ptrdiff_t const cch = WideCharToMultiByteEx(Encoding_SciCP, 0, wchNewLineBuf, -1, chNewLineBuf, static_cast<int>(iBufCount), nullptr, nullptr) - 1;

                    if (cch >= 0) {
                        SciCall_SetTargetRange(SciCall_PositionFromLine(iLine), SciCall_GetLineEndPosition(iLine));
                        Sci_ReplaceTargetTestChgHist(cch, chNewLineBuf);
                        SciCall_SetLineIndentation(iLine, iMinIndent);
                    }
                } else {
                    chNewLineBuf[0] = '\0';
                    wchNewLineBuf[0] = L'\0';
                    p = wchNewLineBuf;

                    DocPos const iExtraSpaces = iMaxLength - iMinIndent - iWordsLength - iWords + 1;
                    if (nMode == ALIGN_RIGHT) {
                        for (int i = 0; i < iExtraSpaces; i++) {
                            *p++ = L' ';
                        }
                        *p = 0;
                    }

                    DocPos iOddSpaces = iExtraSpaces % 2;
                    if (nMode == ALIGN_CENTER) {
                        for (int i = 1; i < iExtraSpaces - iOddSpaces; i += 2) {
                            *p++ = L' ';
                        }
                        *p = 0;
                    }
                    for (int i = 0; i < iWords; i++) {
                        StringCchCat(p, (iBufCount - StringCchLenW(wchNewLineBuf, iBufCount)), pWords[i]);
                        if (i < iWords - 1) {
                            StringCchCat(p, (iBufCount - StringCchLenW(wchNewLineBuf, iBufCount)), L" ");
                        }
                        if (nMode == ALIGN_CENTER && iWords > 1 && iOddSpaces > 0 && i + 1 >= iWords / 2) {
                            StringCchCat(p, (iBufCount - StringCchLenW(wchNewLineBuf, iBufCount)), L" ");
                            iOddSpaces--;
                        }
                        p = StrEndW(p, 0);
                    }

                    ptrdiff_t const cch = WideCharToMultiByteEx(Encoding_SciCP, 0, wchNewLineBuf, -1,
                                          chNewLineBuf, iBufCount, nullptr, nullptr) - 1;

                    if (cch >= 0) {
                        DocPos iPos = 0;
                        if (nMode == ALIGN_RIGHT || nMode == ALIGN_CENTER) {
                            SciCall_SetLineIndentation(iLine, iMinIndent);
                            iPos = SciCall_GetLineIndentPosition(iLine);
                        } else {
                            iPos = SciCall_PositionFromLine(iLine);
                        }
                        SciCall_SetTargetRange(iPos, SciCall_GetLineEndPosition(iLine));
                        Sci_ReplaceTargetTestChgHist(cch, chNewLineBuf);

                        if (nMode == ALIGN_LEFT) {
                            SciCall_SetLineIndentation(iLine, iMinIndent);
                        }
                    }
                }
            }
        }
    }

    if (iAnchorPos > iCurPos) {
        iCurPos = SciCall_FindColumn(iLineStart, iCurCol);
        iAnchorPos = SciCall_FindColumn(_lnend, iAnchorCol);
    } else {
        iAnchorPos = SciCall_FindColumn(iLineStart, iAnchorCol);
        iCurPos = SciCall_FindColumn(_lnend, iCurCol);
    }
    EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);

    EndUndoTransAction();

}



//=============================================================================
//
//  EditEncloseSelection()
//
void EditEncloseSelection(LPCWSTR pszOpen, LPCWSTR pszClose) {

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    char  mszOpen[ENCLDATA_SIZE * 3] = { '\0' };
    char mszClose[ENCLDATA_SIZE * 3] = { '\0' };

    bool const bStraightSel = (SciCall_GetCurrentPos() >= SciCall_GetAnchor());
    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();

    if (StrIsNotEmpty(pszOpen)) {
        WideCharToMultiByteEx(Encoding_SciCP, 0, pszOpen, -1, mszOpen, COUNTOF(mszOpen), nullptr, nullptr);
    }
    if (StrIsNotEmpty(pszClose)) {
        WideCharToMultiByteEx(Encoding_SciCP, 0, pszClose, -1, mszClose, COUNTOF(mszClose), nullptr, nullptr);
    }
    auto const iLenOpen = static_cast<DocPos>(StringCchLenA(mszOpen, COUNTOF(mszOpen)));
    auto const iLenClose = static_cast<DocPos>(StringCchLenA(mszClose, COUNTOF(mszClose)));

    UndoTransActionBegin();

    if (iLenOpen > 0) {
        SciCall_SetTargetRange(iSelStart, iSelStart);
        SciCall_ReplaceTarget(-1, mszOpen);
    }

    if (iLenClose > 0) {
        DocPos const iPos = iSelEnd + iLenOpen;
        SciCall_SetTargetRange(iPos, iPos);
        SciCall_ReplaceTarget(-1, mszClose);
    }

    // Move selection
    Sci_SetStreamSelection(iSelStart + iLenOpen, iSelEnd + iLenOpen, bStraightSel);

    EndUndoTransAction();

}


//=============================================================================
//
//  EditToggleLineCommentsSimple()
//
void EditToggleLineCommentsSimple(LPCWSTR pwszComment, bool bInsertAtStart, LnCmtMode_t mode) {

    bool const bStraightSel = SciCall_GetAnchor() <= SciCall_GetCurrentPos();

    DocPos const iSelStart = Sci_GetSelectionStartEx();
    DocPos const iSelEnd = Sci_GetSelectionEndEx();

    //const DocPos iSelBegCol = SciCall_GetColumn(iSelStart);

    char mszPrefix[32 * 3] = { '\0' };
    char mszComment[96 * 3] = { '\0' };

    if (StrIsNotEmpty(pwszComment)) {
        char mszPostfix[64 * 3] = { '\0' };
        WideCharToMultiByte(Encoding_SciCP, 0, pwszComment, -1, mszPrefix, COUNTOF(mszPrefix), nullptr, nullptr);
        StringCchCopyA(mszComment, COUNTOF(mszComment), mszPrefix);
        if (StrIsNotEmpty(Settings2.LineCommentPostfixStrg)) {
            WideCharToMultiByte(Encoding_SciCP, 0, Settings2.LineCommentPostfixStrg, -1, mszPostfix, COUNTOF(mszPostfix), nullptr, nullptr);
            StringCchCatA(mszComment, COUNTOF(mszComment), mszPostfix);
        }
    }
    auto const cchPrefix = static_cast<DocPos>(StringCchLenA(mszPrefix, COUNTOF(mszPrefix)));
    auto const cchComment = static_cast<DocPos>(StringCchLenA(mszComment, COUNTOF(mszComment)));

    if (cchComment == 0) {
        return;
    }

    const DocLn iLineStart = SciCall_LineFromPosition(iSelStart);
    DocLn iLineEnd = SciCall_LineFromPosition(iSelEnd);

    if (!Sci_IsMultiOrRectangleSelection()) {
        // don't consider (last) line where caret is before 1st column
        if (iSelEnd <= SciCall_PositionFromLine(iLineEnd)) {
            if ((iLineEnd - iLineStart) >= 1) { // except it is the only one
                --iLineEnd;
            }
        }
    }

    DocPos iCommentCol = 0;

    if (!bInsertAtStart) {
        iCommentCol = static_cast<DocPos>(INT_MAX);
        for (DocLn iLine = iLineStart; iLine <= iLineEnd; iLine++) {
            const DocPos iLineEndPos = SciCall_GetLineEndPosition(iLine);
            const DocPos iLineIndentPos = SciCall_GetLineIndentPosition(iLine);
            if (iLineIndentPos != iLineEndPos) {
                const DocPos iIndentColumn = SciCall_GetColumn(iLineIndentPos);
                iCommentCol = std::min<DocPos>(iCommentCol, iIndentColumn);
            }
        }
    }

    DocPos iSelStartOffset = 0;
    DocPos iSelEndOffset = 0;

    UndoTransActionBegin();

    for (DocLn iLine = iLineStart; iLine <= iLineEnd; ++iLine) {

        DocPos const iIndentPos = SciCall_GetLineIndentPosition(iLine);

        if (iIndentPos == SciCall_GetLineEndPosition(iLine)) {
            // don't set comment char on "empty" (white-space only) lines
            //~iAction = LNC_ADD;
            continue;
        }

        const char* tchBuf = SciCall_GetRangePointer(iIndentPos, cchComment + 1);
        bool const bHasLnCmnt = IsSameCharSequence(tchBuf, mszComment, cchComment);
        bool const  bHasPrefix = IsSameCharSequence(tchBuf, mszPrefix, static_cast<int>(cchPrefix));
        LnCmtMode_t const iAction = (mode == LnCmtMode_t::LNC_TOGGLE) ? ((bHasLnCmnt || bHasPrefix) ? LnCmtMode_t::LNC_REMOVE : LnCmtMode_t::LNC_ADD) : mode;

        switch (iAction) {
        case LnCmtMode_t::LNC_ADD: {
            DocPos const iPos = SciCall_FindColumn(iLine, iCommentCol);
            SciCall_InsertText(iPos, mszComment);
            if (iLine == iLineStart) {
                iSelStartOffset += (iSelStart <= iPos) ? 0 : cchComment;
            }
            DocPos const movedSelEnd = iSelEnd + iSelEndOffset;
            iSelEndOffset += (movedSelEnd <= iPos) ? 0 : cchComment;
        }
        break;

        case LnCmtMode_t::LNC_REMOVE: {
            if (bHasLnCmnt || bHasPrefix) {
                // remove comment chars (incl. Postfix)
                DocPos const cch = bHasLnCmnt ? cchComment : cchPrefix;
                DocPos const iSelPos = iIndentPos + cch;
                SciCall_SetTargetRange(iIndentPos, iSelPos);
                Sci_ReplaceTargetTestChgHist(0, "");
                if (iLine == iLineStart) {
                    iSelStartOffset -= (iSelStart <= iIndentPos) ? 0 : (iSelStart < iSelPos) ? (iSelStart - iIndentPos)
                                                                                             : cch;
                }
                DocPos const movedSelEnd = iSelEnd + iSelEndOffset;
                iSelEndOffset -= (movedSelEnd < iIndentPos) ? 0 : (movedSelEnd < iSelPos) ? (movedSelEnd - iIndentPos)
                                                                                          : cch;
            }
        }
        break;

        default:
        case LnCmtMode_t::LNC_TOGGLE:
            break;
        }
    }

    Sci_SetStreamSelection(iSelStart + iSelStartOffset, iSelEnd + iSelEndOffset, bStraightSel);

    EndUndoTransAction();
}


//=============================================================================
//
//  EditToggleLineCommentsExtended()
//
void EditToggleLineCommentsExtended(LPCWSTR pwszComment, bool bInsertAtStart)
{
    DocPos const iSelStart = Sci_GetSelectionStartEx();
    DocPos const iSelEnd = Sci_GetSelectionEndEx();

    char mszComment[96 * 3] = { '\0' };
    if (StrIsNotEmpty(pwszComment)) {
        WideCharToMultiByteEx(Encoding_SciCP, 0, pwszComment, -1, mszComment, COUNTOF(mszComment), nullptr, nullptr);
        char mszPostfix[64 * 3] = { '\0' };
        if (StrIsNotEmpty(Settings2.LineCommentPostfixStrg)) {
            WideCharToMultiByteEx(Encoding_SciCP, 0, Settings2.LineCommentPostfixStrg, -1, mszPostfix, COUNTOF(mszPostfix), nullptr, nullptr);
            StringCchCatA(mszComment, COUNTOF(mszComment), mszPostfix);
        }
    }
    auto const cchComment = static_cast<DocPos>(StringCchLenA(mszComment, COUNTOF(mszComment)));

    if (cchComment == 0) {
        return;
    }

    const DocLn iLineStart = SciCall_LineFromPosition(iSelStart);
    DocLn iLineEnd = SciCall_LineFromPosition(iSelEnd);

    if (!Sci_IsMultiOrRectangleSelection()) {
        // don't consider (last) line where caret is before 1st column
        if (iSelEnd <= SciCall_PositionFromLine(iLineEnd)) {
            if ((iLineEnd - iLineStart) >= 1) { // except it is the only one
                --iLineEnd;
            }
        }
    }

    DocPos iCommentCol = 0;

    if (!bInsertAtStart) {
        iCommentCol = static_cast<DocPos>(INT_MAX);
        for (DocLn iLine = iLineStart; iLine <= iLineEnd; iLine++) {
            const DocPos iLineEndPos = SciCall_GetLineEndPosition(iLine);
            const DocPos iLineIndentPos = SciCall_GetLineIndentPosition(iLine);
            if (iLineIndentPos != iLineEndPos) {
                const DocPos iIndentColumn = SciCall_GetColumn(iLineIndentPos);
                iCommentCol = std::min<DocPos>(iCommentCol, iIndentColumn);
            }
        }
    }

    // at most one position per line
    std::vector<DocPos> sel_positions;
    sel_positions.reserve(static_cast<size_t>(iLineEnd - iLineStart + 1));

    UndoTransActionBegin();

    int iAction = 0;
    bool const bKeepActionOf1stLine = true;

    for (DocLn iLine = iLineStart; iLine <= iLineEnd; ++iLine) {

        if (!bKeepActionOf1stLine) {
            iAction = 0;
        }

        DocPos const iIndentPos = SciCall_GetLineIndentPosition(iLine);

        if (iIndentPos == SciCall_GetLineEndPosition(iLine)) {
            // don't set comment char on "empty" (white-space only) lines
            //~iAction = 1;
            continue;
        }

        const char* tchBuf = SciCall_GetRangePointer(iIndentPos, cchComment + 1);
        if (IsSameCharSequence(tchBuf, mszComment, cchComment)) {
            // remove comment chars
            DocPos const iSelPos = iIndentPos + cchComment;
            switch (iAction) {
            case 0:
                iAction = 2;
                [[fallthrough]];
            case 2:
                SciCall_SetTargetRange(iIndentPos, iSelPos);
                Sci_ReplaceTargetTestChgHist(0, "");
                sel_positions.push_back(iIndentPos);
                break;
            case 1:
                sel_positions.push_back(iSelPos);
                break;
            }
        } else {
            // set comment chars at indent pos
            switch (iAction) {
            case 0:
                iAction = 1;
                [[fallthrough]];
            case 1: {
                DocPos const iPos = SciCall_FindColumn(iLine, iCommentCol);
                SciCall_InsertText(iPos, mszComment);
                DocPos const iSelPos = iIndentPos + cchComment;
                sel_positions.push_back(iSelPos);
            }
            break;
            case 2:
                break;
            }
        }
    }

    for (size_t i = 0; i < sel_positions.size(); ++i) {
        if (i == 0) {
            SciCall_SetSelection(sel_positions[i], sel_positions[i]);
        } else {
            SciCall_AddSelection(sel_positions[i], sel_positions[i]);
        }
    }

    EndUndoTransAction();
    
}


//=============================================================================
//
//  _AppendSpaces()
//
static DocPos _AppendSpaces(HWND hwnd, DocLn iLineStart, DocLn iLineEnd, DocPos iMaxColumn, bool bSkipEmpty)
{
    UNREFERENCED_PARAMETER(hwnd);

    DocPos      spcCount = 0;

    std::string const padStr(static_cast<size_t>(iMaxColumn), ' ');

    for (DocLn iLine = iLineStart; iLine <= iLineEnd; ++iLine) {

        // insertion position is at end of line
        const DocPos iPos = SciCall_GetLineEndPosition(iLine);
        const DocPos iCol = SciCall_GetColumn(iPos);

        if (iCol >= iMaxColumn) {
            continue;
        }
        if (bSkipEmpty && (iPos <= SciCall_PositionFromLine(iLine))) {
            continue;
        }

        const DocPos iPadLen = (iMaxColumn - iCol);

        SciCall_SetTargetRange(iPos, iPos);
        SciCall_ReplaceTarget(iPadLen, padStr.c_str()); // pad

        spcCount += iPadLen;
    }

    return spcCount;
}

//=============================================================================
//
//  EditPadWithSpaces()
//
void EditPadWithSpaces(HWND hwnd, bool bSkipEmpty) {

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    //~UndoTransActionBegin();  // outside defined

    if (Sci_IsMultiOrRectangleSelection()) {

        DocPos const selAnchorMainPos = SciCall_GetRectangularSelectionAnchor();
        DocPos const selCaretMainPos = SciCall_GetRectangularSelectionCaret();

        DocPos const iAnchorColumn = SciCall_GetColumn(SciCall_GetSelectionNAnchor(0)) + SciCall_GetSelectionNAnchorVirtualSpace(0);
        DocPos const iCaretColumn = SciCall_GetColumn(SciCall_GetSelectionNCaret(0)) + SciCall_GetSelectionNCaretVirtualSpace(0);
        bool const bSelLeft2Right = (iAnchorColumn <= iCaretColumn);

        DocLn const iRcAnchorLine = SciCall_LineFromPosition(selAnchorMainPos);
        DocLn const iRcCaretLine = SciCall_LineFromPosition(selCaretMainPos);
        DocLn const iLineCount = abs_p(iRcCaretLine - iRcAnchorLine) + 1;

        // lots of spaces
        DocPos const spBufSize = std::max<DocPos>(iAnchorColumn, iCaretColumn);
        std::vector<char> spaces(static_cast<size_t>(spBufSize) + 1, ' ');
        spaces[static_cast<size_t>(spBufSize)] = '\0';
        char* const pSpaceBuffer = spaces.data();

        std::vector<DocPos> vspA(static_cast<size_t>(iLineCount));
        std::vector<DocPos> vspC(static_cast<size_t>(iLineCount));
        DocPos* const pVspAVec = vspA.data();
        DocPos* const pVspCVec = vspC.data();

        for (DocLn i = 0; i < iLineCount; ++i) {
            pVspAVec[i] = SciCall_GetSelectionNAnchorVirtualSpace(i);
            pVspCVec[i] = SciCall_GetSelectionNCaretVirtualSpace(i);
        }

        DocPos i = 0;
        DocPos iSpcCount = 0;
        DocLn const iLnIncr = (iRcAnchorLine <= iRcCaretLine) ? (static_cast<DocLn>(+1)) : (static_cast<DocLn>(-1));
        DocLn iLine = iRcAnchorLine - iLnIncr;
        do {
            iLine += iLnIncr;
            DocPos const iInsPos = SciCall_GetLineEndPosition(iLine);
            DocPos const cntVSp = bSelLeft2Right ? pVspCVec[i++] : pVspAVec[i++];
            bool const bSkip = (bSkipEmpty && (iInsPos <= SciCall_PositionFromLine(iLine)));

            if ((cntVSp > 0) && !bSkip) {
                pSpaceBuffer[cntVSp] = '\0';
                SciCall_InsertText(iInsPos, pSpaceBuffer);
                pSpaceBuffer[cntVSp] = ' ';
                iSpcCount += cntVSp;
            }
        } while ((iLine != iRcCaretLine) && (i < iLineCount));

        if (iRcAnchorLine <= iRcCaretLine) {
            if (bSelLeft2Right) {
                EditSetSelectionEx(selAnchorMainPos + pVspAVec[0], selCaretMainPos + iSpcCount, 0, 0);
            } else {
                EditSetSelectionEx(selAnchorMainPos + pVspAVec[0], selCaretMainPos + pVspCVec[iLineCount - 1] + iSpcCount - pVspAVec[iLineCount - 1], 0, 0);
            }
        } else {
            if (bSelLeft2Right) {
                EditSetSelectionEx(selAnchorMainPos + pVspAVec[0] + iSpcCount - pVspCVec[0], selCaretMainPos + pVspCVec[iLineCount - 1], 0, 0);
            } else {
                EditSetSelectionEx(selAnchorMainPos + iSpcCount, selCaretMainPos + pVspCVec[iLineCount - 1], 0, 0);
            }
        }
    } else { // SC_SEL_LINES | SC_SEL_STREAM

        const DocPos iCurPos = SciCall_GetCurrentPos();
        const DocPos iAnchorPos = SciCall_GetAnchor();

        const DocPos iSelStart = SciCall_GetSelectionStart();
        const DocPos iSelEnd = SciCall_GetSelectionEnd();

        DocLn const iStartLine = SciCall_LineFromPosition(iSelStart);
        DocLn iEndLine = SciCall_LineFromPosition(iSelEnd);
        if (iSelEnd < SciCall_GetLineEndPosition(iEndLine)) {
            --iEndLine;
        }
        if (iStartLine < iEndLine) {
            DocPos iMaxColumn = 0;
            for (DocLn iLine = iStartLine; iLine <= iEndLine; ++iLine) {
                iMaxColumn = std::max<DocPos>(iMaxColumn, SciCall_GetColumn(SciCall_GetLineEndPosition(iLine)));
            }
            if (iMaxColumn > 0) {
                const DocPos iSpcCount = _AppendSpaces(hwnd, iStartLine, iEndLine, iMaxColumn, bSkipEmpty);
                if (iCurPos < iAnchorPos) {
                    EditSetSelectionEx(iAnchorPos + iSpcCount, iCurPos, -1, -1);
                } else {
                    EditSetSelectionEx(iAnchorPos, iCurPos + iSpcCount, -1, -1);
                }
            }
        }
    }

    //~EndUndoTransAction();
}


//=============================================================================
//
//  EditStripFirstCharacter()
//
void EditStripFirstCharacter(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocLn const  iLineStart = SciCall_LineFromPosition(iSelStart);
    DocLn const  iLineEnd = SciCall_LineFromPosition(iSelEnd);

    UndoTransActionBegin();

    if (SciCall_IsSelectionRectangle()) {
        const DocPos selAnchorMainPos = SciCall_GetRectangularSelectionAnchor();
        const DocPos selCaretMainPos = SciCall_GetRectangularSelectionCaret();
        const DocPos vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
        const DocPos vSpcCaretMainPos = SciCall_GetRectangularSelectionCaretVirtualSpace();

        DocPos      const iMaxLineLen = Sci_GetRangeMaxLineLength(iLineStart, iLineEnd);
        char* const lineBuffer = static_cast<char*>(AllocMem(iMaxLineLen + 1, HEAP_ZERO_MEMORY));
        DocPos      remCount = 0;
        if (lineBuffer) {
            DocPosU const selCount = SciCall_GetSelections();
            for (DocPosU s = 0; s < selCount; ++s) {
                DocPos const selTargetStart = SciCall_GetSelectionNStart(s);
                DocPos const selTargetEnd = SciCall_GetSelectionNEnd(s);
                DocPos const nextPos = SciCall_PositionAfter(selTargetStart);
                DocPos const len = (selTargetEnd - nextPos);
                if (len > 0) {
                    StringCchCopyNA(lineBuffer, SizeOfMem(lineBuffer), SciCall_GetRangePointer(nextPos, len + 1), len);
                    SciCall_SetTargetRange(selTargetStart, selTargetEnd);
                    Sci_ReplaceTargetTestChgHist(len, lineBuffer);
                    remCount += (nextPos - selTargetStart);
                }
            } // for()
            FreeMem(lineBuffer);
        }

        SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
        if (vSpcAnchorMainPos > 0) {
            SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
        }

        SciCall_SetRectangularSelectionCaret(selCaretMainPos - remCount);
        if (vSpcCaretMainPos > 0) {
            SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
        }
    }
    else if (Sci_IsMultiSelection()) {
        EditSetCaretToSelectionStart();
        SciCall_CharLeft();  // -> thin multi-selection at begin
        SciCall_CharRight(); // -> no SCI_DEL, so use SCI_DELBACK:
        SciCall_DeleteBack();
    }
    else { // SC_SEL_LINES | SC_SEL_STREAM
        for (DocLn iLine = iLineStart; iLine <= iLineEnd; ++iLine) {
            const DocPos iPos = SciCall_PositionFromLine(iLine);
            if (iPos < SciCall_GetLineEndPosition(iLine)) {
                SciCall_SetTargetRange(iPos, SciCall_PositionAfter(iPos));
                Sci_ReplaceTargetTestChgHist(0, "");
            }
        }
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  EditStripLastCharacter()
//
void EditStripLastCharacter(HWND hwnd, bool bIgnoreSelection, bool bTrailingBlanksOnly)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (SciCall_IsSelectionEmpty() && !(bIgnoreSelection || bTrailingBlanksOnly)) {
        return;
    }

    DocPos const iSelStart = (SciCall_IsSelectionEmpty() || bIgnoreSelection) ? 0 : SciCall_GetSelectionStart();
    DocPos const iSelEnd = (SciCall_IsSelectionEmpty() || bIgnoreSelection) ? Sci_GetDocEndPosition() : SciCall_GetSelectionEnd();
    DocLn const iLineStart = SciCall_LineFromPosition(iSelStart);
    DocLn const iLineEnd = SciCall_LineFromPosition(iSelEnd);

    UndoTransActionBegin();

    if (Sci_IsMultiOrRectangleSelection() && !bIgnoreSelection) {
        if (SciCall_IsSelectionEmpty()) {
            SciCall_Clear();
        } else {
            const DocPos selAnchorMainPos = SciCall_GetRectangularSelectionAnchor();
            const DocPos selCaretMainPos = SciCall_GetRectangularSelectionCaret();
            const DocPos vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
            const DocPos vSpcCaretMainPos = SciCall_GetRectangularSelectionCaretVirtualSpace();

            DocPos const iMaxLineLen = Sci_GetRangeMaxLineLength(iLineStart, iLineEnd);
            char* const lineBuffer = static_cast<char*>(AllocMem(iMaxLineLen + 1, HEAP_ZERO_MEMORY));
            DocPos remCount = 0;
            if (lineBuffer) {
                const DocPosU selCount = SciCall_GetSelections();
                for (DocPosU s = 0; s < selCount; ++s) {
                    DocPos const selTargetStart = SciCall_GetSelectionNStart(s);
                    DocPos const selTargetEnd = SciCall_GetSelectionNEnd(s);

                    DocPos diff = 0;
                    DocPos len = 0;
                    if (bTrailingBlanksOnly) {
                        len = (selTargetEnd - selTargetStart);
                        if (len > 0) {
                            StringCchCopyNA(lineBuffer, SizeOfMem(lineBuffer), SciCall_GetRangePointer(selTargetStart, len + 1), len);
                            auto end = static_cast<DocPos>(strcspn(lineBuffer, "\r\n"));
                            DocPos i = end;
                            while (--i >= 0) {
                                const char ch = lineBuffer[i];
                                if (IsBlankCharA(ch)) {
                                    lineBuffer[i] = '\0';
                                } else {
                                    break;
                                }
                            }
                            while (end < len) {
                                lineBuffer[++i] = lineBuffer[end++];  // add "\r\n" if any
                            }
                            diff = len - (++i);
                            if (diff > 0) {
                                SciCall_SetTargetRange(selTargetStart, selTargetEnd);
                                Sci_ReplaceTargetTestChgHist(-1, lineBuffer);
                            }
                        }
                    } else {
                        DocPos const prevPos = SciCall_PositionBefore(selTargetEnd);
                        diff = (selTargetEnd - prevPos);
                        len = (prevPos - selTargetStart);
                        if (len > 0) {
                            StringCchCopyNA(lineBuffer, iMaxLineLen, SciCall_GetRangePointer(selTargetStart, len + 1), len);
                            SciCall_SetTargetRange(selTargetStart, selTargetEnd);
                            Sci_ReplaceTargetTestChgHist(len, lineBuffer);
                        }
                    }
                    remCount += diff;
                } // for()
                FreeMem(lineBuffer);
            }

            SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
            if (vSpcAnchorMainPos > 0) {
                SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
            }

            SciCall_SetRectangularSelectionCaret(selCaretMainPos - remCount);
            if (vSpcCaretMainPos > 0) {
                SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
            }
        }
    } else { // SC_SEL_LINES | SC_SEL_STREAM
        for (DocLn iLine = iLineStart; iLine <= iLineEnd; ++iLine) {
            DocPos const iStartPos = SciCall_PositionFromLine(iLine);
            DocPos const iEndPos = SciCall_GetLineEndPosition(iLine);

            if (bTrailingBlanksOnly) {
                DocPos const iTrimPos = _LineEndWithoutTrailingBlanks(iStartPos, iEndPos);
                if (iTrimPos < iEndPos) {
                    SciCall_SetTargetRange(iTrimPos, iEndPos);
                    Sci_ReplaceTargetTestChgHist(0, "");
                }
            } else { // any char at line end
                if (iStartPos < iEndPos) {
                    SciCall_SetTargetRange(SciCall_PositionBefore(iEndPos), iEndPos);
                    Sci_ReplaceTargetTestChgHist(0, "");
                }

            }
        }
    }

    EndUndoTransAction();
    
}


//=============================================================================
//
//  EditHasTrailingBlanks()
//
bool EditHasTrailingBlanks()
{
    DocLn const iLineCount = SciCall_GetLineCount();
    for (DocLn iLine = 0; iLine < iLineCount; ++iLine) {
        DocPos const iStartPos = SciCall_PositionFromLine(iLine);
        DocPos const iEndPos = SciCall_GetLineEndPosition(iLine);
        if (iEndPos > iStartPos) {
            char const ch = SciCall_GetCharAt(iEndPos - 1);
            if (IsBlankCharA(ch)) {
                return true;
            }
        }
    }
    return false;
}


//=============================================================================
//
//  EditCompressBlanks()
//
void EditCompressBlanks()
{
    const bool bIsSelEmpty = SciCall_IsSelectionEmpty();

    const DocPos iSelStartPos = SciCall_GetSelectionStart();
    const DocPos iSelEndPos = SciCall_GetSelectionEnd();
    const DocLn iLineStart = SciCall_LineFromPosition(iSelStartPos);
    const DocLn iLineEnd = SciCall_LineFromPosition(iSelEndPos);

    if (SciCall_IsSelectionRectangle()) {

        if (bIsSelEmpty) {
            return;
        }

        const DocPos selAnchorMainPos = SciCall_GetRectangularSelectionAnchor();
        const DocPos selCaretMainPos = SciCall_GetRectangularSelectionCaret();
        const DocPos vSpcAnchorMainPos = SciCall_GetRectangularSelectionAnchorVirtualSpace();
        const DocPos vSpcCaretMainPos = SciCall_GetRectangularSelectionCaretVirtualSpace();

        UndoTransActionBegin();

        DocPos const iMaxLineLen = Sci_GetRangeMaxLineLength(iLineStart, iLineEnd);
        char* lineBuffer = static_cast<char*>(AllocMem(iMaxLineLen + 1, HEAP_ZERO_MEMORY));
        DocPos remCount = 0;
        if (lineBuffer) {
            const DocPosU selCount = SciCall_GetSelections();
            for (DocPosU s = 0; s < selCount; ++s) {
                const DocPos selCaretPos = SciCall_GetSelectionNCaret(s);
                const DocPos selAnchorPos = SciCall_GetSelectionNAnchor(s);
                //const DocPos vSpcCaretPos = SciCall_GetSelectionNCaretVirtualSpace(s);
                //const DocPos vSpcAnchorPos = SciCall_GetSelectionNAnchorVirtualSpace(s);

                const DocPos selTargetStart = (selAnchorPos < selCaretPos) ? selAnchorPos : selCaretPos;
                const DocPos selTargetEnd = (selAnchorPos < selCaretPos) ? selCaretPos : selAnchorPos;
                //const DocPos vSpcLength = (selAnchorPos < selCaretPos) ? (vSpcCaretPos - vSpcAnchorPos) : (vSpcAnchorPos - vSpcCaretPos);

                DocPos diff = 0;
                DocPos const len = (selTargetEnd - selTargetStart);
                if (len >= 0) {
                    char const* pText = SciCall_GetRangePointer(selTargetStart, len + 1);
                    const char* pEnd = (pText + len);
                    DocPos i = 0;
                    while (pText < pEnd) {
                        const char ch = *pText++;
                        if (IsBlankCharA(ch)) {
                            lineBuffer[i++] = ' ';
                            while (IsBlankCharA(*pText)) {
                                ++pText;
                            }
                        } else {
                            lineBuffer[i++] = ch;
                        }
                    }
                    lineBuffer[i] = '\0';
                    diff = len - i;
                    SciCall_SetTargetRange(selTargetStart, selTargetEnd);
                    Sci_ReplaceTargetTestChgHist(-1, lineBuffer);
                }
                remCount += diff;
            } // for()
            FreeMem(lineBuffer);
        }

        SciCall_SetRectangularSelectionAnchor(selAnchorMainPos);
        if (vSpcAnchorMainPos > 0) {
            SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchorMainPos);
        }
        SciCall_SetRectangularSelectionCaret(selCaretMainPos - remCount);
        if (vSpcCaretMainPos > 0) {
            SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCaretMainPos);
        }

        EndUndoTransAction();

    } else if (Sci_IsMultiSelection()) {
        // @@@ not implemented
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELMULTI);
    } else { // SC_SEL_LINES | SC_SEL_STREAM
        const DocPos iCurPos = SciCall_GetCurrentPos();
        const DocPos iAnchorPos = SciCall_GetAnchor();
        const DocPos iSelLength = (iSelEndPos - iSelStartPos);

        bool bIsLineStart = true;
        bool bIsLineEnd = true;

        const char* pszIn = nullptr;
        DocPos cch = 0;
        if (bIsSelEmpty) {
            pszIn = SciCall_GetCharacterPointer();
            cch = SciCall_GetTextLength();
        } else {
            pszIn = reinterpret_cast<const char*>(SciCall_GetRangePointer(iSelStartPos, iSelLength + 1));
            cch = SciCall_GetSelText(nullptr);
            bIsLineStart = (iSelStartPos == SciCall_PositionFromLine(iLineStart));
            bIsLineEnd = (iSelEndPos == SciCall_GetLineEndPosition(iLineEnd));
        }
        char* const pszOut = static_cast<char*>(AllocMem((cch + 1), HEAP_ZERO_MEMORY));

        if (pszIn && pszOut) {
            bool bModified = false;
            char* co = pszOut;
            DocPos remWSuntilCaretPos = 0;
            for (int i = 0; i < cch; ++i) {
                if (IsBlankCharA(pszIn[i])) {
                    if (pszIn[i] == '\t') {
                        bModified = true;
                    }
                    while (IsBlankCharA(pszIn[i + 1])) {
                        if (bIsSelEmpty && (i < iSelStartPos)) {
                            ++remWSuntilCaretPos;
                        }
                        ++i;
                        bModified = true;
                    }
                    if (!bIsLineStart && ((pszIn[i + 1] != '\n') && (pszIn[i + 1] != '\r'))) {
                        *co++ = ' ';
                    } else {
                        bModified = true;
                    }
                } else {
                    bIsLineStart = (pszIn[i] == '\n' || pszIn[i] == '\r') ? true : false;
                    *co++ = pszIn[i];
                }
            }

            if (bIsLineEnd && (co > pszOut) && (*(co - 1) == ' ')) {
                if (bIsSelEmpty && ((cch - 1) < iSelStartPos)) {
                    --remWSuntilCaretPos;
                }
                *--co = '\0';
                bModified = true;
            }

            if (bModified) {

                UndoTransActionBegin();

                if (!SciCall_IsSelectionEmpty()) {
                    SciCall_TargetFromSelection();
                } else {
                    SciCall_TargetWholeDocument();
                }
                Sci_ReplaceTargetTestChgHist(-1, pszOut);

                auto const iNewLen = static_cast<DocPos>(StringCchLenA(pszOut, SizeOfMem(pszOut)));

                if (iCurPos < iAnchorPos) {
                    EditSetSelectionEx(iCurPos + iNewLen, iCurPos, -1, -1);
                } else if (iCurPos > iAnchorPos) {
                    EditSetSelectionEx(iAnchorPos, iAnchorPos + iNewLen, -1, -1);
                } else { // empty selection
                    DocPos iNewPos = iCurPos;
                    if (iCurPos > 0) {
                        iNewPos = SciCall_PositionBefore(SciCall_PositionAfter(iCurPos - remWSuntilCaretPos));
                    }
                    EditSetSelectionEx(iNewPos, iNewPos, -1, -1);
                }

                EndUndoTransAction();
            }
        }
        FreeMem(pszOut);
    }

}


//=============================================================================
//
//  EditRemoveBlankLines()
//
void EditRemoveBlankLines(HWND hwnd, bool bMerge, bool bRemoveWhiteSpace)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    const DocPos iSelStart = (SciCall_IsSelectionEmpty() ? 0 : SciCall_GetSelectionStart());
    const DocPos iSelEnd = (SciCall_IsSelectionEmpty() ? Sci_GetDocEndPosition() : SciCall_GetSelectionEnd());

    DocLn iBegLine = SciCall_LineFromPosition(iSelStart);
    DocLn iEndLine = SciCall_LineFromPosition(iSelEnd);

    if (iSelStart > SciCall_PositionFromLine(iBegLine)) {
        ++iBegLine;
    }
    if ((iSelEnd <= SciCall_PositionFromLine(iEndLine)) && (iEndLine != Sci_GetLastDocLineNumber())) {
        --iEndLine;
    }

    UndoTransActionBegin();

    for (DocLn iLine = iBegLine; iLine <= iEndLine; ) {
        DocLn nBlanks = 0;
        bool bSpcOnly = true;
        while (((iLine + nBlanks) <= iEndLine) && bSpcOnly) {
            bSpcOnly = false;
            const DocPos posLnBeg = SciCall_PositionFromLine(iLine + nBlanks);
            const DocPos posLnEnd = SciCall_GetLineEndPosition(iLine + nBlanks);
            const DocPos iLnLength = (posLnEnd - posLnBeg);

            if (iLnLength == 0) {
                ++nBlanks;
                bSpcOnly = true;
            } else if (bRemoveWhiteSpace) {
                const char* pLine = SciCall_GetRangePointer(posLnBeg, iLnLength); // safe: no doc modification during counting
                DocPos i = 0;
                for (; i < iLnLength; ++i) {
                    if (!IsBlankCharA(pLine[i])) {
                        break;
                    }
                }
                if (i >= iLnLength) {
                    ++nBlanks;
                    bSpcOnly = true;
                }
            }
        }
        if ((nBlanks == 0) || ((nBlanks == 1) && bMerge)) {
            iLine += (nBlanks + 1);
        } else {
            if (bMerge) {
                --nBlanks;
            }

            SciCall_SetTargetRange(SciCall_PositionFromLine(iLine), SciCall_PositionFromLine(iLine + nBlanks));
            Sci_ReplaceTargetTestChgHist(0, "");

            if (bMerge) {
                ++iLine;
            }
            iEndLine -= nBlanks;
        }
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  EditUniteDuplicateLines()
//
void EditUniteDuplicateLines(HWND hwnd, bool bRemoveEmptyLines, bool bRemoveLastDup)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();

    DocLn iStartLine = 0;
    DocLn iEndLine = Sci_GetLastDocLineNumber();

    // correction for stream selection
    if (iSelStart != iSelEnd) {
        iStartLine = SciCall_LineFromPosition(iSelStart);
        if (iSelStart > SciCall_PositionFromLine(iStartLine)) {
            ++iStartLine;  // not beginning of line
        }
        iEndLine = SciCall_LineFromPosition(iSelEnd);
        if (iSelEnd < SciCall_GetLineEndPosition(iEndLine)) {
            --iEndLine; 
        }
    }

    if (iStartLine == iEndLine) {
        return;
    }
    assert(iStartLine < iEndLine);

    DocPos const iMaxLineLen = Sci_GetRangeMaxLineLength(iStartLine, iEndLine) + 1;
    std::string currentLine(static_cast<size_t>(iMaxLineLen), '\0');
    char* const pCurrentLine = currentLine.data();

    UndoTransActionBegin();

    DocLn iCurLine = iStartLine;
    while (iCurLine < iEndLine) {

        DocPos const iBegCurLine = SciCall_PositionFromLine(iCurLine);

        if (iBegCurLine >= 0) {

            DocPos const iCurLnLen = Sci_GetNetLineLength(iCurLine);

            // range-pointer may move during line deletion, so copy current line for const comparison
            StringCchCopyNA(pCurrentLine, currentLine.size(), SciCall_GetRangePointer(iBegCurLine, iCurLnLen + 1), iCurLnLen);
            pCurrentLine[iCurLnLen] = '\0';

            DocLn iPrevLine = iCurLine;
            DocLn iCompareLine = iCurLine;
            bool  bFoundDup = false;
            while (++iCompareLine <= iEndLine) {

                DocPos const iCmpLnLen = Sci_GetNetLineLength(iCompareLine);
                if (bRemoveEmptyLines || (iCmpLnLen > 0)) {

                    DocPos const      iBegCmpLine = SciCall_PositionFromLine(iCompareLine);
                    const char* const pCompareLine = SciCall_GetRangePointer(iBegCmpLine, iCmpLnLen); // ptr valid until next doc modification

                    if ((iCurLnLen == iCmpLnLen) && IsSameCharSequence(pCurrentLine, pCompareLine, iCmpLnLen)) {
                        bFoundDup = true;
                        DocPos const posPrev = SciCall_GetLineEndPosition(iPrevLine);
                        DocPos const posComp = SciCall_GetLineEndPosition(iCompareLine);
                        assert(posPrev != posComp);
                        SciCall_SetTargetRange(posPrev, posComp);
                        Sci_ReplaceTargetTestChgHist(0, "");
                        --iEndLine;     // line inbetween removed
                        --iCompareLine; // compare-line removed, so stay at same line for next compare
                    }
                    else iPrevLine = iCompareLine;
                }
                else iPrevLine = iCompareLine;

            } // while

            if (bRemoveLastDup && bFoundDup) {
                // remove the original line too — iCurLine is not incremented
                // because deletion shifts subsequent lines up
                DocPos const posBeg = SciCall_PositionFromLine(iCurLine);
                DocPos const posEnd = SciCall_PositionFromLine(iCurLine + 1);
                SciCall_SetTargetRange(posBeg, posEnd);
                Sci_ReplaceTargetTestChgHist(0, "");
                --iEndLine;     // line removed
            }
            else ++iCurLine;
        }
        else ++iCurLine;
    }

    EndUndoTransAction();
}


//=============================================================================
//
//  EditFocusMarkedLinesCmd()
//
void EditFocusMarkedLinesCmd(HWND hwnd, bool bCopy, bool bDelete)
{
    if (!(bCopy || bDelete)) {
        return;    // nothing todo
    }

    DocLn const curLn = Sci_GetCurrentLineNumber();
    int const bitmask = SciCall_MarkerGet(curLn) & ALL_MARKERS_BITMASK();

    if (!bitmask) {
        return;
    }

    DocLn line = 0;

    if (bCopy) { // --- copy to clipboard ---

        DocPosU copyBufSize = 0;
        while (line >= 0) {
            line = SciCall_MarkerNext(line, bitmask);
            if (line >= 0) {
                int const lnmask = SciCall_MarkerGet(line) & ALL_MARKERS_BITMASK();
                if (lnmask == bitmask) { // must fit all markers
                    copyBufSize += SciCall_LineLength(line); // incl line-breaks
                }
                ++line; // next
            }
        }

        if (copyBufSize > 0) {
            char* const pchBuffer = static_cast<char*>(AllocMem(copyBufSize + 1, HEAP_ZERO_MEMORY));
            if (pchBuffer) {
                // --- collect marked lines ---
                line = 0;
                char *p = pchBuffer;
                while (line >= 0) {
                    line = SciCall_MarkerNext(line, bitmask);
                    if (line >= 0) {
                        int const lnmask = SciCall_MarkerGet(line) & ALL_MARKERS_BITMASK();
                        if (lnmask == bitmask) { // must fit all markers
                            DocPos const lnBeg = SciCall_PositionFromLine(line);
                            DocPos const lnLen = SciCall_LineLength(line); // incl line-breaks
                            const char *const pszLine = SciCall_GetRangePointer(lnBeg, lnLen);
                            memcpy_s(p, lnLen, pszLine, lnLen);
                            p += lnLen;
                        }
                        ++line; // next
                    }
                }
                // --- copy collection to clipboard ---
                int const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pchBuffer, -1, nullptr, 0);
                if (cchTextW > 0) {
                    bool ok = false;
                    HANDLE const hData = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (static_cast<size_t>(cchTextW) + 1LL) * sizeof(WCHAR));
                    if (hData) {
                        auto* const pszClipBoard = static_cast<WCHAR*>(GlobalLock(hData));
                        if (pszClipBoard) {
                            MultiByteToWideChar(Encoding_SciCP, 0, pchBuffer, -1, pszClipBoard, (cchTextW + 1));
                            GlobalUnlock(hData);
                            if (OpenClipboard(hwnd)) {
                                EmptyClipboard();
                                ok = (SetClipboardData(CF_UNICODETEXT, hData) != nullptr); // move ownership
                                CloseClipboard();
                            }
                        }
                        if (!ok) {
                            GlobalFree(hData);
                        }
                    }
                }
                FreeMem(pchBuffer);
            }
        }
    } // bCopy

    if (bDelete) {

        UndoTransActionBegin();

        line = 0;
        while (line >= 0) {
            line = SciCall_MarkerNext(line, bitmask);
            if (line >= 0) {
                int const lnmask = SciCall_MarkerGet(line) & ALL_MARKERS_BITMASK();
                if (lnmask == bitmask) { // must fit all markers
                    UserMarkerDeleteAll(line);
                    DocPos const lnBeg = SciCall_PositionFromLine(line);
                    DocPos const lnLen = SciCall_LineLength(line); // incl line-breaks
                    SciCall_DeleteRange(lnBeg, lnLen); // complete line
                } else {
                    ++line; // next
                }
            }
        }

        EndUndoTransAction();
    }

    SciCall_GotoLine(std::min<DocLn>(curLn, Sci_GetLastDocLineNumber()));
}


//=============================================================================
//
//  EditWrapToColumn()
//
void EditWrapToColumn(HWND hwnd, DocPosU nColumn)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    int width_pix = 0;
    if (nColumn > 0) {
        std::string const spaces(static_cast<size_t>(nColumn) + 1, ' ');
        width_pix = SciCall_TextWidth(STYLE_DEFAULT, spaces.c_str());
    }

    UndoTransActionBegin();

    if (SciCall_IsSelectionEmpty()) {
        SciCall_TargetWholeDocument();
    }
    else {
        SciCall_TargetFromSelection();
    }
    SciCall_LinesSplit(width_pix);

    EndUndoTransAction();
}


//=============================================================================
//
//  EditWrapToColumnEx()
//
void EditWrapToColumnEx(HWND hwnd, DocPosU nColumn)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPosU const tabWidth = SciCall_GetTabWidth();
    nColumn = ClampAnyBounds<DocPosU>(nColumn, tabWidth, LONG_LINES_MARKER_LIMIT);

    DocPosU iCurPos = SciCall_GetCurrentPos();
    DocPosU iAnchorPos = SciCall_GetAnchor();

    DocPosU iSelStart = 0;
    DocPosU iSelEnd = Sci_GetDocEndPosition();
    DocPosU iSelCount = iSelEnd;

    if (!SciCall_IsSelectionEmpty()) {
        iSelStart = SciCall_GetSelectionStart();
        DocLn const iLine = SciCall_LineFromPosition(iSelStart);
        iSelStart = SciCall_PositionFromLine(iLine);   // re-base selection to start of line
        iSelEnd = SciCall_GetSelectionEnd();
        iSelCount = (iSelEnd - iSelStart);
    }

    char* pszText = SciCall_GetRangePointer(iSelStart, iSelCount);

    HeapMemPtr<WCHAR[]> pszTextW(static_cast<LPWSTR>(AllocMem((iSelCount+1)*sizeof(WCHAR), HEAP_ZERO_MEMORY)));
    if (pszTextW == nullptr) {
        return;
    }

    auto const cchTextW = static_cast<DocPosU>(MultiByteToWideCharEx(Encoding_SciCP,0,pszText,iSelCount,
                             pszTextW.get(),(SizeOfMem(pszTextW.get())/sizeof(WCHAR))));
    if ((cchTextW == 0) && (iSelCount > 0)) {
        InfoBoxLastError(L"EditWrapToColumnEx", GetLastError());
        return;
    }

    WCHAR wszEOL[3] = { L'\0' };
    int const cchEOL = Sci_GetCurrentEOL_W(wszEOL);

    DocPosU const convSize = (cchTextW * sizeof(WCHAR) * 3) + (cchEOL * (iSelCount/nColumn + 1)) + 1;
    HeapMemPtr<WCHAR[]> const pszConvW(static_cast<LPWSTR>(AllocMem(convSize, HEAP_ZERO_MEMORY)));
    if (pszConvW == nullptr) {
        return;
    }

    // --------------------------------------------------------------------------
    //#define W_DELIMITER  L"!\"#$%&'()*+,-./:;<=>?@[\\]^`{|}~"  // underscore counted as part of word
    const WCHAR* const W_DELIMITER  = Settings.AccelWordNavigation ? W_DelimCharsAccel : W_DelimChars;
    auto const isDelimiter = [W_DELIMITER](WCHAR wc) { return !wc || StrChrW(W_DELIMITER, wc); };
    const WCHAR* const W_WHITESPACE = Settings.AccelWordNavigation ? W_WhiteSpaceCharsAccelerated : W_WhiteSpaceCharsDefault;
    auto const isWhite = [W_WHITESPACE](WCHAR wc) { return !wc || StrChrW(W_WHITESPACE, wc); };
    auto const isLineBreak = [&wszEOL](WCHAR wc) { return !wc || (wc == wszEOL[0]) || (wc == wszEOL[1]); };
    auto const isWordChar = [&](WCHAR wc) { return !isWhite(wc) && !isLineBreak(wc) && !isDelimiter(wc); };
    auto const isTab = [](WCHAR wc) { return wc == L'\t'; };
    // --------------------------------------------------------------------------

    DocPos iCaretShift = 0;
    bool bModified = false;

    DocPosU  cchConvW = 0;
    DocPosU  iLineLength = 0;

    for (DocPosU iTextW = 0; iTextW < cchTextW; ++iTextW) {
        WCHAR w = pszTextW[iTextW];

        // read complete words
        while (isWordChar(w) && (iTextW < cchTextW)) {
            pszConvW[cchConvW++] = w;
            ++iLineLength;
            w = pszTextW[++iTextW];
        }

        // read delimiter until column limit
        while (!isWordChar(w) && (iTextW < cchTextW)) {
            if (isLineBreak(w)) {
                if (w != L'\0') {
                    pszConvW[cchConvW++] = w;
                }
                iLineLength = 0;
            } else if (iLineLength >= nColumn) {
                pszConvW[cchConvW++] = wszEOL[0];
                if (cchEOL > 1) {
                    pszConvW[cchConvW++] = wszEOL[1];
                }
                if (cchConvW <= iCurPos) {
                    iCaretShift += cchEOL;
                }
                bModified = true;
                pszConvW[cchConvW++] = w;
                iLineLength = isTab(w) ? tabWidth : 1;
            } else {
                pszConvW[cchConvW++] = w;
                iLineLength += isTab(w) ? tabWidth : 1;
            }
            w = pszTextW[++iTextW];
        }

        // does next word exceeds column limit ?
        DocPosU iNextWordLen = 1;
        DocPosU iNextW = iTextW;
        WCHAR w2 = pszTextW[iNextW];
        while (isWordChar(w2) && (iNextW < cchTextW)) {
            w2 = pszTextW[++iNextW];
            ++iNextWordLen;
        }
        if (w != L'\0') {
            if ((iLineLength + iNextWordLen) >= nColumn) {
                pszConvW[cchConvW++] = wszEOL[0];
                if (cchEOL > 1) {
                    pszConvW[cchConvW++] = wszEOL[1];
                }
                if (cchConvW <= iCurPos) {
                    iCaretShift += cchEOL;
                }
                iLineLength = 0;
                bModified = true;
            }
            pszConvW[cchConvW++] = w;
            iLineLength += isTab(w) ? tabWidth : 1;
        }

    }
    pszTextW.reset();

    if (bModified) {

        pszText = static_cast<char*>(AllocMem(cchConvW * 3, HEAP_ZERO_MEMORY));
        if (pszText) {
            DocPosU const cchConvM = WideCharToMultiByteEx(Encoding_SciCP, 0, pszConvW.get(), cchConvW,
                                     pszText, SizeOfMem(pszText), nullptr, nullptr);
            if (cchConvM == 0) {
                DWORD const dwError = GetLastError();
                FreeMem(pszText);
                InfoBoxLastError(L"EditWrapToColumnEx", dwError);
                return;
            }

            if (iCurPos < iAnchorPos) {
                iAnchorPos = iSelStart + cchConvM;
            } else if (iCurPos > iAnchorPos) {
                iCurPos = iSelStart + cchConvM;
            } else {
                iCurPos += iCaretShift;
                iAnchorPos = iCurPos;
            }

            UndoTransActionBegin();

            SciCall_SetTargetRange(iSelStart, iSelEnd);
            Sci_ReplaceTargetTestChgHist(cchConvM, pszText);
            EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);

            EndUndoTransAction();

            FreeMem(pszText);
        }
    }
}


//=============================================================================
//
//  EditSplitLines()
//
void EditSplitLines(HWND hwnd)
{
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    switch (SciCall_GetEdgeMode()) {
        case EDGE_LINE:
        case EDGE_BACKGROUND: {
            EditWrapToColumn(hwnd, SciCall_GetEdgeColumn());
        }
        break;

        case EDGE_MULTILINE: {
            int n = 0;
            for (n = 0; (n < EDGELINE_NUM_LIMIT) && (SciCall_GetMultiEdgeColumn(n) > 0); ++n) {}
            DocPos const wrapColumn = SciCall_GetMultiEdgeColumn(std::clamp<int>(n-1, 0, EDGELINE_NUM_LIMIT - 1));
            if (wrapColumn >= 0) {
                EditWrapToColumn(hwnd, wrapColumn);
            }
        }
        break;

        case EDGE_NONE:
        default:
            EditWrapToColumn(hwnd, 0);
        break;
    }
}


//=============================================================================
//
//  EditJoinLinesEx()
//
//  Customized version of  SCI_LINESJOIN  (w/o using TARGET transaction)
//
void EditJoinLinesEx(bool bPreserveParagraphs, bool bCRLF2Space)
{
    bool bModified = false;

    if (SciCall_IsSelectionEmpty()) {
        return;
    }

    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return;
    }

    DocPos const iSelStart = SciCall_GetSelectionStart();
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    DocPos const iSelLength = (iSelEnd - iSelStart);
    DocPos iCurPos = SciCall_GetCurrentPos();
    DocPos iAnchorPos = SciCall_GetAnchor();

    auto cchJoin = static_cast<DocPos>(-1);

    char const* pszText = SciCall_GetRangePointer(iSelStart, iSelLength);

    std::string join(static_cast<size_t>(iSelLength) + 1, '\0');
    char* const pszJoin = join.data();

    char szEOL[3] = { '\0' };
    int const cchEOL = Sci_GetCurrentEOL_A(szEOL);

    for (int i = 0; i < iSelLength; ++i) {
        int j = i;
        // try to swallow next line-breaks
        while (StrChrA("\r\n", pszText[j])) {
            ++j;
        }

        if (i < j) {
            // swallowed!
            if (((j - i) >= 2*cchEOL) && bPreserveParagraphs) {
                for (int k = 0; k < 2*cchEOL; ++k) {
                    pszJoin[++cchJoin] = szEOL[k % cchEOL];
                }
            } else if (bCRLF2Space) {
                pszJoin[++cchJoin] = ' ';
            }
            i = j;
            bModified = true;
        }
        if (i < iSelLength) {
            pszJoin[++cchJoin] = pszText[i]; // copy char
        }
    }
    ++cchJoin; // start at -1

    if (bModified) {
        if (iAnchorPos > iCurPos) {
            iCurPos = iSelStart;
            iAnchorPos = iSelStart + cchJoin;
        } else {
            iAnchorPos = iSelStart;
            iCurPos = iSelStart + cchJoin;
        }

        UndoTransActionBegin();

        SciCall_SetTargetRange(iSelStart, iSelEnd);
        Sci_ReplaceTargetTestChgHist(cchJoin, pszJoin);
        EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);

        EndUndoTransAction();
    }
}


//=============================================================================
//
//  EditSortLines()
//
struct SORTLINE {
    wchar_t* pwszLine;
    wchar_t* pwszSortEntry;
    char*    pszLine; // the line's document bytes: invalid UTF-8 survives, which pwszLine holds as U+FFFD
};

using FNSTRCMP = int (*)(const wchar_t*, const wchar_t*);
using FNSTRLOGCMP = int (*)(const wchar_t*, const wchar_t*);

// ----------------------------------------------------------------------------

int CmpStd(const SORTLINE* s1, const SORTLINE* s2)
{
    int const cmp =      StrCompareLinguistic(s1->pwszSortEntry, s2->pwszSortEntry, SORT_STRINGSORT);
    return (cmp) ? cmp : StrCompareLinguistic(s1->pwszLine, s2->pwszLine, SORT_STRINGSORT);
}


int CmpStdI(const SORTLINE* s1, const SORTLINE* s2)
{
    int const cmp =      StrCompareLinguistic(s1->pwszSortEntry, s2->pwszSortEntry, SORT_STRINGSORT | NORM_IGNORECASE);
    return (cmp) ? cmp : StrCompareLinguistic(s1->pwszLine, s2->pwszLine, SORT_STRINGSORT | NORM_IGNORECASE);
}

// ----------------------------------------------------------------------------

int CmpLexicographical(const SORTLINE* s1, const SORTLINE* s2)
{
    int const cmp =      wcscmp_s(s1->pwszSortEntry, s2->pwszSortEntry);
    return (cmp) ? cmp : wcscmp_s(s1->pwszLine, s2->pwszLine);
}

// non inlined for function pointer
static int _wcscmp_s(const wchar_t* s1, const wchar_t* s2)
{
    return wcscmp_s(s1, s2);
}
static int _CmpLinguistic(const wchar_t* s1, const wchar_t* s2)
{
    return StrCompareLinguistic(s1, s2, SORT_STRINGSORT);
}
static int _CmpOrdinalI(const wchar_t* s1, const wchar_t* s2)
{
    return (s1 && s2) ? (CompareStringOrdinal(s1, -1, s2, -1, TRUE) - CSTR_EQUAL) : (s1 ? 1 : (s2 ? -1 : 0));
}
static int _CmpLinguisticI(const wchar_t* s1, const wchar_t* s2)
{
    return StrCompareLinguistic(s1, s2, SORT_STRINGSORT | NORM_IGNORECASE);
}

// ----------------------------------------------------------------------------
// ----------------------------------------------------------------------------

int CmpStdLogical(const SORTLINE* line1, const SORTLINE* line2)
{
    bool const hasLine1 = line1 && StrIsNotEmpty(line1->pwszLine);
    bool const hasLine2 = line2 && StrIsNotEmpty(line2->pwszLine);
    if (hasLine1 && hasLine2) {
        int cmp = StrCompareLinguistic(line1->pwszSortEntry, line2->pwszSortEntry, SORT_DIGITSASNUMBERS | NORM_IGNORECASE);
        if (cmp == 0) {
            cmp = StrCompareLinguistic(line1->pwszLine, line2->pwszLine, SORT_DIGITSASNUMBERS | NORM_IGNORECASE);
        }
        return (cmp) ? cmp : CmpStd(line1, line2);
    }
    return hasLine1 ? 1 : (hasLine2 ? -1 : 0);
}

// ----------------------------------------------------------------------------

// stable: distinct lines can compare equal (case, collation-ignorable characters, logical numbers) and keep document order
static void _SortLines(SORTLINE* const pLines, DocLn const iLineCount, int const iSortFlags)
{
    SORTLINE* const pEnd = pLines + iLineCount;
    int (*pfnCmp)(const SORTLINE*, const SORTLINE*) = CmpStd;
    if (iSortFlags & SORT_NOCASE) {
        pfnCmp = CmpStdI;
    } else if (iSortFlags & SORT_LOGICAL) {
        pfnCmp = CmpStdLogical;
    } else if (iSortFlags & SORT_LEXICOGRAPH) {
        pfnCmp = CmpLexicographical;
    }
    if (iSortFlags & SORT_ASCENDING) {
        std::stable_sort(pLines, pEnd, [pfnCmp](const SORTLINE& a, const SORTLINE& b) { return pfnCmp(&a, &b) < 0; });
    } else if (iSortFlags & SORT_DESCENDING) {
        // swapped arguments, not a reversed ascending result: equal lines keep document order
        std::stable_sort(pLines, pEnd, [pfnCmp](const SORTLINE& a, const SORTLINE& b) { return pfnCmp(&b, &a) < 0; });
    } else { /*if (iSortFlags & SORT_SHUFFLE)*/
        static std::mt19937 s_engine{ std::random_device{}() };
        std::shuffle(pLines, pEnd, s_engine);
    }
}

// Returns the sorted lines' document bytes, without dropped duplicates, and then the zero-length lines,
// in an AllocMem block, or NULL. Duplicates are found on the converted lines.
static char* _JoinSortedLines(const SORTLINE* const pLines, DocLn const iLineCount, int const iSortFlags, DocLn iZeroLenLineCount,
                              const char* const mszEOL)
{
    size_t lenRes = 1 + (2 * static_cast<size_t>(iLineCount)); // the terminator and an EOL per line
    for (DocLn i = 0; i < iLineCount; ++i) {
        if (pLines[i].pszLine) {
            lenRes += strlen(pLines[i].pszLine);
        }
    }
    auto* const pmszResult = static_cast<char*>(AllocMem(lenRes, HEAP_ZERO_MEMORY));
    if (!pmszResult) {
        return nullptr;
    }

    FNSTRCMP const pFctStrCmp = (iSortFlags & SORT_NOCASE) ? ((iSortFlags & SORT_LEXICOGRAPH) ? _CmpOrdinalI : _CmpLinguisticI) :
                                ((iSortFlags & SORT_LEXICOGRAPH) ? _wcscmp_s  : _CmpLinguistic);

    // append at a write position: StringCchCat would re-scan the growing result for every line
    char*  pResEnd = pmszResult;
    size_t cchResLeft = lenRes;

    bool bLastDup = false;
    for (DocLn i = 0; i < iLineCount; ++i) {
        if (pLines[i].pwszLine && ((iSortFlags & SORT_SHUFFLE) || StrIsNotEmpty(pLines[i].pwszLine))) {
            bool bDropLine = false;
            if (!(iSortFlags & SORT_SHUFFLE)) {
                if (iSortFlags & SORT_UNITEDUP || iSortFlags & SORT_REMDUP || iSortFlags & SORT_UNIQUNIQ) {
                    if (i < (iLineCount - 1)) {
                        if (pFctStrCmp(pLines[i].pwszLine, pLines[i + 1].pwszLine) == 0) {
                            bLastDup = true;
                            bDropLine = (iSortFlags & SORT_UNITEDUP || iSortFlags & SORT_REMDUP);
                        } else {
                            bDropLine = (!bLastDup && (iSortFlags & SORT_UNIQUNIQ)) || (bLastDup && (iSortFlags & SORT_REMDUP));
                            bLastDup = false;
                        }
                    } else {
                        bDropLine = (!bLastDup && (iSortFlags & SORT_UNIQUNIQ)) || (bLastDup && (iSortFlags & SORT_REMDUP));
                        bLastDup = false;
                    }
                }
            }
            if (!bDropLine) {
                StringCchCopyExA(pResEnd, cchResLeft, pLines[i].pszLine, &pResEnd, &cchResLeft, 0);
                StringCchCopyExA(pResEnd, cchResLeft, mszEOL, &pResEnd, &cchResLeft, 0);
            }
        }
    }

    // Handle empty (no whitespace or other char) lines (always at the end)
    if (!(iSortFlags & SORT_REMDUP) || (iZeroLenLineCount == 0)) {
        StrTrimUTF8(pmszResult, "\r\n"); // trim end only
    }
    if (((iSortFlags & SORT_REMDUP) && (iZeroLenLineCount > 1)) || (iSortFlags & SORT_UNITEDUP)) {
        iZeroLenLineCount = 1; // removes duplicate empty lines
    }
    if (!(iSortFlags & SORT_REMZEROLEN)) {
        // trimming above shortened the result: continue at its new end
        pResEnd = pmszResult + StringCchLenA(pmszResult, lenRes);
        cchResLeft = lenRes - static_cast<size_t>(pResEnd - pmszResult);
        for (DocLn i = 0; i < iZeroLenLineCount; ++i) {
            StringCchCopyExA(pResEnd, cchResLeft, mszEOL, &pResEnd, &cchResLeft, 0);
        }
    }
    return pmszResult;
}

// ----------------------------------------------------------------------------

void EditSortLines(HWND hwnd, int iSortFlags)
{
    UndoTransActionBegin();

    DocPos const iResetPos = SciCall_GetCurrentPos();
    bool const   bSelEmpty = SciCall_IsSelectionEmpty();
    if (bSelEmpty) {
        SciCall_SelectAll();
    }
    bool const bIsMultiSel = Sci_IsMultiOrRectangleSelection();

    DocPos const iSelStart = SciCall_GetSelectionStart(); //~iSelStart = SciCall_PositionFromLine(iLine);
    DocPos const iSelEnd = SciCall_GetSelectionEnd();
    //DocLn const iLine = SciCall_LineFromPosition(iSelStart);

    DocPos iCurPos = bIsMultiSel ? SciCall_GetRectangularSelectionCaret() : iResetPos;
    DocPos iAnchorPos = bIsMultiSel ? SciCall_GetRectangularSelectionAnchor() : SciCall_GetAnchor();
    DocPos iCurPosVS = bIsMultiSel ? SciCall_GetRectangularSelectionCaretVirtualSpace() : 0;
    DocPos iAnchorPosVS = bIsMultiSel ? SciCall_GetRectangularSelectionAnchorVirtualSpace() : 0;

    DocLn const iRcCurLine = bIsMultiSel ? SciCall_LineFromPosition(iCurPos) : 0;
    DocLn const iRcAnchorLine = bIsMultiSel ? SciCall_LineFromPosition(iAnchorPos) : 0;

    DocPos const iCurCol = SciCall_GetColumn(iCurPos);
    DocPos const iAnchorCol = SciCall_GetColumn(iAnchorPos);
    DocLn const iSortColumn = bIsMultiSel ? std::min<DocPos>(iCurCol, iAnchorCol) : static_cast<UINT>(SciCall_GetColumn(iCurPos));

    DocLn const iLineStart = bIsMultiSel ? std::min<DocLn>(iRcCurLine, iRcAnchorLine) : SciCall_LineFromPosition(iSelStart);
    DocLn const _lnend = bIsMultiSel ? std::max<DocLn>(iRcCurLine, iRcAnchorLine) : SciCall_LineFromPosition(iSelEnd);
    DocLn const iLineEnd = (iSelEnd <= SciCall_PositionFromLine(_lnend)) ? (_lnend - 1) : _lnend;
    if (iLineEnd <= iLineStart) {
        if (bSelEmpty) {
            SciCall_SetSel(iResetPos, iResetPos);
        }
        return;
    }

    DocLn const iLineCount = iLineEnd - iLineStart + 1;

    auto* const pLines = static_cast<SORTLINE*>(AllocMem(sizeof(SORTLINE) * iLineCount, HEAP_ZERO_MEMORY));
    if (!pLines) {
        if (bSelEmpty) {
            SciCall_SetSel(iResetPos, iResetPos);
        }
        return;
    }

    BeginWaitCursorUID((iLineCount > 10000), IDS_MUI_SB_SORTING_LINES);

    char mszEOL[3] = { '\0' };
    Sci_GetCurrentEOL_A(mszEOL);

    int const iTabWidth = SciCall_GetTabWidth();

    if (bIsMultiSel) {
        EditPadWithSpaces(hwnd, !(iSortFlags & SORT_SHUFFLE));
        // changed rectangular selection
        iCurPos = SciCall_GetRectangularSelectionCaret();
        iAnchorPos = SciCall_GetRectangularSelectionAnchor();
        iCurPosVS = SciCall_GetRectangularSelectionCaretVirtualSpace();
        iAnchorPosVS = SciCall_GetRectangularSelectionAnchorVirtualSpace();
    }

    DocPos      const iMaxLineLen = Sci_GetRangeMaxLineLength(iLineStart, iLineEnd);
    std::string lineBuffer(static_cast<size_t>(iMaxLineLen) + 1, '\0');
    char* const pmsz = lineBuffer.data();

    DocLn iZeroLenLineCount = 0;
    bool bLinesCopied = true;
    for (DocLn i = 0, iLn = iLineStart; iLn <= iLineEnd; ++iLn, ++i) {

        SciCall_GetLine_Safe(iLn, pmsz);

        if (iSortFlags & SORT_REMWSPACELN) {
            StrTrimUTF8(pmsz, "\t\v \r\n"); // try clean line
            if (StrIsEmpty(pmsz)) {
                // blank (white-space only) - remove
                continue;
            }
        }
        StrTrimUTF8(pmsz, "\r\n"); // ignore line-breaks

        int const cchw = MultiByteToWideChar(Encoding_SciCP, 0, pmsz, -1, nullptr, 0);
        if (cchw > 1) {
            DocLn tabs = iTabWidth;
            ptrdiff_t const lnLen = (sizeof(WCHAR) * cchw);
            pLines[i].pwszLine = static_cast<wchar_t*>(AllocMem(lnLen, HEAP_ZERO_MEMORY));
            size_t const cbLine = strlen(pmsz) + 1;
            pLines[i].pszLine = static_cast<char*>(AllocMem(cbLine, HEAP_ZERO_MEMORY));
            if (!pLines[i].pwszLine || !pLines[i].pszLine) {
                bLinesCopied = false;
                break;
            }
            memcpy(pLines[i].pszLine, pmsz, cbLine);
            MultiByteToWideChar(Encoding_SciCP, 0, pmsz, -1, pLines[i].pwszLine, cchw);
            pLines[i].pwszSortEntry = pLines[i].pwszLine;
            if (iSortFlags & SORT_COLUMN) {
                DocLn col = 0;
                while (*(pLines[i].pwszSortEntry)) {
                    if (*(pLines[i].pwszSortEntry) == L'\t') {
                        if (col + tabs <= iSortColumn) {
                            col += tabs;
                            tabs = iTabWidth;
                            pLines[i].pwszSortEntry = CharNext(pLines[i].pwszSortEntry);
                        } else {
                            break;
                        }
                    } else if (col < iSortColumn) {
                        col++;
                        if (--tabs == 0) {
                            tabs = iTabWidth;
                        }
                        pLines[i].pwszSortEntry = CharNext(pLines[i].pwszSortEntry);
                    } else {
                        break;
                    }
                }
            }
        } else {
            ++iZeroLenLineCount;
        }
    }
    std::string().swap(lineBuffer); // a line long: free it before the document-sized result

    // a failed line copy or result allocation skips the sort; a rectangular selection stays padded
    char* pmszResult = nullptr;
    if (bLinesCopied) {
        _SortLines(pLines, iLineCount, iSortFlags);
        pmszResult = _JoinSortedLines(pLines, iLineCount, iSortFlags, iZeroLenLineCount, mszEOL);
    }

    for (DocLn i = 0; i < iLineCount; ++i) {
        FreeMem(pLines[i].pwszLine);
        pLines[i].pwszLine = nullptr;
        FreeMem(pLines[i].pszLine);
        pLines[i].pszLine = nullptr;
    }
    FreeMem(pLines);

    //DocPos const iResultLength = (DocPos)StringCchLenA(pmszResult, lenRes) + ((cEOLMode == SC_EOL_CRLF) ? 2 : 1);
    if (!bIsMultiSel) {
        if (iAnchorPos > iCurPos) {
            iCurPos = SciCall_FindColumn(iLineStart, iCurCol);
            iAnchorPos = SciCall_FindColumn(_lnend, iAnchorCol);
        } else {
            iAnchorPos = SciCall_FindColumn(iLineStart, iAnchorCol);
            iCurPos = SciCall_FindColumn(_lnend, iCurCol);
        }
    }

    //SciCall_SetTargetRange(SciCall_PositionFromLine(iStartLine), SciCall_PositionFromLine(iEndLine + 1));
    if (pmszResult) {
        SciCall_SetTargetRange(SciCall_PositionFromLine(iLineStart), SciCall_GetLineEndPosition(iLineEnd));
        Sci_ReplaceTargetTestChgHist(-1, pmszResult);
        FreeMem(pmszResult);
    }
    if (bSelEmpty) {
        SciCall_SetSel(iResetPos, iResetPos);
    }
    else if (bIsMultiSel) {
        EditSetSelectionEx(iAnchorPos, iCurPos, iAnchorPosVS, iCurPosVS);
    } else {
        EditSetSelectionEx(iAnchorPos, iCurPos, -1, -1);
    }

    EndWaitCursor();

    EndUndoTransAction();
}


//=============================================================================
//
//  EditSetSelectionEx()
//
void EditSetSelectionEx(DocPos iAnchorPos, DocPos iCurrentPos, DocPos vSpcAnchor, DocPos vSpcCurrent)
{
    //~~~UndoTransActionBegin();~~~

    if ((iAnchorPos < 0) && (iCurrentPos < 0)) {
        SciCall_SelectAll();
    } else {
        if (iAnchorPos < 0) {
            iAnchorPos = 0;
        }
        if (iCurrentPos < 0) {
            iCurrentPos = Sci_GetDocEndPosition();
        }

        // Ensure that the first and last lines of a selection are always unfolded
        // This needs to be done *before* the SCI_SETSEL message
        Sci_EnsureVisibleSelection();

        if ((vSpcAnchor >= 0) && (vSpcCurrent >= 0)) {
            SciCall_SetRectangularSelectionAnchor(iAnchorPos);
            if (vSpcAnchor > 0) {
                SciCall_SetRectangularSelectionAnchorVirtualSpace(vSpcAnchor);
            }
            SciCall_SetRectangularSelectionCaret(iCurrentPos);
            if (vSpcCurrent > 0) {
                SciCall_SetRectangularSelectionCaretVirtualSpace(vSpcCurrent);
            }
            SciCall_ScrollRange(iAnchorPos, iCurrentPos);
        } else {
            SciCall_SetSel(iAnchorPos, iCurrentPos);  // scrolls into view
        }
        SciCall_ChooseCaretX();
    }
    //~~~EndUndoTransAction();~~~
}


//=============================================================================
//
//  EditEnsureConsistentLineEndings()
//
void EditEnsureConsistentLineEndings(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    SciCall_ConvertEOLs(SciCall_GetEOLMode());
    Globals.bDocHasInconsistentEOLs = false;
    EditFixPositions();
}


//=============================================================================
//
//  EditJumpTo()
//
void EditJumpTo(DocLn iNewLine, DocPos iNewCol)
{
    // Line maximum is iMaxLine - 1 (doc line count starts with 0)
    DocLn const iMaxLine = Sci_GetLastDocLineNumber();

    // jump to end with line set to -1
    if ((iNewLine < 0) || (iNewLine > iMaxLine)) {
        Sci_SetCaretScrollDocEnd();
        return;
    }
    if (iNewLine == 0) {
        iNewLine = 1;
    }

    iNewLine = (std::min<DocLn>(iNewLine, iMaxLine) - 1);
    DocPos const iLineEndPos = SciCall_GetLineEndPosition(iNewLine);

    // Column minimum is 1
    DocPos const colOffset = Globals.bZeroBasedColumnIndex ? 0 : 1;
    iNewCol = ClampAnyBounds<DocPos>((iNewCol - colOffset), 0, iLineEndPos);

    Sci_GotoPosChooseCaret(SciCall_FindColumn(iNewLine, iNewCol));
}


//=============================================================================
//
//  EditFixPositions()
//
void EditFixPositions()
{
    DocPos const iCurrentPos = SciCall_GetCurrentPos();
    DocPos const iAnchorPos = SciCall_GetAnchor();
    DocPos const iMaxPos = Sci_GetDocEndPosition();

    DocPos iNewPos = iCurrentPos;

    if ((iCurrentPos > 0) && (iCurrentPos <= iMaxPos)) {
        iNewPos = SciCall_PositionAfter(SciCall_PositionBefore(iCurrentPos));

        if (iNewPos != iCurrentPos) {
            SciCall_SetCurrentPos(iNewPos);
        }
    }

    if ((iAnchorPos != iNewPos) && (iAnchorPos > 0) && (iAnchorPos <= iMaxPos)) {
        iNewPos = SciCall_PositionAfter(SciCall_PositionBefore(iAnchorPos));
        if (iNewPos != iAnchorPos) {
            SciCall_SetAnchor(iNewPos);
        }
    }
}


//=============================================================================
//
//  EditGetExcerpt()
//
void EditGetExcerpt(HWND hwnd, LPWSTR lpszExcerpt, DWORD cchExcerpt)
{
    UNREFERENCED_PARAMETER(hwnd);

    const DocPos iCurPos = SciCall_GetCurrentPos();
    const DocPos iAnchorPos = SciCall_GetAnchor();

    if ((iCurPos == iAnchorPos) || Sci_IsMultiOrRectangleSelection()) {
        StringCchCopy(lpszExcerpt, cchExcerpt, L"");
        return;
    }

    WCHAR tch[256] = { L'\0' };
    struct Sci_TextRangeFull tr = { { 0, 0 }, nullptr };
    /*if (iCurPos != iAnchorPos && !Sci_IsMultiOrRectangleSelection()) {*/
    tr.chrg.cpMin = static_cast<DocPosCR>(SciCall_GetSelectionStart());
    // limit by characters (not bytes) so a multi-byte sequence is never cut in the middle
    // (SCI_POSITIONRELATIVE yields 0 when the offset passes the document end)
    DocPos const posLimit = SciCall_PositionRelative(tr.chrg.cpMin, COUNTOF(tch));
    tr.chrg.cpMax = (posLimit > tr.chrg.cpMin) ? std::min<DocPos>(posLimit, SciCall_GetSelectionEnd()) : SciCall_GetSelectionEnd();
    /*}
    else {
      int iLine = SciCall_LineFromPosition(iCurPos);
      tr.chrg.cpMin = SciCall_PositionFromLine(iLine);
      tr.chrg.cpMax = std::min<DocPosCR>(SciCall_GetLineEndPosition(iLine),(LONG)(tr.chrg.cpMin + COUNTOF(tchBuf2)));
    }*/
    tr.chrg.cpMax = std::min<DocPos>(tr.chrg.cpMax, Sci_GetDocEndPosition());

    size_t const len = (static_cast<size_t>(tr.chrg.cpMax) - static_cast<size_t>(tr.chrg.cpMin));
    std::string text(len + 1, '\0');
    std::wstring textW(len + 1, L'\0');

    DWORD cch = 0;
    tr.lpstrText = text.data();
    DocPos const rlen = SciCall_GetTextRangeFull(&tr);
    MultiByteToWideCharEx(Encoding_SciCP, 0, text.data(), rlen, textW.data(), len);

    for (WCHAR const* p = textW.c_str(); *p && cch < COUNTOF(tch)-1; p++) {
        if (*p == L'\r' || *p == L'\n' || *p == L'\t' || *p == L' ') {
            tch[cch++] = L' ';
            while (*(p+1) == L'\r' || *(p+1) == L'\n' || *(p+1) == L'\t' || *(p+1) == L' ') {
                p++;
            }
        } else {
            tch[cch++] = *p;
        }
    }
    tch[cch++] = L'\0';
    StrTrim(tch,L" ");

    if (cch == 1) {
        StringCchCopy(tch,COUNTOF(tch),L" ... ");
    }

    if ((cch > cchExcerpt) && (cchExcerpt >= 4)) {
        tch[cchExcerpt-2] = L'.';
        tch[cchExcerpt-3] = L'.';
        tch[cchExcerpt-4] = L'.';
    }
    StringCchCopyN(lpszExcerpt, cchExcerpt, tch, cchExcerpt);
}


//=============================================================================
//
//  EditClearAllBookMarks()
//
void EditClearAllBookMarks(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    int const bitmask = OCCURRENCE_MARKER_BITMASK();
    DocLn const line = SciCall_MarkerNext(0, bitmask);
    if (line >= 0) {
        // 1st press: clear all occurrences marker
        for (int m = MARKER_NP3_1; m < MARKER_NP3_BOOKMARK; ++m) {
            SciCall_MarkerDeleteAll(m);
        }
    } else {
        // if no occurrences marker found
        SciCall_MarkerDeleteAll(MARKER_NP3_BOOKMARK);
    }
}


//=============================================================================
//
//  EditToggleView()
//
void EditToggleView(HWND hwnd)
{
    if (Settings.FocusViewMarkerMode & FVMM_FOLD) {

        BeginWaitCursorUID(true, IDS_MUI_SB_TOGGLE_VIEW);

        FocusedView.HideNonMatchedLines = !FocusedView.HideNonMatchedLines; // toggle

        if (FocusedView.HideNonMatchedLines) {
            EditFoldMarkedLineRange(hwnd, true);
            if (Settings.FocusViewMarkerMode & (FVMM_MARGIN | FVMM_LN_BACKGR)) {
                EditBookMarkLineRange(hwnd);
            }
        } else {
            EditFoldMarkedLineRange(hwnd, false);
        }

        UpdateDocumentReadOnlyState();
        SciCall_ScrollCaret();

        EndWaitCursor();

    } else if (Settings.FocusViewMarkerMode & (FVMM_MARGIN | FVMM_LN_BACKGR)) {
        EditBookMarkLineRange(hwnd);
    }
}


//=============================================================================
//
//  EditSelectWordAtPos()
//
void EditSelectWordAtPos(const DocPos iPos, const bool bForceWord)
{
    DocPos iWordStart = SciCall_WordStartPosition(iPos, true);
    DocPos iWordEnd = SciCall_WordEndPosition(iPos, true);

    if ((iWordStart == iWordEnd) && bForceWord) { // we are in whitespace salad...
        iWordStart = SciCall_WordEndPosition(iPos, false);
        iWordEnd = SciCall_WordEndPosition(iWordStart, true);
        if (iWordStart != iWordEnd) {
            SciCall_SetSelection(iWordEnd, iWordStart);
        }
    } else {
        SciCall_SetSelection(iWordEnd, iWordStart);
    }
}


//=============================================================================
//
//  EditCheckNewLineInACFillUps()
//
bool EditCheckNewLineInACFillUps()
{
    return s_ACFillUpCharsHaveNewLn;
}


//=============================================================================
//
//  EditAutoCompleteWord()
//  Auto-complete words (by Aleksandar Lekov)
//

constexpr int _MAX_AUTOC_WORD_LEN = 240;

// Keeps words in byte order to drop exact duplicates; Scintilla sorts the list for display (SC_ORDER_PERFORMSORT).
static bool _InsertAutoCWord(std::vector<std::string>& words, const char* word, size_t length)
{
    std::string const entry(word, strnlen(word, (std::min)(length, static_cast<size_t>(_MAX_AUTOC_WORD_LEN - 1))));
    if (entry.empty()) {
        return false;
    }
    auto const pos = std::ranges::lower_bound(words, entry);
    if ((pos != words.end()) && (*pos == entry)) {
        return false;
    }
    words.insert(pos, entry);
    return true;
}

// ----------------------------------------------

static const char*  _strNextLexKeyWord(const char* strg, const char* const wdroot, DocPosCR* pwdlen)
{
    char const sep = ' ';
    bool found = false;
    const char* start = strg;
    do {
        start = StrStrIA_UTF8(start, wdroot);
        if (start) {
            if ((start == strg) || (start[-1] == sep)) { // word begin
                found = true;
                break;
            }
            ++start;
        }
    } while (start && *start);

    if (found) {
        DocPosCR len = *pwdlen;
        while (start[len] && (start[len] != sep)) {
            ++len;
        }
        *pwdlen = len;
    } else {
        *pwdlen = 0;
    }
    return (found ? start : nullptr);
}

// ----------------------------------------------

bool EditAutoCompleteWord(HWND hwnd, bool autoInsert)
{
    DocPos const iMinWdChCnt = autoInsert ? 0 : 2;  // min number of typed chars before AutoC

    char const* const pchAllowdWordChars =
        ((Globals.bIsCJKInputCodePage || Globals.bUseLimitedAutoCCharSet) ? AutoCompleteWordCharSet :
         (Settings.AccelWordNavigation ? WordCharsAccelerated : WordCharsDefault));

    SciCall_SetWordChars(pchAllowdWordChars);

    DocPos const iDocEndPos = Sci_GetDocEndPosition();
    DocPos const iCurrentPos = SciCall_GetCurrentPos();
    DocPos const iCol = SciCall_GetColumn(iCurrentPos);
    DocPos const iPosBefore = SciCall_PositionBefore(iCurrentPos);
    DocPos const iWordStartPos = SciCall_WordStartPosition(iPosBefore, true);

    if (((iPosBefore - iWordStartPos) < iMinWdChCnt) || (iCol < iMinWdChCnt) || ((iCurrentPos - iWordStartPos) < iMinWdChCnt)) {
        EditReducedWordSeparatorSet(hwnd, Settings.AccelWordNavigation);
        return true;
    }

    // multi-byte sequences consist of bytes >= 0x80, so a byte-wise digit test is sufficient
    bool bWordAllNumbers = true;
    DocPos const iWordLen = (iCurrentPos - iWordStartPos);
    if (iWordLen > 0) {
        const char* const pWord = SciCall_GetRangePointer(iWordStartPos, iWordLen);
        for (DocPos i = 0; (i < iWordLen) && bWordAllNumbers; ++i) {
            if (pWord[i] < '0' || pWord[i] > '9') {
                bWordAllNumbers = false;
            }
        }
    }
    if (!autoInsert && bWordAllNumbers) {
        EditReducedWordSeparatorSet(hwnd, Settings.AccelWordNavigation);
        return true;
    }

    char pRoot[_MAX_AUTOC_WORD_LEN];
    DocPos const iRootLen = (iCurrentPos - iWordStartPos);
    StringCchCopyNA(pRoot, COUNTOF(pRoot), SciCall_GetRangePointer(iWordStartPos, iRootLen), static_cast<size_t>(iRootLen));
    if ((iRootLen <= 0) || StrIsEmpty(pRoot)) {
        return true;    // nothing to find
    }

    std::vector<std::string> words;

    // --------------------------------------------------------------------------
    if (Settings.AutoCompleteWords || (autoInsert && !Settings.AutoCLexerKeyWords)) {
    // --------------------------------------------------------------------------

        struct Sci_TextToFindFull ft = { { 0, 0 }, nullptr, { 0, 0 } };
        ft.lpstrText = pRoot;
        ft.chrg.cpMax = static_cast<DocPosCR>(iDocEndPos);

        DocPos iPosFind = SciCall_FindTextFull(SCFIND_WORDSTART, &ft);

        while ((iPosFind >= 0) && ((iPosFind + iRootLen) < iDocEndPos)) {
            DocPos const iWordEndPos = SciCall_WordEndPosition(iPosFind + iRootLen, true);

            if (iPosFind != (iCurrentPos - iRootLen)) {
                DocPos const wordLength = (iWordEndPos - iPosFind);
                if (wordLength > iRootLen) {
                    _InsertAutoCWord(words, SciCall_GetRangePointer(iPosFind, wordLength), static_cast<size_t>(wordLength));
                }
            }

            ft.chrg.cpMin = static_cast<DocPosCR>(iWordEndPos);
            iPosFind = SciCall_FindTextFull(SCFIND_WORDSTART, &ft);
        }
    }

    // --------------------------------------------------------------------------
    if (Settings.AutoCLexerKeyWords || (autoInsert && !Settings.AutoCompleteWords)) {
    // --------------------------------------------------------------------------

        PKEYWORDLIST const pKeyWordList = Style_GetCurrentLexerPtr()->pKeyWords;

        for (int i = 0; i <= KEYWORDSET_MAX; ++i) {
            const char* word = pKeyWordList->pszKeyWords[i];
            do {
                auto wlen = static_cast<DocPosCR>(iRootLen);
                word = _strNextLexKeyWord(word, pRoot, &wlen);
                if (word) {
                    if (wlen > iRootLen) {
                        _InsertAutoCWord(words, word, static_cast<size_t>(wlen));
                    }
                    word += (wlen ? wlen : 1);
                }
            } while (word && word[0]);
        }
    }

    // --------------------------------------------------------------------------

    SciCall_AutoCCancel();

    if (!words.empty()) {

        SciCall_AutoCSetChooseSingle(autoInsert);

        char const sep = ' ';
        SciCall_AutoCSetSeparator(sep);

        std::string list;
        for (auto const& word : words) {
            list += sep;
            list += word;
        }
        SciCall_AutoCShow(iRootLen, list.c_str() + 1); // skip first sep
    }

    EditReducedWordSeparatorSet(hwnd, Settings.AccelWordNavigation);
    return true;
}


//=============================================================================
//
//  EditUpdateVisibleIndicators()
//
void EditUpdateVisibleIndicators()
{
    DocLn const iStartLine = SciCall_DocLineFromVisible(SciCall_GetFirstVisibleLine());
    DocLn const iEndLine = std::min<DocLn>((iStartLine + SciCall_LinesOnScreen()), Sci_GetLastDocLineNumber());
    EditUpdateIndicators(SciCall_PositionFromLine(iStartLine), SciCall_GetLineEndPosition(iEndLine), false);
}


//=============================================================================
//
//  EditUpdateIndicators()
//  Find and mark all COLOR refs (#RRGGBB)
//
static void _ClearIndicatorInRange(const int indicator, const int indicator2nd,
                                   const DocPos startPos, const DocPos endPos)
{
    SciCall_SetIndicatorCurrent(indicator);
    SciCall_IndicatorClearRange(startPos, endPos - startPos);
    if (indicator2nd >= 0) {
        SciCall_SetIndicatorCurrent(indicator2nd);
        SciCall_IndicatorClearRange(startPos, endPos - startPos);
    }
}

// Scan [startPos, endPos) for regex matches and stamp the indicator(s) onto
// each match. When bClearGaps is true, the regions BETWEEN matches (and the
// trailing region after the last match) are cleared first — used for the
// authoritative URL pass. When false, the function is purely additive —
// used to LAYER a second regex onto the same indicator without undoing the
// first pass's matches.
static void _UpdateIndicators(const int indicator, const int indicator2nd,
                              LPCWSTR regExpr, DocPos startPos, DocPos endPos,
                              bool bClearGaps)
{
    if (endPos < 0) {
        endPos = Sci_GetDocEndPosition();
    } else if (endPos < startPos) {
        swapos(&startPos, &endPos);
    }
    if (startPos < 0) { // current line only
        DocLn const lineNo = Sci_GetCurrentLineNumber();
        startPos = SciCall_PositionFromLine(lineNo);
        endPos = SciCall_GetLineEndPosition(lineNo);
    } else if (endPos == startPos) {
        return;
    }

    DocPos start = startPos;
    DocPos end = endPos;
    do {
        DocPos const start_m = start;
        DocPos const end_m   = end;
        DocPos const iPos = EditFindInTarget(regExpr, SCFIND_REGEXP, &start, &end, true);

        if (iPos < 0) {
            if (bClearGaps) {
                _ClearIndicatorInRange(indicator, indicator2nd, start_m, end_m);
            }
            break;
        }
        DocPos const mlen = end - start;
        if ((mlen <= 0) || (end > endPos)) {
            if (bClearGaps) {
                _ClearIndicatorInRange(indicator, indicator2nd, start_m, end_m);
            }
            break;
        }

        // URL-specific: if match ends with single-quote and is preceded by one, strip trailing quote
        DocPos mlen_adj = mlen;
        if ((indicator == INDIC_NP3_HYPERLINK) && (mlen_adj > 4)) {
            if ((SciCall_GetCharAt(end - 1) == '\'') && (start > 0) && (SciCall_GetCharAt(start - 1) == '\'')) {
                --mlen_adj;
            }
        }

        if (bClearGaps) {
            _ClearIndicatorInRange(indicator, indicator2nd, start_m, end);
        }

        SciCall_SetIndicatorCurrent(indicator);
        SciCall_IndicatorFillRange(start, mlen_adj);
        if (indicator2nd >= 0) {
            SciCall_SetIndicatorCurrent(indicator2nd);
            SciCall_IndicatorFillRange(start, mlen_adj);
        }

        start = end;
        end = endPos;
    } while (start < end);
}

//=============================================================================
//
//  EditUpdateIndicators()
//  - Find and mark all URL hot-spots
//  - Find and mark all COLOR refs (#RRGGBB)
//
void EditUpdateIndicators(DocPos startPos, DocPos endPos, bool bClearOnly)
{
    if (bClearOnly) {
        _ClearIndicatorInRange(INDIC_NP3_HYPERLINK, INDIC_NP3_HYPERLINK_U, startPos, endPos);
        _ClearIndicatorInRange(INDIC_NP3_COLOR_DEF, INDIC_NP3_COLOR_DEF_T, startPos, endPos);
        _ClearIndicatorInRange(INDIC_NP3_UNICODE_POINT, -1, startPos, endPos);
        return;
    }
    if (Settings.HyperlinkHotspot) {
        _UpdateIndicators(INDIC_NP3_HYPERLINK, INDIC_NP3_HYPERLINK_U, s_pUrlRegEx, startPos, endPos, true);
        // Layer bare-path-with-line-spec matches onto the same indicator —
        // additive (bClearGaps=false) so the URL matches above survive.
        _UpdateIndicators(INDIC_NP3_HYPERLINK, INDIC_NP3_HYPERLINK_U, s_pFileRefRegEx, startPos, endPos, false);
    } else {
        _ClearIndicatorInRange(INDIC_NP3_HYPERLINK, INDIC_NP3_HYPERLINK_U, startPos, endPos);
    }

    if (IsColorDefHotspotEnabled()) {
        if (Settings.ColorDefHotspot < 3) {
            _UpdateIndicators(INDIC_NP3_COLOR_DEF, -1, s_pColorRegEx, startPos, endPos, true);
        } else {
            _UpdateIndicators(INDIC_NP3_COLOR_DEF, -1, s_pColorRegEx_Tr, startPos, endPos, true);
        }
    } else {
        _ClearIndicatorInRange(INDIC_NP3_COLOR_DEF, INDIC_NP3_COLOR_DEF_T, startPos, endPos);
    }

    if (Settings.HighlightUnicodePoints) {
        _UpdateIndicators(INDIC_NP3_UNICODE_POINT, -1, s_pUnicodeRegEx, startPos, endPos, true);
    } else {
        _ClearIndicatorInRange(INDIC_NP3_UNICODE_POINT, -1, startPos, endPos);
    }
}


//=============================================================================
//
//  EditFoldMarkedLineRange()
//
void EditFoldMarkedLineRange(HWND hwnd, bool bHideLines)
{
    if (!bHideLines) {
        // reset
        SciCall_FoldAll(static_cast<int>(FOLD_ACTION::EXPAND));
        Lexer_SetFoldingAvailability(Style_GetCurrentLexerPtr());
        FocusedView.ShowCodeFolding = Settings.ShowCodeFolding;
        Lexer_SetFoldingProperties(FocusedView.CodeFoldingAvailable);
        Style_UpdateFoldingMargin(hwnd, FocusedView.CodeFoldingAvailable && FocusedView.ShowCodeFolding);
        Sci_ColouriseAll();
        EditMarkAllOccurrences(hwnd, true);
    } else { // =====   fold lines without marker   =====
        // prepare hidden (folding) settings
        FocusedView.CodeFoldingAvailable = true;
        FocusedView.ShowCodeFolding      = true;
        Lexer_SetFoldingFocusedView();
        Style_UpdateFoldingMargin(hwnd, true);

        int const baseLevel = SC_FOLDLEVELBASE;

        DocLn const iStartLine = 0;
        DocLn const iEndLine = Sci_GetLastDocLineNumber();

        // 1st line
        int level = baseLevel;
        SciCall_SetFoldLevel(iStartLine, SC_FOLDLEVELHEADERFLAG | level++); // visible in any case

        int const bitmask = (1 << MARKER_NP3_OCCURRENCE);
        DocLn     markerLine = SciCall_MarkerNext(iStartLine + 1, bitmask);

        for (DocLn line = iStartLine + 1; line <= iEndLine; ++line) {
            if (line == markerLine) { // visible
                level = baseLevel;
                SciCall_SetFoldLevel(line, SC_FOLDLEVELHEADERFLAG | level++);
                markerLine = SciCall_MarkerNext(line + 1, bitmask); // next
            } else { // hide line
                SciCall_SetFoldLevel(line, SC_FOLDLEVELWHITEFLAG | level);
            }
        }
        SciCall_FoldAll(static_cast<int>(FOLD_ACTION::FOLD));
    }
}


//=============================================================================
//
//  EditBookMarkLineRange()
//
void EditBookMarkLineRange(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);
    // get next free bookmark
    int marker = 0;
    for (marker = MARKER_NP3_1; marker < MARKER_NP3_BOOKMARK; ++marker) { // all(!)
        if (SciCall_MarkerNext(0, (1 << marker)) < 0) {
            break; // found unused
        }
    }
    if (marker >= MARKER_NP3_BOOKMARK) {
        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.OutOfOccurrenceMarkers, IDS_MUI_OUT_OFF_OCCMRK);
        return;
    }

    DocLn line = 0;
    int const bitmask = (1 << MARKER_NP3_OCCURRENCE);
    do {
        line = SciCall_MarkerNext(line, bitmask);
        if (line >= 0) {
            SciCall_MarkerAdd(line, marker);
            ++line;
        }
    } while (line >= 0);
}


//=============================================================================
//
//  EditDeleteMarkerInSelection()
//
void EditDeleteMarkerInSelection()
{
    if (!SciCall_IsSelectionEmpty()) {
        if (Sci_IsStreamSelection()) {
            DocPos const posSelBeg = SciCall_GetSelectionStart();
            DocPos const posSelEnd = SciCall_GetSelectionEnd();
            DocLn const  lnBeg = SciCall_LineFromPosition(posSelBeg);
            DocLn const  lnEnd = SciCall_LineFromPosition(posSelEnd);
            DocLn const  lnDelBeg = (posSelBeg <= SciCall_PositionFromLine(lnBeg)) ? lnBeg : lnBeg + 1;
            DocLn const  lnDelEnd = (posSelEnd > SciCall_GetLineEndPosition(lnEnd)) ? lnEnd : lnEnd - 1;
            for (DocLn ln = lnDelBeg; ln <= lnDelEnd; ++ln) {
                UserMarkerDeleteAll(ln);
            }
        }
    }
}


//=============================================================================
//
//  _HighlightIfBrace()
//
static bool _HighlightIfBrace(const HWND hwnd, const DocPos iPos)
{
    UNREFERENCED_PARAMETER(hwnd);
    if (iPos < 0) {
        // clear indicator
        SciCall_BraceBadLight(INVALID_POSITION);
        SciCall_SetHighLightGuide(0);
        return true;
    }

    char const c = SciCall_GetCharAt(iPos);

    if (StrChrA(NP3_BRACES_TO_MATCH, c)) {
        DocPos const iBrace2 = SciCall_BraceMatch(iPos);
        if (iBrace2 != static_cast<DocPos>(-1)) {
            int const col1 = static_cast<int>(SciCall_GetColumn(iPos));
            int const col2 = static_cast<int>(SciCall_GetColumn(iBrace2));
            SciCall_BraceHighLight(iPos, iBrace2);
            SciCall_SetHighLightGuide(std::min<int>(col1, col2));
        } else {
            SciCall_BraceBadLight(iPos);
            SciCall_SetHighLightGuide(0);
        }
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditMatchBrace()
//
void EditMatchBrace(HWND hwnd)
{
    DocPos iPos = SciCall_GetCurrentPos();
    if (!_HighlightIfBrace(hwnd, iPos)) {
        // try one before
        iPos = SciCall_PositionBefore(iPos);
        if (!_HighlightIfBrace(hwnd, iPos)) {
            // clear mark
            _HighlightIfBrace(hwnd, -1);
        }
    }
}



//=============================================================================
//
//  EditLinenumDlgProc()
//
static INT_PTR CALLBACK EditLinenumDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    UNREFERENCED_PARAMETER(lParam);

    switch(umsg) {
    case WM_INITDIALOG: {
        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        DocLn const  iCurLine = Sci_GetCurrentLineNumber() + 1;
        DocLn const iMaxLnNum = SciCall_GetLineCount();
        DocPos const iCurColumn = SciCall_GetColumn(SciCall_GetCurrentPos()) + 1;
        DocPos const iLineEndPos = Sci_GetNetLineLength(iCurLine);

        WCHAR wchNum[64];
        WCHAR wchLineCaption[96];
        WCHAR wchColumnCaption[96];
        StringCchPrintf(wchNum, COUNTOF(wchNum), DOCPOSFMTW, std::clamp<DocPos>(iMaxLnNum, 0, INT32_MAX));
        FormatNumberStr(wchNum, COUNTOF(wchNum), 0);
        FormatLngStringW(wchLineCaption, COUNTOF(wchLineCaption), IDS_MUI_GOTO_LINE, wchNum);

        StringCchPrintf(wchNum, COUNTOF(wchNum), DOCPOSFMTW, std::clamp<DocPos>(std::max<DocPos>(iLineEndPos, static_cast<DocPos>(Settings.LongLinesLimit)), 0, INT32_MAX));
        FormatNumberStr(wchNum, COUNTOF(wchNum), 0);
        FormatLngStringW(wchColumnCaption, COUNTOF(wchColumnCaption), IDS_MUI_GOTO_COLUMN, wchNum);

        SetDlgItemText(hwnd, IDC_LINE_TEXT, wchLineCaption);
        SetDlgItemText(hwnd, IDC_COLUMN_TEXT, wchColumnCaption);

        SetDlgItemInt(hwnd, IDC_LINENUM, static_cast<int>(std::clamp<DocPos>(iCurLine, 0, INT_MAX)), false);
        SetDlgItemInt(hwnd, IDC_COLNUM, static_cast<int>(std::clamp<DocPos>(iCurColumn, 0, INT_MAX)), false);
        SendDlgItemMessage(hwnd,IDC_LINENUM,EM_LIMITTEXT,80,0);
        SendDlgItemMessage(hwnd,IDC_COLNUM,EM_LIMITTEXT,80,0);
        CenterDlgInParent(hwnd, false);
    }
    return true;


    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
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


    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case IDOK: {
            DocLn const iMaxLnNum = SciCall_GetLineCount();

            //~BOOL fTranslated = TRUE;
            //~DocLn iNewLine = (DocLn)GetDlgItemInt(hwnd, IDC_LINENUM, &fTranslated, FALSE);

            intptr_t iExprError    = 0;
            bool bLnTranslated = true;
            DocLn iNewLine = 0;
            if (SendDlgItemMessage(hwnd, IDC_LINENUM, WM_GETTEXTLENGTH, 0, 0) > 0) {
                char chLineNumber[96];
                GetDlgItemTextA(hwnd, IDC_LINENUM, chLineNumber, COUNTOF(chLineNumber));
                auto result = np3::tinyexpr::evaluate(chLineNumber, false);
                iNewLine = d2lnc(result.value);
                iExprError = result.error;
                if (iExprError > 1) {
                    chLineNumber[iExprError-1] = '\0';
                    result = np3::tinyexpr::evaluate(chLineNumber, false);
                    iNewLine = d2lnc(result.value);
                    iExprError = result.error;
                }
                bLnTranslated = (iExprError == 0);
            }

            bool bColTranslated = true;
            DocPos iNewCol = 1;
            if (SendDlgItemMessage(hwnd, IDC_COLNUM, WM_GETTEXTLENGTH, 0, 0) > 0) {
                char chColumnNumber[96];
                GetDlgItemTextA(hwnd, IDC_COLNUM, chColumnNumber, COUNTOF(chColumnNumber));
                auto result = np3::tinyexpr::evaluate(chColumnNumber, false);
                iNewCol = d2lnc(result.value);
                iExprError = result.error;
                if (iExprError > 1) {
                    chColumnNumber[iExprError-1] = '\0';
                    result = np3::tinyexpr::evaluate(chColumnNumber, false);
                    iNewCol = d2lnc(result.value);
                    iExprError = result.error;
                }
                bColTranslated = (iExprError == 0);
            }

            if (!bLnTranslated || !bColTranslated) {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, (!bLnTranslated) ? IDC_LINENUM : IDC_COLNUM)), 1);
                return true;
            }

            if ((iNewLine > 0) && (iNewLine <= iMaxLnNum) && (iNewCol > 0)) {
                EditJumpTo(iNewLine, iNewCol);
                EndDialog(hwnd, IDOK);
            } else {
                PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, (!((iNewLine > 0) && (iNewLine <= iMaxLnNum))) ? IDC_LINENUM : IDC_COLNUM)), 1);
            }
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd, IDCANCEL);
            break;

        }
    }
    return true;
    }
    return false;
}


//=============================================================================
//
//  EditLinenumDlg()
//
bool EditLinenumDlg(HWND hwnd)
{
    return IsYesOkay(ThemedDialogBoxParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_LINENUM),
                                          GetParent(hwnd), EditLinenumDlgProc, reinterpret_cast<LPARAM>(hwnd)));
}


//=============================================================================
//
//  EditModifyLinesDlg()
//
//  Controls: 100 Input IDC_MODLNS_ED_PREPEND
//            101 Input IDC_MODLNS_ED_APPEND
//            IDC_MODLNS_DOCLN_CANONIC 200
//            IDC_MODLNS_DOCLN_ZEROFLD 201
//            IDC_MODLNS_CNTLN1_CANONIC 202
//            IDC_MODLNS_CNTLN1_ZEROFLD 203
//            IDC_MODLNS_CNTLN0_CANONIC 204
//            IDC_MODLNS_CNTLN0_ZEROFLD 205

static INT_PTR CALLBACK EditModifyLinesDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{

    static PENCLOSESELDATA pData;

    static unsigned id_hover = 0;
    static unsigned id_capture = 0;

    //static HFONT   hFontNormal = NULL;
    static HFONT   hFontHover = nullptr;
    static HCURSOR hCursorNormal;
    static HCURSOR hCursorHover;

    switch(umsg) {
    case WM_INITDIALOG: {
        id_hover = 0;
        id_capture = 0;

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        auto const hFont = reinterpret_cast<HFONT>(SendDlgItemMessage(hwnd, IDC_MODLNS_DOCLN_CANONIC, WM_GETFONT, 0, 0));
        if (hFont) {
            LOGFONT lf = { 0 };
            GetObject(hFont, sizeof(LOGFONT), &lf);
            lf.lfUnderline = true;
            //lf.lfWeight    = FW_BOLD;
            if (hFontHover) {
                DeleteObject(hFontHover);
            }
            hFontHover = CreateFontIndirectW(&lf);
        }

        hCursorNormal = LoadCursor(nullptr, IDC_ARROW);
        hCursorHover = LoadCursor(nullptr,IDC_HAND);
        if (!hCursorHover) {
            hCursorHover = LoadCursor(Globals.hInstance, IDC_ARROW);
        }
        pData = reinterpret_cast<PENCLOSESELDATA>(lParam);
        SetDlgItemTextW(hwnd,IDC_MODLNS_ED_PREPEND, pData->pwsz1);
        SendDlgItemMessage(hwnd,IDC_MODLNS_ED_PREPEND, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        SetDlgItemTextW(hwnd,IDC_MODLNS_ED_APPEND, pData->pwsz2);
        SendDlgItemMessage(hwnd,IDC_MODLNS_ED_APPEND, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        CenterDlgInParent(hwnd, false);
    }
    return true;

    case WM_DPICHANGED: {
        auto const hFont = reinterpret_cast<HFONT>(SendDlgItemMessage(hwnd, IDC_MODLNS_DOCLN_CANONIC, WM_GETFONT, 0, 0));
        if (hFont) {
            LOGFONT lf = { 0 };
            GetObject(hFont, sizeof(LOGFONT), &lf);
            lf.lfUnderline = true;
            //lf.lfWeight    = FW_BOLD;
            if (hFontHover) {
                DeleteObject(hFontHover);
            }
            hFontHover = CreateFontIndirectW(&lf);
        }
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
    }
    return TRUE;

    case WM_DESTROY:
        //DeleteObject(hFontNormal);
        DeleteObject(hFontHover);
        hFontHover = nullptr;
        return FALSE;

    case WM_NCACTIVATE:
        if (!static_cast<bool>(wParam)) {
            if (id_hover != 0) {
                //int _id_hover = id_hover;
                id_hover = 0;
                id_capture = 0;
            }
        }
        return FALSE;

#ifdef D_NP3_WIN10_DARK_MODE

    CASE_WM_CTLCOLOR_SET: {
            DWORD const dwId = GetWindowLong(reinterpret_cast<HWND>(lParam), GWL_ID);
            HDC const hdc = reinterpret_cast<HDC>(wParam);
            INT_PTR const hbrReturn = SetDarkModeCtlColors(hdc, UseDarkMode());
            if (dwId >= IDC_MODLNS_DOCLN_CANONIC && dwId <= IDC_MODLNS_TINYEXPR_ALL) {
                SetBkMode(hdc, TRANSPARENT);
                if (GetSysColorBrush(COLOR_HOTLIGHT)) {
                    SetTextColor(hdc, GetSysColor(COLOR_HOTLIGHT));
                } else {
                    SetTextColor(hdc, RGB(0, 0, 0xFF));
                }
                //SelectObject(hdc, (dwId == id_hover) ? hFontHover : hFontNormal);
                SelectObject(hdc, hFontHover);
            }
            return hbrReturn;
        }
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

    case WM_MOUSEMOVE: {
        POINT pt = { 0, 0 };
        pt.x = LOWORD(lParam);
        pt.y = HIWORD(lParam);
        HWND hwndHover = ChildWindowFromPoint(hwnd,pt);

        auto dwId = static_cast<DWORD>(GetWindowLong(hwndHover,GWL_ID));

        if (GetActiveWindow() == hwnd) {
            if (dwId >= IDC_MODLNS_DOCLN_CANONIC && dwId <= IDC_MODLNS_TINYEXPR_ALL) {
                if (id_capture == dwId || id_capture == 0) {
                    if (id_hover != id_capture || id_hover == 0) {
                        id_hover = static_cast<int>(dwId);
                    }
                } else {
                    id_hover = 0;
                }
            } else {
                id_hover = 0;
            }
            SetCursor((id_hover != 0) ? hCursorHover : hCursorNormal);
        }
    }
    break;

    case WM_LBUTTONDOWN: {
        POINT pt = { 0, 0 };
        pt.x = LOWORD(lParam);
        pt.y = HIWORD(lParam);
        HWND hwndHover = ChildWindowFromPoint(hwnd,pt);
        DWORD const dwId = GetWindowLong(hwndHover,GWL_ID);

        if (dwId >= IDC_MODLNS_DOCLN_CANONIC && dwId <= IDC_MODLNS_TINYEXPR_ALL) {
            GetCapture();
            id_hover = dwId;
            id_capture = dwId;
        }
        SetCursor((id_hover != 0) ? hCursorHover : hCursorNormal);
    }
    break;

    case WM_LBUTTONUP: {
        //POINT pt;
        //pt.x = LOWORD(lParam);  pt.y = HIWORD(lParam);
        //HWND hwndHover = ChildWindowFromPoint(hwnd,pt);
        //DWORD dwId = GetWindowLong(hwndHover,GWL_ID);
        if (id_capture != 0) {
            ReleaseCapture();
            if (id_hover == id_capture) {
                int const id_focus = GetWindowLong(GetFocus(),GWL_ID);
                if (id_focus == IDC_MODLNS_ED_PREPEND || id_focus == IDC_MODLNS_ED_APPEND) {
                    WCHAR wch[64];
                    GetDlgItemText(hwnd,id_capture,wch,COUNTOF(wch));
                    SendDlgItemMessage(hwnd,id_focus,EM_SETSEL,static_cast<WPARAM>(0),static_cast<LPARAM>(-1));
                    SendDlgItemMessage(hwnd,id_focus,EM_REPLACESEL,static_cast<WPARAM>(true),reinterpret_cast<LPARAM>(wch));
                    PostMessage(hwnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(GetFocus()),1);
                }
            }
            id_capture = 0;
        }
        SetCursor((id_hover != 0) ? hCursorHover : hCursorNormal);
    }
    break;

    case WM_CANCELMODE:
        if (id_capture != 0) {
            ReleaseCapture();
            id_hover = 0;
            id_capture = 0;
            SetCursor(hCursorNormal);
        }
        break;

    case WM_COMMAND:
        switch(LOWORD(wParam)) {
        case IDOK: {
            GetDlgItemTextW(hwnd, IDC_MODLNS_ED_PREPEND, pData->pwsz1, ENCLDATA_SIZE);
            GetDlgItemTextW(hwnd, IDC_MODLNS_ED_APPEND, pData->pwsz2, ENCLDATA_SIZE);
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
//  EditModifyLinesDlg()
//
bool EditModifyLinesDlg(HWND hwnd, PENCLOSESELDATA pEnclData)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                                Globals.hLngResContainer,
                                MAKEINTRESOURCEW(IDD_MUI_MODIFYLINES),
                                hwnd,
                                EditModifyLinesDlgProc,
                                reinterpret_cast<LPARAM>(pEnclData));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  EditAlignDlgProc()
//
//  Controls: 100 Radio Button
//            101 Radio Button
//            102 Radio Button
//            103 Radio Button
//            104 Radio Button
//
static INT_PTR CALLBACK EditAlignDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static int *piAlignMode;
    switch(umsg) {
    case WM_INITDIALOG: {
        piAlignMode = reinterpret_cast<int*>(lParam);
        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { 100, 101, 102, 103, 104, -1 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif
        CheckRadioButton(hwnd,100,104,*piAlignMode+100);
        CenterDlgInParent(hwnd, false);
    }
    return true;

    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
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
            *piAlignMode = 0;
            if (IsButtonChecked(hwnd,100)) {
                *piAlignMode = ALIGN_LEFT;
            } else if (IsButtonChecked(hwnd,101)) {
                *piAlignMode = ALIGN_RIGHT;
            } else if (IsButtonChecked(hwnd,102)) {
                *piAlignMode = ALIGN_CENTER;
            } else if (IsButtonChecked(hwnd,103)) {
                *piAlignMode = ALIGN_JUSTIFY;
            } else if (IsButtonChecked(hwnd,104)) {
                *piAlignMode = ALIGN_JUSTIFY_EX;
            }
            EndDialog(hwnd,IDOK);
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;
        }
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditAlignDlg()
//
bool EditAlignDlg(HWND hwnd,int *piAlignMode)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCEW(IDD_MUI_ALIGN),
                              hwnd,
                              EditAlignDlgProc,
                              reinterpret_cast<LPARAM>(piAlignMode));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  EditEncloseSelectionDlgProc()
//
//  Controls: 100 Input
//            101 Input
//
static INT_PTR CALLBACK EditEncloseSelectionDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static PENCLOSESELDATA pData;

    switch(umsg) {
    case WM_INITDIALOG: {
        pData = reinterpret_cast<PENCLOSESELDATA>(lParam);
        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif
        SendDlgItemMessage(hwnd, 100, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        SetDlgItemTextW(hwnd, 100, pData->pwsz1);
        SendDlgItemMessage(hwnd, 101, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        SetDlgItemTextW(hwnd, 101, pData->pwsz2);
        CenterDlgInParent(hwnd, false);
    }
    return TRUE;

    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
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
            GetDlgItemTextW(hwnd, 100, pData->pwsz1, ENCLDATA_SIZE);
            GetDlgItemTextW(hwnd, 101, pData->pwsz2, ENCLDATA_SIZE);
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
//  EditEncloseSelectionDlg()
//
bool EditEncloseSelectionDlg(HWND hwnd, PENCLOSESELDATA pEnclData)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                                Globals.hLngResContainer,
                                MAKEINTRESOURCEW(IDD_MUI_ENCLOSESELECTION),
                                hwnd,
                                EditEncloseSelectionDlgProc,
                                reinterpret_cast<LPARAM>(pEnclData));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  EditInsertTagDlgProc()
//
//  Controls: 100 Input
//            101 Input
//            102 Times
//
struct TAGSDATA {
    LPWSTR pwsz1;
    LPWSTR pwsz2;
    UINT   repeat;
};
using PTAGSDATA = TAGSDATA*;


static INT_PTR CALLBACK EditInsertTagDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static PTAGSDATA pData;

    switch(umsg) {
    case WM_INITDIALOG: {
        pData = reinterpret_cast<PTAGSDATA>(lParam);
        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif
        if (StrIsEmpty(pData->pwsz1)) {
            StringCchCopy(pData->pwsz1, ENCLDATA_SIZE, L"<tag>");
        }
        if (StrIsEmpty(pData->pwsz2)) {
            StringCchCopy(pData->pwsz2, ENCLDATA_SIZE, L"</tag>");
        }
        SendDlgItemMessage(hwnd, 100, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        SetDlgItemTextW(hwnd, 100, pData->pwsz1);
        SendDlgItemMessage(hwnd, 101, EM_LIMITTEXT, ENCLDATA_SIZE - 1, 0);
        SetDlgItemTextW(hwnd, 101, pData->pwsz2);
        pData->repeat = 1;
        SetDlgItemInt(hwnd, 102, pData->repeat, FALSE);
        SetFocus(GetDlgItem(hwnd,100));
        PostMessageW(GetDlgItem(hwnd, 100), EM_SETSEL, 1, static_cast<LPARAM>(StringCchLenW(pData->pwsz1, 0) - 1));
        CenterDlgInParent(hwnd, false);
    }
    return FALSE;

    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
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
        case 100: {
            if (HIWORD(wParam) == EN_CHANGE) {
                bool bClear = true;
                GetDlgItemTextW(hwnd, 100, pData->pwsz1, ENCLDATA_SIZE);
                if (StringCchLenW(pData->pwsz1, ENCLDATA_SIZE) >= 3) {

                    if ((pData->pwsz1)[0] == L'<') {
                        WCHAR wchIns[ENCLDATA_SIZE] = { L'\0' };
                        StringCchCopy(wchIns, COUNTOF(wchIns), L"</");
                        int  cchIns = 2;
                        const WCHAR *pwCur = &((pData->pwsz1)[1]);
                        while (
                            *pwCur &&
                            *pwCur != L'<' &&
                            *pwCur != L'>' &&
                            *pwCur != L' ' &&
                            *pwCur != L'\t' &&
                            (StrChr(L":_-.",*pwCur) || IsCharAlphaNumericW(*pwCur)))

                        {
                            wchIns[cchIns++] = *pwCur++;
                        }

                        while (*pwCur && *pwCur != L'>') {
                            pwCur++;
                        }

                        if (*pwCur == L'>' && *(pwCur-1) != L'/') {
                            wchIns[cchIns++] = L'>';
                            wchIns[cchIns] = L'\0';

                            if (cchIns > 3 &&
                                    !StrEqualsOrdinalI(wchIns,L"</base>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</bgsound>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</br>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</embed>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</hr>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</img>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</input>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</link>") &&
                                    !StrEqualsOrdinalI(wchIns,L"</meta>")) {
                                SetDlgItemTextW(hwnd,101, wchIns);
                                bClear = false;
                            }
                        }
                    }
                }
                if (bClear) {
                    SetDlgItemTextW(hwnd, 101, L"");
                }
            }
        }
        break;
        case IDOK: {
            GetDlgItemTextW(hwnd, 100, pData->pwsz1, ENCLDATA_SIZE);
            GetDlgItemTextW(hwnd, 101, pData->pwsz2, ENCLDATA_SIZE);
            BOOL fTranslated = FALSE;
            UINT const iTimes = GetDlgItemInt(hwnd, 102, &fTranslated, FALSE);
            if (fTranslated) {
                pData->repeat = std::clamp<unsigned>(iTimes, 1, UINT_MAX);
            }
            EndDialog(hwnd,IDOK);
        }
        break;
        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;
        }
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditInsertTagDlg()
//
bool EditInsertTagDlg(HWND hwnd, PENCLOSESELDATA pEnclData, UINT* pRepeat)
{
    TAGSDATA data = {};
    data.pwsz1 = pEnclData->pwsz1;
    data.pwsz2 = pEnclData->pwsz2;
    data.repeat = 1;

    INT_PTR const iResult = ThemedDialogBoxParam(
                              Globals.hLngResContainer,
                              MAKEINTRESOURCEW(IDD_MUI_INSERTTAG),
                              hwnd,
                              EditInsertTagDlgProc,
                              reinterpret_cast<LPARAM>(&data));

    if (IsYesOkay(iResult)) {
        *pRepeat = data.repeat;
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditSortDlgProc()
//
//  Controls: 100-102 Radio Button
//            103-109 Check Box
//
static INT_PTR CALLBACK EditSortDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept
{
    static int* piSortFlags;

    switch(umsg) {
    case WM_INITDIALOG: {

        piSortFlags = reinterpret_cast<int*>(lParam);

        if (*piSortFlags == 0) {
            *piSortFlags = SORT_ASCENDING | SORT_REMZEROLEN;
        }

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            SetExplorerTheme(GetDlgItem(hwnd, IDOK));
            SetExplorerTheme(GetDlgItem(hwnd, IDCANCEL));
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
            int const ctl[] = { 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, -1 };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
        }
#endif

        if (*piSortFlags & SORT_DESCENDING) {
            CheckRadioButton(hwnd, 100, 102, 101);
        } else if (*piSortFlags & SORT_SHUFFLE) {
            CheckRadioButton(hwnd,100,102,102);
            int const ctl[] = { 103, 104, 105, 106, 107, 108, 109, 110, 111, 112 };
            for (auto const ctlId : ctl) {
                DialogEnableControl(hwnd, ctlId, false);
            }
        } else {
            CheckRadioButton(hwnd, 100, 102, 100);
        }
        if (*piSortFlags & SORT_UNITEDUP) {
            CheckDlgButton(hwnd, 103, BST_CHECKED);
        }
        if (*piSortFlags & SORT_REMDUP) {
            CheckDlgButton(hwnd, 104, BST_CHECKED);
            DialogEnableControl(hwnd, 103, false);
        }
        if (*piSortFlags & SORT_UNIQUNIQ) {
            CheckDlgButton(hwnd, 105, BST_CHECKED);
        }
        if (*piSortFlags & SORT_REMZEROLEN) {
            CheckDlgButton(hwnd, 106, BST_CHECKED);
        }
        if (*piSortFlags & SORT_REMWSPACELN) {
            CheckDlgButton(hwnd, 107, BST_CHECKED);
            CheckDlgButton(hwnd, 106, BST_CHECKED);
            DialogEnableControl(hwnd, 106, false);
        }

        CheckRadioButton(hwnd, 108, 111, 108);

        if (*piSortFlags & SORT_NOCASE) {
            CheckRadioButton(hwnd, 108, 111, 109);
        } else if (*piSortFlags & SORT_LOGICAL) {
            CheckRadioButton(hwnd, 108, 111, 110);
        } else if (*piSortFlags & SORT_LEXICOGRAPH) {
            CheckRadioButton(hwnd, 108, 111, 111);
        }
        if (!Sci_IsMultiOrRectangleSelection()) {
            *piSortFlags &= ~SORT_COLUMN;
            DialogEnableControl(hwnd,112,false);
        } else {
            *piSortFlags |= SORT_COLUMN;
            CheckDlgButton(hwnd,112,BST_CHECKED);
        }
        CenterDlgInParent(hwnd, false);
    }
    return TRUE;

    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE;

#ifdef D_NP3_WIN10_DARK_MODE

        //case WM_DRAWITEM: {
        //  // needs .rc: BS_OWNERDRAW flag
        //  const DRAWITEMSTRUCT *const pDIS = (const DRAWITEMSTRUCT *const)lParam;
        //  UINT const ctl[] = { 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112 };
        //  UINT const ctlId = pDIS->CtlID;
        //  for (UINT i = 0; i < COUNTOF(ctl); ++i) {
        //    if (ctl[i] == ctlId)
        //      return OwnerDrawTextItem(hwnd, wParam, lParam);
        //  }
        //  return FALSE;
        //}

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

            int const buttons[] = { IDOK, IDCANCEL, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112 };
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
            *piSortFlags = 0;
            if (IsButtonChecked(hwnd, 100)) {
                *piSortFlags |= SORT_ASCENDING;
            }
            if (IsButtonChecked(hwnd,101)) {
                *piSortFlags |= SORT_DESCENDING;
            }
            if (IsButtonChecked(hwnd,102)) {
                *piSortFlags |= SORT_SHUFFLE;
            }
            if (IsButtonChecked(hwnd,103)) {
                *piSortFlags |= SORT_UNITEDUP;
            }
            if (IsButtonChecked(hwnd,104)) {
                *piSortFlags |= SORT_REMDUP;
            }
            if (IsButtonChecked(hwnd,105)) {
                *piSortFlags |= SORT_UNIQUNIQ;
            }
            if (IsButtonChecked(hwnd,106)) {
                *piSortFlags |= SORT_REMZEROLEN;
            }
            if (IsButtonChecked(hwnd,107)) {
                *piSortFlags |= SORT_REMWSPACELN;
            }
            if (IsButtonChecked(hwnd,108)) {
                *piSortFlags &= ~SORT_NOCASE;
            }
            if (IsButtonChecked(hwnd,109)) {
                *piSortFlags |= SORT_NOCASE;
            }
            if (IsButtonChecked(hwnd,110)) {
                *piSortFlags |= SORT_LOGICAL;
            }
            if (IsButtonChecked(hwnd,111)) {
                *piSortFlags |= SORT_LEXICOGRAPH;
            }
            if (IsButtonChecked(hwnd,112)) {
                *piSortFlags |= SORT_COLUMN;
            }
            EndDialog(hwnd,IDOK);
        }
        break;

        case IDCANCEL:
            EndDialog(hwnd,IDCANCEL);
            break;

        case 100:
        case 101:
            DialogEnableControl(hwnd,103, IsButtonUnchecked(hwnd,105));
            DialogEnableControl(hwnd,104,true);
            DialogEnableControl(hwnd,105,true);
            DialogEnableControl(hwnd,106,true);
            DialogEnableControl(hwnd,107,true);
            DialogEnableControl(hwnd,108,true);
            DialogEnableControl(hwnd,109,true);
            DialogEnableControl(hwnd,110,true);
            DialogEnableControl(hwnd,111,true);
            break;
        case 102:
            DialogEnableControl(hwnd,103,false);
            DialogEnableControl(hwnd,104,false);
            DialogEnableControl(hwnd,105,false);
            DialogEnableControl(hwnd,106,false);
            DialogEnableControl(hwnd,107,false);
            DialogEnableControl(hwnd,108,false);
            DialogEnableControl(hwnd,109,false);
            DialogEnableControl(hwnd,110,false);
            DialogEnableControl(hwnd,111,false);
            break;
        case 104:
            DialogEnableControl(hwnd,103,IsButtonUnchecked(hwnd,104));
            break;
        case 107:
            if (IsButtonChecked(hwnd, 107)) {
                CheckDlgButton(hwnd, 106, BST_CHECKED);
                DialogEnableControl(hwnd, 106, false);
            } else {
                DialogEnableControl(hwnd, 106, true);
            }
            break;
        default:
            break;
        }
        return true;
    }
    return false;
}


//=============================================================================
//
//  EditSortDlg()
//
bool EditSortDlg(HWND hwnd,int* piSortFlags)
{
    INT_PTR const iResult = ThemedDialogBoxParam(
                                  Globals.hLngResContainer,
                                  MAKEINTRESOURCEW(IDD_MUI_SORT),
                                  hwnd,
                                  EditSortDlgProc,
                                  reinterpret_cast<LPARAM>(piSortFlags));

    return IsYesOkay(iResult);
}


//=============================================================================
//
//  EditReducedWordSeparatorSet()
//
void EditReducedWordSeparatorSet(HWND hwnd, bool bAccelWordNav)
{
    UNREFERENCED_PARAMETER(hwnd);
    Settings.AccelWordNavigation = bAccelWordNav;
    if (Settings.AccelWordNavigation) {
        SciCall_SetWordChars(WordCharsAccelerated);
        SciCall_SetWhitespaceChars(WhiteSpaceCharsAccelerated);
        SciCall_SetPunctuationChars(PunctuationCharsAccelerated);
    } else {
        SciCall_SetCharsDefault();
    }
}


//=============================================================================
//
//  EditGetBookmarkList()
//
void  EditGetBookmarkList(HWND hwnd, LPWSTR pszBookMarks, int cchLength)
{
    UNREFERENCED_PARAMETER(hwnd);
    WCHAR tchLine[32];
    StringCchCopyW(pszBookMarks, cchLength, L"");
    int const bitmask = BOOKMARK_BITMASK();
    DocLn iLine = 0;
    do {
        iLine = SciCall_MarkerNext(iLine, bitmask);
        if (iLine >= 0) {
            StringCchPrintfW(tchLine, COUNTOF(tchLine), DOCPOSFMTW L";", iLine);
            StringCchCatW(pszBookMarks, cchLength, tchLine);
            ++iLine;
        }
    } while (iLine >= 0);

    StrTrim(pszBookMarks, L";");
}


//=============================================================================
//
//  EditSetBookmarkList()
//
void  EditSetBookmarkList(HWND hwnd, LPCWSTR pszBookMarks)
{
    UNREFERENCED_PARAMETER(hwnd);
    WCHAR lnNum[32];
    const WCHAR* p1 = pszBookMarks;
    if (!p1) {
        return;
    }

    DocLn const iLineMax = Sci_GetLastDocLineNumber();

    while (*p1) {
        const WCHAR* p2 = StrChr(p1, L';');
        if (!p2) {
            p2 = StrEndW(p1,0);
        }
        StringCchCopyNW(lnNum, COUNTOF(lnNum), p1, std::min<size_t>(static_cast<size_t>(p2 - p1), 16));
        DocLn iLine = 0;
        if (swscanf_s(lnNum, DOCPOSFMTW, &iLine) == 1) {
            if (iLine <= iLineMax) {
                SciCall_MarkerAdd(iLine, MARKER_NP3_BOOKMARK);
            }
        }
        p1 = (*p2) ? (p2 + 1) : p2;
    }
}


//=============================================================================
//
//  EditBookmarkNext()
//

constexpr DocLn NOT_FOUND_LN = -1;

// Sticky-state for F2/Shift+F2 dual bookmark/change-history navigation.
// Module-scope so EditBookmarkResetNavigation can clear them on document load
// and EditBookmarkAdjustNavigation can shift the line index across edits.
static int   s_LastSearchBitmask = BOOKMARK_BITMASK();
static DocLn s_LastSearchStart   = NOT_FOUND_LN;


void EditBookmarkResetNavigation()
{
    s_LastSearchBitmask = BOOKMARK_BITMASK();
    s_LastSearchStart   = NOT_FOUND_LN;
}


void EditBookmarkAdjustNavigation(const DocLn modLine, const DocLn linesAdded)
{
    if (s_LastSearchStart == NOT_FOUND_LN) {
        return;
    }
    if (modLine <= s_LastSearchStart) {
        DocLn const shifted = s_LastSearchStart + linesAdded;
        if (shifted < 0) {
            // Sticky line was removed by the deletion: drop sticky state.
            s_LastSearchStart = NOT_FOUND_LN;
        }
        else {
            s_LastSearchStart = shifted;
        }
    }
}


static int _RespectLastSearch(const int bitmask, const DocLn iLine)
{
    if (iLine == s_LastSearchStart) {
        if (bitmask & s_LastSearchBitmask) {
            return s_LastSearchBitmask;           // respect last found bitmask
        }
    }
    if (bitmask & BOOKMARK_BITMASK()) {
        s_LastSearchBitmask = BOOKMARK_BITMASK(); // BOOKMARKS got prio
    }
    else {
        s_LastSearchBitmask = bitmask ? bitmask : BOOKMARK_BITMASK();
    }
    s_LastSearchStart = iLine;
    return s_LastSearchBitmask;
}


// Linear-scan fallback for change-history markers.
// Scintilla's SCI_MARKERNEXT walks LineMarkers only (scintilla/src/PerLine.cxx).
// Change-history markers (IDs 21-24) live in the separate change-history machinery
// and are reported via SCI_MARKERGET per-line but are NOT in LineMarkers, so we
// must linear-scan when the bitmask requests them.
static inline DocLn _MarkerNext(const DocLn iLine, const int bitmask)
{
    if (bitmask & CHANGE_HISTORY_MARKER_BITMASK()) {
        DocLn const lastLine = SciCall_GetLineCount();
        for (DocLn ln = iLine; ln <= lastLine; ++ln) {
            if (SciCall_MarkerGet(ln) & bitmask) {
                return ln;
            }
        }
        return NOT_FOUND_LN;
    }
    return SciCall_MarkerNext(iLine, bitmask);
}


void EditBookmarkNext(HWND hwnd, DocLn iLine)
{
    UNREFERENCED_PARAMETER(hwnd);

    DocLn const iStartLn = iLine;   // immune to consecutive-marker-skip mutation below

    int   bitmask = _RespectLastSearch(SciCall_MarkerGet(iLine), iLine);
    DocLn iNextLine = _MarkerNext(iLine + 1, bitmask);

    // skip consecutive change marker
    if (bitmask & CHANGE_HISTORY_MARKER_BITMASK()) {
        while ((iLine + 1) == iNextLine) {
            iNextLine = _MarkerNext(++iLine + 1, bitmask);
        }
    }

    if ((iNextLine == NOT_FOUND_LN) && (iStartLn > 0)) {
        iNextLine = _MarkerNext(0, bitmask); // wrap around
    }

    if (iNextLine == NOT_FOUND_LN) { // find any bookmark
        bitmask = ALL_MARKERS_BITMASK();
        iNextLine = _MarkerNext(iLine + 1, bitmask);
        if ((iNextLine == NOT_FOUND_LN) && (iStartLn > 0)) {
            iNextLine = _MarkerNext(0, bitmask); // wrap around
        }
    }

    if (iNextLine == NOT_FOUND_LN) {  // find change history marker
        bitmask = CHANGE_HISTORY_MARKER_BITMASK();
        iNextLine = _MarkerNext(iLine + 1, bitmask);
        if ((iNextLine == NOT_FOUND_LN) && (iStartLn > 0)) {
            iNextLine = _MarkerNext(0, bitmask); // wrap around
        }
    }

    if (iNextLine != NOT_FOUND_LN) {
        _RespectLastSearch(bitmask, iNextLine); // reset
        SciCall_GotoLine(iNextLine);
    }
}

//=============================================================================
//
//  EditBookmarkPrevious()
//
// Linear-scan fallback for change-history markers; see _MarkerNext above.
static inline DocLn _MarkerPrevious(const DocLn iLine, const int bitmask)
{
    if (bitmask & CHANGE_HISTORY_MARKER_BITMASK()) {
        for (DocLn ln = iLine; ln >= 0; --ln) {
            if (SciCall_MarkerGet(ln) & bitmask) {
                return ln;
            }
        }
        return NOT_FOUND_LN;
    }
    return SciCall_MarkerPrevious(iLine, bitmask);
}

void EditBookmarkPrevious(HWND hwnd, DocLn iLine)
{
    UNREFERENCED_PARAMETER(hwnd);

    DocLn const docLnCount = SciCall_GetLineCount();
    DocLn const iStartLn = iLine;   // immune to consecutive-marker-skip mutation below

    int bitmask = _RespectLastSearch(SciCall_MarkerGet(iLine), iLine);
    iLine = (iLine <= 0) ? docLnCount + 1 : iLine;
    DocLn iPrevLine = _MarkerPrevious(iLine - 1, bitmask);

    // skip consecutive change marker
    if (bitmask & CHANGE_HISTORY_MARKER_BITMASK()) {
        while ((iLine - 1) == iPrevLine) {
            iPrevLine = _MarkerPrevious(--iLine - 1, bitmask);
        }
    }

    if ((iPrevLine == NOT_FOUND_LN) && (iStartLn < docLnCount)) {
        iPrevLine = _MarkerPrevious(docLnCount, bitmask); // wrap around
    }

    if (iPrevLine == NOT_FOUND_LN) { // find any bookmark
        bitmask = ALL_MARKERS_BITMASK();
        iPrevLine = _MarkerPrevious(iLine - 1, bitmask);
        if ((iPrevLine == NOT_FOUND_LN) && (iStartLn < docLnCount)) {
            iPrevLine = _MarkerPrevious(docLnCount, bitmask); // wrap around
        }
    }

    if (iPrevLine == NOT_FOUND_LN) { // find change history marker
        bitmask = CHANGE_HISTORY_MARKER_BITMASK();
        iPrevLine = _MarkerPrevious(iLine - 1, bitmask);
        if ((iPrevLine == NOT_FOUND_LN) && (iStartLn < docLnCount)) {
            iPrevLine = _MarkerPrevious(docLnCount, bitmask); // wrap around
        }
    }

    if (iPrevLine != NOT_FOUND_LN) {
        // find beginning of consecutive change marker
        int const bm = bitmask & CHANGE_HISTORY_MARKER_BITMASK();
        while ((--iPrevLine >= 0) && (bm & SciCall_MarkerGet(iPrevLine))) {}
        _RespectLastSearch(bitmask, iPrevLine + 1); // reset
        SciCall_GotoLine(iPrevLine + 1);
    }
}


//=============================================================================
//
//  EditBookmarkToggle()
//
void EditBookmarkToggle(HWND hwnd, const DocLn ln, const int modifiers)
{
    UNREFERENCED_PARAMETER(hwnd);
    int const all = ALL_MARKERS_BITMASK();
    int const bitmask = SciCall_MarkerGet(ln) & all;
    bool const bookmark = static_cast<bool>(bitmask & BOOKMARK_BITMASK());
    if (bookmark) {
        SciCall_MarkerDelete(ln, MARKER_NP3_BOOKMARK); // unset
    }
    else {
        if (bitmask) {
            for (int m = MARKER_NP3_1; m < MARKER_NP3_BOOKMARK; ++m) {
                if (bitmask & (1 << m)) {
                    SciCall_MarkerDeleteAll(m);
                }
            }
        }
        if (!bitmask || (bitmask == OCC_INVISIBLE_BITMASK())) {
            SciCall_MarkerAdd(ln, MARKER_NP3_BOOKMARK); // set
        }
    }
    if (modifiers & SCMOD_ALT) {
        SciCall_GotoLine(ln);
    }
}


//==============================================================================
//
//  Folding Functions
//
//
#define FOLD_CHILDREN SCMOD_CTRL
#define FOLD_SIBLINGS SCMOD_SHIFT

inline bool _FoldToggleNode(const DocLn ln, const FOLD_ACTION action)
{
    bool const fExpanded = SciCall_GetFoldExpanded(ln);
    if ((action == FOLD_ACTION::SNIFF) || ((action == FOLD_ACTION::FOLD) && fExpanded) || ((action == FOLD_ACTION::EXPAND) && !fExpanded)) {
        SciCall_ToggleFold(ln);
        return true;
    }
    return false;
}


void EditFoldPerformAction(DocLn ln, int mode, FOLD_ACTION action)
{
    if (action == FOLD_ACTION::SNIFF) {
        action = SciCall_GetFoldExpanded(ln) ? FOLD_ACTION::FOLD : FOLD_ACTION::EXPAND;
    }
    if (mode & (FOLD_CHILDREN | FOLD_SIBLINGS)) {
        // ln/lvNode: line and level of the source of this fold action
        DocLn const lnNode = ln;
        int const lvNode = SciCall_GetFoldLevel(lnNode) & SC_FOLDLEVELNUMBERMASK;
        DocLn const lnTotal = SciCall_GetLineCount();

        // lvStop: the level over which we should not cross
        int lvStop = lvNode;

        if (mode & FOLD_SIBLINGS) {
            ln = SciCall_GetFoldParent(lnNode) + 1;  // -1 + 1 = 0 if no parent
            --lvStop;
        }

        for (; ln < lnTotal; ++ln) {
            int lv = SciCall_GetFoldLevel(ln);
            bool const fHeader = lv & SC_FOLDLEVELHEADERFLAG;
            lv &= SC_FOLDLEVELNUMBERMASK;

            if (lv < lvStop || (lv == lvStop && fHeader && ln != lnNode)) {
                return;
            }
            if (fHeader && (lv == lvNode || (lv > lvNode && mode & FOLD_CHILDREN))) {
                _FoldToggleNode(ln, action);
            }
        }
    } else {
        _FoldToggleNode(ln, action);
    }
}


void EditToggleFolds(FOLD_ACTION action, bool bForceAll)
{
    DocLn const iBegLn = SciCall_LineFromPosition(SciCall_GetSelectionStart());
    DocLn const iEndLn = SciCall_LineFromPosition(SciCall_GetSelectionEnd());

    if (bForceAll) {
        SciCall_FoldAll(static_cast<int>(action));
    } else { // in selection
        if (iBegLn == iEndLn) {
            // single line
            DocLn const ln = (SciCall_GetFoldLevel(iBegLn) & SC_FOLDLEVELHEADERFLAG) ? iBegLn : SciCall_GetFoldParent(iBegLn);
            if (_FoldToggleNode(ln, action)) {
                SciCall_ScrollCaret();
            }
        } else {
            // selection range spans at least two lines
            bool fToggled = bForceAll;
            for (DocLn ln = iBegLn; ln <= iEndLn; ++ln) {
                if (SciCall_GetFoldLevel(ln) & SC_FOLDLEVELHEADERFLAG) {
                    fToggled |= _FoldToggleNode(ln, action);
                }
            }
            if (fToggled) {
                Sci_ScrollSelectionToView();
            }
        }
    }
    Sci_ColouriseAll();
}


void EditFoldClick(DocLn ln, int mode)
{
    static struct {
        DocLn  ln;
        int    mode;
        LONG64 iTickCount;
    } prev = { 0, 0, 0 };

    bool fGotoFoldPoint = mode & FOLD_SIBLINGS;

    if (!(SciCall_GetFoldLevel(ln) & SC_FOLDLEVELHEADERFLAG)) {
        // Not a fold point: need to look for a double-click
        if ((prev.ln == ln) && (prev.mode == mode) &&
                ((GetTicks_ms() - prev.iTickCount) <= GetDoubleClickTime())) {
            prev.ln = NOT_FOUND_LN;  // Prevent re-triggering on a triple-click

            ln = SciCall_GetFoldParent(ln);

            if (ln >= 0 && SciCall_GetFoldExpanded(ln)) {
                fGotoFoldPoint = true;
            } else {
                return;
            }
        } else {
            // Save the info needed to match this click with the next click
            prev.ln = ln;
            prev.mode = mode;
            prev.iTickCount = GetTicks_ms();
            return;
        }
    }

    EditFoldPerformAction(ln, mode, FOLD_ACTION::SNIFF);

    if (fGotoFoldPoint) {
        EditJumpTo(ln + 1, 0);
    }
}


void EditFoldCmdKey(FOLD_MOVE move, FOLD_ACTION action)
{
    if (FocusedView.CodeFoldingAvailable && FocusedView.ShowCodeFolding) {
        DocLn ln = Sci_GetCurrentLineNumber();

        // Jump to the next visible fold point
        if (move == FOLD_MOVE::DOWN) {
            DocLn const lnTotal = SciCall_GetLineCount();
            for (ln = ln + 1; ln < lnTotal; ++ln) {
                if ((SciCall_GetFoldLevel(ln) & SC_FOLDLEVELHEADERFLAG) && SciCall_GetLineVisible(ln)) {
                    EditJumpTo(ln + 1, 0);
                    return;
                }
            }
        } else if (move == FOLD_MOVE::UP) { // Jump to the previous visible fold point
            for (ln = ln - 1; ln >= 0; --ln) {
                if ((SciCall_GetFoldLevel(ln) & SC_FOLDLEVELHEADERFLAG) && SciCall_GetLineVisible(ln)) {
                    EditJumpTo(ln + 1, 0);
                    return;
                }
            }
        }

        // Perform a fold/unfold operation
        DocLn const iBegLn = SciCall_LineFromPosition(SciCall_GetSelectionStart());
        DocLn const iEndLn = SciCall_LineFromPosition(SciCall_GetSelectionEnd());

        // selection range must span at least two lines for action
        if (iBegLn != iEndLn) {
            EditToggleFolds(action, false);
        } else {
            ln = (SciCall_GetFoldLevel(iBegLn) & SC_FOLDLEVELHEADERFLAG) ? iBegLn : SciCall_GetFoldParent(iBegLn);
            if (action != FOLD_ACTION::SNIFF) {
                if (_FoldToggleNode(ln, action)) {
                    SciCall_ScrollCaret();
                }
            }
        }
    }
}

///   End of Edit.cpp   ///
