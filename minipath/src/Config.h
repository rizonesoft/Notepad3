// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath                                                                    *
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
#ifndef _MINIPATH_CONFIG_H_
#define _MINIPATH_CONFIG_H_



#include "Helpers.h"
#include "..\..\src\Config\IniFile.h"

//==== Ini-File Handling =============================================

void InitDefaultSettings();
void LoadSettings();
void SaveSettings(bool);
void LoadFlags();
int  CheckIniFile(std::wstring&, LPCWSTR);
int  CheckIniFileRedirect(LPCWSTR, LPCWSTR, std::wstring&, LPCWSTR);
int  FindIniFile();
int  TestIniFile();
int  CreateIniFile();

// ----------------------------------------------------------------------------

// Resets the INI file cache when the scope ends.
class IniCacheResetGuard
{
public:
    IniCacheResetGuard() = default;
    ~IniCacheResetGuard() { ResetIniFileCache(); }
    IniCacheResetGuard(const IniCacheResetGuard&) = delete;
    IniCacheResetGuard& operator=(const IniCacheResetGuard&) = delete;
};

// Saves the INI file cache to lpIniFilePath and resets it when the scope ends.
class IniCacheSaveGuard
{
public:
    explicit IniCacheSaveGuard(LPCWSTR lpIniFilePath) : _path(lpIniFilePath) {}
    ~IniCacheSaveGuard() { SaveIniFileCache(_path); ResetIniFileCache(); }
    IniCacheSaveGuard(const IniCacheSaveGuard&) = delete;
    IniCacheSaveGuard& operator=(const IniCacheSaveGuard&) = delete;

private:
    LPCWSTR const _path;
};



#endif //_MINIPATH_CONFIG_H_
