#pragma once
#define NOMINMAX 1
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <strsafe.h>
#include <string>
#include "Dlapi.h"
#include "Dialogs.h"
#include "minipath.h"
#include "Config.h"
#include "PathLib.h"

// The test's folders below the test executable; the known folders the fakes hand out.
extern std::wstring testBase;
extern std::wstring documentsDir;
extern std::wstring appDataDir;
extern std::wstring profileDir;
extern std::wstring desktopDir;
extern std::wstring favoritesDir;
// On another drive, so application-relative paths stay relative.
extern std::wstring programsDir;

// The faked module path and its directory.
extern std::wstring modulePath;
extern std::wstring appDir;

// Each cuts a write to half its bytes and fails it.
extern int writeFailures;
// Each fails a SetEndOfFile() before the size changes.
extern int resizeFailures;
// MsgBoxLastError calls.
extern int messageBoxes;

// Resets every fake above, the INI cache, MiniPath's INI paths and settings, and fakes the module in testBase\app.
void ResetFakes();

// Fakes the module dir\exeName and creates dir.
void SetApp(const std::wstring& dir, LPCWSTR exeName = L"minipath.exe");
void MakeDir(const std::wstring& dir);
// An empty directory testBase\name, removing what an earlier run of the case left.
std::wstring FreshDir(const std::wstring& name);
bool Exists(const std::wstring& path);
void WriteText(const std::wstring& path, const char* text);
std::string ReadText(const std::wstring& path);
// The value of key, or "<none>".
std::wstring IniGet(const std::wstring& file, LPCWSTR section, LPCWSTR key);
// Loads the settings from ini with Notepad3's INI np3Ini.
void LoadFrom(const std::wstring& ini, const std::wstring& np3Ini);
