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
#include "IniFile.h"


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

inline DocPos IniSectionGetPos(LPCWSTR lpSectionName, LPCWSTR lpKeyName, DocPos posDefault)
{
    return static_cast<DocPos>(IniSectionGetLongLong(lpSectionName, lpKeyName, posDefault));
}

inline bool IniSectionSetPos(LPCWSTR lpSectionName, LPCWSTR lpKeyName, DocPos posValue)
{
    return IniSectionSetLongLong(lpSectionName, lpKeyName, posValue);
}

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
// The active INI is a redirecting INI whose target could not be created: it is loaded, never written,
// and a child process must rediscover it (a /f argument skips the redirect).
bool IsLoadOnlyIniFile();
[[nodiscard]] bool CreateIniFile(LPCWSTR iniPath, DWORD* pdwFileSize_out);


#endif //_NP3_CONFIG_H_
