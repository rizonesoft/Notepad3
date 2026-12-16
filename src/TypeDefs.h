#pragma once
/******************************************************************************
* encoding: UTF-8
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* TypeDefs.h                                                                  *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include <sdkddkver.h>

#ifndef _WIN32_WINNT
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#ifndef WINVER
#define WINVER _WIN32_WINNT_WIN10
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif


#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
#endif

// Want to use std::min and std::max so don't want Windows.h version of min and max
#if !defined(NOMINMAX)
#define NOMINMAX
#endif

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN 1
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN 1
#endif
#include <windows.h>
#include <CommCtrl.h>

#pragma comment(lib, "imm32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "muiload.lib")

#define STRSAFE_NO_CB_FUNCTIONS
#define STRSAFE_NO_DEPRECATE      // don't allow deprecated functions
#include <strsafe.h>
#include <intsafe.h>

#include <array>
#include <optional>
#include <string>

#include "Sci_Position.h"
#include "Scintilla.h"


// - explicitly use MAX_PATH vs. PATHLONG_MAX_CCH
#define MAX_PATH_EXPLICIT MAX_PATH

// no Analyze warning "prefer: enum class"
#pragma warning(disable : 26812)

// --- Platform Architecture Detection ---
// Use NP3_BUILD_ARM64 for ARM64-specific code paths
#if defined(_M_ARM64)
#define NP3_BUILD_ARM64 1
#else
#define NP3_BUILD_ARM64 0
#endif

//
// TODO:
// SCI_CREATEDOCUMENT (SC_DOCUMENTOPTION_TEXT_LARGE)
//

/// deprecated:
///typedef long           DocPos;
///typedef unsigned long  DocPosU;
///typedef long           DocPosCR;
///typedef long           DocLn;
///#define DOCPOSFMTA "%i"
///#define DOCPOSFMTW L"%i"

using DocPos = Sci_Position;
using DocPosU = Sci_PositionU;
using DocPosCR = Sci_PositionCR;
using DocLn = DocPos;   // Sci::Line
#define DOCPOSFMTA "%ti"
#define DOCPOSFMTW L"%ti"
#define DOCMODDIFYD L"* "
#define URLPLACEHLDR L"${URL}"

// --------------------------------------------------------------------------

//typedef intptr_t cpi_enc_t;
using cpi_enc_t = int;

struct WININFO {

    int x;
    int y;
    int cx;
    int cy;
    bool max;
    int zoom;
    UINT dpi;

};

#define INIT_WININFO { CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, false, 100, USER_DEFAULT_SCREEN_DPI }

enum class SCREEN_MODE : int { SCR_NORMAL = 0, SCR_FULL_SCREEN = 1 };

inline void RectFromWinInfo(const WININFO* const pWinInfo, LPRECT pRect)
{
    SetRect(pRect, pWinInfo->x, pWinInfo->y, pWinInfo->x + pWinInfo->cx, pWinInfo->y + pWinInfo->cy);
}
inline void WinInfoFromRect(LPCRECT pRect, WININFO* pWinInfo)
{
    pWinInfo->x = pRect->left;
    pWinInfo->y = pRect->top;
    pWinInfo->cx = pRect->right - pRect->left;
    pWinInfo->cy = pRect->bottom - pRect->top;
    pWinInfo->max = false;
    pWinInfo->zoom = 100;
    pWinInfo->dpi = USER_DEFAULT_SCREEN_DPI;
}

extern WININFO g_IniWinInfo;
extern WININFO g_DefWinInfo;

// ----------------------------------------------------------------------------
// see windef.h  and wingdi.h
//::typedef DWORD COLORREF;
using COLORALPHAREF = COLORREF;
// typedef unsigned __int32 COLORALPHAREF; //: warning(C4057) different base types
//::#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
constexpr COLORALPHAREF ARGB(unsigned a, unsigned r, unsigned g, unsigned b) noexcept
{
    return (r & 0xFFu) | ((g & 0xFFu) << 8) | ((b & 0xFFu) << 16) | ((a & 0xFFu) << 24);
}
constexpr COLORALPHAREF AxRGB(int a, COLORREF rgb) noexcept
{
    return (rgb & 0xFFFFFFu) | ((static_cast<COLORALPHAREF>(a) & 0xFFu) << 24);
}
constexpr COLORALPHAREF RGB2RGBAREF(COLORREF rgb) noexcept
{
    return AxRGB(SC_ALPHA_OPAQUE, rgb);
}
//::#define GetRValue(rgba) (LOBYTE(rgba))
//::#define GetGValue(rgba) (LOBYTE(((WORD)(rgba)) >> 8))
//::#define GetBValue(rgba) (LOBYTE((rgba) >> 16))
constexpr BYTE GetAValue(COLORALPHAREF rgba) noexcept
{
    return static_cast<BYTE>(rgba >> 24);
}

constexpr COLORREF ARGB_TO_COLREF(unsigned x) noexcept
{
    return ((x >> 16) & 0xFFu) | (((x >> 8) & 0xFFu) << 8) | ((x & 0xFFu) << 16);
}
constexpr COLORREF RGBA_TO_COLREF(unsigned x) noexcept
{
    return ((x >> 24) & 0xFFu) | (((x >> 16) & 0xFFu) << 8) | (((x >> 8) & 0xFFu) << 16);
}
constexpr COLORREF BGRA_TO_COLREF(unsigned x) noexcept
{
    return ((x >> 8) & 0xFFu) | (((x >> 16) & 0xFFu) << 8) | (((x >> 24) & 0xFFu) << 16);
}

constexpr BYTE ARGB_GET_ALPHA(unsigned x) noexcept
{
    return static_cast<BYTE>(x >> 24);
}
constexpr BYTE RGBA_GET_ALPHA(unsigned x) noexcept
{
    return static_cast<BYTE>(x);
}
constexpr BYTE BGRA_GET_ALPHA(unsigned x) noexcept
{
    return RGBA_GET_ALPHA(x);
}

// ----------------------------------------------------------------------------

enum class COLOR_LAYER : int { BACKGROUND_LAYER = 0, FOREGROUND_LAYER = 1 };  // Style_GetColor()
enum HYPERLINK_OPS { OPEN_WITH_BROWSER = 1, OPEN_IN_NOTEPAD3 = (1<<1), OPEN_NEW_NOTEPAD3 = (1<<2), COPY_HYPERLINK = (1<<3), SELECT_HYPERLINK = (1<<4), OPEN_BACKGROUND = (1<<5) };  // Hyperlink Operations
enum class FILE_WATCHING_MODE : int { FWM_NO_INIT = -1, FWM_DONT_CARE = 0, FWM_INDICATORSILENT = 1, FWM_MSGBOX = 2, FWM_AUTORELOAD = 3, FWM_EXCLUSIVELOCK = 4 };
enum class FILE_WATCHING_METHOD { FWMTH_BOTH = 0, FWMTH_POLL = 1, FWMTH_PUSH = 2 };
enum FOCUSVIEW_MARKER_MODE { FVMM_MARGIN = 1, FVMM_LN_BACKGR = 2, FVMM_FOLD = 4 };
enum class DEFAULT_FONT_STYLES : int { DFS_GLOBAL = 0,
    DFS_CURR_LEXER = 1,
    DFS_GENERIC_USE };

// ----------------------------------------------------------------------------

// keep backward compatible with older settings-file versions
inline constexpr int CFG_VER_NONE = 0;  /// old version
inline constexpr int CFG_VER_0001 = 1;  /// ZoomLevel and PrintZoom changed from relative font size in point to absolute percentage.
inline constexpr int CFG_VER_0002 = 2;  /// LongLine Marker Off by default
inline constexpr int CFG_VER_0003 = 3;  /// SimpleIni UTF-8 BOM
inline constexpr int CFG_VER_0004 = 4;  /// Text Files lexer vs. Default Text => (2nd) Common Style
inline constexpr int CFG_VER_0005 = 5;  /// FileWatchingMode numbering changed

inline constexpr int CFG_VER_CURRENT = CFG_VER_0005; /// Globals.iCfgVersionRead

// --------------------------------------------------------------------------

inline constexpr int MICRO_BUFFER = 32;
inline constexpr int MINI_BUFFER  = 64;
inline constexpr int SMALL_BUFFER = 128;
inline constexpr int MIDSZ_BUFFER = 256;
inline constexpr int LARGE_BUFFER = 512;
inline constexpr int HUGE_BUFFER  = 1024;
inline constexpr int XHUGE_BUFFER = 2048;
inline constexpr int XXHUGE_BUFFER = 4096;

inline constexpr int EDGELINE_NUM_LIMIT = 256;
inline constexpr int ANSI_CHAR_BUFFER = 258;
inline constexpr int WEBTEMPLATE_MENU_NAME_MAX = 40;
inline constexpr int STYLE_EXTENSIONS_BUFFER = 512;
inline constexpr int EXTENSIONS_FILTER_BUFFER = (STYLE_EXTENSIONS_BUFFER << 1);
inline constexpr int FNDRPL_BUFFER = 4096;
inline constexpr int LONG_LINES_MARKER_LIMIT = 8192;
inline constexpr int CMDLN_LENGTH_LIMIT = 8192;


enum class FR_STATES : int { FND_NOP = 0, NXT_NOT_FND, NXT_FND, NXT_WRP_FND, PRV_NOT_FND, PRV_FND, PRV_WRP_FND };
enum class WIN_DISPL_MODE : int { WINDSPMOD_AUTO = 0, WINDSPMOD_DARK, WINDSPMOD_LIGHT };

enum class ZOOM_TOOLTIP_POSITION {
    ZOOM_TOOLTIP_UPPER_LEFT = 0,
    ZOOM_TOOLTIP_UPPER_RIGHT = 1,
    ZOOM_TOOLTIP_CARET = 2,
    ZOOM_TOOLTIP_MOUSE = 3
};

//==== Statusbar ==============================================================

using prefix_t = WCHAR[MICRO_BUFFER];

enum STATUS_SECTOR_T {

    STATUS_DOCLINE = 0, STATUS_DOCCOLUMN, STATUS_SELECTION, STATUS_SELCTBYTES, STATUS_SELCTLINES,
    STATUS_OCCURRENCE, STATUS_DOCSIZE, STATUS_CODEPAGE, STATUS_EOLMODE, STATUS_OVRMODE, STATUS_2ND_DEF,
    STATUS_LEXER, STATUS_DOCCHAR, STATUS_OCCREPLACE, STATUS_TINYEXPR, STATUS_UNICODEPT,
    STATUS_SECTOR_COUNT,
    STATUS_HELP = SB_SIMPLEID // (!)
};

template <typename T>
using sectors_t = std::array<T, STATUS_SECTOR_COUNT>;

// A brace list shorter than STATUS_SECTOR_COUNT would leave the remaining sectors at zero.
template <typename T>
constexpr sectors_t<T> SectorsFilledWith(T const value)
{
    sectors_t<T> sectors{};
    sectors.fill(value);
    return sectors;
}

#define STATUSBAR_DEFAULT_IDS  L"0 1 15 14 2 4 5 6 7 8 9 10 11"
#define STATUSBAR_SECTION_WIDTH_SPECS L"30 20 20 20 20 20 20 0 0 0 0 0 0 0 20 24"
inline constexpr int STAUSBAR_RIGHT_MARGIN = 20;

#define MB_ICONSHIELD 0x000000B0L

#define COLORREF_MAX (DWORD_MAX)

inline constexpr float GLOBAL_INITIAL_FONTSIZE = 11.0f;

// NP3 zoom constants (percentage-based, 100 = normal)
inline constexpr int NP3_MIN_ZOOM_PERCENT   = 10;
inline constexpr int NP3_MAX_ZOOM_PERCENT  = 1000;
inline constexpr int NP3_DEFAULT_ZOOM       = 100;
// Base font size in Scintilla FontSizeMultiplier units (points * 100) for zoom conversion
inline constexpr int NP3_ZOOM_BASE_FONT_SIZE = static_cast<int>(GLOBAL_INITIAL_FONTSIZE * 100);

// --------------------------------------------------------------------------

//        |- len -|
// 0000000111111111000000000000
//                 |-- pos ---|
template <typename T>
constexpr T BITMASK_GEN(int pos, int len) noexcept
{
    return static_cast<T>(~(~T{0} << len) << pos);
}
template <typename T>
constexpr T TEST_BIT(int pos, T set) noexcept
{
    return BITMASK_GEN<T>(pos, 1) & set;
}

// --------------------------------------------------------------------------

struct FILEVARS {

    int        mask;
    bool       bTabsAsSpaces;
    bool       bTabIndents;
    bool       bWordWrap;
    int        iTabWidth;
    int        iIndentWidth;
    int        iWrapColumn;
    cpi_enc_t  iEncoding;
    char       chMode[32];
    char       chEncoding[64];
    WCHAR      wchMultiEdgeLines[MIDSZ_BUFFER]; // LongLineSettingsDlg() writes MIDSZ_BUFFER

};
using LPFILEVARS = FILEVARS*;

// --------------------------------------------------------------------------

struct EDITFINDREPLACE {

    UINT fuFlags;
    bool bTransformBS;
    bool bFindClose;
    bool bReplaceClose;
    bool bNoFindWrap;
    bool bRegExprSearch;
    bool bWildcardSearch;
    bool bMarkOccurences;
    bool bInstantIncrementalSearch;
    bool bHideNonMatchedLines;
    bool bStateChanged;
    HWND hwnd;
    std::wstring chFindPattern;
    std::wstring chReplaceTemplate;

};
using LPEDITFINDREPLACE = EDITFINDREPLACE*;

using CLPCEDITFINDREPLACE = const EDITFINDREPLACE* const;

#define INIT_EFR_DATA  { 0, false, false, false, false, false, false, false, true, false, true, nullptr, {}, {} }

inline constexpr int IDMSG_SWITCHTOFIND    = 300;
inline constexpr int IDMSG_SWITCHTOREPLACE = 301;

inline constexpr int MRU_MAXITEMS    = 32;
inline constexpr int MRU_ITEMSFILE   = 32;
inline constexpr int MRU_ITEMSFNDRPL = 16;
inline constexpr int MRU_NOCASE       = 1;
inline constexpr int MRU_UTF8         = 2;

struct MRULIST {

    LPCWSTR   szRegKey;
    int       iFlags;
    int       iSize;
    std::optional<std::wstring> items[MRU_MAXITEMS]; // an empty replace text is an entry
    cpi_enc_t iEncoding[MRU_MAXITEMS];
    DocPos    iCaretPos[MRU_MAXITEMS];
    DocPos    iSelAnchPos[MRU_MAXITEMS];
    std::wstring bookMarks[MRU_MAXITEMS];
    bool      bDirty[MRU_MAXITEMS];

};
using PMRULIST = MRULIST*;
using LPMRULIST = MRULIST*;

// --------------------------------------------------------------------------

struct CmdMessageQueue_t {

    HWND hwnd;
    UINT  cmd;
    WPARAM wparam;
    LPARAM lparam;
    LONG64 delay;

};

// lp keeps only its low 32 bits.
inline CmdMessageQueue_t MQ_WM_CMD_INIT(HWND hwnd, UINT id, LPARAM lp)
{
    return { hwnd, WM_COMMAND, MAKEWPARAM(id, 1), static_cast<LPARAM>(static_cast<DWORD>(lp)), -1 };
}

// --------------------------------------------------------------------------

#define rgbRedColorRef       (RGB(255, 170, 170))
#define rgbGreenColorRef     (RGB(170, 255, 170))
#define rgbBlueColorRef      (RGB(170, 200, 255))

// GetSysColor(...) not working for DarkMode 
//#define rgbDarkBtnFcColorRef (RGB(0x33, 0x33, 0x33))
#define rgbDarkBtnFcColorRef (RGB(0x41, 0x41, 0x41))
#define rgbDarkTxtColorRef   (RGB(0xDE, 0xDE, 0xDE))
#define rgbDarkBkgColorRef   (RGB(0x14, 0x14, 0x14))

// --------------------------------------------------------------------------

enum MARKER_ID {

    MARKER_NP3_OCCURRENCE = 0, // invisible
    MARKER_NP3_1,
    MARKER_NP3_2,
    MARKER_NP3_3,
    MARKER_NP3_4,
    MARKER_NP3_5,
    MARKER_NP3_6,
    MARKER_NP3_7,
    MARKER_NP3_8,
    // std bookmark -> counter is last
    MARKER_NP3_BOOKMARK

};
// ASSERT( MARKER_NP3_BOOKMARK < SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN )


// SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN 21
// SC_MARKNUM_HISTORY_SAVED 22
// SC_MARKNUM_HISTORY_MODIFIED 23
// SC_MARKNUM_HISTORY_REVERTED_TO_MODIFIED 24
// SC_MARKNUM_FOLDEREND 25
// SC_MARKNUM_FOLDEROPENMID 26
// SC_MARKNUM_FOLDERMIDTAIL 27
// SC_MARKNUM_FOLDERTAIL 28
// SC_MARKNUM_FOLDERSUB 29
// SC_MARKNUM_FOLDER 30
// SC_MARKNUM_FOLDEROPEN 31


constexpr int BOOKMARK_BITMASK() noexcept { return BITMASK_GEN<int>(MARKER_NP3_BOOKMARK, 1); }
constexpr int OCC_INVISIBLE_BITMASK() noexcept { return BITMASK_GEN<int>(MARKER_NP3_OCCURRENCE, 1); }
constexpr int OCCURRENCE_MARKER_BITMASK() noexcept { return BITMASK_GEN<int>(0, MARKER_NP3_8 + 1); }
constexpr int ALL_MARKERS_BITMASK() noexcept { return BITMASK_GEN<int>(0, MARKER_NP3_BOOKMARK + 1); }

constexpr int CHANGE_HISTORY_MARKER_BITMASK() noexcept
{
    return BITMASK_GEN<int>(SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN,
                            (SC_MARKNUM_HISTORY_REVERTED_TO_MODIFIED - SC_MARKNUM_HISTORY_REVERTED_TO_ORIGIN + 1));
}

extern LPCWSTR WordBookMarks[];

// --------------------------------------------------------------------------


enum INDIC_ID {

    INDIC_NP3_MARK_OCCURANCE = INDICATOR_CONTAINER,
    INDIC_NP3_MATCH_BRACE,
    INDIC_NP3_BAD_BRACE,
    INDIC_NP3_HYPERLINK,
    INDIC_NP3_HYPERLINK_U,
    INDIC_NP3_COLOR_DEF,
    INDIC_NP3_COLOR_DEF_T,
    INDIC_NP3_MULTI_EDIT,
    INDIC_NP3_UNICODE_POINT,
    // counter is last
    INDIC_NP3_ID_CNT

};

// ASSERT( INDIC_NP3_ID_CNT < INDICATOR_IME )

// --------------------------------------------------------------------------

inline constexpr int ENCLDATA_SIZE = 256;
struct ENCLOSESELDATA {

    WCHAR pwsz1[ENCLDATA_SIZE];
    WCHAR pwsz2[ENCLDATA_SIZE];

};
using PENCLOSESELDATA = ENCLOSESELDATA*;

// --------------------------------------------------------------------------

inline constexpr int SC_NP3_CURSORARROW = 2;
inline constexpr int SC_NP3_CURSORHAND  = 8;

//=============================================================================

enum AutoSaveBackupOptions {

    ASB_None       = 0,
    ASB_Periodic   = 1 << 0,
    ASB_Suspend    = 1 << 1,
    ASB_Shutdown   = 1 << 2,

    ASB_Backup     = 1 << 3,
    ASB_OnAutoSave = 1 << 4,
    ASB_SideBySide = 1 << 5,

    ASB_Default = ASB_None // ASB_Suspend | ASB_Shutdown | ASB_SideBySide,

};

//=============================================================================

struct CONSTANTS_T {

    int const          StdDefaultLexerID; // Pure Text Files
    const WCHAR* const FileBrowserMiniPath;
    const WCHAR* const FileSearchGrepWin;
    const WCHAR* const Settings_Section;
    const WCHAR* const Settings2_Section;
    const WCHAR* const Window_Section;
    const WCHAR* const Styles_Section;
    const WCHAR* const SectionSuppressedMessages;

    // Keys under [Suppressed Messages] — pass to InfoBoxLng() / IniFile{Get,Set,Delete}Long().
    // Add a field here when introducing a new suppressible dialog; never inline a literal at the call site.
    struct {
        const WCHAR* const AllowClearUndoHistory;
        const WCHAR* const InfoDropCap;
        const WCHAR* const InfoInstanceExist;
        const WCHAR* const MsgConv1;
        const WCHAR* const MsgConv2;
        const WCHAR* const MsgConv3;
        const WCHAR* const MsgDiscardUntitled;
        const WCHAR* const MsgFileSizeWarning;
        const WCHAR* const MsgFileUnknownExt;
        const WCHAR* const MsgFindWrap1;
        const WCHAR* const MsgFindWrap2;
        const WCHAR* const MsgInvalidRegex;
        const WCHAR* const MsgNoOrWrongPassphrase;
        const WCHAR* const MsgNotFound;
        const WCHAR* const MsgPrefLanguageNotAvailable;
        const WCHAR* const MsgReplaceCount;
        const WCHAR* const MsgResetScheme;
        const WCHAR* const MsgSaveSettingsInfo;
        const WCHAR* const MsgStickyWinPos;
        const WCHAR* const MsgUTF32Unsupported;
        const WCHAR* const NoAdminTool;
        const WCHAR* const NotSuitableToolbarDim;
        const WCHAR* const OutOfOccurrenceMarkers;
        const WCHAR* const PreserveFileModTime;
        const WCHAR* const QuietKeepReadonlyLock;
        const WCHAR* const ReloadExSavedCfg;
    } SuppressKey;

};
using PCONSTANTS_T = CONSTANTS_T*;

extern CONSTANTS_T const Constants;

#define DEF_WIN_POSITION_STRG L"DefaultWindowPosition"
#define WINDOWPOS_STRGFORMAT  L"%i,%i,%i,%i,%i,%i"

// ------------------------------------

struct GLOBALS_T {

    int       iCfgVersionRead;
    HINSTANCE hInstance;
    HINSTANCE hPrevInst;
    HINSTANCE hLngResContainer;
    bool      bCanSaveIniFile;
    HWND      hwndMain;
    HANDLE    hndlProcessHeap;
    HWND      hwndEdit;
    HWND      hwndToolbar;
    HWND      hwndRebar;
    HWND      hwndStatus;
    DWORD     dwLastError;
    HMENU     hMainMenu;
    HICON     hDlgIcon256;   // Notepad3 Icon (256x256)
    HICON     hDlgIcon128;   // Notepad3 Icon (128x128)
    HICON     hDlgIconBig;
    HICON     hDlgIconSmall;
    HICON     hDlgIconPrefs256;
    HICON     hDlgIconPrefs128;
    HICON     hDlgIconPrefs64;
    HICON     hIconMsgUser;
    HICON     hIconMsgInfo;
    HICON     hIconMsgWarn;
    HICON     hIconMsgError;
    HICON     hIconMsgQuest;
    HICON     hIconMsgShield;
    HICON     hIconMsgWinCmd;
    HICON     hIconGrepWinNP3;
    HWND      hwndDlgFindReplace;
    HWND      hwndDlgCustomizeSchemes;
    int       iDefaultCharSet;
    cpi_enc_t DOSEncoding;
    LPMRULIST pFileMRU;
    LPMRULIST pMRUfind;
    LPMRULIST pMRUreplace;
    FILEVARS  fvCurFile;
    int       iWrapCol;
    unsigned  uAvailLngCount;
    bool      CmdLnFlag_PosParam;
    bool      CmdLnFlag_NoIniFile;  // /f0: run without an INI file
    int       CmdLnFlag_AlwaysOnTop;
    int       CmdLnFlag_WindowPos;
    int       CmdLnFlag_ReuseWindow;
    int       CmdLnFlag_SingleFileInstance;
    int       CmdLnFlag_MultiFileArg;
    int       CmdLnFlag_ShellUseSystemMRU;
    int       CmdLnFlag_PrintFileAndLeave;

    int       iWhiteSpaceSize;
    int       iCaretOutLineFrameSize;
    int       iZoomPercent;

    bool      bMinimizedToTray;
    bool      bZeroBasedColumnIndex;
    bool      bZeroBasedCharacterCount;
    DocPosU   iReplacedOccurrences;
    DocPosU   iSelectionMarkNumber;
    DocPosU   iMarkOccurrencesCount;
    bool      bUseLimitedAutoCCharSet;
    bool      bIsCJKInputCodePage;
    bool      bIniFileFromScratch;
    bool      bFindReplCopySelOrClip;
    bool      bReplaceInitialized;
    bool      bDocHasInconsistentEOLs;
    bool      bDocUTF8WithNul;

    unsigned  uCurrentThemeIndex;
    char *    pStdDarkModeIniStyles;

#ifdef D_NP3_WIN10_DARK_MODE
    HBRUSH hbrDarkModeBkgBrush;
    HBRUSH hbrDarkModeBtnFcBrush;
    HBRUSH hbrDarkModeBkgHotBrush;
    HBRUSH hbrDarkModeBkgSelBrush;
#endif

    FR_STATES FindReplaceMatchFoundState;

    WCHAR CurrentLngLocaleName[LOCALE_NAME_MAX_LENGTH + 1];

};
using PGLOBALS_T = GLOBALS_T*;

extern GLOBALS_T Globals;

// ------------------------------------

struct PATHS_T {
    
    std::wstring CurrentFile;
    std::wstring IniFile;
    std::wstring IniFileDefault;
    std::wstring ModuleDirectory;
    std::wstring WorkingDirectory;

};
using PPATHS_T = PATHS_T*;

extern PATHS_T Paths;

// ------------------------------------

struct SETTINGS_T {

    bool SaveSettings;
    bool SaveRecentFiles;
    bool PreserveCaretPos;
    bool SaveFindReplace;
    bool AutoLoadMRUFile;
    int  PathNameFormat;
    bool WordWrap;
    int  WordWrapMode;
    int  WordWrapIndent;
    int  WordWrapSymbols;
    bool ShowWordWrapSymbols;
    bool DocViewOnlyMode;
    bool MatchBraces;
    bool AutoCloseTags;
    bool AutoCloseQuotes;
    bool AutoCloseBrackets;
    int  HighlightCurrentLine;
    int  ChangeHistoryMode;
    bool HyperlinkHotspot;
    int  ColorDefHotspot;
    bool ScrollPastEOF;
    bool ShowHypLnkToolTip;
    bool HighlightUnicodePoints;
    bool AutoIndent;
    bool AutoCompleteWords;
    bool AutoCLexerKeyWords;
    bool AccelWordNavigation;
    bool ShowIndentGuides;
    bool TabsAsSpaces;
    bool TabIndents;
    bool BackspaceUnindents;
    bool TabBackspaceAlwaysIndents;
    int  TabWidth;
    int  IndentWidth;
    bool WarnInconsistentIndents;
    bool AutoDetectIndentSettings;
    bool MultipleSelection;
    bool MarkLongLines;
    int  LongLinesLimit;
    int  LongLineMode;
    bool ShowBookmarkMargin;
    bool ShowLineNumbers;
    bool ShowCodeFolding;
    bool MarkOccurrences;
    bool MarkOccurrencesBookmark;
    bool MarkOccurrencesMatchVisible;
    bool MarkOccurrencesMatchCase;
    bool MarkOccurrencesMatchWholeWords;
    bool MarkOccurrencesCurrentWord;
    bool ViewWhiteSpace;
    bool ViewEOLs;
    bool ViewNonPrintingChars;
    cpi_enc_t DefaultEncoding; // default new file encoding
    bool UseDefaultForFileEncoding;
    bool LoadASCIIasUTF8;
    bool LoadNFOasOEM;
    bool NoEncodingTags;
    bool SkipUnicodeDetection;
    bool SkipANSICodePageDetection;
    int  AnalyzeReliableConfidenceLevel;
    int  DefaultEOLMode;
    bool WarnInconsistEOLs;
    bool FixLineEndings;
    bool FixTrailingBlanks;
    int  PrintHeader;
    int  PrintFooter;
    int  PrintColorMode;
    int  PrintZoom;
    bool SaveBeforeRunningTools;
    bool EvalTinyExprOnSelection;
    FILE_WATCHING_MODE FileWatchingMode;
    bool ResetFileWatching;
    bool MonitoringLog;  // View -> Monitoring Log setting - fixes #5037
    int  EscFunction;
    bool AlwaysOnTop;
    bool MinimizeToTray;
    bool TransparentMode;
    bool FindReplaceTransparentMode;
    int  RenderingTechnology;
    int  Bidirectional;
    bool ShowTitlebar;
    bool ShowMenubar;
    bool ShowToolbar;
    bool ShowStatusbar;
    int  ToolBarTheme;
    bool DpiScaleToolBar;
    int  EncodingDlgSizeX;
    int  EncodingDlgSizeY;
    int  RecodeDlgSizeX;
    int  RecodeDlgSizeY;
    int  FileMRUDlgSizeX;
    int  FileMRUDlgSizeY;
    int  OpenWithDlgSizeX;
    int  OpenWithDlgSizeY;
    int  FavoritesDlgSizeX;
    int  FavoritesDlgSizeY;
    int  AddToFavDlgSizeX;
    int  FindReplaceDlgPosX;
    int  FindReplaceDlgPosY;
    int  CustomSchemesDlgPosX;
    int  CustomSchemesDlgPosY;
    bool MuteMessageBeep;
    bool SplitUndoTypingSeqOnLnBreak;
    bool EditLayoutRTL;
    bool DialogsLayoutRTL;
    int  FocusViewMarkerMode;
    bool PreferredLocale4DateFmt;
    int  AutoSaveInterval;
    bool SearchByClipboardIfEmpty;
    bool ReplaceByClipboardTag;
    bool ResolveToUNCPaths;
    int  DarkModeHiglightContrast;

    AutoSaveBackupOptions AutoSaveOptions;

#ifdef D_NP3_WIN10_DARK_MODE
    WIN_DISPL_MODE WinThemeDarkMode; // auto(0), true(1), false(2)
#endif

    RECT PrintMargin;
    EDITFINDREPLACE EFR_Data;
    std::wstring OpenWithDir;
    std::wstring FavoritesDir;
    std::wstring DefaultDirectoryOverride;
    WCHAR ToolbarButtons[MIDSZ_BUFFER];
    WCHAR MultiEdgeLines[MIDSZ_BUFFER];
    WCHAR CurrentThemeName[SMALL_BUFFER];

};
using PSETTINGS_T = SETTINGS_T*;

extern SETTINGS_T Defaults;
extern SETTINGS_T Settings;


inline bool IsMarkOccurrencesEnabled() { return Settings.MarkOccurrences; }
inline bool IsFocusedViewAllowed() { return IsMarkOccurrencesEnabled() && !Settings.MarkOccurrencesMatchVisible; }
inline bool IsColorDefHotspotEnabled() { return Settings.ColorDefHotspot != 0; }

#ifdef D_NP3_WIN10_DARK_MODE
bool IsDarkModeSupported();     // DarkMode\DarkMode.h
bool ShouldAppsUseDarkModeEx(); // DarkMode\DarkMode.h

inline bool IsSettingDarkMode()
{
    bool const bDark = (Settings.WinThemeDarkMode == WIN_DISPL_MODE::WINDSPMOD_AUTO) ? ShouldAppsUseDarkModeEx()
                                                                                    : (Settings.WinThemeDarkMode == WIN_DISPL_MODE::WINDSPMOD_DARK);
    return bDark && IsDarkModeSupported();
}
#endif

//=============================================================================

struct FLAGS_T {

    int  ToolbarLook;
    int  PrintFileAndLeave;

    bool bHugeFileLoadState;
    bool bDevDebugMode;
    bool bStickyWindowPosition;
    bool bReuseWindow;
    bool bSingleFileInstance;
    bool MultiFileArg;
    bool RelativeFileMRU;
    bool PortableMyDocs;
    bool NoFadeHidden;
    bool SaveBlankNewFile;
    bool SimpleIndentGuides;
    bool NoHTMLGuess;
    bool NoCGIGuess;
    bool NoFileVariables;
    bool ShellUseSystemMRU;
    bool bPreserveFileModTime;

    bool bDoRelaunchElevated;
    bool bSearchPathIfRelative;

    bool bSettingsFileSoftLocked;
    bool bDocViewOnlyFromFileAttr; // dismissible View Only lock inferred from the current file attribute

};
using PFLAGS_T = FLAGS_T*;

extern FLAGS_T Flags;
extern FLAGS_T DefaultFlags;

//=============================================================================

struct SETTINGS2_T {

    int     FileLoadWarningMB;
    int     FileVarScanBytes;
    int     OpacityLevel;
    int     FindReplaceOpacityLevel;
    LONG64  FileCheckInterval;
    FILE_WATCHING_METHOD FileWatchingMethod;
    LONG64  UndoTransactionTimeout;
    int     IMEInteraction;
    int     SciFontQuality;
    int     LaunchInstanceWndPosOffset;
    bool    LaunchInstanceFullVisible;
    int     MaxFileDropInstances;   // -1 = unlimited; 1..100 supported (read-only)
    int     UpdateDelayMarkAllOccurrences;
    bool    DenyVirtualSpaceAccess;
    bool    UseOldStyleBraceMatching;
    int     CurrentLineHorizontalSlop;
    int     CurrentLineVerticalSlop;
    bool    NoCopyLineOnEmptySelection;
    bool    NoCutLineOnEmptySelection;
    bool    SubWrappedLineSelectOnMarginClick;
    bool    LexerSQLNumberSignAsComment;
    bool    AtomicFileSave;
    bool    DiscardOnClosingUntitledPasteBoard;
    int     ExitOnESCSkipLevel;
    int     ZoomTooltipTimeout;
    ZOOM_TOOLTIP_POSITION ZoomTooltipPosition;
    int     WrapAroundTooltipTimeout;
    int     LargeIconScalePrecent;
    int     DarkModeHiglightContrast;
    int     UchardetLanguageFilter;

    float   LocaleAnsiCodePageAnalysisBonus;

#ifdef D_NP3_WIN10_DARK_MODE
    COLORREF DarkModeBkgColor;
    COLORREF DarkModeBtnFaceColor;
    COLORREF DarkModeTxtColor;
#endif

    std::wstring DefaultDirectory;
    std::wstring FileBrowserPath;
    std::wstring GrepWinPath;
    std::wstring AdministrationTool;

    std::wstring WebTemplate1;
    std::wstring WebTemplate2;
    std::wstring WebTemplate3;
    std::wstring HyperlinkShellExURLWithApp;
    std::wstring HyperlinkShellExURLCmdLnArgs;
    std::wstring FileDlgFilters;

    WCHAR FileChangedIndicator[31];
    WCHAR FileDeletedIndicator[31];
    WCHAR FileReadOnlyIndicator[31];
    WCHAR DocViewOnlyIndicator[31];

    WCHAR DefaultExtension[MINI_BUFFER];

    WCHAR AppUserModelID[SMALL_BUFFER];
    WCHAR AutoCompleteFillUpChars[MINI_BUFFER];
    WCHAR LineCommentPostfixStrg[MINI_BUFFER];
    WCHAR ExtendedWhiteSpaceChars[ANSI_CHAR_BUFFER + 1];
    WCHAR AutoCompleteWordCharSet[ANSI_CHAR_BUFFER + 1];

    WCHAR DateTimeFormat[SMALL_BUFFER];
    WCHAR DateTimeLongFormat[SMALL_BUFFER];
    WCHAR TimeStampRegEx[SMALL_BUFFER];
    WCHAR TimeStampFormat[SMALL_BUFFER];

    WCHAR WebTmpl1MenuName[WEBTEMPLATE_MENU_NAME_MAX + 1];
    WCHAR WebTmpl2MenuName[WEBTEMPLATE_MENU_NAME_MAX + 1];
    WCHAR WebTmpl3MenuName[WEBTEMPLATE_MENU_NAME_MAX + 1];
    WCHAR DefaultWindowPosition[MINI_BUFFER];

    WCHAR PreferredLanguageLocaleName[LOCALE_NAME_MAX_LENGTH + 1];

    WCHAR HyperlinkFileProtocolVerb[MICRO_BUFFER];

    WCHAR CopyMultiSelectionSeparator[MICRO_BUFFER];

    WCHAR PasteBoardSeparator[MICRO_BUFFER];
    int   PasteBoardDebounceMs;
    bool  PasteBoardAddTimestamp;
    int   PasteBoardInitialShowMs;

    const WCHAR* CodeFontPrefPrioList[MICRO_BUFFER];
    const WCHAR* TextFontPrefPrioList[MICRO_BUFFER];

};
using PSETTINGS2_T = SETTINGS2_T*;

inline constexpr int Default_ExitOnESCSkipLevel = 2;

extern SETTINGS2_T Settings2;
extern WCHAR Default_PreferredLanguageLocaleName[];



//=============================================================================

struct FOCUSEDVIEW_T {

    bool HideNonMatchedLines;
    bool CodeFoldingAvailable;
    bool ShowCodeFolding;       // <-> Settings.ShowCodeFolding

};
using PFOCUSEDVIEW_T = FOCUSEDVIEW_T*;

extern FOCUSEDVIEW_T FocusedView;

//=============================================================================

#define MIN_FC_POLL_INTERVAL (200LL)
#define MAX_FC_POLL_INTERVAL ((24LL * 60 * 60 * 1000) << 1) // max: 48h

//=============================================================================

struct FILEWATCHING_T {

    FILE_WATCHING_MODE FileWatchingMode;  // <-> Settings.FileWatchingMode;
    LONG64             FileCheckInterval; // <-> std::clamp<long long>(Settings2.FileCheckInterval, MIN_FC_POLL_INTERVAL, MAX_FC_POLL_INTERVAL);
    bool               MonitoringLog;
    int                LogRotateRetryCount;

};
using PFILEWATCHING_T = FILEWATCHING_T*;

extern FILEWATCHING_T FileWatching;

//=============================================================================

enum FileLoadFlags {

    FLF_None                = 0,
    FLF_DontSave            = 1 << 0,
    FLF_New                 = 1 << 1,
    FLF_Reload              = 1 << 2,
    FLF_SkipUnicodeDetect   = 1 << 3,
    FLF_SkipANSICPDetection = 1 << 4,
    FLF_ForceEncDetection   = 1 << 5

};

enum FileSaveFlags {

    FSF_None              = 0,
    FSF_SaveAlways        = 1 << 0,
    FSF_Ask               = 1 << 1,
    FSF_SaveAs            = 1 << 2,
    FSF_SaveCopy          = 1 << 3,
    FSF_AutoSave          = 1 << 4,
    FSF_EndSession        = 1 << 5,  // the save ends the editing session on the file: save point
    FSF_ShutDown          = 1 << 6,  // time-critical save at Windows shutdown or suspend: no atomic save
    FSF_AsIs              = 1 << 7,  // writes the document unchanged: no line-ending or trailing-blank fixes
    FSF_NoFailureReport   = 1 << 8   // a failed automatic save shows no warning: the caller asks about the document

};

//=============================================================================


enum INDENT_TYPE { I_TAB_LN = 0, I_SPC_LN = 1, I_MIX_LN = 2, I_TAB_MOD_X = 3, I_SPC_MOD_X = 4 };

struct EditFileIOStatus {

    cpi_enc_t iEncoding;
    int iEOLMode;
    bool bUnicodeErr;
    bool bCancelDataLoss;
    bool bUnknownExt;
    bool bEncryptedRaw;
    bool bMaybeBinary;
    bool bUTF8WithNul;  // valid UTF-8 containing NUL bytes
    // inconsistent line endings
    bool bInconsistentEOLs;
    // inconsistent indentation
    INDENT_TYPE iGlobalIndent;

    DocLn eolCount[3];
    DocLn indentCount[5];
    bool hasLoadedFileSnapshot;
    WIN32_FILE_ATTRIBUTE_DATA loadedFileSnapshot;
    bool bOutOfMemory;    // the load failed for lack of memory
    bool bTextDiscarded;  // the failed load cleared the document
    bool bSizeReported;   // the size check reported the failure: too large, or a declined warning

};

#define INIT_FILEIO_STATUS { CPI_ANSI_DEFAULT, SC_EOL_CRLF, false, false, false, false, false, false, false, I_MIX_LN, {0,0,0}, {0,0,0,0,0}, false, {0,{}, {}, {},0,0}, false, false, false }

//=============================================================================

// ---------   common defines   --------

inline bool IS_VALID_HANDLE(HANDLE h) noexcept { return h && (h != INVALID_HANDLE_VALUE); }

#define NOTEPAD3_MODULE_DIR_ENV_VAR  L"NOTEPAD3MODULEDIR"

//~#define NP3_VIRTUAL_SPACE_ACCESS_OPTIONS (Settings2.DenyVirtualSpaceAccess ? SCVS_NONE : (SCVS_RECTANGULARSELECTION | SCVS_NOWRAPLINESTART | SCVS_USERACCESSIBLE))
//~#define NP3_VIRTUAL_SPACE_ACCESS_OPTIONS (Settings2.DenyVirtualSpaceAccess ? SCVS_NONE : (SCVS_RECTANGULARSELECTION | SCVS_NOWRAPLINESTART))
// don't use 'SCVS_NOWRAPLINESTART'
#define NP3_VIRTUAL_SPACE_ACCESS_OPTIONS (Settings2.DenyVirtualSpaceAccess ? SCVS_NONE : SCVS_RECTANGULARSELECTION)


//=============================================================================

inline int GET_WRAP_MODE() { return !Globals.fvCurFile.bWordWrap ? SC_WRAP_NONE : ((Settings.WordWrapMode == 0) ? SC_WRAP_WHITESPACE : SC_WRAP_CHAR); }


// The possible notification types are the same as the modificationType bit flags used by SCN_MODIFIED:
// SC_MOD_INSERTTEXT, SC_MOD_DELETETEXT, SC_MOD_CHANGESTYLE, SC_MOD_CHANGEFOLD, SC_PERFORMED_USER,
// SC_PERFORMED_UNDO, SC_PERFORMED_REDO, SC_MULTISTEPUNDOREDO, SC_LASTSTEPINUNDOREDO, SC_MOD_CHANGEMARKER,
// SC_MOD_BEFOREINSERT, SC_MOD_BEFOREDELETE, SC_MULTILINEUNDOREDO, and SC_MODEVENTMASKALL.
// SC_MOD_INSERTCHECK
//
///~ int const evtMask = SC_MODEVENTMASKALL; (!) - don't listen to all events (SC_MOD_CHANGESTYLE) => RECURSION!
///~ SciCall_SetModEventMask(evtMask);
///~ Don't use: SC_PERFORMED_USER | SC_MOD_CHANGESTYLE;
/// SC_MOD_CHANGESTYLE and SC_MOD_CHANGEINDICATOR needs SCI_SETCOMMANDEVENTS=true
//
enum SciEventMask {

    EVM_None     = SC_MOD_NONE,
    EVM_UndoRedo = SC_MOD_CONTAINER | SC_PERFORMED_UNDO | SC_PERFORMED_REDO | SC_MULTILINEUNDOREDO | SC_MULTISTEPUNDOREDO | SC_LASTSTEPINUNDOREDO |
                   SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT | SC_MOD_BEFOREINSERT | SC_MOD_BEFOREDELETE | SC_MOD_INSERTCHECK,
    EVM_Default  = EVM_UndoRedo
    //~EVM_All = SC_MODEVENTMASKALL ~ don't use

};




// from <wininet.h>
#define INTERNET_MAX_PATH_LENGTH        2048
#define INTERNET_MAX_SCHEME_LENGTH      32          // longest protocol name length
#define INTERNET_MAX_URL_LENGTH         (INTERNET_MAX_SCHEME_LENGTH \
                                        + sizeof("://") \
                                        + INTERNET_MAX_PATH_LENGTH)

// ----------------------------------------------------------------------------

// Marks a function as running for the guard's lifetime; the function returns early while its flag is set.
class ReentryGuard
{
public:
    explicit ReentryGuard(bool& running) noexcept : _running(running) { _running = true; }
    ~ReentryGuard() { _running = false; }
    ReentryGuard(const ReentryGuard&) = delete;
    ReentryGuard& operator=(const ReentryGuard&) = delete;

private:
    bool& _running;
};

// ----------------------------------------------------------------------------

inline void SetDialogIconNP3(HWND hwnd)
{
    if (Globals.hDlgIconSmall) {
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(Globals.hDlgIconSmall));
    }
    if (Globals.hDlgIconBig) {
        SendMessage(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(Globals.hDlgIconBig));
    }
}

// ----------------------------------------------------------------------------

//=============================================================================

