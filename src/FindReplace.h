// encoding: UTF-8
/******************************************************************************
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* FindReplace.h                                                               *
*   Find/Replace and occurrence matching                                      *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_FINDREPLACE_H_
#define _NP3_FINDREPLACE_H_

#include "TypeDefs.h"


struct FindReplaceDlgRestore {
    RECT windowRect;
    bool bFocusedView;
    bool bReplace;
};

void FindReplaceInit();
void FindReplaceRelease();
bool IsFindPatternEmpty();
const std::wstring& GetFindPattern();
void SetFindPattern(LPCWSTR wchFindPattern);
size_t LengthOfFindPattern();
void ReleaseEFR(LPEDITFINDREPLACE efr);

// Returns shared mutable data, or NULL if preparation fails.
LPEDITFINDREPLACE FindReplacePrepare();
LPEDITFINDREPLACE FindReplaceUseSelection();
void FindReplaceShowDialog(bool bReplace);
bool FindReplaceCaptureDialog(FindReplaceDlgRestore* pRestore);
void FindReplaceRestoreDialog(const FindReplaceDlgRestore* pRestore);

bool EditFindNext(HWND hwnd, const LPEDITFINDREPLACE lpefr, bool bExtendSelection, bool bFocusWnd, bool bFillEmpty);
bool EditFindPrev(HWND hwnd, const LPEDITFINDREPLACE lpefr, bool bExtendSelection, bool bFocusWnd, bool bFillEmpty);
bool EditReplace(HWND hwnd, LPEDITFINDREPLACE lpefr);
bool EditReplaceAll(HWND hwnd, LPEDITFINDREPLACE lpefr, bool bShowInfo);
bool EditReplaceAllInSelection(HWND hwnd, LPEDITFINDREPLACE lpefr, bool bShowInfo);

// Background matching does not update the Find/Replace status.
DocPos EditFindInTarget(LPCWSTR wchFind, int sFlags, DocPos* begin, DocPos* end, bool bForceNext);

void EditMarkAllOccurrences(HWND hwnd, bool bForceClear);
void EditClearAllOccurrenceMarkers(HWND hwnd);
void EditSelectionMultiSelectAll();
void EditSelectionMultiSelectAllEx(HWND hwnd, CLPCEDITFINDREPLACE edFndRpl);

// Steps of the search and replace commands, with external linkage for the unit tests.
enum class FR_UPD_MODES : int { FRMOD_IGNORE = 0, FRMOD_NORM, FRMOD_WRAPED };
bool SetFindPatternMB(LPCSTR chFindPattern);
bool _EscapeWildcards(wchar_t* wchFind, size_t cch, LPEDITFINDREPLACE lpefr);
std::wstring _EditGetFindStrg(HWND hwnd, const LPEDITFINDREPLACE lpefr, bool bFillEmpty, bool* failed = nullptr);
char* _GetReplaceString(HWND hwnd, CLPCEDITFINDREPLACE lpefr, int* iReplaceMsg);
DocPos _FindInTarget(LPCWSTR wchFind, int sFlags, DocPos* begin, DocPos* end, bool bForceNext, FR_UPD_MODES fMode);
void _TransformReplaceBackslashes(LPSTR pszInput, bool bRegEx, int* iReplaceMsg);


#endif //_NP3_FINDREPLACE_H_
