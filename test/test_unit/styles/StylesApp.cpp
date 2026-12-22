// The application around Styles.cpp: what applying a lexer calls answers neutrally, the dialogs abort.
#include "Helpers.h"
#include "Fakes.h"
#include "Scintilla.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "Dialogs.h"
#include "Edit.h"
#include "Notepad3.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"

COLORREF g_colorCustom[16] = {};
LPCWSTR WordBookMarks[MARKER_NP3_BOOKMARK] = { L"back:#0000", L"back:#FF0000", L"back:#00FF00", L"back:#0000FF",
    L"back:#FF8000", L"back:#0080FF", L"back:#FF00FF", L"back:#408040", L"back:#C080C0" };
const WCHAR* const g_CodeFontPrioList[10] = { L"Cascadia Code", L"Cascadia Mono", L"Cousine", L"Fira Code",
    L"Source Code Pro", L"Roboto Mono", L"DejaVu Sans Mono", L"Inconsolata", L"Consolas", L"Lucida Console" };
const WCHAR* const g_TextFontPrioList[7] = { L"Cascadia Mono", L"Cousine", L"Roboto Mono", L"DejaVu Sans Mono",
    L"Inconsolata", L"Consolas", L"Lucida Console" };

unsigned Scintilla_GetWindowDPI(void*) { return USER_DEFAULT_SCREEN_DPI; }
ILexer5* LEXILLA_CALL CreateLexer(const char*) { return nullptr; }

bool IsDarkModeSupported() { return false; }
bool CheckDarkModeEnabled() { return false; }
int NP3_GetZoomPercent() { return 100; }
int DisableDocChangeNotification(bool) { return 0; }
void EnableDocChangeNotification(const int, bool) {}
void UpdateMargins(const bool) {}
void UpdateUI(HWND) {}
void StylesEditUpdateVisibleIndicators() {}
void StylesEditUpdateIndicators(DocPos, DocPos, bool) {}
WaitCursorGuard::WaitCursorGuard(bool, UINT) {}
WaitCursorGuard::~WaitCursorGuard() = default;

bool AllowDarkModeForWindowEx(HWND, bool) { Unexpected(__func__); }
void AllowDarkModeForButtons(HWND, bool, std::initializer_list<int>) { Unexpected(__func__); }
void RefreshTitleBarThemeColor(HWND) { Unexpected(__func__); }
bool IsColorSchemeChangeMessage(LPARAM) { Unexpected(__func__); }
void InitTreeView(HWND) { Unexpected(__func__); }
void StylesEditToggleView(HWND) { Unexpected(__func__); }
