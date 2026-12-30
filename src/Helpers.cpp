// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Helpers.c                                                                   *
*   General helper functions                                                  *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*   Parts taken from SciTE, (c) Neil Hodgson                                  *
*   MinimizeToTray, (c) 2000 Matthew Ellis                                    *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include "TargetVersion.h"
#include <shlobj.h>
#include <shellapi.h>
#include <propkey.h>
#include <cctype>
#include <cwchar>

#include <algorithm>
#include <new>
#include <string>


#include "Helpers.h"

#include "PathLib.h"
#include "Encoding.h"
#include "Dialogs.h"
#include "SciCall.h"
#include "DarkMode/DarkMode.h"
#include "Version.h"



//=============================================================================


static void _DiagnosticVLog(const wchar_t *fmt, va_list args)
{
    DWORD const lastError = GetLastError();
    wchar_t buf[2048] = L"Notepad3: ";
    size_t const prefixLength = CONSTSTRGLEN(L"Notepad3: ");
    StringCchVPrintfW(buf + prefixLength, COUNTOF(buf) - prefixLength, fmt, args);
    OutputDebugStringW(buf);
    SetLastError(lastError);
}

void DiagLog(const wchar_t *fmt, ...)
{
    va_list va = nullptr;
    va_start(va, fmt);
    _DiagnosticVLog(fmt, va);
    va_end(va);
}

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
void DbgLog(const wchar_t *fmt, ...)
{
    va_list va = nullptr;
    va_start(va, fmt);
    _DiagnosticVLog(fmt, va);
    va_end(va);
}
#endif

//=============================================================================
//
//  Cut of substrings defined by pattern
//
WCHAR* StrCutIW(WCHAR* s,const WCHAR* pattern)
{
    WCHAR* p = nullptr;
    do {
        p = StrStrIW(s,pattern);
        if (p) {
            const WCHAR* q = p + StringCchLenW(pattern,0);
            while ((*p++ = *q++) != L'\0') {}
        }
    } while (p);
    return s;
}
//=============================================================================


//=============================================================================
//
//  StrDelChrA()
//
bool StrDelChrA(LPSTR pszSource, LPCSTR pCharsToRemove)
{
    if (!pszSource || !pCharsToRemove) {
        return false;
    }

    LPSTR pch = pszSource;
    while (*pch) {
        LPSTR prem = pch;
        while (StrChrA(pCharsToRemove, *prem)) {
            ++prem;
        }
        if (prem > pch) {
            MoveMemory(pch, prem, sizeof(CHAR)*(StringCchLenA(prem,0) + 1));
        }
        ++pch;
    }
    return true;
}


//=============================================================================
//
//  StrDelChrW()
//
bool StrDelChrW(LPWSTR pszSource, LPCWSTR pCharsToRemove)
{
    if (!pszSource || !pCharsToRemove) {
        return false;
    }
    LPWSTR pch = pszSource;
    while (*pch) {
        LPWSTR prem = pch;
        while (StrChrW(pCharsToRemove, *prem)) {
            ++prem;
        }
        if (prem > pch) {
            MoveMemory(pch, prem, sizeof(WCHAR)*(StringCchLenW(prem,0) + 1));
        }
        ++pch;
    }
    return true;
}


//=============================================================================
//
//  Find next token in string
//
WCHAR* StrNextTokW(WCHAR* strg, const WCHAR* tokens)
{
    WCHAR* n = nullptr;
    const WCHAR* t = tokens;
    while (t && *t) {
        WCHAR* const f = StrChrW(strg, *t);
        if (!n || (f && (f < n))) {
            n = f;
        }
        ++t;
    }
    return n;
}

//=============================================================================
//
//  GetWinVersionString()
//

// _GetTrueWindowsVersion() removed — use GetWindowsBuildNumber() from DarkMode.cpp
// ----------------------------------------------------------------------------


void GetWinVersionString(LPWSTR szVersionStr, size_t cchVersionStr)
{
    StringCchCopy(szVersionStr, cchVersionStr, L"OS Version: Windows ");

    DWORD const build = GetWindowsBuildNumber(nullptr, nullptr);

    StringCchCat(szVersionStr, cchVersionStr, IsWindowsServer() ? ((build >= 17134) ? L"Server 2019 " : L"Server 2016 ") :
                                                                  ((build >= 22000) ? L"11 " : L"10 "));

    WCHAR win10ver[80] = { L'\0' };
    StringCchPrintf(win10ver, COUNTOF(win10ver), L" Version %s (Build %lu)", _Win10BuildToReleaseId(build), build);
    StringCchCat(szVersionStr, cchVersionStr, win10ver);
}


//=============================================================================
//
//  SetClipboardTextW()
//
bool SetClipboardText(HWND hwnd, LPCWSTR pszTextW, size_t cchTextW)
{
    bool ok = false;
    HANDLE const hData = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (cchTextW + 1) * sizeof(WCHAR));
    if (hData) {
        auto* const pszNew = static_cast<WCHAR*>(GlobalLock(hData));
        if (pszNew) {
            StringCchCopy(pszNew, cchTextW + 1, pszTextW);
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
    return ok;
}


//=============================================================================
//
//  PrivateSetCurrentProcessExplicitAppUserModelID()
//
HRESULT PrivateSetCurrentProcessExplicitAppUserModelID(PCWSTR AppID)
{
    if (StrIsEmpty(AppID)) {
        return(S_OK);
    }

    if (StrEqualsOrdinalI(AppID, L"(default)")) {
        return(S_OK);
    }

    return SetCurrentProcessExplicitAppUserModelID(AppID);
}


//=============================================================================
//
//  SetWindowAppUserModelID()
//
static HRESULT _SetPropertyString(IPropertyStore* pps, REFPROPERTYKEY key, PCWSTR value)
{
    PROPVARIANT pv;
    PropVariantInit(&pv);
    pv.vt = VT_LPWSTR;
    HRESULT hr = SHStrDupW(value, &pv.pwszVal);
    if (SUCCEEDED(hr)) {
        hr = pps->SetValue(key, pv);
        PropVariantClear(&pv);
    }
    return hr;
}

HRESULT SetWindowAppUserModelID(HWND hwnd, PCWSTR AppID, PCWSTR DisplayName)
{
    if (!hwnd || StrIsEmpty(AppID)) {
        return S_OK;
    }
    if (StrEqualsOrdinalI(AppID, L"(default)")) {
        return S_OK;
    }

    IPropertyStore* pps = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(hwnd, IID_IPropertyStore, reinterpret_cast<void**>(&pps));
    if (SUCCEEDED(hr)) {
        // without relaunch info, the taskbar cannot start a new instance (Shift+Click) for an explicit AppID
        DWORD argumentError = ERROR_SUCCESS;
        std::wstring executable;
        if (Path_GetModuleFilePathText(executable)) {
            std::wstring command = L"\"";
            command += executable;
            command += L'"';
            HRESULT const commandResult = _SetPropertyString(pps, PKEY_AppUserModel_RelaunchCommand, command.c_str());
            if (commandResult == E_OUTOFMEMORY || commandResult == HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)) {
                argumentError = ERROR_OUTOFMEMORY;
            }
        }
        else { argumentError = ERROR_PATH_NOT_FOUND; }
        _SetPropertyString(pps, PKEY_AppUserModel_RelaunchDisplayNameResource, DisplayName);

        hr = _SetPropertyString(pps, PKEY_AppUserModel_ID, AppID);
        pps->Release();
        if (argumentError != ERROR_SUCCESS) {
            InfoBoxLastError(L"AppUserModelID", argumentError);
        }
    }
    return hr;
}


//=============================================================================
//
//  ClearWindowAppUserModelID()
//
HRESULT ClearWindowAppUserModelID(HWND hwnd)
{
    IPropertyStore* pps = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(hwnd, IID_IPropertyStore, reinterpret_cast<void**>(&pps));
    if (SUCCEEDED(hr)) {
        PROPVARIANT pv;
        PropVariantInit(&pv); // VT_EMPTY removes the property
        pps->SetValue(PKEY_AppUserModel_ID, pv);
        pps->SetValue(PKEY_AppUserModel_RelaunchCommand, pv);
        hr = pps->SetValue(PKEY_AppUserModel_RelaunchDisplayNameResource, pv);
        pps->Release();
    }
    return hr;
}


//=============================================================================
//
//  GetWindowAppUserModelID()
//
static HRESULT _GetAppIDFromStore(IPropertyStore* pps, LPWSTR AppID, size_t cchAppID)
{
    PROPVARIANT pv;
    PropVariantInit(&pv);
    HRESULT hr = pps->GetValue(PKEY_AppUserModel_ID, &pv);
    if (SUCCEEDED(hr)) {
        hr = (pv.vt == VT_LPWSTR) ? StringCchCopy(AppID, cchAppID, pv.pwszVal) : E_FAIL;
        PropVariantClear(&pv);
    }
    return hr;
}

HRESULT GetWindowAppUserModelID(HWND hwnd, LPWSTR AppID, size_t cchAppID)
{
    IPropertyStore* pps = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(hwnd, IID_IPropertyStore, reinterpret_cast<void**>(&pps));
    if (SUCCEEDED(hr)) {
        hr = _GetAppIDFromStore(pps, AppID, cchAppID);
        pps->Release();
    }
    return hr;
}


//=============================================================================
//
//  GetLaunchLinkAppUserModelID()
//
HRESULT GetLaunchLinkAppUserModelID(LPWSTR AppID, size_t cchAppID)
{
    // taskbar Shift+Click launches via a shell link (implicit app shortcut) carrying the button's AppID
    STARTUPINFOW si = { sizeof(STARTUPINFOW) };
    GetStartupInfoW(&si);
    if (!(si.dwFlags & STARTF_TITLEISLINKNAME) || StrIsEmpty(si.lpTitle)) {
        return E_FAIL;
    }
    IPropertyStore* pps = nullptr;
    HRESULT hr = SHGetPropertyStoreFromParsingName(si.lpTitle, nullptr, GPS_DEFAULT, IID_IPropertyStore, reinterpret_cast<void**>(&pps));
    if (SUCCEEDED(hr)) {
        hr = _GetAppIDFromStore(pps, AppID, cchAppID);
        pps->Release();
    }
    return hr;
}


//=============================================================================
//
//  IsProcessElevated()
//
//   PURPOSE: The function gets the elevation information of the current
//   process. It dictates whether the process is elevated or not. Token
//   elevation is only available on Windows Vista and newer operating
//   systems, thus IsProcessElevated throws a C++ exception if it is called
//   on systems prior to Windows Vista. It is not appropriate to use this
//   function to determine whether a process is run as administartor.
//
//   RETURN VALUE: Returns TRUE if the process is elevated. Returns FALSE if
//   it is not.
//
//   NOTE: TOKEN_INFORMATION_CLASS provides TokenElevationType to check the
//   elevation type (TokenElevationTypeDefault / TokenElevationTypeLimited /
//   TokenElevationTypeFull) of the process. It is different from
//   TokenElevation in that, when UAC is turned off, elevation type always
//   returns TokenElevationTypeDefault even though the process is elevated
//   (Integrity Level == High). In other words, it is not safe to say if the
//   process is elevated based on elevation type. Instead, we should use
//   TokenElevation.
//
bool IsProcessElevated()
{
    bool bIsElevated = false;
    HANDLE hToken = nullptr;
    Globals.dwLastError = ERROR_SUCCESS;
    const WCHAR* pLastErrMsg = L"";

    do {
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
            TOKEN_ELEVATION elevationToken;
            DWORD const expectedRetVal = sizeof(TOKEN_ELEVATION);
            DWORD dwReturnLength = 0;
            if (GetTokenInformation(hToken, TokenElevation, &elevationToken, expectedRetVal, &dwReturnLength)) {
                if (dwReturnLength == expectedRetVal) {
                    bIsElevated = elevationToken.TokenIsElevated;
                }
            }
        } else {
            Globals.dwLastError = GetLastError();
            pLastErrMsg = L"IsProcessElevated()";
            break;
        }
    } while (false); // Centralized cleanup for all allocated resources.

    if (hToken) {
        CloseHandle(hToken);
        hToken = nullptr;
    }

    if (Globals.dwLastError != ERROR_SUCCESS) {
        InfoBoxLastError(pLastErrMsg, Globals.dwLastError);
    }

    return bIsElevated;
}

//=============================================================================
//
//   IsUserInAdminGroup()
//
//   PURPOSE: The function checks whether the primary access token of the
//   process belongs to user account that is a member of the local
//   Administrators group, even if it currently is not elevated.
//
//   RETURN VALUE: Returns TRUE if the primary access token of the process
//   belongs to user account that is a member of the local Administrators
//   group. Returns FALSE if the token does not.
//
//
//
bool IsUserInAdminGroup()
{
    BOOL fInAdminGroup = FALSE;
    HandlePtr token;
    HandlePtr tokenToCheck;

    Globals.dwLastError = ERROR_SUCCESS;
    const WCHAR* pLastErrMsg = L"";

    do {
        // Open the primary access token of the process for query and duplicate.
        HANDLE hToken = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &hToken)) {
            Globals.dwLastError = GetLastError();
            pLastErrMsg = L"OpenProcessToken()";
            break;
        }
        token.reset(hToken);

        DWORD cbSize = 0;

        // Determine token type: limited, elevated, or default.
        TOKEN_ELEVATION_TYPE elevType = TokenElevationTypeDefault;
        if (!GetTokenInformation(token.get(), TokenElevationType, &elevType, sizeof(elevType), &cbSize)) {
            Globals.dwLastError = GetLastError();
            pLastErrMsg = L"GetTokenInformation()";
            break;
        }

        // If limited, get the linked elevated token for further check.
        if (TokenElevationTypeLimited == elevType) {
            HANDLE hLinkedToken = nullptr;
            if (!GetTokenInformation(token.get(), TokenLinkedToken, &hLinkedToken, sizeof(hLinkedToken), &cbSize)) {
                Globals.dwLastError = GetLastError();
                pLastErrMsg = L"GetTokenInformation()";
                break;
            }
            tokenToCheck.reset(hLinkedToken);
        }

        // CheckTokenMembership requires an impersonation token. If we just got a
        // linked token, it already is an impersonation token.  If we did not get
        // a linked token, duplicate the original into an impersonation token for
        // CheckTokenMembership.
        if (!tokenToCheck) {
            HANDLE hDuplicate = nullptr;
            if (!DuplicateToken(token.get(), SecurityIdentification, &hDuplicate)) {
                Globals.dwLastError = GetLastError();
                pLastErrMsg = L"DuplicateToken()";
                break;
            }
            tokenToCheck.reset(hDuplicate);
        }

        // Create the SID corresponding to the Administrators group.
        BYTE adminSID[SECURITY_MAX_SID_SIZE];
        cbSize = sizeof(adminSID);
        if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, &adminSID, &cbSize)) {
            Globals.dwLastError = GetLastError();
            pLastErrMsg = L"CreateWellKnownSid()";
            break;
        }

        // Check if the token to be checked contains admin SID.
        // http://msdn.microsoft.com/en-us/library/aa379596(VS.85).aspx:
        // To determine whether a SID is enabled in a token, that is, whether it
        // has the SE_GROUP_ENABLED attribute, call CheckTokenMembership.
        if (!CheckTokenMembership(tokenToCheck.get(), &adminSID, &fInAdminGroup)) {
            Globals.dwLastError = GetLastError();
            pLastErrMsg = L"CheckTokenMembership()";
            break;
        }

    } while (false);

    if (Globals.dwLastError != ERROR_SUCCESS) {
        InfoBoxLastError(pLastErrMsg, Globals.dwLastError);
    }

    return fInAdminGroup;
}


//=============================================================================
//
//   IsRunAsAdmin()
//
//   PURPOSE: The function checks whether the current process is run as
//   administrator. In other words, it dictates whether the primary access
//   token of the process belongs to user account that is a member of the
//   local Administrators group and it is elevated.
//
//   RETURN VALUE: Returns TRUE if the primary access token of the process
//   belongs to user account that is a member of the local Administrators
//   group and it is elevated. Returns FALSE if the token does not.
//
bool IsRunAsAdmin()
{
    BOOL fIsRunAsAdmin = FALSE;
    PSID pAdministratorsGroup = nullptr;

    Globals.dwLastError = ERROR_SUCCESS;

    do {
        //const WCHAR* pLastErrMsg = L"";

        // Allocate and initialize a SID of the administrators group.
        SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
        if (!AllocateAndInitializeSid(
                    &NtAuthority,
                    2,
                    SECURITY_BUILTIN_DOMAIN_RID,
                    DOMAIN_ALIAS_RID_ADMINS,
                    0, 0, 0, 0, 0, 0,
                    &pAdministratorsGroup)) {
            Globals.dwLastError = GetLastError();
            //pLastErrMsg = L"AllocateAndInitializeSid()";
            break;
        }

        // Determine whether the SID of administrators group is enabled in
        // the primary access token of the process.
        if (!CheckTokenMembership(nullptr, pAdministratorsGroup, &fIsRunAsAdmin)) {
            Globals.dwLastError = GetLastError();
            //pLastErrMsg = L"CheckTokenMembership()";
            break;
        }

    } while (false); // Centralized cleanup for all allocated resources.

    // Centralized cleanup for all allocated resources.
    if (pAdministratorsGroup) {
        FreeSid(pAdministratorsGroup);
        pAdministratorsGroup = nullptr;
    }

    return static_cast<bool>(fIsRunAsAdmin);
}

//=============================================================================
//
//  BitmapMergeAlpha()
//  Merge alpha channel into color channel
//
bool BitmapMergeAlpha(HBITMAP hbmp,COLORREF crDest)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {
        if (bmp.bmBitsPixel == 32) {
            auto *prgba = static_cast<RGBQUAD*>(bmp.bmBits);
            if (prgba) {
                for (int y = 0; y < bmp.bmHeight; y++) {
                    for (int x = 0; x < bmp.bmWidth; x++) {
                        BYTE const alpha = prgba[x].rgbReserved;
                        prgba[x].rgbRed = ((prgba[x].rgbRed * alpha) + (GetRValue(crDest) * (255 - alpha))) >> 8;
                        prgba[x].rgbGreen = ((prgba[x].rgbGreen * alpha) + (GetGValue(crDest) * (255 - alpha))) >> 8;
                        prgba[x].rgbBlue = ((prgba[x].rgbBlue * alpha) + (GetBValue(crDest) * (255 - alpha))) >> 8;
                        prgba[x].rgbReserved = 0xFF;
                    }
                    prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
                }
                return true;
            }
        }
    }
    return false;
}


//=============================================================================
//
//  BitmapAlphaBlend()
//  Perform alpha blending to color channel only
//
bool BitmapAlphaBlend(HBITMAP hbmp,COLORREF crDest,BYTE alpha)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {
        if (bmp.bmBitsPixel == 32) {
            auto *prgba = static_cast<RGBQUAD*>(bmp.bmBits);
            if (prgba) {
                for (int y = 0; y < bmp.bmHeight; y++) {
                    for (int x = 0; x < bmp.bmWidth; x++) {
                        prgba[x].rgbRed = ((prgba[x].rgbRed * alpha) + (GetRValue(crDest) * (255 - alpha))) >> 8;
                        prgba[x].rgbGreen = ((prgba[x].rgbGreen * alpha) + (GetGValue(crDest) * (255 - alpha))) >> 8;
                        prgba[x].rgbBlue = ((prgba[x].rgbBlue * alpha) + (GetBValue(crDest) * (255 - alpha))) >> 8;
                    }
                    prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
                }
                return true;
            }
        }
    }
    return false;
}


//=============================================================================
//
//  BitmapGrayScale()
//  Gray scale color channel only
//
bool BitmapGrayScale(HBITMAP hbmp)
{
    BITMAP bmp;
    if (GetObject(hbmp,sizeof(BITMAP),&bmp)) {
        if (bmp.bmBitsPixel == 32) {
            auto *prgba = static_cast<RGBQUAD*>(bmp.bmBits);
            if (prgba) {
                for (int y = 0; y < bmp.bmHeight; y++) {
                    for (int x = 0; x < bmp.bmWidth; x++) {
                        prgba[x].rgbRed = prgba[x].rgbGreen = prgba[x].rgbBlue =
                                ((static_cast<BYTE>((prgba[x].rgbRed * 38 + prgba[x].rgbGreen * 75 + prgba[x].rgbBlue * 15) >> 7) * 0x80) + (0xD0 * (255 - 0x80))) >> 8;
                    }
                    prgba = reinterpret_cast<RGBQUAD*>(reinterpret_cast<LPBYTE>(prgba) + bmp.bmWidthBytes);
                }
                return true;
            }
        }
    }
    return false;
}


//=============================================================================
//
//  VerifyContrast()
//  Check if two colors can be distinguished
//
bool VerifyContrast(COLORREF cr1,COLORREF cr2)
{
    BYTE const r1 = GetRValue(cr1);
    BYTE const g1 = GetGValue(cr1);
    BYTE const b1 = GetBValue(cr1);
    BYTE const r2 = GetRValue(cr2);
    BYTE const g2 = GetGValue(cr2);
    BYTE const b2 = GetBValue(cr2);
    return (((abs((3*r1 + 5*g1 + 1*b1) - (3*r2 + 6*g2 + 1*b2))) >= 400) ||
            ((abs(r1-r2) + abs(b1-b2) + abs(g1-g2)) >= 400));
}


//=============================================================================
//
//  IsFontAvailable()
//  Test if a certain font is installed on the system
//
static int CALLBACK EnumFontFamExProcFound(CONST LOGFONT *plf, CONST TEXTMETRIC *ptm, DWORD FontType, LPARAM lParam) noexcept {

    UNREFERENCED_PARAMETER(plf);
    UNREFERENCED_PARAMETER(ptm);
    UNREFERENCED_PARAMETER(FontType);
    *(reinterpret_cast<bool*>(lParam)) = true;
    return 0; // stop further enumerating
}

bool IsFontAvailable(LPCWSTR lpszFontName) {

    BOOL fFound = FALSE;
    if (!lpszFontName)
        return fFound;

    LOGFONT lf = {};
    StringCchCopy(lf.lfFaceName, LF_FACESIZE, lpszFontName);
    lf.lfCharSet = DEFAULT_CHARSET;

    HDC hDC = GetDC(nullptr);
    EnumFontFamiliesEx(hDC, &lf, EnumFontFamExProcFound, reinterpret_cast<LPARAM>(&fFound), 0);
    ReleaseDC(nullptr, hDC);

    return fFound;
}


//=============================================================================
//
//  GetNonClientMetricsA()
//
static LPNONCLIENTMETRICSA _GetNonClientMetricsA(bool bForceRefresh)
{
    static NONCLIENTMETRICSA ncm = {};
    if (!ncm.cbSize || bForceRefresh) {
        size_t const cbSize = sizeof(NONCLIENTMETRICSA);
        ZeroMemory(&ncm, cbSize);
        ncm.cbSize = static_cast<UINT>(cbSize);
        SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, static_cast<UINT>(cbSize), &ncm, 0);
    }
    return &ncm;
}

void GetSystemCaptionFontA(LPSTR fontFaceName_out, bool bForceRefresh)
{
    LPNONCLIENTMETRICSA const pncm = _GetNonClientMetricsA(bForceRefresh);
    StringCchCopyA(fontFaceName_out, LF_FACESIZE, pncm->lfCaptionFont.lfFaceName);
}
void GetSystemMenuFontA(LPSTR fontFaceName_out, bool bForceRefresh)
{
    LPNONCLIENTMETRICSA const pncm = _GetNonClientMetricsA(bForceRefresh);
    StringCchCopyA(fontFaceName_out, LF_FACESIZE, pncm->lfMenuFont.lfFaceName);
}
void GetSystemMessageFontA(LPSTR fontFaceName_out, bool bForceRefresh)
{
    LPNONCLIENTMETRICSA const pncm = _GetNonClientMetricsA(bForceRefresh);
    StringCchCopyA(fontFaceName_out, LF_FACESIZE, pncm->lfMessageFont.lfFaceName);
}
void GetSystemStatusFontA(LPSTR fontFaceName_out, bool bForceRefresh)
{
    LPNONCLIENTMETRICSA const pncm = _GetNonClientMetricsA(bForceRefresh);
    StringCchCopyA(fontFaceName_out, LF_FACESIZE, pncm->lfStatusFont.lfFaceName);
}


int GetSubMenuPosByChildCmd(HMENU hParent, UINT childCmdId)
{
    int const count = GetMenuItemCount(hParent);
    for (int i = 0; i < count; ++i) {
        HMENU const hSub = GetSubMenu(hParent, i);
        if (hSub) {
            int const subCount = GetMenuItemCount(hSub);
            for (int j = 0; j < subCount; ++j) {
                if (GetMenuItemID(hSub, j) == childCmdId) {
                    return i;
                }
            }
        }
    }
    return -1;
}


//=============================================================================
//
//  Update every occurrence, including aliases in nested submenus.
//
static void _SetMenuCommandState(HMENU hmenu, UINT uId, UINT flags, bool checking)
{
    int const    count = GetMenuItemCount(hmenu);
    MENUITEMINFO item = {};
    item.cbSize = sizeof(item);
    item.fMask = MIIM_ID | MIIM_SUBMENU;

    for (int pos = 0; pos < count; ++pos) {
        if (!GetMenuItemInfo(hmenu, pos, TRUE, &item)) {
            continue;
        }
        if (item.wID == uId) {
            if (checking) {
                CheckMenuItem(hmenu, pos, MF_BYPOSITION | flags);
            }
            else {
                EnableMenuItem(hmenu, pos, MF_BYPOSITION | flags);
            }
        }
        if (item.hSubMenu) {
            _SetMenuCommandState(item.hSubMenu, uId, flags, checking);
        }
    }
}

BOOL EnableMenuCommand(HMENU hmenu, UINT uId, bool enabled)
{
    UINT const flags = enabled ? MF_ENABLED : MF_GRAYED;
    BOOL const previous = EnableMenuItem(hmenu, uId, MF_BYCOMMAND | flags);
    if (previous != -1) {
        _SetMenuCommandState(hmenu, uId, flags, false);
    }
    return previous;
}

DWORD CheckMenuCommand(HMENU hmenu, UINT uId, bool checked)
{
    UINT const  flags = checked ? MF_CHECKED : MF_UNCHECKED;
    DWORD const previous = CheckMenuItem(hmenu, uId, MF_BYCOMMAND | flags);
    if (previous != static_cast<DWORD>(-1)) {
        _SetMenuCommandState(hmenu, uId, flags, true);
    }
    return previous;
}

//=============================================================================
//
//  IsCmdEnabled()
//
bool IsCmdEnabled(HWND hwnd, UINT uId)
{
    HMENU hmenu = GetMenu(hwnd);
    if (!hmenu && (hwnd == Globals.hwndMain)) {
        hmenu = Globals.hMainMenu;
    }
    SendMessage(hwnd, WM_INITMENU, reinterpret_cast<WPARAM>(hmenu), 0);
    UINT const ustate = GetMenuState(hmenu, uId, MF_BYCOMMAND);
    return ((ustate == 0xFFFFFFFF) ? true : (!(ustate & (MF_GRAYED | MF_DISABLED))));
}


//=============================================================================
//
//  ReadFileXL()
//
bool ReadFileXL(HANDLE hFile, char* const lpBuffer, const size_t nNumberOfBytesToRead, size_t* const lpNumberOfBytesRead)
{
    DWORD dwRead = 0;
    size_t bytesRead = 0ULL;
    size_t bytesLeft = nNumberOfBytesToRead;
    bool bReadOk = false;
    do {
        DWORD const chunk_size = (bytesLeft < static_cast<size_t>(DWORD_MAX)) ? static_cast<DWORD>(bytesLeft) : DWORD_MAX - 1UL;
        bReadOk = ReadFile(hFile, &lpBuffer[bytesRead], chunk_size, &dwRead, nullptr);
        bytesRead += static_cast<size_t>(dwRead);
        bytesLeft -= static_cast<size_t>(dwRead);
    } while (bReadOk && ((dwRead != 0) && (bytesLeft > 0)));

    *lpNumberOfBytesRead = bytesRead;
    return (bytesRead == nNumberOfBytesToRead);
}

//=============================================================================
//
//  WriteFileXL()
//
FileWriteXLResult WriteFileXLWithResult(HANDLE hFile, const char* const lpBuffer, const size_t nNumberOfBytesToWrite) noexcept
{
    DWORD dwWritten = 0;
    size_t bytesLeft = nNumberOfBytesToWrite;
    FileWriteXLResult result = { .bytesWritten = 0, .writeSucceeded = false, .flushSucceeded = false,
                                 .writeError = ERROR_SUCCESS, .flushError = ERROR_SUCCESS };
    do {
        DWORD const chunk_size = (bytesLeft < static_cast<size_t>(DWORD_MAX)) ? static_cast<DWORD>(bytesLeft) : DWORD_MAX - 1UL;

        result.writeSucceeded = WriteFile(hFile, &lpBuffer[result.bytesWritten], chunk_size, &dwWritten, nullptr);
        if (!result.writeSucceeded) { result.writeError = GetLastError(); }
        result.bytesWritten += static_cast<size_t>(dwWritten);
        bytesLeft -= static_cast<size_t>(dwWritten);
    } while (result.writeSucceeded && ((dwWritten != 0) && (bytesLeft > 0)));

    // a deferred write error (network share, full disk) surfaces only here; the atomic save relies on it
    result.flushSucceeded = FlushFileBuffers(hFile);
    if (!result.flushSucceeded) { result.flushError = GetLastError(); }
    return result;
}

bool WriteFileXL(HANDLE hFile, const char* const lpBuffer, const size_t nNumberOfBytesToWrite, size_t* const lpNumberOfBytesWritten)
{
    FileWriteXLResult const result = WriteFileXLWithResult(hFile, lpBuffer, nNumberOfBytesToWrite);
    *lpNumberOfBytesWritten = result.bytesWritten;
    return (result.bytesWritten == nNumberOfBytesToWrite) && result.flushSucceeded;
}


//=============================================================================
//
//  StrLTrimI()
//
bool StrLTrimI(LPWSTR pszSource,LPCWSTR pszTrimChars)
{
    if (!pszSource || !*pszSource) {
        return false;
    }

    LPWSTR psz = pszSource;
    while (StrChrI(pszTrimChars, *psz)) {
        ++psz;
    }

    MoveMemory(pszSource, psz, sizeof(WCHAR)*(StringCchLenW(psz,0) + 1));

    return (psz != pszSource);
}


//=============================================================================
//
//  StrTrimUTF8()
//
//  Code-page independent in-place replacement for StrTrimA() on UTF-8 buffers.
//  StrTrimA() is DBCS-aware and walks the string via the process ANSI code page
//  (CharNextA). On a DBCS system ANSI code page (e.g. CP-936/932/949/950) a UTF-8
//  trail byte can be mistaken for a lead byte and "swallow" a following \r/\n,
//  so trailing EOLs are not stripped (issue #5963: "Sort Lines" inserts blank
//  lines). All our trim characters are ASCII (< 0x80) and every UTF-8 non-ASCII
//  byte is >= 0x80, so a plain byte-wise trim can never partially match a
//  multibyte sequence and is correct regardless of the system locale.
//
bool StrTrimUTF8(LPSTR psz, LPCSTR pszTrimChars)
{
    if (!psz || !*psz || !pszTrimChars) {
        return false;
    }

    size_t const orgLen = StringCchLenA(psz, 0);

    LPSTR start = psz;
    while (*start && (static_cast<unsigned char>(*start) < 0x80) && StrChrA(pszTrimChars, *start)) {
        ++start;
    }

    LPSTR end = start + StringCchLenA(start, 0);
    while ((end > start) && (static_cast<unsigned char>(end[-1]) < 0x80) && StrChrA(pszTrimChars, end[-1])) {
        --end;
    }
    *end = '\0';

    auto const newLen = static_cast<size_t>(end - start);
    if (start != psz) {
        MoveMemory(psz, start, newLen + 1);
    }
    return (newLen != orgLen);
}


//=============================================================================
//
//  StrStrIA_UTF8()
//
//  Code-page independent, byte-wise, ASCII case-insensitive substring search
//  for UTF-8 buffers. shlwapi's StrStrIA()/StrStrA()/StrChrA() walk the haystack
//  with DBCS character boundaries via the process ANSI code page, so on a DBCS
//  ACP (CP-936/932/949/950) a UTF-8 lead/continuation byte can be mistaken for a
//  DBCS lead byte and hide a following ASCII byte, corrupting the match (same
//  root cause as issue #5963). UTF-8 is self-synchronizing: an ASCII byte (<0x80)
//  never appears inside a multibyte sequence, so a byte-wise search with an ASCII
//  needle is correct on any locale. Case folding is applied to ASCII letters only.
//
char* StrStrIA_UTF8(const char* pszSource, const char* pszSub)
{
    if (!pszSource || !pszSub) {
        return nullptr;
    }
    if (!*pszSub) {
        return const_cast<char*>(pszSource);
    }
    for (const char* s = pszSource; *s; ++s) {
        const char* a = s;
        const char* b = pszSub;
        while (*a && *b) {
            auto ca = static_cast<unsigned char>(*a);
            auto cb = static_cast<unsigned char>(*b);
            if ((ca >= 'A') && (ca <= 'Z')) { ca += 32; }
            if ((cb >= 'A') && (cb <= 'Z')) { cb += 32; }
            if (ca != cb) { break; }
            ++a; ++b;
        }
        if (!*b) {
            return const_cast<char*>(s);
        }
    }
    return nullptr;
}


//=============================================================================
//
//  ExtractFirstArgument()
//
bool ExtractFirstArgument(LPCWSTR lpArgs, LPWSTR lpArg1, LPWSTR lpArg2, int len)
{
    if (lpArgs != lpArg1) {
        StringCchCopy(lpArg1, len, lpArgs);
    }

    if (StrIsEmpty(lpArg1)) {
        return false;
    }
    if (lpArg2) {
        *lpArg2 = L'\0';
    }

    TrimSpcW(lpArg1);

    bool bQuoted = false;
    if (*lpArg1 == L'\"') {
        *lpArg1 = L' ';
        TrimSpcW(lpArg1);
        bQuoted = true;
    }

    LPWSTR psz = nullptr;
    if (bQuoted) {
        psz = StrChr(lpArg1, L'\"');
        // skip esc'd quotes
        while (psz && psz > lpArg1 && psz[-1] == L'\\') {
            psz = StrChr(psz + 1, L'\"');
        }
    } else {
        psz = StrChr(lpArg1, L' ');
    }
    if (psz) {
        *psz = L'\0';
        if (lpArg2) {
            StringCchCopy(lpArg2, len, psz + 1);
        }
    }
    TrimSpcW(lpArg1);
    UnSlashCharW(lpArg1, L'"');

    if (lpArg2) {
        TrimSpcW(lpArg2);
    }
    return true;
}


//=============================================================================
//
//  PrepareFilterStr()
//
void PrepareFilterStr(LPWSTR lpFilter)
{
    LPWSTR psz = StrEndW(lpFilter,0);
    while (psz != lpFilter) {
        if (*(psz = CharPrev(lpFilter, psz)) == L'|') {
            *psz = L'\0';
        }
    }
}


//=============================================================================
//
//  StrTab2Space() - in place conversion
//
void StrTab2Space(LPWSTR lpsz)
{
    WCHAR *c = StrChr(lpsz, L'\t');
    while (c) {
        *c = L' ';
        c = StrChr(lpsz, L'\t');  // next
    }
}


//=============================================================================
//
//  _IsAllDigitsW() - non-empty wide string consisting solely of ASCII digits
//
static inline bool _IsAllDigitsW(LPCWSTR s)
{
    if (!s || *s == L'\0') {
        return false;
    }
    for (; *s; ++s) {
        if (*s < L'0' || *s > L'9') {
            return false;
        }
    }
    return true;
}

// The number of the leading digits; -1 for none or more than 9 (an int overflow).
static inline int _ParseLineNumberW(LPCWSTR digits)
{
    int value = 0;
    int count = 0;
    for (; (*digits >= L'0') && (*digits <= L'9'); ++digits) {
        if (++count > 9) {
            return -1;
        }
        value = (value * 10) + (*digits - L'0');
    }
    return (count > 0) ? value : -1;
}


//=============================================================================
//
//  _StripCommonQuoting() - in-place strip of whitespace + quote-like chars
//                          that wrap a path/URL token in source/log/doc text.
//
static inline void _StripCommonQuoting(std::wstring& text)
{
    auto const isTrimmed = [](wchar_t ch, wchar_t quote) {
        return ch == quote || (ch <= UCHAR_MAX && isspace(ch));
    };
    for (LPCWSTR trim = L" \t\"'`<>"; *trim; ++trim) {
        while (!text.empty() && isTrimmed(text.back(), *trim)) {
            text.pop_back();
        }
        size_t start = 0;
        while (start < text.size() && isTrimmed(text[start], *trim)) {
            ++start;
        }
        text.erase(0, start);
    }
}


//=============================================================================
//
//  SplitFilePathLineNum()
//
//  Strips a trailing ":N" digit-only line-number suffix from lpszPath in
//  place and writes N into *lineNum (if non-NULL). Returns true on a strip.
//  No expression evaluation — `foo:42` works; `foo:42+1` does NOT.
//
bool SplitFilePathLineNum(LPWSTR lpszPath, int* lineNum)
{
    LPWSTR const lpszSplit = StrRChr(lpszPath, nullptr, L':');
    if (!lpszSplit || !_IsAllDigitsW(lpszSplit + 1)) {
        return false;
    }
    int const ln = _ParseLineNumberW(lpszSplit + 1);
    if (ln < 0) {
        return false;
    }
    lpszSplit[0] = L'\0'; // split in place
    if (lineNum) {
        *lineNum = ln;
    }
    return true;
}


//=============================================================================
//
//  SplitFilePathLineColNum()
//
//  Strips an optional trailing line/column suffix from lpszPath in place.
//  Patterns recognised (first match wins):
//      foo.c(42)        -> line 42
//      foo.c,42         -> line 42
//      foo.c:42:7       -> line 42, column 7
//      foo.c:42         -> falls through to SplitFilePathLineNum (single colon)
//
//  Drive-letter colons ("C:\...") are never treated as line separators.
//  Returns true if a suffix was stripped.
//
bool SplitFilePathLineColNum(LPWSTR lpszPath, int* lineNum, int* colNum)
{
    if (lineNum) {
        *lineNum = -1;
    }
    if (colNum) {
        *colNum = -1;
    }
    if (StrIsEmpty(lpszPath)) {
        return false;
    }

    size_t len = wcslen(lpszPath);
    while (len > 0 && (lpszPath[len - 1] == L' ' || lpszPath[len - 1] == L'\t')) {
        lpszPath[--len] = L'\0';
    }
    if (len == 0) {
        return false;
    }

    // Try trailing "(N)"
    if (lpszPath[len - 1] == L')') {
        size_t j = len - 1; // points at ')'
        while (j > 0 && lpszPath[j - 1] >= L'0' && lpszPath[j - 1] <= L'9') {
            --j;
        }
        if (j < (len - 1) && j > 0 && lpszPath[j - 1] == L'(') {
            int const ln = _ParseLineNumberW(&lpszPath[j]);
            if (ln > 0) {
                lpszPath[j - 1] = L'\0';
                if (lineNum) {
                    *lineNum = ln;
                }
                return true;
            }
        }
    }

    // Try trailing ",N"
    {
        size_t i = len;
        while (i > 0 && lpszPath[i - 1] >= L'0' && lpszPath[i - 1] <= L'9') {
            --i;
        }
        if (i < len && i > 0 && lpszPath[i - 1] == L',') {
            int const ln = _ParseLineNumberW(&lpszPath[i]);
            if (ln > 0) {
                lpszPath[i - 1] = L'\0';
                if (lineNum) {
                    *lineNum = ln;
                }
                return true;
            }
        }
    }

    // Try trailing ":N:M" (line + column). Reject drive-letter colon at pos 1.
    LPWSTR lastColon = StrRChr(lpszPath, nullptr, L':');
    if (lastColon && lastColon != (lpszPath + 1) && _IsAllDigitsW(lastColon + 1)) {
        int const second = _ParseLineNumberW(lastColon + 1);
        wchar_t const saved = *lastColon;
        *lastColon = L'\0';
        LPWSTR prevColon = StrRChr(lpszPath, nullptr, L':');
        if (prevColon && prevColon != (lpszPath + 1) && _IsAllDigitsW(prevColon + 1)) {
            int const first = _ParseLineNumberW(prevColon + 1);
            if (first > 0 && second > 0) {
                *prevColon = L'\0';
                if (lineNum) {
                    *lineNum = first;
                }
                if (colNum) {
                    *colNum = second;
                }
                return true;
            }
        }
        *lastColon = saved;
    }

    // Single-colon fallback: digit-only :N parse.
    return SplitFilePathLineNum(lpszPath, lineNum);
}


//=============================================================================
//
//  _IsTokenBoundary() - true for chars that delimit a path/URL token
//                       when no selection is present.
//
static inline bool _IsTokenBoundary(char c)
{
    switch (c) {
    case ' ': case '\t': case '\r': case '\n':
    case '\'': case '`': case '"':
    case '<': case '>': case '|': case '*':
    case ',': case ';':
        return true;
    default:
        return false;
    }
}


//=============================================================================
//
//  _TryMarkdownLinkSpan() - if caret sits inside `(...)` preceded by `]` on
//                            the same line, return the inner (url) span.
//                            Handles nested parens via depth counting.
//
static bool _TryMarkdownLinkSpan(DocPos pos, DocPos lineStart, DocPos lineEnd,
                                  DocPos* outStart, DocPos* outEnd)
{
    DocPos openP = -1;
    int depth = 0;
    for (DocPos p = pos; p > lineStart; --p) {
        char const c = SciCall_GetCharAt(p - 1);
        if (c == ')') {
            ++depth;
        }
        else if (c == '(') {
            if (depth == 0) {
                if (p - 1 > lineStart && SciCall_GetCharAt(p - 2) == ']') {
                    openP = p - 1;
                }
                break;
            }
            --depth;
        }
    }
    if (openP < 0) {
        return false;
    }
    int d2 = 0;
    for (DocPos p = pos; p < lineEnd; ++p) {
        char const c = SciCall_GetCharAt(p);
        if (c == '(') {
            ++d2;
        }
        else if (c == ')') {
            if (d2 == 0) {
                *outStart = openP + 1;
                *outEnd = p;
                return true;
            }
            --d2;
        }
    }
    return false;
}


//=============================================================================
//
//  ExtractSelectionOrTokenAtCaret()
//
//  Writes the current selection, or - if the selection is empty - the span
//  around the caret bounded by [\s'`"<>|*,;]. Newline-truncates selections.
//  Strips surrounding whitespace and quote-like characters.
//  Special-cases Markdown link targets: caret inside `[label](url)` parens
//  grabs `url` rather than expanding outward.
//  Returns false after reporting an extraction failure.
//
bool ExtractSelectionOrTokenAtCaret(std::wstring& token)
{
    token.clear();

    DocPos byteStart = 0;
    DocPos byteEnd = 0;

    if (!SciCall_IsSelectionEmpty()) {
        byteStart = SciCall_GetSelectionStart();
        byteEnd = SciCall_GetSelectionEnd();
        // truncate selection at first \r, \n, \t
        for (DocPos p = byteStart; p < byteEnd; ++p) {
            char const c = SciCall_GetCharAt(p);
            if (c == '\r' || c == '\n' || c == '\t') {
                byteEnd = p;
                break;
            }
        }
    }
    else {
        DocPos const pos = SciCall_GetCurrentPos();
        DocLn  const ln = SciCall_LineFromPosition(pos);
        DocPos const lineStart = SciCall_PositionFromLine(ln);
        DocPos const lineEnd = SciCall_GetLineEndPosition(ln);

        if (!_TryMarkdownLinkSpan(pos, lineStart, lineEnd, &byteStart, &byteEnd)) {
            byteStart = pos;
            while (byteStart > lineStart && !_IsTokenBoundary(SciCall_GetCharAt(byteStart - 1))) {
                --byteStart;
            }
            byteEnd = pos;
            while (byteEnd < lineEnd && !_IsTokenBoundary(SciCall_GetCharAt(byteEnd))) {
                ++byteEnd;
            }
        }
    }

    if (byteEnd > byteStart) {
        DocPos const length = byteEnd - byteStart;
        if (length > INT_MAX) {
            InfoBoxLastError(L"ExtractSelectionOrTokenAtCaret", ERROR_INSUFFICIENT_BUFFER);
            return false;
        }
        const char* const pszRange = SciCall_GetRangePointer(byteStart, length);
        if (!pszRange) {
            InfoBoxLastError(L"ExtractSelectionOrTokenAtCaret", ERROR_INVALID_DATA);
            return false;
        }
        DWORD const error = ReadConvertedText(token, static_cast<size_t>(length), [pszRange, length](LPWSTR buffer, int capacity) {
            return MultiByteToWideChar(Encoding_SciCP, 0, pszRange, static_cast<int>(length), buffer, capacity);
        });
        if (error != ERROR_SUCCESS) {
            InfoBoxLastError(L"ExtractSelectionOrTokenAtCaret", error);
            return false;
        }
        token.resize(wcslen(token.c_str()));
        _StripCommonQuoting(token);
    }
    return true;
}


//=============================================================================
//
//  Path_CanonicalizeWithDocAnchorText()
//
//  In-place canonicalisation using the document-anchor priority:
//     1) directory of Paths.CurrentFile (when non-empty)
//     2) Paths.WorkingDirectory (fallback)
//     never Paths.ModuleDirectory.
//
//  Safe to call for both relative and absolute paths — Path_CanonicalizeText
//  only joins the anchor when the path IS relative.
//
bool Path_CanonicalizeWithDocAnchorText(std::wstring& path)
{
    std::wstring anchor;
    if (!Paths.CurrentFile.empty()) {
        std::wstring_view const directory = Path_DirectoryViewText(Paths.CurrentFile.c_str());
        if (!directory.empty()) {
            anchor.assign(directory);
        }
    }
    LPCWSTR const base = anchor.empty() ? Paths.WorkingDirectory.c_str() : anchor.c_str();
    if (Path_CanonicalizeText(path, base) == ERROR_SUCCESS) {
        return true;
    }
    InfoBoxLastError(L"Path_CanonicalizeWithDocAnchor", ERROR_INVALID_DATA);
    return false;
}


//=============================================================================
//
//  ResolveSelectionToPath()
//
//  Best-effort resolution of a selection token to an absolute filesystem path.
//
//  Steps:
//    - Strip a leading file:// / file:/// prefix via PathCreateFromUrlW.
//    - Expand %VAR% environment references.
//    - If relative: canonicalise against (1) the directory of Paths.CurrentFile
//      when non-empty, otherwise (2) Paths.WorkingDirectory.
//      NEVER against Paths.ModuleDirectory.
//
//  Returns File or Directory for an existing path, otherwise None. output holds
//  the best-effort resolution, empty for an empty token.
//
SelectionPathKind ResolveSelectionToPath(LPCWSTR token, std::wstring& output)
{
    output.clear();
    if (StrIsEmpty(token)) {
        return SelectionPathKind::None;
    }

    // Defensive: callers may pass un-trimmed input. '<' '>' are shell-quote /
    // mail-style URL wrappers, never legitimate at a path-token boundary —
    // safe to strip even though they are valid filename chars mid-name.
    std::wstring text(token);
    _StripCommonQuoting(text);
    if (text.empty()) {
        return SelectionPathKind::None;
    }

    // file:// / file:/// -> Windows path. Try Shell's PathCreateFromUrlW first;
    // on failure (malformed URL), retain the manual prefix-strip fallback.
    if (StrStartsWithOrdinalI(text.c_str(), L"file://")) {
        WCHAR szPath[INTERNET_MAX_URL_LENGTH + 1] = { L'\0' };
        DWORD cch = COUNTOF(szPath);
        if (SUCCEEDED(PathCreateFromUrlW(text.c_str(), szPath, &cch, 0))) {
            text.assign(szPath);
        }
        else {
            size_t const skip = StrStartsWithOrdinalI(text.c_str(), L"file:///") ? 8 : 7;
            text.erase(0, skip);
        }
    }

    output.swap(text);

    // Canonicalization expands environment variables and strips quotes.
    if (!Path_CanonicalizeWithDocAnchorText(output)) {
        return SelectionPathKind::None;
    }

    WIN32_FILE_ATTRIBUTE_DATA data;
    DWORD const queried = Path_QueryAttributesPath(output.c_str(), &data);
    if (queried != ERROR_SUCCESS) {
        // The token can be any text at the caret, such as "//"; text that cannot name a path is not a failed query.
        if (queried != ERROR_INVALID_NAME && queried != ERROR_BAD_PATHNAME && queried != ERROR_BAD_NETPATH) {
            InfoBoxLastError(L"ResolveSelectionToPath", queried);
        }
        return SelectionPathKind::None;
    }
    DWORD const attributes = data.dwFileAttributes;
    if (IsExistingFile(attributes)) {
        return SelectionPathKind::File;
    }
    if (IsExistingDirectory(attributes)) {
        return SelectionPathKind::Directory;
    }
    return SelectionPathKind::None;
}


//=============================================================================
//
//  ResolveSelectionForOpen()
//
//  Shared preamble for the EditOpen*FromSelection commands:
//     extract token at selection/caret -> strip line/col suffix -> resolve.
//  Returns true with the path of an existing file or directory, false when
//  no token or no resolvable path was found.
//  *lineNum / *colNum / *isDir are output-only; any may be NULL.
//
bool ResolveSelectionForOpen(std::wstring& path, int* lineNum, int* colNum, bool* isDir)
{
    if (lineNum) {
        *lineNum = -1;
    }
    if (colNum) {
        *colNum = -1;
    }
    std::wstring token;
    if (!ExtractSelectionOrTokenAtCaret(token) || token.empty()) {
        return false;
    }

    SplitFilePathLineColNum(token.data(), lineNum, colNum);

    SelectionPathKind const kind = ResolveSelectionToPath(token.c_str(), path);
    if (isDir) {
        *isDir = (kind == SelectionPathKind::Directory);
    }
    return kind != SelectionPathKind::None;
}


//=============================================================================
//
//  FormatNumberStr()
//
size_t FormatNumberStr(LPWSTR lpNumberStr, size_t cch, int fixedWidth)
{
    static WCHAR szSep[SMALL_BUFFER] = { L'\0' };
    static WCHAR szGrp[SMALL_BUFFER] = { L'\0' };
    static int iPlace[4] = {-1,-1,-1,-1};

    if (StrIsEmpty(lpNumberStr)) {
        return 0;
    }

    StrTrim(lpNumberStr, L" \t");

    if (szSep[0] == L'\0') {
        if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_STHOUSAND, szSep, COUNTOF(szSep))) {
            szSep[0] = L'\'';
        }
    }

    if (szGrp[0] == L'\0') {
        if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SGROUPING, szGrp, COUNTOF(szGrp))) {
            szGrp[0] = L'0';
        }
        if (szGrp[0] == L'\0') {
            szGrp[0] = L'0';
        }
        swscanf_s(szGrp, L"%i;%i;%i;%i", &iPlace[0], &iPlace[1], &iPlace[2], &iPlace[3]);
    }
    if (iPlace[0] <= 0) {
        return StringCchLenW(lpNumberStr,0);
    }

    if (static_cast<int>(StringCchLenW(lpNumberStr,0)) > iPlace[0]) {

        WCHAR* ch = StrEndW(lpNumberStr,0);

        int  iCnt = 0;
        int  i = 0;
        while ((ch = CharPrev(lpNumberStr, ch)) != lpNumberStr) {
            if (((++iCnt) % iPlace[i]) == 0) {
                MoveMemory(ch + 1, ch, sizeof(WCHAR)*(StringCchLenW(ch,0) + 1));
                *ch = szSep[0];
                i = (i < 3) ? (i + 1) : 3;
                if (iPlace[i] == 0) {
                    --i;
                } else if (iPlace[i] < 0) {
                    break;
                }
                iCnt = 0;
            }
        }
    }

    if (fixedWidth > 0) {
        static WCHAR szCrop[256] = { L'\0' };
        StringCchPrintf(szCrop, COUNTOF(szCrop), L"%*s", fixedWidth, lpNumberStr);
        StringCchCopy(lpNumberStr, cch, szCrop);
    }

    return StringCchLenW(lpNumberStr,0);
}


//=============================================================================
//
//  SetDlgItemIntEx()
//
bool SetDlgItemIntEx(HWND hwnd,int nIdItem,UINT uValue)
{
    WCHAR szBuf[64] = { L'\0' };
    StringCchPrintf(szBuf,COUNTOF(szBuf),L"%u",uValue);
    FormatNumberStr(szBuf, COUNTOF(szBuf), 0);
    return(SetDlgItemText(hwnd,nIdItem,szBuf));
}


//=============================================================================
//
//  CodePageFromCharSet()
//
UINT CodePageFromCharSet(const UINT uCharSet)
{
    if (ANSI_CHARSET == uCharSet) {
        CPINFOEX cpinfo = {};
        if (GetCPInfoEx(CP_THREAD_ACP, 0, &cpinfo)) {
            return cpinfo.CodePage;
        }
    } else {
        CHARSETINFO ci = {};
        if (TranslateCharsetInfo(reinterpret_cast<DWORD*>(static_cast<UINT_PTR>(uCharSet)), &ci, TCI_SRCCHARSET)) {
            return(ci.ciACP);
        }
    }
    return GetACP(); // fallback: systems locale ANSI CP
}

/** ******************************************************************************
 *
 *  UnSlash functions
 *  Mostly taken from SciTE, (c) Neil Hodgson, http://www.scintilla.org
 *
 * Convert C style \a, \b, \f, \n, \r, \t, \v, \xhh, \uhhhh and \\  into their indicated characters.
 */
size_t UnSlashA(LPSTR pchInOut, UINT cpEdit)
{
    LPSTR s = pchInOut;
    LPSTR o = pchInOut;
    LPCSTR const sStart = pchInOut;

    while (*s) {
        if (*s == '\\') {
            ++s;
            if (*s == 'a') {
                *o = '\a';
            } else if (*s == 'b') {
                *o = '\b';
            } else if (*s == 'e') {
                *o = '\x1B';
            } else if (*s == 'f') {
                *o = '\f';
            } else if (*s == 'n') {
                *o = '\n';
            } else if (*s == 'r') {
                *o = '\r';
            } else if (*s == 't') {
                *o = '\t';
            } else if (*s == 'v') {
                *o = '\v';
            } else if (*s == '"') {
                *o = '"';
            } else if (*s == '\\') {
                *o = '\\';
            } else if (*s == 'x' || *s == 'u') {
                bool const bShort = (*s == 'x');
                char ch[8];
                char const* pch = ch;
                WCHAR val[2] = L"";
                int hex = 0;
                val[0] = 0;
                hex = GetHexDigitA(*(s + 1));
                if (hex >= 0) {
                    ++s;
                    val[0] = static_cast<WCHAR>(hex);
                    hex = GetHexDigitA(*(s + 1));
                    if (hex >= 0) {
                        ++s;
                        val[0] *= 16;
                        val[0] += static_cast<WCHAR>(hex);
                        if (!bShort) {
                            hex = GetHexDigitA(*(s + 1));
                            if (hex >= 0) {
                                ++s;
                                val[0] *= 16;
                                val[0] += static_cast<WCHAR>(hex);
                                hex = GetHexDigitA(*(s + 1));
                                if (hex >= 0) {
                                    ++s;
                                    val[0] *= 16;
                                    val[0] += static_cast<WCHAR>(hex);
                                }
                            }
                        }
                    }
                    if (val[0]) {
                        val[1] = 0;
                        WideCharToMultiByte(cpEdit, 0, val, -1, ch, static_cast<int>(COUNTOF(ch)), nullptr, nullptr);
                        *o = *pch++;
                        while (*pch) {
                            *++o = *pch++;
                        }
                    } else {
                        --o;
                    }
                } else {
                    --o;
                }
            } else {
                //~*o = '\\';  *++o = *s;   // revert
                *o = *s;   // swallow single '\'
            }
        } else {
            *o = *s;
        }

        ++o;
        if (*s) {
            ++s;
        }
    }
    *o = '\0';
    return static_cast<size_t>(static_cast<ptrdiff_t>(o - sStart));
}


size_t UnSlashW(LPWSTR pchInOut, UINT cpEdit)
{
    LPWSTR s = pchInOut;
    LPWSTR o = pchInOut;
    LPCWSTR const sStart = pchInOut;

    while (*s) {
        if (*s == L'\\') {
            ++s;
            if (*s == L'a') {
                *o = L'\a';
            } else if (*s == L'b') {
                *o = L'\b';
            } else if (*s == L'e') {
                *o = L'\x1B';
            } else if (*s == L'f') {
                *o = L'\f';
            } else if (*s == L'n') {
                *o = L'\n';
            } else if (*s == L'r') {
                *o = L'\r';
            } else if (*s == L't') {
                *o = L'\t';
            } else if (*s == L'v') {
                *o = L'\v';
            } else if (*s == L'"') {
                *o = L'"';
            } else if (*s == L'\\') {
                *o = L'\\';
            } else if (*s == L'x' || *s == L'u') {
                bool const bShort = (*s == L'x');
                char ch[8];
                char const* pch = ch;
                WCHAR val[2] = { L'\0' };
                int hex = 0;
                val[0] = L'\0';
                hex = GetHexDigitW(*(s + 1));
                if (hex >= 0) {
                    ++s;
                    val[0] = static_cast<WCHAR>(hex);
                    hex = GetHexDigitW(*(s + 1));
                    if (hex >= 0) {
                        ++s;
                        val[0] *= 16;
                        val[0] += static_cast<WCHAR>(hex);
                        if (!bShort) {
                            hex = GetHexDigitW(*(s + 1));
                            if (hex >= 0) {
                                ++s;
                                val[0] *= 16;
                                val[0] += static_cast<WCHAR>(hex);
                                hex = GetHexDigitW(*(s + 1));
                                if (hex >= 0) {
                                    ++s;
                                    val[0] *= 16;
                                    val[0] += static_cast<WCHAR>(hex);
                                }
                            }
                        }
                    }
                    if (val[0]) {
                        val[1] = L'\0';
                        WideCharToMultiByte(cpEdit, 0, val, -1, ch, static_cast<int>(COUNTOF(ch)), nullptr, nullptr);
                        *o = *pch++;
                        while (*pch) {
                            *++o = static_cast<WCHAR>(*pch++);
                        }
                    } else {
                        --o;
                    }
                } else {
                    --o;
                }
            } else {
                //~*o = L'\\';  *++o = *s;   // revert
                *o = *s;   // swallow single L'\'
            }
        } else {
            *o = *s;
        }

        ++o;
        if (*s) {
            ++s;
        }
    }
    *o = L'\0';
    return static_cast<size_t>(static_cast<ptrdiff_t>(o - sStart));
}


//=============================================================================

size_t SlashCtrlW(LPWSTR pchOutput, size_t cchOutLen, LPCWSTR pchInput)
{
    if (!pchOutput || cchOutLen < 2 || !pchInput) {
        return 0;
    }

    size_t i = 0;
    size_t k = 0;
    size_t const maxcnt = cchOutLen - 1; // the terminator's place
    // every escaped character is a control character: room for its pair is checked before it is written
    while ((pchInput[k] != L'\0') && (i + ((pchInput[k] < L' ') ? 2 : 1) <= maxcnt)) {
        switch (pchInput[k]) {
        //~case L'\\':
        //~    pchOutput[i++] = L'\\';
        //~    pchOutput[i++] = L'\\';
        //~    break;
        case L'\n':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'n';
            break;
        case L'\r':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'r';
            break;
        case L'\t':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L't';
            break;
        case L'\f':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'f';
            break;
        case L'\v':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'v';
            break;
        case L'\a':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'a';
            break;
        case L'\b':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'b';
            break;
        case L'\x1B':
            pchOutput[i++] = L'\\';
            pchOutput[i++] = L'e';
            break;
        default:
            pchOutput[i++] = pchInput[k];
            break;
        }
        ++k;
    }
    pchOutput[i] = L'\0'; // a character that does not fit whole is cut
    return i;
}


size_t UnSlashCtrlW(LPWSTR pchInOut)
{
    LPWSTR s = pchInOut;
    LPWSTR o = pchInOut;
    LPCWSTR const sStart = pchInOut;

    while (*s) {
        if (*s == L'\\') {
            ++s;
            //~if (*s == L'\\') {
            //~    *o = L'\\';
            //~} else 
            if (*s == L'n') {
                *o = L'\n';
            } else if (*s == L'r') {
                *o = L'\r';
            } else if (*s == L't') {
                *o = L'\t';
            } else if (*s == L'f') {
                *o = L'\f';
            } else if (*s == L'v') {
                *o = L'\v';
            } else if (*s == L'a') {
                *o = L'\a';
            } else if (*s == L'b') {
                *o = L'\b';
            } else if (*s == L'e') {
                *o = L'\x1B';
            } else {
                *o = *s;    // swallow single L'\'
            }
        } else {
            *o = *s;
        }
        ++o;
        if (*s) {
            ++s;
        }
    }
    *o = L'\0';
    return static_cast<size_t>(static_cast<ptrdiff_t>(o - sStart));
}
//=============================================================================


size_t UnSlashCharW(LPWSTR pchInOut, WCHAR wch)
{
    LPCWSTR const sStart = pchInOut;

    LPWSTR s = pchInOut;
    LPWSTR o = pchInOut;
    while (*s) {
        if (*s == L'\\') {
            ++s;
            if (*s == wch) {
                *o++ = wch;
            } else {
                *o++ = L'\\'; // restore
                *o++ = *s;
            }
        } else {
            *o++ = *s;
        }
        if (*s) {
            ++s;
        }
    }
    *o = L'\0';
    return static_cast<size_t>(static_cast<ptrdiff_t>(o - sStart));
}


//=============================================================================
//
//  Hex2Char() - zero('\0') terminated UTF-8 strings
//  by Zufuliu
//
int Hex2Char(char* ch, int cnt)
{
    int cch = 0;
    auto* const wch = static_cast<WCHAR*>(AllocMem(cnt * sizeof(WCHAR), HEAP_ZERO_MEMORY));
    if (wch) {
        MultiByteToWideChar(Encoding_SciCP, 0, ch, -1, wch, cnt);
        // decoded in place: each escape is longer than the character it yields
        int ci  = 0;
        WCHAR const* p = wch;
        while (*p) {
            if (*p == L'\\') {
                p++;
                if ((*p == L'x' || *p == L'u') ||
                        (*p == L'X' || *p == L'U')) {
                    p++;
                    ci      = 0;
                    int ucc = 0;
                    while (*p && (ucc++ < MAX_ESCAPE_HEX_DIGIT)) {
                        if (*p >= L'0' && *p <= L'9') {
                            ci = ci * 16 + (*p++ - L'0');
                        } else if (*p >= L'a' && *p <= L'f') {
                            ci = ci * 16 + (*p++ - L'a') + 10;
                        } else if (*p >= L'A' && *p <= L'F') {
                            ci = ci * 16 + (*p++ - L'A') + 10;
                        } else {
                            break;
                        }
                    }
                } else {
                    ci = *p++;
                }
            } else {
                ci = *p++;
            }
            wch[cch++] = static_cast<WCHAR>(ci);
            if (ci == 0) {
                break;
            }
        }
        wch[cch] = L'\0';

        cch = WideCharToMultiByte(Encoding_SciCP, 0, wch, -1, ch, cnt, nullptr, nullptr) - 1; // '\0'

        FreeMem(wch);
    }
    return cch;
}


//=============================================================================
//
//  UrlEscapeEx()
//
HRESULT UrlEscapeEx(LPCWSTR lpURL, LPWSTR lpEscaped, DWORD* pcchEscaped, bool bEscReserved)
{
    if (bEscReserved) {
        // full component encoding (like encodeURIComponent) — for EditURLEncode
        return UrlEscape(lpURL, lpEscaped, pcchEscaped, (URL_ESCAPE_SEGMENT_ONLY | URL_ESCAPE_URI_COMPONENT));
    }
    // preserve URL structure, encode unsafe chars + non-ASCII as UTF-8, leave query/fragment as-is
    return UrlEscape(lpURL, lpEscaped, pcchEscaped, (URL_BROWSER_MODE | URL_ESCAPE_AS_UTF8));
}


//=============================================================================
//
//  UrlUnescapeEx()
//
HRESULT UrlUnescapeEx(LPWSTR lpURL, LPWSTR lpUnescaped, DWORD* pcchUnescaped)
{
    return UrlUnescape(lpURL, lpUnescaped, pcchUnescaped, URL_UNESCAPE_AS_UTF8);
}


//=============================================================================
//
//  ReadStrgsFromCSV()
//
//
int ReadStrgsFromCSV(LPCWSTR wchCSVStrg, prefix_t sMatrix[], int iCount, int iLen, LPCWSTR sDefault)
{
    static WCHAR wchTmpBuff[MIDSZ_BUFFER];

    StringCchCopyW(wchTmpBuff, COUNTOF(wchTmpBuff), wchCSVStrg);
    TrimSpcW(wchTmpBuff);
    // fill default
    for (int i = 0; i < iCount; ++i) {
        if (sDefault && *sDefault) {
            StringCchCopyW(sMatrix[i], static_cast<size_t>(iLen), sDefault);
        } else {
            sMatrix[i][0] = L'\0';
        }
    }
    // insert values
    int n = 0;
    WCHAR* p = wchTmpBuff;
    while (p && *p) {
        WCHAR* q = StrStrW(p, L",");
        if (q > p) {
            *q = L'\0';
        }
        if (n < iCount) {
            if (*p != L',') {
                StringCchCopyW(sMatrix[n], static_cast<size_t>(iLen), p);
            } else {
                sMatrix[n][0] = L'\0';
            }
        }
        p = (q > p) ? (q + 1) : (p + 1);
        ++n;
    }
    return n;
}


//=============================================================================
//
//  ReadVectorFromString()
//
//
size_t ReadVectorFromString(LPCWSTR wchStrg, int iVector[], size_t iCount, int iMin, int iMax, int iDefault, bool ordered)
{
    // the size of the column lists (MultiEdgeLines); one more for the double zero after the longest copy
    static WCHAR wchTmpBuff[MIDSZ_BUFFER + 1];

    StringCchCopyW(wchTmpBuff, MIDSZ_BUFFER, wchStrg);
    TrimSpcW(wchTmpBuff);

    // replace ',' and ';' by space
    WCHAR* s = wchTmpBuff;
    while (s) {
        s = StrChr(wchTmpBuff, L',');  // next
        if (s && *s) {
            *s++ = L' ';
        }
    }
    s = wchTmpBuff;
    while (s) {
        s = StrChr(wchTmpBuff, L';');  // next
        if (s && *s) {
            *s++ = L' ';
        }
    }
    // ensure single spaces only
    const WCHAR *p = StrStr(wchTmpBuff, L"  ");
    while (p) {
        MoveMemory(const_cast<WCHAR*>(p), const_cast<WCHAR*>(p) + 1, (StringCchLenW(p,0) + 1) * sizeof(WCHAR));
        p = StrStr(wchTmpBuff, L"  ");  // next
    }
    // separate values
    auto const len = static_cast<int>(StringCchLenW(wchTmpBuff, MIDSZ_BUFFER));
    for (int i = 0; i < len; ++i) {
        if (wchTmpBuff[i] == L' ') {
            wchTmpBuff[i] = L'\0';
        }
    }
    wchTmpBuff[len + 1] = L'\0'; // double zero at the end

    // fill default
    for (size_t i = 0; i < iCount; ++i) {
        iVector[i] = iDefault;
    }
    // insert values
    size_t n = 0;
    p = wchTmpBuff;
    while (*p) {
        int iValue = 0;
        if (n < iCount) {
            //if (swscanf_s(p, L"%i", &iValue) == 1) {
            if (StrToIntEx(p, STIF_DEFAULT, &iValue)) {
                iVector[n++] = ClampAnyBounds<int>(iValue, iMin, iMax);
            }
        }
        p = StrEndW(p,0) + 1;
    }

    if (ordered) {
        std::sort(iVector, iVector + n);
    }

    return n;
}

size_t NormalizeColumnVector(LPSTR chStrg_in, LPWSTR wchStrg_out, size_t iCount)
{
    if (chStrg_in) {
        MultiByteToWideChar(CP_UTF8, 0, chStrg_in, -1, wchStrg_out, static_cast<int>(iCount));
    }
    StrTrim(wchStrg_out, L"\"'");

    auto* const intVector = static_cast<int*>(AllocMem(iCount * sizeof(int), HEAP_ZERO_MEMORY));
    if (intVector) {
        size_t const cnt = ReadVectorFromString(wchStrg_out, intVector, iCount, 0, LONG_LINES_MARKER_LIMIT, 0, true);
        WCHAR col[32];
        wchStrg_out[0] = L'\0';
        for (size_t i = 0; i < cnt; ++i) {
            StringCchPrintf(col, COUNTOF(col), ((i == 0) ? L"%i" : L" %i"), intVector[i]);
            StringCchCat(wchStrg_out, iCount, col);
        }
        FreeMem(intVector);
        return cnt;
    }
    return 0;
}

//=============================================================================
//
//  StrToFloat()
//  Locale indpendant simple character to float conversion
//
bool StrToFloatEx(WCHAR* wnumber, float* fresult)
{
    if (!wnumber || !fresult) {
        return false;
    }

    int i = 0;
    for (; IsBlankCharW(wnumber[i]); ++i); // skip spaces

    // determine sign
    int const sign = (wnumber[i] == L'-') ? -1 : 1;
    if (wnumber[i] == L'-' || wnumber[i] == L'+') {
        ++i;
    }

    // must be digit now
    if (!IsDigitW(wnumber[i])) {
        return false;
    }

    // digits before decimal
    float val = 0.0f;
    while (IsDigitW(wnumber[i])) {
        val = (val * 10) + (wnumber[i] - L'0');
        ++i;
    }

    // skip decimal point (or comma) if present
    if ((wnumber[i] == L'.') || (wnumber[i] == L',')) {
        ++i;
    }

    //digits after decimal
    int place = 1;
    while (IsDigitW(wnumber[i])) {
        val = val * 10 + (wnumber[i] - L'0');
        place *= 10;
        ++i;
    }

    // the extended part for scientific notations
    float exponent = 1.0f;
    if (wnumber[i] == L'e' || wnumber[i] == L'E') {
        ++i;
        float fexp = 0.0f;
        if (StrToFloatEx(&(wnumber[i]), &fexp)) {
            exponent = powf(10, fexp);
        }
    }

    *fresult = ((sign*val*exponent) / (place));
    return true;
}


//=============================================================================
//
//  FloatToStr()
//
//
void FloatToStr(float fValue, LPWSTR lpszStrg, int cchSize)
{
    if (!lpszStrg) {
        return;
    };
    fValue = Round10th(fValue);
    if (HasNonZeroFraction(fValue)) {
        StringCchPrintf(lpszStrg, cchSize, L"%.3G", fValue);
    } else {
        StringCchPrintf(lpszStrg, cchSize, L"%i", f2int(fValue));
    }
}


//=============================================================================
//
//  CloseNonModalDialogs()
//
void CloseNonModalDialogs()
{
    if (IsWindow(Globals.hwndDlgFindReplace)) {
        SendMessage(Globals.hwndDlgFindReplace, WM_CLOSE, 0, 0);
    }
    if (IsWindow(Globals.hwndDlgCustomizeSchemes)) {
        SendMessage(Globals.hwndDlgCustomizeSchemes, WM_CLOSE, 0, 0);
    }
}

//=============================================================================
//
//  CloseApplication()
//
void CloseApplication()
{
    CloseNonModalDialogs();
    PostMessage(Globals.hwndMain, WM_CLOSE, 0, 0);
}


//=============================================================================
//
//  FatalExceptionMessage(), FatalTerminateHandler()
//
LPCWSTR FatalExceptionMessage(std::exception_ptr const& exception) noexcept
{
    try {
        if (exception) {
            std::rethrow_exception(exception);
        }
    }
    catch (const std::bad_alloc&) {
        return L"Notepad3 ran out of memory and must close.";
    }
    catch (...) {}
    return L"Notepad3 encountered an internal error and must close.";
}

static HWND s_fatalRecoveryWindow = nullptr;
static UINT s_fatalRecoveryMessage = 0;

void FatalRecovery_SetWindow(HWND hwnd, UINT message) noexcept
{
    s_fatalRecoveryWindow = hwnd;
    s_fatalRecoveryMessage = message;
}

// From another thread the window's thread answers; a missing or hung window fails the request.
static bool _FatalRecoveryRequest(WPARAM request, LPARAM data, DWORD_PTR* result) noexcept
{
    HWND const hwnd = s_fatalRecoveryWindow;
    return hwnd && SendMessageTimeoutW(hwnd, s_fatalRecoveryMessage, request, data,
                                       SMTO_BLOCK | SMTO_ABORTIFHUNG, 30000, result);
}

void FatalTerminateHandler() noexcept
{
    UINT const type = MB_ICONERROR | MB_TASKMODAL | MB_SETFOREGROUND;
    LPCWSTR const reason = FatalExceptionMessage(std::current_exception());
    WCHAR text[FATAL_RECOVERY_PATH_CCH + 256] = { L'\0' };
    DWORD_PTR unsaved = FALSE;
    if (!_FatalRecoveryRequest(FATAL_RECOVERY_QUERY, 0, &unsaved) || !unsaved) {
        StringCchPrintfW(text, COUNTOF(text), L"%s\n\nUnsaved changes are lost; enabled autosave backups keep their last copy.", reason);
        MessageBoxW(nullptr, text, L"Notepad3", MB_OK | type);
        RaiseFailFastException(nullptr, nullptr, 0);
        return;
    }
    StringCchPrintfW(text, COUNTOF(text), L"%s\n\nWrite a recovery copy of the unsaved changes?", reason);
    if (MessageBoxW(nullptr, text, L"Notepad3", MB_YESNO | type) == IDYES) {
        WCHAR path[FATAL_RECOVERY_PATH_CCH] = { L'\0' };
        DWORD_PTR error = ERROR_TIMEOUT;
        if (!_FatalRecoveryRequest(FATAL_RECOVERY_WRITE, reinterpret_cast<LPARAM>(path), &error)) {
            error = ERROR_TIMEOUT;
        }
        if (error == ERROR_SUCCESS) {
            StringCchPrintfW(text, COUNTOF(text), L"%s\n\nThe recovery copy is:\n%s", reason, path);
        } else {
            StringCchPrintfW(text, COUNTOF(text), L"%s\n\nWriting the recovery copy failed (error %lu); unsaved changes are lost.",
                             reason, static_cast<unsigned long>(error));
        }
        MessageBoxW(nullptr, text, L"Notepad3", MB_OK | type);
    }
    RaiseFailFastException(nullptr, nullptr, 0);
}


///////////////////////////////////////////////////////////////////////////////

///   End of Helpers.c   ///
