// What Config.cpp uses from product files pathlib_tests does not link, for the config suite.
#include "ConfigFakes.h"
#include "Fakes.h"
#include "Dialogs.h"
#include "Edit.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Styles.h"
#include <cstdarg>

CONSTANTS_T const Constants = { 2, L"minipath.exe", L"grepWin.exe", L"Settings", L"Settings2", L"Window", L"Styles",
                                L"Suppressed Messages" };
FLAGS_T DefaultFlags{};
SETTINGS_T Defaults{};
FOCUSEDVIEW_T FocusedView{};
FILEWATCHING_T FileWatching{};
WININFO g_IniWinInfo{};
sectors_t<bool> g_iStatusbarVisible{};
sectors_t<int> g_iStatusbarWidthSpec{};
sectors_t<int> g_vSBSOrder{};
std::wstring g_tchToolbarBitmap;
std::wstring g_tchToolbarBitmapHot;
std::wstring g_tchToolbarBitmapDisabled;
WCHAR Default_PreferredLanguageLocaleName[LOCALE_NAME_MAX_LENGTH + 1] = { L'\0' };
WCHAR TBBUTTON_DEFAULT_IDS[256] = { L'\0' };
extern const WCHAR* const TBBUTTON_DEFAULT_IDS_OLD = L"";

// Saving the settings
WaitCursorGuard::WaitCursorGuard(bool, LPCWSTR) {}
WaitCursorGuard::~WaitCursorGuard() {}
int DisableDocChangeNotification(bool) { return 0; }
void EnableDocChangeNotification(const int, bool) {}
int LoadLngStringW(UINT, LPWSTR lpBuffer, int nBufferMax)
{
    if (nBufferMax > 0) { lpBuffer[0] = L'\0'; }
    return 0;
}
int Toolbar_GetButtons(HANDLE, int, LPWSTR lpszButtons, int cchButtons)
{
    if (cchButtons > 0) { lpszButtons[0] = L'\0'; }
    return 0;
}
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, const int, const bool) { return WININFO{}; }
int Encoding_MapIniSetting(bool, int iSetting) { return iSetting; }
bool Style_SaveSettings(bool) { return true; }
bool Style_ToIniSection(bool) { return true; }
void Style_CanonicalSectionToIniCache() {}
void Style_FileExtToIniSection(bool) {}
void Style_UpdateStdThemeFile() { ++config.themeUpdates; }

LONG InfoBoxLng(UINT, LPCWSTR, UINT uidMsg, ...)
{
    config.messages.push_back(uidMsg);
    return config.answer;
}

void DiagLog(const wchar_t*, ...) { ++config.diagnostics; }

// Loading the settings and the document
WaitCursorGuard::WaitCursorGuard(bool, UINT) { Unexpected(__func__); }
bool GetUserPreferredLanguage(LPWSTR, int) { Unexpected(__func__); }
bool IsDarkModeSupported() { Unexpected(__func__); }
bool ShouldAppsUseDarkModeEx() { Unexpected(__func__); }
bool IsFindPatternEmpty() { Unexpected(__func__); }
void SetFindPattern(LPCWSTR) { Unexpected(__func__); }
void Style_Prerequisites() { Unexpected(__func__); }
int CountRunningInstances() { Unexpected(__func__); }
void Encoding_SetDefaultFlag(const cpi_enc_t) { Unexpected(__func__); }
size_t NormalizeColumnVector(LPSTR, LPWSTR, size_t) { Unexpected(__func__); }
size_t ReadVectorFromString(LPCWSTR, int[], size_t, int, int, int, bool) { Unexpected(__func__); }
size_t UnSlashW(LPWSTR, UINT) { Unexpected(__func__); }
void EditReducedWordSeparatorSet(HWND, bool) { Unexpected(__func__); }
extern "C" int Scintilla_InputCodePage(void) { Unexpected(__func__); }
