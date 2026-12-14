// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Config.cpp                                                                  *
*   Methods to read and write configuration                                   *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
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

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
#define DBG_NEW new (_NORMAL_BLOCK, __FILE__, __LINE__)
// Replace _NORMAL_BLOCK with _CLIENT_BLOCK if you want the
// allocations to be of _CLIENT_BLOCK type
#else
#define DBG_NEW new
#endif

#ifndef assert
#include <cassert>
#include <new>
#endif

#include <string>
#include <type_traits>

#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
//#define NOMINMAX 1
#include <windows.h>

#include <strsafe.h>
#include <shlobj.h>
#include <shobjidl.h>

// ----------------------------------------------------------------------------

// Scintilla
#include "ILoader.h"

#include "VersionEx.h"
#include "Helpers.h"
#include "Styles.h"
#include "Dialogs.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "Notepad3.h"
#include "Edit.h"
#include "MuiLanguage.h"

#include "DarkMode/DarkMode.h"

extern WCHAR              TBBUTTON_DEFAULT_IDS[];
extern const WCHAR* const TBBUTTON_DEFAULT_IDS_OLD;

extern bool      g_iStatusbarVisible[STATUS_SECTOR_COUNT];
extern int       g_iStatusbarWidthSpec[STATUS_SECTOR_COUNT];
extern int       g_vSBSOrder[STATUS_SECTOR_COUNT];

extern std::wstring g_tchToolbarBitmap;
extern std::wstring g_tchToolbarBitmapHot;
extern std::wstring g_tchToolbarBitmapDisabled;

// ----------------------------------------------------------------------------

#include "SimpleIni.h"
#include "Config.h"

// ============================================================================

constexpr bool const s_bIsUTF8 = true;
constexpr bool const s_bWriteSIG = true; // IniFileSetXXX()
constexpr bool const s_bUseMultiKey = false;
constexpr bool const s_bUseMultiLine = true; // find/replace with line breaks
constexpr bool const s_bSetSpaces = false;

// ----------------------------------------------------------------------------

constexpr const WCHAR* const _s_RecentFiles = L"Recent Files";
constexpr const WCHAR* const _s_RecentFind = L"Recent Find";
constexpr const WCHAR* const _s_RecentReplace = L"Recent Replace";

// ----------------------------------------------------------------------------

const WCHAR* const g_CodeFontPrioList[10] = { L"Cascadia Code", L"Cascadia Mono", L"Cousine", L"Fira Code",
    L"Source Code Pro", L"Roboto Mono", L"DejaVu Sans Mono", L"Inconsolata", L"Consolas", L"Lucida Console" };

const WCHAR* const g_TextFontPrioList[7] = { L"Cascadia Mono", L"Cousine", L"Roboto Mono", L"DejaVu Sans Mono",
    L"Inconsolata", L"Consolas", L"Lucida Console" };

WCHAR CodeFontPrioListStrgBuf[LARGE_BUFFER] = { 0 };
WCHAR TextFontPrioListStrgBuf[LARGE_BUFFER] = { 0 };

// ----------------------------------------------------------------------------

static int s_iStatusbarSections[STATUS_SECTOR_COUNT] = SBS_INIT_MINUS;

// ----------------------------------------------------------------------------

constexpr bool SI_Success(const SI_Error rc) noexcept
{
    return ((rc == SI_Error::SI_OK) || (rc == SI_Error::SI_UPDATED) || (rc == SI_Error::SI_INSERTED));
};

// ============================================================================


bool CanAccessPath(LPCWSTR path, DWORD genericAccessRights)
{
    if (StrIsEmpty(path)) {
        return false;
    }
    DWORD                      length  = 0;
    SECURITY_INFORMATION const secInfo = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;

    // check for read-only file attribute
    if (genericAccessRights & GENERIC_WRITE) {
        // A failed query reads as not writable.
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        DWORD const queried = Path_QueryAttributesPath(path, &attributes);
        if (queried != ERROR_SUCCESS) {
            DiagLog(L"Settings: attribute query failed: %lu\n", queried);
            return false;
        }
        if (IsReadOnly(attributes.dwFileAttributes)) {
            return false;
        }
    }

    bool bRet = false;
    // check security tokens
    if (!::GetFileSecurityW(path, secInfo, nullptr, 0, &length) && (ERROR_INSUFFICIENT_BUFFER == GetLastError())) {
        auto const security = static_cast<PSECURITY_DESCRIPTOR>(AllocMem(length, HEAP_ZERO_MEMORY));
        if (security && ::GetFileSecurityW(path, secInfo, security, length, &length)) {
            HANDLE hToken = nullptr;
            if (::OpenProcessToken(::GetCurrentProcess(), TOKEN_IMPERSONATE | TOKEN_QUERY | TOKEN_DUPLICATE | STANDARD_RIGHTS_READ, &hToken)) {
                HANDLE hImpersonatedToken = nullptr;
                if (::DuplicateToken(hToken, SecurityImpersonation, &hImpersonatedToken)) {
                    GENERIC_MAPPING mapping       = {0xFFFFFFFF};
                    PRIVILEGE_SET   privileges    = {0};
                    DWORD           grantedAccess = 0, privilegesLength = sizeof(privileges);
                    BOOL            result = FALSE;

                    mapping.GenericRead    = FILE_GENERIC_READ;
                    mapping.GenericWrite   = FILE_GENERIC_WRITE;
                    mapping.GenericExecute = FILE_GENERIC_EXECUTE;
                    mapping.GenericAll     = FILE_ALL_ACCESS;

                    ::MapGenericMask(&genericAccessRights, &mapping);
                    if (::AccessCheck(security, hImpersonatedToken, genericAccessRights,
                                      &mapping, &privileges, &privilegesLength, &grantedAccess, &result)) {
                        bRet = (result == TRUE);
                    }
                    ::CloseHandle(hImpersonatedToken);
                }
                ::CloseHandle(hToken);
            }
            FreeMem(security);
        }
    }
    return bRet;
}


// ----------------------------------------------------------------------------
static void _ReportIniFileError(LPCWSTR operation, LPCWSTR path, LPCWSTR detail, DWORD error)
{
    std::wstring message(operation);
    message += L'(';
    message += path;
    message += L"): ";
    message += detail;
    InfoBoxLastError(message.c_str(), error);
}

// ----------------------------------------------------------------------------

static HANDLE _AcquireIniFileLock(LPCWSTR path, OVERLAPPED& overlapped, bool write)
{
    if (StrIsEmpty(path)) {
        return INVALID_HANDLE_VALUE;
    }

    LPCWSTR const operation = write ? L"AcquireWriteFileLock" : L"AcquireReadFileLock";
    HANDLE const hFile = CreateFile(path, write ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    write ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!IS_VALID_HANDLE(hFile)) {
        _ReportIniFileError(operation, path, L"INVALID FILE HANDLE!", GetLastError());
        return INVALID_HANDLE_VALUE;
    }

    if (LockFileEx(hFile, write ? LOCKFILE_EXCLUSIVE_LOCK : 0, 0, MAXDWORD, 0, &overlapped)) {
        return hFile;
    }

    DWORD const error = GetLastError();
    CloseHandle(hFile);
    _ReportIniFileError(operation, path,
                        write ? L"NO EXCLUSIVE LOCK ACQUIRED!" : L"NO READER LOCK ACQUIRED!", error);
    return INVALID_HANDLE_VALUE;
}

HANDLE AcquireWriteFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    return _AcquireIniFileLock(lpIniFilePath, rOvrLpd, true);
}

HANDLE AcquireReadFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    return _AcquireIniFileLock(lpIniFilePath, rOvrLpd, false);
}

// ----------------------------------------------------------------------------

bool ReleaseFileLock(HANDLE hFile, OVERLAPPED& rOvrLpd)
{
    bool bUnLocked = true;
    if (IS_VALID_HANDLE(hFile)) {
        FlushFileBuffers(hFile);
        bUnLocked = !UnlockFileEx(hFile, 0, MAXDWORD, 0, &rOvrLpd);
        CloseHandle(hFile);
    }
    return bUnLocked;
}

// ============================================================================
//
//  Cross-instance INI save serialization
//
static HANDLE s_hMtxIniFileSave = nullptr;

static unsigned long _HashIniPath(LPCWSTR path)
{
    unsigned long hash = 5381;
    for (; *path; ++path) {
        WCHAR ch = *path;
        if (ch >= L'A' && ch <= L'Z') { ch += 32; }
        if (ch == L'/') { ch = L'\\'; }
        hash = ((hash << 5) + hash) ^ static_cast<unsigned long>(ch);
    }
    return hash;
}

void InitIniFileSaveMutex()
{
    if (Paths.IniFile.empty()) {
        return;
    }
    if (IS_VALID_HANDLE(s_hMtxIniFileSave)) {
        CloseHandle(s_hMtxIniFileSave);
        s_hMtxIniFileSave = nullptr;
    }
    WCHAR szMutexName[80];
    unsigned long const hash = _HashIniPath(Paths.IniFile.c_str());
    StringCchPrintfW(szMutexName, COUNTOF(szMutexName),
                     L"Local\\Notepad3_INI_%08lX", hash);
    s_hMtxIniFileSave = CreateMutexW(nullptr, FALSE, szMutexName);
}

void CloseIniFileSaveMutex()
{
    if (IS_VALID_HANDLE(s_hMtxIniFileSave)) {
        CloseHandle(s_hMtxIniFileSave);
        s_hMtxIniFileSave = nullptr;
    }
}

// ============================================================================

static CSimpleIni s_TMPINI(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

static size_t _CopyIniString(LPCWSTR value, LPWSTR output, size_t count, bool stripQuotes)
{
    if (!output || !count) {
        return 0;
    }
    if (!value) {
        output[0] = L'\0';
        return 0;
    }
    if (stripQuotes) {
        while (*value == L'"' || *value == L'\'') {
            ++value;
        }
    }
    size_t length = wcslen(value);
    if (stripQuotes) {
        while (length && (value[length - 1] == L'"' || value[length - 1] == L'\'')) {
            --length;
        }
    }
    size_t copied = min(length, count - 1);
    if (copied && value[copied - 1] >= 0xD800 && value[copied - 1] <= 0xDBFF) {
        --copied;
    }
    StringCchCopyNW(output, count, value, copied);
    return copied;
}

bool CopyToTmpCache(LPCSTR lpIniFileResource) {
    if (StrIsEmpty(lpIniFileResource)) {
        return false;
    }
    // should be UTF-8 or CP-437
    return SI_Success(s_TMPINI.LoadData(lpIniFileResource));
}

size_t TmpCacheGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
    LPWSTR lpReturnedString, const size_t cchReturnedString) {
    bool bHasMultiple = false;
    size_t const length = _CopyIniString(
        s_TMPINI.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple),
        lpReturnedString, cchReturnedString, false);
    //assert(!bHasMultiple);
    return length;
}

bool TmpCacheSetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString) {
    SI_Error const rc = s_TMPINI.SetValue(lpSectionName, lpKeyName, lpString, nullptr, !s_bUseMultiKey);
    return SI_Success(rc);
}

bool ResetTmpCache() {
    s_TMPINI.Reset();
    return true;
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


bool LoadIniFileCache(LPCWSTR iniPath)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(iniPath, &attributes);
    if (queried != ERROR_SUCCESS) {
        DiagLog(L"Settings: attribute query failed: %lu\n", queried);
        return false;
    }
    if (!IsExistingFile(attributes.dwFileAttributes)) {
        return false;
    }

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hIniFile = AcquireReadFileLock(iniPath, ovrLpd);

    if (!IS_VALID_HANDLE(hIniFile)) {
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


bool SaveIniFileCache(LPCWSTR iniPath)
{
    if (!s_bIniFileCacheLoaded || StrIsEmpty(iniPath)) {
        return false;
    }

    OVERLAPPED ovrLpd = { 0 };
    HANDLE hIniFile = AcquireWriteFileLock(iniPath, ovrLpd);

    if (!IS_VALID_HANDLE(hIniFile)) {
        return false;
    }

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    bool const res = SI_Success(s_INI.SaveFile(hIniFile, s_bWriteSIG));

    ReleaseFileLock(hIniFile, ovrLpd);

    return res;
}


// =============================================================================
//
//  OpenSettingsFile()
//

// The depth cannot fail to grow. Openers pass string literals; their names feed only the Debug nesting check.
static LPCSTR s_OpenStackNames[8] = { nullptr };
static int    s_iOpenStackDepth = 0;
static bool   s_bIFCReadOnly = true;

static inline void pushStackHead(LPCSTR fctname)
{
    if (s_iOpenStackDepth < static_cast<int>(COUNTOF(s_OpenStackNames))) {
        s_OpenStackNames[s_iOpenStackDepth] = fctname;
    }
    ++s_iOpenStackDepth;
}

bool OpenSettingsFile(LPCSTR fctname)
{
    if (!Paths.IniFile.empty()) {

        Globals.bCanSaveIniFile = CreateIniFile(Paths.IniFile.c_str(), nullptr);

        if (!IsIniFileCached()) {
            ResetIniFileCache();
            LoadIniFileCache(Paths.IniFile.c_str());
            s_bIFCReadOnly = true; 
        }
    } else {
        Globals.bCanSaveIniFile = false;
    }
    bool const bCached = IsIniFileCached();
    if (bCached) {
        pushStackHead(fctname);
    }
    return bCached;
}


// =============================================================================
//
//  CloseSettingsFile()
//
static inline void popCheckStackHead(LPCSTR fctname)
{
    UNREFERENCED_PARAMETER(fctname); // NDEBUG mode
    if (s_iOpenStackDepth <= 0) {
        return;
    }
    --s_iOpenStackDepth;
    assert((s_iOpenStackDepth >= static_cast<int>(COUNTOF(s_OpenStackNames))) || (strcmp(fctname, s_OpenStackNames[s_iOpenStackDepth]) == 0));
}

bool CloseSettingsFile(LPCSTR fctname, bool bSaveSettings)
{
    UNREFERENCED_PARAMETER(fctname);

    if (!IsIniFileCached()) {
        assert(s_iOpenStackDepth == 0);
        return false;
    }
    assert(s_iOpenStackDepth > 0);
    popCheckStackHead(fctname);

    if (Globals.bCanSaveIniFile) {

        if (bSaveSettings) {
            s_bIFCReadOnly = false;
        }

        bool bSaved = false;
        if (s_iOpenStackDepth == 0) {
            if (!s_bIFCReadOnly) {
                bSaved = SaveIniFileCache(Paths.IniFile.c_str());
            }
            ResetIniFileCache();
        }
        return bSaved;
    }
    assert(s_iOpenStackDepth == 0);
    return false;
}



// =============================================================================
//
//  Manipulation of (cached) ini file
//
// =============================================================================


size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                      LPWSTR lpReturnedString, const size_t cchReturnedString)
{
    bool bHasMultiple = false;
    size_t const length = _CopyIniString(
        s_INI.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple),
        lpReturnedString, cchReturnedString, false);
    //assert(!bHasMultiple);
    return length;
}
// ============================================================================


size_t IniSectionGetStringNoQuotes(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                              LPWSTR lpReturnedString, const size_t cchReturnedString)
{
    bool bHasMultiple = false;
    size_t const length = _CopyIniString(
        s_INI.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple),
        lpReturnedString, cchReturnedString, true);
    //assert(!bHasMultiple);
    return length;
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

int IniSectionGetKeyCount(LPCWSTR lpSectionName)
{
    return s_INI.GetSectionSize(lpSectionName);
}
// ============================================================================

bool IniClearAllSections(LPCWSTR lpPrefix, bool bRemoveEmpty)
{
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


size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        LPWSTR lpReturnedString, size_t cchReturnedString)
{
    if (StrIsEmpty(iniPath)) {
        StringCchCopy(lpReturnedString, cchReturnedString, lpDefault);
        return StringCchLenW(lpReturnedString, cchReturnedString);
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireReadFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
        StringCchCopy(lpReturnedString, cchReturnedString, lpDefault);
        return StringCchLenW(lpReturnedString, cchReturnedString);
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;
        StringCchCopy(lpReturnedString, cchReturnedString, Ini.GetValue(lpSectionName, lpKeyName, lpDefault, &bHasMultiple));
        //assert(!bHasMultiple);
    } else {
        StringCchCopy(lpReturnedString, cchReturnedString, lpDefault);
    }
    return StringCchLenW(lpReturnedString, cchReturnedString);
}
// ============================================================================


bool IniFileSetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireWriteFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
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


long IniFileGetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault)
{
    if (StrIsEmpty(iniPath)) {
        return lDefault;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireReadFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
        return lDefault;
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    if (SI_Success(rc)) {
        bool bHasMultiple = false;
        int const iValue = Ini.GetLongValue(lpSectionName, lpKeyName, lDefault, &bHasMultiple);
        //assert(!bHasMultiple);
        return iValue;
    }
    return lDefault;
}
// ============================================================================


bool IniFileSetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lValue)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireWriteFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
        return false;
    }

    SI_Error rc = Ini.LoadFile(hFile);
    if (SI_Success(rc)) {
        Ini.SetLongValue(lpSectionName, lpKeyName, lValue, nullptr, false, !s_bUseMultiKey);
        rc = Ini.SaveFile(hFile, s_bWriteSIG);
    }
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc);
}
// ============================================================================


bool IniFileGetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault)
{
    if (StrIsEmpty(iniPath)) {
        return bDefault;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireReadFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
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


bool IniFileSetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireWriteFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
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


bool IniFileDelete(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireWriteFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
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


bool IniFileIterateSection(LPCWSTR iniPath, LPCWSTR lpSectionName, IterSectionFunc_t callBack)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = { 0 };
    HANDLE     hFile = AcquireReadFileLock(iniPath, ovrLpd);
    if (!IS_VALID_HANDLE(hFile)) {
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



// =============================================================================
//
//  AddFilePathToRecentDocs()
//
void AddFilePathToRecentDocs(LPCWSTR path)
{
    if (StrIsEmpty(path)) {
        return;
    }
    std::wstring canonical(path);
    if (Path_CanonicalizeText(canonical, nullptr) != ERROR_SUCCESS) {
        DiagLog(L"Recent documents: path preparation failed\n");
        return;
    }

    if (Flags.ShellUseSystemMRU) {
#if TRUE
        SHAddToRecentDocs(SHARD_PATHW, canonical.c_str());
#else
        (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_SPEED_OVER_MEMORY | COINIT_DISABLE_OLE1DDE);

        IShellItem* pShellItem = nullptr;
        HRESULT const hr = SHCreateItemFromParsingName(szFilePath, nullptr, IID_PPV_ARGS(&pShellItem));

        if (SUCCEEDED(hr)) {
            SHARDAPPIDINFO info;
            info.psi = pShellItem;
            info.pszAppID = Settings2.AppUserModelID;  // our AppID - see above
            SHAddToRecentDocs(SHARD_APPIDINFO, &info);
            pShellItem->Release();
        }
        CoUninitialize();
#endif
    }
}


#if 0
// =============================================================================
//
//  ClearDestinationsOnRecentDocs()
//
void ClearDestinationsOnRecentDocs()
{
    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_SPEED_OVER_MEMORY | COINIT_DISABLE_OLE1DDE);

    IApplicationDestinations* pDestinations = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ApplicationDestinations, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDestinations));

    if (SUCCEEDED(hr)) {
        hr = pDestinations->SetAppID(Settings2.AppUserModelID);
        if (SUCCEEDED(hr)) {
            pDestinations->RemoveAllDestinations();
        }
        pDestinations->Release();
    }
    CoUninitialize();
}
#endif


// True for an existing file and for a failed query: another INI must not replace one that may exist.
static bool _IniFileMayExist(LPCWSTR path)
{
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(path, &attributes);
    if (queried != ERROR_SUCCESS) {
        DiagLog(L"Settings: INI attribute query failed: %lu\n", queried);
        return true;
    }
    return IsExistingFile(attributes.dwFileAttributes);
}


// =============================================================================
//
//  _CheckAndSetIniFile()
//
// Stores the existing INI file for path in path: path itself (expanded, relative to the application),
// else its file name in %APPDATA%\Rizonesoft\Notepad3 or in the user's profile. Path stays unchanged
// when none exists or preparing a candidate fails.
static bool _CheckAndSetIniFile(std::wstring& path)
{
    std::wstring candidate(path);
    // A failed expansion or conversion reads as missing: the current directory is not the base.
    bool result = Path_ExpandEnvStringsText(candidate);
    if (result && Path_IsRelativePath(candidate.c_str())) {
        result = Path_AbsoluteFromAppText(candidate, false) == ERROR_SUCCESS;
    }
    result = result && _IniFileMayExist(candidate.c_str());

    // ---  Alternate Search Paths  ---

    LPCWSTR const wchMore = !path.empty() ? Path_FindFileNamePath(path.c_str()) : SAPPNAME L".ini";

    if (!result) {
        // Application Data (%APPDATA%)
        std::wstring appdata;
        if (Path_GetKnownFolderText(FOLDERID_RoamingAppData, appdata) == ERROR_SUCCESS) {
            Path_AppendText(appdata, L"Rizonesoft");
            Path_AppendText(appdata, L"Notepad3");
            Path_AppendText(appdata, wchMore);
            if (_IniFileMayExist(appdata.c_str())) {
                candidate.swap(appdata);
                result = true;
            }
        }
    }

    if (!result) {
        // Home (%HOMEPATH%) user's profile dir
        std::wstring profile;
        if (Path_GetKnownFolderText(FOLDERID_Profile, profile) == ERROR_SUCCESS) {
            Path_AppendText(profile, wchMore);
            if (_IniFileMayExist(profile.c_str())) {
                candidate.swap(profile);
                result = true;
            }
        }
    }

    if (result) {
        path.swap(candidate);
    }
    return result;
}
// ============================================================================


static bool _PrepareDefaultDirectory(std::wstring& target, LPCWSTR source, LPCWSTR key,
                                     bool trimQuotes, bool canonicalize, bool keepEmpty)
{
    bool prepared = false;
    size_t length = 0;
    if (source && SUCCEEDED(StringCchLengthW(source, PATHLONG_MAX_CCH, &length))) {
        std::wstring value(source, length);
        if (trimQuotes && !value.empty()) {
            StrTrimW(value.data(), L"\"'");
            value.resize(wcslen(value.c_str()));
        }
        if (value.empty()) {
            if (!keepEmpty) { target.clear(); }
            prepared = true;
        }
        else if (canonicalize) {
            if (Path_CanonicalizeText(value, Paths.ModuleDirectory.c_str()) == ERROR_SUCCESS && value.size() < PATHLONG_MAX_CCH) {
                target.swap(value);
                prepared = true;
            }
        }
        else if (Path_ExpandToolSetting(value) == ERROR_SUCCESS && value.size() < PATHLONG_MAX_CCH) {
            target.swap(value);
            prepared = true;
        }
    }
    if (!prepared) { DiagLog(L"Settings: unable to prepare %s\n", key); }
    return prepared;
}

static void _LoadRedirectDefaultDirectory(LPCWSTR ini)
{
    std::wstring buffer(PATHLONG_MAX_CCH + 1, L'\0');
    size_t const length = IniFileGetString(ini, Constants.Settings2_Section, L"DefaultDirectory",
                                           L"", buffer.data(), buffer.size());
    if (length >= PATHLONG_MAX_CCH) {
        DiagLog(L"Settings: unable to prepare DefaultDirectory\n");
    }
    else if (length) {
        _PrepareDefaultDirectory(Settings2.DefaultDirectory, buffer.c_str(), L"DefaultDirectory", false, false, true);
    }
}

static void _SetIniFileFallback(LPCWSTR path)
{
    Paths.IniFileDefault.assign(path);
}

static DWORD _ReadIniRedirect(LPCWSTR ini, LPCWSTR section, LPCWSTR key, std::wstring& value)
{
    std::wstring buffer(PATHLONG_MAX_CCH + 1, L'\0');
    size_t const length = IniFileGetString(ini, section, key, L"", buffer.data(), buffer.size());
    if (length >= PATHLONG_MAX_CCH) { return ERROR_INSUFFICIENT_BUFFER; }
    buffer.resize(length);
    value.swap(buffer);
    return ERROR_SUCCESS;
}

static bool _HandleIniFileRedirect(LPCWSTR lpszSecName, LPCWSTR lpszKeyName, std::wstring& path, int maxDepth)
{
    bool result = false;
    for (int depth = 0; depth < maxDepth; ++depth) {
        if (!_IniFileMayExist(path.c_str())) {
            break;
        }

        // pick up DefaultDirectory from each redirecting INI (later files override earlier ones)
        _LoadRedirectDefaultDirectory(path.c_str());

        std::wstring redirect;
        if (_ReadIniRedirect(path.c_str(), lpszSecName, lpszKeyName, redirect) != ERROR_SUCCESS) {
            DiagLog(L"Settings: unable to prepare INI redirect\n");
            break;
        }
        if (redirect.empty()) {
            break;  // no redirect entry found, stop chaining
        }
        if (_CheckAndSetIniFile(redirect)) {
            // Redirect target exists — use it
            path.swap(redirect);
        }
        else {
            // Redirect target doesn't exist — try to create it
            // (admin explicitly configured this redirect)
            if (!Path_ExpandEnvStringsText(redirect) ||
                (Path_IsRelativePath(redirect.c_str()) && Path_AbsoluteFromAppText(redirect, false) != ERROR_SUCCESS)) {
                DiagLog(L"Settings: unable to prepare INI redirect\n");
                break;
            }
            if (CreateIniFile(redirect.c_str(), nullptr)) {
                path.swap(redirect);
            } else {
                // Creation failed — retain the target as a fallback.
                _SetIniFileFallback(redirect.c_str());
                (void)Path_CanonicalizeText(path, Paths.ModuleDirectory.c_str());
            }
        }
        result = true;
    }
    return result;
}
// =============================================================================


bool FindIniFile()
{
    bool bFound = false;

    SetEnvironmentVariableW(NOTEPAD3_MODULE_DIR_ENV_VAR, Paths.ModuleDirectory.c_str());

    if (Globals.CmdLnFlag_NoIniFile) {
        return false;
    }
    std::wstring ini(Paths.IniFile);
    if (!ini.empty()) {
        (void)Path_CanonicalizeText(ini, Paths.ModuleDirectory.c_str());
        bFound = _CheckAndSetIniFile(ini);
    } else {
        // Notepad3.ini; _InitializeStartupDirectories() ends startup without a module path
        if (!Path_GetModuleFilePathText(ini)) {
            return false;
        }
        Path_RenameExtensionText(ini, L".ini");
        std::wstring const defaultIni(ini);
        bFound = _CheckAndSetIniFile(ini);

        if (!bFound && Path_GetAppDirectoryText(ini)) {
            Path_AppendText(ini, _W(SAPPNAME) L".ini");
            bFound = _CheckAndSetIniFile(ini);
        }

        if (bFound) {
            // allow up to two redirections: administrator -> user -> custom
            if (_HandleIniFileRedirect(_W(SAPPNAME), _W(SAPPNAME) L".ini", ini, 2)) {
                bFound = _CheckAndSetIniFile(ini);
            }

        } else { // force default name

            ini = defaultIni;
        }
    }

    Path_NormalizeText(ini, Paths.ModuleDirectory.c_str(), true, false, Settings.ResolveToUNCPaths);
    Paths.IniFile.swap(ini);
    return bFound;
}
// =============================================================================


bool TestIniFile()
{
    if (Globals.CmdLnFlag_NoIniFile) {
        Paths.IniFileDefault.clear();
        Paths.IniFile.clear();
        return false;
    }
    std::wstring ini(Paths.IniFile);
    Path_NormalizeText(ini, Paths.ModuleDirectory.c_str(), true, false, Settings.ResolveToUNCPaths);

    if (!_IniFileMayExist(ini.c_str())) {
        _SetIniFileFallback(ini.c_str());
        Paths.IniFile.clear();
        return false;
    }
    Paths.IniFile.swap(ini);
    return true;
}
// =============================================================================


bool CreateIniFile(LPCWSTR iniPath, DWORD* pdwFileSize_out)
{
    if (StrIsEmpty(iniPath)) {
        return false;
    }
    if (pdwFileSize_out) { *pdwFileSize_out = 0UL; }

    HRESULT hr = S_OK;
    std::wstring const directory(Path_DirectoryViewText(iniPath));
    if (!directory.empty()) {
        // create all intermediate directories - fixes #5075
        hr = Path_CreateDirectoryExPath(directory.c_str());
    }
    if (FAILED(hr) && (hr != HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))) {
        return false;
    }

    DWORD dwFileSize = 0UL;

    // A failed query must not reach CREATE_ALWAYS, which would truncate an existing INI.
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(iniPath, &attributes);
    if (queried != ERROR_SUCCESS) {
        WCHAR fileName[MAX_PATH_EXPLICIT] = { L'\0' };
        Path_GetDisplayNamePath(fileName, COUNTOF(fileName), iniPath, nullptr, true);
        _ReportIniFileError(L"CreateIniFile", fileName, L"FAILED TO QUERY INI FILE!", queried);
        return false;
    }
    if (!IsExistingFile(attributes.dwFileAttributes)) {
        HANDLE hFile = Path_CreateFilePath(iniPath,
                                           GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

        if (IS_VALID_HANDLE(hFile)) {
            CloseHandle(hFile); // done
        } else {
            DWORD const error = GetLastError();
            WCHAR fileName[MAX_PATH_EXPLICIT] = { L'\0' };
            Path_GetDisplayNamePath(fileName, COUNTOF(fileName), iniPath, nullptr, true);
            _ReportIniFileError(L"CreateIniFile", fileName, L"FAILED TO CREATE INITIAL INI FILE!", error);
            return false;
        }
    } else {
        HANDLE hFile = Path_CreateFilePath(iniPath,
                                           GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

        if (IS_VALID_HANDLE(hFile)) {
            DWORD dwFSHigh = 0UL;
            dwFileSize = GetFileSize(hFile, &dwFSHigh);
            CloseHandle(hFile);
        } else {
            DWORD const error = GetLastError();
            WCHAR fileName[MAX_PATH_EXPLICIT] = { L'\0' };
            Path_GetDisplayNamePath(fileName, COUNTOF(fileName), iniPath, nullptr, true);
            _ReportIniFileError(L"CreateIniFile", fileName, L"FAILED TO READ FILESIZE!", error);
            dwFileSize = INVALID_FILE_SIZE;
        }
    }
    if (pdwFileSize_out) {
        *pdwFileSize_out = dwFileSize;
    }

    return CanAccessPath(iniPath, GENERIC_WRITE);
}
// =============================================================================


// =============================================================================
//
//  LoadSettings()
//
static bool _LoadToolSetting(std::wstring& target, LPCWSTR section, LPCWSTR key)
{
    LPCWSTR const source = s_INI.GetValue(section, key, L"");
    size_t length = 0;
    if (!source || FAILED(StringCchLengthW(source, PATHLONG_MAX_CCH, &length))) {
        DiagLog(L"Settings: unable to prepare %s\n", key);
        return false;
    }
    std::wstring value(source, length);
    std::wstring trimmed(value);
    if (!trimmed.empty()) {
        StrTrimW(trimmed.data(), L"\"'");
        trimmed.resize(wcslen(trimmed.c_str()));
    }
    // a quoted program followed by switches keeps its quotes; its users split it with ExtractFirstArgument
    bool const hasSwitches = trimmed.find(L'"') != std::wstring::npos;
    if (!hasSwitches) { value.swap(trimmed); }
    DWORD const error = hasSwitches ? Path_ExpandCommandLine(value) : Path_ExpandToolSetting(value);
    if (error != ERROR_SUCCESS || value.size() >= PATHLONG_MAX_CCH) {
        DiagLog(L"Settings: unable to prepare %s\n", key);
        return false;
    }
    target.swap(value);
    return true;
}

static bool _LoadDirectorySetting(std::wstring& target, std::wstring& defaultTarget,
                                  REFKNOWNFOLDERID folder, LPCWSTR fallback,
                                  LPCWSTR section, LPCWSTR key)
{
    std::wstring defaultValue;
    DWORD const error = Path_GetKnownFolderText(folder, defaultValue);
    if (error != ERROR_SUCCESS) {
        if (error == ERROR_OUTOFMEMORY || error == ERROR_INSUFFICIENT_BUFFER || !fallback || !*fallback) {
            DiagLog(L"Settings: unable to prepare %s\n", key);
            return false;
        }
        std::wstring value(fallback);
        target.swap(value);
        return true;
    }

    LPCWSTR const source = s_INI.GetValue(section, key, defaultValue.c_str());
    size_t length = 0;
    if (!source || FAILED(StringCchLengthW(source, PATHLONG_MAX_CCH, &length))) {
        DiagLog(L"Settings: unable to prepare %s\n", key);
        return false;
    }
    std::wstring value(source, length);
    if (!value.empty()) {
        StrTrimW(value.data(), L"\"'");
        value.resize(wcslen(value.c_str()));
    }
    if (!value.empty() && Path_AbsoluteFromAppText(value, true) != ERROR_SUCCESS) {
        DiagLog(L"Settings: unable to prepare %s\n", key);
        return false;
    }
    defaultTarget.swap(defaultValue);
    target.swap(value);
    return true;
}

static bool s_bPrintColorModeInIni = false;

// Call after the dark-mode probe: IsSettingDarkMode() is false before it.
void ApplyPrintColorModeDefault()
{
    Defaults.PrintColorMode = IsSettingDarkMode() ? SC_PRINT_INVERTLIGHT : SC_PRINT_COLOURONWHITE;
    if (!s_bPrintColorModeInIni) {
        Settings.PrintColorMode = Defaults.PrintColorMode;
    }
}

void LoadSettings()
{
    WCHAR tchKeyName[MIDSZ_BUFFER] = { L'\0' };

    std::wstring pathBuffer(PATHLONG_MAX_CCH, L'\0');
    wchar_t* const pPathBuffer = pathBuffer.data();

    bool bDirtyFlag = false; // do we have to save the file on done

    OpenSettingsFile(__func__);

    // --------------------------------------------------------------------------
    const WCHAR* const IniSecSettings = Constants.Settings_Section;
    const WCHAR* const IniSecSettings2 = Constants.Settings2_Section;
    // --------------------------------------------------------------------------

    // prerequisites - assume current version if SettingsVersion is not defined
    Globals.iCfgVersionRead = IniSectionGetInt(IniSecSettings, L"SettingsVersion", CFG_VER_CURRENT);

    Defaults.SaveSettings = !Paths.IniFile.empty();
    Settings.SaveSettings = Defaults.SaveSettings && IniSectionGetBool(IniSecSettings, L"SaveSettings", Defaults.SaveSettings);

    // ---  first set "hard coded" .ini-Settings  ---

    Flags.bDevDebugMode = IniSectionGetBool(IniSecSettings2, L"DevDebugMode", DefaultFlags.bDevDebugMode);
    Flags.bStickyWindowPosition = IniSectionGetBool(IniSecSettings2, L"StickyWindowPosition", DefaultFlags.bStickyWindowPosition);

    if (Globals.CmdLnFlag_ReuseWindow == 0) {
        Flags.bReuseWindow = IniSectionGetBool(IniSecSettings2, L"ReuseWindow", DefaultFlags.bReuseWindow);
    }
    else {
        Flags.bReuseWindow = (Globals.CmdLnFlag_ReuseWindow == 2);
    }

    if (Globals.CmdLnFlag_SingleFileInstance == 0) {
        Flags.bSingleFileInstance = IniSectionGetBool(IniSecSettings2, L"SingleFileInstance", DefaultFlags.bSingleFileInstance);
    }
    else {
        Flags.bSingleFileInstance = (Globals.CmdLnFlag_SingleFileInstance == 2);
    }

    if (Globals.CmdLnFlag_MultiFileArg == 0) {
        Flags.MultiFileArg = IniSectionGetBool(IniSecSettings2, L"MultiFileArg", DefaultFlags.MultiFileArg);
    }
    else {
        Flags.MultiFileArg = (Globals.CmdLnFlag_MultiFileArg == 2);
    }

    if (Globals.CmdLnFlag_ShellUseSystemMRU == 0) {
        Flags.ShellUseSystemMRU = IniSectionGetBool(IniSecSettings2, L"ShellUseSystemMRU", DefaultFlags.ShellUseSystemMRU);
    }
    else {
        Flags.ShellUseSystemMRU = (Globals.CmdLnFlag_ShellUseSystemMRU == 2);
    }

    Flags.RelativeFileMRU = IniSectionGetBool(IniSecSettings2, L"RelativeFileMRU", DefaultFlags.RelativeFileMRU);
    Flags.PortableMyDocs = IniSectionGetBool(IniSecSettings2, L"PortableMyDocs", DefaultFlags.PortableMyDocs);
    Flags.NoFadeHidden = IniSectionGetBool(IniSecSettings2, L"NoFadeHidden", DefaultFlags.NoFadeHidden);

    Flags.ToolbarLook = IniSectionGetInt(IniSecSettings2, L"ToolbarLook", DefaultFlags.ToolbarLook);
    Flags.ToolbarLook = std::clamp<int>(Flags.ToolbarLook, 0, 2);

    Flags.SimpleIndentGuides = IniSectionGetBool(IniSecSettings2, L"SimpleIndentGuides", DefaultFlags.SimpleIndentGuides);
    Flags.NoHTMLGuess = IniSectionGetBool(IniSecSettings2, L"NoHTMLGuess", DefaultFlags.NoHTMLGuess);
    Flags.NoCGIGuess = IniSectionGetBool(IniSecSettings2, L"NoCGIGuess", DefaultFlags.NoCGIGuess);
    Flags.NoFileVariables = IniSectionGetBool(IniSecSettings2, L"NoFileVariables", DefaultFlags.NoFileVariables);
    
    Flags.SaveBlankNewFile = IniSectionGetBool(IniSecSettings2, L"SaveBlankNewFile", DefaultFlags.SaveBlankNewFile);

    Flags.PrintFileAndLeave = Globals.CmdLnFlag_PrintFileAndLeave;

    // --------------------------------------------------------------------------

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)

    Default_PreferredLanguageLocaleName[0] = L'\0';
    GetUserPreferredLanguage(Default_PreferredLanguageLocaleName, LOCALE_NAME_MAX_LENGTH);

    IniSectionGetStringNoQuotes(IniSecSettings2, L"PreferredLanguageLocaleName", Default_PreferredLanguageLocaleName,
        Settings2.PreferredLanguageLocaleName, COUNTOF(Settings2.PreferredLanguageLocaleName));
#endif

    // --------------------------------------------------------------------------

    IniSectionGetStringNoQuotes(IniSecSettings2, L"DefaultExtension", L"txt",
        Settings2.DefaultExtension, COUNTOF(Settings2.DefaultExtension));
    StrTrim(Settings2.DefaultExtension, L" \t.");

    _PrepareDefaultDirectory(Settings2.DefaultDirectory,
                             s_INI.GetValue(IniSecSettings2, L"DefaultDirectory", L""),
                             L"DefaultDirectory", true, false, true);

    IniSectionGetStringNoQuotes(IniSecSettings2, L"FileDlgFilters", L"", pPathBuffer, XHUGE_BUFFER);
    if (StrIsNotEmpty(pPathBuffer)) {
        Settings2.FileDlgFilters.assign(pPathBuffer);
    }

    // handle deprecated (typo) key 'FileCheckInverval'
    constexpr const LONG64 NOTSETFCI = -111LL;
    constexpr const LONG64 defaultFCI = 2000LL;
    constexpr const WCHAR* deprecatedKeyART = L"AutoReloadTimeout";
    constexpr const WCHAR* deprecatedKeyFCI = L"FileCheckInverval";
    constexpr const WCHAR* correctKeyFCI = L"FileCheckInterval";

    LONG64 const autoReload = IniSectionGetLongLong(IniSecSettings2, deprecatedKeyART, NOTSETFCI); // deprecated
    if (autoReload != NOTSETFCI) {
        IniSectionDelete(IniSecSettings2, deprecatedKeyART, true); // deprecated
        bDirtyFlag = true;
    }
    LONG64 const dfci = IniSectionGetLongLong(IniSecSettings2, deprecatedKeyFCI, NOTSETFCI); // get deprecated typo setting
    if (dfci != NOTSETFCI) {
        IniSectionDelete(IniSecSettings2, deprecatedKeyFCI, true); // deprecated wrong (typo) name
        bDirtyFlag = true;
    }
    LONG64 const adpDefaultFCI = (std::max<long long>(autoReload, dfci) == NOTSETFCI) ? defaultFCI : 
        std::clamp<long long>(std::max<long long>(autoReload, dfci), MIN_FC_POLL_INTERVAL, MAX_FC_POLL_INTERVAL);

    Settings2.FileCheckInterval = std::clamp<long long>(IniSectionGetLongLong(IniSecSettings2, correctKeyFCI, adpDefaultFCI), MIN_FC_POLL_INTERVAL, MAX_FC_POLL_INTERVAL);

    if (Settings2.FileCheckInterval == defaultFCI) {
        IniSectionDelete(IniSecSettings2, correctKeyFCI, true); // is default
        bDirtyFlag = true;
    }
    else if (Settings2.FileCheckInterval == adpDefaultFCI) {
        IniSectionSetLongLong(IniSecSettings2, correctKeyFCI, adpDefaultFCI);
        bDirtyFlag = true;
    }
    
    FileWatching.FileCheckInterval = Settings2.FileCheckInterval;

    Settings2.FileWatchingMethod = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"FileWatchingMethod", 0), 0, 2);

    IniSectionGetString(IniSecSettings2, L"FileChangedIndicator", L"[@]", Settings2.FileChangedIndicator, COUNTOF(Settings2.FileChangedIndicator));

    IniSectionGetString(IniSecSettings2, L"FileDeletedIndicator", L"[X]", Settings2.FileDeletedIndicator, COUNTOF(Settings2.FileDeletedIndicator));

    IniSectionGetString(IniSecSettings2, L"FileReadOnlyIndicator", L"(RO)", Settings2.FileReadOnlyIndicator, COUNTOF(Settings2.FileReadOnlyIndicator));

    IniSectionGetString(IniSecSettings2, L"DocViewOnlyIndicator", L"(VO)", Settings2.DocViewOnlyIndicator, COUNTOF(Settings2.DocViewOnlyIndicator));

    Settings2.UndoTransactionTimeout = std::clamp<unsigned long>(IniSectionGetInt(IniSecSettings2, L"UndoTransactionTimeout", 0UL), 0UL, 86400000UL);

    // Settings2 SciDirectWriteTech deprecated
    Defaults.RenderingTechnology = IniSectionGetInt(IniSecSettings2, L"SciDirectWriteTech", -111);
    if (Defaults.RenderingTechnology != -111) {
        if (Settings.SaveSettings) {
            // cleanup
            IniSectionDelete(IniSecSettings2, L"SciDirectWriteTech", false); // old deprecated
            bDirtyFlag = true;
        }
        Defaults.RenderingTechnology = std::clamp<int>(Defaults.RenderingTechnology, SC_TECHNOLOGY_DEFAULT, SC_TECHNOLOGY_DIRECTWRITEDC);
    }
    else {
#if defined(_M_ARM64)
        // ARM64: use DirectWriteRetain to preserve back buffer between frames,
        // avoiding flicker with Qualcomm Adreno GPUs and Win11 25H2 DWM compositor
        Defaults.RenderingTechnology = SC_TECHNOLOGY_DIRECTWRITERETAIN;
#else
        Defaults.RenderingTechnology = SC_TECHNOLOGY_DIRECTWRITE; // new default DirectWrite (D2D)
#endif
    }

    // Settings2 EnableBidirectionalSupport deprecated
    Defaults.Bidirectional = IniSectionGetInt(IniSecSettings2, L"EnableBidirectionalSupport", -111);
    if ((Defaults.Bidirectional != -111) && Settings.SaveSettings) {
        // cleanup
        IniSectionDelete(IniSecSettings2, L"EnableBidirectionalSupport", false);
        bDirtyFlag = true;
    }
    Defaults.Bidirectional = (std::clamp<int>(Defaults.Bidirectional, SC_BIDIRECTIONAL_DISABLED, SC_BIDIRECTIONAL_R2L) > 0) ? SC_BIDIRECTIONAL_R2L : SC_BIDIRECTIONAL_DISABLED;

    Settings2.IMEInteraction = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"IMEInteraction", -1), -1, SC_IME_INLINE);
    // Korean IME use inline mode by default
    if (Settings2.IMEInteraction == -1) { // auto detection once
        // ScintillaWin::KoreanIME()
        int const codePage = Scintilla_InputCodePage();
        Settings2.IMEInteraction = ((codePage == 949 || codePage == 1361) ? SC_IME_INLINE : SC_IME_WINDOWED);
    }

    Settings2.LaunchInstanceWndPosOffset = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"LaunchInstanceWndPosOffset", 28), -10000, 10000);
    Settings2.LaunchInstanceFullVisible = IniSectionGetBool(IniSecSettings2, L"LaunchInstanceFullVisible", true);
    Settings2.MaxFileDropInstances = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"MaxFileDropInstances", 20), -1, 100);
    if (Settings2.MaxFileDropInstances < 0) {
        Settings2.MaxFileDropInstances = INT_MAX;
    }

    Settings2.SciFontQuality = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"SciFontQuality", SC_EFF_QUALITY_LCD_OPTIMIZED), SC_EFF_QUALITY_DEFAULT, SC_EFF_QUALITY_LCD_OPTIMIZED);

    Settings2.UpdateDelayMarkAllOccurrences = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"UpdateDelayMarkAllOccurrences", USER_TIMER_MINIMUM << 2), (USER_TIMER_MINIMUM << 1), 10000);

    Settings2.DenyVirtualSpaceAccess = IniSectionGetBool(IniSecSettings2, L"DenyVirtualSpaceAccess", false);

    Settings2.UseOldStyleBraceMatching = IniSectionGetBool(IniSecSettings2, L"UseOldStyleBraceMatching", false);

    Settings2.CurrentLineHorizontalSlop = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"CurrentLineHorizontalSlop", 40), 0, 240);

    Settings2.CurrentLineVerticalSlop = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"CurrentLineVerticalSlop", 5), 0, 100);

    Settings2.NoCopyLineOnEmptySelection = IniSectionGetBool(IniSecSettings2, L"NoCopyLineOnEmptySelection", false);

    Settings2.NoCutLineOnEmptySelection = IniSectionGetBool(IniSecSettings2, L"NoCutLineOnEmptySelection", false);

    Settings2.SubWrappedLineSelectOnMarginClick = IniSectionGetBool(IniSecSettings2, L"SubWrappedLineSelectOnMarginClick", false);

    Settings2.DiscardOnClosingUntitledPasteBoard = IniSectionGetBool(IniSecSettings2, L"DiscardOnClosingUntitledPasteBoard", false);
    if (!Settings2.DiscardOnClosingUntitledPasteBoard) {
        // Drop any stale opt-out so re-enabling the feature later starts with a fresh prompt.
        // Use the cache-aware IniSectionDelete (not IniFileDelete) — LoadSettings runs inside
        // an OpenSettingsFile/CloseSettingsFile bracket that flushes the cache back at the end;
        // a direct file write here would be overwritten. Mark dirty so the flush happens.
        IniSectionDelete(Constants.SectionSuppressedMessages, Constants.SuppressKey.MsgDiscardUntitled, false);
        bDirtyFlag = true;
    }

    int const iAnsiCPBonusSet = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"LocaleAnsiCodePageAnalysisBonus", 20), 0, 100);
    Settings2.LocaleAnsiCodePageAnalysisBonus = static_cast<float>(iAnsiCPBonusSet) / 100.0f;

    Settings2.UchardetLanguageFilter = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"UchardetLanguageFilter", 0x1F), 0, 0x1F);

    Settings2.FileLoadWarningMB = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"FileLoadWarningMB", 4), 0, 2048);
    Settings2.FileVarScanBytes = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"FileVarScanBytes", LARGE_BUFFER), MIDSZ_BUFFER, XHUGE_BUFFER);

    Settings2.OpacityLevel = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"OpacityLevel", 75), 10, 100);

    Settings2.FindReplaceOpacityLevel = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"FindReplaceOpacityLevel", 50), 10, 100);

    _LoadToolSetting(Settings2.FileBrowserPath, IniSecSettings2, L"filebrowser.exe");
    _LoadToolSetting(Settings2.GrepWinPath, IniSecSettings2, L"grepWin.exe");
    _LoadToolSetting(Settings2.AdministrationTool, IniSecSettings2, L"AdministrationTool.exe");

    if (StrIsEmpty(Settings2.AppUserModelID)) { // set via CmdLine ?
        IniSectionGetString(IniSecSettings2, L"ShellAppUserModelID", _W("Rizonesoft." SAPPNAME), Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID));
    }
    IniSectionGetString(IniSecSettings2, L"ExtendedWhiteSpaceChars", L"",
        Settings2.ExtendedWhiteSpaceChars, COUNTOF(Settings2.ExtendedWhiteSpaceChars));

    IniSectionGetString(IniSecSettings2, L"AutoCompleteWordCharSet", L"", Settings2.AutoCompleteWordCharSet, COUNTOF(Settings2.AutoCompleteWordCharSet));

    IniSectionGetString(IniSecSettings2, L"AutoCompleteFillUpChars", L"", Settings2.AutoCompleteFillUpChars, COUNTOF(Settings2.AutoCompleteFillUpChars));

    IniSectionGetString(IniSecSettings2, L"LineCommentPostfixStrg", L"", Settings2.LineCommentPostfixStrg, COUNTOF(Settings2.LineCommentPostfixStrg));
    StrTrim(Settings2.LineCommentPostfixStrg, L"\"'");

    IniSectionGetStringNoQuotes(IniSecSettings2, L"DateTimeFormat", L"", Settings2.DateTimeFormat, COUNTOF(Settings2.DateTimeFormat));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"DateTimeLongFormat", L"", Settings2.DateTimeLongFormat, COUNTOF(Settings2.DateTimeLongFormat));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"TimeStampRegEx", L"\\$Date:[^\\$]+\\$", Settings2.TimeStampRegEx, COUNTOF(Settings2.TimeStampRegEx));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"TimeStampFormat", L"$Date: %s $", Settings2.TimeStampFormat, COUNTOF(Settings2.TimeStampFormat));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTemplate1", L"https://google.com/search?q=%s", pPathBuffer, PATHLONG_MAX_CCH);
    Settings2.WebTemplate1.assign(pPathBuffer);
    //~GetMenuStringW(Globals.hCtxMenu, CMD_WEBACTION1, WebTmpl1MenuName, COUNTOF(WebTmpl1MenuName), MF_BYCOMMAND))
    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTmpl1MenuName", L"", Settings2.WebTmpl1MenuName, COUNTOF(Settings2.WebTmpl1MenuName));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTemplate2", L"https://en.wikipedia.org/w/index.php?search=%s", pPathBuffer, PATHLONG_MAX_CCH);
    Settings2.WebTemplate2.assign(pPathBuffer);
    //~GetMenuStringW(Globals.hMainMenu, CMD_WEBACTION2, WebTmpl2MenuName, COUNTOF(WebTmpl2MenuName), MF_BYCOMMAND))
    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTmpl2MenuName", L"", Settings2.WebTmpl2MenuName, COUNTOF(Settings2.WebTmpl2MenuName));

    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTemplate3", L"${FILE_URL}", pPathBuffer, PATHLONG_MAX_CCH);
    Settings2.WebTemplate3.assign(pPathBuffer);
    IniSectionGetStringNoQuotes(IniSecSettings2, L"WebTmpl3MenuName", L"", Settings2.WebTmpl3MenuName, COUNTOF(Settings2.WebTmpl3MenuName));

    Settings2.LexerSQLNumberSignAsComment = IniSectionGetBool(IniSecSettings2, L"LexerSQLNumberSignAsComment", true);

    Settings2.AtomicFileSave = IniSectionGetBool(IniSecSettings2, L"AtomicFileSave", true);

    Settings2.ExitOnESCSkipLevel = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"ExitOnESCSkipLevel", Default_ExitOnESCSkipLevel), 0, 2);

    Settings2.ZoomTooltipTimeout = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"ZoomTooltipTimeout", 3200), 0, 10000);

    Settings2.ZoomTooltipPosition = IniSectionGetInt(IniSecSettings2, L"ZoomTooltipPosition", ZOOM_TOOLTIP_UPPER_LEFT);
    if (Settings2.ZoomTooltipPosition < ZOOM_TOOLTIP_UPPER_LEFT || Settings2.ZoomTooltipPosition > ZOOM_TOOLTIP_MOUSE) {
        Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_UPPER_LEFT;
    }

    Settings2.WrapAroundTooltipTimeout = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"WrapAroundTooltipTimeout", 2000), 0, 10000);

    Settings2.LargeIconScalePrecent = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"LargeIconScalePrecent", 150), 100, 1000);

    IniSectionGetStringNoQuotes(IniSecSettings2, L"HyperlinkShellExURLWithApp", L"", pPathBuffer, PATHLONG_MAX_CCH);
    Settings2.HyperlinkShellExURLWithApp.assign(pPathBuffer);
    IniSectionGetStringNoQuotes(IniSecSettings2, L"HyperlinkShellExURLCmdLnArgs", URLPLACEHLDR, pPathBuffer, PATHLONG_MAX_CCH);
    Settings2.HyperlinkShellExURLCmdLnArgs.assign(pPathBuffer);

    constexpr const WCHAR* const allowedVerbs[] = { L"edit", L"explore", L"find", L"open", L"print", L"properties", L"runas" };
    Settings2.HyperlinkFileProtocolVerb[0] = L'\0';
    IniSectionGetStringNoQuotes(IniSecSettings2, L"HyperlinkFileProtocolVerb", L"", tchKeyName, COUNTOF(tchKeyName));
    for (auto allowedVerb : allowedVerbs) {
        if (StrStr(tchKeyName, allowedVerb)) {
            StringCchCopy(Settings2.HyperlinkFileProtocolVerb, COUNTOF(Settings2.HyperlinkFileProtocolVerb), tchKeyName);
            break;
        }
    }

    IniSectionGetString(IniSecSettings2, L"CopyMultiSelectionSeparator", L"\x01",
        Settings2.CopyMultiSelectionSeparator, COUNTOF(Settings2.CopyMultiSelectionSeparator));
    if (Settings2.CopyMultiSelectionSeparator[0] != L'\x01') {
        UnSlashW(Settings2.CopyMultiSelectionSeparator, Encoding_SciCP);  // interpret \n, \t, \xHH, etc.
    }

    IniSectionGetString(IniSecSettings2, L"PasteBoardSeparator", L"\x01",
        Settings2.PasteBoardSeparator, COUNTOF(Settings2.PasteBoardSeparator));
    if (Settings2.PasteBoardSeparator[0] != L'\x01') {
        UnSlashW(Settings2.PasteBoardSeparator, Encoding_SciCP);  // interpret \n, \t, \xHH, etc.
    }
    Settings2.PasteBoardDebounceMs = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"PasteBoardDebounceMs", 200), 0, 5000);
    Settings2.PasteBoardAddTimestamp = IniSectionGetBool(IniSecSettings2, L"PasteBoardAddTimestamp", false);
    Settings2.PasteBoardInitialShowMs = std::clamp<int>(IniSectionGetInt(IniSecSettings2, L"PasteBoardInitialShowMs", 1500), 500, 5000);

    for (size_t i = 0; i < COUNTOF(Settings2.CodeFontPrefPrioList); ++i) {
        if (i < COUNTOF(g_CodeFontPrioList))
            Settings2.CodeFontPrefPrioList[i] = g_CodeFontPrioList[i];
        else
            Settings2.CodeFontPrefPrioList[i] = nullptr;
    }
    if (IniSectionGetStringNoQuotes(IniSecSettings2, L"CodeFontPrefPrioList", L"", CodeFontPrioListStrgBuf, COUNTOF(CodeFontPrioListStrgBuf))) {
        // split string and assign pointer array
        WCHAR* p = &CodeFontPrioListStrgBuf[0];
        size_t i = 0;
        while (p && *p && (i < COUNTOF(Settings2.CodeFontPrefPrioList))) {
            Settings2.CodeFontPrefPrioList[i] = p;
            while (p && *p) {
                if (*p == L',') { *p = L'\0'; ++p; break; }
                ++p;
            }
            ++i;
        }
    }

    for (size_t i = 0; i < COUNTOF(Settings2.TextFontPrefPrioList); ++i) {
        if (i < COUNTOF(g_TextFontPrioList))
            Settings2.TextFontPrefPrioList[i] = g_TextFontPrioList[i];
        else
            Settings2.TextFontPrefPrioList[i] = nullptr;
    }
    if (IniSectionGetStringNoQuotes(IniSecSettings2, L"TextFontPrefPrioList", L"", TextFontPrioListStrgBuf, COUNTOF(TextFontPrioListStrgBuf))) {
        // split string and assign pointer array
        WCHAR* p = &TextFontPrioListStrgBuf[0];
        size_t i = 0;
        while (p && *p && (i < COUNTOF(Settings2.TextFontPrefPrioList))) {
            Settings2.TextFontPrefPrioList[i] = p;
            while (p && *p) {
                if (*p == L',') { *p = L'\0'; ++p; break; }
                ++p;
            }
            ++i;
        }
    }

#ifdef D_NP3_WIN10_DARK_MODE

    unsigned int iValue = 0;
    WCHAR color[32] = { L'\0' };

    StringCchPrintf(color, COUNTOF(color), L"%#08x", rgbDarkBkgColorRef);
    IniSectionGetStringNoQuotes(IniSecSettings2, L"DarkModeBkgColor", color, tchKeyName, COUNTOF(tchKeyName));
    if (swscanf_s(tchKeyName, L"%x", &iValue) == 1) {
        Settings2.DarkModeBkgColor = RGB((iValue & 0xFF0000) >> 16, (iValue & 0xFF00) >> 8, iValue & 0xFF);
    } else {
        Settings2.DarkModeBkgColor = rgbDarkBkgColorRef;
    }

    if (Globals.hbrDarkModeBkgBrush) {
        DeleteObject(Globals.hbrDarkModeBkgBrush);
    }
    if (Globals.hbrDarkModeBtnFcBrush) {
        DeleteObject(Globals.hbrDarkModeBtnFcBrush);
    }
    Globals.hbrDarkModeBkgBrush = CreateSolidBrush(Settings2.DarkModeBkgColor);

    StringCchPrintf(color, COUNTOF(color), L"%#08x", rgbDarkBtnFcColorRef);
    IniSectionGetStringNoQuotes(IniSecSettings2, L"DarkModeBtnFaceColor", color, tchKeyName, COUNTOF(tchKeyName));
    if (swscanf_s(tchKeyName, L"%x", &iValue) == 1) {
        Settings2.DarkModeBtnFaceColor = RGB((iValue & 0xFF0000) >> 16, (iValue & 0xFF00) >> 8, iValue & 0xFF);
    } else {
        Settings2.DarkModeBtnFaceColor = rgbDarkBtnFcColorRef;
    }
    Globals.hbrDarkModeBtnFcBrush = CreateSolidBrush(Settings2.DarkModeBtnFaceColor);

    StringCchPrintf(color, COUNTOF(color), L"%#08x", rgbDarkTxtColorRef);
    IniSectionGetStringNoQuotes(IniSecSettings2, L"DarkModeTxtColor", color, tchKeyName, COUNTOF(tchKeyName));
    if (swscanf_s(tchKeyName, L"%x", &iValue) == 1) {
        Settings2.DarkModeTxtColor = RGB((iValue & 0xFF0000) >> 16, (iValue & 0xFF00) >> 8, iValue & 0xFF);
    } else {
        Settings2.DarkModeTxtColor = rgbDarkTxtColorRef;
    }

    Globals.hbrDarkModeBkgHotBrush = CreateSolidBrush(Settings2.DarkModeBtnFaceColor);
    Globals.hbrDarkModeBkgSelBrush = CreateSolidBrush(Settings2.DarkModeBtnFaceColor);

#endif

    // --------------------------------------------------------------------------
    // Settings: IniSecSettings
    // --------------------------------------------------------------------------

#define GET_BOOL_VALUE_FROM_INISECTION(VARNAME, DEFAULT) \
  Defaults.VARNAME = DEFAULT;                            \
  Settings.VARNAME = IniSectionGetBool(IniSecSettings, _W(_STRG(VARNAME)), Defaults.VARNAME)

#define GET_INT_VALUE_FROM_INISECTION(VARNAME, DEFAULT, MIN, MAX) \
  Defaults.VARNAME = DEFAULT;                                     \
  Settings.VARNAME = std::clamp<int>(IniSectionGetInt(IniSecSettings, _W(_STRG(VARNAME)), Defaults.VARNAME), MIN, MAX)

#define GET_CAST_INT_VALUE_FROM_INISECTION(CAST, VARNAME, DEFAULT, MIN, MAX) \
  Defaults.VARNAME = static_cast<CAST>(DEFAULT);                             \
  Settings.VARNAME = static_cast<CAST>(std::clamp<int>(IniSectionGetInt(IniSecSettings, _W(_STRG(VARNAME)), static_cast<int>(Defaults.VARNAME)), static_cast<int>(MIN), static_cast<int>(MAX)))

// encoding: internal<->external mapping
#define GET_ENC_VALUE_FROM_INISECTION(VARNAME, DEFAULT, MIN, MAX)    \
  Defaults.VARNAME = static_cast<cpi_enc_t>(DEFAULT);                             \
  int const defEncMap = Encoding_MapIniSetting(false, static_cast<int>(DEFAULT)); \
  int const setEncNoMap = std::clamp<int>(IniSectionGetInt(IniSecSettings, _W(_STRG(VARNAME)), defEncMap), static_cast<int>(MIN), static_cast<int>(MAX)); \
  Settings.VARNAME = static_cast<cpi_enc_t>(Encoding_MapIniSetting(true, setEncNoMap))


    // ---  remove deprecated  --------------------------------------------------

    GET_INT_VALUE_FROM_INISECTION(DarkModeHiglightContrast, 75, 0, 6000);
    constexpr const WCHAR* const dmhlctrst = L"DarkModeHiglightContrast";
    int const deprecatedDmHlC = IniSectionGetInt(IniSecSettings2, dmhlctrst, 0);
    if (deprecatedDmHlC != 0) {
        Settings.DarkModeHiglightContrast = std::clamp<int>(deprecatedDmHlC, 0, 6000);
        IniSectionDelete(IniSecSettings2, dmhlctrst, true);
        bDirtyFlag = true;
    }

    constexpr const WCHAR* const mocc = L"MarkOccurrencesMaxCount";
    if (IniSectionGetLong(IniSecSettings2, mocc, -111) != -111) {
        IniSectionDelete(IniSecSettings2, mocc, true);
        bDirtyFlag = true;
    }

    // --------------------------------------------------------------------------


    GET_BOOL_VALUE_FROM_INISECTION(SaveRecentFiles, true);
    GET_BOOL_VALUE_FROM_INISECTION(PreserveCaretPos, false);
    GET_BOOL_VALUE_FROM_INISECTION(SaveFindReplace, false);
    GET_BOOL_VALUE_FROM_INISECTION(AutoLoadMRUFile, false);
    // Keep the existing INI key for compatibility with user settings.
    Defaults.DocViewOnlyMode = false;
    Settings.DocViewOnlyMode = IniSectionGetBool(IniSecSettings, L"DocReadOnlyMode", Defaults.DocViewOnlyMode);

    Defaults.EFR_Data.bFindClose = false;
    Settings.EFR_Data.bFindClose = IniSectionGetBool(IniSecSettings, L"CloseFind", Defaults.EFR_Data.bFindClose);
    Defaults.EFR_Data.bReplaceClose = false;
    Settings.EFR_Data.bReplaceClose = IniSectionGetBool(IniSecSettings, L"CloseReplace", Defaults.EFR_Data.bReplaceClose);
    Defaults.EFR_Data.bNoFindWrap = false;
    Settings.EFR_Data.bNoFindWrap = IniSectionGetBool(IniSecSettings, L"NoFindWrap", Defaults.EFR_Data.bNoFindWrap);
    Defaults.EFR_Data.bTransformBS = false;
    Settings.EFR_Data.bTransformBS = IniSectionGetBool(IniSecSettings, L"FindTransformBS", Defaults.EFR_Data.bTransformBS);
    Defaults.EFR_Data.bRegExprSearch = false;
    Settings.EFR_Data.bRegExprSearch = IniSectionGetBool(IniSecSettings, L"RegExprSearch", Defaults.EFR_Data.bRegExprSearch);
    Defaults.EFR_Data.bWildcardSearch = false;
    Settings.EFR_Data.bWildcardSearch = IniSectionGetBool(IniSecSettings, L"WildcardSearch", Defaults.EFR_Data.bWildcardSearch);
    Defaults.EFR_Data.bMarkOccurences = true;
    Settings.EFR_Data.bMarkOccurences = IniSectionGetBool(IniSecSettings, L"FindMarkAllOccurrences", Defaults.EFR_Data.bMarkOccurences);
    Defaults.EFR_Data.bInstantIncrementalSearch = true;
    Settings.EFR_Data.bInstantIncrementalSearch = IniSectionGetBool(IniSecSettings, L"InstantIncrementalSearch", Defaults.EFR_Data.bInstantIncrementalSearch);
    Defaults.EFR_Data.bHideNonMatchedLines = false;
    Settings.EFR_Data.bHideNonMatchedLines = IniSectionGetBool(IniSecSettings, L"HideNonMatchedLines", Defaults.EFR_Data.bHideNonMatchedLines);
    Defaults.EFR_Data.fuFlags = 0;
    Settings.EFR_Data.fuFlags = static_cast<UINT>(IniSectionGetLong(IniSecSettings, L"efrData_fuFlags", static_cast<long>(Defaults.EFR_Data.fuFlags)));

    _LoadDirectorySetting(Settings.OpenWithDir, Defaults.OpenWithDir, FOLDERID_Desktop,
                          Paths.ModuleDirectory.c_str(), IniSecSettings, L"OpenWithDir");
    _LoadDirectorySetting(Settings.FavoritesDir, Defaults.FavoritesDir, FOLDERID_Favorites,
                          Paths.WorkingDirectory.c_str(), IniSecSettings, L"Favorites");

    // DefaultDirectoryOverride (user-settable override for Settings2.DefaultDirectory)
    _PrepareDefaultDirectory(Settings.DefaultDirectoryOverride,
                             s_INI.GetValue(IniSecSettings, L"DefaultDirectoryOverride", L""),
                             L"DefaultDirectoryOverride", true, true, false);

    GET_INT_VALUE_FROM_INISECTION(PathNameFormat, 1, 0, 2);
    GET_INT_VALUE_FROM_INISECTION(WordWrapMode, 0, 0, 1);
    GET_INT_VALUE_FROM_INISECTION(WordWrapIndent, 0, 0, 6);

    GET_BOOL_VALUE_FROM_INISECTION(WordWrap, true);
    Globals.fvCurFile.bWordWrap = Settings.WordWrap;
    GET_BOOL_VALUE_FROM_INISECTION(TabsAsSpaces, false);
    Globals.fvCurFile.bTabsAsSpaces = Settings.TabsAsSpaces;
    GET_BOOL_VALUE_FROM_INISECTION(TabIndents, true);
    Globals.fvCurFile.bTabIndents = Settings.TabIndents;
    GET_INT_VALUE_FROM_INISECTION(TabWidth, 4, 1, 1024);
    Globals.fvCurFile.iTabWidth = Settings.TabWidth;
    GET_INT_VALUE_FROM_INISECTION(IndentWidth, 4, 0, 1024);
    Globals.fvCurFile.iIndentWidth = Settings.IndentWidth;

    GET_BOOL_VALUE_FROM_INISECTION(MarkLongLines, (Globals.iCfgVersionRead < CFG_VER_0002));
    Defaults.MarkLongLines = false; // new default
    GET_INT_VALUE_FROM_INISECTION(LongLineMode, EDGE_LINE, EDGE_LINE, EDGE_MULTILINE);
    GET_INT_VALUE_FROM_INISECTION(LongLinesLimit, 80, 0, LONG_LINES_MARKER_LIMIT);
    Globals.iWrapCol = Settings.LongLinesLimit;

    _itow_s(Settings.LongLinesLimit, Defaults.MultiEdgeLines, COUNTOF(Defaults.MultiEdgeLines), 10);
    IniSectionGetStringNoQuotes(IniSecSettings, L"MultiEdgeLines", Defaults.MultiEdgeLines, Settings.MultiEdgeLines, COUNTOF(Settings.MultiEdgeLines));
    size_t const n = NormalizeColumnVector(nullptr, Settings.MultiEdgeLines, COUNTOF(Settings.MultiEdgeLines));
    StringCchCopy(Globals.fvCurFile.wchMultiEdgeLines, COUNTOF(Globals.fvCurFile.wchMultiEdgeLines), Settings.MultiEdgeLines);
    if (n > 1) {
        Settings.LongLineMode = EDGE_MULTILINE;
    }

    Defaults.WordWrapSymbols = 2;
    int const iWS = IniSectionGetInt(IniSecSettings, L"WordWrapSymbols", Defaults.WordWrapSymbols);
    Settings.WordWrapSymbols = std::clamp<int>(iWS % 10, 0, 2) + std::clamp<int>((iWS % 100 - iWS % 10) / 10, 0, 2) * 10;

    GET_BOOL_VALUE_FROM_INISECTION(ShowWordWrapSymbols, true);
    GET_BOOL_VALUE_FROM_INISECTION(MatchBraces, true);
    GET_BOOL_VALUE_FROM_INISECTION(AutoCloseTags, false);
    GET_BOOL_VALUE_FROM_INISECTION(AutoCloseQuotes, false);
    GET_BOOL_VALUE_FROM_INISECTION(AutoCloseBrackets, false);
    GET_INT_VALUE_FROM_INISECTION(HighlightCurrentLine, 1, 0, 2);
    GET_INT_VALUE_FROM_INISECTION(ChangeHistoryMode, SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_MARKERS, 0, 7);
    GET_BOOL_VALUE_FROM_INISECTION(HyperlinkHotspot, true);
    GET_BOOL_VALUE_FROM_INISECTION(ShowHypLnkToolTip, false);
    GET_INT_VALUE_FROM_INISECTION(ColorDefHotspot, 2, 0, 3);
    GET_BOOL_VALUE_FROM_INISECTION(ScrollPastEOF, false);
    GET_BOOL_VALUE_FROM_INISECTION(HighlightUnicodePoints, true);

    GET_BOOL_VALUE_FROM_INISECTION(AutoIndent, true);
    GET_BOOL_VALUE_FROM_INISECTION(AutoCompleteWords, false);
    GET_BOOL_VALUE_FROM_INISECTION(AutoCLexerKeyWords, false);
    GET_BOOL_VALUE_FROM_INISECTION(AccelWordNavigation, false);
    GET_BOOL_VALUE_FROM_INISECTION(ShowIndentGuides, false);
    GET_BOOL_VALUE_FROM_INISECTION(BackspaceUnindents, false);
    GET_BOOL_VALUE_FROM_INISECTION(TabBackspaceAlwaysIndents, false);
    GET_BOOL_VALUE_FROM_INISECTION(WarnInconsistentIndents, false);
    GET_BOOL_VALUE_FROM_INISECTION(AutoDetectIndentSettings, false);
    GET_BOOL_VALUE_FROM_INISECTION(MultipleSelection, true);

    GET_BOOL_VALUE_FROM_INISECTION(ShowBookmarkMargin, IniSectionGetBool(IniSecSettings, L"ShowSelectionMargin", true));
    GET_BOOL_VALUE_FROM_INISECTION(ShowLineNumbers, true);
    GET_BOOL_VALUE_FROM_INISECTION(ShowCodeFolding, true);
    FocusedView.ShowCodeFolding = Settings.ShowCodeFolding;

    GET_BOOL_VALUE_FROM_INISECTION(MarkOccurrences, true);
    GET_BOOL_VALUE_FROM_INISECTION(MarkOccurrencesBookmark, false);
    GET_BOOL_VALUE_FROM_INISECTION(MarkOccurrencesMatchVisible, false);
    GET_BOOL_VALUE_FROM_INISECTION(MarkOccurrencesMatchCase, false);
    GET_BOOL_VALUE_FROM_INISECTION(MarkOccurrencesMatchWholeWords, true);

    Defaults.MarkOccurrencesCurrentWord = !Defaults.MarkOccurrencesMatchWholeWords;
    Settings.MarkOccurrencesCurrentWord = IniSectionGetBool(IniSecSettings, L"MarkOccurrencesCurrentWord", Defaults.MarkOccurrencesCurrentWord);
    Settings.MarkOccurrencesCurrentWord = Settings.MarkOccurrencesCurrentWord && !Settings.MarkOccurrencesMatchWholeWords;

    GET_BOOL_VALUE_FROM_INISECTION(ViewWhiteSpace, false);
    GET_BOOL_VALUE_FROM_INISECTION(ViewEOLs, false);
    GET_BOOL_VALUE_FROM_INISECTION(ViewNonPrintingChars, false);

#ifdef D_NP3_WIN10_DARK_MODE
    GET_CAST_INT_VALUE_FROM_INISECTION(WIN_DISPL_MODE, WinThemeDarkMode, 0, 0, 2);
#endif

    GET_ENC_VALUE_FROM_INISECTION(DefaultEncoding, CPI_UTF8, CPI_NONE, INT_MAX);
    Globals.fvCurFile.iEncoding = Settings.DefaultEncoding;

    bool const bDefaultEncUTF8 = (Settings.DefaultEncoding == CPI_UTF8 || Settings.DefaultEncoding == CPI_UTF8SIGN);

    GET_BOOL_VALUE_FROM_INISECTION(UseDefaultForFileEncoding, false);
    GET_BOOL_VALUE_FROM_INISECTION(LoadASCIIasUTF8, bDefaultEncUTF8);
    GET_BOOL_VALUE_FROM_INISECTION(LoadNFOasOEM, true);
    GET_BOOL_VALUE_FROM_INISECTION(NoEncodingTags, true);
    GET_BOOL_VALUE_FROM_INISECTION(SkipUnicodeDetection, false);
    GET_BOOL_VALUE_FROM_INISECTION(SkipANSICodePageDetection, !bDefaultEncUTF8);
    GET_INT_VALUE_FROM_INISECTION(AnalyzeReliableConfidenceLevel, 60, 0, 100);
    constexpr const WCHAR* const arcl_s2 = L"AnalyzeReliableConfidenceLevel";
    int const deprecatedARCL = IniSectionGetInt(IniSecSettings2, arcl_s2, -1);
    if (deprecatedARCL >= 0) {
        Settings.AnalyzeReliableConfidenceLevel = std::clamp<int>(deprecatedARCL, 0, 100);
        IniSectionDelete(IniSecSettings2, arcl_s2, true);
        bDirtyFlag = true;
    }
    GET_INT_VALUE_FROM_INISECTION(DefaultEOLMode, SC_EOL_CRLF, SC_EOL_CRLF, SC_EOL_LF);
    GET_BOOL_VALUE_FROM_INISECTION(WarnInconsistEOLs, true);
    GET_BOOL_VALUE_FROM_INISECTION(FixLineEndings, false);
    GET_BOOL_VALUE_FROM_INISECTION(FixTrailingBlanks, false);
    GET_INT_VALUE_FROM_INISECTION(PrintHeader, 1, 0, 3);
    GET_INT_VALUE_FROM_INISECTION(PrintFooter, 0, 0, 1);
    // the default depends on dark mode, which is probed after LoadSettings(): ApplyPrintColorModeDefault()
    GET_INT_VALUE_FROM_INISECTION(PrintColorMode, SC_PRINT_COLOURONWHITE, SC_PRINT_NORMAL, SC_PRINT_SCREENCOLOURS);
    s_bPrintColorModeInIni = (IniSectionGetInt(IniSecSettings, L"PrintColorMode", -1) != -1);

    //int const zoomScale = 100;
    int const baseZoom = 100;
    int const prtFontSize = 10;
    int const zoomScale = MulDiv(baseZoom, prtFontSize, f2int(GLOBAL_INITIAL_FONTSIZE));
    Defaults.PrintZoom = (Globals.iCfgVersionRead < CFG_VER_0001) ? (zoomScale / 10) : zoomScale;
    int iPrintZoom = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"PrintZoom", Defaults.PrintZoom), 0, NP3_MAX_ZOOM_PERCENT);
    if (Globals.iCfgVersionRead < CFG_VER_0001) {
        iPrintZoom = 100 + (iPrintZoom - 10) * 10;
    }
    Settings.PrintZoom = std::clamp<int>(iPrintZoom, NP3_MIN_ZOOM_PERCENT, NP3_MAX_ZOOM_PERCENT);

    GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IMEASURE, tchKeyName, COUNTOF(tchKeyName));
    LONG const _margin = (tchKeyName[0] == L'0') ? 2000L : 1000L; // Metric system. L'1' is US System
    Defaults.PrintMargin.left = _margin;
    Settings.PrintMargin.left = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"PrintMarginLeft", Defaults.PrintMargin.left), 0, 40000);
    Defaults.PrintMargin.top = _margin;
    Settings.PrintMargin.top = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"PrintMarginTop", Defaults.PrintMargin.top), 0, 40000);
    Defaults.PrintMargin.right = _margin;
    Settings.PrintMargin.right = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"PrintMarginRight", Defaults.PrintMargin.right), 0, 40000);
    Defaults.PrintMargin.bottom = _margin;
    Settings.PrintMargin.bottom = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"PrintMarginBottom", Defaults.PrintMargin.bottom), 0, 40000);

    if (Globals.iCfgVersionRead < CFG_VER_0005) {
        constexpr const WCHAR* const fwm = L"FileWatchingMode";
        int const fwm_mode = IniSectionGetInt(IniSecSettings, fwm, -1);
        if (fwm_mode > static_cast<int>(FILE_WATCHING_MODE::FWM_DONT_CARE)) {
            IniSectionSetInt(IniSecSettings, fwm, fwm_mode + 1);
            bDirtyFlag = true;
        }
    }
    GET_CAST_INT_VALUE_FROM_INISECTION(FILE_WATCHING_MODE, FileWatchingMode, FILE_WATCHING_MODE::FWM_MSGBOX, FILE_WATCHING_MODE::FWM_DONT_CARE, FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK);

    GET_INT_VALUE_FROM_INISECTION(AutoSaveInterval, 60000, 2000, (24 * 60 * 60 * 1000)); // 2s - 24h
    GET_CAST_INT_VALUE_FROM_INISECTION(AutoSaveBackupOptions, AutoSaveOptions, ASB_Default, ASB_None, INT_MAX);

    GET_BOOL_VALUE_FROM_INISECTION(SaveBeforeRunningTools, false);
    GET_BOOL_VALUE_FROM_INISECTION(EvalTinyExprOnSelection, true);
    GET_BOOL_VALUE_FROM_INISECTION(ResetFileWatching, true);
    GET_BOOL_VALUE_FROM_INISECTION(MonitoringLog, false);  // View -> Monitoring Log - fixes #5037
    GET_INT_VALUE_FROM_INISECTION(EscFunction, 0, 0, 2);
    GET_BOOL_VALUE_FROM_INISECTION(AlwaysOnTop, false);
    if (Globals.CmdLnFlag_AlwaysOnTop) { Settings.AlwaysOnTop = (Globals.CmdLnFlag_AlwaysOnTop == 2); }
    GET_BOOL_VALUE_FROM_INISECTION(MinimizeToTray, false);
    GET_BOOL_VALUE_FROM_INISECTION(TransparentMode, false);
    GET_BOOL_VALUE_FROM_INISECTION(FindReplaceTransparentMode, true);
    GET_INT_VALUE_FROM_INISECTION(RenderingTechnology, Defaults.RenderingTechnology, SC_TECHNOLOGY_DEFAULT, SC_TECHNOLOGY_DIRECTWRITEDC); // default set before
    Defaults.RenderingTechnology = SC_TECHNOLOGY_DIRECTWRITE;                                                                             // DirectWrite (D2D) - reset, if set by deprecated SciDirectWriteTech
    GET_INT_VALUE_FROM_INISECTION(Bidirectional, Defaults.Bidirectional, SC_BIDIRECTIONAL_DISABLED, SC_BIDIRECTIONAL_R2L);                // set before
    Defaults.Bidirectional = SC_BIDIRECTIONAL_DISABLED;                                                                                   // reset
    GET_BOOL_VALUE_FROM_INISECTION(MuteMessageBeep, false);
    GET_BOOL_VALUE_FROM_INISECTION(SplitUndoTypingSeqOnLnBreak, true);
    GET_BOOL_VALUE_FROM_INISECTION(EditLayoutRTL, false);
    GET_BOOL_VALUE_FROM_INISECTION(DialogsLayoutRTL, false);
    GET_BOOL_VALUE_FROM_INISECTION(PreferredLocale4DateFmt, false);
    GET_BOOL_VALUE_FROM_INISECTION(SearchByClipboardIfEmpty, true);
    GET_BOOL_VALUE_FROM_INISECTION(ReplaceByClipboardTag, true);
    GET_BOOL_VALUE_FROM_INISECTION(ResolveToUNCPaths, false);

    ///~Settings2.IMEInteraction = std::clamp<int>(IniSectionGetInt(IniSecSettings, L"IMEInteraction", Settings2.IMEInteraction), SC_IME_WINDOWED, SC_IME_INLINE);

    // see TBBUTTON  s_tbbMainWnd[] for initial/reset set of buttons
    StringCchCopy(Defaults.ToolbarButtons, COUNTOF(Defaults.ToolbarButtons), (Globals.iCfgVersionRead < CFG_VER_0002) ? TBBUTTON_DEFAULT_IDS_OLD : TBBUTTON_DEFAULT_IDS);
    IniSectionGetStringNoQuotes(IniSecSettings, L"ToolbarButtons", Defaults.ToolbarButtons, Settings.ToolbarButtons, COUNTOF(Settings.ToolbarButtons));

    GET_BOOL_VALUE_FROM_INISECTION(ShowTitlebar, true);
    GET_BOOL_VALUE_FROM_INISECTION(ShowMenubar, true);
    GET_BOOL_VALUE_FROM_INISECTION(ShowToolbar, true);
    GET_BOOL_VALUE_FROM_INISECTION(ShowStatusbar, true);

    GET_INT_VALUE_FROM_INISECTION(EncodingDlgSizeX, 340, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(EncodingDlgSizeY, 292, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(RecodeDlgSizeX, 340, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(RecodeDlgSizeY, 292, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(FileMRUDlgSizeX, 487, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(FileMRUDlgSizeY, 377, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(OpenWithDlgSizeX, 305, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(OpenWithDlgSizeY, 281, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(FavoritesDlgSizeX, 305, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(FavoritesDlgSizeY, 281, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(AddToFavDlgSizeX, 317, INT_MIN, INT_MAX);

    GET_INT_VALUE_FROM_INISECTION(FindReplaceDlgPosX, CW_USEDEFAULT, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(FindReplaceDlgPosY, CW_USEDEFAULT, INT_MIN, INT_MAX);

    GET_INT_VALUE_FROM_INISECTION(CustomSchemesDlgPosX, CW_USEDEFAULT, INT_MIN, INT_MAX);
    GET_INT_VALUE_FROM_INISECTION(CustomSchemesDlgPosY, CW_USEDEFAULT, INT_MIN, INT_MAX);

    GET_INT_VALUE_FROM_INISECTION(FocusViewMarkerMode, FVMM_FOLD, FVMM_MARGIN, (FVMM_LN_BACKGR | FVMM_FOLD));
    Settings.FocusViewMarkerMode = (Settings.FocusViewMarkerMode == (FVMM_MARGIN | FVMM_LN_BACKGR) ? FVMM_FOLD : Settings.FocusViewMarkerMode);


    // --------------------------------------------------------------------------
    constexpr const WCHAR* const StatusBar_Section = L"Statusbar Settings";
    // --------------------------------------------------------------------------

    IniSectionGetStringNoQuotes(StatusBar_Section, L"VisibleSections", STATUSBAR_DEFAULT_IDS, tchKeyName, COUNTOF(tchKeyName));
    ReadVectorFromString(tchKeyName, s_iStatusbarSections, STATUS_SECTOR_COUNT, 0, (STATUS_SECTOR_COUNT - 1), -1, false);

    // cppcheck-suppress useStlAlgorithm
    for (bool &sbv : g_iStatusbarVisible) {
        sbv = false;
    }
    int cnt = 0;
    for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
        g_vSBSOrder[i] = -1;
        int const id = s_iStatusbarSections[i];
        if (id >= 0) {
            g_vSBSOrder[cnt++] = id;
            g_iStatusbarVisible[id] = true;
        }
    }

    IniSectionGetStringNoQuotes(StatusBar_Section, L"SectionWidthSpecs", STATUSBAR_SECTION_WIDTH_SPECS, tchKeyName, COUNTOF(tchKeyName));
    ReadVectorFromString(tchKeyName, g_iStatusbarWidthSpec, STATUS_SECTOR_COUNT, -4096, 4096, 0, false);

    Globals.bZeroBasedColumnIndex = IniSectionGetBool(StatusBar_Section, L"ZeroBasedColumnIndex", false);
    Globals.bZeroBasedCharacterCount = IniSectionGetBool(StatusBar_Section, L"ZeroBasedCharacterCount", false);

    // --------------------------------------------------------------------------
    constexpr const WCHAR * const ToolbarImg_Section = L"Toolbar Images";
    // --------------------------------------------------------------------------

    IniSectionGetStringNoQuotes(ToolbarImg_Section, L"BitmapDefault", L"", pPathBuffer, PATHLONG_MAX_CCH);
    g_tchToolbarBitmap.assign(pPathBuffer);
    IniSectionGetStringNoQuotes(ToolbarImg_Section, L"BitmapHot", L"", pPathBuffer, PATHLONG_MAX_CCH);
    g_tchToolbarBitmapHot.assign(pPathBuffer);
    IniSectionGetStringNoQuotes(ToolbarImg_Section, L"BitmapDisabled", L"", pPathBuffer, PATHLONG_MAX_CCH);
    g_tchToolbarBitmapDisabled.assign(pPathBuffer);

    // --------------------------------------------------------------------------
    const WCHAR * const IniSecWindow = Constants.Window_Section;
    // --------------------------------------------------------------------------

    int const ResX = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int const ResY = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    WCHAR tchHighDpiToolBar[64] = { L'\0' };
    StringCchPrintf(tchHighDpiToolBar, COUNTOF(tchHighDpiToolBar), L"%ix%i HighDpiToolBar", ResX, ResY);

    Defaults.ToolBarTheme = -1;
    Settings.ToolBarTheme = IniSectionGetInt(IniSecWindow, tchHighDpiToolBar, Defaults.ToolBarTheme);
    Settings.ToolBarTheme = ClampAnyBounds<int>(Settings.ToolBarTheme, -1, !g_tchToolbarBitmap.empty() ? 2 : 1);

    StringCchPrintf(tchHighDpiToolBar, COUNTOF(tchHighDpiToolBar), L"%ix%i DpiScaleToolBar", ResX, ResY);
    Defaults.DpiScaleToolBar = false;
    Settings.DpiScaleToolBar = IniSectionGetBool(IniSecWindow, tchHighDpiToolBar, Defaults.DpiScaleToolBar);

    // --------------------------------------------------------------
    // startup window  (ignore window position if /p was specified)
    // --------------------------------------------------------------

    StringCchPrintf(tchKeyName, COUNTOF(tchKeyName), L"%ix%i " DEF_WIN_POSITION_STRG, ResX, ResY);
    if (!IniSectionGetString(IniSecWindow, tchKeyName, L"",
                             Settings2.DefaultWindowPosition, COUNTOF(Settings2.DefaultWindowPosition))) {
        IniSectionGetString(IniSecSettings2, DEF_WIN_POSITION_STRG, L"",
            Settings2.DefaultWindowPosition, COUNTOF(Settings2.DefaultWindowPosition));
    }

    if (!Globals.CmdLnFlag_PosParam /*|| g_bStickyWinPos*/) {

        WININFO winInfo = INIT_WININFO;
        WCHAR tchPosX[64], tchPosY[64], tchSizeX[64], tchSizeY[64], tchMaximized[64], tchZoom[64], tchDPI[64];
        StringCchPrintf(tchPosX, COUNTOF(tchPosX), L"%ix%i PosX", ResX, ResY);
        StringCchPrintf(tchPosY, COUNTOF(tchPosY), L"%ix%i PosY", ResX, ResY);
        StringCchPrintf(tchSizeX, COUNTOF(tchSizeX), L"%ix%i SizeX", ResX, ResY);
        StringCchPrintf(tchSizeY, COUNTOF(tchSizeY), L"%ix%i SizeY", ResX, ResY);
        StringCchPrintf(tchMaximized, COUNTOF(tchMaximized), L"%ix%i Maximized", ResX, ResY);
        StringCchPrintf(tchZoom, COUNTOF(tchZoom), L"%ix%i Zoom", ResX, ResY);
        StringCchPrintf(tchDPI, COUNTOF(tchDPI), L"%ix%i DPI", ResX, ResY);

        winInfo.x = IniSectionGetInt(IniSecWindow, tchPosX, CW_USEDEFAULT);
        winInfo.y = IniSectionGetInt(IniSecWindow, tchPosY, CW_USEDEFAULT);
        winInfo.cx = IniSectionGetInt(IniSecWindow, tchSizeX, CW_USEDEFAULT);
        winInfo.cy = IniSectionGetInt(IniSecWindow, tchSizeY, CW_USEDEFAULT);
        winInfo.max = IniSectionGetBool(IniSecWindow, tchMaximized, false);
        winInfo.zoom = IniSectionGetInt(IniSecWindow, tchZoom, (Globals.iCfgVersionRead < CFG_VER_0001) ? 0 : 100);
        if (Globals.iCfgVersionRead < CFG_VER_0001) {
            winInfo.zoom = (winInfo.zoom + 10) * 10;
        }
        winInfo.zoom = std::clamp<int>(winInfo.zoom, NP3_MIN_ZOOM_PERCENT, NP3_MAX_ZOOM_PERCENT);
        winInfo.dpi = IniSectionGetInt(IniSecWindow, tchDPI, USER_DEFAULT_SCREEN_DPI);

        int const offset = Settings2.LaunchInstanceWndPosOffset;
        int const instCnt = CountRunningInstances();
        winInfo.x += (instCnt * offset);
        winInfo.y += (instCnt * offset);

        if ((winInfo.x == CW_USEDEFAULT) || (winInfo.y == CW_USEDEFAULT) ||
                (winInfo.cx == CW_USEDEFAULT) || (winInfo.cy == CW_USEDEFAULT)) {
            Globals.CmdLnFlag_WindowPos = 2; // std. default position (CmdLn: /pd)
        } else {
            g_IniWinInfo = winInfo;
            Globals.CmdLnFlag_WindowPos = 0; // init to g_IniWinInfo
        }
    }

    // ------------------------------------------------------------------------

    // ---  override by resolution specific settings  ---
    StringCchPrintf(tchKeyName, COUNTOF(tchKeyName), L"%ix%i RenderingTechnology", ResX, ResY);
    Settings.RenderingTechnology = std::clamp<int>(IniSectionGetInt(IniSecWindow, tchKeyName, Settings.RenderingTechnology), 0, 3);

    StringCchPrintf(tchKeyName, COUNTOF(tchKeyName), L"%ix%i SciFontQuality", ResX, ResY);
    Settings2.SciFontQuality = std::clamp<int>(IniSectionGetInt(IniSecWindow, tchKeyName, Settings2.SciFontQuality), SC_EFF_QUALITY_DEFAULT, SC_EFF_QUALITY_LCD_OPTIMIZED);

    // ------------------------------------------------------------------------

    // define scintilla internal codepage
    //int const iSciDefaultCodePage = SC_CP_UTF8; // default UTF8

    // set flag for encoding default
    Encoding_SetDefaultFlag(Settings.DefaultEncoding);

    // define default charset
    Globals.iDefaultCharSet = SC_CHARSET_DEFAULT;

    // File MRU
    Globals.pFileMRU = MRU_Create(_s_RecentFiles, MRU_NOCASE, MRU_ITEMSFILE);
    MRU_Load(Globals.pFileMRU, true);

    Globals.pMRUfind = MRU_Create(_s_RecentFind, (/*IsWindowsNT()*/ true) ? MRU_UTF8 : 0, MRU_ITEMSFNDRPL);
    MRU_Load(Globals.pMRUfind, false);
    if (IsFindPatternEmpty()) {
        SetFindPattern(MRU_Enum(Globals.pMRUfind, 0).c_str());
    }

    Globals.pMRUreplace = MRU_Create(_s_RecentReplace, (/*IsWindowsNT()*/ true) ? MRU_UTF8 : 0, MRU_ITEMSFNDRPL);
    MRU_Load(Globals.pMRUreplace, false);

    // --------------------------------------------------------------------------
    const WCHAR* const IniSecStyles = Constants.Styles_Section;
    // --------------------------------------------------------------------------
    IniSectionGetString(IniSecStyles, L"ThemeFileName", L"", Settings.CurrentThemeName, COUNTOF(Settings.CurrentThemeName));
    
    Style_Prerequisites();

    CloseSettingsFile(__func__, bDirtyFlag);
}
// =============================================================================



// =============================================================================
//
//  _SaveSettings()
//

// Saves a scoped enumeration through SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, ...) as its integer value.
template <typename E>
    requires std::is_enum_v<E>
static bool IniSectionSetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, E value)
{
    return IniSectionSetInt(lpSectionName, lpKeyName, static_cast<int>(value));
}

#define SAVE_VALUE_IF_NOT_EQ_DEFAULT(TYPE, VARNAME)                               \
  if (Settings.VARNAME != Defaults.VARNAME) {                                     \
    IniSectionSet##TYPE(IniSecSettings, _W(_STRG(VARNAME)), Settings.VARNAME);    \
  }                                                                               \
  else {                                                                          \
    IniSectionDelete(IniSecSettings, _W(_STRG(VARNAME)), false);                  \
  }

// encoding: internal<->external mapping
#define SAVE_ENC_IF_NOT_EQ_DEFAULT(TYPE, VARNAME)                                 \
  if (Settings.VARNAME != Defaults.VARNAME) {                                     \
    int const encValMapped = Encoding_MapIniSetting(false, (int)Settings.VARNAME); \
    IniSectionSetInt(IniSecSettings, _W(_STRG(VARNAME)), encValMapped);           \
  }                                                                               \
  else {                                                                          \
    IniSectionDelete(IniSecSettings, _W(_STRG(VARNAME)), false);                  \
  }


static bool _SavePathSettingText(LPCWSTR section, LPCWSTR key, LPCWSTR value, bool relative)
{
    std::wstring path(value ? value : L"");
    DWORD const error = relative ? Path_RelativeToAppText(path, false, true, Flags.PortableMyDocs)
                                 : Path_CanonicalizeText(path, Paths.ModuleDirectory.c_str());
    bool const saved = error == ERROR_SUCCESS && IniSectionSetString(section, key, path.c_str());
    if (!saved) { DiagLog(L"Settings path: unable to prepare or store %s\n", key); }
    return saved;
}

static bool _SaveSettings(bool bForceSaveSettings)
{
    if (!IsIniFileCached()) {
        return false;
    }

    // --------------------------------------------------------------------------
    const WCHAR* const IniSecSettings = Constants.Settings_Section;
    // --------------------------------------------------------------------------

    if (!(Settings.SaveSettings || bForceSaveSettings)) {
        // only the "Save Settings on Exit" toggle itself persists; an equal stored value ("0", "no") stays as written
        if (Settings.SaveSettings != Defaults.SaveSettings) {
            if (IniSectionGetBool(IniSecSettings, L"SaveSettings", Defaults.SaveSettings) != Settings.SaveSettings) {
                IniSectionSetBool(IniSecSettings, L"SaveSettings", Settings.SaveSettings);
            }
        } else {
            IniSectionDelete(IniSecSettings, L"SaveSettings", false);
        }
        return true;
    }

    IniSectionSetInt(IniSecSettings, L"SettingsVersion", CFG_VER_CURRENT);  // new settings

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SaveSettings);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SaveRecentFiles);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, PreserveCaretPos);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SaveFindReplace);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoLoadMRUFile);
    if (Settings.DocViewOnlyMode != Defaults.DocViewOnlyMode) {
        IniSectionSetBool(IniSecSettings, L"DocReadOnlyMode", Settings.DocViewOnlyMode);
    } else {
        IniSectionDelete(IniSecSettings, L"DocReadOnlyMode", false);
    }

    if (Settings.EFR_Data.bFindClose != Defaults.EFR_Data.bFindClose) {
        IniSectionSetBool(IniSecSettings, L"CloseFind", Settings.EFR_Data.bFindClose);
    } else {
        IniSectionDelete(IniSecSettings, L"CloseFind", false);
    }
    if (Settings.EFR_Data.bReplaceClose != Defaults.EFR_Data.bReplaceClose) {
        IniSectionSetBool(IniSecSettings, L"CloseReplace", Settings.EFR_Data.bReplaceClose);
    } else {
        IniSectionDelete(IniSecSettings, L"CloseReplace", false);
    }
    if (Settings.EFR_Data.bNoFindWrap != Defaults.EFR_Data.bNoFindWrap) {
        IniSectionSetBool(IniSecSettings, L"NoFindWrap", Settings.EFR_Data.bNoFindWrap);
    } else {
        IniSectionDelete(IniSecSettings, L"NoFindWrap", false);
    }
    if (Settings.EFR_Data.bTransformBS != Defaults.EFR_Data.bTransformBS) {
        IniSectionSetBool(IniSecSettings, L"FindTransformBS", Settings.EFR_Data.bTransformBS);
    } else {
        IniSectionDelete(IniSecSettings, L"FindTransformBS", false);
    }
    if (Settings.EFR_Data.bRegExprSearch != Defaults.EFR_Data.bRegExprSearch) {
        IniSectionSetBool(IniSecSettings, L"RegExprSearch", Settings.EFR_Data.bRegExprSearch);
    } else {
        IniSectionDelete(IniSecSettings, L"RegExprSearch", false);
    }
    if (Settings.EFR_Data.bWildcardSearch != Defaults.EFR_Data.bWildcardSearch) {
        IniSectionSetBool(IniSecSettings, L"WildcardSearch", Settings.EFR_Data.bWildcardSearch);
    } else {
        IniSectionDelete(IniSecSettings, L"WildcardSearch", false);
    }
    if (Settings.EFR_Data.bMarkOccurences != Defaults.EFR_Data.bMarkOccurences) {
        IniSectionSetBool(IniSecSettings, L"FindMarkAllOccurrences", Settings.EFR_Data.bMarkOccurences);
    } else {
        IniSectionDelete(IniSecSettings, L"FindMarkAllOccurrences", false);
    }
    if (Settings.EFR_Data.bInstantIncrementalSearch != Defaults.EFR_Data.bInstantIncrementalSearch) {
        IniSectionSetBool(IniSecSettings, L"InstantIncrementalSearch", Settings.EFR_Data.bInstantIncrementalSearch);
    } else {
        IniSectionDelete(IniSecSettings, L"InstantIncrementalSearch", false);
    }
    if (Settings.EFR_Data.bHideNonMatchedLines != Defaults.EFR_Data.bHideNonMatchedLines) {
        IniSectionSetBool(IniSecSettings, L"HideNonMatchedLines", Settings.EFR_Data.bHideNonMatchedLines);
    } else {
        IniSectionDelete(IniSecSettings, L"HideNonMatchedLines", false);
    }
    if (Settings.EFR_Data.fuFlags != Defaults.EFR_Data.fuFlags) {
        IniSectionSetLong(IniSecSettings, L"efrData_fuFlags", Settings.EFR_Data.fuFlags);
    } else {
        IniSectionDelete(IniSecSettings, L"efrData_fuFlags", false);
    }

    if (!StrEqualsOrdinalI(Settings.OpenWithDir.c_str(), Defaults.OpenWithDir.c_str())) {
        _SavePathSettingText(IniSecSettings, L"OpenWithDir", Settings.OpenWithDir.c_str(), true);
    } else {
        IniSectionDelete(IniSecSettings, L"OpenWithDir", false);
    }
    if (!StrEqualsOrdinalI(Settings.FavoritesDir.c_str(), Defaults.FavoritesDir.c_str())) {
        _SavePathSettingText(IniSecSettings, L"Favorites", Settings.FavoritesDir.c_str(), true);
    } else {
        IniSectionDelete(IniSecSettings, L"Favorites", false);
    }
    if (!Settings.DefaultDirectoryOverride.empty()) {
        _SavePathSettingText(IniSecSettings, L"DefaultDirectoryOverride", Settings.DefaultDirectoryOverride.c_str(), false);
    } else {
        IniSectionDelete(IniSecSettings, L"DefaultDirectoryOverride", false);
    }
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PathNameFormat);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, WordWrap);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, TabsAsSpaces);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, TabIndents);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, TabWidth);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, IndentWidth);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, BackspaceUnindents);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, TabBackspaceAlwaysIndents);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, WordWrapMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, WordWrapIndent);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, WordWrapSymbols);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowWordWrapSymbols);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MatchBraces);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoCloseTags);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoCloseQuotes);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoCloseBrackets);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, HighlightCurrentLine);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, ChangeHistoryMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, HyperlinkHotspot);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, ColorDefHotspot);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ScrollPastEOF);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowHypLnkToolTip);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, HighlightUnicodePoints);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoIndent);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoCompleteWords);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoCLexerKeyWords);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AccelWordNavigation);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowIndentGuides);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, WarnInconsistentIndents);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AutoDetectIndentSettings);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MultipleSelection);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkLongLines);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int,  LongLineMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int,  LongLinesLimit);
    if (wcscmp(Settings.MultiEdgeLines, Defaults.MultiEdgeLines) != 0) {
        if (StrIsNotEmpty(Settings.MultiEdgeLines)) {
            IniSectionSetString(IniSecSettings, L"MultiEdgeLines", Settings.MultiEdgeLines);
        } else {
            IniSectionDelete(IniSecSettings, L"MultiEdgeLines", false);
        }
    } else {
        IniSectionDelete(IniSecSettings, L"MultiEdgeLines", false);
    }
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowBookmarkMargin);
    IniSectionDelete(IniSecSettings, L"ShowSelectionMargin", false); // old

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowLineNumbers);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowCodeFolding);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrences);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrencesBookmark);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrencesMatchVisible);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrencesMatchCase);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrencesMatchWholeWords);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MarkOccurrencesCurrentWord);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ViewWhiteSpace);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ViewEOLs);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ViewNonPrintingChars);

    // recalculate encoding-dependent defaults before save comparison
    bool const bCurrentEncUTF8 = (Settings.DefaultEncoding == CPI_UTF8 || Settings.DefaultEncoding == CPI_UTF8SIGN);
    Defaults.LoadASCIIasUTF8 = bCurrentEncUTF8;
    Defaults.SkipANSICodePageDetection = !bCurrentEncUTF8;

    SAVE_ENC_IF_NOT_EQ_DEFAULT(Int, DefaultEncoding);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, UseDefaultForFileEncoding);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, LoadASCIIasUTF8);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, LoadNFOasOEM);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, NoEncodingTags);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SkipUnicodeDetection);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SkipANSICodePageDetection);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, AnalyzeReliableConfidenceLevel);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, DefaultEOLMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, WarnInconsistEOLs);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, FixLineEndings);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, FixTrailingBlanks);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PrintHeader);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PrintFooter);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PrintColorMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PrintZoom);

    if (Settings.PrintMargin.left != Defaults.PrintMargin.left) {
        IniSectionSetInt(IniSecSettings, L"PrintMarginLeft", Settings.PrintMargin.left);
    } else {
        IniSectionDelete(IniSecSettings, L"PrintMarginLeft", false);
    }
    if (Settings.PrintMargin.top != Defaults.PrintMargin.top) {
        IniSectionSetInt(IniSecSettings, L"PrintMarginTop", Settings.PrintMargin.top);
    } else {
        IniSectionDelete(IniSecSettings, L"PrintMarginTop", false);
    }
    if (Settings.PrintMargin.right != Defaults.PrintMargin.right) {
        IniSectionSetInt(IniSecSettings, L"PrintMarginRight", Settings.PrintMargin.right);
    } else {
        IniSectionDelete(IniSecSettings, L"PrintMarginRight", false);
    }
    if (Settings.PrintMargin.bottom != Defaults.PrintMargin.bottom) {
        IniSectionSetInt(IniSecSettings, L"PrintMarginBottom", Settings.PrintMargin.bottom);
    } else {
        IniSectionDelete(IniSecSettings, L"PrintMarginBottom", false);
    }

    if (bForceSaveSettings) { Settings.FileWatchingMode = FileWatching.FileWatchingMode; }
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FileWatchingMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ResetFileWatching);
    if (bForceSaveSettings) { Settings.MonitoringLog = FileWatching.MonitoringLog; }  // fixes #5037
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MonitoringLog);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, AutoSaveInterval);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, AutoSaveOptions);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SaveBeforeRunningTools);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, EvalTinyExprOnSelection);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, EscFunction);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, AlwaysOnTop);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MinimizeToTray);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, TransparentMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, FindReplaceTransparentMode);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, RenderingTechnology);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, Bidirectional);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, MuteMessageBeep);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SplitUndoTypingSeqOnLnBreak);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, EditLayoutRTL);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, DialogsLayoutRTL);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, PreferredLocale4DateFmt);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, SearchByClipboardIfEmpty);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ReplaceByClipboardTag);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ResolveToUNCPaths);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, DarkModeHiglightContrast);

#ifdef D_NP3_WIN10_DARK_MODE
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, WinThemeDarkMode);
#endif

    ///~IniSectionSetInt(IniSecSettings, L"IMEInteraction", Settings2.IMEInteraction);

    Toolbar_GetButtons(Globals.hwndToolbar, IDT_FILE_NEW, Settings.ToolbarButtons, COUNTOF(Settings.ToolbarButtons));
    if (wcscmp(Settings.ToolbarButtons, Defaults.ToolbarButtons) != 0) {
        if (StrIsNotEmpty(Settings.ToolbarButtons)) {
            IniSectionSetString(IniSecSettings, L"ToolbarButtons", Settings.ToolbarButtons);
        } else {
            IniSectionDelete(IniSecSettings, L"ToolbarButtons", false);
        }
    } else {
        IniSectionDelete(IniSecSettings, L"ToolbarButtons", false);
    }
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowTitlebar);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowMenubar);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowToolbar);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Bool, ShowStatusbar);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, EncodingDlgSizeX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, EncodingDlgSizeY);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, RecodeDlgSizeX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, RecodeDlgSizeY);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FileMRUDlgSizeX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FileMRUDlgSizeY);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, OpenWithDlgSizeX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, OpenWithDlgSizeY);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FavoritesDlgSizeX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FavoritesDlgSizeY);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, AddToFavDlgSizeX);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FindReplaceDlgPosX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FindReplaceDlgPosY);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, CustomSchemesDlgPosX);
    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, CustomSchemesDlgPosY);

    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, FocusViewMarkerMode);

    // --------------------------------------------------------------------------
    //const WCHAR* const IniSecSettings2 = Constants.Settings2_Section;
    // --------------------------------------------------------------------------

    // --------------------------------------------------------------------------
    const WCHAR* const IniSecWindow = Constants.Window_Section;
    // --------------------------------------------------------------------------

    int const ResX = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int const ResY = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    WCHAR tchHighDpiToolBar[64] = { L'\0' };
    StringCchPrintf(tchHighDpiToolBar, COUNTOF(tchHighDpiToolBar), L"%ix%i HighDpiToolBar", ResX, ResY);
    if (Settings.ToolBarTheme != Defaults.ToolBarTheme) {
        IniSectionSetInt(IniSecWindow, tchHighDpiToolBar, Settings.ToolBarTheme);
    } else {
        IniSectionDelete(IniSecWindow, tchHighDpiToolBar, false);
    }

    StringCchPrintf(tchHighDpiToolBar, COUNTOF(tchHighDpiToolBar), L"%ix%i DpiScaleToolBar", ResX, ResY);
    if (Settings.DpiScaleToolBar != Defaults.DpiScaleToolBar) {
        IniSectionSetBool(IniSecWindow, tchHighDpiToolBar, Settings.DpiScaleToolBar);
    } else {
        IniSectionDelete(IniSecWindow, tchHighDpiToolBar, false);
    }

    // another instance may have toggled it since load: use the INI state just reloaded from disk
    if (Globals.bCanSaveIniFile) {
        Flags.bStickyWindowPosition = IniSectionGetBool(Constants.Settings2_Section, L"StickyWindowPosition", DefaultFlags.bStickyWindowPosition);
    }
    if (!Flags.bStickyWindowPosition) {
        SaveWindowPositionSettings(false);
    }


    // --------------------------------------------------------------------------
    const WCHAR* const IniSecStyles = Constants.Styles_Section;
    // --------------------------------------------------------------------------

    if (Globals.uCurrentThemeIndex == 0) {
        IniSectionDelete(IniSecStyles, L"ThemeFileName", false);
        Style_ToIniSection(false); // Scintilla Styles
        Style_FileExtToIniSection(false);
    } else {
        IniSectionSetString(IniSecStyles, L"ThemeFileName", Settings.CurrentThemeName);
    }

    return true;
}


// =============================================================================
//
//  SaveWindowPositionSettings()
//
bool SaveWindowPositionSettings(bool bClearSettings)
{
    if (!IsIniFileCached()) {
        return false;
    }

    // set current window position as new initial window
    WININFO const winInfo = GetMyWindowPlacement(Globals.hwndMain, nullptr, 0, false);

    int const ResX = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int const ResY = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    WCHAR tchPosX[64], tchPosY[64], tchSizeX[64], tchSizeY[64], tchMaximized[64], tchZoom[64], tchDPI[64];
    StringCchPrintf(tchPosX, COUNTOF(tchPosX), L"%ix%i PosX", ResX, ResY);
    StringCchPrintf(tchPosY, COUNTOF(tchPosY), L"%ix%i PosY", ResX, ResY);
    StringCchPrintf(tchSizeX, COUNTOF(tchSizeX), L"%ix%i SizeX", ResX, ResY);
    StringCchPrintf(tchSizeY, COUNTOF(tchSizeY), L"%ix%i SizeY", ResX, ResY);
    StringCchPrintf(tchMaximized, COUNTOF(tchMaximized), L"%ix%i Maximized", ResX, ResY);
    StringCchPrintf(tchDPI, COUNTOF(tchDPI), L"%ix%i DPI", ResX, ResY);
    StringCchPrintf(tchZoom, COUNTOF(tchZoom), L"%ix%i Zoom", ResX, ResY);

    if (bClearSettings) {
        IniSectionDelete(Constants.Window_Section, tchPosX, false);
        IniSectionDelete(Constants.Window_Section, tchPosY, false);
        IniSectionDelete(Constants.Window_Section, tchSizeX, false);
        IniSectionDelete(Constants.Window_Section, tchSizeY, false);
        IniSectionDelete(Constants.Window_Section, tchMaximized, false);
        IniSectionDelete(Constants.Window_Section, tchZoom, false);
        IniSectionDelete(Constants.Window_Section, tchDPI, false);
    } else {
        // overwrite last saved window position
        IniSectionSetInt(Constants.Window_Section, tchPosX, winInfo.x);
        IniSectionSetInt(Constants.Window_Section, tchPosY, winInfo.y);
        IniSectionSetInt(Constants.Window_Section, tchSizeX, winInfo.cx);
        IniSectionSetInt(Constants.Window_Section, tchSizeY, winInfo.cy);
        IniSectionSetBool(Constants.Window_Section, tchMaximized, winInfo.max);
        IniSectionSetInt(Constants.Window_Section, tchZoom, winInfo.zoom);
        IniSectionSetInt(Constants.Window_Section, tchDPI, winInfo.dpi);
        // set current window position as new initial window
        g_IniWinInfo = winInfo;
    }

    return true;
}


// =============================================================================
//
//  SaveAllSettings()
//
bool SaveAllSettings(bool bForceSaveSettings)
{
    if (Flags.bDoRelaunchElevated) {
        return true;
    } // already saved before relaunch
    if (Flags.bSettingsFileSoftLocked) {
        return false;
    }

    // Cross-instance serialization: acquire mutex so only one instance
    // performs the load-modify-save cycle at a time.
    DWORD dwMtxWait = WAIT_OBJECT_0;
    if (IS_VALID_HANDLE(s_hMtxIniFileSave)) {
        dwMtxWait = WaitForSingleObject(s_hMtxIniFileSave, 10000);
    }
    // Force fresh reload from disk to pick up changes from other instances
    ResetIniFileCache();

    WCHAR tchMsg[80];
    GetLngString(IDS_MUI_SAVINGSETTINGS, tchMsg, COUNTOF(tchMsg));

    bool ok = false;

    BeginWaitCursor(Settings.SaveSettings || bForceSaveSettings, tchMsg);

    ok = OpenSettingsFile(__func__);

    if (ok) {

        if (Globals.bIniFileFromScratch) {
            IniSectionSetString(_W(SAPPNAME), nullptr, nullptr);
        }

        _SaveSettings(bForceSaveSettings);

        if (Globals.bCanSaveIniFile) {
            if (!Settings.SaveRecentFiles) {
                // Cleanup unwanted MRUs
                MRU_Empty(Globals.pFileMRU, false, true);
                MRU_Save(Globals.pFileMRU);
            } else {
                //int const cnt = MRU_Count(Globals.pFileMRU);
                MRU_MergeSave(Globals.pFileMRU, true, Flags.RelativeFileMRU, Flags.PortableMyDocs);
            }

            if (!Settings.SaveFindReplace) {
                // Cleanup unwanted MRUs
                MRU_Empty(Globals.pMRUfind, false, true);
                MRU_Save(Globals.pMRUfind);
                MRU_Empty(Globals.pMRUreplace, false, true);
                MRU_Save(Globals.pMRUreplace);
            } else {
                MRU_MergeSave(Globals.pMRUfind, false, false, false);
                MRU_MergeSave(Globals.pMRUreplace, false, false, false);
            }
        }
    }

    if (Globals.bIniFileFromScratch) {
        Style_CanonicalSectionToIniCache();
    }
    // like Style_SaveSettings() for theme files: styles reach the INI only when settings are saved
    if (Settings.SaveSettings || bForceSaveSettings) {
        if (Globals.uCurrentThemeIndex == 0) {
            Style_ToIniSection(false);
        }
        Style_FileExtToIniSection(false);
    }

    ok = (ok ? CloseSettingsFile(__func__, true) : true);

    Globals.bIniFileFromScratch = false; // INI has content now

    // Release cross-instance save mutex (INI is flushed to disk)
    if (IS_VALID_HANDLE(s_hMtxIniFileSave)) {
        if (dwMtxWait == WAIT_OBJECT_0 || dwMtxWait == WAIT_ABANDONED) {
            ReleaseMutex(s_hMtxIniFileSave);
        }
    }

    // maybe separate INI files for Style-Themes
    if (Globals.uCurrentThemeIndex > 0) {
        Style_SaveSettings(bForceSaveSettings);
    }

    EndWaitCursor();
    return ok;
}



// =============================================================================
//
//  CmdSaveSettingsNow()
//
void CmdSaveSettingsNow()
{
    bool bCreateFailure = false;
    if (Paths.IniFile.empty()) {
        if (!Paths.IniFileDefault.empty()) {
            Paths.IniFile = Paths.IniFileDefault;
            DWORD dwFileSize        = 0UL;
            Globals.bCanSaveIniFile = CreateIniFile(Paths.IniFile.c_str(), &dwFileSize);
            if (Globals.bCanSaveIniFile) {
                Globals.bIniFileFromScratch = (dwFileSize == 0UL);
                Paths.IniFileDefault.clear();
            } else {
                Paths.IniFile.clear();
                Globals.bCanSaveIniFile = false;
                bCreateFailure          = true;
            }
        } else {
            return;
        }
    }
    if (bCreateFailure) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_CREATEINI_FAIL);
        return;
    }
    DWORD dwFileAttributes = 0;
    if (!Globals.bCanSaveIniFile) {
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        DWORD const queried = Path_QueryAttributesPath(Paths.IniFile.c_str(), &attributes);
        if (queried != ERROR_SUCCESS) {
            InfoBoxLastError(Paths.IniFile.c_str(), queried);
            return;
        }
        dwFileAttributes = attributes.dwFileAttributes;
        if (dwFileAttributes == INVALID_FILE_ATTRIBUTES) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_CREATEINI_FAIL);
            return;
        }
        if (dwFileAttributes & FILE_ATTRIBUTE_READONLY) {
            if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_INIFILE_READONLY))) {
                // override read-only attrib; CanAccessPath() below reads whether it worked
                (void)Path_SetFileAttributesPath(Paths.IniFile.c_str(), FILE_ATTRIBUTE_NORMAL);
                Globals.bCanSaveIniFile = CanAccessPath(Paths.IniFile.c_str(), GENERIC_WRITE);
            }
        } else {
            dwFileAttributes = 0; // no need to change the file attributes
        }
    }
    if (Globals.bCanSaveIniFile && SaveAllSettings(true)) {
        InfoBoxLng(MB_ICONINFORMATION, Constants.SuppressKey.MsgSaveSettingsInfo, IDS_MUI_SAVEDSETTINGS);
        if ((dwFileAttributes != 0) && (dwFileAttributes != INVALID_FILE_ATTRIBUTES)) {
            // reset; on failure the INI stays writable, which the CanAccessPath() below records
            (void)Path_SetFileAttributesPath(Paths.IniFile.c_str(), dwFileAttributes);
        }
        Globals.bCanSaveIniFile = CanAccessPath(Paths.IniFile.c_str(), GENERIC_WRITE);
    } else {
        Globals.dwLastError = GetLastError();
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_WRITEINI_FAIL);
        return;
    }
}


// =============================================================================
// =============================================================================


// =============================================================================
//
//  MRU functions
//
LPMRULIST MRU_Create(LPCWSTR pszRegKey, int iFlags, int iSize)
{
    auto pmru = new (std::nothrow) MRULIST{};
    if (pmru) {
        pmru->szRegKey = pszRegKey;
        pmru->iFlags = iFlags;
        pmru->iSize = std::min<int>(iSize, MRU_MAXITEMS);
    }
    return(pmru);
}


bool MRU_Destroy(LPMRULIST pmru)
{
    if (pmru) {
        delete pmru;
        return true;
    }
    return false;
}


static bool _MRU_IsSame(LPMRULIST pmru, LPCWSTR psz1, LPCWSTR psz2)
{
    if (pmru) {
        if (pmru->iFlags & MRU_NOCASE) {
            return StrEqualsOrdinalI(psz1, psz2);
        }
        return (wcscmp(psz1, psz2) == 0);
    }
    return true;
}


bool MRU_Add(LPMRULIST pmru, LPCWSTR pszNew, cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks)
{
    if (pmru) {
        int i = 0;
        for (; i < pmru->iSize; ++i) {
            if (pmru->items[i] && _MRU_IsSame(pmru, pmru->items[i]->c_str(), pszNew)) {
                break;
            }
        }
        i = std::min<int>(i, pmru->iSize - 1);
        // The arguments may alias the entry being replaced.
        std::wstring item(pszNew);
        std::wstring bookMarks(pszBookMarks ? pszBookMarks : L"");

        for (; i > 0; i--) {
            pmru->items[i] = std::move(pmru->items[i - 1]);
            pmru->iEncoding[i] = pmru->iEncoding[i - 1];
            pmru->iCaretPos[i] = pmru->iCaretPos[i - 1];
            pmru->iSelAnchPos[i] = pmru->iSelAnchPos[i - 1];
            pmru->bookMarks[i] = std::move(pmru->bookMarks[i - 1]);
            pmru->bDirty[i] = pmru->bDirty[i - 1];
        }
        pmru->items[0] = std::move(item);
        pmru->iEncoding[0] = iEnc;
        pmru->iCaretPos[0] = (Settings.PreserveCaretPos ? iPos : -1);
        pmru->iSelAnchPos[0] = (Settings.PreserveCaretPos ? iSelAnc : -1);
        pmru->bookMarks[0] = std::move(bookMarks);
        pmru->bDirty[0] = true;
        return true;
    }
    return false;
}


static bool _MRU_FindPathChecked(LPMRULIST pmru, LPCWSTR path, int* iIndex, bool* found)
{
    *iIndex = 0;
    *found = false;
    if (!pmru) { return true; }
    if (!path) { return false; }
    std::wstring target(path);
    bool complete = Path_AbsoluteFromAppText(target, true) == ERROR_SUCCESS;
    if (complete) {
        std::wstring candidate;
        int i = 0;
        for (; i < pmru->iSize; ++i) {
            if (!pmru->items[i]) { break; }
            candidate.assign(*pmru->items[i]);
            if (Path_AbsoluteFromAppText(candidate, true) != ERROR_SUCCESS) {
                complete = false;
                break;
            }
            if (Path_StrgComparePathText(candidate.c_str(), target.c_str()) == 0) {
                *found = true;
                break;
            }
        }
        *iIndex = i;
    }
    if (!complete) { DiagLog(L"MRU path: lookup preparation failed\n"); }
    return complete;
}

bool MRU_FindPath(LPMRULIST pmru, LPCWSTR path, int* iIndex)
{
    bool found = false;
    return _MRU_FindPathChecked(pmru, path, iIndex, &found) && found;
}


static bool _MRU_StorePath(LPMRULIST pmru, int i, LPCWSTR text, bool bRelativePath, bool bUnexpandMyDocs,
                          cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks)
{
    std::wstring item(text);
    if (bRelativePath && Path_RelativeToAppText(item, true, true, bUnexpandMyDocs) != ERROR_SUCCESS) {
        DiagLog(L"MRU path: storage preparation failed\n");
        return false;
    }
    // The incoming bookmarks may alias the entry being replaced.
    std::wstring bookMarks(pszBookMarks ? pszBookMarks : L"");
    i = std::min<int>(i, pmru->iSize - 1);

    for (; i > 0; --i) {
        pmru->items[i] = std::move(pmru->items[i - 1]);
        pmru->iEncoding[i] = pmru->iEncoding[i - 1];
        pmru->iCaretPos[i] = pmru->iCaretPos[i - 1];
        pmru->iSelAnchPos[i] = pmru->iSelAnchPos[i - 1];
        pmru->bookMarks[i] = std::move(pmru->bookMarks[i - 1]);
        pmru->bDirty[i] = pmru->bDirty[i - 1];
    }

    pmru->items[0] = std::move(item);
    pmru->iEncoding[0] = iEnc;
    pmru->iCaretPos[0] = (Settings.PreserveCaretPos ? iPos : -1);
    pmru->iSelAnchPos[0] = (Settings.PreserveCaretPos ? iSelAnc : -1);
    pmru->bookMarks[0] = std::move(bookMarks);
    pmru->bDirty[0] = true;
    return true;
}

bool MRU_AddPathChecked(LPMRULIST pmru, LPCWSTR path, bool bRelativePath, bool bUnexpandMyDocs,
                 cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks, bool* alreadyInList)
{
    if (alreadyInList) { *alreadyInList = false; }
    int index = 0;
    bool found = false;
    if (!pmru || pmru->iSize <= 0 ||
        !_MRU_FindPathChecked(pmru, path, &index, &found) ||
        !_MRU_StorePath(pmru, index, path, bRelativePath, bUnexpandMyDocs, iEnc, iPos, iSelAnc, pszBookMarks)) {
        return false;
    }
    if (alreadyInList) { *alreadyInList = found; }
    return true;
}

bool MRU_AddPath(LPMRULIST pmru, LPCWSTR path, bool bRelativePath, bool bUnexpandMyDocs,
                 cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks)
{
    bool alreadyInList = false;
    return MRU_AddPathChecked(pmru, path, bRelativePath, bUnexpandMyDocs,
        iEnc, iPos, iSelAnc, pszBookMarks, &alreadyInList) && alreadyInList;
}


#pragma warning(push)
#pragma warning(disable : 6385 6386)

static void _MRU_DeleteItemInIniFile(LPCWSTR section, LPMRULIST pmru, const int iIndex)
{
    if (OpenSettingsFile(__func__)) {

        WCHAR wchName[32] = { L'\0' };

        if (pmru->items[iIndex]) {

            StringCchPrintf(wchName, COUNTOF(wchName), L"%.2i", iIndex + 1);
            IniSectionDelete(section, wchName, false);

            if (pmru->iEncoding[iIndex] > 0) {
                StringCchPrintf(wchName, COUNTOF(wchName), L"ENC%.2i", iIndex + 1);
                IniSectionDelete(section, wchName, false);
            }
            if (pmru->iCaretPos[iIndex] >= 0) {
                StringCchPrintf(wchName, COUNTOF(wchName), L"POS%.2i", iIndex + 1);
                IniSectionDelete(section, wchName, false);
            }
            if (pmru->iSelAnchPos[iIndex] >= 0) {
                StringCchPrintf(wchName, COUNTOF(wchName), L"ANC%.2i", iIndex + 1);
                IniSectionDelete(section, wchName, false);
            }
            if (!pmru->bookMarks[iIndex].empty()) {
                StringCchPrintf(wchName, COUNTOF(wchName), L"BMRK%.2i", iIndex + 1);
                IniSectionDelete(section, wchName, false);
            }
        }
        CloseSettingsFile(__func__, true);
    }
}


bool MRU_Delete(LPMRULIST pmru, int iIndex)
{
    if (pmru && iIndex < MRU_MAXITEMS) {
        if (iIndex >= 0 && iIndex < pmru->iSize) {
            
            _MRU_DeleteItemInIniFile(pmru->szRegKey, pmru, iIndex);

            pmru->items[iIndex].reset();
            pmru->bookMarks[iIndex].clear();
            bool bZeroMoved = false;
            for (int i = iIndex; (i < pmru->iSize - 1) && !bZeroMoved; ++i) {
                pmru->items[i] = std::move(pmru->items[i + 1]);
                pmru->iEncoding[i] = pmru->iEncoding[i + 1];
                pmru->iCaretPos[i] = pmru->iCaretPos[i + 1];
                pmru->iSelAnchPos[i] = pmru->iSelAnchPos[i + 1];
                pmru->bookMarks[i] = std::move(pmru->bookMarks[i + 1]);

                bZeroMoved = !pmru->items[i];

                pmru->items[i + 1].reset();
                pmru->iEncoding[i + 1] = 0;
                pmru->iCaretPos[i + 1] = -1;
                pmru->iSelAnchPos[i + 1] = -1;
                pmru->bookMarks[i + 1].clear();
            }
            return true;
        }
    }
    return false;
}

#pragma warning(pop)


bool MRU_Empty(LPMRULIST pmru, bool bExceptLeast, bool bDelete)
{
    if (pmru) {
        if (OpenSettingsFile(__func__)) {

            int const beg = bExceptLeast ? 1 : 0;
            for (int i = beg; i < pmru->iSize; ++i) {
                if (pmru->items[i]) {
                    if (bDelete) {
                        _MRU_DeleteItemInIniFile(pmru->szRegKey, pmru, i);
                    }
                    pmru->items[i].reset();
                    pmru->iEncoding[i] = 0;
                    pmru->iCaretPos[i] = -1;
                    pmru->iSelAnchPos[i] = -1;
                    pmru->bDirty[i] = false;
                    pmru->bookMarks[i].clear();
                }
            }
            CloseSettingsFile(__func__, bDelete);
        }
        return true;
    }
    return false;
}


int MRU_Count(LPMRULIST pmru)
{
    int i = 0;
    while (pmru && i < pmru->iSize && pmru->items[i]) {
        ++i;
    }
    return i;
}


std::wstring MRU_Enum(LPMRULIST pmru, int iIndex)
{
    if (!pmru || iIndex < 0 || iIndex >= pmru->iSize || !pmru->items[iIndex]) {
        return {};
    }
    return *pmru->items[iIndex];
}


bool MRU_Load(LPMRULIST pmru, bool bFileProps)
{
    if (pmru) {
        if (OpenSettingsFile(__func__)) {

            MRU_Empty(pmru, false, false);

            const WCHAR* const RegKey_Section = pmru->szRegKey;
            int n = 0;
            for (int i = 0; i < pmru->iSize; ++i) {
                WCHAR tchName[32] = { L'\0' };
                StringCchPrintf(tchName, COUNTOF(tchName), L"%.2i", i + 1);
                WCHAR tchItem[MRU_FNDRPL_ITEM_LEN] = { L'\0' };
                if (IniSectionGetString(RegKey_Section, tchName, L"", tchItem, COUNTOF(tchItem))) {
                    size_t const len = StringCchLenW(tchItem, 0);
                    if ((len > 1) && (tchItem[0] == L'"') && (tchItem[len - 1] == L'"')) {
                        MoveMemory(tchItem, (tchItem + 1), len * sizeof(WCHAR));
                        tchItem[len - 2] = L'\0'; // clear dangling '"'
                    }
                    pmru->items[n] = tchItem;

                    StringCchPrintf(tchName, COUNTOF(tchName), L"ENC%.2i", i + 1);
                    auto const iCP = static_cast<cpi_enc_t>(IniSectionGetInt(RegKey_Section, tchName, 0));
                    pmru->iEncoding[n] = bFileProps ? static_cast<cpi_enc_t>(Encoding_MapIniSetting(true, iCP)) : 0;

                    StringCchPrintf(tchName, COUNTOF(tchName), L"POS%.2i", i + 1);
                    pmru->iCaretPos[n] = bFileProps ? ((Settings.PreserveCaretPos) ? IniSectionGetInt(RegKey_Section, tchName, 0) : -1) : -1;

                    StringCchPrintf(tchName, COUNTOF(tchName), L"ANC%.2i", i + 1);
                    pmru->iSelAnchPos[n] = bFileProps ? ((Settings.PreserveCaretPos) ? IniSectionGetInt(RegKey_Section, tchName, 0) : -1) : -1;

                    StringCchPrintf(tchName, COUNTOF(tchName), L"BMRK%.2i", i + 1);

                    WCHAR wchBookMarks[MRU_BMRK_SIZE] = { L'\0' };
                    IniSectionGetString(RegKey_Section, tchName, L"", wchBookMarks, COUNTOF(wchBookMarks));
                    if (bFileProps) {
                        pmru->bookMarks[n] = wchBookMarks;
                    }

                    ++n;
                }
            }
            CloseSettingsFile(__func__, false); // read only
            return true;
        }
    }
    return false;
}


void MRU_Save(LPMRULIST pmru)
{
    if (pmru) {
        if (OpenSettingsFile(__func__)) {

            WCHAR tchName[32] = { L'\0' };
            WCHAR tchItem[MRU_FNDRPL_ITEM_LEN] = { L'\0' };

            const WCHAR* const RegKey_Section = pmru->szRegKey;
            IniSectionClear(pmru->szRegKey, false);

            for (int i = 0; i < pmru->iSize; ++i) {
                if (pmru->items[i]) {
                    StringCchPrintf(tchName, COUNTOF(tchName), L"%.2i", i + 1);
                    StringCchPrintf(tchItem, COUNTOF(tchItem), L"\"%s\"", pmru->items[i]->c_str());
                    IniSectionSetString(RegKey_Section, tchName, tchItem);

                    if (pmru->iEncoding[i] > 0) {
                        StringCchPrintf(tchName, COUNTOF(tchName), L"ENC%.2i", i + 1);
                        auto const iCP = Encoding_MapIniSetting(false, static_cast<int>(pmru->iEncoding[i]));
                        IniSectionSetInt(RegKey_Section, tchName, iCP);
                    }
                    if (pmru->iCaretPos[i] >= 0) {
                        StringCchPrintf(tchName, COUNTOF(tchName), L"POS%.2i", i + 1);
                        IniSectionSetPos(RegKey_Section, tchName, pmru->iCaretPos[i]);
                    }
                    if (pmru->iSelAnchPos[i] >= 0) {
                        StringCchPrintf(tchName, COUNTOF(tchName), L"ANC%.2i", i + 1);
                        IniSectionSetPos(RegKey_Section, tchName, pmru->iSelAnchPos[i]);
                    }
                    if (!pmru->bookMarks[i].empty()) {
                        StringCchPrintf(tchName, COUNTOF(tchName), L"BMRK%.2i", i + 1);
                        IniSectionSetString(RegKey_Section, tchName, pmru->bookMarks[i].c_str());
                    }
                }
            }
            CloseSettingsFile(__func__, true);
        }
    }
}


bool MRU_MergeSave(LPMRULIST pmru, bool bAddFiles, bool bRelativePath, bool bUnexpandMyDocs)
{
    if (pmru) {
        if (OpenSettingsFile(__func__)) {

            LPMRULIST pmruBase = MRU_Create(pmru->szRegKey, pmru->iFlags, pmru->iSize);
            if (!pmruBase || !MRU_Load(pmruBase, bAddFiles)) {
                MRU_Destroy(pmruBase);
                CloseSettingsFile(__func__, false);
                DiagLog(L"MRU: merge base unavailable\n");
                return false;
            }

            if (bAddFiles) {
                std::wstring item;
                for (int i = pmru->iSize - 1; i >= 0; i--) {
                    if (pmru->items[i]) {
                        item.assign(*pmru->items[i]);
                        if (Path_AbsoluteFromAppText(item, true) != ERROR_SUCCESS) {
                            DiagLog(L"MRU path: merge preparation failed\n");
                            continue;
                        }

                        int  idxInBase  = 0;
                        bool bInBase = false;
                        if (!_MRU_FindPathChecked(pmruBase, item.c_str(), &idxInBase, &bInBase)) { continue; }

                        // Preserve metadata from the INI if this session did not visit the file.
                        bool const useBase = bInBase && !pmru->bDirty[i];
                        LPMRULIST const props = useBase ? pmruBase : pmru;
                        int const slot = useBase ? idxInBase : i;
                        _MRU_StorePath(pmruBase, idxInBase, item.c_str(), bRelativePath, bUnexpandMyDocs,
                                       props->iEncoding[slot], props->iCaretPos[slot],
                                       props->iSelAnchPos[slot], props->bookMarks[slot].c_str());
                    }
                }
            }
            else {
                for (int i = pmru->iSize - 1; i >= 0; i--) {
                    if (pmru->items[i])
                        MRU_Add(pmruBase, pmru->items[i]->c_str(),
                                pmru->iEncoding[i], pmru->iCaretPos[i], pmru->iSelAnchPos[i], pmru->bookMarks[i].c_str());
                }
            }

            MRU_Save(pmruBase);
            MRU_Destroy(pmruBase);
            pmruBase = nullptr;

            CloseSettingsFile(__func__, true);

            return true;
        }
    }
    return false;
}


// ////////////////////////////////////////////////////////////////////////////
// Some C++ Extentions for Notepad3
// ////////////////////////////////////////////////////////////////////////////

// =============================================================================
//
//  EditSetDocumentOptions() - Swap in an empty document when the text needs other document options
//
//  FileLoadWarningMB=0 turns the reduced mode off, as it does the load warning.
//  Per-document state that is not set again on every load moves to the new document;
//  the caller prepares it (file variables, undo history, read-only state) afterwards.
//
void EditSetDocumentOptions(HWND hwnd, DocPosU lenText)
{
    DocPosU const reducedFrom = static_cast<DocPosU>(Settings2.FileLoadWarningMB) << 20;
    bool const bLargeFileLoaded = (reducedFrom != 0) && (lenText >= reducedFrom);
    bool const bLargerThan2GB = (lenText >= (static_cast<DocPosU>(INT32_MAX)));
    int const  docOptions = bLargeFileLoaded ? (bLargerThan2GB ? SC_DOCUMENTOPTION_TEXT_LARGE : SC_DOCUMENTOPTION_STYLES_NONE)
                                             : SC_DOCUMENTOPTION_DEFAULT;
    if (SciCall_GetDocumentOptions() == docOptions) {
        return;
    }
    int const  eolMode = SciCall_GetEOLMode();
    int const  charCategoryOpt = SciCall_GetCharacterCategoryOptimization();
    bool const bUndoCollection = SciCall_GetUndoCollection();
    int const  changeHistory = SciCall_GetChangeHistory();

    LimitNotifyEvents();
    sptr_t const pNewDocumentPtr = SciCall_CreateDocument(lenText, docOptions);
    SciCall_SetDocPointer(pNewDocumentPtr); // 0: a default document
    if (pNewDocumentPtr) {
        SciCall_ReleaseDocument(pNewDocumentPtr);
    }
    SciCall_SetEOLMode(eolMode);
    SciCall_SetCharacterCategoryOptimization(charCategoryOpt);
    EditReducedWordSeparatorSet(hwnd, Settings.AccelWordNavigation);
    SciCall_SetUndoCollection(bUndoCollection);
    SciCall_SetChangeHistory(changeHistory);
    RestoreNotifyEvents();
}


// =============================================================================
//
//  EditSetDocumentBuffer() - Set Document Buffer for Scintilla Edit Component
//
void EditSetDocumentBuffer(const char* lpstrText, DocPosU lenText, bool reload)
{
    LimitNotifyEvents();
    bool const bReadOnly = SciCall_GetReadOnly();
    SciCall_SetReadOnly(false);
    if (!lpstrText || (lenText == 0)) {
        SciCall_ClearAll();
    }
    else {
        SciCall_TargetWholeDocument();
        if (reload) {
            SciCall_ReplaceTargetMinimal(lenText, lpstrText);
        }
        else {
            SciCall_ReplaceTarget(lenText, lpstrText);
        }
    }
    SciCall_SetReadOnly(bReadOnly);
    RestoreNotifyEvents();
}
