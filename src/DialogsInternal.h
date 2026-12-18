// encoding: UTF-8
// Dialogs.cpp's message box parameters, directory-list dialog and the initial directory of its file dialogs,
// with external linkage for the unit tests.
#pragma once

#include "TypeDefs.h"
#include "Dlapi.h"
#include <string>

struct INFOBOXLNG {
    UINT    uType;
    LPCWSTR lpstrMessage;
    LPWSTR  lpstrSetting;
    bool    bDisableCheckBox;
};
using LPINFOBOXLNG = INFOBOXLNG*;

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
