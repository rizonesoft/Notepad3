// What FindReplace.cpp calls in product files notepad3_tests does not link, for the findreplace suite.
#include "Fakes.h"
#include "Config/Config.h"
#include "Dialogs.h"
#include "Notepad3.h"

bool MRU_Add(LPMRULIST, LPCWSTR, cpi_enc_t, DocPos, DocPos, LPCWSTR) { Unexpected(__func__); }
bool MRU_Empty(LPMRULIST, bool, bool) { Unexpected(__func__); }
int MRU_Count(LPMRULIST) { Unexpected(__func__); }
INT_PTR DisplayHelpDlgLng(HWND, UINT) { Unexpected(__func__); }
void SetWindowTransparentMode(HWND, bool, int) { Unexpected(__func__); }
UINT ComboBox_GetTextLengthEx(HWND, int) { Unexpected(__func__); }
void ComboBox_SetTextW(HWND, int, LPCWSTR) { Unexpected(__func__); }
void ShowWrapAroundCallTip(bool) { Unexpected(__func__); }
void MarkAllOccurrences(const LONG64, const bool) { Unexpected(__func__); }
void UpdateStatusbar(const bool) { Unexpected(__func__); }
