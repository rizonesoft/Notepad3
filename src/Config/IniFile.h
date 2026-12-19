// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* IniFile.h                                                                   *
*   INI file access over SimpleIni, shared by Notepad3 and MiniPath           *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_INIFILE_H_
#define _NP3_INIFILE_H_

#include "../TargetVersion.h"
#include <windows.h>
#include <string>

// Each program defines it: shows a failed INI file access to the user.
void ReportIniFileError(LPCWSTR operation, LPCWSTR path, LPCWSTR detail, DWORD error);

// Open and lock the INI file; INVALID_HANDLE_VALUE for an empty path or after a reported failure.
HANDLE AcquireWriteFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd);
HANDLE AcquireReadFileLock(LPCWSTR lpIniFilePath, OVERLAPPED& rOvrLpd);

// ----------------------------------------------------------------------------

bool CopyToTmpCache(LPCSTR lpIniFileResource);
size_t TmpCacheGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
    LPWSTR lpReturnedString, const size_t cchReturnedString);
bool TmpCacheSetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString);
bool ResetTmpCache();

// ----------------------------------------------------------------------------

// LoadIniFileCache() adds to the cache: reset it first.
bool LoadIniFileCache(LPCWSTR iniPath);
bool SaveIniFileCache(LPCWSTR iniPath);
bool IsIniFileCached();
bool ResetIniFileCache();

size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                           LPWSTR lpReturnedString, const size_t cchReturnedString);
// lpDefault may point into value.
size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault, std::wstring& value);
// The cached value or lpDefault; valid until the cache changes.
LPCWSTR IniSectionGetValue(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault);
size_t IniSectionGetStringNoQuotes(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                   LPWSTR lpReturnedString, const size_t cchReturnedString);
int IniSectionGetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iDefault);
long IniSectionGetLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault);
long long IniSectionGetLongLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long long llDefault);
#if 0 // unused
double IniSectionGetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dDefault);
#endif
bool IniSectionGetBool(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault);

// ----------------------------------------------------------------------------

bool IniSectionSetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString);
bool IniSectionSetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue);
bool IniSectionSetLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lValue);
bool IniSectionSetLongLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long long llValue);
#if 0 // unused
bool IniSectionSetHex(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iValue);
bool IniSectionSetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dValue);
#endif
bool IniSectionSetBool(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue);

// ----------------------------------------------------------------------------

//  IniSectionDeleteValue():
//
//  lpSectionName   Section to delete key from, or if
//                  a_pKey is NULL, the section to remove.
//  lpKeyName       Key to remove from the section.Set to
//                  NULL to remove the entire section.
//  bRemoveEmpty    If the section is empty after this key has
//                  been deleted, should the empty section be removed ?
//
bool IniSectionDelete(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty);
bool IniSectionClear(LPCWSTR lpSectionName, bool bRemoveEmpty);
int  IniSectionGetKeyCount(LPCWSTR lpSectionName);
#if 0 // unused
bool IniClearAllSections(LPCWSTR lpPrefix, bool bRemoveEmpty);
#endif

// ==========================================
// open file , get/set value, save(set) file
// ==========================================

size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        LPWSTR lpReturnedString, size_t cchReturnedString);
// lpDefault may point into value.
size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        std::wstring& value);
bool   IniFileSetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString);

long IniFileGetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault);
bool IniFileSetLong(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lValue);

#if 0 // unused
bool IniFileGetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault);
#endif
bool IniFileSetBool(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bValue);

//  IniFileDeleteValue():
//
//  lpSectionName   Section to delete key from, or if
//                  a_pKey is NULL, the section to remove.
//  lpKeyName       Key to remove from the section.Set to
//                  NULL to remove the entire section.
//  bRemoveEmpty    If the section is empty after this key has
//                  been deleted, should the empty section be removed ?
//
bool IniFileDelete(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bRemoveEmpty);

//  IniFileIterateSection():
//
using IterSectionFunc_t = void (CALLBACK*)(LPCWSTR key, LPCWSTR value);
bool IniFileIterateSection(LPCWSTR iniPath, LPCWSTR lpSectionName, IterSectionFunc_t callBack);

#endif //_NP3_INIFILE_H_
