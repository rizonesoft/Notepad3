// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Edit.h                                                                      *
*   Text File Editing Helper Stuff                                            *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_EDIT_H_
#define _NP3_EDIT_H_

#include <memory>
#include "Scintilla.h"
#include "SciCall.h"
#include "TypeDefs.h"


void EditReplaceSelection(const char* text, bool bForceSel);
void EditInitWordDelimiter(HWND hwnd);
bool EditContainsWordDelimiter(LPCSTR text, size_t length);
void EditSetNewText(HWND hwnd, const char* lpstrText, DocPosU lenText, bool bClearUndoHistory, bool bReload);
[[nodiscard]] bool EditConvertText(HWND hwnd, cpi_enc_t encSource, cpi_enc_t encDest);
[[nodiscard]] bool EditSetNewEncoding(HWND hwnd, cpi_enc_t iNewEncoding,bool bSupressWarning);
bool EditIsRecodingNeeded(WCHAR* pszText,int cchLen);
size_t EditGetSelectedText(LPWSTR pwchBuffer, size_t wchCount);
char* EditGetClipboardText(HWND hwnd,bool,int* pLineCount,int* pLenLastLn);
void EditGetClipboardW(LPWSTR pwchBuffer, size_t wchLength);
bool EditSetClipboardText(HWND hwnd, const char* pszText, size_t cchText);
bool EditAppendToClipboard(HWND hwnd, const char* pszText, size_t cchText);
bool EditClearClipboard(HWND hwnd);
bool EditSwapClipboard(HWND hwnd,bool);
bool EditCopyRangeAppend(HWND hwnd, DocPos posBegin, DocPos posEnd, bool bAppend);
void EditDetectEOLMode(LPCSTR lpData, size_t cbData, EditFileIOStatus* const status);
void EditIndentationStatistic(HWND hwnd, EditFileIOStatus* const status);
// Waits for the file, unless a background reload's read is given.
struct FileRead;
[[nodiscard]] bool EditLoadFile(HWND hwnd, LPCWSTR path, EditFileIOStatus* const status, FileLoadFlags fLoadFlags, bool bClearUndoHistory,
                                std::shared_ptr<FileRead> read = nullptr);
#if 0 // unused
bool EditIsLoadingFile();
#endif
// UI thread only; applies the same live-document preprocessing as EditSaveFile.
void EditPrepareFileSave(HWND hwnd, FileSaveFlags fSaveFlags);
// Converts nonempty UTF-8 into nonoverlapping caller-owned UTF-16 storage; returns bytes or zero on failure.
size_t EditEncodeSaveUtf16(const char* data, DocPos length, WCHAR* output, size_t outputChars, bool bom, bool bigEndian) noexcept;
// Converts nonempty UTF-16 to a captured code page; null output queries required bytes.
size_t EditEncodeSaveCodePage(const WCHAR* data, size_t length, UINT codePage, DWORD flags,
                              char* output, size_t outputBytes, BOOL* usedDefault) noexcept;
// UI thread: preprocesses, encodes and encrypts the document into commit without touching a file. False leaves the error in
// Globals.dwLastError; status->bCancelDataLoss if the user declined a lossy conversion.
struct FileCommit;
[[nodiscard]] bool EditPrepareSave(HWND hwnd, LPCWSTR path, EditFileIOStatus* status, FileSaveFlags fSaveFlags, bool bPreserveTimeStamp,
                                   FileCommit& commit);
// hTarget: an open, writable handle of path to write through instead of opening path (no atomic save)
[[nodiscard]] bool EditSaveFile(HWND hwnd, LPCWSTR path, EditFileIOStatus* status, FileSaveFlags fSaveFlags, bool bPreserveTimeStamp,
                                HANDLE hTarget = nullptr);

void EditInvertCase(HWND hwnd);
void EditTitleCase(HWND hwnd);
void EditSentenceCase(HWND hwnd);

void EditURLEncode(const bool isPathConvert);
void EditURLDecode(const bool isPathConvert);
void EditReplaceAllChr(const WCHAR chSearch, const WCHAR chReplace);
void EditBase64Code(HWND hwnd, const bool bEncode, cpi_enc_t cpi);
void EditEscapeCChars(HWND hwnd);
void EditUnescapeCChars(HWND hwnd);
void EditChar2Hex(HWND hwnd);
void EditHex2Char(HWND hwnd);
void EditFindMatchingBrace();
void EditSelectToMatchingBrace();
void EditOpenContainingFolderFromSelection();
void EditOpenFileFromSelection(HWND hwnd);
void EditModifyNumber(HWND hwnd, bool bIncrease);
void EditInsertDateTimeStrg(bool bShortFmt, bool bTimestampFmt);
void EditUpdateTimestamps();

void EditTabsToSpaces(int nTabWidth, bool bOnlyIndentingWS);
void EditSpacesToTabs(int nTabWidth, bool bOnlyIndentingWS);

void EditMoveUp(HWND hwnd);
void EditMoveDown(HWND hwnd);
bool EditSetCaretToSelectionStart();
bool EditSetCaretToSelectionEnd();
void EditCutLines(HWND hwnd, const bool bMSBehavSelEmpty);
void EditCopyMultiSelection(HWND hwnd);
void EditModifyLines(const PENCLOSESELDATA pEnclData);
void EditIndentBlock(HWND hwnd,int cmd, bool bFormatIndentation, bool bForceAll);
void EditAlignText(int nMode);
void EditEncloseSelection(LPCWSTR pszOpen, LPCWSTR pszClose);
enum class LnCmtMode_t : int { LNC_TOGGLE, LNC_ADD, LNC_REMOVE };
void EditToggleLineCommentsSimple(LPCWSTR pwszComment, bool bInsertAtStart, LnCmtMode_t mode);
void EditToggleLineCommentsExtended(LPCWSTR pwszComment, bool bInsertAtStart);
void EditPadWithSpaces(HWND hwnd, bool bSkipEmpty);
void EditStripFirstCharacter(HWND hwnd);
void EditStripLastCharacter(HWND hwnd, bool bIgnoreSelection, bool bTrailingBlanksOnly);
bool EditHasTrailingBlanks();
void EditCompressBlanks();
void EditRemoveBlankLines(HWND hwnd, bool bMerge, bool bRemoveWhiteSpace);
void EditUniteDuplicateLines(HWND hwnd, bool bRemoveEmptyLines, bool bRemoveLastDup);
void EditFocusMarkedLinesCmd(HWND hwnd, bool bCopy, bool bDelete);
void EditWrapToColumn(HWND hwnd, DocPosU nColumn);
void EditWrapToColumnEx(HWND hwnd, DocPosU nColumn);

void EditSplitLines(HWND hwnd);
void EditJoinLinesEx(bool,bool);
void EditSortLines(HWND hwnd,int iSortFlags);

void EditJumpTo(DocLn iNewLine, DocPos iNewCol);
void EditSetSelectionEx(DocPos iAnchorPos, DocPos iCurrentPos, DocPos vSpcAnchor, DocPos vSpcCurrent);
void EditFixPositions();
void EditEnsureConsistentLineEndings(HWND hwnd);
void EditGetExcerpt(HWND hwnd,LPWSTR lpszExcerpt,DWORD cchExcerpt);

bool EditLinenumDlg(HWND hwnd);
bool EditModifyLinesDlg(HWND hwnd, PENCLOSESELDATA pEnclData);
bool EditEncloseSelectionDlg(HWND hwnd, PENCLOSESELDATA pEnclData);
bool EditInsertTagDlg(HWND hwnd, PENCLOSESELDATA pEnclData, UINT *pRepeat);
bool EditSortDlg(HWND hwnd,int* piSortFlags);
bool EditAlignDlg(HWND hwnd,int* piAlignMode);
[[nodiscard]] bool EditPrint(HWND,LPCWSTR,LPCWSTR);
void EditPrintSetup(HWND hwnd);
void EditPrintInit();
void EditSetDocumentOptions(HWND hwnd, DocPosU lenText);
void EditSetDocumentBuffer(const char* lpstrText, DocPosU lenText, bool reload);
void EditMatchBrace(HWND hwnd);
void EditClearAllBookMarks(HWND hwnd);
void EditToggleView(HWND hwnd);
void EditSelectWordAtPos(const DocPos iPos, const bool bForceWord);
void EditUpdateVisibleIndicators();
void EditUpdateIndicators(DocPos startPos, DocPos endPos, bool bClearOnly);
void EditReducedWordSeparatorSet(HWND hwnd, bool);
bool EditAutoCompleteWord(HWND hwnd, bool autoInsert);
bool EditCheckNewLineInACFillUps();
std::wstring EditGetBookmarkList(HWND hwnd);
void EditSetBookmarkList(HWND hwnd,LPCWSTR pszBookMarks);
void EditBookmarkNext(HWND hwnd, const DocLn iLine);
void EditBookmarkPrevious(HWND hwnd, const DocLn iLine);
void EditBookmarkToggle(HWND hwnd, const DocLn ln, const int modifiers);
void EditBookmarkResetNavigation();
void EditBookmarkAdjustNavigation(const DocLn modLine, const DocLn linesAdded);
void EditFoldMarkedLineRange(HWND hwnd, bool bHideLines);
void EditBookMarkLineRange(HWND hwnd);
void EditDeleteMarkerInSelection();

//
//  Folding Functions
//
enum class FOLD_ACTION : int {
    FOLD = SC_FOLDACTION_CONTRACT,
    EXPAND = SC_FOLDACTION_EXPAND,
    SNIFF = SC_FOLDACTION_TOGGLE

};

enum class FOLD_MOVE : int {
    UP = -1,
    NONE = 0,
    DOWN = 1

};

void EditToggleFolds(FOLD_ACTION action,bool);
void EditFoldClick(DocLn ln, int mode);
void EditFoldCmdKey(FOLD_MOVE move, FOLD_ACTION action);


#define NP3_BRACES_TO_MATCH "()[]{}"


#endif //_NP3_EDIT_H_

///   End of Edit.h   ///
