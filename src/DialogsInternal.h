// encoding: UTF-8
// Dialogs.cpp's message box parameters, directory-list dialog, file dialog filters and initial directory,
// with external linkage for the unit tests.
#pragma once

#include "TypeDefs.h"
#include "Dlapi.h"
#include <commctrl.h>
#include <shobjidl.h>
#include <string>

struct INFOBOXLNG {
    UINT    uType;
    LPCWSTR lpstrMessage;
    LPWSTR  lpstrSetting;
    bool    bDisableCheckBox;
};
using LPINFOBOXLNG = INFOBOXLNG*;

// The button of an INFOBOXLNG type's MB_DEFBUTTONn; 0 for an unknown button set.
int _InfoBoxLng_GetDefaultBtnId(UINT uType);

// The Open With and Favorites dialogs: a directory list and a button to choose its directory.
struct DirListDialog {
    LPDLITEM item;
    std::wstring* directory;
    int* cxDlg;
    int* cyDlg;
    int idList;
    int idBrowse;
    int idDescription;
    UINT idsBrowseTitle;
    LPCWSTR context;
    HWND list;
};

INT_PTR CALLBACK DirListDlgProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept;
DWORD _CanonicalizeInitialDir(LPCWSTR initialDir, std::wstring& directory, bool bMustBeWritable);
DWORD _ResolveOpenInitialDir(LPCWSTR initialDir, std::wstring& directory);
// The icon task input of a recent file's path, its icon and overlay or faded state, and its release.
void* FileMRUCreateIconInput(LPCWSTR path);
void FileMRULookupIcon(void* input, bool noFadeHidden, LVITEMW* result);
void FileMRUFreeIconInput(void* input);
// The name and spec pairs of a double-NUL-terminated filter; *ppSpec is AllocMem'd, null when none are found.
int _ConvertFilterStrToSpec(LPCWSTR lpFilter, COMDLG_FILTERSPEC** ppSpec);
