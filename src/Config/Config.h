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
bool CanAccessPathWithPolicy(LPCWSTR path, DWORD genericAccessRights, bool loadOnly);
// The active INI is a redirecting INI whose target could not be created: it is loaded, never written,
// and a child process must rediscover it (a /f argument skips the redirect).
bool IsLoadOnlyIniFile();
[[nodiscard]] bool CreateIniFile(LPCWSTR iniPath, DWORD* pdwFileSize_out);

// Steps of the INI lookup and of the path settings, with external linkage for the unit tests.
bool _IsLoadOnlyIniFile(LPCWSTR path);
bool _CheckAndSetIniFile(std::wstring& path);
bool _HandleIniFileRedirect(LPCWSTR lpszSecName, LPCWSTR lpszKeyName, std::wstring& path, int maxDepth);
void _LoadRedirectDefaultDirectory(LPCWSTR ini);
bool _PrepareDefaultDirectory(std::wstring& target, LPCWSTR source, LPCWSTR key,
                              bool trimQuotes, bool canonicalize, bool keepEmpty);
bool _LoadToolSetting(std::wstring& target, LPCWSTR section, LPCWSTR key);
bool _LoadDirectorySetting(std::wstring& target, std::wstring& defaultTarget, REFKNOWNFOLDERID folder,
                           LPCWSTR fallback, LPCWSTR section, LPCWSTR key);
bool _SavePathSettingText(LPCWSTR section, LPCWSTR key, LPCWSTR value, bool relative);


#endif //_NP3_CONFIG_H_
