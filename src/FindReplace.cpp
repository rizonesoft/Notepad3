// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* FindReplace.cpp                                                             *
*   Find/Replace and occurrence matching                                      *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/


#include <algorithm>
#include <string>
#include <utility>
#include <vector>


#include "Helpers.h"

#include <cassert>
#include <shlwapi.h>
#include <commctrl.h>

#include "Dialogs.h"
#include "Edit.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Styles.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"


//=============================================================================

static bool s_bSwitchedFindReplace = false;

static int s_xFindReplaceDlgSave;
static int s_yFindReplaceDlgSave;

static std::wstring s_currentFindPattern;
static EDITFINDREPLACE s_FindReplaceData = INIT_EFR_DATA;

static bool _SetSearchFlags(HWND hwnd, LPEDITFINDREPLACE lpefr);
static void EditMarkAll(LPCWSTR wchFind, int sFlags, DocPos rangeStart, DocPos rangeEnd, bool bMultiSel);
static void _TransformReplaceBackslashes(LPSTR pszInput, bool bRegEx, int* iReplaceMsg);
void FindReplaceInit()
{
    s_currentFindPattern.clear();
}

void FindReplaceRelease()
{
    std::wstring{}.swap(s_currentFindPattern);
    ReleaseEFR(&s_FindReplaceData);
}

bool IsFindPatternEmpty()
{
    return s_currentFindPattern.empty();
}

//=============================================================================
//
//  GetFindPattern()
//
LPCWSTR GetFindPattern()
{
    return s_currentFindPattern.c_str();
}

//=============================================================================
//
//  SetFindPattern()
//
void SetFindPattern(LPCWSTR wchFindPattern)
{
    std::wstring pattern(wchFindPattern ? wchFindPattern : L"");
    s_currentFindPattern.swap(pattern);
}

//=============================================================================
//
//  SetFindPatternMB()
//
static bool SetFindPatternMB(LPCSTR chFindPattern)
{
    std::string_view const input(chFindPattern ? chFindPattern : "");
    std::wstring pattern;
    if (ReadConvertedText(pattern, input.size(), [input](LPWSTR buffer, int capacity) {
            return MultiByteToWideChar(CP_UTF8, 0, input.data(), static_cast<int>(input.size()), buffer, capacity);
        }) == ERROR_SUCCESS) {
        s_currentFindPattern.swap(pattern);
        return true;
    }
    DiagLog(L"Find pattern conversion failed\n");
    return false;
}

//=============================================================================
//
//  LengthOfFindPattern()
//
size_t LengthOfFindPattern()
{
    return s_currentFindPattern.length();
}

//=============================================================================
//
// FindReplacePrepare()
//
LPEDITFINDREPLACE FindReplacePrepare()
{
    bool const dialogOpen = IsWindow(Globals.hwndDlgFindReplace);
    if (dialogOpen && !_SetSearchFlags(Globals.hwndDlgFindReplace, &s_FindReplaceData)) {
        return nullptr;
    }

    EDITFINDREPLACE next = dialogOpen ? s_FindReplaceData : Settings.EFR_Data;
    std::wstring settingsPattern;
    bool const updatePattern = (!dialogOpen || g_flagMatchText) && !IsFindPatternEmpty();
    if (updatePattern) {
        next.chFindPattern = s_currentFindPattern;
        if (!dialogOpen) {
            settingsPattern = s_currentFindPattern;
        }
    }
    if (g_flagMatchText) { // cmd line
        if (g_flagMatchText & 4) {
            next.fuFlags = (SCFIND_REGEXP | SCFIND_POSIX);
        } else {
            // /m without R flag: force text mode (clear regex flags) - fixes #5060
            next.fuFlags &= ~(SCFIND_REGEXP | SCFIND_POSIX);
        }
        if (g_flagMatchText & 8) {
            next.fuFlags |= SCFIND_MATCHCASE;
        }
        if (g_flagMatchText & 16) {
            next.fuFlags |= SCFIND_DOT_MATCH_ALL;
        }
        if (g_flagMatchText & 32) {
            next.bTransformBS = true;
        }
        next.bRegExprSearch = (next.fuFlags & SCFIND_REGEXP);
        next.bWildcardSearch = false;
        next.bReplaceClose = false;
    }
    if (dialogOpen) {
        Settings.EFR_Data = std::move(next);
        return &Settings.EFR_Data;
    }
    if (updatePattern) {
        Settings.EFR_Data.chFindPattern.swap(settingsPattern);
    }
    s_FindReplaceData = std::move(next);
    return &s_FindReplaceData;
}


//=============================================================================
//
// FindReplaceUseSelection()
//
LPEDITFINDREPLACE FindReplaceUseSelection()
{
    if (SciCall_IsSelectionEmpty()) {
        EditSelectWordAtPos(SciCall_GetCurrentPos(), true);
    }

    size_t const cchSelection = SciCall_GetSelText(nullptr);

    if (0 < cchSelection) {
        std::string selection(cchSelection, '\0');
        SciCall_GetSelText(selection.data());

        if (!SetFindPatternMB(selection.c_str())) {
            return nullptr;
        }
        LPEDITFINDREPLACE const lpefr = FindReplacePrepare();
        if (!lpefr) {
            return nullptr;
        }
        LPCWSTR const text = GetFindPattern();
        if (lpefr->chFindPattern != text) {
            lpefr->chFindPattern.assign(text);
        }
        return lpefr;
    }
    return nullptr;
}


void ReleaseEFR(LPEDITFINDREPLACE efr)
{
    std::wstring{}.swap(efr->chFindPattern);
    std::wstring{}.swap(efr->chReplaceTemplate);
}

static void _PersistFindReplaceData(LPEDITFINDREPLACE working)
{
    std::wstring previousFind = std::move(Settings.EFR_Data.chFindPattern);
    std::wstring previousReplace = std::move(Settings.EFR_Data.chReplaceTemplate);
    Settings.EFR_Data = std::move(*working);
    working->chFindPattern = std::move(previousFind);
    working->chReplaceTemplate = std::move(previousReplace);
}


//=============================================================================
//
//  Delay Message Queue Handling  (TODO: MultiThreading)
//

static std::vector<CmdMessageQueue_t> MessageQueue; // entries stay queued; a delay of -1 is idle

// ----------------------------------------------------------------------------

static bool _MQ_IsSameCmd(const CmdMessageQueue_t& mqc1, const CmdMessageQueue_t& mqc2)
{
    return (mqc1.cmd == mqc2.cmd)
        && (mqc1.hwnd == mqc2.hwnd)
        && (mqc1.wparam == mqc2.wparam)
        && (mqc1.lparam == mqc2.lparam);
}
// ----------------------------------------------------------------------------



#define _MQ_TIMER_CYCLE (USER_TIMER_MINIMUM << 1)
#define _MQ_STD  (_MQ_TIMER_CYCLE << 2)
static constexpr int _MQ_ms2cycl(int ms) noexcept { return (ms + USER_TIMER_MINIMUM) / _MQ_TIMER_CYCLE; }
#define _MQ_ASAP 0

static void  _MQ_AppendCmd(CmdMessageQueue_t* const pMsgQCmd, int cycles)
{
    if (!pMsgQCmd) { return; }

    cycles = std::clamp<int>(cycles, 0, _MQ_ms2cycl(60000));

    auto const pmqc = std::ranges::find_if(MessageQueue,
                                           [pMsgQCmd](const CmdMessageQueue_t& mqc) { return _MQ_IsSameCmd(mqc, *pMsgQCmd); });

    if (pmqc == MessageQueue.end()) { // NOT found, create new one
        MessageQueue.push_back(*pMsgQCmd);
        MessageQueue.back().delay = cycles;
    } else {
        if ((pmqc->delay > 0) && (cycles > 0)) {
            pmqc->delay = (pmqc->delay + cycles) >> 1; // median delay
        } else {
            pmqc->delay = cycles;
        }
    }
    if (0 == cycles) {
        PostMessage(pMsgQCmd->hwnd, pMsgQCmd->cmd, pMsgQCmd->wparam, pMsgQCmd->lparam);
    }
}
// ----------------------------------------------------------------------------


// ----------------------------------------------------------------------------
//
// called by MarkAll Timer
//
// TIMERPROC
static void CALLBACK MQ_ExecuteNext(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(hwnd);    // must be main wnd
    UNREFERENCED_PARAMETER(uMsg);    // must be WM_TIMER
    UNREFERENCED_PARAMETER(idEvent); // must be pTimerIdentifier
    UNREFERENCED_PARAMETER(dwTime);  // This is the value returned by the GetTickCoun(t)) function

    for (CmdMessageQueue_t& mqc : MessageQueue) {
        if (mqc.delay >= 0) {
            --(mqc.delay);
        }
        if (mqc.delay == 0) {
            if (IsWindow(mqc.hwnd)) {
                PostMessage(mqc.hwnd, mqc.cmd, mqc.wparam, mqc.lparam);
            }
        }
    }
}



//=============================================================================
//
//  _SyncBoolOpt() / _SyncFlagOpt() - take a dialog check-box state over into the F/R data
//
static void _SyncBoolOpt(HWND hwnd, int idButton, bool* const pbOpt, bool* const pbChanged)
{
    bool const bChecked = IsButtonChecked(hwnd, idButton);
    if (bChecked != *pbOpt) {
        *pbOpt = bChecked;
        *pbChanged = true;
    }
}

static void _SyncFlagOpt(HWND hwnd, int idButton, UINT* const puFlags, const UINT flag, bool* const pbChanged)
{
    bool const bChecked = IsButtonChecked(hwnd, idButton);
    if (bChecked != ((*puFlags & flag) != 0)) {
        *puFlags = bChecked ? (*puFlags | flag) : (*puFlags & ~flag);
        *pbChanged = true;
    }
}


//=============================================================================
//
//  _SetSearchFlags()
//
static bool _ReadFindReplaceText(HWND hwndCtl, std::wstring& text)
{
    // The edit text can differ from a stale MRU selection.
    if (!hwndCtl || !IsWindow(hwndCtl)) {
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    int const length = GetWindowTextLengthW(hwndCtl);
    if (length < 0 || (length == 0 && GetLastError() != ERROR_SUCCESS)) {
        return false;
    }
    std::wstring copied;
    if (ReadTruncatingText(copied, static_cast<size_t>(length), [hwndCtl](LPWSTR buffer, int capacity) {
            return GetWindowTextW(hwndCtl, buffer, capacity);
        }) != ERROR_SUCCESS || copied.size() != static_cast<size_t>(length)) {
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    int const finalLength = GetWindowTextLengthW(hwndCtl);
    if (finalLength != length || (finalLength == 0 && GetLastError() != ERROR_SUCCESS) || !IsWindow(hwndCtl)) {
        return false;
    }
    text.swap(copied);
    return true;
}

static bool _SetFindComboTextMB(HWND hwnd, LPCSTR text)
{
    if (text) {
        std::string_view const input(text);
        std::wstring wide;
        HWND const control = GetDlgItem(hwnd, IDC_FINDTEXT);
        if (ReadConvertedText(wide, input.size(), [input](LPWSTR buffer, int capacity) {
                return MultiByteToWideChar(Encoding_SciCP, 0, input.data(), static_cast<int>(input.size()), buffer, capacity);
            }) == ERROR_SUCCESS &&
            control && SetWindowTextW(control, wide.c_str())) {
            return true;
        }
    }
    DiagLog(L"Find/replace dialog text preparation failed\n");
    return false;
}

static bool _SetSearchFlags(HWND hwnd, LPEDITFINDREPLACE lpefr)
{
    if (hwnd && lpefr) {

        HWND const replacementCtl = GetDlgItem(hwnd, IDC_REPLACETEXT);
        bool const bIsFindDlg = (replacementCtl == nullptr);
        std::wstring findText;
        std::wstring replaceText;
        if (!_ReadFindReplaceText(GetDlgItem(hwnd, IDC_FINDTEXT), findText) ||
            (!bIsFindDlg && !_ReadFindReplaceText(replacementCtl, replaceText))) {
            DiagLog(L"Find/replace dialog synchronization failed\n");
            return false;
        }
        bool const findChanged = findText != lpefr->chFindPattern;
        bool const replaceChanged = !bIsFindDlg && replaceText != lpefr->chReplaceTemplate;
        if (findChanged) {
            lpefr->chFindPattern.swap(findText);
        }
        if (replaceChanged) {
            lpefr->chReplaceTemplate.swap(replaceText);
        }
        lpefr->bStateChanged |= findChanged || replaceChanged;

        _SyncFlagOpt(hwnd, IDC_FINDCASE, &lpefr->fuFlags, SCFIND_MATCHCASE, &lpefr->bStateChanged);
        _SyncFlagOpt(hwnd, IDC_FINDWORD, &lpefr->fuFlags, SCFIND_WHOLEWORD, &lpefr->bStateChanged);

        if (IsDialogControlEnabled(hwnd, IDC_FINDTRANSFORMBS)) {
            _SyncBoolOpt(hwnd, IDC_FINDTRANSFORMBS, &lpefr->bTransformBS, &lpefr->bStateChanged);
        }

        _SyncFlagOpt(hwnd, IDC_FINDSTART, &lpefr->fuFlags, SCFIND_WORDSTART, &lpefr->bStateChanged);

        // regular expression option and its search flag change together
        bool const bRegExChecked = IsButtonChecked(hwnd, IDC_FINDREGEXP);
        if (bRegExChecked != lpefr->bRegExprSearch) {
            lpefr->bRegExprSearch = bRegExChecked;
            lpefr->fuFlags = bRegExChecked ? (lpefr->fuFlags | SCFIND_REGEXP) : (lpefr->fuFlags & ~static_cast<UINT>(SCFIND_REGEXP));
            lpefr->bStateChanged = true;
        }

        if (IsDialogControlEnabled(hwnd, IDC_DOT_MATCH_ALL)) {
            _SyncFlagOpt(hwnd, IDC_DOT_MATCH_ALL, &lpefr->fuFlags, SCFIND_DOT_MATCH_ALL, &lpefr->bStateChanged);
        }

        // force consistency
        if (lpefr->bRegExprSearch) {
            CheckDlgButton(hwnd, IDC_WILDCARDSEARCH, BST_UNCHECKED);
        }
        bool const bWildcardChecked = IsButtonChecked(hwnd, IDC_WILDCARDSEARCH);
        if (bWildcardChecked != lpefr->bWildcardSearch) {
            lpefr->bWildcardSearch = bWildcardChecked;
            lpefr->bStateChanged = true;
        }
        if (bWildcardChecked) {
            if (!(lpefr->fuFlags & SCFIND_REGEXP)) {
                lpefr->fuFlags |= SCFIND_REGEXP; // wild-card search based on RegExpr
                lpefr->bStateChanged = true;
            }
        } else if ((lpefr->fuFlags & SCFIND_REGEXP) && !lpefr->bRegExprSearch) {
            lpefr->fuFlags &= ~static_cast<UINT>(SCFIND_REGEXP);
            lpefr->bStateChanged = true;
        }

        _SyncBoolOpt(hwnd, IDC_NOWRAP, &lpefr->bNoFindWrap, &lpefr->bStateChanged);
        _SyncBoolOpt(hwnd, IDC_ALL_OCCURRENCES, &lpefr->bMarkOccurences, &lpefr->bStateChanged);
        _SyncBoolOpt(hwnd, IDC_INST_INCR_SEARCH, &lpefr->bInstantIncrementalSearch, &lpefr->bStateChanged);

        // close dialog after find resp. replace
        _SyncBoolOpt(hwnd, IDC_FINDCLOSE, bIsFindDlg ? &lpefr->bFindClose : &lpefr->bReplaceClose, &lpefr->bStateChanged);
        return true;
    }
    return false;
}


// Wildcard search uses the regexp engine to perform a simple search with * ? as wildcards
// instead of more advanced and user-unfriendly RegExpr syntax
// for speed, we only need POSIX syntax here
static bool _EscapeWildcards(wchar_t* wchFind, size_t cch, LPEDITFINDREPLACE lpefr)
{
    if (cch > (SIZE_MAX / sizeof(wchar_t) - 1) / 2) {
        return false;
    }
    auto* const wchWildcardEscaped = static_cast<wchar_t*>(AllocMem(((cch<<1) + 1) * sizeof(wchar_t), HEAP_ZERO_MEMORY));
    if (wchWildcardEscaped) {

        size_t iSource = 0;
        size_t iDest = 0;

        bool bEsc = false;
        while ((iSource < cch) && (wchFind[iSource] != L'\0')) {
            wchar_t c = wchFind[iSource];
            if (c == L'*' && !bEsc) {
                wchWildcardEscaped[iDest++] = L'.';
            } else if (c == L'?' && !bEsc) {
                c = L'.';
            } else if (c == L'\\' && !bEsc) {
                bEsc = true;
            }
            else if (
                (c == L'^' ||
                 c == L'$' ||
                 c == L'(' ||
                 c == L')' ||
                 c == L'[' ||
                 c == L']' ||
                 c == L'{' ||
                 c == L'}' ||
                 //~c == L'.' ||
                 c == L'+' ||
                 c == L'|'
                ) ) {
                if (!bEsc) {
                    wchWildcardEscaped[iDest++] = L'\\';
                } else {
                    bEsc = false;
                }
            } else if (bEsc) {
                //~wchWildcardEscaped[iDest++] = L'\\'; ~ don't esc' backslash here
                bEsc = false;
            }
            wchWildcardEscaped[iDest++] = c;
            ++iSource;
        }

        HRESULT const result = StringCchCopyN(wchFind, cch, wchWildcardEscaped, (cch << 1) + 1);
        FreeMem(wchWildcardEscaped);
        if (SUCCEEDED(result)) {
            lpefr->fuFlags |= SCFIND_REGEXP;
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  _EditGetFindStrg()
//
// Empty when there is no pattern or its preparation failed.
static std::wstring _EditGetFindStrg(HWND hwnd, const LPEDITFINDREPLACE lpefr, bool bFillEmpty, bool* failed = nullptr)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (failed) {
        *failed = true;
    }
    if (!lpefr) {
        return {};
    }
    std::wstring find = (lpefr->chFindPattern.empty() && bFillEmpty)
        ? s_currentFindPattern : lpefr->chFindPattern;

    if (find.empty() && bFillEmpty) {
        std::wstring buffer(static_cast<size_t>(FNDRPL_BUFFER) + 1, L'\0');
        if (Settings.SearchByClipboardIfEmpty) {
            EditGetClipboardW(buffer.data(), buffer.size());
        }
        if (buffer[0] == L'\0') {
            buffer = MRU_Enum(Globals.pMRUfind, 0);
            if (buffer.size() > static_cast<size_t>(FNDRPL_BUFFER)) { buffer.resize(FNDRPL_BUFFER); }
        }
        find.assign(buffer.c_str()); // c_str() cuts at the terminator; the buffer is padded
    }
    if (find.empty()) {
        if (failed) {
            *failed = false;
        }
        return {};
    }

    if (find.length() >= STRSAFE_MAX_CCH) {
        DiagLog(L"Find pattern preparation failed: unable to update dialog data\n");
        return {};
    }
    lpefr->chFindPattern = find;
    s_currentFindPattern = find;

    if (lpefr->bWildcardSearch) {
        size_t const capacity = std::max<size_t>((find.size() * 2) + 2, static_cast<size_t>(FNDRPL_BUFFER)) + 1;
        find.resize(capacity, L'\0');
        if (!_EscapeWildcards(find.data(), find.size(), lpefr)) {
            DiagLog(L"Find pattern preparation failed: wildcard transformation\n");
            return {};
        }
        find.resize(wcslen(find.c_str()));
    }

    bool const bIsRegEx = (lpefr->fuFlags & SCFIND_REGEXP);
    if (lpefr->bTransformBS && !bIsRegEx) {
        find.resize(UnSlashW(find.data(), CP_UTF8));
    }
    if (failed) {
        *failed = false;
    }
    return find;
}


//=============================================================================
//
//  _GetReplaceString()
//
static char* _GetReplaceString(HWND hwnd, CLPCEDITFINDREPLACE lpefr, int* iReplaceMsg)
{
    char* pszReplace = nullptr; // replace text of arbitrary size
    if (Settings.ReplaceByClipboardTag && (wcscmp(lpefr->chReplaceTemplate.c_str(), L"^c")) == 0)
    {
        *iReplaceMsg = SciCall_GetChangeHistory() ? SCI_REPLACETARGETMINIMAL : SCI_REPLACETARGET;
        pszReplace = EditGetClipboardText(hwnd, true, nullptr, nullptr);
    }
    else {
        int const bytes = WideCharToMultiByte(CP_UTF8, 0, lpefr->chReplaceTemplate.c_str(), -1, nullptr, 0, nullptr, nullptr);
        if (bytes <= 0) {
            return nullptr;
        }
        int const cch = std::max<int>(bytes, 256);
        pszReplace = static_cast<char*>(AllocMem(cch, HEAP_ZERO_MEMORY));
        if (pszReplace) {
            if (!WideCharToMultiByte(CP_UTF8, 0, lpefr->chReplaceTemplate.c_str(), -1, pszReplace, cch, nullptr, nullptr)) {
                FreeMem(pszReplace);
                return nullptr;
            }
            bool const bIsRegEx = (lpefr->fuFlags & SCFIND_REGEXP);
            if (lpefr->bTransformBS || bIsRegEx) {
                _TransformReplaceBackslashes(pszReplace, bIsRegEx, iReplaceMsg);
            }
        }
    }
    return pszReplace; // transfer ownership
}


//=============================================================================
//
//  _FindInTarget()
//
// ONIG_MISMATCH
#define NOT_FOUND ((DocPos)(-1LL))

enum class FR_UPD_MODES : int { FRMOD_IGNORE = 0, FRMOD_NORM, FRMOD_WRAPED };

static DocPos  _FindInTarget(LPCWSTR wchFind, int sFlags,
                             DocPos* begin, DocPos* end, bool bForceNext, FR_UPD_MODES fMode)
{
    // mark-all and replace-all call this once per match with the same pattern: convert it only when it changed
    static std::string  s_chFind;
    static std::wstring s_wchLastFind;
    static UINT         s_cpLastFind = 0; // code page of s_chFind, 0 if it does not hold s_wchLastFind converted

    DocPos iPos = NOT_FOUND;

    if (StrIsEmpty(wchFind)) {
        return iPos;
    }

    // remember original target range
    DocPos const saveTargetBeg = SciCall_GetTargetStart();
    DocPos const saveTargetEnd = SciCall_GetTargetEnd();

    DocPos const start = *begin;
    DocPos const stop  = *end;
    bool const bFindNext = (start <= stop); // else find previous

    DocPos len = -1;
    if ((s_cpLastFind == static_cast<UINT>(Encoding_SciCP)) && (s_wchLastFind == wchFind)) { // exact (ordinal) comparison
        len = static_cast<DocPos>(s_chFind.size());
    } else {
        s_cpLastFind = 0;
        int const size = WideCharToMultiByte(Encoding_SciCP, 0, wchFind, -1, nullptr, 0, nullptr, nullptr);
        if (size > 0) {
            // size counts the terminator, which the string holds itself
            s_chFind.assign(static_cast<size_t>(size) - 1, '\0');
            if (WideCharToMultiByte(Encoding_SciCP, 0, wchFind, -1, s_chFind.data(), size, nullptr, nullptr) == size) {
                s_wchLastFind = wchFind;
                s_cpLastFind = static_cast<UINT>(Encoding_SciCP);
                len = static_cast<DocPos>(s_chFind.size());
            }
        }
    }
    LPCSTR const chFind = s_chFind.c_str();

    // Clear a lingering regex warning so the post-call state reflects this search only. A failure status
    // stays for the main loop to report: a Replace All would otherwise lose a failed replacement.
    if (SciCall_GetStatus() == SC_STATUS_WARN_REGEX) {
        SciCall_SetStatus(SC_STATUS_OK);
    }

    // Scintilla treats a nonpositive pattern length as a match at the target start.
    if (len > 0) {
        SciCall_SetSearchFlags(sFlags);
        SciCall_SetTargetRange(start, stop);
        iPos = SciCall_SearchInTarget(len, chFind);

        // Leave the regex warning raised for the caller to consume.
        if ((sFlags & SCFIND_REGEXP) && SciCall_GetStatus() == SC_STATUS_WARN_REGEX) {
            SciCall_SetTargetRange(saveTargetBeg, saveTargetEnd);
            return NOT_FOUND;
        }

        // Advance past a zero-length regex match or an invalid position.
        bool const bZeroLenMatch = ((iPos == start) && (start == SciCall_GetTargetEnd()));
        bool       bValidPos = !(bForceNext && bZeroLenMatch) && Sci_IsPosValid(iPos);
        while (!bValidPos) {
            DocPos const newStart = (bFindNext ? SciCall_PositionAfter(iPos) : SciCall_PositionBefore(iPos));
            bool const   bProceed = (bFindNext ? (newStart < stop) : (newStart > stop)) && (newStart != iPos);
            if (bProceed) {
                SciCall_SetTargetRange(newStart, stop);
                iPos = SciCall_SearchInTarget(len, chFind);
            }
            else {
                iPos = NOT_FOUND;
            }
            bValidPos = Sci_IsPosValid(iPos); // NOT_FOUND is a valid pos
        }
    }

    if (iPos >= 0) {
        if (fMode != FR_UPD_MODES::FRMOD_IGNORE) {
            Globals.FindReplaceMatchFoundState = bFindNext ?
                                                 ((fMode == FR_UPD_MODES::FRMOD_WRAPED) ? FR_STATES::NXT_WRP_FND : FR_STATES::NXT_FND) :
                                                 ((fMode == FR_UPD_MODES::FRMOD_WRAPED) ? FR_STATES::PRV_WRP_FND : FR_STATES::PRV_FND);
        }
        // found in range, set begin and end of finding
        *begin = SciCall_GetTargetStart();
        *end = SciCall_GetTargetEnd();
    } else {
        if (fMode != FR_UPD_MODES::FRMOD_IGNORE) {
            Globals.FindReplaceMatchFoundState = (fMode != FR_UPD_MODES::FRMOD_WRAPED) ? (bFindNext ? FR_STATES::NXT_NOT_FND : FR_STATES::PRV_NOT_FND) : FR_STATES::FND_NOP;
        }
    }

    SciCall_SetTargetRange(saveTargetBeg, saveTargetEnd); // restore original target range

    return iPos;
}

DocPos EditFindInTarget(LPCWSTR wchFind, int sFlags, DocPos* begin, DocPos* end, bool bForceNext)
{
    return _FindInTarget(wchFind, sFlags, begin, end, bForceNext, FR_UPD_MODES::FRMOD_IGNORE);
}


//=============================================================================
//
//  _FindHasMatch()
//
enum class RegExResult_t : int { MATCH = 0, NO_MATCH = 1, INVALID = 2 };

static RegExResult_t _FindHasMatch(HWND hwnd, const LPEDITFINDREPLACE lpefr, DocPos iStartPos, bool bMarkAll)
{
    DocPos const iTextEnd = Sci_GetDocEndPosition();
    DocPos start = iStartPos;
    DocPos end = iTextEnd;

    int const sFlags = static_cast<int>(lpefr->fuFlags);
    std::wstring const find = _EditGetFindStrg(hwnd, lpefr, false);
    LPCWSTR const wchFind = find.c_str();
    DocPos const iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_IGNORE);
    bool const   bRegexInvalid = StrIsNotEmpty(wchFind) && (sFlags & SCFIND_REGEXP) && Sci_ConsumeRegexWarnStatus();

    if (bMarkAll) {
        EditClearAllOccurrenceMarkers(hwnd);
        if (iPos >= 0) {
            EditMarkAll(wchFind, sFlags, 0, iTextEnd, false);
            if (FocusedView.HideNonMatchedLines) {
                // Lines hidden by the previous match set may now be headers.
                SciCall_FoldAll(static_cast<int>(FOLD_ACTION::EXPAND));
                EditFoldMarkedLineRange(lpefr->hwnd, true);
            }
        } else if (FocusedView.HideNonMatchedLines) {
            EditToggleView(lpefr->hwnd);
        }
    }
    return ((iPos >= 0) ? RegExResult_t::MATCH : (bRegexInvalid ? RegExResult_t::INVALID : RegExResult_t::NO_MATCH));
}


//=============================================================================
//
//  _DelayMarkAll()
//
//
static void  _DelayMarkAll(int delay)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndDlgFindReplace, IDT_TIMER_CALLBACK_MRKALL, 0LL);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}

//=============================================================================

static bool s_SaveMarkOccurrences = false;
static bool s_SaveMarkMatchVisible = false;

//=============================================================================
//
//  EditBoxForPasteFixes()
//  Single-line EDIT's default WM_PASTE truncates at the first line break;
//  EM_REPLACESEL inserts multi-line clipboard text unchanged.
//
static LRESULT CALLBACK EditBoxForPasteFixes(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                             UINT_PTR uIdSubclass, DWORD_PTR dwRefData) noexcept
{
    UNREFERENCED_PARAMETER(dwRefData);

    switch (uMsg) {
    case WM_PASTE: {
        // copy first: EM_REPLACESEL synchronously triggers the incremental search,
        // which must not run while the clipboard is held open
        WCHAR wchBuffer[FNDRPL_BUFFER] = { L'\0' };
        EditGetClipboardW(wchBuffer, COUNTOF(wchBuffer));
        if (StrIsNotEmpty(wchBuffer)) {
            SendMessage(hwnd, EM_REPLACESEL, static_cast<WPARAM>(TRUE), reinterpret_cast<LPARAM>(wchBuffer));
            return 0;
        }
    } break;

    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, EditBoxForPasteFixes, uIdSubclass);
        break;

    default:
        break;
    }
    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}


//=============================================================================
//
//  _ShowZeroLengthCallTip()
//
static void _ShowZeroLengthCallTip(DocPos iPosition)
{
    char chZeroLenCT[80] = { '\0' };
    GetLngStringW2MB(IDS_MUI_ZERO_LEN_MATCH, chZeroLenCT, COUNTOF(chZeroLenCT));
    SciCall_CallTipShow(iPosition, chZeroLenCT);
}


//=============================================================================
//
//  _EnableFRDlgCtrls()
//
static bool _EnableFRDlgCtrls(HWND hwnd) {

    bool const bEmptyFnd = ComboBox_GetTextLengthEx(hwnd, IDC_FINDTEXT) == 0 /*|| ComboBox_GetCurSelEx(hwnd, IDC_FINDTEXT) != CB_ERR)*/;
    bool const bEmptyRpl = ComboBox_GetTextLengthEx(hwnd, IDC_REPLACETEXT) == 0 /*|| ComboBox_GetCurSelEx(hwnd, IDC_REPLACETEXT) != CB_ERR)*/;
    bool const bEmptySel = (SciCall_IsSelectionEmpty() || Sci_IsMultiOrRectangleSelection());

    DialogEnableControl(hwnd, IDOK, !bEmptyFnd);
    DialogEnableControl(hwnd, IDC_FINDPREV, !bEmptyFnd);
    DialogEnableControl(hwnd, IDC_REPLACE, !bEmptyFnd);
    DialogEnableControl(hwnd, IDC_REPLACEALL, !bEmptyFnd);
    DialogEnableControl(hwnd, IDC_REPLACEINSEL, !bEmptyFnd && !bEmptySel);
    DialogEnableControl(hwnd, IDC_SWAPSTRG, !bEmptyFnd || !bEmptyRpl);

    return !bEmptyFnd;
}


//=============================================================================
//
//  _AddPatternToComboMRU()
//  Insert pszItem at the top of a CBS_DROPDOWN combo's list without touching
//  its edit field (no CBN_EDITCHANGE side-effects).
//
static void _AddPatternToComboMRU(HWND hwnd, int nIDDlgItem, LPCWSTR pszItem)
{
    if (StrIsEmpty(pszItem)) { return; }
    HWND const hwndCtl = GetDlgItem(hwnd, nIDDlgItem);
    int const  idx     = static_cast<int>(SendMessage(hwndCtl, CB_FINDSTRINGEXACT, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(pszItem)));
    if (idx != CB_ERR) {
        SendMessage(hwndCtl, CB_DELETESTRING, static_cast<WPARAM>(idx), 0);
    }
    SendMessage(hwndCtl, CB_INSERTSTRING, 0, reinterpret_cast<LPARAM>(pszItem));
}


//=============================================================================
//
//  EditFindReplaceDlgProc()
//
struct FindReplaceDlgInit {
    LPEDITFINDREPLACE pEfrData;
    const FindReplaceDlgRestore* pRestore;
};

static void _RestoreFindReplaceDlgPosition(HWND hwnd, const RECT* pPreviousRect)
{
    MONITORINFO mi = { sizeof(mi) };
    if (IsRectEmpty(pPreviousRect) ||
            !GetMonitorInfo(MonitorFromRect(pPreviousRect, MONITOR_DEFAULTTONEAREST), &mi)) {
        return;
    }

    // The first move can resize the dialog via WM_DPICHANGED. Fit it again using the new size.
    for (int i = 0; i < 2; ++i) {
        RECT rc;
        if (!GetWindowRect(hwnd, &rc)) {
            return;
        }
        LONG const x = std::max<long>(mi.rcWork.left, std::min<long>(pPreviousRect->left, mi.rcWork.right - (rc.right - rc.left)));
        LONG const y = std::max<long>(mi.rcWork.top, std::min<long>(pPreviousRect->top, mi.rcWork.bottom - (rc.bottom - rc.top)));
        if (rc.left == x && rc.top == y) {
            break;
        }
        SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}


// A history entry cut to the dialog's buffer size.
static std::wstring _ReadFindReplaceMRU(LPMRULIST pmru, int index)
{
    std::wstring text = MRU_Enum(pmru, index);
    if (text.size() >= static_cast<size_t>(FNDRPL_BUFFER)) { text.resize(FNDRPL_BUFFER - 1); }
    return text;
}


static INT_PTR CALLBACK EditFindReplaceDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    static LPEDITFINDREPLACE s_pEfrData = nullptr;

    static bool s_bIsReplaceDlg = false;
    static bool s_bHasReplacementDraft = false;
    static bool s_bRestoreFocusedView = false;

    static UINT_PTR pTimerIdentifier = 0;

    static DocPos s_InitialSearchStart = 0;
    static DocPos s_InitialAnchorPos = 0;
    static DocPos s_InitialCaretPos = 0;
    static DocLn s_InitialTopLine = -1;

    auto const setInitialAnchors = []() {
        s_InitialTopLine = -1;
        s_InitialCaretPos = SciCall_GetCurrentPos();
        s_InitialAnchorPos = SciCall_GetAnchor();
        s_InitialSearchStart = SciCall_GetSelectionStart();
    };

    static RegExResult_t s_anyMatch = RegExResult_t::NO_MATCH;

    static HBRUSH hBrushRed;
    static HBRUSH hBrushGreen;
    static HBRUSH hBrushBlue;

    switch (umsg) {
    case WM_INITDIALOG: {

        const auto* const pInit = reinterpret_cast<const FindReplaceDlgInit*>(lParam);
        s_pEfrData = pInit->pEfrData;
        s_bRestoreFocusedView = pInit->pRestore && pInit->pRestore->bFocusedView;

        Globals.hwndDlgFindReplace = hwnd;
        s_bIsReplaceDlg = (GetDlgItem(hwnd, IDC_REPLACETEXT) != nullptr);

        // clear cmd line stuff
        g_flagMatchText = 0;

        SetDialogIconNP3(hwnd);
        InitWindowCommon(hwnd, true);

#ifdef D_NP3_WIN10_DARK_MODE
        if (UseDarkMode()) {
            int const ctlx[] = { IDOK, IDCANCEL, IDC_FINDPREV, IDC_REPLACE, IDC_REPLACEALL,
                                 IDC_REPLACEINSEL, IDC_SWAPSTRG, IDC_TOGGLE_VISIBILITY
                               };
            for (auto const ctlId : ctlx) {
                SetExplorerTheme(GetDlgItem(hwnd, ctlId));
            }
            int const ctl[] = { IDC_FINDCASE, IDC_FINDWORD, IDC_FINDSTART, IDC_FINDTRANSFORMBS, IDC_FINDESCCTRLCHR, IDC_REPLESCCTRLCHR,
                                IDC_FINDREGEXP, IDC_DOT_MATCH_ALL, IDC_NOWRAP, IDC_FINDCLOSE,
                                IDC_ALL_OCCURRENCES, IDC_INST_INCR_SEARCH, IDC_WILDCARDSEARCH, IDC_TRANSPARENT, IDC_STATIC, IDC_STATIC2
                              };
            for (auto const ctlId : ctl) {
                SetWindowTheme(GetDlgItem(hwnd, ctlId), L"", L""); // remove theme for BS_AUTORADIOBUTTON
            }
            //SetExplorerTheme(GetDlgItem(hwnd, IDC_RESIZEGRIP));
        }
#endif

        pTimerIdentifier = SetTimer(hwnd, 0, _MQ_TIMER_CYCLE, MQ_ExecuteNext);

        setInitialAnchors();
        s_InitialTopLine = SciCall_GetFirstVisibleLine();

        EditSetCaretToSelectionStart(); // avoid search text selection jumps to next match (before ResizeDlg_InitX())

        Globals.iReplacedOccurrences = 0;
        Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;

        s_SaveMarkOccurrences = s_bSwitchedFindReplace ? s_SaveMarkOccurrences : Settings.MarkOccurrences;
        s_SaveMarkMatchVisible = s_bSwitchedFindReplace ? s_SaveMarkMatchVisible : Settings.MarkOccurrencesMatchVisible;
        // switch off normal mark occurrences
        Settings.MarkOccurrences = false;
        Settings.MarkOccurrencesMatchVisible = false;
        EnableCmd(GetMenu(Globals.hwndMain), IDM_VIEW_MARKOCCUR_ONOFF, false);

        SendDlgItemMessage(hwnd, IDC_FINDTEXT, CB_LIMITTEXT, FNDRPL_BUFFER, 0);
        SendDlgItemMessage(hwnd, IDC_FINDTEXT, CB_SETEXTENDEDUI, true, 0);

        // Load MRUs
        for (int i = 0; i < MRU_Count(Globals.pMRUfind); i++) {
            std::wstring const entry = _ReadFindReplaceMRU(Globals.pMRUfind, i);
            SendDlgItemMessage(hwnd, IDC_FINDTEXT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(entry.c_str()));
        }

        COMBOBOXINFO cbInfoF = { sizeof(COMBOBOXINFO) };
        GetComboBoxInfo(GetDlgItem(hwnd, IDC_FINDTEXT), &cbInfoF);
        if (cbInfoF.hwndItem) {
            SetWindowSubclass(cbInfoF.hwndItem, EditBoxForPasteFixes, 0, 0);
            SHAutoComplete(cbInfoF.hwndItem, SHACF_FILESYS_ONLY | SHACF_AUTOAPPEND_FORCE_OFF | SHACF_AUTOSUGGEST_FORCE_OFF);
        }

        if (s_bIsReplaceDlg) {

            SendDlgItemMessage(hwnd, IDC_REPLACETEXT, CB_LIMITTEXT, FNDRPL_BUFFER, 0);
            SendDlgItemMessage(hwnd, IDC_REPLACETEXT, CB_SETEXTENDEDUI, true, 0);

            // Load MRUs
            for (int i = 0; i < MRU_Count(Globals.pMRUreplace); i++) {
                std::wstring const entry = _ReadFindReplaceMRU(Globals.pMRUreplace, i);
                SendDlgItemMessage(hwnd, IDC_REPLACETEXT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(entry.c_str()));
            }

            COMBOBOXINFO cbInfoR = { sizeof(COMBOBOXINFO) };
            GetComboBoxInfo(GetDlgItem(hwnd, IDC_REPLACETEXT), &cbInfoR);
            if (cbInfoR.hwndItem) {
                SetWindowSubclass(cbInfoR.hwndItem, EditBoxForPasteFixes, 0, 0);
                SHAutoComplete(cbInfoR.hwndItem, SHACF_FILESYS_ONLY | SHACF_AUTOAPPEND_FORCE_OFF | SHACF_AUTOSUGGEST_FORCE_OFF);
            }
        }

        // Initialize all checkboxes BEFORE setting combobox text.
        // Setting combobox text triggers CBN_EDITCHANGE synchronously,
        // which calls _SetSearchFlags() that reads checkbox states.
        // Checkboxes must reflect s_pEfrData values at that point.
        CheckDlgButton(hwnd, IDC_FINDREGEXP, SetBtn(s_pEfrData->bRegExprSearch));

        bool const bDotMatchAll = (s_pEfrData->fuFlags & SCFIND_DOT_MATCH_ALL) != 0;
        CheckDlgButton(hwnd, IDC_DOT_MATCH_ALL, SetBtn(s_pEfrData->bRegExprSearch && bDotMatchAll));
        DialogEnableControl(hwnd, IDC_DOT_MATCH_ALL, s_pEfrData->bRegExprSearch);

        if (s_pEfrData->bRegExprSearch) {
            s_pEfrData->bWildcardSearch = false;
        }
        if (s_pEfrData->bWildcardSearch) {
            CheckDlgButton(hwnd, IDC_WILDCARDSEARCH, BST_CHECKED);
            CheckDlgButton(hwnd, IDC_FINDREGEXP, BST_UNCHECKED);
        }

        // transform BS handled by regex (wild-card search based on):
        CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, SetBtn(s_pEfrData->bTransformBS || s_pEfrData->bRegExprSearch || s_pEfrData->bWildcardSearch));
        DialogEnableControl(hwnd, IDC_FINDTRANSFORMBS, !(s_pEfrData->bRegExprSearch || s_pEfrData->bWildcardSearch));

        CheckDlgButton(hwnd, IDC_ALL_OCCURRENCES, SetBtn(s_pEfrData->bMarkOccurences));
        if (!s_pEfrData->bMarkOccurences) {
            EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);
        }

        CheckDlgButton(hwnd, IDC_INST_INCR_SEARCH, SetBtn(s_pEfrData->bInstantIncrementalSearch));

        CheckDlgButton(hwnd, IDC_FINDCASE, SetBtn(s_pEfrData->fuFlags & SCFIND_MATCHCASE));
        CheckDlgButton(hwnd, IDC_FINDWORD, SetBtn(s_pEfrData->fuFlags & SCFIND_WHOLEWORD));
        CheckDlgButton(hwnd, IDC_FINDSTART, SetBtn(s_pEfrData->fuFlags & SCFIND_WORDSTART));
        CheckDlgButton(hwnd, IDC_NOWRAP, SetBtn(s_pEfrData->bNoFindWrap));

        if (s_bIsReplaceDlg) {
            CheckDlgButton(hwnd, IDC_FINDCLOSE, SetBtn(s_pEfrData->bReplaceClose));
        } else {
            CheckDlgButton(hwnd, IDC_FINDCLOSE, SetBtn(s_pEfrData->bFindClose));
        }

        CheckDlgButton(hwnd, IDC_TRANSPARENT, SetBtn(Settings.FindReplaceTransparentMode));

        if (s_bIsReplaceDlg) {
            // Populate replacement text before the find combo can sync both fields.
            s_pEfrData = nullptr;
            if (pInit->pRestore || s_bHasReplacementDraft || !pInit->pEfrData->chReplaceTemplate.empty()) {
                ComboBox_SetTextW(hwnd, IDC_REPLACETEXT, pInit->pEfrData->chReplaceTemplate.c_str());
            }
            else if (MRU_Count(Globals.pMRUreplace)) {
                ComboBox_SetTextW(hwnd, IDC_REPLACETEXT, _ReadFindReplaceMRU(Globals.pMRUreplace, 0).c_str());
            }
            else {
                ComboBox_SetTextW(hwnd, IDC_REPLACETEXT, nullptr);
            }
            s_pEfrData = pInit->pEfrData;
        }

        if (pInit->pRestore) {
            s_pEfrData = nullptr;
            ComboBox_SetTextW(hwnd, IDC_FINDTEXT, pInit->pEfrData->chFindPattern.c_str());
            s_pEfrData = pInit->pEfrData;
        } else if (!GetWindowTextLengthW(GetDlgItem(hwnd, IDC_FINDTEXT))) {
            if (!s_pEfrData->chFindPattern.empty()) {
                ComboBox_SetTextW(hwnd, IDC_FINDTEXT, s_pEfrData->chFindPattern.c_str());
            }
            else if (MRU_Count(Globals.pMRUfind)) {
                ComboBox_SetTextW(hwnd, IDC_FINDTEXT, _ReadFindReplaceMRU(Globals.pMRUfind, 0).c_str());
            }
            else {
                ComboBox_SetTextW(hwnd, IDC_FINDTEXT, nullptr);
            }
        }

        if (s_bSwitchedFindReplace) {
            // restore from prev Dlg
            SetDlgPos(hwnd, s_xFindReplaceDlgSave, s_yFindReplaceDlgSave);
            s_bSwitchedFindReplace = false;
        }
        else if (pInit->pRestore) {
            _RestoreFindReplaceDlgPosition(hwnd, &pInit->pRestore->windowRect);
        }
        else {
            if (Settings.FindReplaceDlgPosX == CW_USEDEFAULT || Settings.FindReplaceDlgPosY == CW_USEDEFAULT) {
                CenterDlgInParent(hwnd, false);
            }
            else {
                SetDlgPos(hwnd, Settings.FindReplaceDlgPosX, Settings.FindReplaceDlgPosY);
            }
        }

        WCHAR wchMenuBuf[80] = {L'\0'};
        HMENU hmenu = GetSystemMenu(hwnd, FALSE);

        GetLngString(IDS_MUI_SAVEPOS, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 0, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_SAVEPOS, wchMenuBuf);
        GetLngString(IDS_MUI_RESETPOS, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 1, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_RESETPOS, wchMenuBuf);
        InsertMenu(hmenu, 2, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
        GetLngString(IDS_MUI_CLEAR_FIND_HISTORY, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 3, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_CLEAR_FIND_HISTORY, wchMenuBuf);
        GetLngString(IDS_MUI_CLEAR_REPL_HISTORY, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 4, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_CLEAR_REPL_HISTORY, wchMenuBuf);
        InsertMenu(hmenu, 5, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
        GetLngString(IDS_MUI_SEARCHCLIPIFEMPTY, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 6, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_SEARCHCLIPIFEMPTY, wchMenuBuf);
        GetLngString(IDS_MUI_REPLCLIPTAG, wchMenuBuf, COUNTOF(wchMenuBuf));
        InsertMenu(hmenu, 7, MF_BYPOSITION | MF_STRING | MF_ENABLED, IDS_MUI_REPLCLIPTAG, wchMenuBuf);
        InsertMenu(hmenu, 8, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);

        CheckCmd(hmenu, IDS_MUI_SEARCHCLIPIFEMPTY, Settings.SearchByClipboardIfEmpty);
        CheckCmd(hmenu, IDS_MUI_REPLCLIPTAG, Settings.ReplaceByClipboardTag);


        hBrushRed = CreateSolidBrush(rgbRedColorRef);
        hBrushGreen = CreateSolidBrush(rgbGreenColorRef);
        hBrushBlue = CreateSolidBrush(rgbBlueColorRef);

        s_anyMatch = RegExResult_t::NO_MATCH;

        _SetSearchFlags(hwnd, s_pEfrData); // sync
        s_pEfrData->bStateChanged = true;  // force update

        DialogEnableControl(hwnd, IDC_TOGGLE_VISIBILITY, s_pEfrData->bMarkOccurences);

        _DelayMarkAll(_MQ_STD);

        PostMessage(hwnd, WM_THEMECHANGED, 0, 0);
    }
    return TRUE; // (!) further processing

    case WM_ENABLE:
        // modal child dialog should disable main window too
        EnableWindow(Globals.hwndMain, static_cast<BOOL>(wParam));
        return TRUE;

    case WM_CLOSE:
        // Language switching needs the modeless dialog destroyed before the resource DLL is unloaded.
        DestroyWindow(hwnd);
        return TRUE;

    case WM_DESTROY: {

        KillTimer(hwnd, pTimerIdentifier);
        pTimerIdentifier = 0;

        if (!s_bSwitchedFindReplace) {
            _SetSearchFlags(hwnd, s_pEfrData); // sync
        }
        _PersistFindReplaceData(s_pEfrData);

        if (!s_bSwitchedFindReplace) {
            s_bHasReplacementDraft = false;
            if (s_anyMatch == RegExResult_t::MATCH) {
                // Save MRUs
                if (!Settings.EFR_Data.chFindPattern.empty()) {
                    MRU_Add(Globals.pMRUfind, Settings.EFR_Data.chFindPattern.c_str(), 0, -1, -1, nullptr);
                    SetFindPattern(Settings.EFR_Data.chFindPattern.c_str());
                }
                if (s_bIsReplaceDlg) {
                    MRU_Add(Globals.pMRUreplace, Settings.EFR_Data.chReplaceTemplate.c_str(), 0, -1, -1, nullptr);
                }
            }

            Globals.iReplacedOccurrences = 0;
            Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;

            Settings.MarkOccurrences = s_SaveMarkOccurrences;
            Settings.MarkOccurrencesMatchVisible = s_SaveMarkMatchVisible;
            EnableCmd(GetMenu(Globals.hwndMain), IDM_VIEW_MARKOCCUR_ONOFF, true);

            if (FocusedView.HideNonMatchedLines) {
                EditToggleView(s_pEfrData->hwnd);
            }

            if (IsMarkOccurrencesEnabled()) {
                MarkAllOccurrences(_MQ_STD, true);
            } else {
                EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);
            }

            if (s_InitialTopLine >= 0) {
                SciCall_SetFirstVisibleLine(s_InitialTopLine);
                s_InitialTopLine = -1;  // reset
            } else {
                if (s_anyMatch == RegExResult_t::NO_MATCH) {
                    EditSetSelectionEx(s_InitialAnchorPos, s_InitialCaretPos, -1, -1);
                } else {
                    Sci_ScrollSelectionToView();
                }
            }

            MessageQueue.clear();
        }

        DeleteObject(hBrushRed);
        DeleteObject(hBrushGreen);
        DeleteObject(hBrushBlue);
        GetSystemMenu(hwnd, TRUE);

        s_pEfrData = nullptr;
        Globals.hwndDlgFindReplace = nullptr;
    }
    return FALSE;


    case WM_DPICHANGED:
        UpdateWindowLayoutForDPI(hwnd, reinterpret_cast<RECT*>(lParam), LOWORD(wParam));
        return TRUE; // further processing


#ifdef D_NP3_WIN10_DARK_MODE

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORBTN:
    //~case WM_CTLCOLOREDIT:
    //~case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC:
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
            AllowDarkModeForButtons(hwnd, darkModeEnabled, { IDOK, IDCANCEL, IDC_FINDPREV, IDC_REPLACE, IDC_SWAPSTRG,
                                                             IDC_REPLACEALL, IDC_REPLACEINSEL, IDC_TOGGLE_VISIBILITY });
            UpdateWindowEx(hwnd);
        }
        break;

#endif

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        if (!s_pEfrData) {
            return false;
        }
        HWND hCheck = reinterpret_cast<HWND>(lParam);
        HDC hDC = reinterpret_cast<HDC>(wParam);

        HWND hComboBox = GetDlgItem(hwnd, IDC_FINDTEXT);
        COMBOBOXINFO ci = { sizeof(COMBOBOXINFO) };
        GetComboBoxInfo(hComboBox, &ci);

        //if (hCheck == ci.hwndItem || hCheck == ci.hwndList)
        if (hCheck == ci.hwndItem) {
            SetBkMode(hDC, TRANSPARENT);
            INT_PTR hBrush = 0;
            switch (s_anyMatch) {
            case RegExResult_t::MATCH:
                //SetTextColor(hDC, green);
                SetBkColor(hDC, rgbGreenColorRef);
                hBrush = reinterpret_cast<INT_PTR>(hBrushGreen);
                break;
            case RegExResult_t::NO_MATCH:
                //SetTextColor(hDC, blue);
                SetBkColor(hDC, rgbBlueColorRef);
                hBrush = reinterpret_cast<INT_PTR>(hBrushBlue);
                break;
            case RegExResult_t::INVALID:
            default:
                //SetTextColor(hDC, red);
                SetBkColor(hDC, rgbRedColorRef);
                hBrush = reinterpret_cast<INT_PTR>(hBrushRed);
                break;
            }
            return hBrush;
        }
    }
#ifdef D_NP3_WIN10_DARK_MODE
    return SetDarkModeCtlColors(reinterpret_cast<HDC>(wParam), UseDarkMode());
#else
    return FALSE;
#endif


    case WM_ACTIVATE: {
        if (!s_pEfrData) {
            return false;
        }

        switch (LOWORD(wParam)) {
        case WA_INACTIVE:
            SetWindowTransparentMode(hwnd, Settings.FindReplaceTransparentMode, Settings2.FindReplaceOpacityLevel);
            break;

        case WA_CLICKACTIVE:
        // mouse click activation
        case WA_ACTIVE: {
            SetWindowTransparentMode(hwnd, false, 100);

            // selection changed ?
            if ((SciCall_GetCurrentPos() != s_InitialCaretPos) ||
                    (SciCall_GetAnchor() != s_InitialAnchorPos)) {
                EditSetCaretToSelectionStart();
                s_InitialAnchorPos = SciCall_GetAnchor();
                s_InitialCaretPos = SciCall_GetCurrentPos();
                s_InitialTopLine = SciCall_GetFirstVisibleLine();
                s_InitialSearchStart = s_InitialCaretPos;
                if (s_pEfrData) {
                    s_pEfrData->bStateChanged = true;
                }
            }

            bool const bEnableReplInSel = !(SciCall_IsSelectionEmpty() || Sci_IsMultiOrRectangleSelection());
            DialogEnableControl(hwnd, IDC_REPLACEINSEL, bEnableReplInSel);

            _DelayMarkAll(_MQ_STD);

            if (!SciCall_IsSelectionEmpty()) {
                Sci_ScrollSelectionToView();
            }
            /// don't do:  ///~SendWMCommandEx(hwnd, IDC_FINDTEXT, CBN_EDITCHANGE);
            break;
        }

        default:
            break;
        }
    }
    return false;


    case WM_COMMAND: {
        if (!s_pEfrData) {
            return FALSE;
        }

        switch (LOWORD(wParam)) {

        case IDC_DOC_MODIFIED:
            s_InitialSearchStart = SciCall_GetSelectionStart();
            s_InitialTopLine = -1;  // reset
            s_pEfrData->bStateChanged = true;
            _DelayMarkAll(_MQ_STD);
            break;


        case IDC_FINDTEXT:
        case IDC_REPLACETEXT: {

            bool bFndPatternChanged = s_pEfrData->bStateChanged;

            switch (HIWORD(wParam)) {

            case CBN_EDITUPDATE:
                if (SendDlgItemMessage(hwnd, LOWORD(wParam), CB_GETDROPPEDSTATE, 0, 0)) {
                    //~SendDlgItemMessage(hwnd, LOWORD(wParam), CB_SETCURSEL, (WPARAM)-1, 0); // clear
                    SendDlgItemMessage(hwnd, LOWORD(wParam), CB_SHOWDROPDOWN, 0, 0); // hide
                }
                break;

            //~case CBN_SELCHANGE:
            case CBN_CLOSEUP: {
                int const cursel = static_cast<int>(SendDlgItemMessage(hwnd, LOWORD(wParam), CB_GETCURSEL, 0, 0));
                if (cursel >= 0) {
                    SendDlgItemMessage(hwnd, LOWORD(wParam), CB_SETCURSEL, static_cast<WPARAM>(cursel), 0);
                }
            }
            [[fallthrough]];
            case CBN_SELENDOK:
            case CBN_EDITCHANGE:
                bFndPatternChanged = (LOWORD(wParam) == IDC_FINDTEXT);
                break;

            case CBN_KILLFOCUS:
            case CBN_SELENDCANCEL:
            default:
                break;
            }

            if (Globals.bFindReplCopySelOrClip) {
                // reset first: setting the combo text below re-enters this handler (CBN_EDITCHANGE)
                Globals.bFindReplCopySelOrClip = false;
                std::string  selection;
                DocPos const cchSelection = SciCall_GetSelText(nullptr);
                // WM_SETTEXT ignores CB_LIMITTEXT: an oversized selection freezes the combo's edit control
                if ((cchSelection > 0) && (cchSelection <= FNDRPL_BUFFER) && (LOWORD(wParam) != IDC_REPLACETEXT)) {
                    selection.assign(static_cast<size_t>(cchSelection), '\0');
                    SciCall_GetSelText(selection.data());
                } else { // no (usable) selection
                    // nothing is selected in the editor:
                    // if first time you bring up find/replace dialog,
                    // use most recent search pattern to find box
                    // in case of no history: paste clipboard
                    bool preparationFailed = false;
                    // Fills the pattern from history or clipboard; the box gets it as typed, not prepared for search.
                    bool const hasPattern = !_EditGetFindStrg(Globals.hwndEdit, s_pEfrData, true, &preparationFailed).empty();
                    if (preparationFailed) {
                        break;
                    }
                    if (hasPattern) {
                        LPCWSTR const wchFind = s_pEfrData->chFindPattern.c_str();
                        int const size = WideCharToMultiByte(Encoding_SciCP, 0, wchFind, -1, nullptr, 0, nullptr, nullptr);
                        if (size <= 0) {
                            DiagLog(L"Find/replace dialog text preparation failed\n");
                            break;
                        }
                        // size counts the terminator, which the string holds itself
                        selection.assign(static_cast<size_t>(size) - 1, '\0');
                        if (WideCharToMultiByte(Encoding_SciCP, 0, wchFind, -1, selection.data(), size, nullptr, nullptr) != size) {
                            DiagLog(L"Find/replace dialog text preparation failed\n");
                            break;
                        }
                    }
                }
                if (!selection.empty()) {
                    if (!_SetFindComboTextMB(hwnd, selection.c_str())) {
                        break;
                    }
                    bFndPatternChanged = true;
                }
                s_InitialTopLine = -1; // reset

            } // Globals.bFindReplCopySelOrClip

            if (!_SetSearchFlags(hwnd, s_pEfrData)) {
                break;
            }
            SetFindPattern(s_pEfrData->chFindPattern.c_str());

            // ------------------------

            if (!(bFndPatternChanged || s_pEfrData->bStateChanged)) {
                break; // return
            }
            // ------------------------

            EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);

            if (_EnableFRDlgCtrls(hwnd)) {
                EditSetSelectionEx(s_InitialAnchorPos, s_InitialCaretPos, -1, -1);
            }

            DocPos start = s_InitialSearchStart;
            DocPos end = Sci_GetDocEndPosition();

            std::wstring const find = _EditGetFindStrg(s_pEfrData->hwnd, s_pEfrData, false);
            LPCWSTR const wchFind = find.c_str();
            DocPos const iPos = _FindInTarget(wchFind, static_cast<int>(s_pEfrData->fuFlags), &start, &end, false, FR_UPD_MODES::FRMOD_NORM);

            if (s_pEfrData->bInstantIncrementalSearch) {
                if (iPos >= 0) {
                    if (s_bIsReplaceDlg) {
                        SciCall_ScrollRange(end, iPos);
                    }
                    else {
                        EditSetSelectionEx(end, iPos, -1, -1);
                    }
                    if (iPos == end) {
                        _ShowZeroLengthCallTip(iPos);
                    }
                }
                else {
                    if (s_bIsReplaceDlg) {
                        SciCall_ScrollRange(s_InitialAnchorPos, s_InitialCaretPos);
                    }
                    if (s_InitialTopLine >= 0) {
                        SciCall_SetFirstVisibleLine(s_InitialTopLine);
                    }
                }
            }
            _DelayMarkAll(_MQ_STD);
        }
        break;

        case IDT_TIMER_CALLBACK_MRKALL: {
            if (!_SetSearchFlags(hwnd, s_pEfrData)) {
                break;
            }
            bool const bRestoreFocusedView = s_bRestoreFocusedView;
            s_bRestoreFocusedView = false;
            static std::wstring s_lastFind;
            bool const bRefreshMarks = s_pEfrData->bMarkOccurences &&
                (s_pEfrData->bStateChanged || (s_lastFind != s_pEfrData->chFindPattern));
            if (bRefreshMarks) {
                s_lastFind = s_pEfrData->chFindPattern;
            }
            s_anyMatch = _FindHasMatch(s_pEfrData->hwnd, s_pEfrData, 0, bRefreshMarks);
            InvalidateRect(GetDlgItem(hwnd, IDC_FINDTEXT), nullptr, TRUE); // coloring
            if (bRefreshMarks) {
                if (bRestoreFocusedView && s_anyMatch == RegExResult_t::MATCH && (Settings.FocusViewMarkerMode & FVMM_FOLD)) {
                    // Fold the rebuilt matches without re-running Focused View's bookmark action.
                    FocusedView.HideNonMatchedLines = true;
                    EditFoldMarkedLineRange(s_pEfrData->hwnd, true);
                    UpdateDocumentReadOnlyState();
                }
                UpdateStatusbar(false);
            } else if (!s_pEfrData->bMarkOccurences && s_pEfrData->bStateChanged) {
                if (FocusedView.HideNonMatchedLines) {
                    SendWMCommand(hwnd, IDC_TOGGLE_VISIBILITY);
                } else {
                    EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);
                    InvalidateRect(GetDlgItem(hwnd, IDC_FINDTEXT), nullptr, TRUE);
                }
            }
            s_pEfrData->bStateChanged = false;
        }
        break;

        case IDC_ALL_OCCURRENCES: {
            if (!_SetSearchFlags(hwnd, s_pEfrData)) {
                break;
            }

            if (IsButtonChecked(hwnd, IDC_ALL_OCCURRENCES)) {
                DialogEnableControl(hwnd, IDC_TOGGLE_VISIBILITY, true);
                _DelayMarkAll(_MQ_STD);
            } else { // switched OFF
                DialogEnableControl(hwnd, IDC_TOGGLE_VISIBILITY, false);
                if (FocusedView.HideNonMatchedLines) {
                    EditToggleView(s_pEfrData->hwnd);
                }
                EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);
                InvalidateRect(GetDlgItem(hwnd, IDC_FINDTEXT), nullptr, TRUE);
            }
        }
        break;

        case IDC_INST_INCR_SEARCH:
        case IDC_DOT_MATCH_ALL:
        case IDC_FINDTRANSFORMBS:
        case IDC_FINDCASE:
        case IDC_FINDWORD:
        case IDC_FINDSTART:
            _SetSearchFlags(hwnd, s_pEfrData);
            _DelayMarkAll(_MQ_STD);
            break;

        case IDC_TOGGLE_VISIBILITY:
            if (s_pEfrData) {
                s_bRestoreFocusedView = false;
                EditToggleView(s_pEfrData->hwnd);
                if (!FocusedView.HideNonMatchedLines) {
                    s_pEfrData->bStateChanged = true;
                    s_InitialTopLine = -1;  // reset
                    EditClearAllOccurrenceMarkers(s_pEfrData->hwnd);
                    _DelayMarkAll(_MQ_STD);
                }
            }
            break;

        case IDC_FINDREGEXP:
            if (IsButtonChecked(hwnd, IDC_FINDREGEXP)) {
                DialogEnableControl(hwnd, IDC_DOT_MATCH_ALL, true);
                // Can not use wild-card search together with RegExp
                CheckDlgButton(hwnd, IDC_WILDCARDSEARCH, BST_UNCHECKED);
                // transform BS handled by regex
                CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, BST_CHECKED);
                DialogEnableControl(hwnd, IDC_FINDTRANSFORMBS, false);
            } else { // unchecked
                DialogEnableControl(hwnd, IDC_DOT_MATCH_ALL, false);
                DialogEnableControl(hwnd, IDC_FINDTRANSFORMBS, true);
                CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, SetBtn(s_pEfrData->bTransformBS));
            }
            _SetSearchFlags(hwnd, s_pEfrData);
            _DelayMarkAll(_MQ_STD);
            break;

        case IDC_WILDCARDSEARCH: {
            if (IsButtonChecked(hwnd, IDC_WILDCARDSEARCH)) {
                // Can not use wild-card search together with RegExp
                CheckDlgButton(hwnd, IDC_FINDREGEXP, BST_UNCHECKED);
                DialogEnableControl(hwnd, IDC_DOT_MATCH_ALL, false);
                // transform BS handled by regex (wild-card search based on):
                CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, BST_CHECKED);
                DialogEnableControl(hwnd, IDC_FINDTRANSFORMBS, false);
            } else { // unchecked
                DialogEnableControl(hwnd, IDC_FINDTRANSFORMBS, true);
                CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, SetBtn(s_pEfrData->bTransformBS));
            }
            _SetSearchFlags(hwnd, s_pEfrData);
            _DelayMarkAll(_MQ_STD);
        }
        break;

        case IDC_TRANSPARENT:
            Settings.FindReplaceTransparentMode = IsButtonChecked(hwnd, IDC_TRANSPARENT);
            break;

        case IDC_REPLACE:
        case IDC_REPLACEALL:
        case IDC_REPLACEINSEL:
            Globals.iReplacedOccurrences = 0;
            [[fallthrough]];
        case IDOK:
        case IDC_FINDPREV:
        case IDACC_SELTONEXT:
        case IDACC_SELTOPREV: {
            if (!_EnableFRDlgCtrls(hwnd)) {
                return true;
            }

            if (!_SetSearchFlags(hwnd, s_pEfrData)) {
                break;
            }

            // Save MRUs
            if (!s_pEfrData->chFindPattern.empty()) {
                MRU_Add(Globals.pMRUfind, s_pEfrData->chFindPattern.c_str(), 0, -1, -1, nullptr);
                SetFindPattern(s_pEfrData->chFindPattern.c_str());
            }
            if (s_bIsReplaceDlg) {
                MRU_Add(Globals.pMRUreplace, s_pEfrData->chReplaceTemplate.c_str(), 0, -1, -1, nullptr);
                _AddPatternToComboMRU(hwnd, IDC_REPLACETEXT, s_pEfrData->chReplaceTemplate.c_str());
            }
            _AddPatternToComboMRU(hwnd, IDC_FINDTEXT, s_pEfrData->chFindPattern.c_str());
            SendMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetFocus()), 1);
            if (!_SetSearchFlags(hwnd, s_pEfrData)) {
                break;
            }

            bool bFound = false;

            switch (LOWORD(wParam)) {
            case IDOK: // find next
            case IDACC_SELTONEXT:
                if (s_bIsReplaceDlg) {
                    Globals.bReplaceInitialized = true;
                }
                bFound = EditFindNext(s_pEfrData->hwnd, s_pEfrData, (LOWORD(wParam) == IDACC_SELTONEXT), IsKeyDown(VK_F3), true);
                setInitialAnchors();
                break;

            case IDC_FINDPREV: // find previous
            case IDACC_SELTOPREV:
                if (s_bIsReplaceDlg) {
                    Globals.bReplaceInitialized = true;
                }
                bFound = EditFindPrev(s_pEfrData->hwnd, s_pEfrData, (LOWORD(wParam) == IDACC_SELTOPREV), IsKeyDown(VK_F3), true);
                setInitialAnchors();
                break;

            case IDC_REPLACE: {
                Globals.bReplaceInitialized = true;
                bFound = EditReplace(s_pEfrData->hwnd, s_pEfrData);
            }
            break;

            case IDC_REPLACEALL:
                Globals.bReplaceInitialized = true;
                bFound = EditReplaceAll(s_pEfrData->hwnd, s_pEfrData, true);
                break;

            case IDC_REPLACEINSEL:
                if (!SciCall_IsSelectionEmpty()) {
                    Globals.bReplaceInitialized = true;
                    bFound = EditReplaceAllInSelection(s_pEfrData->hwnd, s_pEfrData, true);
                }
                break;
            }

            if (bFound && !s_bIsReplaceDlg && (s_pEfrData->bFindClose)) {
                //~EndDialog(hwnd, LOWORD(wParam)); ~ (!) not running on own message loop
                DestroyWindow(hwnd);
            }
            else if (bFound && s_bIsReplaceDlg && s_pEfrData->bReplaceClose) {
                //~EndDialog(hwnd, LOWORD(wParam)); ~ (!) not running on own message loop
                DestroyWindow(hwnd);
            }
        }
        _DelayMarkAll(_MQ_STD);
        break;

        case IDMSG_SWITCHTOFIND:
        case IDMSG_SWITCHTOREPLACE:
            if (s_bIsReplaceDlg == (LOWORD(wParam) == IDMSG_SWITCHTOFIND)) {
                GetDlgPos(hwnd, &s_xFindReplaceDlgSave, &s_yFindReplaceDlgSave);
                s_bSwitchedFindReplace = true;
                s_bHasReplacementDraft |= s_bIsReplaceDlg;
            }
            break;

        case IDCANCEL:
            //~EndDialog(hwnd, IDCANCEL); ~ (!) not running on own message loop
            DestroyWindow(hwnd);
            break;

        case IDC_FINDESCCTRLCHR:
        case IDC_REPLESCCTRLCHR: {
            UINT const ctrl_id = (LOWORD(wParam) == IDC_FINDESCCTRLCHR) ? IDC_FINDTEXT : IDC_REPLACETEXT;
            std::wstring text;
            if (!_ReadFindReplaceText(GetDlgItem(hwnd, ctrl_id), text)) {
                break;
            }
            // each control character becomes two characters
            std::wstring converted(text.size() * 2 + 2, L'\0');
            if (SlashCtrlW(converted.data(), converted.size(), text.c_str()) == text.size()) {
                UnSlashCtrlW(converted.data());
            }
            converted.resize(wcslen(converted.c_str()));
            SetDlgItemTextW(hwnd, ctrl_id, converted.c_str());
            if ((ctrl_id == IDC_FINDTEXT) && (text.size() != converted.size())) {
                Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;
                _SetSearchFlags(hwnd, s_pEfrData);
                _DelayMarkAll(_MQ_ASAP);
            }
        }
        break;

        case IDC_SWAPSTRG: {
            std::wstring find;
            std::wstring replace;
            if (!_ReadFindReplaceText(GetDlgItem(hwnd, IDC_FINDTEXT), find) ||
                !_ReadFindReplaceText(GetDlgItem(hwnd, IDC_REPLACETEXT), replace)) {
                break;
            }
            SetDlgItemTextW(hwnd, IDC_FINDTEXT, replace.c_str());
            SetDlgItemTextW(hwnd, IDC_REPLACETEXT, find.c_str());
            if (find != replace) {
                Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;
                _SetSearchFlags(hwnd, s_pEfrData);
                _DelayMarkAll(_MQ_ASAP);
            }
        }
        break;

        case IDACC_FIND:
            PostWMCommand(GetParent(hwnd), IDM_EDIT_FIND);
            break;

        case IDACC_REPLACE:
            PostWMCommand(GetParent(hwnd), IDM_EDIT_REPLACE);
            break;

        case IDACC_SAVEPOS:
            GetDlgPos(hwnd, &Settings.FindReplaceDlgPosX, &Settings.FindReplaceDlgPosY);
            break;

        case IDACC_RESETPOS:
            CenterDlgInParent(hwnd, false);
            Settings.FindReplaceDlgPosX = Settings.FindReplaceDlgPosY = CW_USEDEFAULT;
            break;

        case IDACC_CLEAR_FIND_HISTORY:
            MRU_Empty(Globals.pMRUfind, false, Globals.bCanSaveIniFile);
            if (s_pEfrData) {
                s_pEfrData->chFindPattern.clear();
            }
            SetFindPattern(nullptr);
            while (static_cast<int>(SendDlgItemMessage(hwnd, IDC_FINDTEXT, CB_DELETESTRING, 0, 0)) > 0) {};
            SetDlgItemText(hwnd, IDC_FINDTEXT, L"");
            break;

        case IDACC_CLEAR_REPL_HISTORY:
            MRU_Empty(Globals.pMRUreplace, false, Globals.bCanSaveIniFile);
            if (s_pEfrData) {
                s_pEfrData->chReplaceTemplate.clear();
            }
            while (static_cast<int>(SendDlgItemMessage(hwnd, IDC_REPLACETEXT, CB_DELETESTRING, 0, 0)) > 0) {};
            SetDlgItemText(hwnd, IDC_REPLACETEXT, L"");
            break;

        case IDACC_SEARCHCLIPIFEMPTY:
            Settings.SearchByClipboardIfEmpty = !Settings.SearchByClipboardIfEmpty;
            CheckCmd(GetSystemMenu(hwnd, FALSE), IDS_MUI_SEARCHCLIPIFEMPTY, Settings.SearchByClipboardIfEmpty);
            break;

        case IDACC_REPLCLIPTAG:
            Settings.ReplaceByClipboardTag = !Settings.ReplaceByClipboardTag;
            CheckCmd(GetSystemMenu(hwnd, FALSE), IDS_MUI_REPLCLIPTAG, Settings.ReplaceByClipboardTag);
            break;

        case IDACC_FINDNEXT:
            PostWMCommand(hwnd, IDOK);
            break;

        case IDACC_FINDPREV:
            PostWMCommand(hwnd, IDC_FINDPREV);
            break;

        case IDACC_REPLACENEXT:
            if (s_bIsReplaceDlg) {
                PostWMCommand(hwnd, IDC_REPLACE);
            }
            break;

        case IDACC_SAVEFIND: {
            Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;
            LPCWSTR text = s_pEfrData->chFindPattern.c_str();
            if (GetMenuState(Globals.hMainMenu, IDM_EDIT_SAVEFIND, MF_BYCOMMAND) == static_cast<UINT>(-1) ||
                IsCmdEnabled(Globals.hwndMain, IDM_EDIT_SAVEFIND)) {
                LPEDITFINDREPLACE const selection = FindReplaceUseSelection();
                if (!selection) {
                    break;
                }
                MRU_Add(Globals.pMRUfind, GetFindPattern(), 0, -1, -1, nullptr);
                selection->fuFlags &= ~(SCFIND_REGEXP | SCFIND_POSIX);
                selection->bTransformBS = false;
                text = GetFindPattern();
            }
            // Setting the text runs the incremental search, which reads the checkboxes.
            CheckDlgButton(hwnd, IDC_FINDREGEXP, BST_UNCHECKED);
            CheckDlgButton(hwnd, IDC_DOT_MATCH_ALL, BST_UNCHECKED);
            CheckDlgButton(hwnd, IDC_WILDCARDSEARCH, BST_UNCHECKED);
            CheckDlgButton(hwnd, IDC_FINDTRANSFORMBS, BST_UNCHECKED);
            ComboBox_SetTextW(hwnd, IDC_FINDTEXT, text);
            PostMessage(hwnd, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(hwnd, IDC_FINDTEXT)), 1);
            break;
        }

        case IDACC_VIEWSCHEMECONFIG:
            PostWMCommand(GetParent(hwnd), IDM_VIEW_SCHEMECONFIG);
            break;

        default:
            return FALSE;
        }

    } // WM_COMMAND:
    return TRUE;


    case WM_SYSCOMMAND:
        if (wParam == IDS_MUI_SAVEPOS) {
            PostWMCommand(hwnd, IDACC_SAVEPOS);
            return TRUE;
        } else if (wParam == IDS_MUI_RESETPOS) {
            PostWMCommand(hwnd, IDACC_RESETPOS);
            return TRUE;
        } else if (wParam == IDS_MUI_CLEAR_FIND_HISTORY) {
            PostWMCommand(hwnd, IDACC_CLEAR_FIND_HISTORY);
            return TRUE;
        } else if (wParam == IDS_MUI_CLEAR_REPL_HISTORY) {
            PostWMCommand(hwnd, IDACC_CLEAR_REPL_HISTORY);
            return TRUE;
        } else if (wParam == IDS_MUI_SEARCHCLIPIFEMPTY) {
            PostWMCommand(hwnd, IDACC_SEARCHCLIPIFEMPTY);
            return TRUE;
        } else if (wParam == IDS_MUI_REPLCLIPTAG) {
            PostWMCommand(hwnd, IDACC_REPLCLIPTAG);
            return TRUE;
        }
        break;

    case WM_NOTIFY: {
        auto pnmhdr = reinterpret_cast<LPNMHDR>(lParam);
        switch (pnmhdr->code) {
        case NM_CLICK:
        case NM_RETURN:
            switch (pnmhdr->idFrom) {
            case IDC_TOGGLEFINDREPLACE:
                if (s_bIsReplaceDlg) {
                    PostWMCommand(GetParent(hwnd), IDM_EDIT_FIND);
                } else {
                    PostWMCommand(GetParent(hwnd), IDM_EDIT_REPLACE);
                }
                break;
            case IDC_FINDESCCTRLCHR:
                SendWMCommand(hwnd, IDC_FINDESCCTRLCHR);
                break;
            case IDC_REPLESCCTRLCHR:
                SendWMCommand(hwnd, IDC_REPLESCCTRLCHR);
                break;
            case IDC_BACKSLASHHELP:
                // Display help messages in the find/replace windows
                DisplayHelpDlgLng(hwnd, IDS_MUI_BACKSLASHHELP);
                break;
            case IDC_REGEXPHELP:
                DisplayHelpDlgLng(hwnd, IDS_MUI_REGEXPHELP);
                break;
            case IDC_WILDCARDHELP:
                DisplayHelpDlgLng(hwnd, IDS_MUI_WILDCARDHELP);
                break;
            default:
                break;
            }
            break;

        default:
            return false;
        }
    }
    break;

    default:
        break;

    } // switch(umsg)

    return FALSE; // message handled
}


//=============================================================================
//
//  EditFindReplaceDlg()
//
static void EditFindReplaceDlg(bool bReplace, const FindReplaceDlgRestore* pRestore)
{
    s_FindReplaceData.hwnd = Globals.hwndEdit;
    FindReplaceDlgInit const init = { &s_FindReplaceData, pRestore };
    HWND hDlg = CreateThemedDialogParam(Globals.hLngResContainer,
                                        (bReplace) ? MAKEINTRESOURCEW(IDD_MUI_REPLACE) : MAKEINTRESOURCEW(IDD_MUI_FIND),
                                        GetParent(s_FindReplaceData.hwnd),
                                        EditFindReplaceDlgProc,
                                        reinterpret_cast<LPARAM>(&init));

    if (IS_VALID_HANDLE(hDlg)) {
        ShowWindow(hDlg, SW_SHOW);
        if (pRestore) {
            _EnableFRDlgCtrls(hDlg);
        }
        UpdateStatusbar(true);
    }
}


//=============================================================================
//
//  FindReplaceShowDialog()
//
void FindReplaceShowDialog(bool bReplace)
{
    HWND const hwndDlg = Globals.hwndDlgFindReplace;
    if (!IsWindow(hwndDlg)) {
        if (!FindReplacePrepare()) {
            return;
        }
        // Don't overwrite cmd-line search pattern with editor selection.
        Globals.bFindReplCopySelOrClip = !g_flagMatchText;
        EditFindReplaceDlg(bReplace, nullptr);
    } else {
        bool const copySelection = (GetForegroundWindow() != hwndDlg);
        if ((GetDlgItem(hwndDlg, IDC_REPLACE) != nullptr) != bReplace) {
            if (!_SetSearchFlags(hwndDlg, &s_FindReplaceData)) {
                DiagLog(L"Find/replace dialog switch failed\n");
                return;
            }
            Settings.EFR_Data = s_FindReplaceData;
            Globals.bFindReplCopySelOrClip = copySelection;
            SendWMCommand(hwndDlg, bReplace ? IDMSG_SWITCHTOREPLACE : IDMSG_SWITCHTOFIND);
            DestroyWindow(Globals.hwndDlgFindReplace);
            EditFindReplaceDlg(bReplace, nullptr);
        } else {
            Globals.bFindReplCopySelOrClip = copySelection;
            SetForegroundWindow(hwndDlg);
            PostMessage(Globals.hwndDlgFindReplace, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(GetDlgItem(Globals.hwndDlgFindReplace, IDC_FINDTEXT)), 1);
        }
    }
}

bool FindReplaceCaptureDialog(FindReplaceDlgRestore* pRestore)
{
    HWND const hwndDlg = Globals.hwndDlgFindReplace;
    if (!IsWindow(hwndDlg)) {
        return false;
    }
    pRestore->bReplace = GetDlgItem(hwndDlg, IDC_REPLACE) != nullptr;
    GetWindowRect(hwndDlg, &pRestore->windowRect);
    pRestore->bFocusedView = FocusedView.HideNonMatchedLines;
    return true;
}

void FindReplaceRestoreDialog(const FindReplaceDlgRestore* pRestore)
{
    if (!IsWindow(Globals.hwndDlgFindReplace)) {
        s_FindReplaceData = Settings.EFR_Data;
        Globals.bFindReplCopySelOrClip = false;
        EditFindReplaceDlg(pRestore->bReplace, pRestore);
    }
}


//=============================================================================
//
//  _FindInfoBox()
//
//  The find dialog is reactivated when the box closes and runs its incremental search,
//  which sets the find state of its own search: the state of the reported search is kept.
//
static LONG _FindInfoBox(UINT uType, LPCWSTR lpstrSetting, UINT uidMsg)
{
    FR_STATES const state = Globals.FindReplaceMatchFoundState;
    LONG const result = InfoBoxLng(uType, lpstrSetting, uidMsg);
    Globals.FindReplaceMatchFoundState = state;
    UpdateStatusbar(false);
    return result;
}


//=============================================================================
//
//  EditFindNext()
//
bool EditFindNext(HWND hwnd, const LPEDITFINDREPLACE lpefr, bool bExtendSelection, bool bFocusWnd, bool bFillEmpty)
{
    bool bSuppressNotFound = false;
    bool bFoundWrapAround = false;

    if (bFocusWnd) {
        SetFocus(hwnd);
    }

    std::wstring const find = _EditGetFindStrg(hwnd, lpefr, bFillEmpty);
    LPCWSTR const wchFind = find.c_str();

    if (StrIsEmpty(wchFind)) {
        return false;
    }
    int const sFlags = static_cast<int>(lpefr->fuFlags);
    bool const bIsRegExpr = (sFlags & SCFIND_REGEXP);

    DocPos const iDocEndPos = Sci_GetDocEndPosition();

    EditSetCaretToSelectionEnd(); // fluent switch between Prev/Next
    DocPos const curPos = SciCall_GetCurrentPos();
    DocPos       start = (curPos < iDocEndPos) ? curPos : 0;

    DocPos end = iDocEndPos;

    Sci_CallTipCancelEx();

    DocPos iPos = _FindInTarget(wchFind, sFlags, &start, &end, true, FR_UPD_MODES::FRMOD_NORM);

    if (bIsRegExpr && Sci_ConsumeRegexWarnStatus()) {
        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgInvalidRegex, IDS_MUI_REGEX_INVALID);
        bSuppressNotFound = true;
    } else if ((iPos < 0LL) && (start >= 0LL) && !bExtendSelection) {
        UpdateStatusbar(false);
        if (!lpefr->bNoFindWrap && !bSuppressNotFound) {
            Globals.iSelectionMarkNumber = 0;
            DocPos const _start = start;
            //DocPos const _end = end;
            end = std::min<DocPos>(start, iDocEndPos);
            start = 0LL;
            iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_WRAPED);

            if ((iPos < 0LL) || (end == _start)) {
                if (bIsRegExpr && Sci_ConsumeRegexWarnStatus()) {
                    InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgInvalidRegex, IDS_MUI_REGEX_INVALID);
                    bSuppressNotFound = true;
                }
            } else {
                LONG const result = _FindInfoBox(MB_OKCANCEL, Constants.SuppressKey.MsgFindWrap1, IDS_MUI_FIND_WRAPFW);
                if (!IsYesOkay(result)) {
                    iPos = NOT_FOUND;
                    bSuppressNotFound = true;
                }
                bFoundWrapAround = (INFOBOX_MODE(result) != 0);
            }
        }
    }

    if (iPos < 0LL) {
        if (!bSuppressNotFound) {
            _FindInfoBox(MB_OK, Constants.SuppressKey.MsgNotFound, IDS_MUI_NOTFOUND);
        }
        return false;
    }

    if (bExtendSelection) {
        DocPos const iSelPos = SciCall_GetCurrentPos();
        DocPos const iSelAnchor = SciCall_GetAnchor();
        EditSetSelectionEx(std::min<DocPos>(iSelAnchor, iSelPos), end, -1, -1);
    } else {
        EditSetSelectionEx(iPos, end, -1, -1);
    }

    if (!Globals.iSelectionMarkNumber && lpefr->bMarkOccurences) {
        _FindHasMatch(hwnd, lpefr, 0, true);
    }
    else {
        ++Globals.iSelectionMarkNumber;
    }

    if (iPos == end) {
        _ShowZeroLengthCallTip(iPos);
    }
    if ((iPos+1) == end) {
        char const p = SciCall_GetCharAt(iPos);
        char const e = SciCall_GetCharAt(end);
        if (p == 0x0d && e == 0x0a) {
            _ShowZeroLengthCallTip(iPos);
        }
    }
    if (bFoundWrapAround) {
        ShowWrapAroundCallTip(true);
    }

    return true;
}


//=============================================================================
//
//  EditFindPrev()
//
bool EditFindPrev(HWND hwnd, LPEDITFINDREPLACE lpefr, bool bExtendSelection, bool bFocusWnd, bool bFillEmpty)
{
    bool bSuppressNotFound = false;
    bool bFoundWrapAround = false;

    if (bFocusWnd) {
        SetFocus(hwnd);
    }

    std::wstring const find = _EditGetFindStrg(hwnd, lpefr, bFillEmpty);
    LPCWSTR const wchFind = find.c_str();

    if (StrIsEmpty(wchFind)) {
        return false;
    }
    int const sFlags = static_cast<int>(lpefr->fuFlags);
    bool const bIsRegExpr = (sFlags & SCFIND_REGEXP);

    DocPos const iDocEndPos = Sci_GetDocEndPosition();

    EditSetCaretToSelectionStart(); // fluent switch between Next/Prev
    DocPos const curPos = SciCall_GetCurrentPos();
    DocPos       start = (curPos > 0) ? (SciCall_IsSelectionEmpty() ? curPos : SciCall_PositionBefore(curPos)) : SciCall_PositionBefore(iDocEndPos);
    DocPos       end = 0LL;

    Sci_CallTipCancelEx();

    DocPos iPos = _FindInTarget(wchFind, sFlags, &start, &end, true, FR_UPD_MODES::FRMOD_NORM);

    if (bIsRegExpr && Sci_ConsumeRegexWarnStatus()) {
        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgInvalidRegex, IDS_MUI_REGEX_INVALID);
        bSuppressNotFound = true;
    } else if ((iPos < 0LL) && (start <= iDocEndPos) &&  !bExtendSelection) {
        UpdateStatusbar(false);
        if (!lpefr->bNoFindWrap && !bSuppressNotFound) {
            Globals.iSelectionMarkNumber = Globals.iMarkOccurrencesCount + 1;
            DocPos const _start = start;
            //DocPos const _end = end;
            end = std::max<DocPos>(start, 0LL);
            start = iDocEndPos;
            iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_WRAPED);

            if ((iPos < 0LL) || (start == _start)) {
                if (bIsRegExpr && Sci_ConsumeRegexWarnStatus()) {
                    InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgInvalidRegex, IDS_MUI_REGEX_INVALID);
                    bSuppressNotFound = true;
                }
            } else {
                LONG const result = _FindInfoBox(MB_OKCANCEL, Constants.SuppressKey.MsgFindWrap2, IDS_MUI_FIND_WRAPRE);
                if (!IsYesOkay(result)) {
                    iPos = NOT_FOUND;
                    bSuppressNotFound = true;
                }
                bFoundWrapAround = (INFOBOX_MODE(result) != 0);
            }
        }
    }

    if (iPos < 0LL) {
        if (!bSuppressNotFound) {
            _FindInfoBox(MB_OK, Constants.SuppressKey.MsgNotFound, IDS_MUI_NOTFOUND);
        }
        return false;
    }

    if (bExtendSelection) {
        DocPos const iSelPos = SciCall_GetCurrentPos();
        DocPos const iSelAnchor = SciCall_GetAnchor();
        EditSetSelectionEx(std::max<DocPos>(iSelPos, iSelAnchor), iPos, -1, -1);
    } else {
        EditSetSelectionEx(end, iPos, -1, -1);
    }

    if (!Globals.iSelectionMarkNumber && lpefr->bMarkOccurences) {
        _FindHasMatch(hwnd, lpefr, 0, true);
    }
    else {
        --Globals.iSelectionMarkNumber;
    }

    if (iPos == end) {
        _ShowZeroLengthCallTip(iPos);
    }
    if ((iPos + 1) == end) {
        char const p = SciCall_GetCharAt(iPos);
        char const e = SciCall_GetCharAt(end);
        if (p == 0x0d && e == 0x0a) {
            _ShowZeroLengthCallTip(iPos);
        }
    }
    if (bFoundWrapAround) {
        ShowWrapAroundCallTip(false);
    }

    return true;
}


static int GetMarkAllOccSearchFlags()
{
    return (Settings.MarkOccurrencesMatchCase ? SCFIND_MATCHCASE : 0) |
           ((Settings.MarkOccurrencesCurrentWord || Settings.MarkOccurrencesMatchWholeWords) ? SCFIND_WHOLEWORD : 0);
}

//=============================================================================
//
//  EditMarkAllOccurrences()
//
void EditMarkAllOccurrences(HWND hwnd, bool bForceClear)
{
    if (bForceClear) {
        EditClearAllOccurrenceMarkers(hwnd);
    }

    if (!IsMarkOccurrencesEnabled()) {
        return;
    }

    int const searchFlags = GetMarkAllOccSearchFlags();

    if (Settings.MarkOccurrencesMatchVisible) {

        // get visible lines for update
        DocLn const iStartLine = SciCall_DocLineFromVisible(SciCall_GetFirstVisibleLine());
        DocLn const iEndLine = std::min<DocLn>((iStartLine + SciCall_LinesOnScreen()), Sci_GetLastDocLineNumber());
        DocPos const iPosStart = SciCall_PositionFromLine(iStartLine);
        DocPos const iPosEnd = SciCall_GetLineEndPosition(iEndLine);

        // !!! don't clear all marks, else this method is re-called
        // !!! on UpdateUI notification on drawing indicator mark
        EditMarkAll(nullptr, searchFlags, iPosStart, iPosEnd, false);
    } else {
        EditMarkAll(nullptr, searchFlags, 0, Sci_GetDocEndPosition(), false);
    }
}


//=============================================================================
//
//  EditSelectionMultiSelectAll()
//
void EditSelectionMultiSelectAll()
{
    if (SciCall_GetSelText(nullptr) > 0) {
        SciCall_TargetWholeDocument();
        SciCall_SetSearchFlags(GetMarkAllOccSearchFlags());
        SciCall_MultipleSelectAddEach();
        SciCall_SetMainSelection(0);
        if (SciCall_GetSelectionNAnchor(0) > SciCall_GetSelectionNCaret(0)) {
            SciCall_SwapMainAnchorCaret();
        }
        Sci_ScrollSelectionToView();
    }
}


//=============================================================================
//
//  EditSelectionMultiSelectAllEx()
//
static void _SelectAllMatching(LPCWSTR find, int flags)
{
    UndoTransActionBegin();
    EditMarkAll(find, flags, 0, Sci_GetDocEndPosition(), true);
    EndUndoTransAction();
}

void EditSelectionMultiSelectAllEx(HWND hwnd, CLPCEDITFINDREPLACE edFndRpl)
{
    if (!edFndRpl) { // FindReplacePrepare() failed
        return;
    }
    EDITFINDREPLACE efr = *edFndRpl;

    if (IsWindow(Globals.hwndDlgFindReplace)) {
        if (!_SetSearchFlags(Globals.hwndDlgFindReplace, &efr)) {
            ReleaseEFR(&efr);
            return;
        }
    } else {
        efr.fuFlags = GetMarkAllOccSearchFlags();
    }

    std::wstring const find = _EditGetFindStrg(hwnd, &efr, false);
    LPCWSTR const wchFind = find.c_str();

    if (StrIsNotEmpty(wchFind)) {
        _SelectAllMatching(wchFind, efr.fuFlags);
    }
    ReleaseEFR(&efr);
}


//=============================================================================
//
//  EditReplace()
//
bool EditReplace(HWND hwnd, LPEDITFINDREPLACE lpefr)
{
    int iReplaceMsg = SciCall_GetChangeHistory() ? SCI_REPLACETARGETMINIMAL : SCI_REPLACETARGET;
    DocPos const selBeg = SciCall_GetSelectionStart();
    DocPos const selEnd = SciCall_GetSelectionEnd();

    // redo find to get group ranges filled
    DocPos start = (SciCall_IsSelectionEmpty() ? SciCall_GetCurrentPos() : selBeg);
    DocPos end = Sci_GetDocEndPosition();
    DocPos const _start = start;
    Globals.iReplacedOccurrences = 0;

    std::wstring const find = _EditGetFindStrg(hwnd, lpefr, false);
    LPCWSTR const wchFind = find.c_str();

    if (StrIsEmpty(wchFind)) {
        return false;
    }

    HeapMemPtr<char[]> const replaceText(_GetReplaceString(hwnd, lpefr, &iReplaceMsg));
    char* const pszReplace = replaceText.get();
    if (!pszReplace) {
        return false; // recoding of clipboard canceled
    }

    int const    sFlags = static_cast<int>(lpefr->fuFlags);
    DocPos const iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_NORM);

    // w/o selection, replacement string is put into current position
    // but this maybe not intended here
    if (SciCall_IsSelectionEmpty()) {
        if ((iPos < 0LL) || (_start != start) || (_start != end)) {
            // empty-replace was not intended
            if (iPos < 0LL) {
                return EditFindNext(hwnd, lpefr, false, false, false);
            }
            EditSetSelectionEx(start, end, -1, -1);
            return true;
        }
    }
    // Only replace a selection when the search matched it.
    else if ((iPos < 0LL) || (selBeg != start) || (selEnd != end)) {
        SciCall_SetCurrentPos(selBeg);
        return EditFindNext(hwnd, lpefr, false, false, false);
    }

    UndoTransActionBegin();

    SciCall_TargetFromSelection();
    DocPos const posTargetStart = SciCall_GetTargetStart();
    Sci_ReplaceTargetEx(iReplaceMsg, -1, pszReplace);
    // move caret behind replacement
    if (SCI_REPLACETARGETMINIMAL == iReplaceMsg) {
        SciCall_SetCurrentPos(posTargetStart + strlen(pszReplace));
    }
    else {
        SciCall_SetCurrentPos(SciCall_GetTargetEnd());
    }

    Globals.iReplacedOccurrences = 1;

    EndUndoTransAction();

    return EditFindNext(hwnd, lpefr, false, false, false);
}



//=============================================================================
//
//  EditReplaceAllInRange()
//
//
static DocPosU EditReplaceAllInRange(HWND hwnd, LPEDITFINDREPLACE lpefr, DocPos iStartPos, DocPos iEndPos, DocPos *enlargement)
{
    if (iStartPos > iEndPos) {
        swapos(&iStartPos, &iEndPos);
    }
    DocPos const iOrigEndPos = iEndPos; // remember

    std::wstring const find = _EditGetFindStrg(hwnd, lpefr, false);
    LPCWSTR const wchFind = find.c_str();

    if (StrIsEmpty(wchFind)) {
        return 0;
    }

    int const sFlags = static_cast<int>(lpefr->fuFlags);
    bool const bIsRegExpr = (sFlags & SCFIND_REGEXP);
    bool const bRegexStartOfLine = bIsRegExpr && (wchFind[0] == L'^');

    // SCI_REPLACETARGET or SCI_REPLACETARGETRE
    int iReplaceMsg = SCI_REPLACETARGET;
    HeapMemPtr<char[]> replaceText(_GetReplaceString(hwnd, lpefr, &iReplaceMsg));
    char* const pszReplace = replaceText.get();
    if (!pszReplace) {
        return 0; // recoding of clipboard canceled
    }

    DocPos const _saveTargetBeg_ = SciCall_GetTargetStart();
    DocPos const _saveTargetEnd_ = SciCall_GetTargetEnd();

    DocPos start = iStartPos;
    DocPos end   = iEndPos;
    DocPos iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_NORM);

    if (bIsRegExpr && Sci_ConsumeRegexWarnStatus()) {
        replaceText.reset();
        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgInvalidRegex, IDS_MUI_REGEX_INVALID);
        return 0;
    }

    DocPosU iCount = 0;
    LimitNotifyEvents();
    UndoTransActionBegin();

    while ((iPos >= 0LL) && (start <= iEndPos)) {
        DocLn const lnCnt = bRegexStartOfLine ? SciCall_GetLineCount() : 0;
        SciCall_SetTargetRange(iPos, end);
        DocPos const replLen = Sci_ReplaceTargetEx(iReplaceMsg, -1, pszReplace);
        ++iCount;
        // start next search behind replacement
        if (SCI_REPLACETARGETMINIMAL == iReplaceMsg) {
            DocPos const replLength = strlen(pszReplace);
            iStartPos = iPos + replLength;
            iEndPos += replLength - (end - iPos);
        }
        else {
            iStartPos = SciCall_GetTargetEnd();
            if (bRegexStartOfLine && (SciCall_GetLineCount() == lnCnt) && (Sci_GetLineStartPosition(iStartPos) == iStartPos)) {
                iStartPos = SciCall_PositionAfter(iStartPos);
            }
            iEndPos += replLen - (end - iPos);
        }
        start = iStartPos;
        end   = iEndPos;
        iPos = (start <= end) ? _FindInTarget(wchFind, sFlags, &start, &end, true, FR_UPD_MODES::FRMOD_NORM) : NOT_FOUND;
    }

    EndUndoTransAction();

    *enlargement = (iEndPos - iOrigEndPos);
    SciCall_SetTargetRange(_saveTargetBeg_, _saveTargetEnd_ + *enlargement); //restore

    RestoreNotifyEvents();

    return iCount;
}


//=============================================================================
//
//  EditReplaceAll()
//
bool EditReplaceAll(HWND hwnd, LPEDITFINDREPLACE lpefr, bool bShowInfo)
{
    DocPos const start = 0;
    DocPos const end = Sci_GetDocEndPosition();
    DocPos enlargement = 0;

    BeginWaitCursorUID(true, IDS_MUI_SB_REPLACE_ALL);
    Globals.iReplacedOccurrences = EditReplaceAllInRange(hwnd, lpefr, start, end, &enlargement);
    EndWaitCursor();

    WCHAR wchOcc[64] = { L'\0' };
    StringCchPrintf(wchOcc, COUNTOF(wchOcc), DOCPOSFMTW, Globals.iReplacedOccurrences);
    FormatNumberStr(wchOcc, COUNTOF(wchOcc), 0);

    if (bShowInfo) {
        if (Globals.iReplacedOccurrences) {
            InfoBoxLng(MB_OK, Constants.SuppressKey.MsgReplaceCount, IDS_MUI_REPLCOUNT, wchOcc);
        } else {
            _FindInfoBox(MB_OK, Constants.SuppressKey.MsgNotFound, IDS_MUI_NOTFOUND);
        }
    }

    return static_cast<bool>(Globals.iReplacedOccurrences);
}


//=============================================================================
//
//  EditReplaceAllInSelection()
//
bool EditReplaceAllInSelection(HWND hwnd, LPEDITFINDREPLACE lpefr, bool bShowInfo)
{
    if (Sci_IsMultiOrRectangleSelection()) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_SELRECTORMULTI);
        return false;
    }

    const DocPos start = SciCall_GetSelectionStart();
    const DocPos end = SciCall_GetSelectionEnd();
    const DocPos currPos = SciCall_GetCurrentPos();
    const DocPos anchorPos = SciCall_GetAnchor();
    DocPos enlargement = 0;

    BeginWaitCursorUID(true, IDS_MUI_SB_REPLACE_ALL);
    Globals.iReplacedOccurrences = EditReplaceAllInRange(hwnd, lpefr, start, end, &enlargement);
    EndWaitCursor();

    if (Globals.iReplacedOccurrences) {
        if (currPos < anchorPos) {
            SciCall_SetSel(anchorPos + enlargement, currPos);
        } else {
            SciCall_SetSel(anchorPos, currPos + enlargement);
        }
        if (bShowInfo) {
            WCHAR wchOcc[64] = { L'\0' };
            StringCchPrintf(wchOcc, COUNTOF(wchOcc), DOCPOSFMTW, Globals.iReplacedOccurrences);
            FormatNumberStr(wchOcc, COUNTOF(wchOcc), 0);
            InfoBoxLng(MB_OK, Constants.SuppressKey.MsgReplaceCount, IDS_MUI_REPLCOUNT, wchOcc);
        }
    }
    else if (bShowInfo) {
        _FindInfoBox(MB_OK, Constants.SuppressKey.MsgNotFound, IDS_MUI_NOTFOUND);
    }

    return static_cast<bool>(Globals.iReplacedOccurrences);
}



//=============================================================================
//
//  EditClearAllOccurrenceMarkers()
//
void EditClearAllOccurrenceMarkers(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    LimitNotifyEvents();

    SciCall_SetIndicatorCurrent(INDIC_NP3_MARK_OCCURANCE);
    SciCall_IndicatorClearRange(0, Sci_GetDocEndPosition());

    SciCall_MarkerDeleteAll(MARKER_NP3_OCCURRENCE);

    Globals.iSelectionMarkNumber = Globals.iMarkOccurrencesCount = 0;

    RestoreNotifyEvents();
}


//=============================================================================
//
//  EditMarkAll()
//  Mark all occurrences of the matching text in range (by Aleksandar Lekov)
//
static void EditMarkAll(LPCWSTR wchFind, int sFlags, DocPos rangeStart, DocPos rangeEnd, bool bMultiSel)
{
    char  chText[FNDRPL_BUFFER] = { L'\0' };
    WCHAR wchText[FNDRPL_BUFFER] = { L'\0' };

    DocPos       iFindLength = 0;

    LimitNotifyEvents();

    if (StrIsEmpty(wchFind)) {
        if (SciCall_IsSelectionEmpty()) {
            // nothing selected, get word under caret if flagged
            if (Settings.MarkOccurrencesCurrentWord && (sFlags & SCFIND_WHOLEWORD)) {
                DocPos const iCurPos = SciCall_GetCurrentPos();
                DocPos const iWordStart = SciCall_WordStartPosition(iCurPos, true);
                DocPos const iWordEnd = SciCall_WordEndPosition(iCurPos, true);
                if (iWordStart == iWordEnd) {
                    goto observe;
                }
                iFindLength = (iWordEnd - iWordStart);
                if (iFindLength >= static_cast<DocPos>(COUNTOF(chText))) {
                    goto observe;
                }

                StringCchCopyNA(chText, COUNTOF(chText), SciCall_GetRangePointer(iWordStart, iFindLength), iFindLength);

            } else {
                goto observe; // no pattern, no selection and no word mark chosen
            }
        } else { // we have a selection

            if (Sci_IsMultiSelection()) {
                goto observe;
            }

            // get current selection
            DocPos const iSelStart = SciCall_GetSelectionStart();
            DocPos const iSelEnd = SciCall_GetSelectionEnd();
            //DocPos const iSelCount = (iSelEnd - iSelStart);

            // if multiple lines are selected exit
            if (SciCall_LineFromPosition(iSelStart) != SciCall_LineFromPosition(iSelEnd)) {
                goto observe;
            }

            DocPosU const iSelLen = SciCall_GetSelText(nullptr);
            if (iSelLen >= COUNTOF(chText)) {
                goto observe;
            }

            iFindLength = SciCall_GetSelText(chText);
            chText[iFindLength] = '\0';

            // exit if selection is not a word and Match whole words only is enabled
            if ((sFlags & SCFIND_WHOLEWORD) && EditContainsWordDelimiter(chText, iSelLen + 1)) {
                goto observe;
            }
        }

        MultiByteToWideChar(Encoding_SciCP, 0, chText, static_cast<int>(iFindLength), wchText, static_cast<int>(COUNTOF(wchText)));
        wchFind = wchText;
    }

    if (StrIsNotEmpty(wchFind)) {

        if (bMultiSel) {
            SciCall_ClearSelections();
        }
        DocPos const iSelStart = SciCall_GetSelectionStart();
        DocPos const iSelEnd = SciCall_GetSelectionEnd();

        DocPos const iTextEnd = Sci_GetDocEndPosition();
        rangeStart = std::max<DocPos>(0, rangeStart);
        rangeEnd = std::min<DocPos>(rangeEnd, iTextEnd);

        DocPos start = rangeStart;
        DocPos end = rangeEnd;
        // FRMOD_IGNORE: the pass ends on a failed search, which must not become the find state.
        DocPos iPos = _FindInTarget(wchFind, sFlags, &start, &end, false, FR_UPD_MODES::FRMOD_IGNORE);

        if (!bMultiSel) {
            SciCall_SetIndicatorCurrent(INDIC_NP3_MARK_OCCURANCE); // once: doc-change notifications are disabled (LimitNotifyEvents)
        }

        DocPosU count = 0;
        DocPosU found = 0;
        while ((iPos >= 0LL) && (start <= rangeEnd)) {

            if (bMultiSel) {
                if (count) {
                    SciCall_AddSelection(end, iPos);
                } else {
                    SciCall_SetSelection(end, iPos);
                }
            } else {
                // mark this match if not done before
                SciCall_IndicatorFillRange(iPos, (end - start));
                SciCall_MarkerAdd(SciCall_LineFromPosition(iPos), MARKER_NP3_OCCURRENCE);
            }
            ++count;
            if (!found && ((iSelStart <= end) && (start <= iSelEnd))) {
                // intersect = (std::max<DocPos>(iSelStart, start) < std::min<DocPos>(iSelEnd, end))
                found = count;
            }
            start = end;
            end = rangeEnd;
            iPos = _FindInTarget(wchFind, sFlags, &start, &end, true, FR_UPD_MODES::FRMOD_IGNORE);
        };
        Globals.iSelectionMarkNumber = found;
        Globals.iMarkOccurrencesCount = count;
        assert(!bMultiSel || (SciCall_GetSelections() == count));
    }

observe:

    RestoreNotifyEvents();
}


// Decode \0oo without treating a lone \0 as an escape instead of a backreference.
static void _UnSlashLowOctalA(LPSTR s)
{
    LPSTR o = s;
    while (*s) {
        if ((s[0] == '\\') && (s[1] == '\\')) {
            *o++ = *s++;
            *o = *s;
        } else if ((s[0] == '\\') && (s[1] == '0') && IsOctalDigitA(s[2]) && IsOctalDigitA(s[3])) {
            *o = static_cast<CHAR>(8 * (s[2] - '0') + (s[3] - '0'));
            s += 3;
        } else {
            *o = *s;
        }
        ++o;
        if (*s) {
            ++s;
        }
    }
    *o = '\0';
}

static int _CheckRegExReplTargetA(LPCSTR pszInput)
{
    while (*pszInput) {
        if (*pszInput == '$') {
            ++pszInput;
            if (((*pszInput >= '0') && (*pszInput <= '9')) || (*pszInput == '+') || (*pszInput == '{')) {
                return SCI_REPLACETARGETRE;
            }
        } else if (*pszInput == '\\') {
            ++pszInput;
            if ((*pszInput >= '0') && (*pszInput <= '9')) {
                return SCI_REPLACETARGETRE;
            }
        } else {
            ++pszInput;
        }
    }
    return SciCall_GetChangeHistory() ? SCI_REPLACETARGETMINIMAL : SCI_REPLACETARGET;
}

static void _TransformReplaceBackslashes(LPSTR pszInput, bool bRegEx, int* iReplaceMsg)
{
    if (bRegEx) {
        _UnSlashLowOctalA(pszInput);
        *iReplaceMsg = _CheckRegExReplTargetA(pszInput);
    } else {
        *iReplaceMsg = SciCall_GetChangeHistory() ? SCI_REPLACETARGETMINIMAL : SCI_REPLACETARGET;
    }
    if (*iReplaceMsg != SCI_REPLACETARGETRE) {
        UnSlashA(pszInput, CP_UTF8);
    }
}
