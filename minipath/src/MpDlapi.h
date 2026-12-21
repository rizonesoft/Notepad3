// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* MiniPath - Notepad3 Explorer Plugin                                         *
*                                                                             *
* MpDlapi.h                                                                   *
*   MiniPath's drag and drop and drive box APIs; the directory list is        *
*   Notepad3's (src\Dlapi.h)                                                  *
*   Based on code from metapath, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

#include <string>
#include "..\..\src\Dlapi.h"


//==== DlDoDragDrop() =========================================================

void DirList_DoDragDrop(HWND,LPARAM);


//==== DriveBox ===============================================================

bool DriveBox_Init(HWND);
int  DriveBox_Fill(HWND);
bool DriveBox_GetSelDrive(HWND,std::wstring&,bool);
bool DriveBox_SelectDrive(HWND,LPCWSTR);
bool DriveBox_PropertyDlg(HWND);

LRESULT DriveBox_DeleteItem(HWND,LPARAM);
LRESULT DriveBox_GetDispInfo(HWND,LPARAM);


///   End of MpDlapi.h   ///
