// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath                                                                    *
*                                                                             *
* Config.cpp                                                                  *
*   Methods to read and write configuration                                   *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#define NOMINMAX 1
#include <strsafe.h>
#include <shlobj.h>
#include <Shlwapi.h>
#include <pathcch.h>
#include <algorithm>

// ----------------------------------------------------------------------------

#include "Dlapi.h"
#include "Dialogs.h"
#include "minipath.h"
#include "resource.h"


// ----------------------------------------------------------------------------

#include "..\..\src\Config\SimpleIni.h"
#include "..\..\src\PathLib.h"
#include "Config.h"

// ============================================================================

static bool const s_bIsUTF8 = true;
static bool const s_bWriteSIG = true;     // BOM
static bool const s_bUseMultiKey = false;
static bool const s_bUseMultiLine = false;
static bool const s_bSetSpaces = false;

// ----------------------------------------------------------------------------

constexpr bool SI_Success(const SI_Error rc) noexcept
{
    return ((rc == SI_Error::SI_OK) || (rc == SI_Error::SI_UPDATED) || (rc == SI_Error::SI_INSERTED));
};

// ============================================================================

// ----------------------------------------------------------------------------
// No mechanism for  EXCLUSIVE WRITE / SHARD READ:
// cause we need completely synchronized exclusive access for READ _and_ WRITE
// of complete file to preserve integrity of any transaction
// ----------------------------------------------------------------------------

HANDLE AcquireWriteFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    if (StrIsEmpty(lpIniFilePath)) {
        return INVALID_HANDLE_VALUE;
    }

    bool bLocked = false;

    HANDLE hFile = CreateFile(lpIniFilePath,
                              GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (hFile != INVALID_HANDLE_VALUE) {
        bLocked = LockFileEx(hFile, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, 0, &rOvrLpd); // wait for exclusive lock
        if (!bLocked) {
            MsgBoxLastError(L"AcquireWriteFileLock(): NO EXCLUSIVE LOCK ACQUIRED!", 0);
        }
    } else {
        MsgBoxLastError(L"AcquireWriteFileLock(): INVALID FILE HANDLE!", 0);
    }
    return (bLocked ? hFile : INVALID_HANDLE_VALUE);
}

// ----------------------------------------------------------------------------

#define LOCKFILE_SHARED_LOCK (0x00000000)

HANDLE AcquireReadFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    if (StrIsEmpty(lpIniFilePath)) {
        return INVALID_HANDLE_VALUE;
    }

    bool bLocked = false;

    HANDLE hFile = CreateFile(lpIniFilePath,
                              GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (hFile != INVALID_HANDLE_VALUE) {
        bLocked = LockFileEx(hFile, LOCKFILE_SHARED_LOCK, 0, MAXDWORD, 0, &rOvrLpd);
        if (!bLocked) {
            wchar_t msg[MAX_PATH + 128] = { 0 };
            StringCchPrintf(msg, ARRAYSIZE(msg),
                            L"AcquireReadFileLock(%s): NO READER LOCK ACQUIRED!", lpIniFilePath);
            MsgBoxLastError(msg, 0);
        }
    } else {
        wchar_t msg[MAX_PATH + 128] = { 0 };
        StringCchPrintf(msg, ARRAYSIZE(msg),
                        L"AcquireReadFileLock(%s): INVALID FILE HANDLE!", lpIniFilePath);
        MsgBoxLastError(msg, 0);
    }
    return (bLocked ? hFile : INVALID_HANDLE_VALUE);
}

// ----------------------------------------------------------------------------

bool ReleaseFileLock(HANDLE hFile, OVERLAPPED& rOvrLpd)
{
    bool bUnLocked = true;
    if (hFile != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(hFile);
        bUnLocked = !UnlockFileEx(hFile, 0, MAXDWORD, 0, &rOvrLpd);
        CloseHandle(hFile);
    }
    return bUnLocked;
}

// ============================================================================

static bool s_bIniFileCacheLoaded = false;
static CSimpleIni s_INI(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

bool ResetIniFileCache()
{
    s_INI.Reset();
    s_bIniFileCacheLoaded = false;
    return true;
}


bool LoadIniFileCache(LPCWSTR lpIniFilePath)
{
    if (StrIsEmpty(lpIniFilePath) || !PathIsExistingFile(lpIniFilePath)) {
        return false;
    }

    ResetIniFileCache();

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hIniFile = AcquireReadFileLock(lpIniFilePath, ovrLpd);

    if (hIniFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    s_bIniFileCacheLoaded = SI_Success(s_INI.LoadFile(hIniFile));

    ReleaseFileLock(hIniFile, ovrLpd);

    return s_bIniFileCacheLoaded;
}


bool IsIniFileCached()
{
    return s_bIniFileCacheLoaded;
}


bool SaveIniFileCache(LPCWSTR lpIniFilePath)
{
    if (!s_bIniFileCacheLoaded) {
        return false;
    }

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hIniFile = AcquireWriteFileLock(lpIniFilePath, ovrLpd);

    if (hIniFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    bool const res = SI_Success(s_INI.SaveFile(hIniFile, s_bWriteSIG));

    ReleaseFileLock(hIniFile, ovrLpd);

    return res;
}


//=============================================================================
//
//  Manipulation of (cached) ini file
//
//=============================================================================


size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                      LPWSTR lpReturnedString, size_t cchReturnedString)
{
    bool bHasMultiple = false;
    StringCchCopyW(lpReturnedString, cchReturnedString,
                   s_INI.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple));
    //assert(!bHasMultiple);
    return wcslen(lpReturnedString);
}

// Copies first, so source may point into value.
static size_t _AssignIniValue(std::wstring& value, LPCWSTR source)
{
    std::wstring copy(source ? source : L"", source ? wcsnlen(source, PATHLONG_MAX_CCH - 1) : 0);
    value.swap(copy);
    return value.size();
}

size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault, std::wstring& value)
{
    bool bHasMultiple = false;
    return _AssignIniValue(value, s_INI.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple));
}
// ============================================================================


int IniSectionGetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iDefault)
{
    bool bHasMultiple = false;
    auto const iValue = static_cast<int>(s_INI.GetLongValue(lpSectionName, lpKeyName, static_cast<long>(iDefault), &bHasMultiple));
    //assert(!bHasMultiple);
    return iValue;
}
// ============================================================================


long IniSectionGetLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault)
{
    bool bHasMultiple = false;
    auto const lValue = s_INI.GetLongValue(lpSectionName, lpKeyName, lDefault, &bHasMultiple);
    //assert(!bHasMultiple);
    return lValue;
}
// ============================================================================


long long IniSectionGetLongLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long long llDefault)
{
    bool bHasMultiple = false;
    auto const lValue = s_INI.GetLongLongValue(lpSectionName, lpKeyName, llDefault, &bHasMultiple);
    //assert(!bHasMultiple);
    return lValue;
}
// ============================================================================


double IniSectionGetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dDefault)
{
    bool bHasMultiple = false;
    double const dValue = s_INI.GetDoubleValue(lpSectionName, lpKeyName, dDefault, &bHasMultiple);
    //assert(!bHasMultiple);
    return dValue;
}
// ============================================================================


bool IniSectionGetBool(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault)
{
    bool bHasMultiple = false;
    bool const bValue = s_INI.GetBoolValue(lpSectionName, lpKeyName, bDefault, &bHasMultiple);
    //assert(!bHasMultiple);
    return bValue;
}
// ============================================================================


bool IniSectionSetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString)
{
    SI_Error const rc = s_INI.SetValue(lpSectionName, lpKeyName, lpString, nullptr, !s_bUseMultiKey);
    return SI_Success(rc);
}
// ============================================================================


bool IniSectionSetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue)
{
    SI_Error const rc = s_INI.SetLongValue(lpSectionName, lpKeyName, static_cast<long>(iValue), nullptr, false, !s_bUseMultiKey);
    return SI_Success(rc);
}

bool IniSectionSetLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lValue)
{
    SI_Error const rc = s_INI.SetLongValue(lpSectionName, lpKeyName, lValue, nullptr, false, !s_bUseMultiKey);
    return SI_Success(rc);
}

bool IniSectionSetLongLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long long llValue)
{
    SI_Error const rc = s_INI.SetLongLongValue(lpSectionName, lpKeyName, llValue, nullptr, false, !s_bUseMultiKey);
    return SI_Success(rc);
}

bool IniSectionSetHex(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue)
{
    SI_Error const rc = s_INI.SetLongValue(lpSectionName, lpKeyName, static_cast<long>(iValue), nullptr, true, !s_bUseMultiKey);
    return SI_Success(rc);
}
// ============================================================================


bool IniSectionSetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dValue)
{
    SI_Error const rc = s_INI.SetDoubleValue(lpSectionName, lpKeyName, dValue, nullptr, !s_bUseMultiKey);
    return SI_Success(rc);
}
// ============================================================================


bool IniSectionSetBool(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue)
{
    SI_Error const rc = s_INI.SetBoolValue(lpSectionName, lpKeyName, bValue, nullptr, !s_bUseMultiKey);
    return SI_Success(rc);
}
// ============================================================================


bool IniSectionDelete(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty)
{
    return s_INI.Delete(lpSectionName, lpKeyName, bRemoveEmpty);
}
// ============================================================================


bool IniSectionClear(LPCWSTR lpSectionName, bool bRemoveEmpty)
{
    bool const ok = s_INI.Delete(lpSectionName, nullptr, bRemoveEmpty);
    if (!bRemoveEmpty) {
        SI_Error const rc = s_INI.SetValue(lpSectionName, nullptr, nullptr);
        return SI_Success(rc);
    }
    return ok;
}
// ============================================================================


bool IniClearAllSections(LPCWSTR lpPrefix, bool bRemoveEmpty)
{
    //auto const len = (size_t)lstrlen(lpPrefix);
    CSimpleIni::TNamesDepend Sections;
    s_INI.GetAllSections(Sections);
    for (const auto& section : Sections) {
        if (StrEqualsOrdinalI(section.pItem, lpPrefix)) {
            IniSectionClear(section.pItem, bRemoveEmpty);
        }
    }
    return true;
}
// ============================================================================


// ============================================================================
// ============================================================================


size_t IniFileGetString(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        std::wstring& value)
{
    if (StrIsEmpty(lpFilePath)) {
        return _AssignIniValue(value, lpDefault);
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireReadFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return _AssignIniValue(value, lpDefault);
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;
        return _AssignIniValue(value, Ini.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple));
    }
    return _AssignIniValue(value, lpDefault);
}

size_t IniFileGetString(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                   LPWSTR lpReturnedString, size_t cchReturnedString)
{
    std::wstring value;
    IniFileGetString(lpFilePath, lpSectionName, lpKeyName, lpDefault, value);
    StringCchCopyW(lpReturnedString, cchReturnedString, value.c_str());
    return wcslen(lpReturnedString);
}
// ============================================================================


bool IniFileSetString(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString)
{
    if (StrIsEmpty(lpFilePath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireWriteFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    SI_Error rc = Ini.LoadFile(hFile);
    if (SI_Success(rc)) {
        SI_Error const res = Ini.SetValue(lpSectionName, lpKeyName, lpString, nullptr, !s_bUseMultiKey);
        rc = SI_Success(res) ? SI_Error::SI_OK : SI_Error::SI_FAIL;
        if (SI_Success(rc)) {
            rc = Ini.SaveFile(hFile, s_bWriteSIG);
        }
    }
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc);
}
// ============================================================================


int IniFileGetInt(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iDefault)
{
    if (StrIsEmpty(lpFilePath)) {
        return iDefault;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireReadFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return iDefault;
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;
        int const iValue = Ini.GetLongValue(lpSectionName, lpKeyName, static_cast<long>(iDefault), &bHasMultiple);
        //assert(!bHasMultiple);
        return iValue;
    }
    return iDefault;
}
// ============================================================================


bool IniFileSetInt(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue)
{
    if (StrIsEmpty(lpFilePath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireWriteFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    SI_Error rc = Ini.LoadFile(hFile);
    if (SI_Success(rc)) {
        Ini.SetLongValue(lpSectionName, lpKeyName, static_cast<long>(iValue), nullptr, false, !s_bUseMultiKey);
        rc = Ini.SaveFile(hFile, s_bWriteSIG);
    }
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc);
}
// ============================================================================


bool IniFileGetBool(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault)
{
    if (StrIsEmpty(lpFilePath)) {
        return bDefault;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireReadFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return bDefault;
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;
        bool const bValue = Ini.GetBoolValue(lpSectionName, lpKeyName, bDefault, &bHasMultiple);
        //assert(!bHasMultiple);
        return bValue;
    }
    return bDefault;
}
// ============================================================================


bool IniFileSetBool(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue)
{
    if (StrIsEmpty(lpFilePath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireWriteFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    SI_Error rc = Ini.LoadFile(hFile);
    if (SI_Success(rc)) {
        Ini.SetBoolValue(lpSectionName, lpKeyName, bValue, nullptr, !s_bUseMultiKey);
        rc = Ini.SaveFile(hFile, s_bWriteSIG);
    }
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc);
}
// ============================================================================


bool IniFileDelete(LPCWSTR lpFilePath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty)
{
    if (StrIsEmpty(lpFilePath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireWriteFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    SI_Error rc = Ini.LoadFile(hFile);
    if (SI_Success(rc)) {
        Ini.Delete(lpSectionName, lpKeyName, bRemoveEmpty);
        rc = Ini.SaveFile(hFile, s_bWriteSIG);
    }
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc);
}
// ============================================================================


bool IniFileIterateSection(LPCWSTR lpFilePath, LPCWSTR lpSectionName, IterSectionFunc_t callBack)
{
    if (StrIsEmpty(lpFilePath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hFile = AcquireReadFileLock(lpFilePath, ovrLpd);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;

        // get all keys in a section
        CSimpleIniW::TNamesDepend keyList;
        Ini.GetAllKeys(lpSectionName, keyList);
        keyList.sort(CSimpleIniW::Entry::LoadOrder());

        for (const auto& key : keyList) {
            callBack(key.pItem, Ini.GetValue(lpSectionName, key.pItem, L"", &bHasMultiple));
        }
    }
    return SI_Success(rc);
}
// ============================================================================



//=============================================================================
//
//  InitDefaultSettings()
//
//
void InitDefaultSettings()
{
    Defaults.szQuickview.clear();
    Defaults.szQuickviewParams.clear();
    Defaults.tchFavoritesDir.clear();
    Defaults.tchOpenWithDir.clear();
    Defaults.tchToolbarButtons[0] = L'\0';
    Defaults.tchToolbarBitmap.clear();
    Defaults.tchToolbarBitmapHot.clear();
    Defaults.tchToolbarBitmapDisabled.clear();
    Defaults.tchFilter[0] = L'\0';
    Defaults.szCurDir.clear();

    // Initialize custom colors for ChooseColor()
    Defaults.crCustom[0] = RGB(0, 0, 128);
    Defaults.crCustom[8] = RGB(255, 255, 226);
    Defaults.crCustom[1] = GetSysColor(COLOR_WINDOWTEXT);
    Defaults.crCustom[9] = GetSysColor(COLOR_WINDOW);
    Defaults.crCustom[2] = GetSysColor(COLOR_INFOTEXT);
    Defaults.crCustom[10] = GetSysColor(COLOR_INFOBK);
    Defaults.crCustom[3] = GetSysColor(COLOR_HIGHLIGHTTEXT);
    Defaults.crCustom[11] = GetSysColor(COLOR_HIGHLIGHT);
    Defaults.crCustom[4] = GetSysColor(COLOR_ACTIVECAPTION);
    Defaults.crCustom[12] = GetSysColor(COLOR_DESKTOP);
    Defaults.crCustom[5] = GetSysColor(COLOR_3DFACE);
    Defaults.crCustom[13] = GetSysColor(COLOR_3DFACE);
    Defaults.crCustom[6] = GetSysColor(COLOR_3DFACE);
    Defaults.crCustom[14] = GetSysColor(COLOR_3DFACE);
    Defaults.crCustom[7] = GetSysColor(COLOR_3DFACE);
    Defaults.crCustom[15] = GetSysColor(COLOR_3DFACE);

    Defaults.wi.x = CW_USEDEFAULT;
    Defaults.wi.y = CW_USEDEFAULT;
    Defaults.wi.cx = CW_USEDEFAULT;
    Defaults.wi.cy = CW_USEDEFAULT;
}



//=============================================================================
//
//  CreateIniFileEx()
//
//
static int CreateIniFileEx(LPCWSTR lpszPath)
{
    int result = 0;
    if (lpszPath[0] != L'\0') {

        std::wstring dir(lpszPath);
        size_t const tail = dir.rfind(L'\\');

        if (tail != std::wstring::npos) {
            dir.resize(tail);
            SHCreateDirectoryEx(nullptr, dir.c_str(), nullptr);
        }

        DWORD dwFileSize = 0UL;

        if (!PathIsExistingFile(lpszPath)) {
            HANDLE hFile = CreateFile(lpszPath,
                                      GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile != INVALID_HANDLE_VALUE) {
                CloseHandle(hFile);
            }
        } else {
            HANDLE hFile = CreateFile(lpszPath,
                                      GENERIC_READ, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) {
                return result;
            }
            DWORD dwFSHigh = 0UL;
            dwFileSize = GetFileSize(hFile, &dwFSHigh);
            CloseHandle(hFile);
        }

        if ((dwFileSize == 0) && (dwFileSize != INVALID_FILE_SIZE)) {
            result = IniFileSetString(lpszPath, L"minipath", nullptr, nullptr);
        } else {
            result = true;
        }

        return result;
    }
    return result;
}


//=============================================================================
//
//  CreateIniFile()
//
//
int CreateIniFile()
{
    return CreateIniFileEx(g_wchIniFile.c_str());
}
//=============================================================================



//=============================================================================
//
//  FindIniFile()
//
//
// The directory of path, with its trailing separator, followed by name.
static std::wstring _ReplaceFileName(LPCWSTR path, std::wstring_view name)
{
    std::wstring result(path, static_cast<size_t>(PathFindFileName(path) - path));
    result.append(name);
    return result;
}

int CheckIniFile(std::wstring& file, LPCWSTR lpszModule)
{
    std::wstring expanded(file);
    (void)Path_ExpandEnvironment(expanded); // unexpanded on failure

    if (PathIsRelative(expanded.c_str())) {
        // program directory
        std::wstring build = _ReplaceFileName(lpszModule, expanded);
        if (PathIsExistingFile(build.c_str())) {
            file.swap(build);
            return 1;
        }
        // Application Data (%APPDATA%)
        if (Path_GetKnownFolderText(FOLDERID_RoamingAppData, build) == ERROR_SUCCESS) {
            Path_AppendText(build, L"Rizonesoft\\Notepad3");
            Path_AppendText(build, expanded);
            if (PathIsExistingFile(build.c_str())) {
                file.swap(build);
                return 1;
            }
        }
        // Home (%HOMEPATH%)
        if (Path_GetKnownFolderText(FOLDERID_Profile, build) == ERROR_SUCCESS) {
            Path_AppendText(build, expanded);
            if (PathIsExistingFile(build.c_str())) {
                file.swap(build);
                return 1;
            }
        }
    } else if (PathIsExistingFile(expanded.c_str())) {
        file.swap(expanded);
        return 1;
    }

    return 0;
}

int CheckIniFileRedirect(LPCWSTR lpszAppName, LPCWSTR lpszKeyName, std::wstring& file, LPCWSTR lpszModule)
{
    std::wstring redirect;

    if (!IniFileGetString(file.c_str(), lpszAppName, lpszKeyName, L"", redirect)) {
        return(0);
    }
    if (!CheckIniFile(redirect, lpszModule)) {
        (void)Path_ExpandEnvironment(redirect); // unexpanded on failure
        if (PathIsRelative(redirect.c_str())) {
            redirect = _ReplaceFileName(lpszModule, redirect);
        }
        // Redirect target doesn't exist — try to create it
        CreateIniFileEx(redirect.c_str());
    }
    file.swap(redirect);
    return(1);
}

int FindIniFile()
{

    int bFound = 0;
    std::wstring module;
    (void)Path_GetModuleFilePathText(module); // an empty module name finds no INI file beside the program

    if (!g_wchIniFile.empty()) {
        if (StrEqualsOrdinalI(g_wchIniFile.c_str(), L"*?")) {
            return(0);
        } else {
            // A relative /f path resolves against the launch directory; no start directory is displayed yet.
            (void)Path_ExpandEnvironment(g_wchIniFile); // unexpanded on failure
            std::wstring path;
            if (PathIsRelative(g_wchIniFile.c_str()) && Path_GetCurrentDirectoryText(path)) {
                Path_AppendText(path, g_wchIniFile);
                g_wchIniFile.swap(path);
            }
        }
        return(1);
    }

    std::wstring test(PathFindFileName(module.c_str()));
    Path_RenameExtensionText(test, L".ini");
    bFound = CheckIniFile(test, module.c_str());

    if (!bFound) {
        test = L"minipath.ini";
        bFound = CheckIniFile(test, module.c_str());
    }

    if (bFound) {
        // allow two redirections: administrator -> user -> custom
        if (CheckIniFileRedirect(L"minipath", L"minipath.ini", test, module.c_str())) {
            CheckIniFileRedirect(L"minipath", L"minipath.ini", test, module.c_str());
        }
        g_wchIniFile = test;
    } else {
        g_wchIniFile = module;
        Path_RenameExtensionText(g_wchIniFile, L".ini");
    }

    // --- check for Notepad3.ini to synchronize some settings ---
    std::wstring np3Module(Path_DirectoryViewText(module.c_str()));
    Path_AppendText(np3Module, L"Notepad3.exe");
    test = PathFindFileName(np3Module.c_str());
    Path_RenameExtensionText(test, L".ini");
    bFound = CheckIniFile(test, np3Module.c_str());
    if (!bFound) {
        test = L"notepad3.ini";
        bFound = CheckIniFile(test, np3Module.c_str());
    }
    if (bFound) {
        // allow two redirections: administrator -> user -> custom
        if (CheckIniFileRedirect(L"notepad3", L"notepad3.ini", test, np3Module.c_str())) {
            CheckIniFileRedirect(L"notepad3", L"notepad3.ini", test, np3Module.c_str());
        }
        g_wchNP3IniFile = test;
    } else {
        g_wchNP3IniFile = np3Module;
        Path_RenameExtensionText(g_wchNP3IniFile, L".ini");
    }
    return (bFound ? 1 : 0);
}


// Appends the module's INI name to the directory path; when that file does not exist but fallbackName does,
// takes fallbackName.
static void _AppendIniFileName(std::wstring& path, LPCWSTR moduleName, LPCWSTR fallbackName)
{
    Path_AppendText(path, moduleName);
    Path_RenameExtensionText(path, L".ini");
    if (!PathIsExistingFile(path.c_str())) {
        std::wstring fallback = _ReplaceFileName(path.c_str(), fallbackName);
        if (PathIsExistingFile(fallback.c_str())) {
            path.swap(fallback);
        }
    }
}

int TestIniFile()
{

    if (StrEqualsOrdinalI(g_wchIniFile.c_str(), L"*?")) {
        g_wchIniFile2.clear();
        g_wchIniFile.clear();
        return(0);
    }

    if (PathIsDirectory(g_wchIniFile.c_str()) || g_wchIniFile.ends_with(L'\\')) {
        std::wstring module;
        (void)Path_GetModuleFilePathText(module); // an empty module name leaves .ini as the file name
        _AppendIniFileName(g_wchIniFile, PathFindFileName(module.c_str()), L"minipath.ini");
    }
    // --- test for Notepad3.ini ---
    if (PathIsDirectory(g_wchNP3IniFile.c_str()) || g_wchNP3IniFile.ends_with(L'\\')) {
        _AppendIniFileName(g_wchNP3IniFile, L"Notepad3.exe", L"notepad3.ini");
    }
    if (!PathIsExistingFile(g_wchNP3IniFile.c_str()) || PathIsDirectory(g_wchNP3IniFile.c_str())) {
        g_wchNP3IniFile.clear();
    }

    if (!PathFileExists(g_wchIniFile.c_str()) || PathIsDirectory(g_wchIniFile.c_str())) {
        g_wchIniFile2 = g_wchIniFile;
        g_wchIniFile.clear();
        return(0);
    } else {
        return(1);
    }
}


//=============================================================================
//
//  LoadFlags()
//
//
void LoadFlags()
{
    {
        IniCacheResetGuard const iniCache;

        LoadIniFileCache(g_wchIniFile.c_str());

        const WCHAR* const Settings_Section2 = L"Settings2";

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
        const WCHAR* const PrefLngLocName = L"PreferredLanguageLocaleName";
        if (!IniSectionGetString(Settings_Section2, PrefLngLocName, L"", g_UsedLngLocaleName, LOCALE_NAME_MAX_LENGTH)) {
            // try to fetch Locale Name from Notepad3.ini
            WCHAR wchUserPrefUILng[LOCALE_NAME_MAX_LENGTH];
            GetUserPreferredLanguage(wchUserPrefUILng, COUNTOF(wchUserPrefUILng));
            IniFileGetString(g_wchNP3IniFile.c_str(), Settings_Section2, PrefLngLocName, wchUserPrefUILng, g_UsedLngLocaleName, LOCALE_NAME_MAX_LENGTH);
        }
#else
        StringCchCopy(g_UsedLngLocaleName, COUNTOF(g_UsedLngLocaleName), MUI_BASE_LNG_ID);
#endif

        if (!flagNoReuseWindow) {

            if (!IniSectionGetInt(Settings_Section2, L"ReuseWindow", 1)) {
                flagNoReuseWindow = 1;
            }
        }

        if (IniSectionGetInt(Settings_Section2, L"PortableMyDocs", 1)) {
            flagPortableMyDocs = 1;
        }

        if (IniSectionGetInt(Settings_Section2, L"NoFadeHidden", 0)) {
            flagNoFadeHidden = 1;
        }

        flagToolbarLook = IniSectionGetInt(Settings_Section2, L"ToolbarLook", 0);
        flagToolbarLook = std::clamp(flagToolbarLook, 0, 2);

    }
}



//=============================================================================
//
//  LoadSettings()
//
//

#define GET_BOOL_VALUE_FROM_INISECTION(VARNAME,KEYNAME,DEFAULT) \
  Defaults.VARNAME = DEFAULT;                           \
  Settings.VARNAME = IniSectionGetBool(Settings_Section, KEYNAME, Defaults.VARNAME)

#define GET_INT_VALUE_FROM_INISECTION(VARNAME,KEYNAME,DEFAULT,MIN,MAX) \
  Defaults.VARNAME = DEFAULT;                                  \
  Settings.VARNAME = std::clamp<int>(IniSectionGetInt(Settings_Section, KEYNAME, Defaults.VARNAME),MIN,MAX)

// -----------------------------------------------------------

void LoadSettings()
{
    {
        IniCacheResetGuard const iniCache;

        LoadIniFileCache(g_wchIniFile.c_str());

        const WCHAR* const Settings_Section = L"Settings";

        GET_BOOL_VALUE_FROM_INISECTION(bSaveSettings, L"SaveSettings", true);
        GET_BOOL_VALUE_FROM_INISECTION(bSingleClick, L"SingleClick", true);
        GET_BOOL_VALUE_FROM_INISECTION(bTrackSelect, L"TrackSelect", true);
        GET_BOOL_VALUE_FROM_INISECTION(bFullRowSelect, L"FullRowSelect", false);
        GET_BOOL_VALUE_FROM_INISECTION(fUseRecycleBin, L"UseRecycleBin", false);
        GET_BOOL_VALUE_FROM_INISECTION(fNoConfirmDelete, L"NoConfirmDelete", false);
        GET_BOOL_VALUE_FROM_INISECTION(bClearReadOnly, L"ClearReadOnly", true);
        GET_BOOL_VALUE_FROM_INISECTION(bRenameOnCollision, L"RenameOnCollision", false);
        GET_BOOL_VALUE_FROM_INISECTION(bFocusEdit, L"FocusEdit", true);
        GET_BOOL_VALUE_FROM_INISECTION(bAlwaysOnTop, L"AlwaysOnTop", false);
        GET_BOOL_VALUE_FROM_INISECTION(bMinimizeToTray, L"MinimizeToTray", false);
        GET_BOOL_VALUE_FROM_INISECTION(bTransparentMode, L"TransparentMode", false);
        GET_INT_VALUE_FROM_INISECTION(iEscFunction, L"EscFunction", 2, 0, 2);
        GET_INT_VALUE_FROM_INISECTION(iStartupDir, L"StartupDirectory", 2, 0, 2);

        Defaults.tchFavoritesDir.clear();
        if (!IniSectionGetString(Settings_Section, L"Favorites", Defaults.tchFavoritesDir.c_str(),
                                 Settings.tchFavoritesDir)) {
            // try to fetch Favorites dir from Notepad3.ini
            if (!g_wchNP3IniFile.empty()) {
                Settings.bNP3sFavoritesSettings = true;
                IniFileGetString(g_wchNP3IniFile.c_str(), L"Settings", L"Favorites", L"", Settings.tchFavoritesDir);
            }
        }
        if (Settings.tchFavoritesDir.empty()) {
            (void)Path_GetKnownFolderText(FOLDERID_Documents, Settings.tchFavoritesDir); // stays empty on failure
        } else {
            (void)Path_AbsoluteFromAppText(Settings.tchFavoritesDir, true); // kept as stored on failure
        }


        Defaults.szQuickview.clear();
        if (!IniSectionGetString(Settings_Section, L"Quikview.exe", Defaults.szQuickview.c_str(),
                                 Settings.szQuickview)) {
            Settings.szQuickview = SystemQuickviewPath();
        } else {
            (void)Path_AbsoluteFromAppText(Settings.szQuickview, true); // kept as stored on failure
        }

        Settings.bHasQuickview = PathIsExistingFile(Settings.szQuickview.c_str());

        Defaults.szQuickviewParams.clear();
        IniSectionGetString(Settings_Section, L"QuikviewParams", Defaults.szQuickviewParams.c_str(),
                            Settings.szQuickviewParams);


        Defaults.tchOpenWithDir = L"%USERPROFILE%\\Desktop";
        if (IniSectionGetString(Settings_Section, L"OpenWithDir", L"", Settings.tchOpenWithDir) == 0) {
            // try to fetch Open With dir from Notepad3.ini
            IniFileGetString(g_wchNP3IniFile.c_str(), L"Settings", L"OpenWithDir", L"", Settings.tchOpenWithDir);
        }
        if (Settings.tchOpenWithDir.empty()) {
            (void)Path_GetKnownFolderText(FOLDERID_Desktop, Settings.tchOpenWithDir); // stays empty on failure
        } else {
            (void)Path_AbsoluteFromAppText(Settings.tchOpenWithDir, true); // kept as stored on failure
        }

        GET_INT_VALUE_FROM_INISECTION(dwFillMask, L"FillMask", DL_ALLOBJECTS, DL_FOLDERS, DL_ALLOBJECTS);
        GET_INT_VALUE_FROM_INISECTION(nSortFlags, L"SortOptions", DS_TYPE, 0, 3);
        GET_BOOL_VALUE_FROM_INISECTION(fSortRev, L"SortReverse", false);

        StringCchCopy(Defaults.tchFilter, COUNTOF(Defaults.tchFilter), L"*.*");
        if (lpFilterArg.empty()) {
            IniSectionGetString(Settings_Section, L"FileFilter", Defaults.tchFilter, Settings.tchFilter, COUNTOF(Settings.tchFilter));
        } else { // ignore filter if /m was specified
            if (lpFilterArg.starts_with(L'-')) {
                Settings.bNegFilter = true;
                (void)StringCchCopy(Settings.tchFilter, COUNTOF(Settings.tchFilter), lpFilterArg.c_str() + 1);
            } else {
                Settings.bNegFilter = false;
                (void)StringCchCopy(Settings.tchFilter, COUNTOF(Settings.tchFilter), lpFilterArg.c_str());
            }
        }
        GET_BOOL_VALUE_FROM_INISECTION(bNegFilter, L"NegativeFilter", false);
        GET_BOOL_VALUE_FROM_INISECTION(bDefCrNoFilt, L"DefColorNoFilter", true);
        GET_BOOL_VALUE_FROM_INISECTION(bDefCrFilter, L"DefColorFilter", true);
        GET_INT_VALUE_FROM_INISECTION(crNoFilt, L"ColorNoFilter", GetSysColor(COLOR_WINDOWTEXT), 0, INT_MAX);
        GET_INT_VALUE_FROM_INISECTION(crFilter, L"ColorFilter", GetSysColor(COLOR_HIGHLIGHT), 0, INT_MAX);

        StringCchCopy(Defaults.tchToolbarButtons, COUNTOF(Defaults.tchToolbarButtons), L"1 2 3 4 5 0 8");
        if (IniSectionGetString(Settings_Section, L"ToolbarButtons", Defaults.tchToolbarButtons, Settings.tchToolbarButtons, COUNTOF(Settings.tchToolbarButtons)) == 0) {
            StringCchCopy(Settings.tchToolbarButtons, COUNTOF(Settings.tchToolbarButtons), Defaults.tchToolbarButtons);
        }

        GET_BOOL_VALUE_FROM_INISECTION(bShowToolbar, L"ShowToolbar", true);
        GET_BOOL_VALUE_FROM_INISECTION(bShowStatusbar, L"ShowStatusbar", true);
        GET_BOOL_VALUE_FROM_INISECTION(bShowDriveBox, L"ShowDriveBox", true);
        GET_INT_VALUE_FROM_INISECTION(cxGotoDlg, L"GotoDlgSizeX", 0, 0, INT_MAX);
        GET_INT_VALUE_FROM_INISECTION(cxOpenWithDlg, L"OpenWithDlgSizeX", 0, 0, INT_MAX);
        GET_INT_VALUE_FROM_INISECTION(cyOpenWithDlg, L"OpenWithDlgSizeY", 0, 0, INT_MAX);
        GET_INT_VALUE_FROM_INISECTION(cxCopyMoveDlg, L"CopyMoveDlgSizeX", 0, 0, INT_MAX);

        // --------------------------------------------------------------------------

        int const ResX = GetSystemMetrics(SM_CXSCREEN);
        int const ResY = GetSystemMetrics(SM_CYSCREEN);

        const WCHAR* const ToolbarImages_Section = L"Toolbar Images";

        IniSectionGetString(ToolbarImages_Section, L"BitmapDefault", L"", Settings.tchToolbarBitmap);
        IniSectionGetString(ToolbarImages_Section, L"BitmapHot", L"", Settings.tchToolbarBitmapHot);
        IniSectionGetString(ToolbarImages_Section, L"BitmapDisabled", L"", Settings.tchToolbarBitmapDisabled);

        if (!flagPosParam) { // ignore window position if /p was specified

            WCHAR tchPosX[32], tchPosY[32], tchSizeX[32], tchSizeY[32];

            StringCchPrintf(tchPosX, COUNTOF(tchPosX), L"%ix%i PosX", ResX, ResY);
            StringCchPrintf(tchPosY, COUNTOF(tchPosY), L"%ix%i PosY", ResX, ResY);
            StringCchPrintf(tchSizeX, COUNTOF(tchSizeX), L"%ix%i SizeX", ResX, ResY);
            StringCchPrintf(tchSizeY, COUNTOF(tchSizeY), L"%ix%i SizeY", ResX, ResY);

            const WCHAR* const Window_Section = L"Window";

            Settings.wi.x = IniSectionGetInt(Window_Section, tchPosX, Defaults.wi.x);
            Settings.wi.y = IniSectionGetInt(Window_Section, tchPosY, Defaults.wi.y);
            Settings.wi.cx = IniSectionGetInt(Window_Section, tchSizeX, Defaults.wi.cx);
            Settings.wi.cy = IniSectionGetInt(Window_Section, tchSizeY, Defaults.wi.cy);
        }

        // Initialize custom colors for ChooseColor()
        for (int i = 0; i < COUNTOF(Settings.crCustom); ++i) {
            Settings.crCustom[i] = Defaults.crCustom[i];
        }


        const WCHAR* const Settings_Section2 = L"Settings2";
        Settings2.OpacityLevel = std::clamp(IniSectionGetInt(Settings_Section2, L"OpacityLevel", 75), 0, 100);
        Settings2.FocusLostOpacity = std::clamp(IniSectionGetInt(Settings_Section2, L"FocusLostOpacity", 100), 0, 100);

    }
}


//=============================================================================
//
//  SaveSettings()
//
//

#define SAVE_VALUE_IF_NOT_EQ_DEFAULT(TYPE,KEYNAME,VARNAME)             \
  if (Settings.VARNAME != Defaults.VARNAME) {                          \
    IniSectionSet##TYPE(Settings_Section, KEYNAME, Settings.VARNAME);  \
  }                                                                    \
  else {                                                               \
    IniSectionDelete(Settings_Section, KEYNAME, false);                \
  }

#define SAVE_STRING_IF_NOT_EQ_DEFAULT(KEYNAME,VARNAME)                 \
  if (wcscmp(Settings.VARNAME, Defaults.VARNAME) != 0) {              \
    IniSectionSetString(Settings_Section, KEYNAME, Settings.VARNAME);  \
  }                                                                    \
  else {                                                               \
    IniSectionDelete(Settings_Section, KEYNAME, false);                \
  }

// ----------------------------------------------------------------------------

// The application-relative form of a setting path; a failed conversion keeps it absolute.
static std::wstring _RelativeToApp(std::wstring const& path, bool isFile)
{
    std::wstring relative(path);
    (void)Path_RelativeToAppText(relative, isFile, true, flagPortableMyDocs); // unchanged on failure
    return relative;
}

void SaveSettings(bool bSaveSettingsNow)
{
    if (g_wchIniFile.empty()) {
        return;
    }

    CreateIniFile();

    if (!Settings.bSaveSettings && !bSaveSettingsNow) {
        if (Settings.iStartupDir == 1) {
            IniFileSetString(g_wchIniFile.c_str(), L"Settings", L"MRUDirectory", Settings.szCurDir.c_str());
        }
        IniFileSetBool(g_wchIniFile.c_str(), L"Settings", L"SaveSettings", Settings.bSaveSettings);
        return;
    }

    {
        IniCacheSaveGuard const iniCache(g_wchIniFile.c_str());

        LoadIniFileCache(g_wchIniFile.c_str());

        const WCHAR* const Settings_Section = L"Settings";

        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"SaveSettings", bSaveSettings);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"SingleClick", bSingleClick);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"TrackSelect", bTrackSelect);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"FullRowSelect", bFullRowSelect);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"UseRecycleBin", fUseRecycleBin);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"NoConfirmDelete", fNoConfirmDelete);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"ClearReadOnly", bClearReadOnly);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"RenameOnCollision", bRenameOnCollision);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"FocusEdit", bFocusEdit);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"AlwaysOnTop", bAlwaysOnTop);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"MinimizeToTray", bMinimizeToTray);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"TransparentMode", bTransparentMode);

        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"EscFunction", iEscFunction);

        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"StartupDirectory", iStartupDir);
        if (Settings.iStartupDir == 1) {
            IniSectionSetString(Settings_Section, L"MRUDirectory", Settings.szCurDir.c_str());
        }
        if (!Settings.bNP3sFavoritesSettings) {
            IniSectionSetString(Settings_Section, L"Favorites", _RelativeToApp(Settings.tchFavoritesDir, false).c_str());
        }

        IniSectionSetString(Settings_Section, L"Quikview.exe", _RelativeToApp(Settings.szQuickview, true).c_str());
        if (Settings.szQuickviewParams != Defaults.szQuickviewParams) {
            IniSectionSetString(Settings_Section, L"QuikviewParams", Settings.szQuickviewParams.c_str());
        } else {
            IniSectionDelete(Settings_Section, L"QuikviewParams", false);
        }

        std::wstring const openWithDir = _RelativeToApp(Settings.tchOpenWithDir, false);
        if (openWithDir != Defaults.tchOpenWithDir) {
            IniSectionSetString(Settings_Section, L"OpenWithDir", openWithDir.c_str());
        }

        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"FillMask", dwFillMask);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"SortOptions", nSortFlags);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"SortReverse", fSortRev);
        SAVE_STRING_IF_NOT_EQ_DEFAULT(L"FileFilter", tchFilter);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"NegativeFilter", bNegFilter);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"DefColorNoFilter", bDefCrNoFilt);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"DefColorFilter", bDefCrFilter);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"ColorNoFilter", crNoFilt);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"ColorFilter", crFilter);
        SAVE_STRING_IF_NOT_EQ_DEFAULT(L"ToolbarButtons", tchToolbarButtons);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"ShowToolbar", bShowToolbar);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"ShowStatusbar", bShowStatusbar);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, L"ShowDriveBox", bShowDriveBox);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"GotoDlgSizeX", cxGotoDlg);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"OpenWithDlgSizeX", cxOpenWithDlg);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"OpenWithDlgSizeY", cyOpenWithDlg);
        SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, L"CopyMoveDlgSizeX", cxCopyMoveDlg);

        // cleanup
        IniSectionDelete(Settings_Section, L"WriteTest", false);

        // ===  SaveSettingsNow(): query current Window Dimensions  ===
        if (bSaveSettingsNow) {
            WINDOWPLACEMENT wndpl;
            ZeroMemory(&wndpl, sizeof(WINDOWPLACEMENT));
            // GetWindowPlacement
            wndpl.length = sizeof(WINDOWPLACEMENT);
            GetWindowPlacement(hwndMain, &wndpl);

            Settings.wi.x = wndpl.rcNormalPosition.left;
            Settings.wi.y = wndpl.rcNormalPosition.top;
            Settings.wi.cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
            Settings.wi.cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
        }

        WCHAR tchPosX[32], tchPosY[32], tchSizeX[32], tchSizeY[32], tchMaximized[32];
        int const ResX = GetSystemMetrics(SM_CXSCREEN);
        int const ResY = GetSystemMetrics(SM_CYSCREEN);
        StringCchPrintf(tchPosX, COUNTOF(tchPosX), L"%ix%i PosX", ResX, ResY);
        StringCchPrintf(tchPosY, COUNTOF(tchPosY), L"%ix%i PosY", ResX, ResY);
        StringCchPrintf(tchSizeX, COUNTOF(tchSizeX), L"%ix%i SizeX", ResX, ResY);
        StringCchPrintf(tchSizeY, COUNTOF(tchSizeY), L"%ix%i SizeY", ResX, ResY);
        StringCchPrintf(tchMaximized, COUNTOF(tchMaximized), L"%ix%i Maximized", ResX, ResY);

        const WCHAR* const Windows_Section = L"Window";

        IniSectionSetInt(Windows_Section, tchPosX, Settings.wi.x);
        IniSectionSetInt(Windows_Section, tchPosY, Settings.wi.y);
        IniSectionSetInt(Windows_Section, tchSizeX, Settings.wi.cx);
        IniSectionSetInt(Windows_Section, tchSizeY, Settings.wi.cy);

    }
}

//=============================================================================
