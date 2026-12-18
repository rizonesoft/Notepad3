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
WCHAR FontSelTitle[128] = {};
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
int DisableDocChangeNotification() { return 0; }
void EnableDocChangeNotification(const int) {}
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
bool GetThemedDialogFont(LPWSTR, WORD*) { Unexpected(__func__); }
INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCTSTR, HWND, ThemedDlgProc, LPARAM) { Unexpected(__func__); }
HWND CreateThemedDialogParam(HINSTANCE, LPCTSTR, HWND, ThemedDlgProc, LPARAM) { Unexpected(__func__); }
INT_PTR CALLBACK FontDialogHookProc(HWND, UINT, WPARAM, LPARAM) noexcept { Unexpected(__func__); }
INT_PTR CALLBACK ColorDialogHookProc(HWND, UINT, WPARAM, LPARAM) noexcept { Unexpected(__func__); }
void CenterDlgInParent(HWND, bool) { Unexpected(__func__); }
void GetDlgPos(HWND, LPINT, LPINT) { Unexpected(__func__); }
void SetDlgPos(HWND, int, int) { Unexpected(__func__); }
void SetWindowLayoutRTL(HWND, bool) { Unexpected(__func__); }
void UpdateWindowLayoutForDPI(HWND, const RECT*, const UINT) { Unexpected(__func__); }
void InitListView(HWND) { Unexpected(__func__); }
void InitTreeView(HWND) { Unexpected(__func__); }
void MakeBitmapButton(HWND, int, WORD, int, int) { Unexpected(__func__); }
void MakeColorPickButton(HWND, int, HINSTANCE, COLORREF) { Unexpected(__func__); }
void DeleteBitmapButton(HWND, int) { Unexpected(__func__); }
void StylesEditToggleView(HWND) { Unexpected(__func__); }
