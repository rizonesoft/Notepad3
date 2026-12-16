// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* IniFile.cpp                                                                 *
*   INI file access over SimpleIni, shared by Notepad3 and MiniPath           *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#define NOMINMAX
#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
#include <windows.h>
#include <strsafe.h>

#include <algorithm>
#include <memory>
#include <new>
#include <string>

#include "../PathLib.h"
#include "SimpleIni.h"
#include "IniFile.h"

// ============================================================================

constexpr bool const s_bIsUTF8 = true;
constexpr bool const s_bWriteSIG = true; // IniFileSetXXX()
constexpr bool const s_bUseMultiKey = false;
constexpr bool const s_bUseMultiLine = true; // find/replace with line breaks
constexpr bool const s_bSetSpaces = false;

constexpr bool SI_Success(const SI_Error rc) noexcept
{
    return ((rc == SI_Error::SI_OK) || (rc == SI_Error::SI_UPDATED) || (rc == SI_Error::SI_INSERTED));
};

static bool _IsEmpty(LPCSTR s) { return !s || !*s; }
static bool _IsEmpty(LPCWSTR s) { return !s || !*s; }
static bool _IsValidHandle(HANDLE h) { return h && (h != INVALID_HANDLE_VALUE); }

// A failed read falls back to defaults, and a failed immediate update keeps the setting for the session:
// only the first of each in a session is shown, later ones go to the debugger output.
// Every failed write lock is shown.
static bool s_bReadLockFailureShown = false;
static bool s_bUpdateFailureShown = false;

static void _ReportIniFileErrorOnce(bool& shown, LPCWSTR operation, LPCWSTR path, LPCWSTR detail, DWORD error)
{
    if (shown) {
        std::wstring line(operation);
        line += L'(';
        line += path;
        line += L"): ";
        line += detail;
        line += L" error " + std::to_wstring(error) + L'\n';
        OutputDebugStringW(line.c_str());
        return;
    }
    shown = true;
    ReportIniFileError(operation, path, detail, error);
}

static void _ReportIniFileLockError(LPCWSTR operation, LPCWSTR path, LPCWSTR detail, DWORD error, bool write)
{
    if (write) {
        ReportIniFileError(operation, path, detail, error);
    } else {
        _ReportIniFileErrorOnce(s_bReadLockFailureShown, operation, path, detail, error);
    }
}

static HANDLE _AcquireIniFileLock(LPCWSTR path, OVERLAPPED& overlapped, bool write)
{
    if (_IsEmpty(path)) {
        return INVALID_HANDLE_VALUE;
    }

    LPCWSTR const operation = write ? L"AcquireWriteFileLock" : L"AcquireReadFileLock";
    HANDLE const hFile = CreateFile(path, write ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    write ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!_IsValidHandle(hFile)) {
        _ReportIniFileLockError(operation, path, L"INVALID FILE HANDLE!", GetLastError(), write);
        return INVALID_HANDLE_VALUE;
    }

    if (LockFileEx(hFile, write ? LOCKFILE_EXCLUSIVE_LOCK : 0, 0, MAXDWORD, 0, &overlapped)) {
        return hFile;
    }

    DWORD const error = GetLastError();
    CloseHandle(hFile);
    _ReportIniFileLockError(operation, path,
                            write ? L"NO EXCLUSIVE LOCK ACQUIRED!" : L"NO READER LOCK ACQUIRED!", error, write);
    return INVALID_HANDLE_VALUE;
}

static HANDLE AcquireWriteFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    return _AcquireIniFileLock(lpIniFilePath, rOvrLpd, true);
}

static HANDLE AcquireReadFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd)
{
    return _AcquireIniFileLock(lpIniFilePath, rOvrLpd, false);
}

// ----------------------------------------------------------------------------

// _SaveIniFile() reports a failed write or flush; closing the handle releases the lock in any case.
static void ReleaseFileLock(HANDLE hFile, OVERLAPPED& rOvrLpd)
{
    if (_IsValidHandle(hFile)) {
        FlushFileBuffers(hFile);
        UnlockFileEx(hFile, 0, MAXDWORD, 0, &rOvrLpd);
        CloseHandle(hFile);
    }
}


static bool _SetIniFileSize(HANDLE hFile, DWORD size)
{
    LARGE_INTEGER position = {};
    position.QuadPart = size;
    return SetFilePointerEx(hFile, position, nullptr, FILE_BEGIN) && SetEndOfFile(hFile);
}

static bool _WriteIniFileContent(HANDLE hFile, const char* data, DWORD size)
{
    DWORD written = 0;
    return SetFilePointerEx(hFile, {}, nullptr, FILE_BEGIN) &&
           (!size || (WriteFile(hFile, data, size, &written, nullptr) && (written == size))) &&
           SetEndOfFile(hFile) && FlushFileBuffers(hFile);
}

// Saves ini over the locked file. A failure leaves the previous content: the new size is reserved
// before anything is modified, and the previous bytes are written back after a failed write.
static bool _SaveIniFile(const CSimpleIni& ini, HANDLE hFile)
{
    std::string data;
    if (!SI_Success(ini.Save(data, s_bWriteSIG))) {
        return false;
    }
    LARGE_INTEGER fileSize = {};
    if ((data.size() > SI_MAX_FILE_SIZE) || !GetFileSizeEx(hFile, &fileSize) ||
        (static_cast<unsigned long long>(fileSize.QuadPart) > SI_MAX_FILE_SIZE)) {
        return false;
    }
    auto const newSize = static_cast<DWORD>(data.size());
    auto const oldSize = static_cast<DWORD>(fileSize.QuadPart);

    std::unique_ptr<char[]> const previous(new (std::nothrow) char[oldSize + 1]);
    DWORD read = 0;
    if (!previous || !SetFilePointerEx(hFile, {}, nullptr, FILE_BEGIN) ||
        (oldSize && (!ReadFile(hFile, previous.get(), oldSize, &read, nullptr) || (read != oldSize)))) {
        return false;
    }

    if ((newSize > oldSize) && !_SetIniFileSize(hFile, newSize)) {
        DWORD const error = GetLastError();
        _SetIniFileSize(hFile, oldSize);
        SetLastError(error);
        return false;
    }
    if (!_WriteIniFileContent(hFile, data.data(), newSize)) {
        DWORD const error = GetLastError();
        _WriteIniFileContent(hFile, previous.get(), oldSize);
        SetLastError(error);
        return false;
    }
    return true;
}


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
    size_t copied = (std::min)(length, count - 1);
    // a cut never splits a surrogate pair; a value that fits is copied whole
    if ((copied < length) && copied && value[copied - 1] >= 0xD800 && value[copied - 1] <= 0xDBFF) {
        --copied;
    }
    StringCchCopyNW(output, count, value, copied);
    return copied;
}

bool CopyToTmpCache(LPCSTR lpIniFileResource) {
    if (_IsEmpty(lpIniFileResource)) {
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
    if (_IsEmpty(iniPath)) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    if ((Path_QueryAttributesPath(iniPath, &attributes) != ERROR_SUCCESS) || !IsExistingFile(attributes.dwFileAttributes)) {
        return false;
    }

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    OVERLAPPED ovrLpd = {};
    HANDLE     hIniFile = AcquireReadFileLock(iniPath, ovrLpd);

    if (!_IsValidHandle(hIniFile)) {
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
    if (!s_bIniFileCacheLoaded || _IsEmpty(iniPath)) {
        return false;
    }

    OVERLAPPED ovrLpd = {};
    HANDLE hIniFile = AcquireWriteFileLock(iniPath, ovrLpd);

    if (!_IsValidHandle(hIniFile)) {
        return false;
    }

    s_INI.SetSpaces(s_bSetSpaces);
    s_INI.SetMultiLine(s_bUseMultiLine);

    bool const res = _SaveIniFile(s_INI, hIniFile);

    ReleaseFileLock(hIniFile, ovrLpd);

    return res;
}


// =============================================================================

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

// Copies first, so source may point into value.
static size_t _AssignIniValue(std::wstring& value, LPCWSTR source)
{
    std::wstring copy(source ? source : L"");
    value.swap(copy);
    return value.size();
}

size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault, std::wstring& value)
{
    return _AssignIniValue(value, IniSectionGetValue(lpSectionName, lpKeyName, lpDefault));
}

LPCWSTR IniSectionGetValue(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault)
{
    return s_INI.GetValue(lpSectionName, lpKeyName, lpDefault);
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


#if 0 // unused
double IniSectionGetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dDefault)
{
    bool bHasMultiple = false;
    double const dValue = s_INI.GetDoubleValue(lpSectionName, lpKeyName, dDefault, &bHasMultiple);
    //assert(!bHasMultiple);
    return dValue;
}
// ============================================================================
#endif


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

#if 0 // unused
bool IniSectionSetHex(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue)
{
    SI_Error const rc = s_INI.SetLongValue(lpSectionName, lpKeyName, static_cast<long>(iValue), nullptr, true, !s_bUseMultiKey);
    return SI_Success(rc);
}
#endif
// ============================================================================


#if 0 // unused
bool IniSectionSetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dValue)
{
    SI_Error const rc = s_INI.SetDoubleValue(lpSectionName, lpKeyName, dValue, nullptr, !s_bUseMultiKey);
    return SI_Success(rc);
}
// ============================================================================
#endif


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

#if 0 // unused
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
#endif


// ============================================================================
// ============================================================================


// Loads iniPath under a read lock and returns read(ini); fallback stands in when the file cannot be loaded.
// read must copy what it returns: ini ends with the call.
template <typename T, typename Read>
static T _ReadIniFile(LPCWSTR iniPath, T fallback, Read read)
{
    if (_IsEmpty(iniPath)) {
        return fallback;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);

    OVERLAPPED ovrLpd = {};
    HANDLE const hFile = AcquireReadFileLock(iniPath, ovrLpd);
    if (!_IsValidHandle(hFile)) {
        return fallback;
    }

    SI_Error const rc = Ini.LoadFile(hFile);
    ReleaseFileLock(hFile, ovrLpd);

    return SI_Success(rc) ? read(Ini) : fallback;
}

// Loads iniPath under a write lock, applies change(ini) and saves; a failed load or change saves nothing.
template <typename Change>
static bool _UpdateIniFile(LPCWSTR iniPath, Change change)
{
    if (_IsEmpty(iniPath)) {
        return false;
    }

    CSimpleIni Ini(s_bIsUTF8, s_bUseMultiKey, s_bUseMultiLine);
    Ini.SetSpaces(s_bSetSpaces);

    OVERLAPPED ovrLpd = {};
    HANDLE const hFile = AcquireWriteFileLock(iniPath, ovrLpd);
    if (!_IsValidHandle(hFile)) {
        return false;
    }

    bool const saved = SI_Success(Ini.LoadFile(hFile)) && change(Ini) && _SaveIniFile(Ini, hFile);
    DWORD const error = GetLastError();
    ReleaseFileLock(hFile, ovrLpd);

    if (!saved) {
        _ReportIniFileErrorOnce(s_bUpdateFailureShown, L"UpdateIniFile", iniPath, L"SETTING NOT SAVED!",
                                (error != ERROR_SUCCESS) ? error : ERROR_WRITE_FAULT);
    }
    return saved;
}
// ============================================================================


size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        LPWSTR lpReturnedString, size_t cchReturnedString)
{
    bool const loaded = _ReadIniFile(iniPath, false, [&](const CSimpleIni& ini) {
        StringCchCopy(lpReturnedString, cchReturnedString, ini.GetValue(lpSectionName, lpKeyName, lpDefault));
        return true;
    });
    if (!loaded) {
        StringCchCopy(lpReturnedString, cchReturnedString, lpDefault);
    }
    return wcsnlen(lpReturnedString, cchReturnedString);
}

size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        std::wstring& value)
{
    std::wstring read;
    bool const loaded = _ReadIniFile(iniPath, false, [&](const CSimpleIni& ini) {
        read.assign(ini.GetValue(lpSectionName, lpKeyName, lpDefault ? lpDefault : L""));
        return true;
    });
    return _AssignIniValue(value, loaded ? read.c_str() : lpDefault);
}
// ============================================================================


bool IniFileSetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString)
{
    return _UpdateIniFile(iniPath, [&](CSimpleIni& ini) {
        return SI_Success(ini.SetValue(lpSectionName, lpKeyName, lpString, nullptr, !s_bUseMultiKey));
    });
}
// ============================================================================


long IniFileGetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault)
{
    return _ReadIniFile(iniPath, lDefault, [&](const CSimpleIni& ini) {
        return ini.GetLongValue(lpSectionName, lpKeyName, lDefault);
    });
}
// ============================================================================


bool IniFileSetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lValue)
{
    return _UpdateIniFile(iniPath, [&](CSimpleIni& ini) {
        return SI_Success(ini.SetLongValue(lpSectionName, lpKeyName, lValue, nullptr, false, !s_bUseMultiKey));
    });
}
// ============================================================================


#if 0 // unused
bool IniFileGetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault)
{
    return _ReadIniFile(iniPath, bDefault, [&](const CSimpleIni& ini) {
        return ini.GetBoolValue(lpSectionName, lpKeyName, bDefault);
    });
}
// ============================================================================
#endif


bool IniFileSetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue)
{
    return _UpdateIniFile(iniPath, [&](CSimpleIni& ini) {
        return SI_Success(ini.SetBoolValue(lpSectionName, lpKeyName, bValue, nullptr, !s_bUseMultiKey));
    });
}
// ============================================================================


bool IniFileDelete(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty)
{
    return _UpdateIniFile(iniPath, [&](CSimpleIni& ini) {
        ini.Delete(lpSectionName, lpKeyName, bRemoveEmpty); // a missing key still saves
        return true;
    });
}
// ============================================================================


bool IniFileIterateSection(LPCWSTR iniPath, LPCWSTR lpSectionName, IterSectionFunc_t callBack)
{
    return _ReadIniFile(iniPath, false, [&](const CSimpleIni& ini) {
        CSimpleIniW::TNamesDepend keyList;
        ini.GetAllKeys(lpSectionName, keyList);
        keyList.sort(CSimpleIniW::Entry::LoadOrder());

        for (const auto& key : keyList) {
            callBack(key.pItem, ini.GetValue(lpSectionName, key.pItem, L""));
        }
        return true;
    });
}
// ============================================================================



// =============================================================================
