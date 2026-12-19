// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Styles.h                                                                    *
*   Scintilla Style Management                                                *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_STYLES_H_
#define _NP3_STYLES_H_

#include <optional>

#include "Scintilla.h"
#include "TypeDefs.h"
#include "StyleLexers/EditLexer.h"



inline constexpr int MARGIN_SCI_LINENUM = 0;
inline constexpr int MARGIN_SCI_BOOKMRK = 1;
inline constexpr int MARGIN_SCI_CHGHIST = 2;
inline constexpr int MARGIN_SCI_FOLDING = 3;
inline constexpr int NUMBER_OF_MARGINS  = 4;

#define MARGIN_MARK_HISTORY_MASK (                   \
    (1 << SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN) |   \
    (1 << SC_MARKNUM_HISTORY_SAVED) |                \
    (1 << SC_MARKNUM_HISTORY_MODIFIED) |             \
    (1 << SC_MARKNUM_HISTORY_REVERTED_TO_MODIFIED)   \
)


int    Style_NumOfLexers();  // Number of Lexers in pLexArray
extern PEDITLEXER g_pLexArray[]; // the registered lexers, in the order of their IDs

void   Style_InitFileExtensions();
void   Style_Prerequisites();
[[nodiscard]] bool   Style_Import(HWND hwnd);
bool   Style_ImportTheme(const int iThemeIdx);  // -1 => Factory Reset
[[nodiscard]] bool   Style_ImportFromFile(LPCWSTR path);  // non-null; "" => no file
bool   Style_SaveSettings(bool bForceSaveSettings);
void   Style_SetThemeModified();
void   Style_UpdateStdThemeFile(); // the standard theme is the active INI (Paths.IniFile)
bool   Style_Export(HWND hwnd);
void   Style_FileExtToIniSection(bool bForceAll);
void   Style_CanonicalSectionToIniCache();
bool   Style_ToIniSection(bool bForceAll);
bool   Style_ExportToFile(LPCWSTR path, bool bForceAll);  // non-null; "" => warn, nothing saved

unsigned ThemeItems_CountOf();
void     ThemesItems_Init();
void     ThemesItems_Release();
bool     Style_InsertThemesMenu(HMENU hMenuBar);
bool     Style_DynamicThemesMenuCmd(int cmd);
// Steps of the themes menu and the lexer dialogs, with external linkage for the unit tests.
unsigned ThemesItems_MaxIndex();
void     _FillThemesMenuTable();
PEDITLEXER Style_SniffShebang(char* pchText);
PEDITLEXER Style_MatchLexer(LPCWSTR lpszMatch, bool bCheckNames);
PEDITLEXER Style_WildcardMatchLexer(LPCWSTR lpszFileName);
int        _GetLexerIndex(PEDITLEXER pLexer);
int CALLBACK _CompareLexersByDisplayName(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort) noexcept;
HTREEITEM  _FindLexerTreeItem(HWND hwndTV, PEDITLEXER pLexer);
PEDITLEXER _GetListViewLexer(HWND hwndLV, int iItem);

float  Style_GetCurrentLexerFontSize();
void   Style_SetLexer(HWND hwnd,PEDITLEXER pLexNew);
void   Style_FillRelatedStyles(HWND hwnd, const PEDITLEXER pLexer);
void   Style_SetUrlHotSpot(HWND hwnd);
void   Style_SetNonPrintCharRepresentations(HWND hwnd);
void   Style_SetInvisible(HWND hwnd, bool);
//void   Style_SetReadonly(HWND hwnd, bool);
void   Style_HighlightCurrentLine(HWND hwnd, int);
void   Style_UpdateLineNumberMargin(const bool bForce);
void   Style_UpdateBookmarkMargin(HWND hwnd);
void   Style_UpdateChangeHistoryMargin(HWND hwnd);
void   Style_UpdateFoldingMargin(HWND hwnd, bool bShowMargin);
void   Style_UpdateAllMargins(HWND hwnd, const bool bForce);
void   Style_SetMargin(HWND hwnd, LPCWSTR lpszStyle);
bool   Style_SetLexerFromFile(HWND hwnd, LPCWSTR path);
bool   Style_MaybeBinaryFile(HWND hwnd, LPCWSTR path);
void   Style_SetLexerFromName(HWND hwnd, LPCWSTR path, LPCWSTR lpszName);
void   Style_ResetCurrentLexer(HWND hwnd);
void   Style_SetDefaultLexer(HWND hwnd);
void   Style_SetHTMLLexer(HWND hwnd);
void   Style_SetXMLLexer(HWND hwnd);
void   Style_SetLexerFromID(HWND hwnd,int id);
int    Style_GetHTMLLexerID();
int    Style_GetXMLLexerID();
void   Style_SetDefaultFont(HWND hwnd,bool);
void   Style_ToggleUse2ndDefault(HWND hwnd);
bool   Style_GetUse2ndDefault();
void   Style_SetUse2ndDefault(bool);
void   Style_SetIndentGuides(HWND hwnd,bool);
void   Style_SetExtraLineSpace(int iValue);
bool   Style_GetFileFilterStr(LPWSTR lpszFilter, int cchFilter, LPWSTR lpszDefExt, int cchExt, bool bSaveAs);
bool   Style_StrGetFontName(LPCWSTR lpszStyle,LPWSTR lpszFont,int cchFont);
bool   Style_StrGetFontQuality(LPCWSTR lpszStyle, LPWSTR lpszQuality, int cchQuality, int* iSciQuality_out);
std::optional<int> Style_StrGetCharSet(LPCWSTR lpszStyle);
std::optional<int> Style_StrGetSizeInt(LPCWSTR lpszStyle);
// A relative size (+/-) is added to current.
std::optional<int> Style_StrGetSizeIntEx(LPCWSTR lpszStyle, int current);
std::optional<float> Style_StrGetSizeFloatEx(LPCWSTR lpszStyle, float current);
bool   Style_StrGetSizeStr(LPCWSTR lpszStyle,LPWSTR lpszSize,int cchSize);
void   Style_AppendSizeAttribute(LPWSTR lpszSize, int cchSize, const float fFontSize, const float fBaseFontSize);
std::optional<int> Style_StrGetWeightValue(LPCWSTR lpszWeight);
void   Style_AppendWeightAttribute(LPWSTR lpszWeight, int cchSize, int fontWeight);
bool   Style_StrGetColor(LPCWSTR lpszStyle, COLOR_LAYER layer, COLORALPHAREF* rgba, COLORALPHAREF* rgbaOrig, bool useDefault);
bool   Style_StrGetStrokeWidth(HWND hwnd, int indicID, LPCWSTR lpszStyle, int *piStrokeWidth);
std::optional<int> Style_StrGetCase(LPCWSTR lpszStyle);
bool   Style_StrGetAlpha(LPCWSTR lpszStyle, int* iOutValue, const int defAlpha, const bool bAlpha1st);
bool   Style_GetIndicatorType(LPWSTR lpszStyle,int cchSize,int* idx);
void   Style_CopyStyles_IfNotDefined(LPCWSTR lpszStyleSrc, LPWSTR lpszStyleDest, int cchSizeDest);
bool   Style_SelectFont(HWND hwnd, LPWSTR lpszStyle, int cchStyle, LPCWSTR sLexerName, LPCWSTR sStyleName, DEFAULT_FONT_STYLES styleType);
bool   Style_SelectColor(HWND hwnd, bool, LPWSTR lpszStyle, int cchStyle, bool bPreserveStyles);
void   Style_SetStyles(HWND hwnd, const int iStyle, LPCWSTR lpszStyle, const float fBaseFontSize);
bool   Style_IsCurLexerStandard();
float  Style_GetBaseFontSize();
void   Style_SetMultiEdgeLine(const int colVec[], const size_t count);
PEDITLEXER Style_GetCurrentLexerPtr();
int    Style_GetCurrentLexerRID();
void   Style_GetLexerDisplayName(PEDITLEXER pLexer, LPWSTR lpszName, int cchName);
void   Style_GetStyleDisplayName(PEDITSTYLE pStyle, LPWSTR lpszName, int cchName);
int    Style_GetLexerIconId(PEDITLEXER plex);
bool   Style_HasLexerForExt(LPCWSTR path);
HTREEITEM Style_AddLexerToTreeView(HWND hwnd,PEDITLEXER plex);
HWND   Style_CustomizeSchemesDlg(HWND hwnd);
INT_PTR CALLBACK Style_SelectLexerDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam) noexcept;
void   Style_SelectLexerDlg(HWND hwnd);


inline void Style_PrintfCchColor(LPWSTR buffer, const size_t cch, LPCWSTR prefix, COLOR_LAYER layer, COLORREF color)
{
    if (layer == COLOR_LAYER::FOREGROUND_LAYER) {
        StringCchPrintf(buffer, cch, L"%sfore:#%02X%02X%02X", prefix, GetRValue(color), GetGValue(color), GetBValue(color));
    } else {
        StringCchPrintf(buffer, cch, L"%sback:#%02X%02X%02X", prefix, GetRValue(color), GetGValue(color), GetBValue(color));
    }
}

std::optional<int> Style_StrGetStretchValue(LPCWSTR lpszStyle);
void   Style_AppendStretchAttribute(LPWSTR lpszStyle, int cchSize, int fontStretch);


#endif //_NP3_STYLES_H_

// End of Style.h
