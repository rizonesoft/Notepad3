// What Dialogs.cpp calls in product files notepad3_tests does not link, for the dialogs suite.
#include "Fakes.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"
#include "Notepad3.h"
#include "Scintilla.h"

FILEWATCHING_T FileWatching{};

bool CreateIniFile(LPCWSTR, DWORD*) { Unexpected(__func__); }
bool IsLoadOnlyIniFile() { Unexpected(__func__); }
bool MRU_Delete(LPMRULIST, int) { Unexpected(__func__); }
bool MRU_FindPath(LPMRULIST, LPCWSTR, int*) { Unexpected(__func__); }
bool MRU_Load(LPMRULIST, bool) { Unexpected(__func__); }
bool MRU_MergeSave(LPMRULIST, bool, bool, bool) { Unexpected(__func__); }
void MRU_Save(LPMRULIST) { Unexpected(__func__); }
bool FileSave(FileSaveFlags) { Unexpected(__func__); }
bool IsPasteBoardActive() { Unexpected(__func__); }
void SetNotifyIconTitle(HWND) { Unexpected(__func__); }
void ShowNotifyIcon(HWND, bool) { Unexpected(__func__); }
bool ShouldAppsUseDarkModeEx() { return false; }
void InitListView(HWND) {}
int Scintilla_AdjustWindowRectForDpi(LPWRECT rect, unsigned long style, unsigned long exStyle, unsigned)
{
    return AdjustWindowRectEx(reinterpret_cast<RECT*>(rect), style, FALSE, exStyle);
}
int Scintilla_GetSystemMetricsForDpi(int, unsigned) { Unexpected(__func__); }
