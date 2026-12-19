// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Helpers.h                                                                   *
*   Definitions for general helper functions and macros                       *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_HELPERS_H_
#define _NP3_HELPERS_H_

#include <algorithm>
#include <cassert>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

#include "TypeDefs.h"
#include "Win32Buffer.h"

#include <heapapi.h>
#include <process.h>
#include <math.h>
#include <shlwapi.h>
#include <VersionHelpers.h>

#include "Scintilla.h"


// ============================================================================
// ---  Disable/Enable some CodeAnalysis Warnings  ---

#pragma warning ( disable: 26451 28159)
//#pragma warning ( enable : 6001 )

// ============================================================================

// ============================================================================

#ifndef _W
#define __CC(p,s) p ## s
#define _W(s)  __CC(L,s)
#endif

#ifndef _STRG
#define _STRINGIFY(s) #s
#define _STRG(s)  _STRINGIFY(s)
#endif

#define SIZEOF(ar) sizeof(ar)
//#define ARRAYSIZE(A) (assert(!(sizeof(A) % sizeof(*(A)))), (sizeof(A) / sizeof((A)[0])))
#define COUNTOF(ar) ARRAYSIZE(ar)
#define CONSTSTRGLEN(s)  (COUNTOF(s)-1)

#define NOOP ((void)0)

// ============================================================================

// direct heap allocation; a failed allocation returns NULL
inline LPVOID AllocMem(size_t numBytes, DWORD dwFlags)
{
    return HeapAlloc(Globals.hndlProcessHeap, dwFlags, numBytes);
}

inline LPVOID ReAllocMem(LPVOID lpMem, size_t numBytes, DWORD dwFlags)
{
    if (lpMem) {
        return HeapReAlloc(Globals.hndlProcessHeap, dwFlags, lpMem, numBytes);
    }
    return HeapAlloc(Globals.hndlProcessHeap, dwFlags, numBytes);
}

inline LPVOID ReAllocGrowMem(LPVOID lpMem, size_t numBytes, DWORD dwFlags)
{
    if (lpMem) {
        size_t const memSize = HeapSize(Globals.hndlProcessHeap, 0, lpMem);
        if (memSize >= numBytes) {
            if (dwFlags & HEAP_ZERO_MEMORY) {
                SecureZeroMemory(lpMem, memSize);
            }
            return lpMem;
        }
        return HeapReAlloc(Globals.hndlProcessHeap, dwFlags, lpMem, numBytes);
    }
    return HeapAlloc(Globals.hndlProcessHeap, dwFlags, numBytes);
}

inline bool FreeMem(LPVOID lpMem)
{
    return (lpMem ? HeapFree(Globals.hndlProcessHeap, 0, lpMem) : true);
}

inline size_t SizeOfMem(LPCVOID lpMem)
{
    return (lpMem ? HeapSize(Globals.hndlProcessHeap, 0, lpMem) : 0);
}

// Owns an AllocMem block that a function frees on several exits: HeapMemPtr<WCHAR[]> or HeapMemPtr<T>.
struct FreeMemDeleter {
    void operator()(void* lpMem) const noexcept { FreeMem(lpMem); }
};
template <typename T>
using HeapMemPtr = std::unique_ptr<T, FreeMemDeleter>;

// Owns a Win32 handle that a function closes on several exits; MakeHandlePtr turns INVALID_HANDLE_VALUE into null.
struct HandleCloser {
    void operator()(HANDLE handle) const noexcept { CloseHandle(handle); }
};
using HandlePtr = std::unique_ptr<void, HandleCloser>;
inline HandlePtr MakeHandlePtr(HANDLE handle) noexcept
{
    return HandlePtr((handle != INVALID_HANDLE_VALUE) ? handle : nullptr);
}

// Owns a GDI object (HBITMAP, HFONT, ...) that a function deletes on several exits.
struct GdiObjectDeleter {
    void operator()(HGDIOBJ object) const noexcept { DeleteObject(object); }
};
template <typename H>
using GdiObjectPtr = std::unique_ptr<std::remove_pointer_t<H>, GdiObjectDeleter>;

// ============================================================================

// Fixed text for an exception that reached std::terminate (none: internal error); allocation-free.
LPCWSTR FatalExceptionMessage(std::exception_ptr const& exception) noexcept;

// Requests FatalTerminateHandler sends to the recovery window: QUERY returns whether the document has
// unsaved changes, WRITE writes the recovery copy into the FATAL_RECOVERY_PATH_CCH buffer at lParam's
// path and returns a Win32 error.
inline constexpr int FATAL_RECOVERY_QUERY = 0;
inline constexpr int FATAL_RECOVERY_WRITE = 1;
#define FATAL_RECOVERY_PATH_CCH MAX_PATH
// The window answering message with the requests above, on its own thread; NULL offers no recovery copy.
void FatalRecovery_SetWindow(HWND hwnd, UINT message) noexcept;
// std::terminate handler: shows that text, offers a recovery copy of unsaved changes and fails fast,
// keeping the crash report. std::set_terminate is per thread, so wWinMain and each thread entry install it.
void FatalTerminateHandler() noexcept;

void DiagLog(const wchar_t *fmt, ...);

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
void DbgLog(const wchar_t *fmt, ...);
#else
#define DbgLog(fmt, ...) NOOP
#endif

// ============================================================================

inline DocPos abs_p(const DocPos x) {
    return (x >= 0LL) ? x : (0LL - x);
}

// swap
inline void swapos(DocPos *a, DocPos *b) {
    DocPos const t = *a;
    *a = *b;
    *b = t;
}

// Clamp for bounds known only at run time: defined for lower > upper (returns lower), unlike std::clamp.
template <typename T>
constexpr T ClampAnyBounds(T x, T lower, T upper) noexcept
{
    return (x < lower) ? lower : ((x > upper) ? upper : x);
}

inline DocLn d2ln(const double d)
{
    return static_cast<DocLn>(llround(d));
}

// Like d2ln(), but safe for any double: NaN -> 0, out-of-range / Inf -> +/- 9.2233720368547748e18
// (the largest double below 2^63), instead of the unspecified llround() result.
inline DocLn d2lnc(const double d)
{
    const double dMax = 9.2233720368547748e18;
    return isnan(d) ? 0ll : d2ln((d > dMax) ? dMax : ((d < -dMax) ? -dMax : d));
}

inline int f2int(const float f)
{
    return static_cast<int>(lroundf(f));
}

inline float Round10th(const float f) {
    return static_cast<float>(f2int(f * 10.0f)) / 10;
}

inline bool HasNonZeroFraction(const float f) {
    return ((f2int(f * 10.0f) % 10) != 0);
}

inline bool IsKeyDown(int key) {
    return (((GetKeyState(key) >> 8) & 0xff) != 0);
}

inline bool IsAsyncKeyDown(int key) {
    return (((GetAsyncKeyState(key) >> 8) & 0xff) != 0);
}

// ----------------------------------------------------------------------------

inline DWORD GetNumberOfProcessors()
{
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);
    return sysinfo.dwNumberOfProcessors;
}

// ----------------------------------------------------------------------------

inline bool Str2Int(LPCWSTR str, int* value)
{
    LPWSTR end = nullptr;
    *value = static_cast<int>(wcstol(str, &end, 10));
    return (str != end);
}

inline bool Str2Float(LPCWSTR str, float* value)
{
    LPWSTR end = nullptr;
    *value = static_cast<float>(wcstod(str, &end));
    return (str != end);
}

bool StrToFloatEx(WCHAR *wnumber, float *fresult);
void FloatToStr(float fValue, LPWSTR lpszStrg, int cchSize);

// ----------------------------------------------------------------------------

constexpr int RGB_SUB(int x, int y) noexcept { return (x > y) ? (x - y) : (y - x); }

inline COLORREF CalcContrastColor(COLORREF rgb, int alpha) {

    bool const mask = RGB_SUB(MulDiv(rgb >> 0, alpha, SC_ALPHA_OPAQUE) & SC_ALPHA_OPAQUE, 0x80) <= 0x20 &&
                      RGB_SUB(MulDiv(rgb >> 8, alpha, SC_ALPHA_OPAQUE) & SC_ALPHA_OPAQUE, 0x80) <= 0x20 &&
                      RGB_SUB(MulDiv(rgb >> 16, alpha, SC_ALPHA_OPAQUE) & SC_ALPHA_OPAQUE, 0x80) <= 0x20;

    return mask ? ((0x7F7F7F + rgb)) & 0xFFFFFF : (rgb ^ 0xFFFFFF);
}


// factor > 1 pushes dark channels below 0: clamped as int, not wrapped to 0xFF
inline COLORREF ContrastColor(const COLORREF rgb, const float factor)
{
    return RGB(std::clamp<int>(f2int(factor * (GetRValue(rgb) - 128) + 128.0f), 0, 0xFF),
               std::clamp<int>(f2int(factor * (GetGValue(rgb) - 128) + 128.0f), 0, 0xFF),
               std::clamp<int>(f2int(factor * (GetBValue(rgb) - 128) + 128.0f), 0, 0xFF));
}


inline void ColorToHtmlCode(COLORREF rgb, LPWSTR strg, size_t count) {
    StringCchPrintf(strg, count, L"#%02X%02X%02X", static_cast<int>(GetRValue(rgb)), static_cast<int>(GetGValue(rgb)), static_cast<int>(GetBValue(rgb)));
}

// ----------------------------------------------------------------------------

inline LRESULT SendWMCommandEx(HWND hwnd, UINT id, UINT hi) { return SendMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, hi), 0); }
inline LRESULT SendWMCommand(HWND hwnd, UINT id) { return SendWMCommandEx(hwnd, id, 1); }
inline BOOL PostWMCommandEx(HWND hwnd, UINT id, UINT hi) { return PostMessage(hwnd, WM_COMMAND, MAKEWPARAM(id, hi), 0); }
inline BOOL PostWMCommand(HWND hwnd, UINT id) { return PostWMCommandEx(hwnd, id, 1); }

inline LONG SetWindowStyle(HWND hwnd, DWORD style) { return SetWindowLong(hwnd, GWL_STYLE, static_cast<LONG>(style)); }
inline LONG SetWindowExStyle(HWND hwnd, DWORD style) { return SetWindowLong(hwnd, GWL_EXSTYLE, static_cast<LONG>(style)); }

//==== StrIs(Not)Empty() =============================================

inline bool StrIsEmpty(LPCSTR s) {
    return (!s || (*s == '\0'));
}
inline bool StrIsEmpty(LPCWSTR s) {
    return (!s || (*s == L'\0'));
}
inline bool StrIsNotEmpty(LPCSTR s) { return !StrIsEmpty(s); }
inline bool StrIsNotEmpty(LPCWSTR s) { return !StrIsEmpty(s); }

// ----------------------------------------------------------------------------

//inline COLORREF GetBackgroundColor(HWND hwnd) { return GetBkColor(GetDC(hwnd)); }

#define NP3_DARK_BKG_COLOR (Settings2.DarkModeBkgColor)
#define NP3_DARK_BUTTON_COLOR (Settings2.DarkModeBtnFaceColor)
#define NP3_DARK_TEXT_COLOR (Settings2.DarkModeTxtColor)
#define NP3_DARK_CONTRAST (Settings.DarkModeHiglightContrast)

inline int SetModeBkColor(const HDC hdc, const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    return SetBkColor(hdc, bDarkMode ? NP3_DARK_BKG_COLOR : GetSysColor(COLOR_WINDOW));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
#endif
}

inline int SetModeBtnFaceColor(const HDC hdc, const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    return SetBkColor(hdc, bDarkMode ? NP3_DARK_BUTTON_COLOR : GetSysColor(COLOR_BTNFACE));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return SetBkColor(hdc, GetSysColor(COLOR_BTNFACE));
#endif
}

inline COLORREF GetModeBkColor(const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    return bDarkMode ? NP3_DARK_BKG_COLOR : static_cast<COLORREF>(GetSysColor(COLOR_WINDOW));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return static_cast<COLORREF>(GetSysColor(COLOR_WINDOW));
#endif
}

inline COLORREF GetModeBtnfaceColor(const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    return bDarkMode ? NP3_DARK_BUTTON_COLOR : static_cast<COLORREF>(GetSysColor(COLOR_BTNFACE));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return static_cast<COLORREF>(GetSysColor(COLOR_BTNFACE));
#endif
}


inline int SetModeTextColor(const HDC hdc, const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    //return SetTextColor(hdc, bDarkMode ? Settings2.DarkModeTxtColor : GetSysColor(COLOR_WINDOWTEXT));
    return SetTextColor(hdc, bDarkMode ? ContrastColor(NP3_DARK_TEXT_COLOR, (static_cast<float>(NP3_DARK_CONTRAST) / 100.0f)) : GetSysColor(COLOR_WINDOWTEXT));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
#endif
}

inline COLORREF GetModeTextColor(const bool bDarkMode)
{
#ifdef D_NP3_WIN10_DARK_MODE
    //return bDarkMode ? Settings2.DarkModeTxtColor : (COLORREF)GetSysColor(COLOR_WINDOWTEXT);
    return bDarkMode ? ContrastColor(NP3_DARK_TEXT_COLOR, (static_cast<float>(NP3_DARK_CONTRAST) / 100.0f)) : static_cast<COLORREF>(GetSysColor(COLOR_WINDOWTEXT));
#else
    UNREFERENCED_PARAMETER(bDarkMode);
    return static_cast<COLORREF>(GetSysColor(COLOR_WINDOWTEXT));
#endif
}


#ifdef D_NP3_WIN10_DARK_MODE

inline INT_PTR SetDarkModeCtlColors(const HDC hdc, const bool bDarkMode)
{
    if (bDarkMode) {
        SetBkColor(hdc, NP3_DARK_BKG_COLOR);
        SetTextColor(hdc, NP3_DARK_TEXT_COLOR);
    }
    return reinterpret_cast<INT_PTR>(bDarkMode ? Globals.hbrDarkModeBkgBrush : FALSE);
}

#endif

#undef NP3_DARK_BKG_COLOR
#undef NP3_DARK_BUTTON_COLOR
#undef NP3_DARK_TEXT_COLOR
#undef NP3_DARK_CONTRAST

// ----------------------------------------------------------------------------

void GetWinVersionString(LPWSTR szVersionStr, size_t cchVersionStr);

// ----------------------------------------------------------------------------

#define GET_X_LPARAM(lp)    ((int)(short)LOWORD(lp))  // windowsx.h
#define GET_Y_LPARAM(lp)    ((int)(short)HIWORD(lp))  // windowsx.h

// ----------------------------------------------------------------------------

bool SetClipboardText(HWND hwnd, LPCWSTR pszTextW, size_t cchTextW);

// ----------------------------------------------------------------------------

inline void GetCurrentMonitorResolution(HWND hwnd, int* pCXScreen, int* pCYScreen)
{
    HMONITOR const hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfo(hMonitor, &mi);
    *pCXScreen = (mi.rcMonitor.right - mi.rcMonitor.left);
    *pCYScreen = (mi.rcMonitor.bottom - mi.rcMonitor.top);
}

// ----------------------------------------------------------------------------

HRESULT PrivateSetCurrentProcessExplicitAppUserModelID(PCWSTR AppID);
HRESULT SetWindowAppUserModelID(HWND hwnd, PCWSTR AppID, PCWSTR DisplayName);
HRESULT ClearWindowAppUserModelID(HWND hwnd);
HRESULT GetWindowAppUserModelID(HWND hwnd, LPWSTR AppID, size_t cchAppID);
[[nodiscard]] HRESULT GetLaunchLinkAppUserModelID(LPWSTR AppID, size_t cchAppID);

bool IsProcessElevated();
bool IsUserInAdminGroup();
bool IsRunAsAdmin();

[[nodiscard]] bool BitmapMergeAlpha(HBITMAP hbmp,COLORREF crDest);
[[nodiscard]] bool BitmapAlphaBlend(HBITMAP hbmp,COLORREF crDest,BYTE alpha);
[[nodiscard]] bool BitmapGrayScale(HBITMAP hbmp);

bool VerifyContrast(COLORREF cr1,COLORREF cr2);
bool IsFontAvailable(LPCWSTR lpszFontName);

void GetSystemCaptionFontA(LPSTR fontFaceName_out, bool bForceRefresh);
void GetSystemMenuFontA(LPSTR fontFaceName_out, bool bForceRefresh);
void GetSystemMessageFontA(LPSTR fontFaceName_out, bool bForceRefresh);
void GetSystemStatusFontA(LPSTR fontFaceName_out, bool bForceRefresh);

bool  IsCmdEnabled(HWND hwnd, UINT uId);
// Zero-based position of the first submenu directly containing childCmdId, or -1.
int GetSubMenuPosByChildCmd(HMENU hParent, UINT childCmdId);
BOOL  EnableMenuCommand(HMENU hmenu, UINT uId, bool enabled);
DWORD CheckMenuCommand(HMENU hmenu, UINT uId, bool checked);

constexpr UINT SetBtn(bool b) noexcept { return b ? BST_CHECKED : BST_UNCHECKED; }

inline bool IsButtonChecked(HWND hwnd, int iButtonID)
{
    return (IsDlgButtonChecked(hwnd, iButtonID) == BST_CHECKED);
}
inline bool IsButtonIntermediate(HWND hwnd, int iButtonID)
{
    return (IsDlgButtonChecked(hwnd, iButtonID) == BST_INDETERMINATE);
}
inline bool IsButtonUnchecked(HWND hwnd, int iButtonID)
{
    return (IsDlgButtonChecked(hwnd, iButtonID) == BST_UNCHECKED);
}

inline BOOL EnableItem(HWND hwnd, int id, bool b) { return EnableWindow(GetDlgItem(hwnd, id), b); }

inline BOOL EnableCmd(HMENU hmenu, UINT id, bool b) { return EnableMenuCommand(hmenu, id, b); }
inline DWORD CheckCmd(HMENU hmenu, UINT id, bool b) { return CheckMenuCommand(hmenu, id, b); }

inline LRESULT EnableTool(HWND htbar, UINT id, bool b) { return SendMessage(htbar, TB_ENABLEBUTTON, id, MAKELONG(b, 0)); }
inline LRESULT CheckTool(HWND htbar, UINT id, bool b) { return SendMessage(htbar, TB_CHECKBUTTON, id, MAKELONG(b, 0)); }

inline BOOL EnableCmdPos(HMENU hmenu, UINT pos, bool b) { return EnableMenuItem(hmenu, pos, b ? MF_BYPOSITION | MF_ENABLED : MF_BYPOSITION | MF_GRAYED); }
inline DWORD CheckCmdPos(HMENU hmenu, UINT pos, bool b) { return CheckMenuItem(hmenu, pos, b ? MF_BYPOSITION | MF_CHECKED : MF_BYPOSITION | MF_UNCHECKED); }


[[nodiscard]] bool ReadFileXL(HANDLE hFile, char* const lpBuffer, const size_t nNumberOfBytesToRead, size_t* const lpNumberOfBytesRead);
[[nodiscard]] bool WriteFileXL(HANDLE hFile, const char* const lpBuffer, const size_t nNumberOfBytesToWrite, size_t* const lpNumberOfBytesWritten);

bool  SplitFilePathLineNum(LPWSTR lpszPath, int *lineNum);
bool  SplitFilePathLineColNum(LPWSTR lpszPath, int *lineNum, int *colNum);

[[nodiscard]] bool ExtractSelectionOrTokenAtCaret(std::wstring& token);
enum class SelectionPathKind { None, File, Directory };
SelectionPathKind ResolveSelectionToPath(LPCWSTR token, std::wstring& output);
bool ResolveSelectionForOpen(std::wstring& path, int* lineNum, int* colNum, bool* isDir);
// Leaves path unchanged on failure, which is reported.
[[nodiscard]] bool Path_CanonicalizeWithDocAnchorText(std::wstring& path);

bool StrLTrimI(LPWSTR pszSource,LPCWSTR pszTrimChars);

bool StrTrimUTF8(LPSTR psz, LPCSTR pszTrimChars);
char* StrStrIA_UTF8(const char* pszSource, const char* pszSub);

inline bool TrimSpcA(LPSTR lpString)
{
    if (!lpString || !*lpString) {
        return false;
    }
    return StrTrimUTF8(lpString, " \t\v");
};

inline bool TrimSpcW(LPWSTR lpString)
{
    if (!lpString || !*lpString) {
        return false;
    }
    return static_cast<bool>(StrTrim(lpString, L" \t\v"));
};

#if (defined(UNICODE) || defined(_UNICODE))
#define TrimSpc TrimSpcW
#else
#define TrimSpc TrimSpcA
#endif

// lpArgs may equal lpArg1 if the existing input already fits in len characters including the NUL.
bool ExtractFirstArgument(LPCWSTR lpArgs, LPWSTR lpArg1, LPWSTR lpArg2, int len);

void PrepareFilterStr(LPWSTR lpFilter);

void StrTab2Space(LPWSTR lpsz);


size_t FormatNumberStr(LPWSTR lpNumberStr, size_t cch, int fixedWidth);
bool SetDlgItemIntEx(HWND hwnd,int nIdItem,UINT uValue);

///////////////////////////////////////////////////////////////////////
///  UINT  GDI CHARSET values  ==  Scintilla's  SC_CHARSET_XXX values
///////////////////////////////////////////////////////////////////////
constexpr int GdiCharsetToSci(UINT charset) noexcept { return static_cast<int>(charset); }
UINT CodePageFromCharSet(const UINT uCharSet);


//==== UnSlash Functions ======================================================

size_t UnSlashA(LPSTR pchInOut, UINT cpEdit);
size_t UnSlashW(LPWSTR pchInOut, UINT cpEdit);

size_t UnSlashCharW(LPWSTR pchInOut, WCHAR wch);

size_t SlashCtrlW(LPWSTR pchOutput, size_t cchOutLen, LPCWSTR pchInput);
size_t UnSlashCtrlW(LPWSTR pchInOut);


//==== Large Text Conversion ==================================================

// An input longer than INT_MAX fails with ERROR_INVALID_PARAMETER instead of wrapping.
// An output capacity above INT_MAX is clamped: a too-small buffer fails the whole call,
// so the clamp cannot end a result inside a split code point.
inline ptrdiff_t WideCharToMultiByteEx(
    UINT CodePage, DWORD dwFlags, LPCWCH lpWideCharStr, ptrdiff_t cchWideChar,
    LPSTR lpMultiByteStr, ptrdiff_t cbMultiByte, LPCCH lpDefaultChar, LPBOOL lpUsedDefaultChar)
{
    if (cchWideChar > INT_MAX) {
        assert("WideCharToMultiByteEx: input longer than INT_MAX" && false);
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    return static_cast<ptrdiff_t>(WideCharToMultiByte(CodePage, dwFlags, lpWideCharStr, static_cast<int>(cchWideChar),
                                          lpMultiByteStr, static_cast<int>(std::min<ptrdiff_t>(cbMultiByte, INT_MAX)), lpDefaultChar, lpUsedDefaultChar));
}

inline ptrdiff_t MultiByteToWideCharEx(
    UINT CodePage, DWORD dwFlags, LPCCH lpMultiByteStr, ptrdiff_t cbMultiByte,
    LPWSTR lpWideCharStr, ptrdiff_t cchWideChar)
{
    if (cbMultiByte > INT_MAX) {
        assert("MultiByteToWideCharEx: input longer than INT_MAX" && false);
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    return static_cast<ptrdiff_t>(MultiByteToWideChar(CodePage, dwFlags, lpMultiByteStr, static_cast<int>(cbMultiByte),
                                          lpWideCharStr, static_cast<int>(std::min<ptrdiff_t>(cchWideChar, INT_MAX))));
}

// ============================================================================

inline int wcscmp_s(const wchar_t* s1, const wchar_t* s2)
{
    return (s1 && s2) ? wcscmp(s1, s2) : ((s1 ? 1 : (s2 ? -1 : 0)));
}

// Order shown to the user, in the locale of the selected Notepad3 language; NULL sorts first. dwCmpFlags are
// CompareStringEx flags: SORT_STRINGSORT gives the C runtime's wcscoll order, NORM_IGNORECASE alone StrCmpIW's,
// SORT_DIGITSASNUMBERS | NORM_IGNORECASE StrCmpLogicalW's.
inline int StrCompareLinguistic(LPCWSTR s1, LPCWSTR s2, DWORD dwCmpFlags)
{
    if (!s1 || !s2) {
        return s1 ? 1 : (s2 ? -1 : 0);
    }
    int const result = CompareStringEx(Globals.CurrentLngLocaleName, dwCmpFlags, s1, -1, s2, -1, nullptr, nullptr, 0);
    // fails for every call alike (an unknown locale name), so the ordinal fallback keeps a consistent order
    return (result != 0) ? (result - CSTR_EQUAL) : wcscmp(s1, s2);
}

// Ordinal and case-insensitive with Unicode case folding, like file names; for identifiers, not display text.
inline bool StrEqualsOrdinalI(LPCWSTR s1, LPCWSTR s2)
{
    return CompareStringOrdinal(s1, -1, s2, -1, TRUE) == CSTR_EQUAL;
}

inline bool StrStartsWithOrdinalI(LPCWSTR s, LPCWSTR prefix)
{
    auto const n = static_cast<int>(wcslen(prefix));
    return (static_cast<int>(wcsnlen(s, n)) == n) && (CompareStringOrdinal(s, n, prefix, n, TRUE) == CSTR_EQUAL);
}

// The ordinal case mapping keeps the length, so views of different sizes never match.
inline bool StrEqualsOrdinalI(std::wstring_view s1, std::wstring_view s2)
{
    if (s1.size() != s2.size()) {
        return false;
    }
    return s1.empty() || (CompareStringOrdinal(s1.data(), static_cast<int>(s1.size()), s2.data(), static_cast<int>(s2.size()), TRUE) == CSTR_EQUAL);
}

constexpr char AsciiToLower(char c) noexcept
{
    return ((c >= 'A') && (c <= 'Z')) ? static_cast<char>(c - 'A' + 'a') : c;
}

// Folds ASCII letters only, independent of the C runtime locale and the ANSI code page; for keywords in
// document bytes, where other bytes are UTF-8.
inline bool StrEqualsAsciiI(std::string_view s1, std::string_view s2) noexcept
{
    return std::ranges::equal(s1, s2, {}, AsciiToLower, AsciiToLower);
}

// ============================================================================

inline void SwabEx(char* src, char* dest, size_t n)
{
    static int const max = (INT_MAX - (INT_MAX % 2));

    if (n <= static_cast<size_t>(max)) {
        _swab(src, dest, static_cast<int>(n));
    } else {
        size_t size = n - (n % 2LL);
        while (size > static_cast<size_t>(max)) {
            _swab(src, dest, max);
            size -= max;
            src += max;
            dest += max;
        }
        if (size > 0) {
            _swab(src, dest, static_cast<int>(size));
        }
    }
}

// console helper from Print.cpp
//void RedirectIOToConsole();

//==== StrCut methods ===================

WCHAR* StrCutIW(WCHAR* s, const WCHAR* pattern);


//==== StrNextTok methods ===================
WCHAR* StrNextTokW(WCHAR* strg, const WCHAR* tokens);
#define StrNextTok StrNextTokW

// ----------------------------------------------------------------------------

bool StrDelChrW(LPWSTR pszSource, LPCWSTR pCharsToRemove);
bool StrDelChrA(LPSTR pszSource, LPCSTR pCharsToRemove);


//==== StrSafe lstrlen() =======================================================

inline size_t StringCchLenW(LPCWSTR s, size_t n)
{
    n = (n ? n : STRSAFE_MAX_CCH);
    return (s ? wcsnlen_s(s, n) : 0LL);
}
inline size_t StringCchLenA(LPCSTR s, size_t n)
{
    n = (n ? n : STRSAFE_MAX_CCH);
    return (s ? strnlen_s(s, n) : 0LL);
}

// ----------------------------------------------------------------------------

inline WCHAR* StrEndW(const WCHAR* pStart, size_t siz)
{
    // cppcheck-suppress cert-EXP05-C   // Attempt to cast away const - Intended(!)
    return const_cast<WCHAR*>(pStart + StringCchLenW(pStart, siz));
}
inline char* StrEndA(const char* pStart, size_t siz)
{
    // cppcheck-suppress cert-EXP05-C   // Attempt to cast away const - Intended(!)
    return const_cast<char*>(pStart + StringCchLenA(pStart, siz));
}

// ----------------------------------------------------------------------------

inline void StrReplChrW(WCHAR* pStrg, const WCHAR chSearch, const WCHAR chReplace)
{
    while (pStrg && *pStrg) {
        if (*pStrg == chSearch) {
            *pStrg = chReplace;
        }
        ++pStrg;
    }
}
inline void StrReplChrA(CHAR* pStrg, const CHAR chSearch, const CHAR chReplace)
{
    while (pStrg && *pStrg) {
        if (*pStrg == chSearch) {
            *pStrg = chReplace;
        }
        ++pStrg;
    }
}

// ----------------------------------------------------------------------------

inline bool IsSameCharSequence(const char* pSrc, const char* pCmp, CONST DocPos len) {
    DocPos i = 0;
    for (i = 0; (i < len) && (pSrc[i] == pCmp[i]); ++i) {}
    return (i == len);
}


// ----------------------------------------------------------------------------

// Is the character an octal digit?
inline bool IsOctalDigitA(const char ch)
{
    return ((ch >= '0') && (ch <= '7'));
}

// Is the character a decimal digit?
inline bool IsDigitA(const char ch)
{
    return ((ch >= '0') && (ch <= '9'));
}
inline bool IsDigitW(const WCHAR wch)
{
    return ((wch >= L'0') && (wch <= L'9'));
}

// Is the character a white space char?
inline bool IsBlankCharA(const char ch)
{
    return ((ch == ' ') || (ch == '\t'));
}
inline bool IsBlankCharW(const WCHAR wch)
{
    return ((wch == L' ') || (wch == L'\t'));
}

// no encoding for safe chars
inline bool IsAlphaNumericW(const WCHAR ch)
{
    return
        ((ch >= L'0') && (ch <= L'9')) ||
        ((ch >= L'a') && (ch <= L'z')) ||
        ((ch >= L'A') && (ch <= L'Z'));
}

// If the character is an hexadecimal digit, get its value.
inline int GetHexDigitA(const char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    return -1;
}

inline int GetHexDigitW(const WCHAR ch)
{
    if (ch >= L'0' && ch <= L'9') {
        return ch - L'0';
    }
    if (ch >= L'A' && ch <= L'F') {
        return ch - L'A' + 10;
    }
    if (ch >= L'a' && ch <= L'f') {
        return ch - L'a' + 10;
    }
    return -1;
}
// ----------------------------------------------------------------------------

[[nodiscard]] HRESULT UrlEscapeEx(LPCWSTR lpURL, LPWSTR lpEscaped, DWORD* pcchEscaped, bool bEscReserved);
[[nodiscard]] HRESULT UrlUnescapeEx(LPWSTR lpURL, LPWSTR lpUnescaped, DWORD* pcchUnescaped);

int    ReadStrgsFromCSV(LPCWSTR wchCSVStrg, prefix_t sMatrix[], int iCount, int iLen, LPCWSTR sDefault);
size_t ReadVectorFromString(LPCWSTR wchStrg, int iVector[], size_t iCount, int iMin, int iMax, int iDefault, bool ordered);
size_t NormalizeColumnVector(LPSTR chStrg_in, LPWSTR wchStrg_out, size_t iCount);

inline constexpr int MAX_ESCAPE_HEX_DIGIT = 4;
int Hex2Char(char* ch, int cnt);


void CloseNonModalDialogs();
void CloseApplication();

// ----------------------------------------------------------------------------

inline int PointSizeToFontHeight(const float fPtHeight, const HDC hdc) {
    return -MulDiv(f2int(fPtHeight * 100.0f), GetDeviceCaps(hdc, LOGPIXELSY), 72 * SC_FONT_SIZE_MULTIPLIER);
}

// ----------------------------------------------------------------------------


inline LONG64 GetTicks_ms() {
    LARGE_INTEGER freq;
    if (!QueryPerformanceFrequency(&freq)) {
        return static_cast<LONG64>(GetTickCount64());
    }
    LARGE_INTEGER ticks;
    if (!QueryPerformanceCounter(&ticks)) {
        return static_cast<LONG64>(GetTickCount64());
    }
    return (ticks.QuadPart * 1000LL) / freq.QuadPart;
}

// ----------------------------------------------------------------------------

inline POINT POINTFromLParam(LPARAM lParam)
{
    POINT const pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    return pt;
};

// ----------------------------------------------------------------------------


#endif //_NP3_HELPERS_H_

///   End of Helpers.h   ///
