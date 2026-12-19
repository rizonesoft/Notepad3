// What Dialogs.cpp calls in product files notepad3_tests does not link, for the dialogs suite.
#include "DialogsFakes.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"
#include "Notepad3.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>

FILEWATCHING_T FileWatching{};

bool CreateIniFile(LPCWSTR path, DWORD*)
{
    if (!dialogs.createIni) { return false; }
    HANDLE const file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(file != INVALID_HANDLE_VALUE);
    CloseHandle(file);
    return true;
}
bool IsLoadOnlyIniFile() { return dialogs.loadOnlyIni; }
bool MRU_Delete(LPMRULIST, int index)
{
    dialogs.deletedEntries.push_back(index);
    return true;
}
bool MRU_FindPath(LPMRULIST, LPCWSTR, int* index)
{
    *index = dialogs.currentEntry;
    return dialogs.currentEntry >= 0;
}
bool MRU_Load(LPMRULIST, bool) { Unexpected(__func__); }
bool MRU_MergeSave(LPMRULIST, bool, bool, bool) { Unexpected(__func__); }
void MRU_Save(LPMRULIST) { Unexpected(__func__); }
bool FileSave(FileSaveFlags)
{
    ++dialogs.saves;
    return dialogs.saveResult;
}
bool IsPasteBoardActive() { Unexpected(__func__); }
void SetNotifyIconTitle(HWND) { Unexpected(__func__); }
void ShowNotifyIcon(HWND, bool) { Unexpected(__func__); }
bool ShouldAppsUseDarkModeEx() { return false; }
void InitListView(HWND) {}
int Scintilla_AdjustWindowRectForDpi(LPWRECT rect, unsigned long style, unsigned long exStyle, unsigned)
{
    return AdjustWindowRectEx(reinterpret_cast<RECT*>(rect), style, FALSE, exStyle);
}
int Scintilla_GetSystemMetricsForDpi(int index, unsigned dpi) { return GetSystemMetricsForDpi(index, dpi); }
