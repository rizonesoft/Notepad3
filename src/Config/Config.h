// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Config.h                                                                    *
*   Methods to read and write configuration                                   *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_CONFIG_H_
#define _NP3_CONFIG_H_


#include "TypeDefs.h"
#include "PathLib.h"
#include "Helpers.h"


//==== Ini-File Handling =============================================

void LoadSettings();
void ApplyPrintColorModeDefault();
bool SaveWindowPositionSettings(bool bClearSettings);
bool SaveAllSettings(bool bForceSaveSettings);
void CmdSaveSettingsNow();

void InitIniFileSaveMutex();
void CloseIniFileSaveMutex();

bool OpenSettingsFile(LPCSTR fctname);
bool CloseSettingsFile(LPCSTR fctname, bool bSaveSettings);

// ----------------------------------------------------------------------------

bool CopyToTmpCache(LPCSTR lpIniFileResource);
size_t TmpCacheGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
    LPWSTR lpReturnedString, const size_t cchReturnedString);
bool TmpCacheSetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpString);
bool ResetTmpCache();

// ----------------------------------------------------------------------------

bool IsIniFileCached();
bool ResetIniFileCache();

size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                           LPWSTR lpReturnedString, const size_t cchReturnedString);
size_t IniSectionGetString(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault, std::wstring& value);
size_t IniSectionGetStringNoQuotes(LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                                   LPWSTR lpReturnedString, const size_t cchReturnedString);
int IniSectionGetInt(LPCWSTR lpSectionName, LPCWSTR lpKeyName, int iDefault);
long IniSectionGetLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long lDefault);
long long IniSectionGetLongLong(LPCWSTR lpSectionName, LPCWSTR lpKeyName, long long llDefault);
#if 0 // unused
double IniSectionGetDouble(LPCWSTR lpSectionName, LPCWSTR lpKeyName, double dDefault);
#endif
bool IniSectionGetBool(LPCWSTR lpSectionName, LPCWSTR lpKeyName, bool bDefault);

inline DocPos IniSectionGetPos(LPCWSTR lpSectionName, LPCWSTR lpKeyName, DocPos posDefault)
{
    return static_cast<DocPos>(IniSectionGetLongLong(lpSectionName, lpKeyName, posDefault));
}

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

inline bool IniSectionSetPos(LPCWSTR lpSectionName, LPCWSTR lpKeyName, DocPos posValue)
{
    return IniSectionSetLongLong(lpSectionName, lpKeyName, posValue);
}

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

// ----------------------------------------------------------------------------

//==== MRU Functions ==========================================================

void AddFilePathToRecentDocs(LPCWSTR path);
//void ClearDestinationsOnRecentDocs();

LPMRULIST MRU_Create(LPCWSTR pszRegKey, int iFlags, int iSize);
bool      MRU_Destroy(LPMRULIST pmru);
bool      MRU_Add(LPMRULIST pmru, LPCWSTR pszNew, cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks);
bool      MRU_FindPath(LPMRULIST pmru, LPCWSTR path, int* iIndex);
bool      MRU_AddPath(LPMRULIST pmru, LPCWSTR path, bool bRelativePath, bool bUnexpandMyDocs, cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks);
[[nodiscard]] bool MRU_AddPathChecked(LPMRULIST pmru, LPCWSTR path, bool bRelativePath, bool bUnexpandMyDocs, cpi_enc_t iEnc, DocPos iPos, DocPos iSelAnc, LPCWSTR pszBookMarks, bool* alreadyInList);
bool      MRU_Delete(LPMRULIST pmru, int iIndex);
bool      MRU_Empty(LPMRULIST pmru, bool bExceptLeast, bool bDelete);
int       MRU_Count(LPMRULIST pmru);
std::wstring MRU_Enum(LPMRULIST pmru, int iIndex); // empty for a missing entry
bool      MRU_Load(LPMRULIST pmru, bool bFileProps);
void      MRU_Save(LPMRULIST pmru);
bool      MRU_MergeSave(LPMRULIST pmru, bool bAddFiles, bool bRelativePath, bool bUnexpandMyDocs);

// ----------------------------------------------------------------------------

extern const WCHAR* const g_CodeFontPrioList[10];
extern const WCHAR* const g_TextFontPrioList[7];


//==== Ini-File Handling ======================================================

// An empty or null INI path means "no settings file".
// Return whether the INI file was found or is present; a missing file is not an error.
bool FindIniFile();
bool TestIniFile();
bool CanAccessPath(LPCWSTR path, DWORD genericAccessRights);
[[nodiscard]] bool CreateIniFile(LPCWSTR iniPath, DWORD* pdwFileSize_out);

bool LoadIniFileCache(LPCWSTR iniPath);
bool SaveIniFileCache(LPCWSTR iniPath);

// ==========================================
// open file , get/set value, save(set) file
// ==========================================

size_t IniFileGetString(LPCWSTR iniPath, LPCWSTR lpSectionName, LPCWSTR lpKeyName, LPCWSTR lpDefault,
                        LPWSTR lpReturnedString, size_t cchReturnedString);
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
#if 0 // unused
[[nodiscard]] bool IniFileIterateSection(LPCWSTR iniPath, LPCWSTR lpSectionName, IterSectionFunc_t callBack);
#endif



#endif //_NP3_CONFIG_H_
