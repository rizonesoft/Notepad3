// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Notepad3.cpp                                                                *
*   Main application window functionality                                     *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#include "TargetVersion.h"
#include "tinyexprcpp/np3tinyexpr.h"

#include <algorithm>
#include <atomic>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN64
#define TE_INT_FMT "%lli"
#else
#define TE_INT_FMT "%i"
#endif


#include "Helpers.h"

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
#define _CRTDBG_MAP_ALLOC
#include <cstdlib>
#include <crtdbg.h>
#endif

#include <commctrl.h>
#include <uxtheme.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <commdlg.h>
#include <cstdio>
#include <cstring>
#include <vsstyle.h>

#include "PathLib.h"
#include "Edit.h"
#include "EditRTF.h"
#include "Styles.h"
#include "Dialogs.h"
#include "crypto/crypto.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "VersionEx.h"
#include "MuiLanguage.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Config/Config.h"
#include "DarkMode/DarkMode.h"
#include "FileJob.h"
#include "StyleLexers/EditLexer.h"


DEFINE_ENUM_FLAG_OPERATORS(FileLoadFlags)
DEFINE_ENUM_FLAG_OPERATORS(FileSaveFlags)
DEFINE_ENUM_FLAG_OPERATORS(HYPERLINK_OPS)


// ============================================================================
//
//   Local and global Variables for Notepad3.cpp
//
// ============================================================================

LPCWSTR WordBookMarks[MARKER_NP3_BOOKMARK] = {
    /*0*/ L"back:#0000", // OCC MARKER
    /*1*/ L"back:#FF0000",
    /*2*/ L"back:#00FF00",
    /*3*/ L"back:#0000FF",
    /*4*/ L"back:#FF8000",
    /*5*/ L"back:#0080FF",
    /*6*/ L"back:#FF00FF",
    /*7*/ L"back:#408040",
    /*8*/ L"back:#C080C0"
};


#define RELAUNCH_ELEVATED_BUF_ARG L"tmpfbuf="
constexpr DWORD RELAUNCH_LOADED_TIMEOUT_MS = 30000;

CONSTANTS_T const Constants = {
      2                                    // StdDefaultLexerID
    , L"minipath.exe"                      // FileBrowserMiniPath
#if defined(_M_ARM64)
    , L"grepWin-x64_portable.exe"                    // FileSearchGrepWin (x64 via emulation on ARM64)
#elif defined(_WIN64)
    , L"grepWin-x64_portable.exe"                    // FileSearchGrepWin
#else
    , L"grepWin-x86_portable.exe"                    // FileSearchGrepWin
#endif
    , L"Settings"                          // Inifile Section "Settings"
    , L"Settings2"                         // Inifile Section "Settings2"
    , L"Window"                            // Inifile Section "Window"
    , L"Styles"                            // Inifile Section "Styles"
    , L"Suppressed Messages"               // Inifile Section "SuppressedMessages"
    , {                                    // SuppressKey — keys under [Suppressed Messages]
          L"AllowClearUndoHistory"
        , L"InfoDropCap"
        , L"InfoInstanceExist"
        , L"MsgConv1"
        , L"MsgConv2"
        , L"MsgConv3"
        , L"MsgDiscardUntitled"
        , L"MsgFileSizeWarning"
        , L"MsgFileUnknownExt"
        , L"MsgFindWrap1"
        , L"MsgFindWrap2"
        , L"MsgInvalidRegex"
        , L"MsgNoOrWrongPassphrase"
        , L"MsgNotFound"
        , L"MsgPrefLanguageNotAvailable"
        , L"MsgReplaceCount"
        , L"MsgResetScheme"
        , L"MsgSaveSettingsInfo"
        , L"MsgStickyWinPos"
        , L"MsgUTF32Unsupported"
        , L"NoAdminTool"
        , L"NotSuitableToolbarDim"
        , L"OutOfOccurrenceMarkers"
        , L"PreserveFileModTime"
        , L"QuietKeepReadonlyLock"
        , L"ReloadExSavedCfg"
      }
};


FLAGS_T     Flags = {};
FLAGS_T DefaultFlags = {};

GLOBALS_T   Globals = {};
SETTINGS_T  Settings{};
SETTINGS_T  Defaults{};
SETTINGS2_T Settings2{};

PATHS_T Paths{};

FOCUSEDVIEW_T  FocusedView = {};
FILEWATCHING_T FileWatching = {};

// set by InitScintillaHandle()
HWND      g_hwndEditWindow = nullptr; 
HANDLE    g_hndlScintilla  = nullptr;

// window positioning
WININFO   g_IniWinInfo = INIT_WININFO;
WININFO   g_DefWinInfo = INIT_WININFO;

COLORREF  g_colorCustom[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

sectors_t<prefix_t> g_mxSBPrefix = {};
sectors_t<prefix_t> g_mxSBPostfix = {};

int       g_flagMatchText = 0;
sectors_t<bool> g_iStatusbarVisible = {};
sectors_t<int>  g_iStatusbarWidthSpec = {};
sectors_t<int>  g_vSBSOrder = SectorsFilledWith(-1);

std::wstring g_tchToolbarBitmap;
std::wstring g_tchToolbarBitmapHot;
std::wstring g_tchToolbarBitmapDisabled;

WCHAR Default_PreferredLanguageLocaleName[LOCALE_NAME_MAX_LENGTH + 1] = { L'\0' };

// zoom conversion helper (forward declaration)
static int ZoomPercentToSciLevel(int percent);

// ------------------------------------

std::wstring s_relaunchElevatedFile;

static bool      s_bInitAppDone = false;
bool             s_bIsProcessElevated = false;
static bool      s_bIsUserInAdminGroup = false;
static bool      s_bIsRunAsAdmin = false;
static bool      s_flagSaveOnRelaunch = false;
bool      s_IsThisAnElevatedRelaunch = false;
static std::wstring _RelaunchLoadedEventName(LPCWSTR snapshot);

WCHAR     s_wchWndClass[64] = { L'\0' };

static HWND      s_hwndEditFrame = nullptr;
static bool      s_bPasteBoardListening = false;

static int       s_WinCurrentWidth = 0;

std::wstring s_fileList[FILE_LIST_SIZE];
int       s_cFileList = 0;
int       s_cchiFileList = 0;

static int       s_iSortOptions = 0;
static int       s_iAlignMode = 0;
static bool      s_bIsAppThemed = true;
static UINT      s_msgTaskbarCreated = 0;
WCHAR     s_wchTitleExcerpt[MIDSZ_BUFFER] = { L'\0' };
static LONG64    s_iLastCopyTime = 0;
static bool      s_bLastCopyFromMe = false;
static DWORD     s_dwLastPasteSeqNo = 0;
static bool      s_bLastPasteSeqNoValid = false;
static bool      s_bInMultiEditMode = false;
static bool      s_bCallTipEscDisabled = false;

static int       s_iInitialLine = 0;
static int       s_iInitialColumn = 0;
int       s_iInitialLexer = 0;

static int       s_cyReBar = 0;
static int       s_cyReBarFrame = 0;
static int       s_cxEditFrame = 0;
static int       s_cyEditFrame = 0;
static bool      s_bUndoRedoScroll = false;

// for tiny expression calculation
static double   s_dExpression    = 0.0;
static std::intptr_t s_iExprError     = -1;
static bool     s_bExprIsLogical = false;

TE_OUT_MODE_T s_iTinyExprOutMode = TE_OUT_DEC;

static LPCWSTR const s_pszTinyExprModePrefixW[TE_OUT_MODE_COUNT] = { L"", L"0x", L"0b" };
static LPCSTR  const s_pszTinyExprModePrefixA[TE_OUT_MODE_COUNT] = {  "",  "0x",  "0b" };

char*    s_SelectionBuffer = nullptr;

//~static CONST WCHAR *const s_ToolbarWndClassName = L"NP3_TOOLBAR_CLASS";

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// (!) ENSURE  IDT_FILE_NEW -> IDT_VIEW_NEW_WINDOW corresponds to order of Toolbar.bmp
// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

static TBBUTTON  s_tbbMainWnd[] = {
    { 0, IDT_FILE_NEW, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 31, IDT_VIEW_NEW_WINDOW, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 1, IDT_FILE_OPEN, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 3, IDT_FILE_SAVE, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 2, IDT_FILE_BROWSE, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 27, IDT_FILE_RECENT, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 4, IDT_EDIT_UNDO, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 5, IDT_EDIT_REDO, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 6, IDT_EDIT_CUT, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 7, IDT_EDIT_COPY, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 8, IDT_EDIT_PASTE, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 9, IDT_EDIT_FIND, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 10, IDT_EDIT_REPLACE, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 29, IDT_GREP_WIN_TOOL, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 11, IDT_VIEW_WORDWRAP, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 23, IDT_VIEW_TOGGLEFOLDS, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 25, IDT_VIEW_TOGGLE_VIEW, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 21, IDT_FILE_OPENFAV, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 22, IDT_FILE_ADDTOFAV, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 12, IDT_VIEW_ZOOMIN, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 30, IDT_VIEW_RESETZOOM, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 13, IDT_VIEW_ZOOMOUT, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 14, IDT_VIEW_SCHEME, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 24, IDT_FILE_LAUNCH, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 28, IDT_VIEW_PIN_ON_TOP, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 16, IDT_FILE_EXIT, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 0, 0, 0, BTNS_SEP, { 0 }, 0, 0 },
    { 15, IDT_VIEW_SCHEMECONFIG, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 17, IDT_FILE_SAVEAS, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 18, IDT_FILE_SAVECOPY, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 19, IDT_EDIT_CLEAR, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 20, IDT_FILE_PRINT, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 },
    { 26, IDT_VIEW_CHASING_DOCTAIL, TBSTATE_ENABLED, BTNS_BUTTON, { 0 }, 0, 0 }
};
// don't show buttons beyond this TBBUTTON[] index:
constexpr int TBBUTTON_LAST_DEFAULT = 39;

WCHAR              TBBUTTON_DEFAULT_IDS[256] = { L'\0' };  // filled in _InitGlobals()
extern const WCHAR* const TBBUTTON_DEFAULT_IDS_OLD = L"1 32 2 4 3 28 0 5 6 0 7 8 9 0 10 11 0 30 0 12 0 24 26 0 22 23 0 13 14 0 27 0 15 0 25 0 17";

// ----------------------------------------------------------------------------

const char chr_currency[6] = "$\x80\xA2\xA3\xA5"; // "$€¢£¥" CP-1252

//==============================================================================
//
//  Save Needed Flag
//
static bool s_NeedSavingForced = false; // dirty-flag

static inline bool IsSaveNeeded()
{
    return SciCall_GetModify() || s_NeedSavingForced;
}

void SetSaveNeeded(const bool bSetFlagForced)
{
    if (bSetFlagForced) {
        ++Globals.documentRevision;
    }
    AutoSaveStart(!s_NeedSavingForced);
    if (bSetFlagForced) {
        s_NeedSavingForced = true;
    }
    UpdateToolbar();
}

//==============================================================================
//
//  Recovery copy (FatalTerminateHandler)
//
WCHAR s_recoveryDirectory[FATAL_RECOVERY_PATH_CCH] = { L'\0' };

// Without the directory FatalTerminateHandler offers no recovery copy.
static void _PrepareRecoveryDirectory(HWND hwnd)
{
    std::wstring directory;
    if (Path_GetKnownFolderText(FOLDERID_LocalAppData, directory) != ERROR_SUCCESS) {
        DiagLog(L"Recovery copy: local application data folder unavailable\n");
        return;
    }
    Path_AppendText(directory, L"Rizonesoft\\Notepad3\\Recovery");
    // room for the file name that _WriteRecoveryCopy appends
    if (directory.size() + 128 >= COUNTOF(s_recoveryDirectory)) {
        DiagLog(L"Recovery copy: directory path too long\n");
        return;
    }
    HRESULT const hr = Path_CreateDirectoryExPath(directory.c_str());
    if (FAILED(hr) && (hr != HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))) {
        DiagLog(L"Recovery copy: directory creation failed\n");
        return;
    }
    StringCchCopyW(s_recoveryDirectory, COUNTOF(s_recoveryDirectory), directory.c_str());
    FatalRecovery_SetWindow(hwnd, WM_FATALRECOVERY);
}

// Writes the document as UTF-8 to a new file in the recovery directory and returns a Win32 error.
// Runs inside FatalTerminateHandler: path is a FATAL_RECOVERY_PATH_CCH buffer, and only Scintilla's gap
// move may allocate.
static DWORD _WriteRecoveryCopy(LPWSTR path) noexcept
{
    if (!s_recoveryDirectory[0]) {
        return ERROR_PATH_NOT_FOUND;
    }
    LPCWSTR const name = Paths.CurrentFile.empty() ? L"Untitled" : Path_FindFileNamePath(Paths.CurrentFile.c_str());
    if (FAILED(StringCchPrintfW(path, FATAL_RECOVERY_PATH_CCH, L"%s\\%.64s.recovered-%lu-%llu.txt", s_recoveryDirectory, name,
                                static_cast<unsigned long>(GetCurrentProcessId()), static_cast<unsigned long long>(GetTickCount64())))) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    SciCall_SetStatus(SC_STATUS_OK);
    DocPos const length = SciCall_GetTextLength();
    const char* const text = SciCall_GetCharacterPointer();
    if (!text || Sci_IsStatusFailure()) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    HANDLE const file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError();
    }
    DWORD error = ERROR_SUCCESS;
    DocPos written = 0;
    while (written < length && error == ERROR_SUCCESS) {
        auto const chunk = static_cast<DWORD>(std::min<DocPos>(length - written, static_cast<DocPos>(0x40000000)));
        DWORD done = 0;
        if (!WriteFile(file, text + written, chunk, &done, nullptr)) {
            error = GetLastError();
        } else if (done == 0) {
            error = ERROR_WRITE_FAULT;
        }
        written += done;
    }
    if (error == ERROR_SUCCESS && !FlushFileBuffers(file)) {
        error = GetLastError();
    }
    CloseHandle(file);
    if (error != ERROR_SUCCESS) {
        DeleteFileW(path);
    }
    return error;
}

static inline void SetSavePoint()
{
    SciCall_SetSavePoint();
    UpdateToolbar();
}

void SetSaveDone()
{
    if (s_NeedSavingForced) {
        ++Globals.documentRevision;
    }
    s_NeedSavingForced = false;
    SetSavePoint();
}

//==============================================================================

// current find pattern


// ----------------------------------------------------------------------------

static inline void _SplitUndoTransaction()
{
    if (SciCall_GetUndoSequence() > 0) {
        SciCall_EndUndoAction();
        SciCall_BeginUndoAction();
    }
    else {
        SciCall_BeginUndoAction();
        SciCall_EndUndoAction();
    }
}

// ----------------------------------------------------------------------------

static void _DelayClearCallTip(const LONG64 delay);
static void _DelaySplitUndoTransaction(const LONG64 delay);
static void _DelayUpdateVisibleIndicators(const LONG64 delay);
static bool _IsDropSnapshotPath(std::wstring_view path, bool* failed = nullptr);
static bool _OpenFileInDirectory(LPCWSTR directory, FileLoadFlags fLoadFlags);
static LRESULT HandleFileWatchFailure(WPARAM wParam, LPARAM lParam);
static LRESULT HandleFileWatchCheck(WPARAM wParam, LPARAM lParam);
static LRESULT HandleIniAccessChecked(WPARAM wParam, LPARAM lParam);
static bool CanSaveIniAutomatically();
static void WaitForIniAccessCheck();
static void InvalidateIniAccess();
static void StopIniAccess();
static bool SaveAutomaticSettings();
static void InstallFileWatchingImpl(bool install, bool resetFlags, const WIN32_FILE_ATTRIBUTE_DATA* baseline);
static void StartBackgroundSave(bool report);
static bool FinishBackgroundSave(std::optional<DWORD> timeout, bool report);
static bool AutoSaveNow(bool report);
static DWORD _QueryFileState(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* attributes);
static void _NormalizeDocumentPath(std::wstring& path);
static void DropBackgroundSave();
static bool IsBackgroundSavePending();
static void StartBackgroundReload(WPARAM wParam, LPARAM lParam);
struct TOPMOST_WND_T {
    LPCWSTR pszAppID;
    HWND    hwnd;
};
static BOOL CALLBACK _EnumTopmostWndProc(HWND hwnd, LPARAM lParam) noexcept;
static int _JumpColumn(int colNum) noexcept;

// ----------------------------------------------------------------------------

#if 0
static HANDLE s_hEvent = INVALID_HANDLE_VALUE;
// SetEvent(s_hEvent);
// ResetEvent(s_hEvent);
static bool IsEventSignaled() {
    return (WaitForSingleObject(s_hEvent, 0) == WAIT_OBJECT_0);
}
#endif

// ----------------------------------------------------------------------------


static bool NotifyDocChanged()
{
    return ((SciCall_GetModEventMask() & EVM_Default) == EVM_Default);
}

int DisableDocChangeNotification(bool textMayChange)
{
    if (textMayChange) {
        ++Globals.documentRevision;
    }
    int const currentMask = SciCall_GetModEventMask();
    SciCall_SetModEventMask(EVM_None);
    return currentMask;
}

void EnableDocChangeNotification(const int evm, bool textMayChange)
{
    if (textMayChange) {
        ++Globals.documentRevision;
    }
    SciCall_SetModEventMask(evm);
    if (NotifyDocChanged()) {
        EditUpdateVisibleIndicators();
        UpdateStatusbar(false);
    }
}


//=============================================================================
//
//  Delay Message Queue Handling  (TODO: MultiThreading)
//

static std::vector<CmdMessageQueue_t> MessageQueue; // entries stay queued; a delay of -1 is idle

// ----------------------------------------------------------------------------

static bool _MQ_IsSameCmd(const CmdMessageQueue_t& mqc1, const CmdMessageQueue_t& mqc2)
{
    return (mqc1.cmd == mqc2.cmd)
        && (mqc1.hwnd == mqc2.hwnd)
        && (mqc1.wparam == mqc2.wparam)  // command
        && (mqc1.lparam == mqc2.lparam); // true/false
}

// ----------------------------------------------------------------------------

#define _MQ_TIMER_CYCLE (USER_TIMER_MINIMUM << 1) // 20ms cycle
#define _MQ_IMMEDIATE (USER_TIMER_MINIMUM >> 1)
#define _MQ_FAST (_MQ_TIMER_CYCLE << 1)
#define _MQ_STD (_MQ_TIMER_CYCLE << 2)
#define _MQ_LAZY (_MQ_TIMER_CYCLE << 3)

static constexpr LONG64 _MQ_ms2cycl(LONG64 ms) noexcept { return (ms + USER_TIMER_MINIMUM) / _MQ_TIMER_CYCLE; }

static void _MQ_AppendCmd(CmdMessageQueue_t* const pMsgQCmd, LONG64 cycles)
{
    if (!pMsgQCmd) { return; }

    cycles = std::clamp<long long>(cycles, 0, _MQ_ms2cycl(60000));

    auto const pmqc = std::ranges::find_if(MessageQueue,
                                           [pMsgQCmd](const CmdMessageQueue_t& mqc) { return _MQ_IsSameCmd(mqc, *pMsgQCmd); });

    if (pmqc == MessageQueue.end()) { // NOT found, create one
        MessageQueue.push_back(*pMsgQCmd);
        MessageQueue.back().delay = cycles;
    } else {
        if ((pmqc->delay > 0) && (cycles > 0)) {
            pmqc->delay = (pmqc->delay + cycles) >> 1; // median delay
        } else {
            pmqc->delay = cycles;
        }
    }
    if (0 == cycles) {
        PostMessage(pMsgQCmd->hwnd, pMsgQCmd->cmd, pMsgQCmd->wparam, pMsgQCmd->lparam);
    }
}
// ----------------------------------------------------------------------------


// ----------------------------------------------------------------------------
//
// called by Timer(IDT_TIMER_MRKALL)
//
// TIMERPROC
static void CALLBACK MQ_ExecuteNext(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(hwnd);    // must be main window handle
    UNREFERENCED_PARAMETER(uMsg);    // must be WM_TIMER
    UNREFERENCED_PARAMETER(idEvent); // must be IDT_TIMER_MRKALL
    UNREFERENCED_PARAMETER(dwTime);  // This is the value returned by the GetTickCount() function

    for (CmdMessageQueue_t& mqc : MessageQueue) {
        if (mqc.delay >= 0) {
            --(mqc.delay);  // count down
        }
        if (mqc.delay == 0) {
            PostMessage(mqc.hwnd, mqc.cmd, mqc.wparam, mqc.lparam);
        }
    }
}


//=============================================================================
//
// _QueryFileReadOnly
//
// Sets *readOnly only when the query succeeds.
static DWORD _QueryFileReadOnly(LPCWSTR path, bool* readOnly)
{
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(path, &attributes);
    if (queried != ERROR_SUCCESS) {
        DiagLog(L"Read-only attribute query failed: %lu\n", queried);
        return queried;
    }
    *readOnly = IsReadOnly(attributes.dwFileAttributes);
    return ERROR_SUCCESS;
}

// The title bar and menus read the last known state: a query on the window's thread blocks while an offline share does not answer.
static void SetKnownFileReadOnly(bool readOnly)
{
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    s_fileWatch.readOnly = readOnly;
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
}

static bool IsKnownFileReadOnly()
{
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const readOnly = s_fileWatch.readOnly;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return readOnly;
}

void UpdateDocumentReadOnlyState()
{
    SciCall_SetReadOnly(Settings.DocViewOnlyMode || Flags.bDocViewOnlyFromFileAttr || FileWatching.MonitoringLog || FocusedView.HideNonMatchedLines);
}



//=============================================================================
//
// HasCurrentFileChanged
//

struct FileWatchRun {
    HWND hwnd;
    ULONG generation;
    HANDLE cancel;
    HANDLE baselineChanged;
    std::wstring file;
    std::wstring directory;
    std::atomic<LONG> refs;
    bool immediate;
    bool periodic;
    DWORD interval;
};

FileWatchState s_fileWatch = { SRWLOCK_INIT };
static std::atomic<LONG> s_fileWatchWorkers = 0;
static constexpr LONG MAX_FILE_WATCH_WORKERS = 4;
static HWND s_fileWatchWarning = nullptr;
static bool s_logRotationActive = false;
static LONG64 s_logRotationStarted = 0;

static inline bool IsFileChangedFlagSet() {
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const changed = s_fileWatch.changed;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return changed;
}

static inline bool IsFileDeletedFlagSet() {
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const deleted = s_fileWatch.deleted;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return deleted;
}

// The window was told about the change; it stays unhandled until the flags are reset.
static inline bool IsFileChangeNotified() {
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const notified = s_fileWatch.changed && s_fileWatch.notified;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return notified;
}

// Only the silent indicator keeps the buffer against a changed file; the other modes handle the change.
static inline bool IsKeptFileChange() {
    return (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_INDICATORSILENT) && IsFileChangedFlagSet();
}

static void CALLBACK FileWatchProbeTimerProc(HWND, UINT, UINT_PTR, DWORD) noexcept
{
    KillTimer(Globals.hwndMain, ID_WATCHTIMER); // one-shot
    AcquireSRWLockShared(&s_fileWatch.lock);
    if (s_fileWatch.run) {
        SetEvent(s_fileWatch.run->baselineChanged);
    }
    ReleaseSRWLockShared(&s_fileWatch.lock);
}

// Posted again once a probe's query succeeds: while the file does not answer, the window is not sent to query it.
// A watcher that does not poll is woken for that probe, delayed because the window may drop the message again.
static inline void RearmFileWatchNotification() {
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    s_fileWatch.rearm = true;
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    SetTimer(Globals.hwndMain, ID_WATCHTIMER, 500, FileWatchProbeTimerProc);
}

// A dropped stale message carried an unhandled change: wake the worker to post it in the current generation.
static inline void RepostStaleFileWatchChange() {
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    s_fileWatch.notified = false;
    if (s_fileWatch.run) {
        SetEvent(s_fileWatch.run->baselineChanged);
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
}

static inline void ProbeFileWatch(LPCWSTR path, ULONG generation) {
    if (!path || !*path) { return; }
    for (;;) {
        AcquireSRWLockShared(&s_fileWatch.lock);
        bool const active = generation == s_fileWatch.generation;
        ULONG const version = s_fileWatch.baselineVersion;
        ReleaseSRWLockShared(&s_fileWatch.lock);
        if (!active) { return; }

        WIN32_FILE_ATTRIBUTE_DATA current = {};
        // A failed query is not a deletion: keep the state and retry on the next probe.
        if (Path_QueryAttributesPath(path, &current) != ERROR_SUCCESS) {
            AcquireSRWLockExclusive(&s_fileWatch.lock);
            if (generation == s_fileWatch.generation && version == s_fileWatch.baselineVersion) {
                s_fileWatch.hasObservation = false;
            }
            ReleaseSRWLockExclusive(&s_fileWatch.lock);
            return;
        }
        bool const exists = current.dwFileAttributes != INVALID_FILE_ATTRIBUTES;

        AcquireSRWLockExclusive(&s_fileWatch.lock);
        if (generation != s_fileWatch.generation) {
            ReleaseSRWLockExclusive(&s_fileWatch.lock);
            return;
        }
        s_fileWatch.readOnly = exists && IsReadOnly(current.dwFileAttributes);
        if (s_fileWatch.rearm) {
            s_fileWatch.rearm = s_fileWatch.notified = false;
        }
        if (version != s_fileWatch.baselineVersion) {
            ReleaseSRWLockExclusive(&s_fileWatch.lock);
            continue;
        }
        s_fileWatch.observed = current;
        s_fileWatch.hasObservation = true;
        bool const wasChanged = s_fileWatch.changed;
        bool const wasDeleted = s_fileWatch.deleted;
        bool rewritten = false;
        if (!exists) {
            s_fileWatch.changed |= !s_fileWatch.deleted;
            s_fileWatch.deleted = true;
            s_fileWatch.hasSeen = false;
        } else {
            s_fileWatch.changed |= s_fileWatch.deleted ||
                (s_fileWatch.hasBaseline && !SameFileWatchState(s_fileWatch.baseline, current));
            s_fileWatch.deleted = false;
            if (!s_fileWatch.hasBaseline) {
                s_fileWatch.baseline = current;
                s_fileWatch.hasBaseline = true;
            }
            rewritten = wasChanged && s_fileWatch.hasSeen && !SameFileWatchState(s_fileWatch.seen, current);
            s_fileWatch.seen = current;
            s_fileWatch.hasSeen = true;
        }
        if (s_fileWatch.changed != wasChanged || s_fileWatch.deleted != wasDeleted || rewritten) {
            s_fileWatch.notified = false;
        }
        ReleaseSRWLockExclusive(&s_fileWatch.lock);
        return;
    }
}
// ----------------------------------------------------------------------------

static inline void SetFileObservationDataLocked(bool resetFlags, const WIN32_FILE_ATTRIBUTE_DATA* baseline) {
    if (resetFlags) {
        s_fileWatch.changed = s_fileWatch.deleted = s_fileWatch.notified = s_fileWatch.rearm = false;
    }
    s_fileWatch.hasBaseline = baseline != nullptr;
    s_fileWatch.hasSeen = !resetFlags && baseline;
    if (baseline) {
        s_fileWatch.baseline = *baseline;
        if (s_fileWatch.hasSeen) { s_fileWatch.seen = *baseline; }
    }
    ++s_fileWatch.baselineVersion;
    if (s_fileWatch.run) {
        SetEvent(s_fileWatch.run->baselineChanged);
    }
}

static inline std::optional<WIN32_FILE_ATTRIBUTE_DATA> GetFileWatchBaseline() {
    AcquireSRWLockShared(&s_fileWatch.lock);
    std::optional<WIN32_FILE_ATTRIBUTE_DATA> const baseline =
        s_fileWatch.hasBaseline ? std::optional(s_fileWatch.baseline) : std::nullopt;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return baseline;
}

// The file differs from the last known state and the user has not seen that yet.
static inline bool IsUnseenFileChange(const WIN32_FILE_ATTRIBUTE_DATA& current) {
    if (!IsExistingFile(current.dwFileAttributes) || IsKeptFileChange()) { return false; }
    std::optional<WIN32_FILE_ATTRIBUTE_DATA> const baseline = GetFileWatchBaseline();
    return baseline && !SameFileWatchState(*baseline, current);
}

static inline void SetFileObservationData(bool resetFlags, const WIN32_FILE_ATTRIBUTE_DATA* baseline) {
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    SetFileObservationDataLocked(resetFlags, baseline);
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
}

static inline void ReleaseFileWatchRun(FileWatchRun* run) {
    if (--run->refs == 0) {
        if (run->cancel) { CloseHandle(run->cancel); }
        if (run->baselineChanged) { CloseHandle(run->baselineChanged); }
        delete run;
    }
}

static inline void StopFileWatch(HWND hwnd) {
    if (hwnd) {
        KillTimer(hwnd, ID_WATCHTIMER);
        KillTimer(hwnd, ID_ATOMICSAVETIMER);
        KillTimer(hwnd, ID_LOGROTATETIMER);
    }
    s_logRotationActive = false;
    s_fileWatch.unavailable = false;

    AcquireSRWLockExclusive(&s_fileWatch.lock);
    if (++s_fileWatch.generation == 0) { ++s_fileWatch.generation; }
    s_fileWatch.hasObservation = false;
    s_fileWatch.check = FileWatchCheck::None;
    // notified stays: a kept change is not posted again; a pending message is reposted when it is dropped as stale
    FileWatchRun* const run = s_fileWatch.run;
    s_fileWatch.run = nullptr;
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    if (run) {
        SetEvent(run->cancel);
        ReleaseFileWatchRun(run);
    }
}
// ----------------------------------------------------------------------------

#define TE_ZERO (1.0E-15)
#define TE_FMTA  "%.15g"
#define TE_FMTW  L"%.15g"

// Bounds for safe double -> signed-integer cast. (double)INT_MAX/INT64_MAX may
// round UP to the next power of two, so use literals strictly below 2^31 / 2^63.
#define TE_INT64_DBL_MAX (9.2233720368547758E+18)
#define TE_INT32_DBL_MAX (2.147483648E+9)

// Returns 32 or 64 — the bit width used for HEX/BIN two's-complement display.
// Tracks te_parser::supports_64bit() (constexpr in C++): with the default
// `double` te_type this is 32; if Notepad3 ever switches to long double or
// another 64-bit-precise type, it widens to 64 automatically.
static int _TinyExprBitWidth()
{
    static int s_width = 0;
    if (s_width == 0) {
        s_width = np3::tinyexpr::supports_64bit() ? 64 : 32;
    }
    return s_width;
}

static double _TinyExprIntBound()
{
    return (_TinyExprBitWidth() >= 64) ? TE_INT64_DBL_MAX : TE_INT32_DBL_MAX;
}

static void _FormatBinA(LPSTR pszDest, size_t cchDest, unsigned __int64 u, int width)
{
    // "0b" prefix + up to `width` bits + NUL.
    if (cchDest < 4) {
        if (cchDest > 0) {
            pszDest[0] = '\0';
        }
        return;
    }
    pszDest[0] = '0';
    pszDest[1] = 'b';
    if (u == 0) {
        pszDest[2] = '0';
        pszDest[3] = '\0';
        return;
    }
    int hi = width - 1;
    while (hi > 0 && ((u >> hi) & 1ULL) == 0ULL) {
        --hi;
    }
    size_t pos = 2;
    for (int b = hi; b >= 0 && pos + 1 < cchDest; --b) {
        pszDest[pos++] = static_cast<char>('0' + static_cast<int>((u >> b) & 1ULL));
    }
    pszDest[pos] = '\0';
}

static void _FormatBinW(LPWSTR pszDest, size_t cchDest, unsigned __int64 u, int width)
{
    if (cchDest < 4) {
        if (cchDest > 0) {
            pszDest[0] = L'\0';
        }
        return;
    }
    pszDest[0] = L'0';
    pszDest[1] = L'b';
    if (u == 0) {
        pszDest[2] = L'0';
        pszDest[3] = L'\0';
        return;
    }
    int hi = width - 1;
    while (hi > 0 && ((u >> hi) & 1ULL) == 0ULL) {
        --hi;
    }
    size_t pos = 2;
    for (int b = hi; b >= 0 && pos + 1 < cchDest; --b) {
        pszDest[pos++] = static_cast<WCHAR>(L'0' + static_cast<int>((u >> b) & 1ULL));
    }
    pszDest[pos] = L'\0';
}

void TinyExprToStringA(LPSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical)
{
    // Logical expression with a finite 0/1 result -> render as true/false,
    // overriding hex/binary output modes (booleans are not a numeric value).
    if (bIsLogical && isfinite(dExprEval) && (dExprEval == 0.0 || dExprEval == 1.0)) {
        StringCchCopyA(pszDest, cchDest, (dExprEval == 1.0) ? "true" : "false");
        return;
    }
    if ((s_iTinyExprOutMode != TE_OUT_DEC) && isfinite(dExprEval) && (fabs(dExprEval) < _TinyExprIntBound())) {
        int const              width = _TinyExprBitWidth();
        __int64 const          i64   = llround(dExprEval);
        auto       u     = static_cast<unsigned __int64>(i64);
        if (width < 64) {
            u &= ((1ULL << width) - 1ULL); // truncate to the supported width
        }
        if (s_iTinyExprOutMode == TE_OUT_HEX) {
            if (width >= 64) {
                StringCchPrintfA(pszDest, cchDest, "0x%llX", u);
            } else {
                StringCchPrintfA(pszDest, cchDest, "0x%X", static_cast<unsigned int>(u));
            }
        } else { // TE_OUT_BIN
            _FormatBinA(pszDest, cchDest, u, width);
        }
        return;
    }
    double       intpart = 0.0;
    double const fracpart = modf(dExprEval, &intpart);
    if ((fabs(fracpart) < TE_ZERO) && (fabs(intpart) < 1.0E+21)) {
        StringCchPrintfA(pszDest, cchDest, "%.21g", intpart); // integer full number display
    }
    else {
        StringCchPrintfA(pszDest, cchDest, TE_FMTA, dExprEval);
    }
}
// ----------------------------------------------------------------------------

void TinyExprToString(LPWSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical)
{
    if (bIsLogical && isfinite(dExprEval) && (dExprEval == 0.0 || dExprEval == 1.0)) {
        StringCchCopy(pszDest, cchDest, (dExprEval == 1.0) ? L"true" : L"false");
        return;
    }
    if ((s_iTinyExprOutMode != TE_OUT_DEC) && isfinite(dExprEval) && (fabs(dExprEval) < _TinyExprIntBound())) {
        int const              width = _TinyExprBitWidth();
        __int64 const          i64   = llround(dExprEval);
        auto       u     = static_cast<unsigned __int64>(i64);
        if (width < 64) {
            u &= ((1ULL << width) - 1ULL);
        }
        if (s_iTinyExprOutMode == TE_OUT_HEX) {
            if (width >= 64) {
                StringCchPrintf(pszDest, cchDest, L"0x%llX", u);
            } else {
                StringCchPrintf(pszDest, cchDest, L"0x%X", static_cast<unsigned int>(u));
            }
        } else { // TE_OUT_BIN
            _FormatBinW(pszDest, cchDest, u, width);
        }
        return;
    }
    double       intpart = 0.0;
    double const fracpart = modf(dExprEval, &intpart);
    if ((fabs(fracpart) < TE_ZERO) && (fabs(intpart) < 1.0E+21)) {
        StringCchPrintf(pszDest, cchDest, L"%.21g", intpart); // integer full number display
    }
    else {
        StringCchPrintf(pszDest, cchDest, TE_FMTW, dExprEval);
    }
}
// ----------------------------------------------------------------------------

// One-shot debounce timer: NM_CLICK on STATUS_TINYEXPR arms this; if NM_DBLCLK fires
// within GetDoubleClickTime() ms, the dblclk handler kills the timer so we don't
// copy on a double-click. Otherwise the timer fires once and copies the formatted result.
static VOID CALLBACK TinyExprCopyTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(dwTime);
    KillTimer(hwnd, idEvent); // one-shot

    char chExpr[80] = { '\0' };
    if (s_iExprError == 0) {
        TinyExprToStringA(chExpr, COUNTOF(chExpr), s_dExpression, s_bExprIsLogical);
    } else if (s_iExprError > 0) {
        StringCchPrintfA(chExpr, COUNTOF(chExpr), "%s^[" TE_INT_FMT "]",
                         s_pszTinyExprModePrefixA[s_iTinyExprOutMode], s_iExprError);
    } else {
        return; // nothing meaningful to copy
    }
    SciCall_CopyText(static_cast<DocPos>(StringCchLenA(chExpr, COUNTOF(chExpr))), chExpr);
}
// ----------------------------------------------------------------------------


// Ends the temporary always-on-top window opened around a background URL launch
// (Ctrl+Shift+Click). Restores Notepad3's normal z-order from Settings.AlwaysOnTop.
static VOID CALLBACK _ForegroundLockReleaseTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(dwTime);
    KillTimer(hwnd, idEvent); // one-shot
    LockSetForegroundWindow(LSFW_UNLOCK);
    SetWindowPos(hwnd, Settings.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetForegroundWindow(hwnd);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
// InvalidateStyleRedraw
//
static inline void InvalidateStyleRedraw()
{
    SciCall_SetViewEOL(Settings.ViewEOLs);
}


//=============================================================================
//
// CommandLine Parsing Flags
//
std::optional<std::wstring> s_schemeArg; // empty for /s "", which still selects by name
std::wstring          s_argFilePath;

static cpi_enc_t             s_flagSetEncoding = CPI_NONE;
static int                   s_flagSetEOLMode = 0;
static bool                  s_flagStartAsTrayIcon = false;
static bool                  s_flagKeepTitleExcerpt = false;
static bool                  s_flagNewFromClipboard = false;
static bool                  s_flagPasteBoard = false;
static bool                  s_bPasteBoardFirstPaste = true;
static bool                  s_flagJumpTo = false;
FILE_WATCHING_MODE    s_flagChangeNotify = FILE_WATCHING_MODE::FWM_NO_INIT;
bool                  s_flagQuietCreate = false;
bool                  s_flagLexerSpecified = false;
bool                  s_bAutoLoadedMostRecent = false;
static bool                  s_flagDisplayHelp = false;
static int                   s_iCaretPolicyV = CARET_EVEN;

DWORD _PrepareStartupArgument(LPCWSTR text)
{
    assert(text);
    std::wstring value;
    if (Path_IsRootRelativePath(text)) {
        if (Path_RootViewText(Paths.WorkingDirectory).empty()) { return ERROR_PATH_NOT_FOUND; }
        value.assign(Paths.WorkingDirectory);
        Path_AppendText(value, text);
    }
    else {
        value.assign(text);
    }
    s_argFilePath.swap(value);
    return ERROR_SUCCESS;
}

// Stores text normalized against base; text may alias destination.
static void _NormalizeStartupPath(std::wstring& destination, LPCWSTR text, LPCWSTR base, bool searchPathIfRelative)
{
    assert(text && base);
    std::wstring path(text);
    Path_NormalizeText(path, base, true, searchPathIfRelative, Settings.ResolveToUNCPaths);
    destination.swap(path);
}

void _PrepareElevatedStartupPath(LPCWSTR text)
{
    _NormalizeStartupPath(s_relaunchElevatedFile, text, Paths.ModuleDirectory.c_str(), Flags.bSearchPathIfRelative);
}

// A relative path resolves against the working directory (/f) or the module directory (/fx).
static void _PrepareIniFileArgument(LPCWSTR text, bool besideExe)
{
    std::wstring const& base = besideExe ? Paths.ModuleDirectory : Paths.WorkingDirectory;
    _NormalizeStartupPath(Paths.IniFile, text, base.c_str(), false);
}

LPnp3params _AllocateStartupParams(size_t size, bool report)
{
    auto const params = static_cast<LPnp3params>(AllocMem(size, HEAP_ZERO_MEMORY));
    if (!params) {
        if (report) {
            InfoBoxLastError(L"ActivatePrevInst", ERROR_OUTOFMEMORY);
        }
        else {
            DiagLog(L"Startup: unable to prepare recent file handoff\n");
        }
    }
    return params;
}


//==============================================================================

static volatile HANDLE    s_hEventAppIsClosing = INVALID_HANDLE_VALUE;
static bool IsAppClosing() {
    return (WaitForSingleObject(s_hEventAppIsClosing, 0) == WAIT_OBJECT_0);
}


//==============================================================================

// static forward declarations
static void  _UpdateStatusbarDelayed(bool bForceRedraw);
static void  _UpdateToolbarDelayed();
static void  _UpdateTitlebarDelayed(const HWND hwnd);

//==============================================================================


static void _InitGlobals()
{
    Globals.hLngResContainer = nullptr;

    Globals.hDlgIcon256   = nullptr;
    Globals.hDlgIcon128   = nullptr;
    Globals.hDlgIconBig   = nullptr;
    Globals.hDlgIconSmall = nullptr;
    Globals.hDlgIconPrefs256 = nullptr;
    Globals.hDlgIconPrefs128 = nullptr;
    Globals.hDlgIconPrefs64  = nullptr;

    Globals.hMainMenu = nullptr;
    Globals.pFileMRU = nullptr;
    Globals.pMRUfind = nullptr;
    Globals.pMRUreplace = nullptr;
    Globals.uAvailLngCount = 1;
    Globals.iWrapCol = 80;

    Globals.CmdLnFlag_PosParam = false;
    Globals.CmdLnFlag_AlwaysOnTop = 0;
    Globals.CmdLnFlag_WindowPos = 0;
    Globals.CmdLnFlag_ReuseWindow = 0;
    Globals.CmdLnFlag_SingleFileInstance = 0;
    Globals.CmdLnFlag_MultiFileArg = 0;
    Globals.CmdLnFlag_ShellUseSystemMRU = 0;
    Globals.CmdLnFlag_PrintFileAndLeave = 0;

    Globals.iWhiteSpaceSize = 2;
    Globals.iCaretOutLineFrameSize = 0;
    Globals.iZoomPercent = NP3_DEFAULT_ZOOM;

    Globals.DOSEncoding = CPI_NONE;
    Globals.bZeroBasedColumnIndex = false;
    Globals.bZeroBasedCharacterCount = false;
    Globals.iReplacedOccurrences = 0;
    Globals.iSelectionMarkNumber = 0;
    Globals.iMarkOccurrencesCount = 0;
    Globals.bUseLimitedAutoCCharSet = false;
    Globals.bIsCJKInputCodePage = false;
    Globals.bIniFileFromScratch = false;
    Globals.bFindReplCopySelOrClip = true;
    Globals.bReplaceInitialized = false;
    Globals.FindReplaceMatchFoundState = FR_STATES::FND_NOP;
    Globals.bDocHasInconsistentEOLs = false;
    Globals.bDocUTF8WithNul = false;
    Globals.bMinimizedToTray = false;
    Globals.uCurrentThemeIndex = 0;

    Flags.bHugeFileLoadState = DefaultFlags.bHugeFileLoadState = false;
    Flags.bDevDebugMode = DefaultFlags.bDevDebugMode = false;
    Flags.bStickyWindowPosition = DefaultFlags.bStickyWindowPosition = false;
    Flags.bReuseWindow = DefaultFlags.bReuseWindow = false;
    Flags.bSingleFileInstance = DefaultFlags.bSingleFileInstance = true;
    Flags.MultiFileArg = DefaultFlags.MultiFileArg = false;
    Flags.RelativeFileMRU = DefaultFlags.RelativeFileMRU = true;
    Flags.PortableMyDocs = DefaultFlags.PortableMyDocs = Flags.RelativeFileMRU;
    Flags.NoFadeHidden = DefaultFlags.NoFadeHidden = false;
    Flags.ToolbarLook = DefaultFlags.ToolbarLook = 1;
    Flags.SimpleIndentGuides = DefaultFlags.SimpleIndentGuides = false;
    Flags.NoHTMLGuess =DefaultFlags.NoHTMLGuess = false;
    Flags.NoCGIGuess = DefaultFlags.NoCGIGuess = false;
    Flags.NoFileVariables = DefaultFlags.NoFileVariables = false;
    Flags.SaveBlankNewFile = DefaultFlags.SaveBlankNewFile = true;
    Flags.ShellUseSystemMRU = DefaultFlags.ShellUseSystemMRU = true;
    Flags.PrintFileAndLeave = DefaultFlags.PrintFileAndLeave = 0;
    Flags.bPreserveFileModTime = DefaultFlags.bPreserveFileModTime = false;
    Flags.bDoRelaunchElevated = DefaultFlags.bDoRelaunchElevated = false;
    Flags.bSearchPathIfRelative = DefaultFlags.bSearchPathIfRelative = false;

    Flags.bSettingsFileSoftLocked = DefaultFlags.bSettingsFileSoftLocked = false;
    Flags.bDocViewOnlyFromFileAttr = DefaultFlags.bDocViewOnlyFromFileAttr = false;


    FocusedView.HideNonMatchedLines = false;
    FocusedView.CodeFoldingAvailable = false;
    FocusedView.ShowCodeFolding = true;

    FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
    FileWatching.MonitoringLog = false;

    Paths.IniFile.clear();
    Paths.IniFileDefault.clear();

    // --- dynamicly created globals ---

    WCHAR tchIndex[16] = { L'\0' };
    StringCchPrintf(tchIndex, COUNTOF(tchIndex), L"%i", s_tbbMainWnd[0].iBitmap + 1);
    StringCchCopy(TBBUTTON_DEFAULT_IDS, COUNTOF(TBBUTTON_DEFAULT_IDS), tchIndex);
    assert(TBBUTTON_LAST_DEFAULT <= COUNTOF(s_tbbMainWnd));
    for (int i = 1; i < TBBUTTON_LAST_DEFAULT; ++i) {
        if (s_tbbMainWnd[i].idCommand) {
            StringCchPrintf(tchIndex, COUNTOF(tchIndex), L" %i", s_tbbMainWnd[i].iBitmap + 1);
            StringCchCat(TBBUTTON_DEFAULT_IDS, COUNTOF(TBBUTTON_DEFAULT_IDS), tchIndex);
        } else {
            StringCchCat(TBBUTTON_DEFAULT_IDS, COUNTOF(TBBUTTON_DEFAULT_IDS), L" 0");
        }
    }

    // --- static locals ---

    ThemesItems_Init();
    FindReplaceInit();
    
    // don't allow empty extensions settings => use default ext
    Style_InitFileExtensions();
}


//=============================================================================
//
//  PasteBoard_Start() / PasteBoard_Stop()
//
//  Install / remove the clipboard-format listener and the polling timer used
//  by Clipboard Monitoring (a.k.a. "pasteboard mode"). State is process-local
//  only; it is never persisted to the INI. Mutually exclusive with Tail.
//
static void PasteBoard_Start(HWND hwnd)
{
    if (s_flagPasteBoard) { return; }
    s_bPasteBoardListening = AddClipboardFormatListener(hwnd);
    if (s_bPasteBoardListening) {
        s_iLastCopyTime = 0;
        s_bLastPasteSeqNoValid = false;
        SetTimer(hwnd, ID_PASTEBOARDTIMER, 100, PasteBoardTimerProc);
    }
    s_flagPasteBoard = true;
    s_bPasteBoardFirstPaste = true;
}

bool IsPasteBoardActive()
{
    return s_flagPasteBoard;
}

static void PasteBoard_Stop(HWND hwnd)
{
    KillTimer(hwnd, ID_PASTEBOARDTIMER);
    if (s_bPasteBoardListening) {
        RemoveClipboardFormatListener(hwnd);
        s_bPasteBoardListening = false;
    }
    s_flagPasteBoard = false;
    s_iLastCopyTime = 0;
    s_bLastCopyFromMe = false;
    s_bLastPasteSeqNoValid = false;
    s_bPasteBoardFirstPaste = true;
}


//=============================================================================
//
//  _CleanUpResources()
//
static _invalid_parameter_handler _hOldInvalidParamHandler = nullptr;

static void _CleanUpResources(const HWND hwnd, bool bIsInitialized)
{
    if (hwnd) {
        KillTimer(hwnd, IDT_TIMER_MRKALL);
        KillTimer(hwnd, ID_LOGROTATETIMER);
        KillTimer(hwnd, ID_AUTOSAVETIMER);
        KillTimer(hwnd, ID_PASTEBOARDTIMER);
        KillTimer(hwnd, ID_TINYEXPRCOPYTIMER);
    }

    // Delete any drag-and-drop snapshots this instance still owns.
    _CleanupDropSnapshots(true);

    if (Globals.pStdDarkModeIniStyles) {
        FreeMem(Globals.pStdDarkModeIniStyles);
        Globals.pStdDarkModeIniStyles = nullptr;
    }

    MessageQueue.clear();

    StopFileWatch(hwnd);

    // ---------------------------------------------

    if (s_SelectionBuffer) {
        FreeMem(s_SelectionBuffer);
        s_SelectionBuffer = nullptr;
    }

    // ---------------------------------------------
    // Save Settings should be done elsewhere before
    // ---------------------------------------------

    if (Globals.hMainMenu) {
        DestroyMenu(Globals.hMainMenu);
    }

    #if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
        FreeLanguageResources();
    #endif

    CleanupDlgResources();

    Scintilla_ReleaseResources();

    if (bIsInitialized) {
        //~UnregisterClass(s_ToolbarWndClassName, Globals.hInstance);
        UnregisterClass(s_wchWndClass, Globals.hInstance);
    }

    ReleaseDarkMode();

    // ---  free allocated memory  ---

    MRU_Destroy(Globals.pFileMRU);
    MRU_Destroy(Globals.pMRUfind);
    MRU_Destroy(Globals.pMRUreplace);

    ReleaseEFR(&(Defaults.EFR_Data));
    ReleaseEFR(&(Settings.EFR_Data));

    std::wstring().swap(Paths.CurrentFile);
    std::wstring().swap(Paths.IniFileDefault);
    std::wstring().swap(Paths.IniFile);

    FindReplaceRelease();
    ThemesItems_Release();

    // ---------------------------------------------

    if (Globals.hDlgIcon256) {
        DestroyIcon(Globals.hDlgIcon256);
    }
    if (Globals.hDlgIcon128) {
        DestroyIcon(Globals.hDlgIcon128);
    }
    if (Globals.hDlgIconBig) {
        DestroyIcon(Globals.hDlgIconBig);
    }
    if (Globals.hDlgIconSmall) {
        DestroyIcon(Globals.hDlgIconSmall);
    }
    if (Globals.hDlgIconPrefs256) {
        DestroyIcon(Globals.hDlgIconPrefs256);
    }
    if (Globals.hDlgIconPrefs128) {
        DestroyIcon(Globals.hDlgIconPrefs128);
    }
    if (Globals.hDlgIconPrefs64) {
        DestroyIcon(Globals.hDlgIconPrefs64);
    }
    if (Globals.hIconMsgUser) {
        DestroyIcon(Globals.hIconMsgUser);
    }
    if (Globals.hIconMsgInfo) {
        DestroyIcon(Globals.hIconMsgInfo);
    }
    if (Globals.hIconMsgWarn) {
        DestroyIcon(Globals.hIconMsgWarn);
    }
    if (Globals.hIconMsgError) {
        DestroyIcon(Globals.hIconMsgError);
    }
    if (Globals.hIconMsgQuest) {
        DestroyIcon(Globals.hIconMsgQuest);
    }
    if (Globals.hIconMsgShield) {
        DestroyIcon(Globals.hIconMsgShield);
    }
    if (Globals.hIconMsgWinCmd) {
        DestroyIcon(Globals.hIconMsgWinCmd);
    }
    if (Globals.hIconGrepWinNP3) {
        DestroyIcon(Globals.hIconGrepWinNP3);
    }

    // install previous handler
    if (_hOldInvalidParamHandler) {
        _set_invalid_parameter_handler(_hOldInvalidParamHandler);
    }
    
    CoUninitialize();
    OleUninitialize();
}



//=============================================================================
//
//  InvalidParameterHandler()
//
void InvalidParameterHandler(const wchar_t* expression,
                             const wchar_t* function,
                             const wchar_t* file,
                             unsigned int   line,
                             uintptr_t      pReserved)
{
    UNREFERENCED_PARAMETER(expression);
    UNREFERENCED_PARAMETER(function);
    UNREFERENCED_PARAMETER(file);
    UNREFERENCED_PARAMETER(line);
    UNREFERENCED_PARAMETER(pReserved);
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
    WCHAR msg[256];
    StringCchPrintf(msg, COUNTOF(msg),
                    L"Invalid Parameter in function '%s()' - File:'%s' Line:%i !",
                    function, file, line);
    InfoBoxLastError(msg, ERROR_INVALID_PARAMETER);
#endif
}


//=============================================================================
//
//  WinMain()
//
void _ReportEarlyStartupError(DWORD error)
{
    WCHAR message[512] = { L'\0' };
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                        error, 0, message, COUNTOF(message), nullptr)) {
        StringCchPrintfW(message, COUNTOF(message), L"0x%08lX", error);
    }
    MessageBoxW(nullptr, message, _W(SAPPNAME), MB_OK | MB_ICONERROR);
}

// Scintilla catches its own exceptions and keeps a sticky failure status: it is reported and cleared, and the
// document stays saveable (Undo reverts a partial edit). EditLoadFile() reports and clears its own failure.
// A failure that recurs on every repaint shows one box: the next report waits for an edit or a load (bRearm).
void _ReportEditFailure(bool bRearm)
{
    static bool s_bReported = false;
    if (bRearm) {
        s_bReported = false;
        return;
    }
    if (!Sci_IsStatusFailure()) {
        return;
    }
    DWORD const error = (SciCall_GetStatus() == SC_STATUS_BADALLOC) ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INTERNAL_ERROR;
    SciCall_SetStatus(SC_STATUS_OK);
    if (!s_bReported) {
        s_bReported = true;
        InfoBoxLastError(L"Edit", error);
    }
}

bool _InitializeStartupDirectories()
{
    std::wstring app;
    if (!Path_GetAppDirectoryText(app)) {
        return false;
    }
    std::wstring cwd;
    if (!Path_GetCurrentDirectoryText(cwd) || cwd.empty()) {
        cwd = app;
    }
    Paths.ModuleDirectory.swap(app);
    Paths.WorkingDirectory.swap(cwd);
    return true;
}

// keeps an icon already loaded
static void _LoadScaledIcon(HINSTANCE hInstance, LPCWSTR name, int cx, int cy, HICON* phIcon)
{
    if (*phIcon) {
        return;
    }
    if (FAILED(LoadIconWithScaleDown(hInstance, name, cx, cy, phIcon))) {
        *phIcon = static_cast<HICON>(LoadImage(hInstance, name, IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR | LR_SHARED));
    }
}

int WINAPI wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPWSTR lpCmdLine, _In_ int nShowCmd)
{
    UNREFERENCED_PARAMETER(lpCmdLine);

    std::set_terminate(FatalTerminateHandler);

    // load DLLs only from System32 or by full path (DLL planting)
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    _invalid_parameter_handler const hNewInvalidParamHandler = InvalidParameterHandler;
    _hOldInvalidParamHandler= _set_invalid_parameter_handler(hNewInvalidParamHandler);

#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_CHECK_CRT_DF | _CRTDBG_LEAK_CHECK_DF);
    _CrtSetReportMode(_CRT_ASSERT, 0); // Disable the message box for assertions.
#endif

    _InitGlobals();
    // Dark mode init deferred to after LoadSettings() — see below

    // Windows Class name
    StringCchCopy(s_wchWndClass, COUNTOF(s_wchWndClass), _W(SAPPNAME));

    // Set global variable Globals.hInstance
    Globals.hInstance = hInstance;
    Globals.hPrevInst = hPrevInstance;
    Globals.hndlProcessHeap = GetProcessHeap();

    // now using AllocMen() methods
    s_SelectionBuffer = static_cast<char*>(AllocMem(128, HEAP_ZERO_MEMORY));


    if (!_InitializeStartupDirectories()) {
        _ReportEarlyStartupError(ERROR_GEN_FAILURE);
        return 1;
    }
    // Don't keep working directory locked
    SetCurrentDirectoryW(Paths.ModuleDirectory.c_str());

    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX);

    // check if running at least on Windows 10
    if (!IsWindows10OrGreater()) {
        InfoBoxLastError(L"Application Initialization", ERROR_OLD_WIN_VERSION);
        return 1; // exit
    }


    // DPI awareness is set via manifest (PerMonitorV2)

    // Check if running with elevated privileges
    s_bIsProcessElevated = IsProcessElevated();
    s_bIsUserInAdminGroup = IsUserInAdminGroup();
    s_bIsRunAsAdmin = IsRunAsAdmin();

    // Adapt window class name
    if (s_bIsProcessElevated) {
        StringCchCat(s_wchWndClass, COUNTOF(s_wchWndClass), L"U");
    }

    // Default Encodings (may already be used for command line parsing)
    Encoding_InitDefaults();

    // Command Line, Ini File and Flags
    DWORD const commandLineError = ParseCommandLine();
    if (commandLineError != ERROR_SUCCESS) {
        _ReportEarlyStartupError(commandLineError);
        return 1;
    }

    // Adapt window class name
    if (s_flagPasteBoard) {
        StringCchCat(s_wchWndClass, COUNTOF(s_wchWndClass), L"B");
    }

    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_SPEED_OVER_MEMORY);
    (void)OleInitialize(nullptr);

    // launched w/o args by a link carrying an AppID (taskbar Shift+Click): topmost window of that group does File > New Window
    LPCWSTR lpArgs = PathGetArgsW(GetCommandLineW());
    lpArgs += StrSpnW(lpArgs, L" \t");
    WCHAR wchLinkAppID[SMALL_BUFFER] = { L'\0' };
    if (StrIsEmpty(lpArgs) && SUCCEEDED(GetLaunchLinkAppUserModelID(wchLinkAppID, COUNTOF(wchLinkAppID)))) {
        TOPMOST_WND_T tw = { wchLinkAppID, nullptr };
        EnumWindows(_EnumTopmostWndProc, reinterpret_cast<LPARAM>(&tw));
        if (tw.hwnd) {
            DWORD dwTargetPID = 0;
            GetWindowThreadProcessId(tw.hwnd, &dwTargetPID);
            AllowSetForegroundWindow(dwTargetPID); // let the target bring its new window to front
            DWORD_PTR dwResult = 0;
            if (SendMessageTimeout(tw.hwnd, WM_NEWWINDOWCONFIRM, 0, 0,
                                   SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_NOTIMEOUTIFNOTHUNG | SMTO_ERRORONEXIT,
                                   5000, &dwResult) && dwResult) {
                OleUninitialize();
                CoUninitialize();
                return FALSE; // the target opens the new window
            }
        }
        StringCchCopy(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID), wchLinkAppID); // join the clicked taskbar group
        Globals.CmdLnFlag_ReuseWindow = 1; // new window requested: like -n, ReuseWindow must not activate another instance
    }

    // INI File Handling
    FindIniFile();
    TestIniFile();
    DWORD dwFileSize = 0UL;
    Globals.bCanSaveIniFile = CreateIniFile(Paths.IniFile.c_str(), &dwFileSize);
    Globals.bIniFileFromScratch = (dwFileSize == 0UL);
    if (Globals.bIniFileFromScratch && Globals.bCanSaveIniFile) {
        // Set at least Application Name Section
        IniFileSetString(Paths.IniFile.c_str(), _W(SAPPNAME), nullptr, nullptr);
    }
    LoadSettings();

    InitIniFileSaveMutex();

    PrivateSetCurrentProcessExplicitAppUserModelID(Settings2.AppUserModelID);

    INITCOMMONCONTROLSEX icex = { sizeof(INITCOMMONCONTROLSEX) };
    icex.dwICC = ICC_WIN95_CLASSES | ICC_USEREX_CLASSES | ICC_COOL_CLASSES | ICC_NATIVEFNTCTL_CLASS | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    Scintilla_RegisterClasses(hInstance);

    // Always probe for dark mode OS support (loads UxTheme undocumented APIs)
    // — needed so menu item stays enabled regardless of user's current preference
    SetDarkMode(true);
    if (!IsSettingDarkMode()) {
        SetDarkMode(false); // OS or user says light mode
    }
    ApplyPrintColorModeDefault();

    HRSRC const hRes = FindResourceEx(hInstance, RT_RCDATA, MAKEINTRESOURCE(IDR_STD_DARKMODE_THEME), 
                                                            MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL));
    if (hRes) {
        HGLOBAL const hMem = LoadResource(hInstance, hRes);
        if (hMem) {
            const auto* const resText = static_cast<const char*>(LockResource(hMem));
            DWORD const       size = SizeofResource(hInstance, hRes);
            Globals.pStdDarkModeIniStyles = static_cast<char*>(AllocMem((static_cast<size_t>(size) + 1), 0));
            if (Globals.pStdDarkModeIniStyles) {
                CopyMemory(Globals.pStdDarkModeIniStyles, resText, size);
                Globals.pStdDarkModeIniStyles[size] = '\0'; // zero termination
            }
            FreeResource(hMem);
        }
    }
    Style_ImportTheme(-1); // init (!)
    Style_ImportTheme(Globals.uCurrentThemeIndex);

    //SetProcessDPIAware(); // ->.manifest

    //~Scintilla_LoadDpiForWindow(); done in Sci::Platform_Initialize();

    // ----------------------------------------------------
    // MultiLingual
    //
#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
    LoadLanguageResources(Settings2.PreferredLanguageLocaleName);
#else
    SetMuiLanguage(GetMUILanguageIndexByLocaleName(MUI_BASE_LNG_ID));
#endif

    // ----------------------------------------------------

    UINT const sysDpi = Scintilla_GetWindowDPI(nullptr);
    // ICON_BIG (32x32)
    int const cxb = Scintilla_GetSystemMetricsForDpi(SM_CXICON, sysDpi);
    int const cyb = Scintilla_GetSystemMetricsForDpi(SM_CYICON, sysDpi);
    // ICON_SMALL (16x16)
    int const cxs = Scintilla_GetSystemMetricsForDpi(SM_CXSMICON, sysDpi);
    int const cys = Scintilla_GetSystemMetricsForDpi(SM_CYSMICON, sysDpi);

    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDR_MAINWND), 256, 256, &Globals.hDlgIcon256);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDR_MAINWND), 128, 128, &Globals.hDlgIcon128);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDR_MAINWND), cxb, cyb, &Globals.hDlgIconBig);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDR_MAINWND), cxs, cys, &Globals.hDlgIconSmall);

    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDI_MUI_STYLES), 256, 256, &Globals.hDlgIconPrefs256);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDI_MUI_STYLES), 128, 128, &Globals.hDlgIconPrefs128);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDI_MUI_STYLES), 64, 64, &Globals.hDlgIconPrefs64);

    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDR_MAINWND), cxb, cyb, &Globals.hIconMsgUser);
    _LoadScaledIcon(nullptr, IDI_INFORMATION, cxb, cyb, &Globals.hIconMsgInfo);
    _LoadScaledIcon(nullptr, IDI_WARNING, cxb, cyb, &Globals.hIconMsgWarn);
    _LoadScaledIcon(nullptr, IDI_ERROR, cxb, cyb, &Globals.hIconMsgError);
    _LoadScaledIcon(nullptr, IDI_QUESTION, cxb, cyb, &Globals.hIconMsgQuest);
    _LoadScaledIcon(nullptr, IDI_SHIELD, cxb, cyb, &Globals.hIconMsgShield);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDI_MUI_RUN), cxb, cyb, &Globals.hIconMsgWinCmd);
    _LoadScaledIcon(hInstance, MAKEINTRESOURCE(IDI_MUI_GREPWINNP3), cxs, cys, &Globals.hIconGrepWinNP3);

    if (s_IsThisAnElevatedRelaunch && !IsRunAsAdmin()) {
        InfoBoxLng(MB_ICONSHIELD, nullptr, IDS_MUI_ERR_ELEVATED_RIGHTS);
        s_flagSaveOnRelaunch = false;
    }

    // try autoload most recent file, if activated
    bool const bIsAutoLoadMostRecent = CheckAutoLoadMostRecent();

    // Try to Relaunch with elevated privileges
    if (RelaunchElevated(nullptr)) {
        return FALSE;
    }

    // An elevated relaunch must load its snapshot itself: another window would leave it unloaded.
    // Try to run multiple instances
    if (!s_IsThisAnElevatedRelaunch && RelaunchMultiInst()) {
        return FALSE;
    }
    // Try to activate another window
    if (!s_IsThisAnElevatedRelaunch && ActivatePrevInst(!bIsAutoLoadMostRecent)) {
        if (!bIsAutoLoadMostRecent) {
            return FALSE;
        }
        // instance with most recent exists,
        // so open empty new instance
        s_argFilePath.clear();
    }

    // Command Line Help Dialog
    if (s_flagDisplayHelp) {
        DisplayCmdLineHelp(nullptr);
        _CleanUpResources(nullptr, false);
        return FALSE;
    }

    s_msgTaskbarCreated = RegisterWindowMessage(L"TaskbarCreated");

    Globals.hMainMenu = LoadMenu(Globals.hLngResContainer, MAKEINTRESOURCE(IDR_MUI_MAINMENU));
    if (!Globals.hMainMenu) {
        InfoBoxLastError(L"LoadMenu()", 0);
        _CleanUpResources(nullptr, false);
        return 1;
    }

    Style_InsertThemesMenu(Globals.hMainMenu);

    if (!InitApplication(Globals.hInstance)) {
        _CleanUpResources(nullptr, false);
        return 1;
    }

    HWND const hwnd = InitInstance(Globals.hInstance, nShowCmd);
    if (!hwnd) {
        _CleanUpResources(hwnd, true);
        return 1;
    }

    // !!!  now, SciCall_ functions are available (initialized library)

    DrawMenuBar(hwnd);
    _PrepareRecoveryDirectory(hwnd);

    HACCEL const hAccMain = LoadAccelerators(hInstance,MAKEINTRESOURCE(IDR_MAINWND));
    HACCEL const hAccFindReplace = LoadAccelerators(hInstance,MAKEINTRESOURCE(IDR_ACCFINDREPLACE));
    HACCEL const hAccCoustomizeSchemes = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDR_ACCCUSTOMSCHEMES));

    SetTimer(hwnd, IDT_TIMER_MRKALL, _MQ_TIMER_CYCLE, MQ_ExecuteNext);

    // clear caches
    ResetTmpCache();
    ResetIniFileCache();


    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {

        // a failure of the previous message, whichever path below dispatched it;
        // messages still arrive after the edit window, and with it the Scintilla object, is destroyed
        if (IsWindow(Globals.hwndEdit)) {
            _ReportEditFailure();
        }

        if (IsWindow(Globals.hwndDlgFindReplace) && ((msg.hwnd == Globals.hwndDlgFindReplace) || IsChild(Globals.hwndDlgFindReplace, msg.hwnd))) {
            const int iTr = TranslateAccelerator(Globals.hwndDlgFindReplace, hAccFindReplace, &msg);
            if (iTr || IsDialogMessage(Globals.hwndDlgFindReplace, &msg)) {
                continue;
            }
        }
        if (IsWindow(Globals.hwndDlgCustomizeSchemes) && ((msg.hwnd == Globals.hwndDlgCustomizeSchemes) || IsChild(Globals.hwndDlgCustomizeSchemes, msg.hwnd))) {
            const int iTr = TranslateAccelerator(Globals.hwndDlgCustomizeSchemes, hAccCoustomizeSchemes, &msg);
            if (iTr || IsDialogMessage(Globals.hwndDlgCustomizeSchemes, &msg)) {
                continue;
            }
        }
        if (!TranslateAccelerator(hwnd, hAccMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    FatalRecovery_SetWindow(nullptr, 0);
    _CleanUpResources(hwnd, true);

#ifdef _DEBUG
    _CrtDumpMemoryLeaks();
#endif
    return static_cast<int>(msg.wParam);
}

//=============================================================================
//
//  GetFactoryDefaultWndPos()
//
//
WININFO GetFactoryDefaultWndPos(HWND hwnd, const int flagsPos)
{
    hwnd = hwnd ? hwnd : GetDesktopWindow();
    unsigned int const dpi = Scintilla_GetWindowDPI(hwnd);

    RECT rc = {};
    GetWindowRect(hwnd, &rc);

    // determine monitor by top-left corner of current window
    POINT const ptTopLeft = { rc.left, rc.top };
    HMONITOR const hMonitor = MonitorFromPoint(ptTopLeft, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(MONITORINFO) };
    GetMonitorInfo(hMonitor, &mi);

    rc = mi.rcWork;

    WININFO winfo = INIT_WININFO;
    winfo.y = rc.top;
    winfo.cy = rc.bottom - rc.top;
    winfo.cx = (rc.right - rc.left) / 2;
    winfo.x = (flagsPos == 3) ? rc.left : (rc.left + winfo.cx);
    winfo.max = false;
    winfo.zoom = 100;
    winfo.dpi = dpi;

    // extend by DWM invisible border so visible content fills work area;
    // the top has no invisible margin (title bar sits at window.top).
    // Win11 DWM offset is < SM_CXPADDEDBORDER + SM_CXSIZEFRAME by ~SM_CXBORDER per side.
    int const dwmMargin = GetSystemMetrics(SM_CXPADDEDBORDER) +
                          GetSystemMetrics(SM_CXSIZEFRAME) -
                          2 * GetSystemMetrics(SM_CXBORDER);
    winfo.x  -= dwmMargin;
    winfo.cx += 2 * dwmMargin;
    winfo.cy += dwmMargin;   // bottom only

    return winfo;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  _GetDefaultWinInfoByStrg()
//
static void _IniFileWriteDefaultWindowPosition(WININFO wi)
{
    WCHAR tchScrnDim[64] = { L'\0' };
    StringCchPrintf(tchScrnDim, COUNTOF(tchScrnDim), L"%ix%i " DEF_WIN_POSITION_STRG,
        GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
    StringCchPrintf(Settings2.DefaultWindowPosition, COUNTOF(Settings2.DefaultWindowPosition),
        WINDOWPOS_STRGFORMAT, wi.x, wi.y, wi.cx, wi.cy, wi.dpi, wi.max);
    IniFileSetString(Paths.IniFile.c_str(), Constants.Window_Section, tchScrnDim, Settings2.DefaultWindowPosition);
    IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, DEF_WIN_POSITION_STRG, true);
}

static WININFO _GetDefaultWinInfoByStrg(HWND hwnd, LPCWSTR strDefaultWinPos)
{
    hwnd = hwnd ? hwnd : GetDesktopWindow();
    WININFO const wiDef = GetFactoryDefaultWndPos(hwnd, 2); // std. default position

    if (StrIsEmpty(strDefaultWinPos)) {
        return wiDef;
    }

    WININFO   wi = wiDef;
    int       bMaxi = 0;
    int const itok = swscanf_s(Settings2.DefaultWindowPosition, WINDOWPOS_STRGFORMAT,
        &wi.x, &wi.y, &wi.cx, &wi.cy, &wi.dpi, &bMaxi);
    if (itok == 4 || itok == 5 || itok == 6) { // scan successful
        if (itok == 4) {
            wi.dpi = USER_DEFAULT_SCREEN_DPI;
            wi.max = false;
        }
        else if (itok == 5) { // maybe DPI or Maxi (old)
            if (wi.dpi < (USER_DEFAULT_SCREEN_DPI >> 2)) {
                wi.max = wi.dpi ? true : false;
                wi.dpi = USER_DEFAULT_SCREEN_DPI;
            }
            else {
                wi.max = false;
            }
        }
        else {
            wi.max = bMaxi ? true : false;
        }
    }
    else {
        wi = wiDef;
        if (Globals.bCanSaveIniFile) {
            // overwrite bad defined default position
            _IniFileWriteDefaultWindowPosition(wi);
        }
    }
    return wi;
}


//=============================================================================
//
//  GetWinInfoByFlag()
//
//
WININFO GetWinInfoByFlag(HWND hwnd, const int flagsPos)
{
    hwnd = hwnd ? hwnd : GetDesktopWindow();
    if ((g_DefWinInfo.x == CW_USEDEFAULT) || (g_DefWinInfo.y == CW_USEDEFAULT)) {
        g_DefWinInfo = _GetDefaultWinInfoByStrg(hwnd, Settings2.DefaultWindowPosition);
    }
    
    WININFO winfo = INIT_WININFO;
    if (flagsPos < 0) {
        winfo = GetMyWindowPlacement(hwnd, nullptr, 0, false); // current window position
    } else if (flagsPos == 0) {
        winfo = g_IniWinInfo; // initial window position
    } else if (flagsPos == 1) {
        winfo.x = winfo.y = winfo.cx = winfo.cy = CW_USEDEFAULT;
        winfo.max = false;
        winfo.zoom = 100;
    } else if (flagsPos == 2) {
        winfo = g_DefWinInfo; // NP3 default window position
    } else if (flagsPos == 3) {
        winfo = GetFactoryDefaultWndPos(hwnd, flagsPos);
    } else if ((flagsPos >= 4) && (flagsPos < 256)) {
        RECT rc = {};
        GetWindowRect(hwnd, &rc);
        MONITORINFO mi;
        GetMonitorInfoFromRect(&rc, &mi);
        rc = mi.rcWork;

        int const width = (rc.right - rc.left);
        int const height = (rc.bottom - rc.top);

        if (flagsPos & 8) {
            winfo.x = rc.left + (width >> 1);
        } else {
            winfo.x = rc.left;
        }

        if (flagsPos & (4 | 8)) {
            winfo.cx = (width >> 1);
        } else {
            winfo.cx = width;
        }

        if (flagsPos & 32) {
            winfo.y = rc.top + (height >> 1);
        } else {
            winfo.y = rc.top;
        }

        if (flagsPos & (16 | 32)) {
            winfo.cy = (height >> 1);
        } else {
            winfo.cy = height;
        }

        if (flagsPos & 64) {
            winfo.x = rc.left;
            winfo.y = rc.top;
            winfo.cx = width;
            winfo.cy = height;
        }
        if (flagsPos & 128) {
            winfo = g_DefWinInfo;
            winfo.max = true;
            winfo.zoom = 100;
        }
        winfo.dpi = Scintilla_GetWindowDPI(hwnd);

    } else { // ( > 256) restore window, move upper left corner to Work Area

        RECT rc = {};
        RectFromWinInfo(&winfo, &rc);
        MONITORINFO mi;
        GetMonitorInfoFromRect(&rc, &mi);
        rc = mi.rcWork;
        WININFO wi = winfo;
        wi.cx = wi.cy = 16; // really small
        FitIntoMonitorGeometry(&rc, &wi, SCREEN_MODE::SCR_NORMAL, false);
        winfo.x = wi.x;
        winfo.y = wi.y;
    }

    return winfo;
}


//=============================================================================
//
//  _EnumWndProc : find other Notepad3 window 
//
static BOOL CALLBACK _EnumWndProc(HWND hwnd, LPARAM lParam) noexcept
{
    BOOL  bContinue = TRUE;
    WCHAR szClassName[128] = { L'\0' };

    if (GetClassName(hwnd, szClassName, COUNTOF(szClassName))) {

        if (wcscmp(szClassName, s_wchWndClass) == 0) {

            WCHAR wchReuseLock[32] = { L'\0' };
            DWORD_PTR dwResult = 0;
            HWND const hCtl = GetDlgItem(hwnd, IDC_REUSELOCK);
            if (!hCtl || SendMessageTimeout(hCtl, WM_GETTEXT, COUNTOF(wchReuseLock),
                    reinterpret_cast<LPARAM>(wchReuseLock), SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &dwResult) == 0) {
                return TRUE; // skip unresponsive instance
            }
            auto const iReuseLock = static_cast<UINT>(wcstoul(wchReuseLock, nullptr, 10));
            if ((GetTicks_ms() - iReuseLock) >= REUSEWINDOWLOCKTIMEOUT) {

                *reinterpret_cast<HWND*>(lParam) = hwnd;

                if (IsWindowEnabled(hwnd)) {
                    bContinue = FALSE;
                }
            }
        }
    }
    return bContinue;
}


//=============================================================================
//
//  _EnumTopmostWndProc : find topmost enabled Notepad3 window of an AppID
//
static BOOL CALLBACK _EnumTopmostWndProc(HWND hwnd, LPARAM lParam) noexcept
{
    auto* const ptw = reinterpret_cast<TOPMOST_WND_T*>(lParam);
    WCHAR szClassName[64] = { L'\0' };
    if (!GetClassName(hwnd, szClassName, COUNTOF(szClassName)) || (wcscmp(szClassName, s_wchWndClass) != 0)) {
        return TRUE;
    }
    if (!IsWindowEnabled(hwnd)) { // modal dialog open
        return TRUE;
    }
    WCHAR wchAppID[SMALL_BUFFER] = { L'\0' };
    GetWindowAppUserModelID(hwnd, wchAppID, COUNTOF(wchAppID));
    if (!StrEqualsOrdinalI(wchAppID, ptw->pszAppID)) {
        return TRUE;
    }
    ptw->hwnd = hwnd;
    return FALSE;
}


//=============================================================================
//
//  _EnumWndProc2 : find other Notepad3 window w/ same file loaded
//
struct InstanceLookup {
    std::vector<std::pair<HWND, std::wstring>> windows; // with the path each window shows
    std::wstring buffer;
    DWORD error;
};

static BOOL CALLBACK _EnumWndProc2(HWND hwnd, LPARAM lParam) noexcept
{
    auto* const lookup = reinterpret_cast<InstanceLookup*>(lParam);
    WCHAR szClassName[128] = { L'\0' };

    if (GetClassName(hwnd, szClassName, COUNTOF(szClassName))) {

        if (wcscmp(szClassName, s_wchWndClass) == 0) {

            DWORD_PTR dwResult = 0;
            HWND const hCtl = GetDlgItem(hwnd, IDC_FILENAME);
            lookup->buffer[0] = L'\0';
            if (!hCtl || SendMessageTimeout(hCtl, WM_GETTEXT, lookup->buffer.size(),
                    reinterpret_cast<LPARAM>(lookup->buffer.data()), SMTO_ABORTIFHUNG | SMTO_BLOCK, 500, &dwResult) == 0) {
                return TRUE; // skip unresponsive instance
            }

            if (dwResult >= PATHLONG_MAX_CCH) {
                lookup->error = ERROR_INSUFFICIENT_BUFFER;
                return FALSE;
            }
            if (lookup->buffer[0]) {
                lookup->windows.emplace_back(hwnd, lookup->buffer.c_str());
            }
        }
    }
    return TRUE;
}


InstanceLookupResult FindOtherInstance(HWND* phwnd, LPCWSTR path)
{
    assert(path);
    *phwnd = nullptr;
    if (!*path) {
        return InstanceLookupResult::NotFound;
    }
    InstanceLookup lookup{};
    lookup.buffer.resize(PATHLONG_MAX_CCH + 1, L'\0');
    EnumWindows(_EnumWndProc2, reinterpret_cast<LPARAM>(&lookup));
    if (lookup.windows.empty() && !lookup.error) {
        return InstanceLookupResult::NotFound;
    }

    // The paths are compared by a job; the windows are asked here, because this window's own answer needs its thread.
    struct Match {
        std::vector<std::pair<HWND, std::wstring>> windows;
        std::wstring path;
        std::wstring base;
        bool resolveUNC = false;
        HWND hwnd = nullptr;
        bool canceled = false;
    };
    auto const match = std::make_shared<Match>();
    match->windows = std::move(lookup.windows);
    match->path = path;
    match->base = Paths.WorkingDirectory;
    match->resolveUNC = Settings.ResolveToUNCPaths;
    bool const compared = RunFileJob(path, [match](const std::atomic<bool>& canceled) {
        Path_NormalizeText(match->path, match->base.c_str(), true, false, match->resolveUNC);
        for (auto& [hwnd, candidate] : match->windows) {
            if (canceled) { break; }
            Path_NormalizeText(candidate, match->base.c_str(), true, false, match->resolveUNC);
            if (Path_IsSameFileText(candidate.c_str(), match->path.c_str())) {
                match->hwnd = hwnd;
                break;
            }
        }
        match->canceled = canceled;
    });
    if (!compared || match->canceled) {
        return InstanceLookupResult::Failed;
    }
    if (!match->hwnd && lookup.error) {
        InfoBoxLastError(L"FindOtherInstance", lookup.error);
        return InstanceLookupResult::Failed;
    }
    *phwnd = match->hwnd;
    return match->hwnd ? InstanceLookupResult::Found : InstanceLookupResult::NotFound;
}


//=============================================================================
//
//  _StatusCalcTextSize()
//
static SIZE _StatusCalcTextSize(HWND hwnd, LPCWSTR lpsz)
{
    HDC const hdc = GetDC(hwnd);
    auto const hfont = reinterpret_cast<HGDIOBJ>(SendMessage(hwnd, WM_GETFONT, 0, 0));
    HGDIOBJ const hfold = SelectObject(hdc, hfont);
    int const mmode = SetMapMode(hdc, MM_TEXT);

    SIZE size = { 0L, 0L };
    GetTextExtentPoint32(hdc, lpsz, static_cast<int>(StringCchLenW(lpsz, 0)), &size);

    SetMapMode(hdc, mmode);
    SelectObject(hdc, hfold);
    ReleaseDC(hwnd, hdc);

    return size;
}


//=============================================================================
//
// InitApplication()
//
//
bool InitApplication(const HINSTANCE hInstance)
{
    WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
    wc.style = CS_BYTEALIGNWINDOW | CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = static_cast<WNDPROC>(MainWndProc);
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = hInstance;
    wc.hIcon = Globals.hDlgIcon256;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = UseDarkMode() ? Globals.hbrDarkModeBkgBrush : reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszMenuName = MAKEINTRESOURCE(IDR_MUI_MAINMENU);
    wc.lpszClassName = s_wchWndClass;

    return RegisterClassEx(&wc);
}


#if 0
//=============================================================================
//
// InitToolbarWndClass()
//
bool InitWndClass(const HINSTANCE hInstance, LPCWSTR lpszWndClassName, LPCWSTR lpszCopyFromWC, bool bUnregisterFirst)
{
    if (bUnregisterFirst) {
        UnregisterClass(lpszWndClassName, hInstance);
    }
    WNDCLASSEX wcx = { sizeof(WNDCLASSEX) };
    GetClassInfoEx(hInstance, lpszCopyFromWC, &wcx); // copy members

    //wcx.lpfnWndProc = (WNDPROC)TBWndProc; ~ don't do that
    wcx.hInstance = hInstance; // done already
    wcx.hCursor = LoadCursor(nullptr, IDC_HAND);
    wcx.hbrBackground = UseDarkMode() ? Globals.hbrDarkModeBkgBrush : static_cast<HBRUSH>(COLOR_WINDOW + 1);
    wcx.lpszClassName = lpszWndClassName;

    return RegisterClassEx(&wcx);
}
#endif


//=============================================================================
//
//  _StartupMinimizeMainWnd() / _DeferMinimizeTimerProc()
//  Hoisted from InitInstance() so the same minimize sequence runs either immediately
//  or after the deferred-minimize timer fires (used for the /B + /I startup combo).
//
static void _StartupMinimizeMainWnd(HWND hwndMain)
{
    SetWindowPos(hwndMain, Settings.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    if (!Settings.ShowTitlebar) {
        SetWindowLong(hwndMain, GWL_STYLE, GetWindowLong(hwndMain, GWL_STYLE) & ~WS_CAPTION);
    }
    if (Settings.MinimizeToTray) {
        MinimizeWndToTray(hwndMain);
    }
    else {
        MinimizeWndToTaskbar(hwndMain);
    }
}

static VOID CALLBACK _DeferMinimizeTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(dwTime);
    KillTimer(hwnd, idEvent); // one-shot
    if (IsAsyncKeyDown(VK_CONTROL)) {
        return; // user held Ctrl during the deferral window — keep window visible
    }
    if (!SciCall_CanPaste()) {
        return; // clipboard has nothing pasteable — keep window visible so the user can act
    }
    _StartupMinimizeMainWnd(hwnd);
}


// Best-effort: on failure the path stays as given.
static void _CanonicalizeWorkingPath(std::wstring& path)
{
    (void)Path_CanonicalizeText(path, Paths.WorkingDirectory.c_str());
}


//=============================================================================
//
//  InitInstance() - DarkMode already initialized !
//
HWND InitInstance(const HINSTANCE hInstance, int nCmdShow)
{
    // manual (not automatic) reset & initial state: not signaled (TRUE, FALSE)
    s_hEventAppIsClosing = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    if (!IS_VALID_HANDLE(s_hEventAppIsClosing)) {
        InfoBoxLastError(L"CreateEvent(s_hEventAppIsClosing)", GetLastError());
        return nullptr;
    }

    // init w/o hwnd
    g_IniWinInfo = GetWinInfoByFlag(nullptr, Globals.CmdLnFlag_WindowPos);

    if (Settings2.LaunchInstanceFullVisible) {
        RECT rc = {};
        RectFromWinInfo(&g_IniWinInfo, &rc);
        FitIntoMonitorGeometry(&rc, &g_IniWinInfo, SCREEN_MODE::SCR_NORMAL, false);
    }

    // get monitor coordinates from g_IniWinInfo
    WININFO srcninfo = g_IniWinInfo;

    WinInfoToScreenCoord(&srcninfo);

    Globals.hwndMain = nullptr;

    // initialy hidden/not visible
    DWORD const dwStyle = ((WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN) & ~WS_VISIBLE); // | (g_IniWinInfo.max ? WS_MAXIMIZE : 0);

    HWND const hwndMain = CreateWindowEx(
#if defined(_M_ARM64)
        WS_EX_ACCEPTFILES | WS_EX_COMPOSITED,  // double-buffering reduces flicker on ARM64
#else
        WS_EX_ACCEPTFILES,
#endif
        s_wchWndClass,
        _W(SAPPNAME),
        dwStyle,
        srcninfo.x,
        srcninfo.y,
        srcninfo.cx,
        srcninfo.cy,
        nullptr,
        nullptr,
        hInstance,
        nullptr);
    if (!hwndMain) {
        return nullptr;
    }

    InitWindowCommon(hwndMain, true);
    SetDialogIconNP3(hwndMain);

    //assert("Attach Debugger" && 0);

    // correct infos based on hwnd
    g_DefWinInfo = _GetDefaultWinInfoByStrg(hwndMain, Settings2.DefaultWindowPosition);
    s_WinCurrentWidth = g_IniWinInfo.cx;
    if (g_IniWinInfo.max) {
        nCmdShow = SW_SHOWMAXIMIZED;
    }

    if (Settings.TransparentMode) {
        SetWindowTransparentMode(hwndMain, true, Settings2.OpacityLevel);
    }

    // Determine if starting minimized/tray (don't show window early in that case)
    bool const bStartMinimized = s_flagStartAsTrayIcon || (nCmdShow == SW_MINIMIZE) || (nCmdShow == SW_SHOWMINIMIZED);
    // /B + /I together: show the window long enough for the one-shot auto-paste to land,
    // then minimize via timer (fired below after PasteBoard_Start). Captures s_flagPasteBoard
    // before the PasteBoard activation block clears it.
    bool const bDeferMinimizeForPasteBoard = bStartMinimized && s_flagPasteBoard;

    // Show the window early with the bars already created by WM_CREATE.
    // For the /B + /I deferred-minimize case, force SW_SHOWNORMAL: nCmdShow could be
    // SW_SHOWMINIMIZED (shortcut "Start minimized") which would defeat the purpose.
    if (!bStartMinimized || bDeferMinimizeForPasteBoard) {
        if (!Settings.ShowTitlebar) {
            SetWindowLong(hwndMain, GWL_STYLE, GetWindowLong(hwndMain, GWL_STYLE) & ~WS_CAPTION);
        }
        SetWindowPos(hwndMain, Settings.AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        ShowWindow(hwndMain, bDeferMinimizeForPasteBoard ? SW_SHOWNORMAL : nCmdShow);
        UpdateWindow(hwndMain);
    } else {
        // Keep the rebuild for windows starting minimized (54a7cfc1e).
        CreateBars(hwndMain, hInstance);
    }

    SetMenu(hwndMain, (Settings.ShowMenubar ? Globals.hMainMenu : nullptr));
    DrawMenuBar(hwndMain);

    // Recalculate the client layout after attaching the menu.
    if (!bStartMinimized || bDeferMinimizeForPasteBoard) {
        RECT rc;
        GetClientRect(hwndMain, &rc);
        SendMessage(hwndMain, WM_SIZE, SIZE_RESTORED, MAKELPARAM(rc.right, rc.bottom));
    }

    Globals.hwndMain = hwndMain; // make main window globaly available
    SetWindowAppUserModelID(hwndMain, Settings2.AppUserModelID, _W(SAPPNAME));

    FileLoadFlags fLoadFlags = FLF_None;

    // Source Encoding
    Encoding_Forced(s_flagSetEncoding);

    switch (s_flagChangeNotify) {
    case FILE_WATCHING_MODE::FWM_DONT_CARE:
    case FILE_WATCHING_MODE::FWM_INDICATORSILENT:
    case FILE_WATCHING_MODE::FWM_MSGBOX:
    case FILE_WATCHING_MODE::FWM_AUTORELOAD:
    case FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK:
        FileWatching.FileWatchingMode = s_flagChangeNotify;
        break;
    case FILE_WATCHING_MODE::FWM_NO_INIT:
    default:
        FileWatching.FileWatchingMode = Settings.FileWatchingMode;
        break;
    }

    // Restore saved Monitoring Log setting - fixes #5037
    FileWatching.MonitoringLog = Settings.MonitoringLog;

    // /B (Clipboard Monitoring) and Tail are mutually exclusive. If both would
    // be active at startup, the command-line flag wins for this session only;
    // Settings.MonitoringLog stays untouched so the persisted value survives.
    if (s_flagPasteBoard && FileWatching.MonitoringLog) {
        FileWatching.MonitoringLog = false;
    }

    // initial set text in front of ShowWindow()
    EditSetNewText(Globals.hwndEdit, "", 0, false, false);
    UpdateDocumentReadOnlyState();

    // Pre-set Scintilla background/foreground to match current mode before making
    // the editor visible — prevents white flash in dark mode (Style_SetLexer
    // called later via FileLoad will reset and reapply the full styling)
    SciCall_StyleSetFore(STYLE_DEFAULT, GetModeTextColor(UseDarkMode()));
    SciCall_StyleSetBack(STYLE_DEFAULT, GetModeBkColor(UseDarkMode()));
    SciCall_StyleClearAll();

    // Pre-set margin backgrounds to match current mode (margins use btnface, not editor bkg)
    COLORREF const clrMarginPre = GetModeBtnfaceColor(UseDarkMode());
    SciCall_StyleSetBack(STYLE_LINENUMBER, clrMarginPre);
    SciCall_SetMarginBackN(MARGIN_SCI_LINENUM, clrMarginPre);
    SciCall_SetMarginBackN(MARGIN_SCI_BOOKMRK, clrMarginPre);
    SciCall_SetMarginBackN(MARGIN_SCI_CHGHIST, clrMarginPre);
    SciCall_SetFoldMarginColour(true, clrMarginPre);
    SciCall_SetFoldMarginHiColour(true, clrMarginPre);

    ShowWindowAsync(s_hwndEditFrame, SW_SHOWDEFAULT);
    ShowWindowAsync(Globals.hwndEdit, SW_SHOWDEFAULT);

    if (bStartMinimized && !bDeferMinimizeForPasteBoard) {
        //~SnapToWinInfoPos(hwndMain, g_IniWinInfo, SCR_NORMAL, SW_HIDE);
        _StartupMinimizeMainWnd(hwndMain);
    }
    else {
        // Either not minimizing, or deferring minimize until /B auto-paste lands —
        // the window must paint normally so the user sees the pasted content briefly.
        UpdateWindow(hwndMain);
    }

    bool bOpened = false;

    // Pathname parameter
    if (s_IsThisAnElevatedRelaunch || (!s_argFilePath.empty() /*&& !g_flagNewFromClipboard*/))
    {
        fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
        fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

        // Open from Directory
        _CanonicalizeWorkingPath(s_argFilePath);

        if (!s_IsThisAnElevatedRelaunch && IsExistingDirectory(Path_GetFileAttributesPath(s_argFilePath.c_str()))) {
            bOpened = _OpenFileInDirectory(s_argFilePath.c_str(), fLoadFlags);
        } else {
            // An elevated relaunch loads its snapshot but keeps the original path as the current file.
            std::wstring originalPath;
            if (s_IsThisAnElevatedRelaunch && !s_argFilePath.empty()) {
                originalPath.assign(s_argFilePath);
                _NormalizeDocumentPath(originalPath);
            }
            LPCWSTR const loadPath = s_IsThisAnElevatedRelaunch ? s_relaunchElevatedFile.c_str() : s_argFilePath.c_str();
            bOpened = FileLoad(loadPath, fLoadFlags, 0, 0);
            if (bOpened) {
                if (s_IsThisAnElevatedRelaunch) {
                    InstallFileWatching(false);
                    Paths.CurrentFile.swap(originalPath);
                    // the known state is the snapshot's until the original is queried
                    WIN32_FILE_ATTRIBUTE_DATA original = {};
                    bool const queried = !Paths.CurrentFile.empty() && _QueryFileState(Paths.CurrentFile.c_str(), &original) == ERROR_SUCCESS;
                    if (queried) {
                        SetKnownFileReadOnly(IsReadOnly(original.dwFileAttributes));
                    }
                    SetFileObservationData(true, queried && original.dwFileAttributes != INVALID_FILE_ATTRIBUTES ? &original : nullptr);
                    InstallFileWatching(true);
                    if (!s_flagLexerSpecified) {
                        Style_SetLexerFromFile(Globals.hwndEdit, Paths.CurrentFile.c_str());
                    }

                    // check for temp file and delete, with its possible ".tmp" guard
                    LPCWSTR const snapshot = s_relaunchElevatedFile.c_str();
                    // A failed query may hide the loaded snapshot: delete it and keep the document unsaved.
                    auto const mayExist = [](LPCWSTR path) {
                        WIN32_FILE_ATTRIBUTE_DATA attributes;
                        return Path_QueryAttributesPath(path, &attributes) != ERROR_SUCCESS ||
                               IsExistingFile(attributes.dwFileAttributes);
                    };
                    if (mayExist(snapshot)) {
                        (void)Path_DeleteFilePath(snapshot); // best effort
                        LPCWSTR const extension = Path_FindExtensionPath(snapshot);
                        std::wstring guard(snapshot, extension ? static_cast<size_t>(extension - snapshot) : wcslen(snapshot));
                        guard.append(L".tmp");
                        if (mayExist(guard.c_str())) {
                            (void)Path_DeleteFilePath(guard.c_str());
                        }
                        SetSaveNeeded(true);
                    }
                    // the relaunching window closes only after this confirmation
                    HANDLE const loaded = OpenEventW(EVENT_MODIFY_STATE, FALSE, _RelaunchLoadedEventName(snapshot).c_str());
                    if (loaded) {
                        SetEvent(loaded);
                        CloseHandle(loaded);
                    }

                    if (!Paths.CurrentFile.empty()) {
                        if (s_flagSaveOnRelaunch) {
                            FileSave(FSF_SaveAlways); // issued from elevation instances
                        }
                    }
                }
                else if (s_flagChangeNotify == FILE_WATCHING_MODE::FWM_AUTORELOAD) {
                    FileWatching.MonitoringLog = false; // will be reset in IDM_VIEW_CHASING_DOCTAIL
                    PostWMCommand(hwndMain, IDM_VIEW_CHASING_DOCTAIL);
                }
            }
            else if (s_IsThisAnElevatedRelaunch) {
                // the relaunching window keeps the document and removes the snapshot once this process ends
                CloseApplication();
            }
            else {
                ForgetMissingMostRecent(loadPath);
            }
        }

        s_argFilePath.clear();

    } else {
        cpi_enc_t const forcedEncoding = Encoding_Forced(CPI_GET);
        if (Encoding_IsValid(forcedEncoding)) {
            Encoding_Current(forcedEncoding);
        }
    }

    if (!bOpened) {
        fLoadFlags = FLF_DontSave | FLF_New | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
        FileLoad(L"", fLoadFlags, 0, 0); // init editor frame
    }

    // reset
    Encoding_Forced(CPI_NONE);
    s_flagQuietCreate = false;
    s_flagKeepTitleExcerpt = false;

    // Check for /c [if no file is specified] -- even if a file is specified
    if (s_flagNewFromClipboard) {
        if (SciCall_CanPaste()) {
            bool const bAutoIndent2 = Settings.AutoIndent;
            Settings.AutoIndent = false;
            EditJumpTo(-1, 0);
            LimitNotifyEvents();
            UndoTransActionBegin();
            if (!Sci_IsDocEmpty()) {
                SciCall_NewLine();
            }
            SciCall_Paste();
            SciCall_NewLine();
            EndUndoTransAction();
            RestoreNotifyEvents();
            Settings.AutoIndent = bAutoIndent2;
            if (s_flagJumpTo) {
                SciCall_SetYCaretPolicy(s_iCaretPolicyV | CARET_JUMPS, Settings2.CurrentLineVerticalSlop);
                EditJumpTo(s_iInitialLine, s_iInitialColumn);
                SciCall_SetYCaretPolicy(s_iCaretPolicyV, Settings2.CurrentLineVerticalSlop);
            } else {
                Sci_ScrollSelectionToView();
            }
        }
    }
    else {
        if (s_flagJumpTo) { // Jump to position
            SciCall_SetYCaretPolicy(s_iCaretPolicyV | CARET_JUMPS, Settings2.CurrentLineVerticalSlop);
            EditJumpTo(s_iInitialLine, s_iInitialColumn);
            SciCall_SetYCaretPolicy(s_iCaretPolicyV, Settings2.CurrentLineVerticalSlop);
        }
        else {
            Sci_ScrollSelectionToView();
        }
    }

    // Encoding
    if (s_flagSetEncoding != CPI_NONE) {
        SendMessage(Globals.hwndMain, WM_COMMAND, static_cast<WPARAM>(MAKELONG(IDM_ENCODING_SELECT, IDM_ENCODING_SELECT + s_flagSetEncoding)), 0);
        s_flagSetEncoding = CPI_NONE;
    }

    // EOL mode
    if (s_flagSetEOLMode != 0) {
        SendWMCommand(Globals.hwndMain, IDM_LINEENDINGS_CRLF + s_flagSetEOLMode - 1);
        s_flagSetEOLMode = 0;
    }

    // Match Text
    if (g_flagMatchText && !IsFindPatternEmpty()) {
        if (!Sci_IsDocEmpty()) {

            LPEDITFINDREPLACE const lpefr = FindReplacePrepare();

            if (lpefr && (g_flagMatchText & 2)) {
                if (!s_flagJumpTo) {
                    Sci_SetCaretScrollDocEnd();
                }
                EditFindPrev(Globals.hwndEdit, lpefr, false, false, false);
            } else if (lpefr) {
                if (!s_flagJumpTo) {
                    SciCall_DocumentStart();
                }
                EditFindNext(Globals.hwndEdit, lpefr, false, false, false);
            }
        }
    }

    // Check for Paste Board option -- after loading files
    // /B command-line flag pre-set s_flagPasteBoard = true; the helper expects it false
    // and flips it to true, so clear it first to get a clean activation.
    if (s_flagPasteBoard) {
        s_flagPasteBoard = false;
        PasteBoard_Start(Globals.hwndMain);
        // /B auto-paste: only on a truly empty, untitled buffer (no file
        // argument, no content from /c). Seeding s_iLastCopyTime makes the
        // next PasteBoardTimerProc tick paste the current clipboard as the
        // first entry. The runtime toggle (IDM_EDIT_TOGGLE_PASTEBOARD)
        // deliberately omits this.
        if (Paths.CurrentFile.empty() && Sci_IsDocEmpty()) {
            s_iLastCopyTime = GetTicks_ms();
        }
    }

    // /B + /I: arm the deferred-minimize timer now that PasteBoard is started.
    // PasteBoardInitialShowMs is clamped to 500..5000 at load time.
    if (bDeferMinimizeForPasteBoard) {
        SetTimer(Globals.hwndMain, ID_DEFERMINIMIZETIMER, static_cast<UINT>(Settings2.PasteBoardInitialShowMs), _DeferMinimizeTimerProc);
    }

    // check if a lexer was specified from the command line
    if (s_flagLexerSpecified) {
        if (s_schemeArg) {
            Style_SetLexerFromName(Globals.hwndEdit, Paths.CurrentFile.c_str(), s_schemeArg->c_str());
            s_schemeArg.reset();
        } else if ((s_iInitialLexer >= 0) && (s_iInitialLexer < Style_NumOfLexers())) {
            Style_SetLexerFromID(Globals.hwndEdit, s_iInitialLexer);
        }
        s_flagLexerSpecified = false;
    }

    // If start as tray icon, set current filename as tooltip
    if (s_flagStartAsTrayIcon) {
        SetNotifyIconTitle(Globals.hwndMain);
    }
    Globals.iSelectionMarkNumber = Globals.iMarkOccurrencesCount = Globals.iReplacedOccurrences = 0;

    ResetMouseDWellTime();

    // print file immediately and quit
    if (Globals.CmdLnFlag_PrintFileAndLeave) {
        WCHAR tchPageFmt[32] = { L'\0' };
        WCHAR szDisplayName[MAX_PATH_EXPLICIT];

        GetLngString(IDS_MUI_UNTITLED, szDisplayName, COUNTOF(szDisplayName));
        Path_GetDisplayNamePath(szDisplayName, COUNTOF(szDisplayName), Paths.CurrentFile.c_str(), nullptr, true);

        GetLngString(IDS_MUI_PRINT_PAGENUM, tchPageFmt, COUNTOF(tchPageFmt));

        if (!EditPrint(Globals.hwndEdit, szDisplayName, tchPageFmt)) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_PRINT_ERROR, szDisplayName);
        }
    }

    if (Globals.CmdLnFlag_PrintFileAndLeave || IsAppClosing()) {
        CloseApplication();
    }

    // Clean up stale drag-and-drop snapshots left behind by crashed/killed
    // child instances (older than 24 h).
    _PruneOldDropSnapshots(24UL * 60UL * 60UL);

    // If this instance was launched with a snapshot path as CLI argument
    // (i.e. spawned by a parent NP3 in MsgDropFiles), register it so we
    // own its cleanup on exit.
    if (_IsDropSnapshotPath(Paths.CurrentFile) && !_RegisterDropSnapshot(Paths.CurrentFile.c_str())) {
        DiagLog(L"Drop snapshot registration failed at startup\n");
    }

    s_bInitAppDone = true;

    return Globals.hwndMain;
}


// Asks before the process ends while a given-up write runs.
static bool _ConfirmEndDuringWrite()
{
    if (!IsFileWriteRunning()) { return true; }
    if (WaitForFileJob() && !IsFileWriteRunning()) { return true; }
    return IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2, nullptr, IDS_MUI_FILE_BUSY_CLOSE));
}

//=============================================================================
//
//  MainWndProc()
//
//  Messages are distributed to the MsgXXX-handlers
//
LRESULT CALLBACK MainWndProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept
{
    switch(umsg) {
    case WM_CREATE:
        return MsgCreate(hwnd, wParam, lParam);

    case WM_SETFOCUS:
        SetFocus(Globals.hwndEdit);
        break;

    case WM_CLOSE:
        if (IsWaitingForFileJob()) {
            break;
        }
        SetEvent(s_hEventAppIsClosing);
        InstallFileWatching(false);
        if (IsIconic(hwnd)) {
            ShowWindowAsync(hwnd, SW_RESTORE);
        }
        if (FileSave(FSF_Ask) && _ConfirmEndDuringWrite()) {
            bool const expectsSettings = !Paths.IniFile.empty() && !Flags.bSettingsFileSoftLocked &&
                !Flags.bDoRelaunchElevated && !IsLoadOnlyIniFile();
            if (expectsSettings) { WaitForIniAccessCheck(); }
            if (!expectsSettings || CanSaveIniAutomatically() ||
                IsYesOkay(InfoBoxLng(MB_OKCANCEL | MB_ICONWARNING, nullptr, IDS_MUI_INI_UNAVAILABLE_CLOSE))) {
                DestroyWindow(Globals.hwndMain);
                break;
            }
        }
        {
            ResetEvent(s_hEventAppIsClosing);
            InstallFileWatching(true);
        }
        break;

    case WM_QUERYENDSESSION: {
        // The automatic save asks nothing; a document it leaves unsaved (untitled, read-only, failed or slow write) is asked about.
        bool const autoSaved = (Settings.AutoSaveOptions & ASB_Shutdown) && IsSaveNeeded() && AutoSaveNow(false);
        if ((autoSaved || FileSave(FSF_Ask)) && _ConfirmEndDuringWrite()) {
            return TRUE;
        }
    } break;

	case WM_POWERBROADCAST:
        if (wParam == PBT_APMSUSPEND) {
            if ((Settings.AutoSaveOptions & ASB_Suspend) && IsSaveNeeded()) {
                (void)AutoSaveNow(true);
            }
        }
        break;

    case WM_DESTROY:
    case WM_ENDSESSION:
        return MsgEndSession(hwnd, umsg, wParam, lParam);

    case WM_SYSCOLORCHANGE:
        // update Scintilla colors
        SendMessage(Globals.hwndEdit, WM_SYSCOLORCHANGE, wParam, lParam);
        [[fallthrough]];

    // Reinitialize theme-dependent values and resize windows
    case WM_THEMECHANGED:
        return MsgThemeChanged(hwnd, wParam, lParam);

    case WM_DPICHANGED:
        return MsgDPIChanged(hwnd, wParam, lParam);

    case WM_SIZE:
        return MsgSize(hwnd, wParam, lParam);

    case WM_SETTINGCHANGE: {
        if (IsColorSchemeChangeMessage(lParam)) {
            RefreshTitleBarThemeColor(hwnd);
            SendMessage(Globals.hwndEdit, WM_THEMECHANGED, 0, 0);
        }
        // Forward to Scintilla to refresh mouse scroll settings (issue #5223)
        SendMessage(Globals.hwndEdit, WM_SETTINGCHANGE, wParam, lParam);
    }
    break;

    case WM_DRAWITEM:
        return MsgDrawItem(hwnd, wParam, lParam);

    case WM_DROPFILES:
        return MsgDropFiles(hwnd, wParam, lParam);

    case WM_COPYDATA:
        return MsgCopyData(hwnd, wParam, lParam);

    case WM_CONTEXTMENU:
    case WM_NCRBUTTONDOWN:
        MsgContextMenu(hwnd, umsg, wParam, lParam);
        break;

    case WM_ENTERMENULOOP:
        return MsgEnterMenuLoop(hwnd, wParam);

    case WM_INITMENU:
        return MsgInitMenu(hwnd, wParam, lParam);

#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
    case WM_INITMENUPOPUP:
        if (!HIWORD(lParam)) {
            InitLanguageMenu(reinterpret_cast<HMENU>(wParam));
        }
        break;
#endif

    case WM_EXITMENULOOP:
        return MsgExitMenuLoop(hwnd, wParam);

    case WM_NOTIFY:
        return MsgNotify(hwnd, wParam, lParam);

    //~case WM_KEYDOWN:
    //~    return MsgKeyDown(hwnd, wParam, lParam);

    case WM_FILECHANGEDNOTIFY:
        return MsgFileChangeNotify(hwnd, wParam, lParam);

    case WM_FILEWATCHFAILED:
        return HandleFileWatchFailure(wParam, lParam);

    case WM_FILEWATCHCHECKED:
        return HandleFileWatchCheck(wParam, lParam);

    case WM_INIACCESSCHECKED:
        return HandleIniAccessChecked(wParam, lParam);

    //case WM_PARENTNOTIFY:
    //  if (iLoWParam & WM_DESTROY) {
    //    if (IsWindow(hDlgFindReplace) && (hDlgFindReplace == (HWND)lParam)) {
    //      hDlgFindReplace = NULL;
    //    }
    //  }
    //  break;

    case WM_COMMAND:
        return MsgCommand(hwnd, umsg, wParam, lParam);

    case WM_TRAYMESSAGE:
        return MsgTrayMessage(hwnd, wParam, lParam);

    case WM_NEWWINDOWCONFIRM:
        // Confirm before the slow work: a launcher that times out opens a window of its own.
        // A failing launch below shows its own error.
        ReplyMessage(TRUE);
        SaveAutomaticSettings();
        return DialogNewWindow(hwnd, false, nullptr, nullptr);

    case WM_FATALRECOVERY:
        if (wParam == FATAL_RECOVERY_WRITE) {
            return _WriteRecoveryCopy(reinterpret_cast<LPWSTR>(lParam));
        }
        return IsSaveNeeded();

    //// This message is posted before Notepad3 reactivates itself
    //case WM_CHANGENOTIFYCLEAR:
    //  bPendingChangeNotify = false;
    //  break;

    case WM_CLIPBOARDUPDATE:
        if (s_flagPasteBoard) {
            if (!s_bLastCopyFromMe) {
                s_iLastCopyTime = GetTicks_ms();
            } else {
                s_bLastCopyFromMe = false;
            }
        }
        break;

    case WM_SYSCOMMAND:
        return MsgSysCommand(hwnd, umsg, wParam, lParam);

    //case WM_LBUTTONDBLCLK:
    //  //return DefWindowProc(hwnd, umsg, wParam, lParam);
    //  break;

    case WM_MOUSEWHEEL:
        if (wParam & MK_CONTROL) {
            if (GET_WHEEL_DELTA_WPARAM(wParam) > 0) {
                NP3_ZoomIn();
            } else if (GET_WHEEL_DELTA_WPARAM(wParam) < 0) {
                NP3_ZoomOut();
            }
            ShowZoomCallTip();
        } else if (wParam & MK_RBUTTON) {
            // Hold RIGHT MOUSE BUTTON and SCROLL to cycle through UNDO history
            if (GET_WHEEL_DELTA_WPARAM(wParam) > 0) {
                s_bUndoRedoScroll = true;
                //LimitNotifyEvents(EVM_UndoRedo);
                SciCall_Redo();
                //RestoreNotifyEvents();
            } else if (GET_WHEEL_DELTA_WPARAM(wParam) < 0) {
                s_bUndoRedoScroll = true;
                //LimitNotifyEvents(EVM_UndoRedo);
                SciCall_Undo();
                //RestoreNotifyEvents();
            }
        }
        break;

    case WM_INPUTLANGCHANGE:
        Globals.bIsCJKInputCodePage = IsDBCSCodePage(Scintilla_InputCodePage());
        break;

    case WM_UAHINITMENU:
    case WM_UAHDRAWMENU:
    case WM_UAHDRAWMENUITEM:
    case WM_UAHDESTROYWINDOW:
    case WM_UAHMEASUREMENUITEM:
        return MsgUahMenuBar(hwnd, umsg, wParam, lParam);

    case WM_NCACTIVATE:
    case WM_NCPAINT: {
        LRESULT const res = DefWindowProc(hwnd, umsg, wParam, lParam);
        if (UseDarkMode()) {
            // handle dark menu bottom line
            MsgUahMenuBar(hwnd, umsg, wParam, lParam);
        }
        return res;
    }

    default:
        if (umsg == s_msgTaskbarCreated) {
            if (!IsWindowVisible(hwnd)) {
                ShowNotifyIcon(hwnd, true);
            }
            SetNotifyIconTitle(hwnd);
        }
        return DefWindowProc(hwnd, umsg, wParam, lParam);
    }
    return FALSE;
}


//=============================================================================
//
//  Auto-Scroll (middle-click continuous scroll, Firefox-style)
//

constexpr int ID_AUTOSCROLLTIMER = 0xA004;
constexpr int AUTOSCROLL_TIMER_MS             = 30;
constexpr int AUTOSCROLL_DEADZONE             = 15;
constexpr double AUTOSCROLL_DIVISOR              = 60.0;
constexpr int AUTOSCROLL_CLICK_THRESHOLD_MS  = 200;

static bool      s_bAutoScrollMode = false;
static bool      s_bAutoScrollHeld = false;
static ULONGLONG s_dwAutoScrollStartTick = 0;
static POINT     s_ptAutoScrollOrigin = { 0, 0 };
static POINT     s_ptAutoScrollMouse = { 0, 0 };
static double    s_dAutoScrollAccumY = 0.0;

static bool _IsAutoScrollMode()
{
    return s_bAutoScrollMode;
}

static bool _IsAutoScrollHeld()
{
    return s_bAutoScrollHeld;
}

static ULONGLONG _GetAutoScrollStartTick()
{
    return s_dwAutoScrollStartTick;
}

static void _SetAutoScrollHeld(bool held)
{
    s_bAutoScrollHeld = held;
}

static void _AutoScrollUpdateMouse(POINT pt)
{
    s_ptAutoScrollMouse = pt;
}


//=============================================================================
//
//  _AutoScrollStop()
//
static void _AutoScrollStop(HWND hwndEdit)
{
    if (s_bAutoScrollMode) {
        KillTimer(hwndEdit, ID_AUTOSCROLLTIMER);
        ReleaseCapture();
        SciCall_SetCursor(SC_CURSORNORMAL);
        s_bAutoScrollMode = false;
        s_bAutoScrollHeld = false;
        s_dAutoScrollAccumY = 0.0;
    }
}


//=============================================================================
//
//  _AutoScrollTimerProc()
//
static void CALLBACK _AutoScrollTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(dwTime);

    if (!s_bAutoScrollMode) {
        KillTimer(hwnd, ID_AUTOSCROLLTIMER);
        return;
    }

    int const deltaY = s_ptAutoScrollMouse.y - s_ptAutoScrollOrigin.y;

    if (abs(deltaY) <= AUTOSCROLL_DEADZONE) {
        s_dAutoScrollAccumY = 0.0;
        return;
    }

    // Speed: proportional to distance beyond dead zone
    double const speed = static_cast<double>(deltaY - (deltaY > 0 ? AUTOSCROLL_DEADZONE : -AUTOSCROLL_DEADZONE)) / AUTOSCROLL_DIVISOR;
    s_dAutoScrollAccumY += speed;

    auto const linesToScroll = static_cast<DocLn>(s_dAutoScrollAccumY);
    if (linesToScroll != 0) {
        SciCall_LineScroll(0, linesToScroll);
        s_dAutoScrollAccumY -= static_cast<double>(linesToScroll);
    }
}


//=============================================================================
//
//  _AutoScrollStart()
//
static void _AutoScrollStart(HWND hwndEdit, POINT pt)
{
    s_bAutoScrollMode = true;
    s_bAutoScrollHeld = false;
    s_dwAutoScrollStartTick = GetTickCount64();
    s_ptAutoScrollOrigin = pt;
    s_ptAutoScrollMouse = pt;
    s_dAutoScrollAccumY = 0.0;
    SetCapture(hwndEdit);
    SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
    SetTimer(hwndEdit, ID_AUTOSCROLLTIMER, AUTOSCROLL_TIMER_MS, _AutoScrollTimerProc);
}


static LRESULT CALLBACK _EditSubclassProc(
    HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData) noexcept
{
    UNREFERENCED_PARAMETER(dwRefData);

    switch (uMsg) {

    case WM_MBUTTONDOWN: {
        if (_IsAutoScrollMode()) {
            _AutoScrollStop(hwnd);
        } else {
            POINT const pt = POINTFromLParam(lParam);
            DocPos const pos = SciCall_CharPositionFromPointClose(pt.x, pt.y);
            if ((pos >= 0) && SciCall_IndicatorValueAt(INDIC_NP3_HYPERLINK, pos)) {
                HandleHotSpotURLClicked(pos, OPEN_WITH_BROWSER);
            } else {
                _SetAutoScrollHeld(true);
                _AutoScrollStart(hwnd, pt);
            }
        }
        return 0;
    }

    case WM_MBUTTONUP: {
        if (_IsAutoScrollMode() && _IsAutoScrollHeld()) {
            ULONGLONG const elapsed = GetTickCount64() - _GetAutoScrollStartTick();
            if (elapsed > AUTOSCROLL_CLICK_THRESHOLD_MS) {
                // Hold-to-scroll: stop on release
                _AutoScrollStop(hwnd);
            } else {
                // Quick click: keep scrolling (toggle mode)
                _SetAutoScrollHeld(false);
            }
            return 0;
        }
        break;
    }

    case WM_MOUSEMOVE:
        if (_IsAutoScrollMode()) {
            _AutoScrollUpdateMouse(POINTFromLParam(lParam));
            SetCursor(LoadCursor(nullptr, IDC_SIZEALL));  // maintain four-way arrow
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        if (_IsAutoScrollMode()) {
            _AutoScrollStop(hwnd);
            return 0;
        }
        break;

    case WM_MOUSEWHEEL:
        if (_IsAutoScrollMode()) {
            _AutoScrollStop(hwnd);
            return 0;
        }
        break;

    case WM_SETCURSOR:
        if (_IsAutoScrollMode()) {
            SetCursor(LoadCursor(nullptr, IDC_SIZEALL));
            return TRUE;
        }
        break;

    case WM_CAPTURECHANGED:
        if (_IsAutoScrollMode() && (reinterpret_cast<HWND>(lParam) != hwnd)) {
            _AutoScrollStop(hwnd);
        }
        break;

    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, _EditSubclassProc, uIdSubclass);
        break;
    }

    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}


//=============================================================================
//
//  _SetWrapStartIndent()
//
static void _SetWrapStartIndent()
{
    int i = 0;
    switch (Settings.WordWrapIndent) {
    case 1:
        i = 1;
        break;
    case 2:
        i = 2;
        break;
    case 3:
        i = (Globals.fvCurFile.iIndentWidth) ? 1 * Globals.fvCurFile.iIndentWidth : 1 * Globals.fvCurFile.iTabWidth;
        break;
    case 4:
        i = (Globals.fvCurFile.iIndentWidth) ? 2 * Globals.fvCurFile.iIndentWidth : 2 * Globals.fvCurFile.iTabWidth;
        break;
    default:
        break;
    }
    SciCall_SetWrapStartIndent(i);
}


//=============================================================================
//
//  _SetWrapIndentMode()
//
static void _SetWrapIndentMode()
{
    BeginWaitCursorUID(Flags.bHugeFileLoadState, IDS_MUI_SB_WRAP_LINES);

    Sci_SetWrapModeEx(GET_WRAP_MODE());

    if (Settings.WordWrapIndent == 5) {
        SciCall_SetWrapIndentMode(SC_WRAPINDENT_SAME);
    } else if (Settings.WordWrapIndent == 6) {
        SciCall_SetWrapIndentMode(SC_WRAPINDENT_INDENT);
    } else if (Settings.WordWrapIndent == 7) {
        SciCall_SetWrapIndentMode(SC_WRAPINDENT_DEEPINDENT);
    } else {
        _SetWrapStartIndent();
        SciCall_SetWrapIndentMode(SC_WRAPINDENT_FIXED);
    }

    EndWaitCursor();
}


//=============================================================================
//
//  _SetWrapVisualFlags()
//
static void _SetWrapVisualFlags(HWND hwndEditCtrl)
{
    UNREFERENCED_PARAMETER(hwndEditCtrl);

    if (Settings.ShowWordWrapSymbols) {
        int wrapVisualFlags = 0;
        int wrapVisualFlagsLocation = 0;
        if (Settings.WordWrapSymbols == 0) {
            Settings.WordWrapSymbols = 22;
        }
        switch (Settings.WordWrapSymbols % 10) {
        case 1:
            wrapVisualFlags |= SC_WRAPVISUALFLAG_END;
            wrapVisualFlagsLocation |= SC_WRAPVISUALFLAGLOC_END_BY_TEXT;
            break;
        case 2:
            wrapVisualFlags |= SC_WRAPVISUALFLAG_END;
            break;
        }
        switch (((Settings.WordWrapSymbols % 100) - (Settings.WordWrapSymbols % 10)) / 10) {
        case 1:
            wrapVisualFlags |= SC_WRAPVISUALFLAG_START;
            wrapVisualFlagsLocation |= SC_WRAPVISUALFLAGLOC_START_BY_TEXT;
            break;
        case 2:
            wrapVisualFlags |= SC_WRAPVISUALFLAG_START;
            break;
        }
        SciCall_SetWrapVisualFlags(wrapVisualFlags);
        SciCall_SetWrapVisualFlagsLocation(wrapVisualFlagsLocation);
    } else {
        SciCall_SetWrapVisualFlags(0);
    }
}


//=============================================================================
//
//  InitializeSciEditCtrl()
//
static void  _InitializeSciEditCtrl(HWND hwndEditCtrl)
{
    InitWindowCommon(hwndEditCtrl, true);

    SciCall_SetTechnology(Settings.RenderingTechnology);
    Settings.RenderingTechnology = SciCall_GetTechnology();
    SciCall_SetBidirectional(Settings.Bidirectional);  // experimental
    Settings.Bidirectional = SciCall_GetBidirectional();

    if (SciCall_SupportsFeature(SC_SUPPORTS_THREAD_SAFE_MEASURE_WIDTHS)) {
        SciCall_SetLayoutThreads(static_cast<int>(std::max<DWORD>(2, GetNumberOfProcessors()))); // MultiThreading Layout (SCI v5.2.0)
    }
    //~SciCall_SetPhasesDraw(SC_PHASES_TWO);   // (= default)
    SciCall_SetPhasesDraw(SC_PHASES_MULTIPLE);
    SciCall_SetLayoutCache(SC_CACHE_PAGE);     //~ SC_CACHE_DOCUMENT ~ beware of memory consumption !

    // Idle Styling (very large text)
    SciCall_SetIdleStyling(SC_IDLESTYLING_NONE); // needed for focused view

    SciCall_SetModEventMask(EVM_Default);
    SciCall_SetCommandEvents(false); // speedup folding

    SciCall_StyleSetCharacterSet(STYLE_DEFAULT, SC_CHARSET_DEFAULT);
    SciCall_SetCodePage(SC_CP_UTF8); // fixed internal UTF-8 (Sci:default)

    SciCall_SetMargins(NUMBER_OF_MARGINS);
    SciCall_SetMarginTypeN(MARGIN_SCI_LINENUM, SC_MARGIN_NUMBER);

    SciCall_SetMarginTypeN(MARGIN_SCI_BOOKMRK, SC_MARGIN_SYMBOL);
    SciCall_SetMarginMaskN(MARGIN_SCI_BOOKMRK, ~SC_MASK_FOLDERS & ~MARGIN_MARK_HISTORY_MASK);

    SciCall_SetMarginTypeN(MARGIN_SCI_CHGHIST, SC_MARGIN_SYMBOL);
    SciCall_SetMarginMaskN(MARGIN_SCI_CHGHIST, MARGIN_MARK_HISTORY_MASK);

    SciCall_SetMarginTypeN(MARGIN_SCI_FOLDING, SC_MARGIN_COLOUR);
    SciCall_SetMarginMaskN(MARGIN_SCI_FOLDING, SC_MASK_FOLDERS);

    //~SciCall_SetMarginLeft(1); ~ set by STYLE_INDENTGUIDE
    //~SciCall_SetMarginRight(1);

    SciCall_SetEOLMode(Settings.DefaultEOLMode);
    SciCall_SetPasteConvertEndings(true);
    SciCall_UsePopUp(SC_POPUP_TEXT);
    SciCall_SetScrollWidthTracking(true);
    // SciCall_SetScrollWidth(2000);

    SciCall_SetMultipleSelection(Settings.MultipleSelection);
    SciCall_SetMultiPaste(SC_MULTIPASTE_EACH); // paste into rectangular selection
    SciCall_SetAdditionalSelectionTyping(true);
    SciCall_SetMouseSelectionRectangularSwitch(true);
    SciCall_SetVirtualSpaceOptions(NP3_VIRTUAL_SPACE_ACCESS_OPTIONS);
    SciCall_AutoCSetMulti(SC_MULTIAUTOC_EACH);

    SciCall_SetAdditionalCaretsBlink(true);
    SciCall_SetAdditionalCaretsVisible(true);

    // assign command keys
    SciCall_AssignCmdKey(SCK_NEXT + (SCMOD_CTRL << 16), SCI_PARADOWN);
    SciCall_AssignCmdKey(SCK_PRIOR + (SCMOD_CTRL << 16), SCI_PARAUP);
    SciCall_AssignCmdKey(SCK_NEXT + ((SCMOD_CTRL | SCMOD_SHIFT) << 16), SCI_PARADOWNEXTEND);
    SciCall_AssignCmdKey(SCK_PRIOR + ((SCMOD_CTRL | SCMOD_SHIFT) << 16), SCI_PARAUPEXTEND);
    SciCall_AssignCmdKey(SCK_HOME + (0 << 16), SCI_VCHOMEWRAP);
    SciCall_AssignCmdKey(SCK_END + (0 << 16), SCI_LINEENDWRAP);
    SciCall_AssignCmdKey(SCK_HOME + (SCMOD_SHIFT << 16), SCI_VCHOMEWRAPEXTEND);
    SciCall_AssignCmdKey(SCK_END + (SCMOD_SHIFT << 16), SCI_LINEENDWRAPEXTEND);

    // set indicator styles (foreground and alpha maybe overridden by style settings)
    SciCall_IndicSetStyle(INDIC_NP3_MATCH_BRACE, INDIC_FULLBOX);
    SciCall_IndicSetFore(INDIC_NP3_MATCH_BRACE, RGB(0x00, 0xFF, 0x00));
    SciCall_IndicSetAlpha(INDIC_NP3_MATCH_BRACE, 120);
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_MATCH_BRACE, 120);

    SciCall_IndicSetStyle(INDIC_NP3_BAD_BRACE, INDIC_FULLBOX);
    SciCall_IndicSetFore(INDIC_NP3_BAD_BRACE, RGB(0xFF, 0x00, 0x00));
    SciCall_IndicSetAlpha(INDIC_NP3_BAD_BRACE, 120);
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_BAD_BRACE, 120);

    if (!Settings2.UseOldStyleBraceMatching) {
        SciCall_BraceHighLightIndicator(true, INDIC_NP3_MATCH_BRACE);
        SciCall_BraceBadLightIndicator(true, INDIC_NP3_BAD_BRACE);
    }

    SciCall_IndicSetStyle(INDIC_NP3_MARK_OCCURANCE, INDIC_ROUNDBOX);
    SciCall_IndicSetFore(INDIC_NP3_MARK_OCCURANCE, RGB(0x00, 0x00, 0xFF));
    SciCall_IndicSetAlpha(INDIC_NP3_MARK_OCCURANCE, 10);
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_MARK_OCCURANCE, 10);

    SciCall_IndicSetStyle(INDIC_NP3_HYPERLINK, INDIC_TEXTFORE);
    SciCall_IndicSetFore(INDIC_NP3_HYPERLINK, RGB(0x00, 0x00, 0xA0));
    SciCall_IndicSetStyle(INDIC_NP3_HYPERLINK_U, INDIC_COMPOSITIONTHIN);
    SciCall_IndicSetFore(INDIC_NP3_HYPERLINK_U, RGB(0x00, 0x00, 0xA0));

    SciCall_IndicSetHoverStyle(INDIC_NP3_HYPERLINK, INDIC_TEXTFORE);
    SciCall_IndicSetHoverFore(INDIC_NP3_HYPERLINK, RGB(0x00, 0x00, 0xFF));
    SciCall_IndicSetHoverStyle(INDIC_NP3_HYPERLINK_U, INDIC_COMPOSITIONTHICK);
    SciCall_IndicSetHoverFore(INDIC_NP3_HYPERLINK_U, RGB(0x00, 0x00, 0xFF));

    SciCall_IndicSetStyle(INDIC_NP3_COLOR_DEF, INDIC_COMPOSITIONTHIN /*INDIC_HIDDEN*/); // MARKER only
    SciCall_IndicSetUnder(INDIC_NP3_COLOR_DEF, true);
    SciCall_IndicSetAlpha(INDIC_NP3_COLOR_DEF, SC_ALPHA_TRANSPARENT); // reset on hover
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_COLOR_DEF, SC_ALPHA_OPAQUE);
    SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF, INDIC_HIDDEN);         // initially hidden, INDIC_FULLBOX on hover
    SciCall_IndicSetHoverFore(INDIC_NP3_COLOR_DEF, RGB(0x00, 0x00, 0x00)); // recalc on hover

    SciCall_IndicSetStyle(INDIC_NP3_COLOR_DEF_T, INDIC_HIDDEN); // invisible
    SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF_T, INDIC_HIDDEN); // initially hidden, INDIC_TEXTFORE on hover
    SciCall_IndicSetHoverFore(INDIC_NP3_COLOR_DEF_T, RGB(0x00, 0x00, 0x00));

    SciCall_IndicSetStyle(INDIC_NP3_UNICODE_POINT, INDIC_COMPOSITIONTHIN /*INDIC_HIDDEN*/);
    //SciCall_IndicSetUnder(INDIC_NP3_UNICODE_POINT, false);
    SciCall_IndicSetAlpha(INDIC_NP3_UNICODE_POINT, SC_ALPHA_TRANSPARENT);
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_UNICODE_POINT, SC_ALPHA_OPAQUE);
    SciCall_IndicSetHoverStyle(INDIC_NP3_UNICODE_POINT, INDIC_ROUNDBOX);
    //SciCall_IndicSetHoverFore(INDIC_NP3_UNICODE_POINT, RGB(0xE0, 0xE0, 0xE0);

    SciCall_IndicSetStyle(INDIC_NP3_MULTI_EDIT, INDIC_ROUNDBOX);
    SciCall_IndicSetFore(INDIC_NP3_MULTI_EDIT, RGB(0xFF, 0xA5, 0x00));
    SciCall_IndicSetAlpha(INDIC_NP3_MULTI_EDIT, 60);
    SciCall_IndicSetOutlineAlpha(INDIC_NP3_MULTI_EDIT, 180);

    // No SC_AUTOMATICFOLD_CLICK, performed by
    SciCall_SetAutomaticFold(SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CHANGE);

    // Properties
    SciCall_SetCaretSticky(SC_CARETSTICKY_OFF);
    //SciCall_SetCaretSticky(SC_CARETSTICKY_WHITESPACE);

    ResetMouseDWellTime();

    int const iCaretPolicy = CARET_SLOP | CARET_EVEN | CARET_STRICT;
    SciCall_SetXCaretPolicy(iCaretPolicy, Settings2.CurrentLineHorizontalSlop);
    s_iCaretPolicyV = (Settings2.CurrentLineVerticalSlop > 0) ? iCaretPolicy : CARET_EVEN;
    SciCall_SetXCaretPolicy(iCaretPolicy, Settings2.CurrentLineHorizontalSlop);
    SciCall_SetYCaretPolicy(s_iCaretPolicyV, Settings2.CurrentLineVerticalSlop);
    SciCall_SetVisiblePolicy(s_iCaretPolicyV, Settings2.CurrentLineVerticalSlop);
    SciCall_SetEndAtLastLine(!Settings.ScrollPastEOF);

    // Tabs
    SciCall_SetUseTabs(!Globals.fvCurFile.bTabsAsSpaces);
    SciCall_SetTabIndents(Globals.fvCurFile.bTabIndents);
    SciCall_SetBackSpaceUnIndents(Settings.BackspaceUnindents);
    SciCall_SetTabWidth(Globals.fvCurFile.iTabWidth);
    SciCall_SetIndent(Globals.fvCurFile.iIndentWidth);

    // Indent Guides
    Style_SetIndentGuides(hwndEditCtrl, Settings.ShowIndentGuides);

    // Word Wrap
    _SetWrapIndentMode();
    _SetWrapVisualFlags(hwndEditCtrl);

    // Long Lines
    if (Settings.MarkLongLines) {
        SciCall_SetEdgeMode((Settings.LongLineMode == EDGE_BACKGROUND) ? EDGE_BACKGROUND : EDGE_LINE);
    } else {
        SciCall_SetEdgeMode(EDGE_NONE);
    }
    SciCall_SetEdgeColumn(Settings.LongLinesLimit);

    // general margin
    SciCall_SetMarginOptions(Settings2.SubWrappedLineSelectOnMarginClick ? SC_MARGINOPTION_SUBLINESELECT : SC_MARGINOPTION_NONE);

    // Nonprinting characters
    SciCall_SetViewWS(Settings.ViewWhiteSpace ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
    SciCall_SetViewEOL(Settings.ViewEOLs);

    // IME Interaction
    SciCall_SetIMEInteraction(Settings2.IMEInteraction);

    // word delimiter handling
    EditInitWordDelimiter(hwndEditCtrl);
    EditReducedWordSeparatorSet(hwndEditCtrl, Settings.AccelWordNavigation);

    SciCall_ClearRegisteredImages();
    SciCall_AutoCSetOptions(SC_AUTOCOMPLETE_FIXED_SIZE);
    SciCall_AutoCSetIgnoreCase(true);
    //~SciCall_AutoCSetCaseInsensitiveBehaviour(SC_CASEINSENSITIVEBEHAVIOUR_IGNORECASE);
    SciCall_AutoCSetOrder(SC_ORDER_PERFORMSORT); // Scintilla sorts with the comparison its list search uses

    // Middle-click auto-scroll subclass
    SetWindowSubclass(hwndEditCtrl, _EditSubclassProc, 0, 0);
}


//=============================================================================
//
//  _EvalTinyExpr() - called on '?' or ENTER insert
//
static bool _EvalTinyExpr(bool qmark)
{
    if (!Settings.EvalTinyExprOnSelection) {
        return false;
    }

    DocPos const posSelStart = SciCall_GetSelectionStart();
    DocPos const posBegin = qmark ? SciCall_PositionBefore(posSelStart) : posSelStart;

    DocPos posBefore = SciCall_PositionBefore(posBegin);
    char chBefore = SciCall_GetCharAt(posBefore);

    while (IsBlankCharA(chBefore) && (posBefore > 0)) {
        posBefore = SciCall_PositionBefore(posBefore);
        chBefore = SciCall_GetCharAt(posBefore);
    }
    if (chBefore == '=') { // got "=?" or ENTER : evaluate expression trigger

        auto const lineLen = static_cast<int>(SciCall_LineLength(SciCall_LineFromPosition(posSelStart)));
        std::string line(static_cast<size_t>(lineLen) + 1, '\0');
        std::wstring lineW(static_cast<size_t>(lineLen) + 1, L'\0');
        char * const lineBuf = line.data();

        if (posSelStart < SciCall_GetCurrentPos()) {
            SciCall_SwapMainAnchorCaret();
        }
        DocPos const iLnCaretPos = SciCall_GetCurLine(lineLen, lineBuf);
        lineBuf[iLnCaretPos - (posSelStart - posBefore)] = '\0'; // exclude "=?"

        char const defchar = np3::tinyexpr::invalid_character;
        MultiByteToWideChar(Encoding_SciCP, 0, lineBuf, -1, lineW.data(), (lineLen + 1));
        int const len = WideCharToMultiByte(np3::tinyexpr::codepage, (WC_COMPOSITECHECK | WC_DISCARDNS), lineW.c_str(), -1, lineBuf, (lineLen + 1), &defchar, nullptr);
        if (!len) {
            return false;
        }

        // canonicalize fetched line
        StrDelChrA(lineBuf, chr_currency);
        // a lone '=' ends the previous result of a chain: "1+2=3*2=?" evaluates "3*2"
        const char *p = np3::tinyexpr::chain_segment_start(lineBuf);
        while (IsBlankCharA(*p)) {
            ++p;
        }

        double dExprEval = 0.0;
        std::intptr_t exprErr = 1;
        bool bExprIsLogical = false;
        while (*p && exprErr) {
            auto const result = np3::tinyexpr::evaluate(p);
            dExprEval = result.value;
            exprErr = result.error;
            if (!exprErr) {
                bExprIsLogical = result.logical;
            }
            // proceed to next possible expression
            while (*++p && exprErr && !np3::tinyexpr::is_expression_start(p)) {}
        }

        if (!exprErr) {
            char chExpr[80] = { '\0' };
            TinyExprToStringA(chExpr, COUNTOF(chExpr), dExprEval, bExprIsLogical);
            SciCall_ReplaceSel("");
            SciCall_SetSel(posBegin, posSelStart);
            SciCall_ReplaceSel(chExpr);
            return true;
        }
    }
    return false;
}


//=============================================================================
//
//  _InitEditWndFrame()
//
static void _InitEditWndFrame()
{
    s_cxEditFrame = 0;
    s_cyEditFrame = 0;

    s_bIsAppThemed = IsAppThemed();

    InitWindowCommon(s_hwndEditFrame, true);

    if (s_bIsAppThemed) {

        SetWindowLongPtr(Globals.hwndEdit, GWL_EXSTYLE, GetWindowLongPtr(Globals.hwndEdit, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
        SetWindowPos(Globals.hwndEdit, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);

    } else {

        SetWindowLongPtr(Globals.hwndEdit, GWL_EXSTYLE, WS_EX_CLIENTEDGE | GetWindowLongPtr(Globals.hwndEdit, GWL_EXSTYLE));
        SetWindowPos(Globals.hwndEdit, nullptr, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
        ShowWindow(Globals.hwndEdit, SW_HIDE);
    }
}


static void _SetEnumWindowsItems(HWND hwnd)
{
    SetDlgItemText(hwnd, IDC_FILENAME, Paths.CurrentFile.c_str());
    SetDlgItemInt(hwnd, IDC_REUSELOCK, static_cast<UINT>(GetTicks_ms()), false);
}


//=============================================================================
//
//  MsgCreate() - Handles WM_CREATE
//
//
LRESULT MsgCreate(HWND hwnd, WPARAM wParam,LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);

    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(hwnd, CheckDarkModeEnabled());
        RefreshTitleBarThemeColor(hwnd);
    }

    HINSTANCE const hInstance = (reinterpret_cast<LPCREATESTRUCT>(lParam))->hInstance;

    // Setup edit control
    Globals.hwndEdit = CreateWindowEx(
                           WS_EX_CLIENTEDGE,
                           L"Scintilla",
                           nullptr,
                           (WS_CHILD | WS_CLIPSIBLINGS) & ~WS_VISIBLE,
                           0, 0, 0, 0,
                           hwnd,
                           reinterpret_cast<HMENU>(IDC_EDIT),
                           hInstance,
                           nullptr);

    InitScintillaHandle(Globals.hwndEdit);

    _InitializeSciEditCtrl(Globals.hwndEdit);

    // Create Border Frame
    s_hwndEditFrame = CreateWindowEx(
        WS_EX_CLIENTEDGE,
        WC_LISTVIEW,
        nullptr,
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0, 0, 8, 8,
        hwnd,
        reinterpret_cast<HMENU>(IDC_EDITFRAME),
        hInstance,
        nullptr);

    _InitEditWndFrame();

    // Create Toolbar and Statusbar
    CreateBars(hwnd, hInstance);

    // Window Initialization

    (void)CreateWindowEx(
        0,
        WC_STATIC,
        nullptr,
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0,0,10,10,
        hwnd,
        reinterpret_cast<HMENU>(IDC_FILENAME),
        hInstance,
        nullptr);

    (void)CreateWindowEx(
        0,
        WC_STATIC,
        nullptr,
        WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        10,10,10,10,
        hwnd,
        reinterpret_cast<HMENU>(IDC_REUSELOCK),
        hInstance,
        nullptr);

    _SetEnumWindowsItems(hwnd);

    // Menu
    //~SetMenuDefaultItem(GetSubMenu(GetMenu(hwnd),0),0);

    // Drag & Drop
    DragAcceptFiles(hwnd,TRUE);

    if (Globals.hwndEdit == nullptr || s_hwndEditFrame == nullptr || Globals.hwndStatus == nullptr || Globals.hwndToolbar == nullptr || Globals.hwndRebar == nullptr) {
        return -1LL;
    }

    //~ Style_SetDefaultLexer(Globals.hwndEdit); -- done by WM_THEMECHANGED

    ShowWindow(Globals.hwndEdit, SW_HIDE);

    Encoding_Current(Settings.DefaultEncoding);

    NP3_ApplyZoom(g_IniWinInfo.zoom ? g_IniWinInfo.zoom : NP3_DEFAULT_ZOOM);

    return 0LL;
}


static bool _SetToolbarBitmapPath(std::wstring& target, LPCWSTR path)
{
    std::wstring relative(path);
    if (Path_RelativeToAppText(relative, true, true, true) != ERROR_SUCCESS) {
        DiagLog(L"Toolbar bitmap path preparation failed\n");
        return false;
    }
    target.swap(relative);
    return true;
}

static void _UpdateToolbarBitmapVariant(LPCWSTR directory, LPCWSTR filename, std::wstring& target, LPCWSTR key)
{
    std::wstring candidate(directory);
    Path_AppendText(candidate, filename);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (Path_QueryAttributesPath(candidate.c_str(), &data) != ERROR_SUCCESS) {
        DiagLog(L"Toolbar bitmap attribute query failed\n");
        return;
    }
    if (IsExistingFile(data.dwFileAttributes)) {
        if (_SetToolbarBitmapPath(target, candidate.c_str()) && Globals.bCanSaveIniFile) {
            IniFileSetString(Paths.IniFile.c_str(), L"Toolbar Images", key, target.c_str());
        }
    }
    else {
        target.clear();
        if (Globals.bCanSaveIniFile) {
            IniFileDelete(Paths.IniFile.c_str(), L"Toolbar Images", key, false);
        }
    }
}

//=============================================================================
//
//  SelectExternalToolBar() - Select and Load an external Bitmap as ToolBarImage
//
bool SelectExternalToolBar(HWND hwnd)
{
    WCHAR wchFilter[MIDSZ_BUFFER] = { L'\0' };
    GetLngString(IDS_MUI_FILTER_BITMAP, wchFilter, COUNTOF(wchFilter));
    PrepareFilterStr(wchFilter);

    std::wstring filePath;
    if (!FileOpenDlg(hwnd, filePath, L"", wchFilter, L"bmp",
            FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR |
            FOS_DONTADDTORECENT | FOS_SHAREAWARE | FOS_NODEREFERENCELINKS)) {
        return false;
    }

    if (Path_CanonicalizeText(filePath, Paths.ModuleDirectory.c_str()) != ERROR_SUCCESS) {
        DiagLog(L"Toolbar bitmap path preparation failed\n");
        return false;
    }
    if (!_SetToolbarBitmapPath(g_tchToolbarBitmap, filePath.c_str())) {
        return false;
    }
    if (Globals.bCanSaveIniFile) {
        IniFileSetString(Paths.IniFile.c_str(), L"Toolbar Images", L"BitmapDefault", g_tchToolbarBitmap.c_str());
    }

    // the variants follow the choice for the session, also without a writable INI
    LPCWSTR const name = Path_FindFileNamePath(filePath.c_str());
    std::wstring const baseName(name, Path_FindExtensionPath(filePath.c_str()));
    std::wstring const directory(Path_DirectoryViewText(filePath.c_str()));
    _UpdateToolbarBitmapVariant(directory.c_str(), (baseName + L"Hot.bmp").c_str(), g_tchToolbarBitmapHot, L"BitmapHot");
    _UpdateToolbarBitmapVariant(directory.c_str(), (baseName + L"Disabled.bmp").c_str(), g_tchToolbarBitmapDisabled, L"BitmapDisabled");

    Settings.ToolBarTheme = 2;
    return true;
}


constexpr int NUMTOOLBITMAPS = 31;

//=============================================================================
//
//  _LoadToolbarBitmapFile()
//
static HBITMAP _LoadToolbarBitmapFile(LPCWSTR path)
{
    HBITMAP hbmp = nullptr;

    if (IsExistingFile(Path_GetFileAttributesPath(path))) {

        hbmp = static_cast<HBITMAP>(LoadImage(nullptr, path, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION | LR_LOADFROMFILE));

        bool bDimOK = false;
        int  height = 16;
        if (hbmp) {
            BITMAP bmp = {};
            GetObject(hbmp, sizeof(BITMAP), &bmp);
            height = bmp.bmHeight;
            bDimOK = (bmp.bmWidth >= (height * NUMTOOLBITMAPS));
        }
        if (!bDimOK) {
            InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.NotSuitableToolbarDim, IDS_MUI_ERR_BITMAP, path,
                (height * NUMTOOLBITMAPS), height, NUMTOOLBITMAPS);
        }
    }
    else {
        WCHAR displayName[80];
        Path_GetDisplayNamePath(displayName, 80, path, L"<unknown>", false);
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_LOADFILE, displayName);
    }

    return hbmp;
}

static HBITMAP _LoadConfiguredToolbarBitmap(std::wstring& path, LPCWSTR key, bool checkExists, bool* dirty, bool* preparationFailed)
{
    if (preparationFailed) { *preparationFailed = false; }
    std::wstring file(path);
    if (Path_AbsoluteFromAppText(file, true) != ERROR_SUCCESS) {
        DiagLog(L"Toolbar bitmap path preparation failed\n");
        if (preparationFailed) { *preparationFailed = true; }
        return nullptr;
    }
    // A failed query keeps the setting, which only a missing or unloadable file removes.
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (Path_QueryAttributesPath(file.c_str(), &data) != ERROR_SUCCESS) {
        DiagLog(L"Toolbar bitmap attribute query failed\n");
        if (preparationFailed) { *preparationFailed = true; }
        return nullptr;
    }
    HBITMAP const bitmap = (!checkExists || IsExistingFile(data.dwFileAttributes)) ?
        _LoadToolbarBitmapFile(file.c_str()) : nullptr;
    if (!bitmap) {
        path.clear();
        IniSectionDelete(L"Toolbar Images", key, false);
        *dirty = true;
    }
    return bitmap;
}


//=============================================================================
//
//  _CreateScaledToolbarImageList()
//
static HIMAGELIST _CreateScaledToolbarImageList(HWND hWnd, HBITMAP hBmp)
{
    BITMAP bmp = {};
    GetObject(hBmp, sizeof(BITMAP), &bmp);

    auto const numOfToolBitmaps = static_cast<int>(bmp.bmWidth / bmp.bmHeight);

    int const mod = bmp.bmWidth % numOfToolBitmaps;
    int const cx = (bmp.bmWidth - mod) / numOfToolBitmaps;
    int const cy = bmp.bmHeight;

    HIMAGELIST himl = ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, numOfToolBitmaps, numOfToolBitmaps);
    ImageList_AddMasked(himl, hBmp, CLR_DEFAULT);

    UINT const dpi = Scintilla_GetWindowDPI(hWnd);
    if (!Settings.DpiScaleToolBar || (dpi == USER_DEFAULT_SCREEN_DPI)) {
        return himl; // default DPI, we are done
    }

    // Scale button icons/images
    int const scx = ScaleIntToDPI(hWnd, cx);
    int const scy = ScaleIntToDPI(hWnd, cy);

    HIMAGELIST hsciml = ImageList_Create(scx, scy, ILC_COLOR32 | ILC_MASK | ILC_HIGHQUALITYSCALE, numOfToolBitmaps, numOfToolBitmaps);

    for (int i = 0; i < numOfToolBitmaps; ++i) {
        HICON const hicon = ImageList_GetIcon(himl, i, ILD_TRANSPARENT | ILD_PRESERVEALPHA | ILD_SCALE);
        ImageList_AddIcon(hsciml, hicon);
        DestroyIcon(hicon);
    }

    ImageList_Destroy(himl);

    return hsciml;
}


//==== Toolbar Style ==========================================================
#define NP3_WS_TOOLBAR (WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |                          \
                        TBSTYLE_TOOLTIPS | TBSTYLE_FLAT | TBSTYLE_ALTDRAG | TBSTYLE_LIST | \
                        CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_ADJUSTABLE)

//==== ReBar Style ============================================================
#define NP3_WS_REBAR (WS_CHILD | WS_CLIPCHILDREN | WS_BORDER | RBS_VARHEIGHT | \
                      RBS_BANDBORDERS | CCS_NODIVIDER | CCS_NOPARENTALIGN)

//=============================================================================
//
//  CreateBars() - Create Toolbar and Statusbar
//
//
void CreateBars(HWND hwnd, HINSTANCE hInstance)
{
    DWORD const dwToolbarStyle = NP3_WS_TOOLBAR /*| TBSTYLE_CUSTOMERASE */ | TBSTYLE_TRANSPARENT;
    DWORD const dwToolbarExStyle = TBSTYLE_EX_DOUBLEBUFFER /* | TBSTYLE_EX_HIDECLIPPEDBUTTONS */;

    if (Settings.ToolBarTheme < 0) { // undefined: determine High DPI screen
        UINT const dpi = Scintilla_GetWindowDPI(hwnd);
        Settings.ToolBarTheme = (dpi < LargeIconDPI()) ? 0 : 1;
    }

    if (Globals.hwndToolbar) {
        auto himl = reinterpret_cast<HIMAGELIST>(SendMessage(Globals.hwndToolbar, TB_GETIMAGELIST, 0, 0));
        if (himl) {
            ImageList_Destroy(himl);
        }
        himl = reinterpret_cast<HIMAGELIST>(SendMessage(Globals.hwndToolbar, TB_GETHOTIMAGELIST, 0, 0));
        if (himl) {
            ImageList_Destroy(himl);
        }
        himl = reinterpret_cast<HIMAGELIST>(SendMessage(Globals.hwndToolbar, TB_GETDISABLEDIMAGELIST, 0, 0));
        if (himl) {
            ImageList_Destroy(himl);
        }
        DestroyWindow(Globals.hwndToolbar);
    }

    OpenSettingsFile(__func__);
    bool bDirtyFlag = false;

    //InitToolbarWndClass(hInstance);
    Globals.hwndToolbar = CreateWindowEx(dwToolbarExStyle, TOOLBARCLASSNAME, nullptr, dwToolbarStyle,
                                         0,0,0,0,hwnd,reinterpret_cast<HMENU>(IDC_TOOLBAR),hInstance,nullptr);
    //Globals.hwndToolbar = CreateWindowEx(
    //    dwToolbarExStyle,          // no extended styles
    //    s_ToolbarWndClassName,     // name of status bar class
    //    (PCTSTR)NULL,              // no text when first created
    //    dwToolbarStyle,            // creates a visible child window
    //    0, 0, 0, 0,                // ignores size and position
    //    hwnd,                      // handle to parent window
    //    (HMENU)IDC_TOOLBAR,        // child window identifier
    //    hInstance,                 // handle to application instance
    //    NULL);                     // no window creation data

    InitWindowCommon(Globals.hwndToolbar, true); // (!) themed = true : glow effects

    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(Globals.hwndToolbar, CheckDarkModeEnabled());
    }

    SendMessage(Globals.hwndToolbar,TB_BUTTONSTRUCTSIZE,static_cast<WPARAM>(sizeof(TBBUTTON)),0);

    // -------------------------
    // Add Toolbar Bitmap
    // -------------------------
    HBITMAP hbmp = nullptr;
    HBITMAP hbmpCopy = nullptr;
    int toolbarTheme = Settings.ToolBarTheme;
    bool toolbarPreparationFailed = false;

    if ((toolbarTheme == 2) && !g_tchToolbarBitmap.empty()) {
        hbmp = _LoadConfiguredToolbarBitmap(g_tchToolbarBitmap, L"BitmapDefault", false, &bDirtyFlag, &toolbarPreparationFailed);
    }
    if (!hbmp) {
        toolbarTheme %= 2;
        if (!toolbarPreparationFailed) { Settings.ToolBarTheme = toolbarTheme; }
        LPCWSTR toolBarIntRes = (toolbarTheme == 0) ? reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTB)) : reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTB2));
        hbmp = static_cast<HBITMAP>(LoadImage(hInstance, toolBarIntRes, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    }

    // use copy for alphablend a disabled Toolbar (if not provided)
    hbmpCopy = static_cast<HBITMAP>(CopyImage(hbmp, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));


    HIMAGELIST himl = _CreateScaledToolbarImageList(hwnd, hbmp);
    DeleteObject(hbmp);
    hbmp = nullptr;

    SendMessage(Globals.hwndToolbar,TB_SETIMAGELIST,0,reinterpret_cast<LPARAM>(himl));


    // --------------------------
    // Add a Hot Toolbar Bitmap
    // --------------------------
    hbmp = nullptr;
    if ((toolbarTheme == 2) && !g_tchToolbarBitmapHot.empty()) {
        hbmp = _LoadConfiguredToolbarBitmap(g_tchToolbarBitmapHot, L"BitmapHot", true, &bDirtyFlag, nullptr);
    }
    if (!hbmp && (toolbarTheme < 2)) {
        LPCWSTR toolBarIntRes = (toolbarTheme == 0) ? reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTBHOT)) : reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTB2HOT));
        hbmp = static_cast<HBITMAP>(LoadImage(hInstance, toolBarIntRes, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    }
    if (hbmp) {
        himl = _CreateScaledToolbarImageList(hwnd, hbmp);
        DeleteObject(hbmp);
        hbmp = nullptr;
        SendMessage(Globals.hwndToolbar, TB_SETHOTIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));
    } else { // clear the old one
        SendMessage(Globals.hwndToolbar, TB_SETHOTIMAGELIST, 0, 0);
    }


    // ------------------------------
    // Add a disabled Toolbar Bitmap
    // ------------------------------
    hbmp = nullptr;
    if ((toolbarTheme == 2) && !g_tchToolbarBitmapDisabled.empty()) {
        hbmp = _LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &bDirtyFlag, nullptr);
    }
    if (!hbmp && (toolbarTheme < 2)) {
        LPCWSTR toolBarIntRes = (toolbarTheme == 0) ? reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTBDIS)) : reinterpret_cast<LPCWSTR>(MAKEINTRESOURCE(IDR_MAINWNDTB2DIS));
        hbmp = static_cast<HBITMAP>(LoadImage(hInstance, toolBarIntRes, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    }
    if (hbmp) {
        himl = _CreateScaledToolbarImageList(hwnd, hbmp);
        DeleteObject(hbmp);
        hbmp = nullptr;
        SendMessage(Globals.hwndToolbar, TB_SETDISABLEDIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));

    } else { // create disabled Toolbar, no external bitmap is supplied

        if ((toolbarTheme == 2) && g_tchToolbarBitmapDisabled.empty()) {
            bool bProcessed = false;
            if (Flags.ToolbarLook == 1) {
                bProcessed = BitmapAlphaBlend(hbmpCopy, GetSysColor(COLOR_3DFACE), 0x60);
            } else if (Flags.ToolbarLook == 2) {
                bProcessed = BitmapGrayScale(hbmpCopy);
            }
            if (bProcessed) {
                himl = _CreateScaledToolbarImageList(hwnd, hbmpCopy);
                SendMessage(Globals.hwndToolbar, TB_SETDISABLEDIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));
            }
        }
    }

    if (hbmpCopy) {
        DeleteObject(hbmpCopy);
        hbmpCopy = nullptr;
    }

    // Load toolbar labels
    WCHAR tchIndex[16] = { L'\0' };
    WCHAR tchDesc[80] = { L'\0' };
    for (auto& tbb : s_tbbMainWnd) {

        if (tbb.fsStyle == BTNS_SEP) {
            continue;
        }

        StringCchPrintf(tchIndex, COUNTOF(tchIndex), L"%02i", tbb.iBitmap + 1);

        if (IniSectionGetString(L"Toolbar Labels", tchIndex, L"", tchDesc, COUNTOF(tchDesc)) > 0) {
            tbb.iString = SendMessage(Globals.hwndToolbar, TB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tchDesc));
            tbb.fsStyle |= BTNS_AUTOSIZE | BTNS_SHOWTEXT;
        } else {
            GetLngString(tbb.idCommand, tchDesc, COUNTOF(tchDesc));
            tbb.iString = SendMessage(Globals.hwndToolbar, TB_ADDSTRING, 0, reinterpret_cast<LPARAM>(tchDesc)); // tooltip
            tbb.fsStyle &= ~(BTNS_AUTOSIZE | BTNS_SHOWTEXT);
        }
    }

    //~SendMessage(Globals.hwndToolbar, TB_SETMAXTEXTROWS, 0, 0);
    auto const tbxstyle = static_cast<DWORD>(SendMessage(Globals.hwndToolbar, TB_GETEXTENDEDSTYLE, 0, 0));
    SendMessage(Globals.hwndToolbar,TB_SETEXTENDEDSTYLE,0,(tbxstyle | (TBSTYLE_EX_MIXEDBUTTONS | TBSTYLE_EX_DOUBLEBUFFER)));

    SendMessage(Globals.hwndToolbar, TB_ADDBUTTONS, COUNTOF(s_tbbMainWnd), reinterpret_cast<LPARAM>(s_tbbMainWnd));

    if (Toolbar_SetButtons(Globals.hwndToolbar, IDT_FILE_NEW, Settings.ToolbarButtons, s_tbbMainWnd, COUNTOF(s_tbbMainWnd)) == 0) {
        SendMessage(Globals.hwndToolbar, TB_ADDBUTTONS, COUNTOF(s_tbbMainWnd), reinterpret_cast<LPARAM>(s_tbbMainWnd));
    }

    CloseSettingsFile(__func__, bDirtyFlag);

    // ------------------------------
    // Create ReBar and add Toolbar
    // ------------------------------
    if (Globals.hwndRebar) {
        DestroyWindow(Globals.hwndRebar);
    }
    Globals.hwndRebar = CreateWindowEx(WS_EX_TOOLWINDOW, REBARCLASSNAME, nullptr, NP3_WS_REBAR,
                                       0,0,0,0,hwnd,reinterpret_cast<HMENU>(IDC_REBAR),hInstance,nullptr);

    // Theme = false (!) ~ you cannot change a toolbar's color when a visual style is active
    InitWindowCommon(Globals.hwndRebar, !IsDarkModeSupported());

    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(Globals.hwndRebar, CheckDarkModeEnabled());
    }

    REBARINFO rbi = { sizeof(REBARINFO) };
    //rbi.fMask  = 0;
    rbi.himl   = nullptr;
    SendMessage(Globals.hwndRebar, RB_SETBARINFO, 0, reinterpret_cast<LPARAM>(&rbi));

    RECT rc = { 0, 0, 0, 0 };
    SendMessage(Globals.hwndToolbar, TB_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&rc));
    //SendMessage(Globals.hwndToolbar,TB_SETINDENT,2,0);

    REBARBANDINFO rbBand = { sizeof(REBARBANDINFO) };
    rbBand.fMask = RBBIM_COLORS /*| RBBIM_TEXT | RBBIM_BACKGROUND */ |
                   RBBIM_STYLE | RBBIM_CHILD | RBBIM_CHILDSIZE /*| RBBIM_SIZE*/;
    //rbBand.fStyle  = /*RBBS_CHILDEDGE |*//* RBBS_BREAK |*/ RBBS_FIXEDSIZE /*| RBBS_GRIPPERALWAYS*/;
    rbBand.fStyle = s_bIsAppThemed ? (RBBS_FIXEDSIZE | RBBS_CHILDEDGE) : RBBS_FIXEDSIZE;
    rbBand.hbmBack = nullptr;
    WCHAR toolbarText[] = L"Toolbar";
    rbBand.lpText  = toolbarText;
    rbBand.clrFore = GetModeTextColor(UseDarkMode());
    rbBand.clrBack = GetModeBkColor(UseDarkMode());
    rbBand.hwndChild  = Globals.hwndToolbar;
    rbBand.cxMinChild = (rc.right - rc.left) * COUNTOF(s_tbbMainWnd);
    rbBand.cyMinChild = (rc.bottom - rc.top) + (2 * rc.top);
    rbBand.cx         = 0;
    SendMessage(Globals.hwndRebar, RB_INSERTBAND, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&rbBand));

    SetWindowPos(Globals.hwndRebar, nullptr, 0, 0, 0, 0, SWP_NOZORDER);
    GetWindowRect(Globals.hwndRebar, &rc);
    s_cyReBar = (rc.bottom - rc.top);
    s_cyReBarFrame = s_bIsAppThemed ? 0 : 2;  // (!) frame color is same as INITIAL title-bar ???

    ShowWindow(Globals.hwndRebar, Settings.ShowToolbar ? SW_SHOWDEFAULT : SW_HIDE);

    // -------------------
    // Create Statusbar
    // -------------------
    DWORD const dwStatusbarStyle = SBT_NOBORDERS | SBT_OWNERDRAW | WS_CHILD | WS_CLIPSIBLINGS;

    if (Globals.hwndStatus) {
        DestroyWindow(Globals.hwndStatus);
    }

    //~Globals.hwndStatus = CreateStatusWindow(dwStatusbarStyle, NULL, hwnd, IDC_STATUSBAR);
    Globals.hwndStatus = CreateWindowEx(
#if defined(_M_ARM64)
        0,                    // parent already has WS_EX_COMPOSITED on ARM64; avoid nested compositor stage
#else
        WS_EX_COMPOSITED,     // => double-buffering avoids flickering
#endif
        STATUSCLASSNAME,      // name of status bar class
        nullptr,         // no text when first created
        dwStatusbarStyle,     // creates a visible child window
        0, 0, 0, 0,           // ignores size and position
        hwnd,                 // handle to parent window
        reinterpret_cast<HMENU>(IDC_STATUSBAR), // child window identifier
        hInstance,            // handle to application instance
        nullptr);                // no window creation data

    InitWindowCommon(Globals.hwndStatus, true); // (!) themed = true : resize grip

    // no simple status bar, to allow owner draw for dark mode
    if (SendMessage(Globals.hwndStatus, SB_ISSIMPLE, 0, 0)) {
        SendMessage(Globals.hwndStatus, SB_SIMPLE, FALSE, 0);
    }

    if (IsDarkModeSupported()) {
        AllowDarkModeForWindowEx(Globals.hwndStatus, CheckDarkModeEnabled());
    }
    //~HDC const hdc = GetDC(Globals.hwndStatus);
    //~SetBkColor(hdc, GetModeBtnfaceColor(UseDarkMode()));
    //~SetTextColor(hdc, GetModeTextColor(UseDarkMode()));
    //~ReleaseDC(Globals.hwndStatus, hdc);

    ShowWindow(Globals.hwndStatus, Settings.ShowStatusbar ? SW_SHOWDEFAULT : SW_HIDE);
}


//=============================================================================
//
//  MsgEndSession() - Handle WM_ENDSESSION,WM_DESTROY
//
LRESULT MsgEndSession(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);

    if ((WM_ENDSESSION == umsg) && !wParam) {
        return FALSE; // the session end was canceled: the editor keeps running
    }

    static bool bShutdownOK = false;

    if (!bShutdownOK) {

        // Terminate file watching
        InstallFileWatching(false);

        RestorePrevScreenPos(hwnd);

        // Terminate AutoSave
        AutoSaveStop();

        DragAcceptFiles(hwnd, FALSE);

        // Terminate clipboard watching
        if (s_flagPasteBoard) {
            PasteBoard_Stop(hwnd);
        }

        // close Find/Replace and CustomizeSchemes
        CloseNonModalDialogs();

        // call SaveAllSettings() when Globals.hwndToolbar is still valid
        SaveAutomaticSettings();
        StopIniAccess();
        CloseIniFileSaveMutex();

        // Remove tray icon in any case
        ShowNotifyIcon(hwnd, false);

        //if (IS_VALID_HANDLE(s_hEvent)) {
        //    CloseHandle(s_hEvent);
        //}

        bShutdownOK = true;
    }

    assert(!IsIniFileCached());

    if (WM_DESTROY == umsg) {
        ClearWindowAppUserModelID(hwnd); // window properties must be removed before the window is closed
        if (IS_VALID_HANDLE(s_hEventAppIsClosing)) {
            CloseHandle(s_hEventAppIsClosing);
        }
        PostQuitMessage(0);
    }

    return FALSE;
}


//=============================================================================
//
// MsgDPIChanged() - Handle WM_DPICHANGED
//
LRESULT MsgDPIChanged(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UINT const dpi = LOWORD(wParam);
    DbgLog(L"MsgDPIChanged() -> %u\n", dpi);

    const RECT* const rc = reinterpret_cast<RECT*>(lParam);

    DocPos const pos = SciCall_GetCurrentPos();

    UpdateWindowLayoutForDPI(hwnd, rc, dpi);

    SendMessage(Globals.hwndEdit, WM_DPICHANGED, wParam, lParam);

    MsgThemeChanged(hwnd, wParam, lParam);

    Sci_GotoPosChooseCaret(pos);

    return TRUE;
}


//=============================================================================
//
//  MsgThemeChanged() - Handle WM_THEMECHANGED
//
LRESULT MsgThemeChanged(HWND hwnd, WPARAM wParam,LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    UNREFERENCED_PARAMETER(wParam);

    AllowDarkModeForWindowEx(hwnd, UseDarkMode());

    if (Globals.hwndMain) {

        // suppress intermediate redraws during heavy theme update to prevent flickering
        SendMessage(hwnd, WM_SETREDRAW, FALSE, 0);

        RefreshTitleBarThemeColor(hwnd);

        // reinitialize edit frame
        _InitEditWndFrame();

        // recreate toolbar and statusbar
        CreateBars(hwnd, Globals.hInstance);

        Style_ResetCurrentLexer(Globals.hwndEdit);

        Sci_RedrawScrollbars();

        SetMenu(hwnd, (Settings.ShowMenubar ? Globals.hMainMenu : nullptr));
        DrawMenuBar(hwnd);

        if (FocusedView.HideNonMatchedLines) {
            EditToggleView(Globals.hwndEdit);
        }

        MarkAllOccurrences(_MQ_FAST, false);

        SciCall_StartStyling(0);
        Sci_ColouriseAll();

        EditUpdateVisibleIndicators();

        UpdateUI(hwnd);

        // re-enable drawing and force a single
        SendMessage(hwnd, WM_SETREDRAW, TRUE, 0);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    UpdateWindowEx(hwnd);

    return FALSE;
}


//=============================================================================
//
//  MsgSize() - Handles WM_SIZE
//
//
LRESULT MsgSize(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);
    //switch (wParam) {
    //case SIZE_MINIMIZED:
    //    return FALSE;
    //case SIZE_MAXIMIZED:
    //case SIZE_RESTORED:
    //    break;
    //default:
    //    break;
    //}

    int const x = 0;
    int y = 0;
    int const cx = GET_X_LPARAM(lParam);
    int cy = GET_Y_LPARAM(lParam);

    if (Settings.ShowToolbar) {
        //~SendMessage(Globals.hwndToolbar,WM_SIZE,0,0);
        //~RECT rc;
        //~GetWindowRect(Globals.hwndToolbar,&rc);
        //~y = (rc.bottom - rc.top);
        //~cy -= (rc.bottom - rc.top);

        //~SendMessage(Globals.hwndToolbar,TB_GETITEMRECT,0,(LPARAM)&rc);

        SetWindowPos(Globals.hwndRebar, nullptr, 0, 0, LOWORD(lParam), s_cyReBar, SWP_NOZORDER);

        // the ReBar automatically sets the correct height
        // calling SetWindowPos() with the height of one toolbar button
        // causes the control not to temporarily use the whole client area
        // and prevents flickering

        //GetWindowRect(Globals.hwndRebar,&rc);
        y = s_cyReBar + s_cyReBarFrame;    // define
        cy -= s_cyReBar + s_cyReBarFrame;  // border
    }

    if (Settings.ShowStatusbar) {
        SendMessage(Globals.hwndStatus,WM_SIZE,0,0);
        RECT rc;
        GetWindowRect(Globals.hwndStatus, &rc);
        cy -= (rc.bottom - rc.top);
    }


    HDWP const hdwp = BeginDeferWindowPos(2);

    DeferWindowPos(hdwp,s_hwndEditFrame,nullptr,x,y,cx,cy, SWP_NOZORDER | SWP_NOACTIVATE);

    DeferWindowPos(hdwp, g_hwndEditWindow, s_hwndEditFrame,
                   x+s_cxEditFrame,y+s_cyEditFrame, cx-2*s_cxEditFrame,cy-2*s_cyEditFrame,
                   SWP_NOZORDER | SWP_NOACTIVATE);

    EndDeferWindowPos(hdwp);

    s_WinCurrentWidth = cx;

    UpdateToolbar_Now(hwnd);
    UpdateMargins(true);
    //~UpdateUI(); //~ recursion
    
    return FALSE;
}


//=============================================================================
//
//  MsgDrawItem() - Handles WM_DRAWITEM  (needs SBT_OWNERDRAW)
//
//  https://docs.microsoft.com/en-us/windows/win32/controls/status-bars#owner-drawn-status-bars
//
LRESULT MsgDrawItem(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hwnd);

    if (LOWORD(wParam) == IDC_STATUSBAR) { // Statusbar SB_SETTEXT caused parent's WM_DRAWITEM message
        const auto* const pDIS = reinterpret_cast<const DRAWITEMSTRUCT* const>(lParam);

        auto const partId = static_cast<int>(pDIS->itemID);
        if (partId == -1) {
            return FALSE;
        }

        HDC const hdc = pDIS->hDC;
        RECT const rc = pDIS->rcItem;

        //UINT const ctlId = pDIS->CtlID; // child window identifier
        //~int const stateId = (int)pDIS->itemState ~ don't use

        //~PAINTSTRUCT ps;
        //~BeginPaint(hWndItem, &ps); ~ not needed on WM_DRAWITEM

        //~SetModeBkColor(hdc, UseDarkMode());
        SetModeBtnFaceColor(hdc, UseDarkMode());
        SetModeTextColor(hdc, UseDarkMode());

        if (UseDarkMode()) {
            // overpaint part frames
            HWND const hWndItem = pDIS->hwndItem;
            int const bdh = Scintilla_GetSystemMetricsForDpi(SM_CYFRAME, Scintilla_GetWindowDPI(hWndItem));
            HDC const hdcFrm = GetWindowDC(hWndItem);
            RECT rcf = rc;
            for (int i = 1; i < bdh; ++i) {
                FrameRect(hdcFrm, &rcf, Globals.hbrDarkModeBtnFcBrush);
                rcf.left -= 1;
                rcf.top -= 1;
                rcf.bottom += 1;
                rcf.right += 1;
            }
            FrameRect(hdcFrm, &rcf, GetSysColorBrush(COLOR_3DDKSHADOW));
            ReleaseDC(hWndItem, hdcFrm);
        }

        auto const text = reinterpret_cast<LPCWSTR>(pDIS->itemData);
        ExtTextOut(hdc, rc.left + 1, rc.top + 1, ETO_OPAQUE | ETO_NUMERICSLOCAL, &rc, text, static_cast<int>(wcslen(text)), nullptr);

        //~EndPaint(hWndItem, &ps);
        return TRUE;
    }
    return FALSE;
}


//=============================================================================
//
//  Drag-and-drop temp-file snapshots
//
//  Sources like 7-Zip release (and delete) their temp files as soon as the
//  drag completes. If we delay (modal save prompt, ShellExecuteEx hand-off
//  to a new instance), the source is gone before we read it. The helpers
//  below copy ephemeral drops into <%TEMP%>\Notepad3\drops\ synchronously
//  inside MsgDropFiles so consumers find a stable on-disk copy. Older
//  snapshots are pruned on each drop (>1 h) and at startup (>24 h).
//
#define DROP_SNAPSHOT_SUBDIR L"Notepad3\\drops"

static bool _GetDropSnapshotDir(std::wstring& directory)
{
    WCHAR wchTemp[MAX_PATH_EXPLICIT] = { L'\0' };
    DWORD const len = GetTempPathW(COUNTOF(wchTemp), wchTemp);
    if ((len == 0) || (len >= COUNTOF(wchTemp))) {
        if (len >= COUNTOF(wchTemp)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); }
        else if (!GetLastError()) { SetLastError(ERROR_GEN_FAILURE); }
        return false;
    }
    std::wstring text(wchTemp);
    Path_AppendText(text, DROP_SNAPSHOT_SUBDIR);
    directory.swap(text);
    return true;
}

static bool _PathHasPrefixW(std::wstring_view const p, std::wstring_view pfx)
{
    // Trim a trailing separator on the prefix so the boundary check below is uniform.
    while (!pfx.empty() && ((pfx.back() == L'\\') || (pfx.back() == L'/'))) {
        pfx.remove_suffix(1);
    }
    if (pfx.empty() || (p.size() < pfx.size())) {
        return false;
    }
    if (!StrEqualsOrdinalI(p.substr(0, pfx.size()), pfx)) {
        return false;
    }
    // Require a path boundary right after the prefix to avoid \Temp matching \TempOther.
    if (p.size() == pfx.size()) {
        return true;
    }
    return (p[pfx.size()] == L'\\') || (p[pfx.size()] == L'/');
}

static bool _HasLocalAppDataPrefix(std::wstring_view const path, std::wstring_view const localAppData, LPCWSTR more)
{
    std::wstring candidate(localAppData);
    Path_AppendText(candidate, more);
    return _PathHasPrefixW(path, candidate);
}

static DWORD _IsEphemeralPath(std::wstring_view const path, bool* ephemeral)
{
    *ephemeral = false;
    if (path.empty()) {
        return ERROR_INVALID_PARAMETER;
    }

    WCHAR wchTemp[MAX_PATH_EXPLICIT] = { L'\0' };
    DWORD const length = GetTempPathW(COUNTOF(wchTemp), wchTemp);
    if (!length || length >= COUNTOF(wchTemp)) {
        return length ? ERROR_INSUFFICIENT_BUFFER : (GetLastError() ? GetLastError() : ERROR_GEN_FAILURE);
    }
    if (_PathHasPrefixW(path, std::wstring_view(wchTemp, length))) {
        *ephemeral = true;
        return ERROR_SUCCESS;
    }

    std::wstring localAppData;
    DWORD const error = Path_GetKnownFolderText(FOLDERID_LocalAppData, localAppData);
    if (error != ERROR_SUCCESS) {
        return error == ERROR_OUTOFMEMORY || error == ERROR_INSUFFICIENT_BUFFER ? error : ERROR_SUCCESS;
    }
    *ephemeral = _HasLocalAppDataPrefix(path, localAppData, L"Temp") ||
        _HasLocalAppDataPrefix(path, localAppData, L"Microsoft\\Windows\\INetCache");
    return ERROR_SUCCESS;
}

static bool _BuildSnapshotPath(LPCWSTR orig, UINT idx, std::wstring& snapshot)
{
    std::wstring directory;
    if (!_GetDropSnapshotDir(directory)) {
        return false;
    }
    HRESULT const hr = Path_CreateDirectoryExPath(directory.c_str());
    if (FAILED(hr) && (hr != HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))) {
        SetLastError(HRESULT_CODE(hr));
        return false;
    }

    LPCWSTR const baseName = Path_FindFileNamePath(orig);
    WCHAR wchLeaf[MAX_PATH_EXPLICIT];
    HRESULT const formatted = StringCchPrintfW(wchLeaf, COUNTOF(wchLeaf), L"np3drop-%lu-%llu-%u-%s",
                                               static_cast<unsigned long>(GetCurrentProcessId()),
                                               static_cast<unsigned long long>(GetTickCount64()), idx,
                                               (baseName && *baseName) ? baseName : L"untitled");
    if (FAILED(formatted)) {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return false;
    }
    Path_AppendText(directory, wchLeaf);
    snapshot.swap(directory);
    return true;
}

static bool _IsProcessAlive(DWORD pid)
{
    if (pid == 0) {
        return false;
    }
    HANDLE const h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) {
        return false; // process gone (or denied — treat as gone)
    }
    DWORD exitCode = 0;
    BOOL  const ok = GetExitCodeProcess(h, &exitCode);
    CloseHandle(h);
    return ok && (exitCode == STILL_ACTIVE);
}

void _PruneOldDropSnapshots(DWORD maxAgeSecs)
{
    std::wstring directory;
    std::vector<std::wstring> files;
    if (!_GetDropSnapshotDir(directory) || !IsExistingDirectory(Path_GetFileAttributesPath(directory.c_str()))) {
        return;
    }
    if (Path_ListFilesText(directory.c_str(), files) != ERROR_SUCCESS) {
        DiagLog(L"Drop snapshots: unable to list the snapshot directory\n"); // the files listed before the failure are pruned
    }

    // Filename layout: "np3drop-<pid>-<tick>-<idx>-<basename>".
    // <tick> is GetTickCount64() at creation — survives CopyFileW's mtime
    // preservation. <pid> lets us skip snapshots that another live NP3 owns.
    DWORD     const ourPid   = GetCurrentProcessId();
    ULONGLONG const nowTick  = GetTickCount64();
    ULONGLONG const maxAgeMs = static_cast<ULONGLONG>(maxAgeSecs) * 1000ULL;

    for (const std::wstring& name : files) {
        WCHAR const* p = name.c_str();
        if (wcsncmp(p, L"np3drop-", 8) != 0) {
            continue;
        }
        p += 8;
        WCHAR*    endp = nullptr;
        auto     const filePid = static_cast<DWORD>(wcstoul(p, &endp, 10));
        if (!endp || (endp == p) || (*endp != L'-')) {
            continue; // unexpected layout
        }
        p = endp + 1;
        ULONGLONG const createTick = _wcstoui64(p, &endp, 10);
        if (!endp || (endp == p) || (*endp != L'-')) {
            continue;
        }
        // Skip snapshots owned by another live NP3 instance.
        if ((filePid != ourPid) && _IsProcessAlive(filePid)) {
            continue;
        }
        // A reboot resets GetTickCount64, so any file whose tick is in the
        // future (relative to "now") is from a previous boot — definitely stale.
        bool const stale = (createTick > nowTick) || ((nowTick - createTick) > maxAgeMs);
        if (!stale) {
            continue;
        }
        std::wstring file(directory);
        Path_AppendText(file, name);
        // Never delete our own currently-loaded snapshot.
        if (Path_StrgComparePathText(file.c_str(), Paths.CurrentFile.c_str(), Paths.ModuleDirectory.c_str(), true, Settings.ResolveToUNCPaths) != 0) {
            (void)Path_DeleteFilePath(file.c_str()); // best effort: the next sweep tries again
        }
    }
}


// ----------------------------------------------------------------------------
//  Snapshot registry
//
//  Per-process list of drag-and-drop snapshots that this instance is
//  responsible for cleaning up. The age-based pruner alone is too lazy
//  (snapshots accumulate during long sessions); the registry adds:
//    * sweep after each MsgDropFiles dispatch (drops any registered snapshot
//      that is no longer the current document),
//    * drain at process exit (cleans whatever is left).
//  Snapshots handed off to spawned child instances are NOT registered by the
//  spawner — the child registers its own when it sees a snapshot-dir CLI arg.
//
std::vector<std::wstring> s_dropSnapshots;

static bool _IsDropSnapshotPath(std::wstring_view const path, bool* failed)
{
    if (failed) { *failed = false; }
    if (path.empty()) {
        return false;
    }
    std::wstring directory;
    if (_GetDropSnapshotDir(directory)) {
        return _PathHasPrefixW(path, directory);
    }
    if (failed) { *failed = true; }
    return false;
}

bool _RegisterDropSnapshot(LPCWSTR path)
{
    bool failed = false;
    if (!_IsDropSnapshotPath(path, &failed)) {
        return !failed;
    }
    for (const std::wstring& registered : s_dropSnapshots) {
        if (Path_StrgComparePathText(registered.c_str(), path, Paths.ModuleDirectory.c_str(), true, Settings.ResolveToUNCPaths) == 0) {
            return true;
        }
    }
    s_dropSnapshots.emplace_back(path);
    return true;
}

// Delete registered snapshots and remove their entries.
//   dropAll = false  → keep only the entry that is Paths.CurrentFile (sweep
//                      orphans after each MsgDropFiles dispatch).
//   dropAll = true   → drop everything (called from _CleanUpResources at
//                      process exit).
void _CleanupDropSnapshots(bool dropAll)
{
    size_t i = 0;
    while (i < s_dropSnapshots.size()) {
        LPCWSTR const path = s_dropSnapshots[i].c_str();
        bool const keep = !dropAll &&
                          !Paths.CurrentFile.empty() &&
                          Path_StrgComparePathText(path, Paths.CurrentFile.c_str(), Paths.ModuleDirectory.c_str(), true, Settings.ResolveToUNCPaths) == 0;
        if (keep) {
            ++i;
            continue;
        }
        (void)Path_DeleteFilePath(path); // best effort: the stale-snapshot sweep removes a leftover
        s_dropSnapshots.erase(s_dropSnapshots.begin() + i);
    }
}


//=============================================================================
//
//  _OnDropOneFile()
//
//  Loads a single non-spawning drop into the current window. The Ctrl-and-dirty
//  spawn-to-new-instance routing is handled by MsgDropFiles' dispatcher; this
//  helper only sees in-window loads and directory drops.
//
static LRESULT _OnDropOneFile(HWND hwnd, LPCWSTR filePath, WININFO* wi)
{
    UNREFERENCED_PARAMETER(wi);

    if (IsIconic(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }

    FileLoadFlags fLoadFlags = FLF_None;
    fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
    fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

    DWORD const attributes = Path_GetFileAttributesPath(filePath);
    if (IsExistingDirectory(attributes)) {
        _OpenFileInDirectory(filePath, fLoadFlags);
    }
    else if (IsExistingFile(attributes)) {
        FileLoad(filePath, fLoadFlags, 0, 0);
    } else {
        // Windows Bug: wParam (HDROP) pointer is corrupted if dropped from 32-bit App
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_DROP_NO_FILE);
    }
    return FALSE;
}

DWORD _PrepareDropEntry(HDROP drop, UINT index, DropEntry& entry)
{
    UINT const length = DragQueryFileW(drop, index, nullptr, 0);
    if (!length) { return ERROR_INVALID_DATA; }
    if (length >= PATHLONG_MAX_CCH) { return ERROR_INSUFFICIENT_BUFFER; }
    entry.orig.resize(static_cast<size_t>(length) + 1);
    UINT const copied = DragQueryFileW(drop, index, entry.orig.data(), length + 1);
    if (copied != length || entry.orig[length] != L'\0') { return ERROR_INVALID_DATA; }
    entry.orig.resize(length);

    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(entry.orig.c_str(), &attributes);
    if (queried != ERROR_SUCCESS) { return queried; }
    DWORD const attrs = attributes.dwFileAttributes;
    if (attrs == INVALID_FILE_ATTRIBUTES) { return ERROR_SUCCESS; }
    entry.isDir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!entry.isDir) {
        bool ephemeral = false;
        DWORD const error = _IsEphemeralPath(entry.orig, &ephemeral);
        if (error) { return error; }
        if (ephemeral) {
            if (!_BuildSnapshotPath(entry.orig.c_str(), index, entry.eff)) {
                return GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
            }
            if (!Path_CopyFilePath(entry.orig.c_str(), entry.eff.c_str(), true)) {
                DWORD const copyFailure = GetLastError();
                return copyFailure ? copyFailure : ERROR_GEN_FAILURE;
            }
            entry.snapshot = true;
        }
    }
    if (!entry.snapshot) { entry.eff = entry.orig; }
    entry.isOk = true;
    return ERROR_SUCCESS;
}

static bool _RegisterDropForDispatch(LPCWSTR path, bool created)
{
    if (_RegisterDropSnapshot(path)) { return true; }
    DWORD const error = GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
    if (created) { (void)Path_DeleteFilePath(path); } // best effort, as in _CleanupDropSnapshots()
    InfoBoxLastError(L"Drop snapshot", error);
    return false;
}


//=============================================================================
//
//  MsgDropFiles() - Handles WM_DROPFILES
//
//  Dirty current doc OR Ctrl held -> every file spawns a new NP3 instance
//  (capped by Settings2.MaxFileDropInstances). Clean current doc -> first
//  file loads in this window, remaining spawn. Sources under a Windows temp
//  root are snapshotted synchronously before DragFinish so 7-Zip / Outlook /
//  archiver temp-file deletion can't race the load.
//
LRESULT MsgDropFiles(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);

    auto hDrop = reinterpret_cast<HDROP>(wParam);
    if (!hDrop) {
        return 0;
    }
    if (IsWaitingForFileJob()) {
        DragFinish(hDrop);
        return 0;
    }

    bool const vkCtrlDown = IsKeyDown(VK_CONTROL);
    bool const bDirty     = IsSaveNeeded();
    bool const bForceNew  = vkCtrlDown || bDirty;
    UINT const cnt        = DragQueryFileW(hDrop, UINT_MAX, nullptr, 0);
    if (cnt == 0) {
        DragFinish(hDrop);
        return 0;
    }

    // Phase 0: opportunistic prune of stale snapshots (>1 h, once per drop).
    _PruneOldDropSnapshots(60UL * 60UL);

    // Phase 1: synchronously snapshot ephemeral sources before DragFinish.
    std::vector<DropEntry> entries(cnt);
    for (UINT i = 0; i < cnt; ++i) {
        entries[i].error = _PrepareDropEntry(hDrop, i, entries[i]);
    }

    DragFinish(hDrop);

    // Phase 2: dispatch. Pause the watcher around the dispatch so an external
    // mtime change to Paths.CurrentFile mid-load can't post WM_FILECHANGEDNOTIFY
    // into the queue and stack a modal on top of FileSave's prompt.
    InstallFileWatching(false);

    // Discard a clean, deleted document without rearming its save prompt.
    if (!bDirty && (IsFileChangedFlagSet() || IsFileDeletedFlagSet()) && !Paths.CurrentFile.empty()) {
        // A failed query keeps the document, as if it still existed.
        WIN32_FILE_ATTRIBUTE_DATA attributes;
        if (Path_QueryAttributesPath(Paths.CurrentFile.c_str(), &attributes) == ERROR_SUCCESS &&
            !IsExistingFile(attributes.dwFileAttributes)) {
            SetFileObservationData(true, nullptr);
        }
    }

    int const  offset  = Settings2.LaunchInstanceWndPosOffset;
    bool const fullVis = Settings2.LaunchInstanceFullVisible;
    int const  cap     = Settings2.MaxFileDropInstances;
    int        spawned = 0;
    bool       warned  = false;
    // unusable entries are reported once per drop, after the dispatch: the first one and their count
    UINT       unusable = 0;
    DWORD      firstUnusableError = ERROR_SUCCESS;

    for (UINT i = 0; i < cnt; ++i) {
        DropEntry const& entry = entries[i];
        if (entry.error || !entry.isOk) {
            if (unusable++ == 0) {
                firstUnusableError = entry.error;
            }
            continue;
        }
        LPCWSTR const effective = entry.eff.c_str();
        if (entry.isDir) {
            _OnDropOneFile(hwnd, effective, nullptr);
        } else {
            // Honour SingleFileInstance: if the *original* path is already
            // open in another NP3 window, focus that window instead of spawning.
            HWND hwndSibling = nullptr;
            InstanceLookupResult const lookup = Flags.bSingleFileInstance ?
                FindOtherInstance(&hwndSibling, entry.orig.c_str()) : InstanceLookupResult::NotFound;
            if (lookup == InstanceLookupResult::Failed) {
                _RegisterDropForDispatch(effective, entry.snapshot);
            } else if (lookup == InstanceLookupResult::Found &&
                hwndSibling && (hwndSibling != hwnd)) {
                // Snapshot is unused — register so the sweep at end of dispatch
                // (or the exit drain) cleans it up.
                if (_RegisterDropForDispatch(effective, entry.snapshot)) {
                    SetForegroundWindow(hwndSibling);
                }
            } else {
                bool const sameFile = (Path_StrgComparePathText(effective, Paths.CurrentFile.c_str(),
                                                                 Paths.ModuleDirectory.c_str(), true, Settings.ResolveToUNCPaths) == 0);
                bool const spawnThis = bForceNew || (i > 0);
                if (spawnThis) {
                    if (spawned >= cap) {
                        if (!warned) {
                            InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.InfoDropCap,
                                       IDS_MUI_DROP_CAP_EXCEEDED, cap);
                            warned = true;
                        }
                        // Over cap — snapshot orphan, register for sweep/drain.
                        _RegisterDropForDispatch(effective, entry.snapshot);
                    } else {
                        WININFO wi = GetMyWindowPlacement(hwnd, nullptr,
                                                          offset * (spawned + 1), fullVis);
                        if (DialogNewWindow(hwnd, sameFile, effective, &wi)) {
                            // The child registers its CLI-arg snapshot and owns cleanup.
                            spawned++;
                        } else {
                            _RegisterDropForDispatch(effective, entry.snapshot);
                        }
                    }
                } else {
                    // In-process load — register before _OnDropOneFile so the
                    // sweep below leaves it alone (it becomes Paths.CurrentFile).
                    if (_RegisterDropForDispatch(effective, entry.snapshot)) {
                        _OnDropOneFile(hwnd, effective, nullptr);
                    }
                }
            }
        }
    }
    // Drop any registered snapshot that is no longer the current document,
    // then re-arm the watcher on whatever is current now.
    _CleanupDropSnapshots(false);
    InstallFileWatching(true);
    if (unusable && firstUnusableError) {
        std::wstring context(L"Drop file");
        if (unusable > 1) {
            context += L" (" + std::to_wstring(unusable) + L" of " + std::to_wstring(cnt) + L" not opened)";
        }
        InfoBoxLastError(context.c_str(), firstUnusableError);
    } else if (unusable) {
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_DROP_NO_FILE);
    }

    UpdateToolbar_Now(hwnd);
    return 0;
}

#if 0
//=============================================================================
//
//  DropFilesProc() - Handles DROPFILES
//
//
static DWORD DropFilesProc(CLIPFORMAT cf, HGLOBAL hData, HWND hWnd, DWORD dwKeyState, POINTL pt, void *pUserData)
{
    DWORD dwEffect = DROPEFFECT_NONE;

    //HWND hEditWnd = (HWND)pUserData;
    UNREFERENCED_PARAMETER(pUserData);

    if (cf == CF_HDROP) {
        WCHAR szBuf[MAX_PATH_EXPLICIT + 40];
        HDROP hDrop = static_cast<HDROP>(hData);

        if (IsIconic(hWnd)) {
            ShowWindow(hWnd, SW_RESTORE);
        }

        DragQueryFile(hDrop, 0, szBuf, COUNTOF(szBuf));

        FileLoadFlags fLoadFlags = FLF_None;
        fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
        fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

        if (PathIsDirectory(szBuf)) {
            WCHAR tchFile[MAX_PATH_EXPLICIT] = { L'\0' };
            if (OpenFileDlg(hWnd, tchFile, COUNTOF(tchFile), szBuf)) {
                FileLoad(tchFile, fLoadFlags, 0, 0);
            }
        } else {
            FileLoad(szBuf, fLoadFlags, 0, 0);
        }

        if (DragQueryFile(hDrop, static_cast<UINT>(-1), nullptr, 0) > 1) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_DROP);
        }
        dwEffect = DROPEFFECT_COPY;
    }

    UNREFERENCED_PARAMETER(dwKeyState);
    UNREFERENCED_PARAMETER(pt);

    return dwEffect;
}
#endif


//=============================================================================
//
//  MsgCopyData() - Handles WM_COPYDATA
//
//
// A copy of the sender's block, or nullptr for a block shorter than np3params or of odd size (its last
// byte would pair with the padding); four zero WCHARs past the copy terminate each of the four strings.
LPnp3params _CopyStartupParams(PCOPYDATASTRUCT pcds)
{
    if (!pcds->lpData || (pcds->cbData < sizeof(np3params)) || ((pcds->cbData % sizeof(WCHAR)) != 0)) {
        return nullptr;
    }
    auto const params = static_cast<LPnp3params>(AllocMem(static_cast<size_t>(pcds->cbData) + (4 * sizeof(WCHAR)), HEAP_ZERO_MEMORY));
    if (params) {
        CopyMemory(params, pcds->lpData, pcds->cbData);
    }
    return params;
}

LRESULT MsgCopyData(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);

    auto pcds = reinterpret_cast<PCOPYDATASTRUCT>(lParam);

    // Reset Change Notify
    //bPendingChangeNotify = false;

    SetDlgItemInt(hwnd, IDC_REUSELOCK, static_cast<UINT>(GetTicks_ms()), false);

    if (pcds->dwData == DATA_NOTEPAD3_PARAMS) {
        auto const params = _CopyStartupParams(pcds);
        if (params) {

            LPCWSTR const filePath = &params->wchData;
            LPCWSTR const schemeName = StrEndW(filePath, 0) + 1;
            LPCWSTR const titleExcerpt = StrEndW(schemeName, 0) + 1;
            LPCWSTR const findPattern = StrEndW(titleExcerpt, 0) + 1;

            if (params->flagLexerSpecified) {
                s_flagLexerSpecified = true;
            }
            if (params->flagQuietCreate) {
                s_flagQuietCreate = true;
            }
            if (params->flagFileSpecified) {

                bool bOpened = false;
                Encoding_Forced(params->flagSetEncoding);

                FileLoadFlags fLoadFlags = FLF_None;
                fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
                fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

                if (IsExistingDirectory(Path_GetFileAttributesPath(filePath))) {
                    bOpened = _OpenFileInDirectory(filePath, fLoadFlags);
                } else {
                    bOpened = FileLoad(filePath, fLoadFlags, 0, 0);
                }
                if (bOpened) {
                    if (params->flagChangeNotify == FILE_WATCHING_MODE::FWM_MSGBOX) {
                        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_MSGBOX;
                        InstallFileWatching(true);
                    }
                    else if (params->flagChangeNotify == FILE_WATCHING_MODE::FWM_AUTORELOAD) {
                        if (FileWatching.MonitoringLog) {
                            PostWMCommand(Globals.hwndMain, IDM_VIEW_CHASING_DOCTAIL);
                        }
                        else {
                            FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_AUTORELOAD;
                        }
                        InstallFileWatching(true);
                    }
                    else if (params->flagChangeNotify == FILE_WATCHING_MODE::FWM_INDICATORSILENT) {
                        InstallFileWatching(true);
                    }

                    if (params->flagSetEncoding != CPI_NONE) {
                        s_flagSetEncoding = params->flagSetEncoding;
                        SendMessage(hwnd, WM_COMMAND, MAKELONG(IDM_ENCODING_SELECT, IDM_ENCODING_SELECT + s_flagSetEncoding), 0);
                        s_flagSetEncoding = CPI_NONE;
                    }

                    if (0 != params->flagSetEOLMode) {
                        s_flagSetEOLMode = params->flagSetEOLMode;
                        SendWMCommand(Globals.hwndMain, IDM_LINEENDINGS_CRLF + s_flagSetEOLMode - 1);
                        s_flagSetEOLMode = 0;
                    }

                    if (params->flagLexerSpecified) {
                        if (params->iInitialLexer < 0) {
                            Style_SetLexerFromName(Globals.hwndEdit, filePath, schemeName);
                        } else if (params->iInitialLexer >= 0 && params->iInitialLexer < Style_NumOfLexers()) {
                            Style_SetLexerFromID(Globals.hwndEdit, params->iInitialLexer);
                        }
                    }

                    if (params->flagTitleExcerpt) {
                        StringCchCopy(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), titleExcerpt);
                    }
                }
                // reset
                Encoding_Forced(CPI_NONE);
            }

            if (params->flagJumpTo) {
                s_flagJumpTo = true;
                SciCall_SetYCaretPolicy(s_iCaretPolicyV | CARET_JUMPS, Settings2.CurrentLineVerticalSlop);
                EditJumpTo(params->iInitialLine, params->iInitialColumn);
                SciCall_SetYCaretPolicy(s_iCaretPolicyV, Settings2.CurrentLineVerticalSlop);
            }

            if (params->flagMatchText) {
                g_flagMatchText = params->flagMatchText;

                SetFindPattern(findPattern);
                LPEDITFINDREPLACE const lpefr = FindReplacePrepare();

                if (lpefr && (g_flagMatchText & 2)) {
                    if (!s_flagJumpTo) {
                        Sci_SetCaretScrollDocEnd();
                    }
                    EditFindPrev(Globals.hwndEdit, lpefr, false, false, false);
                } else if (lpefr) {
                    if (!s_flagJumpTo) {
                        SciCall_DocumentStart();
                    }
                    EditFindNext(Globals.hwndEdit, lpefr, false, false, false);
                }
            }

            s_flagLexerSpecified = false;
            s_flagQuietCreate = false;

            FreeMem(params);
        }

        UpdateToolbar_Now(hwnd);
        UpdateMargins(true);
    }

    return FALSE;
}

//=============================================================================
//
//  MsgContextMenu() - Handles WM_CONTEXTMENU and SCN_MARGINRIGHTCLICK
//
static DocPos s_iCtxMenuClickPos = -1;

// Returns true if there is something to act on at this position — either a
// non-empty selection (then pos is ignored), or a non-empty word span at
// pos. Pass pos = -1 to test selection-only.
static bool _HasSelectionOrWordAt(DocPos pos)
{
    if (!SciCall_IsSelectionEmpty()) {
        return true;
    }
    if (pos < 0) {
        return false;
    }
    DocPos const ws = SciCall_WordStartPosition(pos, true);
    DocPos const we = SciCall_WordEndPosition(pos, true);
    return (ws != we);
}

LRESULT MsgContextMenu(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    bool const bMargin  = (SCN_MARGINRIGHTCLICK == umsg);
    bool const bNCArea  = (WM_NCRBUTTONDOWN == umsg);

    int const nID = bMargin ? IDC_MARGIN : (bNCArea ? IDC_NCAREA : GetDlgCtrlID(reinterpret_cast<HWND>(wParam)));

    if ((nID != IDC_MARGIN) && 
        (nID != IDC_EDIT) && 
        (nID != IDC_REBAR) && 
        (nID != IDC_TOOLBAR) && 
        (nID != IDC_STATUSBAR) &&
        (nID != IDC_NCAREA)) {
        return DefWindowProc(hwnd, umsg, wParam, lParam);
    }

    // no context menu after undo/redo history scrolling
    if (s_bUndoRedoScroll) {
        s_bUndoRedoScroll = false;
        return FALSE;
    }

    POINT pt = { -1, -1 };
    pt.x = static_cast<int>(static_cast<short>(LOWORD(bMargin ? wParam : lParam)));
    pt.y = static_cast<int>(static_cast<short>(HIWORD(bMargin ? wParam : lParam)));
    auto const isCtxPtValid = [](POINT const& p) { return (p.x != -1) || (p.y != -1); };

    if (nID == IDC_NCAREA) { // only valid for Menu Bar
        if (!isCtxPtValid(pt)) {
            GetCursorPos(&pt);
        }
        MENUBARINFO mbi = { sizeof(MENUBARINFO) };
        GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi);
        if (pt.y < mbi.rcBar.top || pt.y > mbi.rcBar.bottom) {
            return DefWindowProc(hwnd, umsg, wParam, lParam);
        }
    }

    enum mnu_t { MNU_NONE = -1, MNU_EDIT = 0, MNU_BAR, MNU_MARGIN, MNU_TRAY, MNU_NCAREA };
    mnu_t imenu = MNU_NONE;

    HMENU const hMenuCtx = LoadMenu(Globals.hLngResContainer, MAKEINTRESOURCE(IDR_MUI_POPUPMENU));
    //SetMenuDefaultItem(GetSubMenu(hmenu,1),0,false);

    switch (nID) {
    case IDC_EDIT: {

        if (!isCtxPtValid(pt)) {
            // caused by keyboard near caret pos
            DocPos const iCurrentPos = SciCall_GetCurrentPos();
            pt.x = static_cast<LONG>(SciCall_PointXFromPosition(iCurrentPos));
            pt.y = static_cast<LONG>(SciCall_PointYFromPosition(iCurrentPos));
        }
        else {
            ScreenToClient(Globals.hwndEdit, &pt);
        }
        imenu = bMargin ? MNU_MARGIN : MNU_EDIT;

        if (imenu == MNU_EDIT) {
            HMENU const hStdCtxMenu = GetSubMenu(hMenuCtx, imenu);

            // Enable selection-acting commands based on selection-or-word-at-click-position.
            s_iCtxMenuClickPos = SciCall_CharPositionFromPointClose(pt.x, pt.y);
            bool const ro = SciCall_GetReadOnly();
            bool const bHasTarget = _HasSelectionOrWordAt(s_iCtxMenuClickPos);
            EnableCmd(hStdCtxMenu, CMD_CTX_UPPERCASE, bHasTarget && !ro);
            EnableCmd(hStdCtxMenu, CMD_CTX_LOWERCASE, bHasTarget && !ro);
            EnableCmd(hStdCtxMenu, CMD_CTX_INVERTCASE, bHasTarget && !ro);
            EnableCmd(hStdCtxMenu, CMD_CTX_TITLECASE, bHasTarget && !ro);
            EnableCmd(hStdCtxMenu, CMD_CTX_SENTENCECASE, bHasTarget && !ro);

            EnableCmd(hStdCtxMenu, IDM_EDIT_OPEN_CONTAINING_FOLDER_SEL, bHasTarget);
            EnableCmd(hStdCtxMenu, IDM_EDIT_OPEN_FILE_FROM_SEL, bHasTarget);
        }

        // back to screen coordinates for menu display
        ClientToScreen(Globals.hwndEdit, &pt);

    } break;

    case IDC_TOOLBAR:
    case IDC_STATUSBAR:
    case IDC_REBAR:
    case IDC_NCAREA: {
        if (!isCtxPtValid(pt)) {
            GetCursorPos(&pt);
        }
        imenu = MNU_BAR;
    } break;

    case IDC_MARGIN: {
        if (!isCtxPtValid(pt)) {
            GetCursorPos(&pt);
        }

        DocLn const curLn = Sci_GetCurrentLineNumber();
        int const   bitmask = SciCall_MarkerGet(curLn) & ALL_MARKERS_BITMASK();
        EnableCmd(hMenuCtx, IDM_EDIT_CLEAR_MARKER, bitmask);
        EnableCmd(hMenuCtx, IDM_EDIT_CUT_MARKED, bitmask);
        EnableCmd(hMenuCtx, IDM_EDIT_COPY_MARKED, bitmask);
        EnableCmd(hMenuCtx, IDM_EDIT_DELETE_MARKED, bitmask);

        const SCNotification* const scn = reinterpret_cast<SCNotification*>(lParam);
        switch (scn->margin) {
        case MARGIN_SCI_FOLDING:
        case MARGIN_SCI_CHGHIST:
        case MARGIN_SCI_BOOKMRK:
        case MARGIN_SCI_LINENUM:
            imenu = MNU_MARGIN;
            break;
        default:
            break;
        }
    } break;

    default:
        break;
    }

    if (imenu != MNU_NONE) {
        TrackPopupMenuEx(GetSubMenu(hMenuCtx, imenu), TPM_LEFTBUTTON | TPM_RIGHTBUTTON, pt.x + 1, pt.y + 1, hwnd, nullptr);
    }
    DestroyMenu(hMenuCtx);

    return (imenu != MNU_NONE) ? TRUE : FALSE;
}

//=============================================================================
//
//  MsgTrayMessage() - Handles WM_TRAYMESSAGE
//
//
LRESULT MsgTrayMessage(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);

    switch (lParam) {
    case WM_RBUTTONUP: {
        HMENU hTrayMenu  = LoadMenu(Globals.hLngResContainer, MAKEINTRESOURCE(IDR_MUI_POPUPMENU));
        HMENU hMenuPopup = GetSubMenu(hTrayMenu, GetSubMenuPosByChildCmd(hTrayMenu, IDM_TRAY_RESTORE));

        SetForegroundWindow(hwnd);

        POINT pt = { -1, -1 };
        GetCursorPos(&pt);
        SetMenuDefaultItem(hMenuPopup, IDM_TRAY_RESTORE, false);
        int const iCmd = TrackPopupMenu(hMenuPopup,
                              TPM_NONOTIFY | TPM_RETURNCMD | TPM_LEFTBUTTON | TPM_RIGHTBUTTON,
                              pt.x, pt.y, 0, hwnd, nullptr);

        PostMessage(hwnd, WM_NULL, 0, 0);

        DestroyMenu(hTrayMenu);

        if (iCmd == IDM_TRAY_RESTORE) {
            ShowNotifyIcon(hwnd, false);
            RestoreWndFromTray(hwnd);
            ShowOwnedPopups(hwnd, true);
        } else if (iCmd == IDM_TRAY_EXIT) {
            ShowNotifyIcon(hwnd,false);
            CloseApplication();
        }
    }
    break;

    case WM_LBUTTONUP:
        ShowNotifyIcon(hwnd, false);
        RestoreWndFromTray(hwnd);
        ShowOwnedPopups(hwnd, true);
        break;

    default:
        return TRUE;

    }
    return FALSE;
}


//=============================================================================
//
//  MsgEnterMenuLoop() - Handles WM_ENTERMENULOOP
//
//
LRESULT MsgEnterMenuLoop(HWND hwnd, WPARAM wParam)
{
    if (static_cast<BOOL>(wParam) == FALSE) { // is main menu
        HMENU const hCurMenu = GetMenu(hwnd);
        if (!hCurMenu) {
            SetMenu(hwnd, Globals.hMainMenu);
            DrawMenuBar(hwnd);
        }
    }
    return static_cast<LRESULT>(wParam);
}


//=============================================================================
//
//  MsgExitMenuLoop() - Handles WM_EXITMENULOOP
//
//
LRESULT MsgExitMenuLoop(HWND hwnd, WPARAM wParam)
{
    if (static_cast<BOOL>(wParam) == FALSE) { // is main menu
        HMENU const hCurMenu = GetMenu(hwnd);
        if (hCurMenu && !Settings.ShowMenubar) {
            SetMenu(hwnd, nullptr);
            DrawMenuBar(hwnd);
        }
    }
    return static_cast<LRESULT>(wParam);
}


//=============================================================================
//
//  WebTemplate preparation
//
static bool _IsFileWebTemplate(LPCWSTR webTemplate)
{
    return StrIsNotEmpty(webTemplate) && (wcsstr(webTemplate, L"${FILE_URL}") != nullptr);
}

static bool _CanRunWebTemplate(LPCWSTR webTemplate, bool canUseSelection)
{
    if (!StrIsNotEmpty(webTemplate)) {
        return false;
    }
    return _IsFileWebTemplate(webTemplate)
        ? !Paths.CurrentFile.empty()
        : canUseSelection;
}

static void _UpdateWebTemplateMenu(HMENU hmenu, bool canUseSelection, bool isMultiOrRectangle)
{
    const struct {
        UINT command;
        LPCWSTR name;
        const std::wstring* webTemplate;
    } actions[] = {
        { CMD_WEBACTION1, Settings2.WebTmpl1MenuName, &Settings2.WebTemplate1 },
        { CMD_WEBACTION2, Settings2.WebTmpl2MenuName, &Settings2.WebTemplate2 },
        { CMD_WEBACTION3, Settings2.WebTmpl3MenuName, &Settings2.WebTemplate3 }
    };
    for (auto const& action : actions) {
        WCHAR label[SMALL_BUFFER] = { L'\0' };
        if (!GetMenuStringW(hmenu, action.command, label, COUNTOF(label), MF_BYCOMMAND)) {
            continue;
        }
        WCHAR mainLabel[SMALL_BUFFER] = { L'\0' };
        GetMenuStringW(Globals.hMainMenu, action.command, mainLabel, COUNTOF(mainLabel), MF_BYCOMMAND);
        if (StrIsNotEmpty(action.name)) {
            StringCchCopyW(label, COUNTOF(label), action.name);
        }
        LPWSTR oldShortcut = StrChr(label, L'\t');
        if (oldShortcut) {
            *oldShortcut = L'\0';
        }
        LPCWSTR const shortcut = StrChr(mainLabel, L'\t');
        if (shortcut) {
            StringCchCatW(label, COUNTOF(label), shortcut);
        }
        MENUITEMINFO item = { sizeof(item) };
        item.fMask = MIIM_STRING;
        item.dwTypeData = label;
        SetMenuItemInfoW(hmenu, action.command, FALSE, &item);
        LPCWSTR const webTemplate = action.webTemplate->c_str();
        bool const canUseTemplateSelection = canUseSelection && (!isMultiOrRectangle
            || (StrIsNotEmpty(webTemplate) && wcsstr(webTemplate, L"${SEL}") && !wcsstr(webTemplate, L"%s")));
        EnableCmd(hmenu, action.command, _CanRunWebTemplate(webTemplate, canUseTemplateSelection));
    }
}

static HRESULT _GetDefaultBrowserClass(std::wstring& browserClass)
{
    DWORD length = 0;
    HRESULT hr = AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_PROGID, L"https", nullptr, nullptr, &length);
    if (FAILED(hr)) {
        return hr;
    }
    if (!length) {
        return HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    }
    std::wstring result(length, L'\0');
    hr = AssocQueryStringW(static_cast<ASSOCF>(ASSOCF_IS_PROTOCOL | ASSOCF_NOTRUNCATE), ASSOCSTR_PROGID, L"https", nullptr, result.data(), &length);
    if (FAILED(hr)) {
        return (hr == E_POINTER) ? HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) : hr;
    }
    size_t const end = result.find(L'\0');
    if (end != std::wstring::npos) {
        result.resize(end);
    }
    if (result.empty()) {
        return HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    }
    browserClass.swap(result);
    return S_OK;
}

static DWORD _AppendEncodedWebTemplateSelection(std::wstring& result, std::wstring part, bool replaceBreaks)
{
    DWORD const error = Path_ExpandEnvironment(part);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (replaceBreaks) {
        size_t output = 0;
        for (size_t i = 0; i < part.size(); ++i) {
            if (part[i] == L'\r' || part[i] == L'\n' || part[i] == L'\t') {
                if (part[i] == L'\r' && i + 1 < part.size() && part[i + 1] == L'\n') {
                    ++i;
                }
                part[output++] = L' ';
            } else {
                part[output++] = part[i];
            }
        }
        part.resize(output);
    }
    if (part.empty()) {
        return ERROR_SUCCESS;
    }
    if (part.size() > INT_MAX) {
        return ERROR_INSUFFICIENT_BUFFER;
    }
    auto const length = static_cast<int>(part.size());
    int const utf8Length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, part.data(), length, nullptr, 0, nullptr, nullptr);
    if (!utf8Length) {
        DWORD const utf8Error = GetLastError();
        return utf8Error ? utf8Error : ERROR_NO_UNICODE_TRANSLATION;
    }
    std::string utf8(utf8Length, '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, part.data(), length, utf8.data(), utf8Length, nullptr, nullptr)) {
        DWORD const utf8Error = GetLastError();
        return utf8Error ? utf8Error : ERROR_NO_UNICODE_TRANSLATION;
    }
    WCHAR const hex[] = L"0123456789ABCDEF";
    for (char const byte : utf8) {
        auto const ch = static_cast<unsigned char>(byte);
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')
            || ch == '-' || ch == '.' || ch == '_' || ch == '~') {
            result.push_back(static_cast<WCHAR>(ch));
        } else {
            result.push_back(L'%');
            result.push_back(hex[ch >> 4]);
            result.push_back(hex[ch & 0x0F]);
        }
    }
    return ERROR_SUCCESS;
}

static bool _FormatSelectionWebTemplate(LPCWSTR webTemplate, const std::wstring& selected, std::wstring& target)
{
    std::wstring const format(webTemplate);
    std::wstring result;
    size_t begin = 0;
    for (;;) {
        size_t const token = format.find(L"${SEL}", begin);
        std::wstring part = format.substr(begin, token == std::wstring::npos ? token : token - begin);
        DWORD const error = Path_ExpandEnvironment(part);
        if (error != ERROR_SUCCESS) {
            InfoBoxLastError(webTemplate, error);
            return false;
        }
        result.append(part);
        if (token == std::wstring::npos) {
            break;
        }
        result.append(selected);
        begin = token + COUNTOF(L"${SEL}") - 1;
    }
    target.swap(result);
    return true;
}

static bool _PrepareSelectionWebTemplate(LPCWSTR webTemplate, std::wstring& target)
{
    if (SciCall_IsSelectionEmpty()) {
        return false;
    }
    DocPosU const count = SciCall_GetSelections();
    bool const multiple = count > 1;
    std::vector<DocPosU> order;
    order.reserve(count);
    for (DocPosU i = 0; i < count; ++i) {
        order.push_back(i);
    }
    if (multiple && SciCall_IsSelectionRectangle()) {
        std::ranges::sort(order, [](DocPosU a, DocPosU b) {
            auto const caretA = std::make_pair(SciCall_GetSelectionNCaret(a), SciCall_GetSelectionNCaretVirtualSpace(a));
            auto const caretB = std::make_pair(SciCall_GetSelectionNCaret(b), SciCall_GetSelectionNCaretVirtualSpace(b));
            if (caretA != caretB) {
                return caretA < caretB;
            }
            return std::make_pair(SciCall_GetSelectionNAnchor(a), SciCall_GetSelectionNAnchorVirtualSpace(a))
                < std::make_pair(SciCall_GetSelectionNAnchor(b), SciCall_GetSelectionNAnchorVirtualSpace(b));
        });
    }
    std::wstring selected;
    for (size_t i = 0; i < order.size(); ++i) {
        if (i) {
            selected.append(L"%20");
        }
        DocPos const start = SciCall_GetSelectionNStart(order[i]);
        DocPos const end = SciCall_GetSelectionNEnd(order[i]);
        if (start < 0 || end < start) {
            InfoBoxLastError(L"WebTemplate", ERROR_INSUFFICIENT_BUFFER);
            return false;
        }
        if (start == end) {
            continue;
        }
        char const* const bytes = SciCall_GetRangePointer(start, end - start);
        if (!bytes) {
            InfoBoxLastError(L"WebTemplate", ERROR_INVALID_DATA);
            return false;
        }
        std::string_view part(bytes, static_cast<size_t>(end - start));
        if (!multiple) {
            if (part.front() == '\0') {
                return false;
            }
            part = part.substr(0, part.find_first_of(std::string_view("\r\n\t\0", 4)));
        }
        if (part.empty()) {
            continue;
        }
        if (part.size() > INT_MAX) {
            InfoBoxLastError(L"WebTemplate", ERROR_INSUFFICIENT_BUFFER);
            return false;
        }
        auto const length = static_cast<int>(part.size());
        int const wideLength = MultiByteToWideChar(Encoding_SciCP, 0, part.data(), length, nullptr, 0);
        if (!wideLength) {
            InfoBoxLastError(L"WebTemplate", GetLastError());
            return false;
        }
        std::wstring text(wideLength, L'\0');
        if (MultiByteToWideChar(Encoding_SciCP, 0, part.data(), length, text.data(), wideLength) != wideLength
            || text.find(L'\0') != std::wstring::npos) {
            InfoBoxLastError(L"WebTemplate", ERROR_INVALID_DATA);
            return false;
        }
        size_t begin = 0;
        while (true) {
            size_t const endPart = text.find_first_of(L"\r\n\t", begin);
            DWORD const error = _AppendEncodedWebTemplateSelection(selected, text.substr(begin, endPart - begin), multiple);
            if (error != ERROR_SUCCESS) {
                InfoBoxLastError(L"WebTemplate", error);
                return false;
            }
            if (endPart == std::wstring::npos) {
                break;
            }
            selected.append(L"%20");
            begin = endPart + 1;
            if (text[endPart] == L'\r' && begin < text.size() && text[begin] == L'\n') {
                ++begin;
            }
        }
    }
    return _FormatSelectionWebTemplate(webTemplate, selected, target);
}

// A %s template is a printf format, which reads %NAME% as a conversion: doubling the percent signs of a defined
// environment variable leaves %NAME% after formatting for the expansion that follows it.
static std::wstring _EscapeWebTemplateEnvironment(LPCWSTR webTemplate)
{
    std::wstring const source(webTemplate);
    std::wstring result;
    size_t i = 0;
    while (i < source.size()) {
        size_t const close = (source[i] == L'%') ? source.find(L'%', i + 1) : std::wstring::npos;
        if (close == i + 1) { // an escaped percent sign
            result.append(L"%%");
            i += 2;
            continue;
        }
        if (close != std::wstring::npos) {
            std::wstring const name = source.substr(i + 1, close - i - 1);
            // The selection placeholder wins over a variable named s.
            if (name != L"s" && GetEnvironmentVariableW(name.c_str(), nullptr, 0) != 0) {
                result.append(L"%%").append(name).append(L"%%");
                i = close + 1;
                continue;
            }
        }
        result.push_back(source[i]);
        ++i;
    }
    return result;
}

static bool _PrepareWebTemplate(LPCWSTR webTemplate, std::wstring& target,
                                const std::wstring& browserApp, const std::wstring& browserArguments)
{
    std::wstring result;
    if (!_IsFileWebTemplate(webTemplate)) {
        bool const selectionToken = wcsstr(webTemplate, L"${SEL}") != nullptr;
        if (selectionToken && wcsstr(webTemplate, L"%s")) {
            InfoBoxLastError(webTemplate, ERROR_INVALID_PARAMETER);
            return false;
        }
        if (selectionToken) {
            return _PrepareSelectionWebTemplate(webTemplate, target);
        }
        WCHAR selectedText[INTERNET_MAX_URL_LENGTH + 1] = { L'\0' };
        if (EditGetSelectedText(selectedText, COUNTOF(selectedText)) <= 1) {
            return false;
        }
        selectedText[wcscspn(selectedText, L"\r\n\t")] = L'\0';
        std::wstring const format = _EscapeWebTemplateEnvironment(webTemplate);
        int const length = _scwprintf(format.c_str(), selectedText);
        if (length < 0) {
            InfoBoxLastError(webTemplate, ERROR_INVALID_PARAMETER);
            return false;
        }
        result.resize(static_cast<size_t>(length) + 1);
        if (FAILED(StringCchPrintfW(result.data(), result.size(), format.c_str(), selectedText))) {
            InfoBoxLastError(webTemplate, ERROR_INVALID_PARAMETER);
            return false;
        }
        result.resize(static_cast<size_t>(length));
        DWORD const error = Path_ExpandEnvironment(result);
        if (error != ERROR_SUCCESS) {
            InfoBoxLastError(webTemplate, error);
            return false;
        }
        target.swap(result);
        return true;
    }

    if (Paths.CurrentFile.empty()) {
        return false;
    }
    result.assign(webTemplate);
    DWORD const expansionError = Path_ExpandEnvironment(result);
    if (expansionError != ERROR_SUCCESS) {
        InfoBoxLastError(webTemplate, expansionError);
        return false;
    }

    if (wcsstr(result.c_str(), L"%s") || wcsstr(result.c_str(), L"${SEL}")) {
        InfoBoxLastError(webTemplate, ERROR_INVALID_PARAMETER);
        return false;
    }
    LPCWSTR const arguments = browserArguments.c_str();
    if (!browserApp.empty() && StrIsNotEmpty(arguments) && !wcsstr(arguments, URLPLACEHLDR)) {
        InfoBoxLastError(arguments, ERROR_INVALID_PARAMETER);
        return false;
    }
    if (Settings.SaveBeforeRunningTools && !FileSave(FSF_Ask)) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = Path_QueryAttributesPath(Paths.CurrentFile.c_str(), &attributes);
    if (queried != ERROR_SUCCESS || !IsExistingFile(attributes.dwFileAttributes)) {
        InfoBoxLastError(Paths.CurrentFile.c_str(), queried != ERROR_SUCCESS ? queried : ERROR_FILE_NOT_FOUND);
        return false;
    }

    size_t const pathLength = Paths.CurrentFile.length();
    if ((pathLength >= INTERNET_MAX_URL_LENGTH) || Paths.CurrentFile.starts_with(L"\\\\?\\")) {
        InfoBoxLastError(Paths.CurrentFile.c_str(), ERROR_INVALID_NAME);
        return false;
    }

    auto urlLength = static_cast<DWORD>(pathLength * 3 + COUNTOF(L"file:///"));
    std::wstring fileUrl(urlLength, L'\0');
    HRESULT const hr = UrlCreateFromPathW(Paths.CurrentFile.c_str(), fileUrl.data(), &urlLength, 0);
    if (SUCCEEDED(hr)) {
        // Keep percent escapes and environment-looking filenames out of format/expansion passes.
        size_t const urlTextLength = wcslen(fileUrl.c_str());
        size_t pos = 0;
        while ((pos = result.find(L"${FILE_URL}", pos)) != std::wstring::npos) {
            result.replace(pos, COUNTOF(L"${FILE_URL}") - 1, fileUrl.c_str());
            pos += urlTextLength;
        }
    }
    if (FAILED(hr)) {
        DWORD const error = (HRESULT_FACILITY(hr) == FACILITY_WIN32) ? HRESULT_CODE(hr) : static_cast<DWORD>(hr);
        InfoBoxLastError(Paths.CurrentFile.c_str(), (hr == E_POINTER) ? ERROR_INSUFFICIENT_BUFFER : error);
        return false;
    }
    target.swap(result);
    return true;
}

static void _PrepareBrowserArguments(LPCWSTR url, const std::wstring& source, std::wstring& arguments)
{
    std::wstring result = source;
    size_t const urlLength = wcslen(url);
    size_t pos = 0;
    while ((pos = result.find(URLPLACEHLDR, pos)) != std::wstring::npos) {
        result.replace(pos, COUNTOF(URLPLACEHLDR) - 1, url);
        pos += urlLength;
    }
    arguments.swap(result);
}

static void _RunWebTemplateAction(int iLoWParam)
{
    std::wstring const webTemplate = (iLoWParam == CMD_WEBACTION1) ? Settings2.WebTemplate1
        : ((iLoWParam == CMD_WEBACTION2) ? Settings2.WebTemplate2 : Settings2.WebTemplate3);
    LPCWSTR const wchWebTemplate = webTemplate.c_str();

    if (!_CanRunWebTemplate(wchWebTemplate, true)) {
        return;
    }
    bool const bFileTemplate = _IsFileWebTemplate(wchWebTemplate);
    std::wstring const browserApp = Settings2.HyperlinkShellExURLWithApp;
    bool const bExplicitBrowser = !browserApp.empty();
    std::wstring const browserArguments = bExplicitBrowser ? Settings2.HyperlinkShellExURLCmdLnArgs : std::wstring{};
    std::wstring browserClass;
    if (bFileTemplate && !bExplicitBrowser) {
        HRESULT const hr = _GetDefaultBrowserClass(browserClass);
        if (FAILED(hr)) {
            DWORD const error = (HRESULT_FACILITY(hr) == FACILITY_WIN32) ? HRESULT_CODE(hr) : static_cast<DWORD>(hr);
            InfoBoxLastError(L"https", error);
            return;
        }
    }
    std::wstring hyperlink;
    if (!_PrepareWebTemplate(wchWebTemplate, hyperlink, browserApp, browserArguments)) {
        return;
    }
    std::wstring arguments;
    if (bExplicitBrowser) {
        _PrepareBrowserArguments(hyperlink.c_str(), browserArguments, arguments);
    }

    bool const hasDirectory = !Paths.CurrentFile.empty();
    std::wstring directory;
    if (hasDirectory) {
        directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
    }

    SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
    sei.fMask = bFileTemplate ? SEE_MASK_FLAG_NO_UI : SEE_MASK_DEFAULT;
    sei.lpFile = hyperlink.c_str();
    sei.lpDirectory = hasDirectory ? directory.c_str() : nullptr;
    sei.nShow = SW_SHOWNORMAL;
    if (bExplicitBrowser) {
        sei.lpFile = browserApp.c_str();
        sei.lpParameters = (bFileTemplate && arguments.empty()) ? hyperlink.c_str() : arguments.c_str();
    } else if (bFileTemplate) {
        // Force the browser, never the document's file-extension association.
        sei.fMask |= SEE_MASK_CLASSNAME;
        sei.lpClass = browserClass.c_str();
    } else {
        sei.fMask = SEE_MASK_NOZONECHECKS;
    }
    if (!ShellExecuteExW(&sei) && bFileTemplate) {
        DWORD const error = GetLastError();
        InfoBoxLastError(sei.lpFile, error);
    }
}


//=============================================================================
//
//  MsgInitMenu() - Handles WM_INITMENU
//
LRESULT MsgInitMenu(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);

    HMENU const hmenu = wParam ? reinterpret_cast<HMENU>(wParam) : GetMenu(hwnd);
    if (!hmenu) {
        return FALSE;
    }

    //bool const dm = UseDarkMode();
    bool const si = Flags.bSingleFileInstance;
    bool const cf = !Paths.CurrentFile.empty();
    bool const ro = SciCall_GetReadOnly();                                 // scintilla mode read-only
    bool const lck = (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK); // file write lock
    bool const fileReadOnly = IsKnownFileReadOnly();                       // file attribute read-only
    bool const pst = SciCall_CanPaste();
    bool const se = SciCall_IsSelectionEmpty();
    bool const ms = Sci_IsMultiSelection();
    bool const mrs = Sci_IsMultiOrRectangleSelection();
    bool const canEditSingleRange = !ro && !mrs;
    bool const canEditSelectedRange = canEditSingleRange && !se;
    bool const te = Sci_IsDocEmpty();
    bool const moe = IsMarkOccurrencesEnabled();
    bool const isn = IsSaveNeeded();

    //bool const lfl = Flags.bHugeFileLoadState;

    //~bool const sav = Globals.bCanSaveIniFile; ~ done by UpdateSaveSettingsCmds()

    DocPos const iCurPos = SciCall_GetCurrentPos();
    DocLn const iCurLine = SciCall_LineFromPosition(iCurPos);
    bool const bPosInSel = Sci_IsPosInSelection(iCurPos);

    // ------------------------------------------------------

    EnableCmd(hmenu, IDM_FILE_REVERT, cf);
    EnableCmd(hmenu, CMD_RELOADASCIIASUTF8, cf);
    EnableCmd(hmenu, CMD_RELOADFORCEDETECTION, cf);
    EnableCmd(hmenu, CMD_RECODEANSI, cf);
    EnableCmd(hmenu, CMD_RECODEOEM, cf);
    EnableCmd(hmenu, CMD_RELOADNOENCODETAGS, cf);
    EnableCmd(hmenu, CMD_RECODEDEFAULT, cf);
    EnableCmd(hmenu, CMD_RECODEGB18030, cf);

    SetGrepWinIcon(hwnd, hmenu, IDM_GREP_WIN_SEARCH);

    EnableCmd(hmenu, IDM_FILE_NEWWINDOW2, !(cf && si) && !isn);

    SetWinIcon(hwnd, hmenu, IDM_FILE_LAUNCH);
    EnableCmd(hmenu, IDM_FILE_LAUNCH, cf);

    SetUACIcon(hwnd, hmenu, IDM_FILE_LAUNCH_ELEVATED);
    CheckCmd(hmenu, IDM_FILE_LAUNCH_ELEVATED, s_bIsProcessElevated);
    EnableCmd(hmenu, IDM_FILE_LAUNCH_ELEVATED, !s_bIsProcessElevated);

    SetWinIcon(hwnd, hmenu, IDM_FILE_RUN);

    CheckCmd(hmenu, CMD_IGNORE_FILE_VARS, Flags.NoFileVariables);

    EnableCmd(hmenu, IDM_FILE_PROPERTIES, cf);
    EnableCmd(hmenu, IDM_FILE_CREATELINK, cf);
    EnableCmd(hmenu, IDM_FILE_ADDTOFAV, cf);

    EnableCmd(hmenu, IDM_FILE_READONLY, cf);
    EnableCmd(hmenu, IDM_EDIT_INSERT_FILENAME, cf);
    EnableCmd(hmenu, IDM_EDIT_INSERT_DIRNAME, cf);
    EnableCmd(hmenu, IDM_EDIT_INSERT_PATHNAME, cf);
    EnableCmd(hmenu, IDM_ENCODING_RECODE, cf);

    CheckCmd(hmenu, IDM_FILE_READONLY, fileReadOnly);
    CheckCmd(hmenu, IDM_FILE_PRESERVE_FILEMODTIME, Flags.bPreserveFileModTime);
    EnableCmd(hmenu, IDM_FILE_LOCK_SHARE_READ, cf);
    CheckCmd(hmenu, IDM_FILE_LOCK_SHARE_READ, lck);

    EnableCmd(hmenu, IDM_ENCODING_UNICODEREV, !ro);
    EnableCmd(hmenu, IDM_ENCODING_UNICODE, !ro);
    EnableCmd(hmenu, IDM_ENCODING_UTF8SIGN, !ro);
    EnableCmd(hmenu, IDM_ENCODING_UTF8, !ro);
    EnableCmd(hmenu, IDM_ENCODING_ANSI, !ro);
    EnableCmd(hmenu, IDM_LINEENDINGS_CRLF, !ro);
    EnableCmd(hmenu, IDM_LINEENDINGS_LF, !ro);
    EnableCmd(hmenu, IDM_LINEENDINGS_CR, !ro);

    int i = 0;

    cpi_enc_t const iCurEnc = Encoding_GetCurrent();
    // test most-specific first: UTF-8 variants also carry NCP_UNICODE, so they
    // must be checked before Encoding_IsUNICODE() to avoid being shadowed.
    if (Encoding_IsUTF8_SIGN(iCurEnc)) {
        i = IDM_ENCODING_UTF8SIGN;
    } else if (Encoding_MaybeUTF8(iCurEnc)) {
        i = IDM_ENCODING_UTF8;
    } else if (Encoding_IsUNICODE_REVERSE(iCurEnc)) {
        i = IDM_ENCODING_UNICODEREV;
    } else if (Encoding_IsUNICODE(iCurEnc)) {
        i = IDM_ENCODING_UNICODE;
    } else if (Encoding_IsSystemANSI_CP(iCurEnc)) {
        i = IDM_ENCODING_ANSI;
    } else {
        i = -1;
    }
    CheckMenuRadioItem(hmenu,IDM_ENCODING_ANSI,IDM_ENCODING_UTF8SIGN,i,MF_BYCOMMAND);

    int const eol_mode = SciCall_GetEOLMode();
    if (eol_mode == SC_EOL_CRLF) {
        i = IDM_LINEENDINGS_CRLF;
    } else if (eol_mode == SC_EOL_CR) {
        i = IDM_LINEENDINGS_CR;
    } else {
        i = IDM_LINEENDINGS_LF;
    }
    CheckMenuRadioItem(hmenu,IDM_LINEENDINGS_CRLF,IDM_LINEENDINGS_LF,i,MF_BYCOMMAND);

    EnableCmd(hmenu, IDM_FILE_RECENT, (MRU_Count(Globals.pFileMRU) > 0));

    EnableCmd(hmenu, IDM_EDIT_UNDO, SciCall_CanUndo() && !ro);
    EnableCmd(hmenu, IDM_EDIT_REDO, SciCall_CanRedo() && !ro);

    EnableCmd(hmenu, IDM_EDIT_CUT, !te && !ro);       // allow Ctrl-X w/o selection
    EnableCmd(hmenu, IDM_EDIT_COPY, !te);             // allow Ctrl-C w/o selection

    EnableCmd(hmenu, IDM_EDIT_COPYALL, !te);
    EnableCmd(hmenu, IDM_EDIT_COPYADD, !te && !mrs);
    EnableCmd(hmenu, IDM_EDIT_COPYRTF, !te);

    EnableCmd(hmenu, IDM_EDIT_PASTE, pst && !ro);
    EnableCmd(hmenu, IDM_EDIT_SWAP, !se && pst && !ro);
    EnableCmd(hmenu, IDM_EDIT_CLEAR, !se && !ro);

    EnableCmd(hmenu, IDM_EDIT_SELECTALL, !te);
    EnableCmd(hmenu, IDM_EDIT_GOTOLINE, !te);

    OpenClipboard(hwnd);
    EnableCmd(hmenu, IDM_EDIT_CLEARCLIPBOARD, CountClipboardFormats());
    CloseClipboard();
    // Clipboard Monitoring is a toggle; grey it out while Tail is active
    // (the two modes are mutually exclusive).
    CheckCmd(hmenu, IDM_EDIT_TOGGLE_PASTEBOARD, s_flagPasteBoard);
    EnableCmd(hmenu, IDM_EDIT_TOGGLE_PASTEBOARD, !FileWatching.MonitoringLog);

    EnableCmd(hmenu, IDM_EDIT_MOVELINEUP, !ro && !ms);
    EnableCmd(hmenu, IDM_EDIT_MOVELINEDOWN, !ro && !ms);
    EnableCmd(hmenu, IDM_EDIT_DUPLINEORSELECTION, !ro);
    EnableCmd(hmenu, IDM_EDIT_LINETRANSPOSE, !ro);
    EnableCmd(hmenu, IDM_EDIT_CUTLINE, !ro);
    EnableCmd(hmenu, IDM_EDIT_COPYLINE, !mrs);
    EnableCmd(hmenu, IDM_EDIT_DELETELINE, !ro);

    EnableCmd(hmenu, IDM_EDIT_UNITEDUPLICATELINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_REMOVEDUPLICATELINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_MERGEBLANKLINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_MERGEEMPTYLINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_REMOVEBLANKLINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_REMOVEEMPTYLINES, canEditSingleRange);

    EnableCmd(hmenu, IDM_EDIT_INDENT, !ro);
    EnableCmd(hmenu, IDM_EDIT_UNINDENT, !ro);

    EnableCmd(hmenu, CMD_JUMP2SELSTART, !se || mrs);
    EnableCmd(hmenu, CMD_JUMP2SELEND, !se || mrs);

    EnableCmd(hmenu, IDM_EDIT_PADWITHSPACES, !ro && !se);
    EnableCmd(hmenu, IDM_EDIT_STRIP1STCHAR, !ro && !se);
    EnableCmd(hmenu, IDM_EDIT_STRIPLASTCHAR, !ro && !se);
    EnableCmd(hmenu, IDM_EDIT_TRIMLINES, !ro);
    // Empty rectangles have no target; an empty stream selection uses the document.
    EnableCmd(hmenu, IDM_EDIT_COMPRESS_BLANKS, !ro && !ms && (!mrs || !se));

    EnableCmd(hmenu, IDM_EDIT_MODIFYLINES, canEditSingleRange);

    DocPos const alignSelEnd = SciCall_GetSelectionEnd();
    DocLn const  alignLineStart =
        SciCall_LineFromPosition(SciCall_GetSelectionStart());
    DocLn const alignEnd = SciCall_LineFromPosition(alignSelEnd);
    // A selection ending at the next line's start does not include that line.
    DocLn const alignLineEnd =
        (alignSelEnd <= SciCall_PositionFromLine(alignEnd)) ? (alignEnd - 1)
                                                            : alignEnd;
    EnableCmd(hmenu, IDM_EDIT_ALIGN,
        !ro && !mrs && (alignLineEnd > alignLineStart));
    EnableCmd(hmenu, IDM_EDIT_SORTLINES, !ro);

    EnableCmd(hmenu, IDM_EDIT_COLUMNWRAP, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_SPLITLINES, canEditSingleRange);
    EnableCmd(hmenu, IDM_EDIT_JOINLINES, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_JOINLN_NOSP, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_JOINLINES_PARA, canEditSelectedRange);

    EnableCmd(hmenu, IDM_EDIT_CONVERTUPPERCASE, !se && !ro);
    EnableCmd(hmenu, IDM_EDIT_CONVERTLOWERCASE, !se && !ro);
    EnableCmd(hmenu, IDM_EDIT_INVERTCASE, !se && !ro /*&& IsWindowsNT()*/);
    EnableCmd(hmenu, IDM_EDIT_TITLECASE, !se && !ro /*&& IsWindowsNT()*/);
    EnableCmd(hmenu, IDM_EDIT_SENTENCECASE, !se && !ro /*&& IsWindowsNT()*/);

    EnableCmd(hmenu, IDM_EDIT_CONVERTTABS, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_CONVERTSPACES, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_CONVERTTABS2, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_CONVERTSPACES2, canEditSelectedRange);

    EnableCmd(hmenu, IDM_EDIT_URLENCODE, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_URLDECODE, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_BASE64ENCODE, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_BASE64DECODE, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_B64DECODESEL, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_PATH2URL, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_URL2PATH, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_INVERTBACKSLASH, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_INVERTSLASH, canEditSelectedRange);

    EnableCmd(hmenu, IDM_EDIT_ESCAPECCHARS, canEditSelectedRange);
    EnableCmd(hmenu, IDM_EDIT_UNESCAPECCHARS, canEditSelectedRange);

    EnableCmd(hmenu, IDM_EDIT_CHAR2HEX, canEditSingleRange);  // Char2Hex allowed for char after current pos
    EnableCmd(hmenu, IDM_EDIT_HEX2CHAR, canEditSelectedRange);

    EnableCmd(hmenu, CMD_INCREASENUM, canEditSelectedRange);
    EnableCmd(hmenu, CMD_DECREASENUM, canEditSelectedRange);

    EnableCmd(hmenu, IDM_EDIT_ENCLOSESELECTION, canEditSingleRange);
    EnableCmd(hmenu, CMD_STRINGIFY, canEditSingleRange);
    EnableCmd(hmenu, CMD_STRINGIFY2, canEditSingleRange);
    EnableCmd(hmenu, CMD_EMBRACE, canEditSingleRange);
    EnableCmd(hmenu, CMD_EMBRACE2, canEditSingleRange);
    EnableCmd(hmenu, CMD_EMBRACE3, canEditSingleRange);
    EnableCmd(hmenu, CMD_EMBRACE4, canEditSingleRange);

    EnableCmd(hmenu, IDM_SET_SHOWEXCERPT, !se);

    WCHAR cmnt[8];
    Lexer_GetLineCommentStrg(cmnt, COUNTOF(cmnt));
    EnableCmd(hmenu, IDM_EDIT_LINECOMMENT, StrIsNotEmpty(cmnt) && !ro);
    EnableCmd(hmenu, IDM_EDIT_LINECOMMENT_ADD, StrIsNotEmpty(cmnt) && !ro);
    EnableCmd(hmenu, IDM_EDIT_LINECOMMENT_REMOVE, StrIsNotEmpty(cmnt) && !ro);
    EnableCmd(hmenu, IDM_EDIT_LINECOMMENT_BLOCKEDIT, StrIsNotEmpty(cmnt) && !ro);

    Lexer_GetStreamCommentStrgs(cmnt, cmnt, COUNTOF(cmnt));
    EnableCmd(hmenu, IDM_EDIT_STREAMCOMMENT, StrIsNotEmpty(cmnt) && canEditSingleRange);

    EnableCmd(hmenu, CMD_INSERTNEWLINE, !ro);
    EnableCmd(hmenu, IDM_EDIT_INSERT_TAG, !ro);
    EnableCmd(hmenu, IDM_EDIT_INSERT_ENCODING, (Encoding_GetParseNames(Encoding_GetCurrent()) != nullptr) && !ro);

    EnableCmd(hmenu, IDM_EDIT_INSERT_SHORTDATE, !ro);
    EnableCmd(hmenu, IDM_EDIT_INSERT_LONGDATE, !ro);

    EnableCmd(hmenu, IDM_EDIT_INSERT_GUID, !ro);

    // The selection-based "Open …" commands need either a non-empty selection
    // or a token at the caret. Read-only is irrelevant — neither modifies.
    {
        bool const bHasTarget = _HasSelectionOrWordAt(SciCall_GetCurrentPos());
        EnableCmd(hmenu, IDM_EDIT_OPEN_CONTAINING_FOLDER_SEL, bHasTarget);
        EnableCmd(hmenu, IDM_EDIT_OPEN_FILE_FROM_SEL, bHasTarget);
    }

    EnableCmd(hmenu, IDM_EDIT_FIND, !te);
    EnableCmd(hmenu, IDM_EDIT_SAVEFIND, !te);
    EnableCmd(hmenu, IDM_EDIT_FINDNEXT, !te);
    EnableCmd(hmenu, IDM_EDIT_FINDPREV, !te);
    EnableCmd(hmenu, IDM_EDIT_REPLACE, !te && !ro);
    EnableCmd(hmenu, IDM_EDIT_REPLACENEXT, !te && !ro);
    EnableCmd(hmenu, IDM_EDIT_SELTONEXT, !te);
    EnableCmd(hmenu, IDM_EDIT_SELTOPREV, !te);
    EnableCmd(hmenu, IDM_EDIT_FINDMATCHINGBRACE, !te);
    EnableCmd(hmenu, IDM_EDIT_SELTOMATCHINGBRACE, !te);

    SetGrepWinIcon(hwnd, hmenu, IDM_GREP_WIN_SEARCH2);

    CheckCmd(hmenu, IDM_VIEW_SPLIT_UNDOTYPSEQ_LNBRK, Settings.SplitUndoTypingSeqOnLnBreak);

    EnableCmd(hmenu, BME_EDIT_BOOKMARKPREV, !te);
    EnableCmd(hmenu, BME_EDIT_BOOKMARKNEXT, !te);
    EnableCmd(hmenu, BME_EDIT_BOOKMARKTOGGLE, !te);
    EnableCmd(hmenu, BME_EDIT_BOOKMARKCLEAR, !te);

    EnableCmd(hmenu, IDM_EDIT_DELETELINELEFT, !te && !ro);
    EnableCmd(hmenu, IDM_EDIT_DELETELINERIGHT, !te && !ro);
    EnableCmd(hmenu, CMD_CTRLBACK, !te && !ro);
    EnableCmd(hmenu, CMD_CTRLDEL, !te && !ro);
    EnableCmd(hmenu, CMD_INSERT_TIMESTAMP, !ro);
    EnableCmd(hmenu, CMD_UPDATE_TIMESTAMPS, !te && !ro);

    EnableCmd(hmenu, IDM_VIEW_FONT, !IsWindow(Globals.hwndDlgCustomizeSchemes));
    EnableCmd(hmenu, IDM_VIEW_CURRENTSCHEME, !IsWindow(Globals.hwndDlgCustomizeSchemes));

    CheckCmd(hmenu, IDM_VIEW_USE2NDDEFAULT, Style_GetUse2ndDefault());

    CheckCmd(hmenu, IDM_VIEW_VIEWONLY, Settings.DocViewOnlyMode || Flags.bDocViewOnlyFromFileAttr);
    CheckCmd(hmenu, IDM_VIEW_WORDWRAP, Globals.fvCurFile.bWordWrap);
    CheckCmd(hmenu, IDM_VIEW_LONGLINEMARKER, Settings.MarkLongLines);
    CheckCmd(hmenu, IDM_VIEW_SHOWINDENTGUIDES, Settings.ShowIndentGuides);
    CheckCmd(hmenu, IDM_VIEW_LINENUMBERS, SciCall_GetMarginWidthN(MARGIN_SCI_LINENUM) > 0);
    CheckCmd(hmenu, IDM_VIEW_BOOKMARK_MARGIN, SciCall_GetMarginWidthN(MARGIN_SCI_BOOKMRK) > 0);
    CheckCmd(hmenu, IDM_VIEW_CHGHIST_TOGGLE_MARGIN, SciCall_GetMarginWidthN(MARGIN_SCI_CHGHIST) > 0);
    CheckCmd(hmenu, IDM_VIEW_CHASING_DOCTAIL, FileWatching.MonitoringLog);
    EnableCmd(hmenu, IDM_VIEW_CHASING_DOCTAIL, !s_flagPasteBoard);

    CheckCmd(hmenu, IDM_VIEW_MARKOCCUR_ONOFF, moe);
    CheckCmd(hmenu, IDM_VIEW_MARKOCCUR_BOOKMARKS, Settings.MarkOccurrencesBookmark);
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_BOOKMARKS, moe);
    CheckCmd(hmenu, IDM_VIEW_MARKOCCUR_VISIBLE, Settings.MarkOccurrencesMatchVisible);
    CheckCmd(hmenu, IDM_VIEW_MARKOCCUR_CASE, Settings.MarkOccurrencesMatchCase);

    CheckCmd(hmenu, IDM_VIEW_TOGGLE_VIEW, FocusedView.HideNonMatchedLines);
    EnableCmd(hmenu, IDM_VIEW_TOGGLE_VIEW, IsFocusedViewAllowed());

    i = IDM_VIEW_FV_FOLD;
    int const fvm_mode = Settings.FocusViewMarkerMode;
    if (fvm_mode == FVMM_MARGIN) {
        i = IDM_VIEW_FV_BOOKMARK;
    } else if (fvm_mode == FVMM_LN_BACKGR) {
        i = IDM_VIEW_FV_HIGHLIGHT;
    } else if (fvm_mode == (FVMM_MARGIN | FVMM_FOLD)) {
        i = IDM_VIEW_FV_BKMRKFOLD;
    } else if (fvm_mode == (FVMM_LN_BACKGR | FVMM_FOLD)) {
        i = IDM_VIEW_FV_HIGHLGFOLD;
    } else {
        i = IDM_VIEW_FV_FOLD;
    }
    CheckMenuRadioItem(hmenu, IDM_VIEW_FV_FOLD, IDM_VIEW_FV_HIGHLGFOLD, i, MF_BYCOMMAND);

    CheckCmd(hmenu, IDM_VIEW_HYPERLINKHOTSPOTS, Settings.HyperlinkHotspot);

    // Resolve View menu by known child command (immune to top-level menu reordering)
    HMENU const hViewMenu = GetSubMenu(hmenu, GetSubMenuPosByChildCmd(hmenu, IDM_VIEW_WORDWRAP));

    int const chState = SciCall_GetChangeHistory();
    assert(chState == Settings.ChangeHistoryMode);
    i = IDM_VIEW_CHGHIST_NONE;
    i += (chState & SC_CHANGE_HISTORY_MARKERS) ? 1 : 0;
    i += (chState & SC_CHANGE_HISTORY_INDICATORS) ? 2 : 0;
    CheckMenuRadioItem(hmenu, IDM_VIEW_CHGHIST_NONE, IDM_VIEW_CHGHIST_ALL, i, MF_BYCOMMAND);
    CheckCmdPos(hViewMenu, GetSubMenuPosByChildCmd(hViewMenu, IDM_VIEW_CHGHIST_NONE), (i != IDM_VIEW_CHGHIST_NONE));

    i = IDM_VIEW_COLORDEFHOTSPOTS + Settings.ColorDefHotspot;
    CheckMenuRadioItem(hmenu, IDM_VIEW_COLORDEFHOTSPOTS, IDM_VIEW_COLOR_BGRA, i, MF_BYCOMMAND);
    CheckCmdPos(hViewMenu, GetSubMenuPosByChildCmd(hViewMenu, IDM_VIEW_COLORDEFHOTSPOTS), IsColorDefHotspotEnabled());

    CheckCmd(hmenu, IDM_VIEW_UNICODE_POINTS, Settings.HighlightUnicodePoints);
    CheckCmd(hmenu, IDM_VIEW_MATCHBRACES, Settings.MatchBraces);

    i = IDM_VIEW_HILITCURLN_NONE + Settings.HighlightCurrentLine;
    CheckMenuRadioItem(hmenu, IDM_VIEW_HILITCURLN_NONE, IDM_VIEW_HILITCURLN_FRAME, i, MF_BYCOMMAND);
    CheckCmdPos(hViewMenu, GetSubMenuPosByChildCmd(hViewMenu, IDM_VIEW_HILITCURLN_NONE), (i != IDM_VIEW_HILITCURLN_NONE));

    EnableCmd(hmenu, IDM_VIEW_WIN_DARK_MODE, IsDarkModeSupported());
    CheckCmd(hmenu, IDM_VIEW_WIN_DARK_MODE, IsSettingDarkMode());

    // --------------------------------------------------------------------------

    int const posOcc = GetSubMenuPosByChildCmd(hViewMenu, IDM_VIEW_MARKOCCUR_ONOFF);
    HMENU const hOccMenu = (posOcc >= 0) ? GetSubMenu(hViewMenu, posOcc) : nullptr;
    int const posWholeWord = hOccMenu ? GetSubMenuPosByChildCmd(hOccMenu, IDM_VIEW_MARKOCCUR_WNONE) : -1;

    if (Settings.MarkOccurrencesMatchWholeWords) {
        i = IDM_VIEW_MARKOCCUR_WORD;
    } else if (Settings.MarkOccurrencesCurrentWord) {
        i = IDM_VIEW_MARKOCCUR_CURRENT;
    } else {
        i = IDM_VIEW_MARKOCCUR_WNONE;
    }
    CheckMenuRadioItem(hmenu, IDM_VIEW_MARKOCCUR_WNONE, IDM_VIEW_MARKOCCUR_CURRENT, i, MF_BYCOMMAND);
    if (posWholeWord >= 0) { CheckCmdPos(hOccMenu, posWholeWord, (i != IDM_VIEW_MARKOCCUR_WNONE)); }

    i = IsMarkOccurrencesEnabled();
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_VISIBLE, i);
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_CASE, i);
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_WNONE, i);
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_WORD, i);
    EnableCmd(hmenu, IDM_VIEW_MARKOCCUR_CURRENT, i);
    if (posWholeWord >= 0) { EnableCmdPos(hOccMenu, posWholeWord, i); }
    if (posOcc >= 0) { CheckCmdPos(hViewMenu, posOcc, i); }

    // --------------------------------------------------------------------------

    bool const fd = (FocusedView.CodeFoldingAvailable && FocusedView.ShowCodeFolding);
    EnableCmd(hmenu, IDM_VIEW_FOLDING, FocusedView.CodeFoldingAvailable && !FocusedView.HideNonMatchedLines);
    CheckCmd(hmenu, IDM_VIEW_FOLDING, fd);
    EnableCmd(hmenu, IDM_VIEW_TOGGLEFOLDS, !te && fd);
    EnableCmd(hmenu, CMD_FOLDJUMPDOWN, !te && fd);
    EnableCmd(hmenu, CMD_FOLDJUMPUP, !te && fd);
    EnableCmd(hmenu, CMD_FOLDCOLLAPSE, !te && fd);
    EnableCmd(hmenu, CMD_FOLDEXPAND, !te && fd);
    bool const bF = (SC_FOLDLEVELBASE < (SciCall_GetFoldLevel(iCurLine) & SC_FOLDLEVELNUMBERMASK));
    bool const bH = (SciCall_GetFoldLevel(iCurLine) & SC_FOLDLEVELHEADERFLAG);
    EnableCmd(hmenu, IDM_VIEW_TOGGLE_CURRENT_FOLD, !te && fd && (bF || bH));
    CheckCmdPos(hViewMenu, GetSubMenuPosByChildCmd(hViewMenu, IDM_VIEW_FOLDING), fd);


    // --------------------------------------------------------------------------

    CheckCmd(hmenu, IDM_VIEW_SHOWBLANKS, Settings.ViewWhiteSpace);
    CheckCmd(hmenu, IDM_VIEW_SHOWEOLS, Settings.ViewEOLs);
    CheckCmd(hmenu, IDM_VIEW_NONPRINTINGCHARS, Settings.ViewNonPrintingChars);
    CheckCmd(hmenu, IDM_VIEW_WORDWRAPSYMBOLS, Settings.ShowWordWrapSymbols);
    CheckCmd(hmenu, IDM_VIEW_TITLEBAR, Settings.ShowTitlebar);
    CheckCmd(hmenu, IDM_VIEW_MENUBAR, Settings.ShowMenubar);
    CheckCmd(hmenu, IDM_VIEW_TOOLBAR, Settings.ShowToolbar);
    EnableCmd(hmenu, IDM_VIEW_CUSTOMIZETB, Settings.ShowToolbar);
    CheckCmd(hmenu, IDM_VIEW_STATUSBAR, Settings.ShowStatusbar);
    CheckCmd(hmenu, IDM_VIEW_DPISCALETB, Settings.DpiScaleToolBar);

    CheckCmd(hmenu, IDM_VIEW_STICKYWINPOS, Flags.bStickyWindowPosition);
    CheckCmd(hmenu, IDM_VIEW_SHOW_HYPLNK_CALLTIP, Settings.ShowHypLnkToolTip);
    CheckCmd(hmenu, IDM_VIEW_SCROLLPASTEOF, Settings.ScrollPastEOF);

    //i = SciCall_GetLexer();
    //EnableCmd(hmenu,IDM_SET_AUTOCLOSETAGS,(i == SCLEX_HTML || i == SCLEX_XML));
    CheckCmd(hmenu, IDM_SET_AUTOCLOSETAGS, Settings.AutoCloseTags /*&& (i == SCLEX_HTML || i == SCLEX_XML)*/);
    CheckCmd(hmenu, IDM_SET_AUTOCLOSEQUOTES, Settings.AutoCloseQuotes);
    CheckCmd(hmenu, IDM_SET_AUTOCLOSEBRACKETS, Settings.AutoCloseBrackets);

    CheckCmd(hmenu, IDM_SET_REUSEWINDOW, Flags.bReuseWindow);
    CheckCmd(hmenu, IDM_SET_SINGLEFILEINSTANCE, Flags.bSingleFileInstance);

    CheckCmd(hmenu, IDM_SET_ALWAYSONTOP, Settings.AlwaysOnTop);
    CheckCmd(hmenu, IDM_SET_MINTOTRAY, Settings.MinimizeToTray);
    CheckCmd(hmenu, IDM_SET_TRANSPARENT, Settings.TransparentMode);

    CheckCmd(hmenu, IDM_SET_TABSASSPACES, Globals.fvCurFile.bTabsAsSpaces);
    CheckCmd(hmenu, IDM_SET_AUTOINDENTTEXT, Settings.AutoIndent);

    EnableCmd(hmenu, IDM_EDIT_COMPLETEWORD, !te && !ro);
    CheckCmd(hmenu, IDM_SET_AUTOCOMPLETEWORDS, Settings.AutoCompleteWords && !ro);
    CheckCmd(hmenu, IDM_SET_AUTOCLEXKEYWORDS, Settings.AutoCLexerKeyWords && !ro);

    CheckCmd(hmenu, IDM_SET_ALTERNATE_WORD_SEPS, Settings.AccelWordNavigation);
    CheckCmd(hmenu, IDM_SET_AUTOSAVE_BACKUP, (Settings.AutoSaveOptions & (ASB_Periodic | ASB_Backup)));

    CheckCmd(hmenu, IDM_SET_MULTIPLE_SELECTION, Settings.MultipleSelection);

    CheckCmd(hmenu, IDM_SET_DEFAULTDIR, !Settings.DefaultDirectoryOverride.empty());
    EnableCmd(hmenu, IDM_SET_DEFAULTDIR, !Paths.CurrentFile.empty());
    EnableCmd(hmenu, IDM_SET_DEFAULTDIR_RESET, !Settings.DefaultDirectoryOverride.empty());

    bool const dwr = (Settings.RenderingTechnology > SC_TECHNOLOGY_DEFAULT);
    //bool const gdi = ((Settings.RenderingTechnology % SC_TECHNOLOGY_DIRECTWRITEDC) == 0);

    i = IDM_SET_RENDER_TECH_GDI + Settings.RenderingTechnology;
    CheckMenuRadioItem(hmenu, IDM_SET_RENDER_TECH_GDI, IDM_SET_RENDER_TECH_D2DDC, i, MF_BYCOMMAND);

    CheckCmd(hmenu, IDM_SET_RTL_LAYOUT_EDIT, Settings.EditLayoutRTL);
    //~EnableCmd(hmenu, IDM_SET_RTL_LAYOUT_EDIT, gdi);
    CheckCmd(hmenu, IDM_SET_RTL_LAYOUT_DLG, Settings.DialogsLayoutRTL);

    if (dwr) {
        i = IDM_SET_BIDIRECTIONAL_NONE + Settings.Bidirectional;
        CheckMenuRadioItem(hmenu, IDM_SET_BIDIRECTIONAL_NONE, IDM_SET_BIDIRECTIONAL_R2L, i, MF_BYCOMMAND);
    } else {
        i = IDM_SET_BIDIRECTIONAL_NONE;
        CheckMenuRadioItem(hmenu, IDM_SET_BIDIRECTIONAL_NONE, IDM_SET_BIDIRECTIONAL_R2L, i, MF_BYCOMMAND);
    }
    EnableCmd(hmenu, IDM_SET_BIDIRECTIONAL_NONE, dwr);
    EnableCmd(hmenu, IDM_SET_BIDIRECTIONAL_L2R, dwr);
    EnableCmd(hmenu, IDM_SET_BIDIRECTIONAL_R2L, dwr);

    CheckCmd(hmenu, IDS_USE_LOCALE_DATEFMT, Settings.PreferredLocale4DateFmt);

    CheckCmd(hmenu, IDM_SET_MUTE_MESSAGEBEEP, Settings.MuteMessageBeep);
    CheckCmd(hmenu, IDM_SET_RESOLVE_UNC_PATHS, Settings.ResolveToUNCPaths);
    CheckCmd(hmenu, IDM_SET_SAVEBEFORERUNNINGTOOLS, Settings.SaveBeforeRunningTools);
    //~EnableCmd(hmenu, IDM_SET_SAVEBEFORERUNNINGTOOLS, !faro);

    CheckCmd(hmenu, IDM_SET_NOSAVERECENT, Settings.SaveRecentFiles);
    CheckCmd(hmenu, IDM_SET_NOPRESERVECARET, Settings.PreserveCaretPos);
    CheckCmd(hmenu, IDM_SET_NOSAVEFINDREPL, Settings.SaveFindReplace);
    CheckCmd(hmenu, IDM_SET_AUTOLOAD_MRU_FILE, Settings.AutoLoadMRUFile);

    CheckCmd(hmenu, IDM_SET_EVALTINYEXPRONSEL, Settings.EvalTinyExprOnSelection);

    CheckCmd(hmenu, IDM_SET_CHANGENOTIFY,
        (FileWatching.FileWatchingMode != FILE_WATCHING_MODE::FWM_DONT_CARE) && !s_fileWatch.unavailable);

    if (StrIsNotEmpty(s_wchTitleExcerpt)) {
        i = IDM_SET_SHOWEXCERPT;
    } else if (Settings.PathNameFormat == 0) {
        i = IDM_SET_SHOWFILENAMEONLY;
    } else if (Settings.PathNameFormat == 1) {
        i = IDM_SET_SHOWFILENAMEFIRST;
    } else {
        i = IDM_SET_SHOWFULLPATH;
    }
    CheckMenuRadioItem(hmenu, IDM_SET_SHOWFILENAMEONLY, IDM_SET_SHOWEXCERPT, i, MF_BYCOMMAND);

    if (Settings.EscFunction == 1) {
        i = IDM_SET_ESCMINIMIZE;
    } else if (Settings.EscFunction == 2) {
        i = IDM_SET_ESCEXIT;
    } else {
        i = IDM_SET_NOESCFUNC;
    }
    CheckMenuRadioItem(hmenu, IDM_SET_NOESCFUNC, IDM_SET_ESCEXIT, i, MF_BYCOMMAND);

    bool const bIsHLink = (SciCall_IndicatorValueAt(INDIC_NP3_HYPERLINK, iCurPos) > 0);
    EnableCmd(hmenu, CMD_OPEN_HYPERLINK, !mrs && bIsHLink);
    EnableCmd(hmenu, CMD_COPY_HYPERLINK, !mrs && bIsHLink);
    _UpdateWebTemplateMenu(hmenu, !se && bPosInSel && !bIsHLink, mrs);

    i = static_cast<int>(!Settings2.AdministrationTool.empty());
    EnableCmd(hmenu, IDM_HELP_ADMINEXE, i);

    #if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
        for (unsigned lng = 0; lng < MuiLanguages_CountOf(); ++lng) {
            //EnableCmd(hmenu, GetMUILngResourceID(lng), ExistMUILanguageDLL(lng));
            CheckCmd(hmenu, GetMUILngResourceID(lng), IsMUILanguageActive(lng));
        }
    #endif

    UpdateSaveSettingsCmds();

    return FALSE;
}


#if 0
//=============================================================================
//
//  MsgKeyDown() - Handles WM_KEYDOWN event
//  ~~~  no event from Scintilla  ~~~
//
//
LRESULT MsgKeyDown(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(wParam);
    UNREFERENCED_PARAMETER(lParam);

    if (IsKeyDown(VK_CONTROL)) {
        SciCall_SetCursor(SC_NP3_CURSORHAND);
    }
    return FALSE;
}
#endif


//=============================================================================
//
//  _ApplyChangeHistoryMode() - Handles Change-History Settings
//
static void _ApplyChangeHistoryMode()
{
    int const iChgHist = SciCall_GetChangeHistory();
    if (iChgHist == Settings.ChangeHistoryMode) { return; }
    if ((!iChgHist && Settings.ChangeHistoryMode) || !Settings.ChangeHistoryMode) {
        if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, Constants.SuppressKey.AllowClearUndoHistory, IDS_MUI_ASK_CLEAR_UNDO))) {
            UndoRedoReset();
        }
        else {
            Settings.ChangeHistoryMode = iChgHist;
            return;
        }
    }
    else {
        SciCall_SetChangeHistory(Settings.ChangeHistoryMode);
    }
    UpdateToolbar();
    UpdateMargins(true);
}



//=============================================================================
//
//  _HandleFileCommands() - Handler for MsgCommand()
//
static bool _HandleFileCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_FILE_NEW: {
        int  lineNum = -1;
        int  colNum  = -1;
        bool isDir   = false;
        std::wstring selected;
        bool const hasSelection = ResolveSelectionForOpen(selected, &lineNum, &colNum, &isDir);

        FileLoadFlags fLoadFlags = FLF_New;
        fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
        fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

        if (hasSelection && !isDir) {
            FileLoadFlags const fLoad = fLoadFlags & ~FLF_New;
            if (FileLoad(selected.c_str(), fLoad, 0, 0) && lineNum > 0) {
                EditJumpTo(lineNum, _JumpColumn(colNum));
            }
        }
        else if (hasSelection && isDir) {
            FileLoadFlags const fLoad = fLoadFlags & ~FLF_New;
            _OpenFileInDirectory(selected.c_str(), fLoad);
        }
        else {
            FileLoad(L"", fLoadFlags, 0, 0);
        }
    } break;


    case IDM_FILE_OPEN: {
        FileLoadFlags fLoadFlags = FLF_None;
        fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
        fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;
        FileLoad(L"", fLoadFlags, 0, 0);
    } break;


    case IDM_FILE_REVERT:
        if (!FileWatching.MonitoringLog) {
            if (IsSaveNeeded()) {
                if (!IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONQUESTION, nullptr, IDS_MUI_ASK_REVERT))) {
                    break;
                }
                //~ don't revert if no save needed
                //~FileRevert(false);
            }
            // revert in any case (manually forced)
            FileRevert(true);
        }
        break;


    case IDM_FILE_SAVE: {
        FileSave((FileWatching.FileWatchingMode <= FILE_WATCHING_MODE::FWM_DONT_CARE) ? FSF_SaveAlways : FSF_None);
    } break;


    case IDM_FILE_SAVEAS:
        FileSave(FSF_SaveAlways | FSF_SaveAs);
        break;


    case IDM_FILE_SAVECOPY:
        FileSave(FSF_SaveAlways | FSF_SaveAs | FSF_SaveCopy);
        break;


    case IDM_FILE_PRESERVE_FILEMODTIME: {
            if (!Flags.bPreserveFileModTime) {
                InfoBoxLng(MB_OK, Constants.SuppressKey.PreserveFileModTime, IDS_MUI_INF_PRSVFILEMODTM);
            }
            Flags.bPreserveFileModTime = true;
            FileSave(FSF_SaveAlways);
        }
        break;


    case IDM_FILE_READONLY:
        if (!Paths.CurrentFile.empty()) {
            WIN32_FILE_ATTRIBUTE_DATA attributes;
            DWORD const queried = Path_QueryAttributesPath(Paths.CurrentFile.c_str(), &attributes);
            if (queried != ERROR_SUCCESS) {
                InfoBoxLastError(Paths.CurrentFile.c_str(), queried);
                break;
            }
            DWORD dwFileAttributes = attributes.dwFileAttributes;
            if (IsReadOnly(dwFileAttributes)) {
                dwFileAttributes = (dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
            } else {
                dwFileAttributes |= FILE_ATTRIBUTE_READONLY;
            }
            WCHAR szDisplayName[MAX_PATH_EXPLICIT] = { L'\0' };
            if (!Path_SetFileAttributesPath(Paths.CurrentFile.c_str(), dwFileAttributes)) {
                Path_GetDisplayNamePath(szDisplayName, COUNTOF(szDisplayName), Paths.CurrentFile.c_str(), nullptr, false);
                InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_READONLY_MODIFY, szDisplayName);
            } else {
                if (_QueryFileReadOnly(Paths.CurrentFile.c_str(), &Flags.bDocViewOnlyFromFileAttr) == ERROR_SUCCESS) {
                    SetKnownFileReadOnly(Flags.bDocViewOnlyFromFileAttr);
                }
                UpdateDocumentReadOnlyState();
            }
            if (Flags.bSettingsFileSoftLocked) {
                UpdateSaveSettingsCmds();
            }
            UpdateToolbar();
            UpdateTitlebar(hwnd);
        }
        break;


    case IDM_FILE_LOCK_SHARE_READ:
        InstallFileWatching(false); // terminate
        if (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK) {
            FileWatching.FileWatchingMode = Settings.FileWatchingMode;
        } else {
            FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
        }
        InstallFileWatching(true);
        break;


    case IDM_FILE_BROWSE:
        DialogFileBrowse(hwnd);
        break;


    case IDM_GREP_WIN_SEARCH:
    case IDM_GREP_WIN_SEARCH2: {
        WCHAR wchBuffer[MIDSZ_BUFFER] = { L'\0' };
        EditGetSelectedText(wchBuffer, COUNTOF(wchBuffer));
        DialogGrepWin(hwnd, wchBuffer);
    }
    break;


    case IDM_FILE_NEWWINDOW: {
        int  lineNum = -1;
        int  colNum  = -1;
        bool isDir   = false;
        std::wstring selected;
        bool const hasSelection = ResolveSelectionForOpen(selected, &lineNum, &colNum, &isDir);

        SaveAutomaticSettings();

        if (hasSelection) {
            WCHAR wchParams[64];
            LPCWSTR const baseFlag = Flags.bSingleFileInstance ? L"/ns" : L"/n";
            if (!isDir && lineNum > 0) {
                StringCchPrintf(wchParams, COUNTOF(wchParams), L"%s /g %i,%i", baseFlag, lineNum, _JumpColumn(colNum));
            }
            else {
                StringCchCopy(wchParams, COUNTOF(wchParams), baseFlag);
            }
            LaunchNewInstance(Globals.hwndMain, wchParams, selected.c_str());
        }
        else {
            DialogNewWindow(hwnd, false, nullptr, nullptr);
        }
    }
    break;


    case IDM_FILE_NEWWINDOW2: {
        SaveAutomaticSettings();
        // Save before reading the path: Save As replaces the current file.
        if (FileSave(FSF_Ask)) {
            DialogNewWindow(hwnd, false, Paths.CurrentFile.c_str(), nullptr);
        }
    }
    break;


    case IDM_FILE_LAUNCH: {
        if (Paths.CurrentFile.empty()) {
            break;
        }
        if (Settings.SaveBeforeRunningTools && !FileSave(FSF_Ask)) {
            break;
        }

        LPCWSTR const currentFile = Paths.CurrentFile.c_str();
        std::wstring file;
        std::wstring directory;
        if (currentFile) {
            file.assign(currentFile);
            directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
        }

        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_DEFAULT;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = currentFile ? file.c_str() : nullptr;
        sei.lpParameters = nullptr;
        sei.lpDirectory = currentFile ? directory.c_str() : nullptr;
        sei.nShow = SW_SHOWNORMAL;
        ShellExecuteExW(&sei);
    }
    break;


    case IDM_FILE_EXPLORE_DIR: {
        if (Settings.SaveBeforeRunningTools && !FileSave(FSF_Ask)) {
            break;
        }
        ShellRevealInExplorer(!Paths.CurrentFile.empty() ? Paths.CurrentFile.c_str() : Paths.WorkingDirectory.c_str());
    }
    break;


    case IDM_FILE_LAUNCH_ELEVATED: {
        EditFileIOStatus fioStatus = INIT_FILEIO_STATUS;
        fioStatus.iEncoding        = Encoding_GetCurrent();
        fioStatus.iEOLMode         = SciCall_GetEOLMode();

        if (DoElevatedRelaunch(&fioStatus, false)) {
            CloseApplication();
        } else if (Globals.dwLastError != ERROR_TIMEOUT) {
            InfoBoxLng(MB_ICONSHIELD, nullptr, IDS_MUI_ERR_ELEVATED_RIGHTS);
        }
    }
    break;


    case IDM_FILE_RUN: {
        if (Settings.SaveBeforeRunningTools && !FileSave(FSF_Ask)) {
            break;
        }
        LPCWSTR const current = Paths.CurrentFile.c_str();
        std::wstring command;
        if (current) { Path_AppendQuotedSpaces(command, current, false); }
        RunDlg(hwnd, current ? command.c_str() : nullptr);
    }
    break;

    case IDM_FILE_OPENWITH:
        if (Settings.SaveBeforeRunningTools && !FileSave(FSF_Ask)) {
            break;
        }
        OpenWithDlg(hwnd,Paths.CurrentFile.c_str());
        break;


    case IDM_FILE_PAGESETUP:
        EditPrintSetup(Globals.hwndEdit);
        break;

    case IDM_FILE_PRINT: {
        WCHAR tchPageFmt[32] = { L'\0' };
        WCHAR szDisplayName[MAX_PATH_EXPLICIT];

        GetLngString(IDS_MUI_UNTITLED, szDisplayName, COUNTOF(szDisplayName));
        Path_GetDisplayNamePath(szDisplayName, COUNTOF(szDisplayName), Paths.CurrentFile.c_str(), nullptr, false);

        GetLngString(IDS_MUI_PRINT_PAGENUM,tchPageFmt,COUNTOF(tchPageFmt));

        if (!EditPrint(Globals.hwndEdit, szDisplayName, tchPageFmt)) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_PRINT_ERROR, szDisplayName);
        }
    }
    break;


    case IDM_FILE_PROPERTIES: {
        if (Paths.CurrentFile.empty()) {
            break;
        }

        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_INVOKEIDLIST;
        sei.hwnd = hwnd;
        sei.lpVerb = L"properties";
        sei.lpFile = Paths.CurrentFile.c_str();
        sei.lpParameters = nullptr;
        sei.lpDirectory = nullptr;
        sei.nShow = SW_SHOWNORMAL;
        ShellExecuteExW(&sei);
    }
    break;

    case IDM_FILE_CREATELINK: {
        if (Paths.CurrentFile.empty()) {
            break;
        }
        WCHAR tchDescription[128] = { L'\0' };
        GetLngString(IDS_MUI_LINKDESCRIPTION, tchDescription, COUNTOF(tchDescription));

        if (!Path_CreateDeskLnk(Paths.CurrentFile.c_str(), tchDescription)) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_CREATELINK);
        }
    }
    break;


    case IDM_FILE_OPENFAV:
        if (FileSave(FSF_Ask)) {
            std::wstring favorite;
            if (FavoritesDlg(hwnd, favorite)) {
                if (!Path_ResolveShortcutText(favorite)) {
                    InfoBoxLastError(L"FavoritesDlg", ERROR_GEN_FAILURE);
                    break;
                }
                FileLoadFlags fLoadFlags = FLF_DontSave;
                fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
                fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;
                if (IsExistingDirectory(Path_GetFileAttributesPath(favorite.c_str()))) {
                    _OpenFileInDirectory(favorite.c_str(), fLoadFlags);
                }
                else {
                    FileLoad(favorite.c_str(), fLoadFlags, 0, 0);
                }
            }
        }
        break;


    case IDM_FILE_ADDTOFAV:
        if (!Paths.CurrentFile.empty()) {
            AddToFavDlg(hwnd, Paths.CurrentFile.c_str());
        }
        break;


    case IDM_FILE_MANAGEFAV: {

        // Run favorites directory
        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_DEFAULT;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = Settings.FavoritesDir.c_str();
        sei.lpParameters = nullptr;
        sei.lpDirectory = nullptr;
        sei.nShow = SW_SHOWNORMAL;
        ShellExecuteExW(&sei);
    }
    break;


    case IDM_FILE_RECENT:
        if (MRU_Count(Globals.pFileMRU) > 0) {
            if (FileSave(FSF_Ask)) {
                std::wstring filePath;
                if (FileMRUDlg(hwnd, filePath)) {
                    FileLoadFlags fLoadFlags = FLF_DontSave;
                    fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
                    fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;
                    FileLoad(filePath.c_str(), fLoadFlags, 0, 0);
                }
            }
        }
        break;


    case IDM_FILE_EXIT:
        CloseApplication();
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleEncodingCommands() - Handler for MsgCommand()
//
static bool _HandleEncodingCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_ENCODING_ANSI:
    case IDM_ENCODING_UNICODE:
    case IDM_ENCODING_UNICODEREV:
    case IDM_ENCODING_UTF8:
    case IDM_ENCODING_UTF8SIGN:
    case IDM_ENCODING_SELECT: {
        cpi_enc_t iNewEncoding = (HIWORD(wParam) >= IDM_ENCODING_SELECT) ?
                                 static_cast<cpi_enc_t>(HIWORD(wParam) - IDM_ENCODING_SELECT) : Encoding_GetCurrent();

        if (iLoWParam == IDM_ENCODING_SELECT) {
            if ((HIWORD(wParam) < IDM_ENCODING_SELECT) && !SelectEncodingDlg(hwnd, &iNewEncoding, false)) {
                break; // no change
            }
        } else {
            switch (iLoWParam) {
            case IDM_ENCODING_UNICODE:
                iNewEncoding = CPI_UNICODEBOM;
                break;
            case IDM_ENCODING_UNICODEREV:
                iNewEncoding = CPI_UNICODEBEBOM;
                break;
            case IDM_ENCODING_UTF8:
                iNewEncoding = CPI_UTF8;
                break;
            case IDM_ENCODING_UTF8SIGN:
                iNewEncoding = CPI_UTF8SIGN;
                break;
            case IDM_ENCODING_ANSI:
                iNewEncoding = CPI_ANSI_DEFAULT;
            }
        }
        BeginWaitCursorUID(Flags.bHugeFileLoadState, IDS_MUI_SB_RECODING_DOC);
        if (EditSetNewEncoding(Globals.hwndEdit, iNewEncoding, (s_flagSetEncoding != CPI_NONE))) {
            SetSaveNeeded(true);
        }
        EndWaitCursor();
    }
    break;


    case IDM_ENCODING_RECODE: {
        if (!Paths.CurrentFile.empty()) {
            cpi_enc_t iNewEncoding = Encoding_MapSignature(Encoding_GetCurrent());

            if (IsSaveNeeded()) {
                if (!IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONQUESTION, nullptr, IDS_MUI_ASK_RECODE))) {
                    break;
                }
            }
            if (SelectEncodingDlg(hwnd, &iNewEncoding, true)) {
                Encoding_Forced(iNewEncoding);
                FileLoadFlags const fLoadFlags = FLF_DontSave | FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
                FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
            }
        }
    }
    break;


    case IDM_ENCODING_SETDEFAULT:
        SelectDefEncodingDlg(hwnd, &Settings.DefaultEncoding);
        break;


    case IDM_LINEENDINGS_CRLF:
    case IDM_LINEENDINGS_CR:
    case IDM_LINEENDINGS_LF: {
        int const eolMode = (iLoWParam - IDM_LINEENDINGS_CRLF); // SC_EOL_CRLF(0), SC_EOL_CR(1), SC_EOL_LF(2)
        BeginWaitCursorUID(Flags.bHugeFileLoadState, IDS_MUI_SB_CONV_LNBRK);
        SciCall_SetEOLMode(eolMode);
        EditEnsureConsistentLineEndings(Globals.hwndEdit);
        EndWaitCursor();
        UpdateToolbar();
    }
    break;


    case IDM_LINEENDINGS_SETDEFAULT:
        SelectDefLineEndingDlg(hwnd, reinterpret_cast<LPARAM>(&Settings.DefaultEOLMode));
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleEditBasicCommands() - Handler for MsgCommand()
//
static bool _HandleEditBasicCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_EDIT_UNDO:
        if (SciCall_CanUndo()) {
            //LimitNotifyEvents(EVM_UndoRedo);
            SciCall_Undo();
            //RestoreNotifyEvents();
            UpdateToolbar();
        }
        break;


    case IDM_EDIT_REDO:
        if (SciCall_CanRedo()) {
            //LimitNotifyEvents(EVM_UndoRedo);
            SciCall_Redo();
            //RestoreNotifyEvents();
            UpdateToolbar();
        }
        break;


    case IDM_EDIT_CUT: {
        if (SciCall_IsSelectionEmpty() && Settings2.NoCutLineOnEmptySelection) {
            break;
        }
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        EditDeleteMarkerInSelection();
        if (SciCall_IsSelectionEmpty()) {
            EditCutLines(Globals.hwndEdit, true);
        } else {
            SciCall_Cut();
        }
    } 
    break;


    case IDM_EDIT_CUTLINE: {
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        //~ explicit(!): ignore (SciCall_IsSelectionEmpty()) && Settings2.NoCutLineOnEmptySelection) 
        EditDeleteMarkerInSelection();
        EditCutLines(Globals.hwndEdit, false);
    }
    break;


    case IDM_EDIT_COPY: {
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        if (SciCall_IsSelectionEmpty()) {
            if (!Settings2.NoCopyLineOnEmptySelection) {
                if (Sci_GetNetLineLength(Sci_GetCurrentLineNumber()) > 0) {
                    SciCall_CopyAllowLine(); // (!) VisualStudio behavior
                    // On Windows, an extra "MSDEVLineSelect" marker is added to the clipboard
                    // which is then used in SCI_PASTE to paste the whole line before the current line.
                }
            }
        } else {
            EditCopyMultiSelection(Globals.hwndEdit);
        }
    }
    break;


    case IDM_EDIT_COPYLINE: {
        if (Sci_IsMultiOrRectangleSelection()) {
            SelectionModeBeep();
            break;
        }
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        DocPos const iSelLnStart = Sci_GetLineStartPosition(SciCall_GetSelectionStart());
        // copy incl last line-breaks
        DocLn const lnSelLast = SciCall_LineFromPosition(SciCall_GetSelectionEnd());
        DocPos const iSelLnEnd = SciCall_PositionFromLine(lnSelLast) + SciCall_LineLength(lnSelLast);
        SciCall_CopyRange(iSelLnStart, iSelLnEnd);
    }
    break;


    case IDM_EDIT_COPYALL: {
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        SciCall_CopyRange(0, Sci_GetDocEndPosition());
    }
    break;


    case IDM_EDIT_COPYADD: {
        if (Sci_IsMultiOrRectangleSelection()) {
            SelectionModeBeep();
            break;
        }
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        DocPos const posSelStart = SciCall_IsSelectionEmpty() ? Sci_GetLineStartPosition(SciCall_GetSelectionStart()) : SciCall_GetSelectionStart();
        DocPos const posSelEnd   = SciCall_IsSelectionEmpty() ? Sci_GetLineEndPosition(SciCall_GetSelectionEnd()) : SciCall_GetSelectionEnd();
        EditCopyRangeAppend(Globals.hwndEdit, posSelStart, posSelEnd, true);
    }
    break;


    case IDM_EDIT_COPYRTF: {
        if (s_flagPasteBoard) {
            s_bLastCopyFromMe = true;
        }
        EditCopyAsRTF(Globals.hwndEdit);
    }
    break;


    case IDM_EDIT_PASTE:
        if (SciCall_CanPaste()) {
            if (s_flagPasteBoard) {
                s_bLastCopyFromMe = true;
            }
            LimitNotifyEvents();
            UndoTransActionBegin();
            SciCall_Paste();
            EndUndoTransAction();
            RestoreNotifyEvents();
        }
        break;


    case IDM_EDIT_SWAP:
        if (!SciCall_IsSelectionEmpty() && SciCall_CanPaste()) {
            if (s_flagPasteBoard) {
                s_bLastCopyFromMe = true;
            }
            EditSwapClipboard(Globals.hwndEdit, Settings.SkipUnicodeDetection);
        }
        break;


    case IDM_EDIT_CLEARCLIPBOARD:
        EditClearClipboard(Globals.hwndEdit);
        break;


    case IDM_EDIT_TOGGLE_PASTEBOARD:
        // Toggle Clipboard Monitoring. Mutually exclusive with Tail/Log-File
        // Monitoring: refuse if Tail is active (the menu item is also greyed).
        if (FileWatching.MonitoringLog) {
            break;
        }
        if (s_flagPasteBoard) {
            PasteBoard_Stop(Globals.hwndMain);
        } else {
            PasteBoard_Start(Globals.hwndMain);
        }
        UpdateToolbar_Now(Globals.hwndMain);
        UpdateStatusbar(true);
        break;


    case IDM_EDIT_SELECTALL:
        SciCall_SelectAll();
        break;


    case IDM_EDIT_SELECTWORD: {
        if (SciCall_IsSelectionEmpty()) {

            EditSelectWordAtPos(SciCall_GetCurrentPos(), false);

            if (!SciCall_IsSelectionEmpty()) {
                SciCall_ChooseCaretX();
                break;
            }
        }
        // selection not empty or no word found - select line
        DocPos const iLineStart = SciCall_LineFromPosition(SciCall_GetSelectionStart());
        DocPos const iLineEnd = SciCall_LineFromPosition(SciCall_GetSelectionEnd());
        SciCall_SetSelection(SciCall_GetLineEndPosition(iLineEnd), SciCall_PositionFromLine(iLineStart));
        SciCall_ChooseCaretX();
    }
    break;


    case IDM_EDIT_SELECTALLMATCHES: {
        if (!Sci_IsMultiOrRectangleSelection()) {
            if (IsWindow(Globals.hwndDlgFindReplace)) {
                EditSelectionMultiSelectAllEx(Globals.hwndEdit, FindReplacePrepare());
            } else {
                if (SciCall_IsSelectionEmpty()) {
                    EditSelectWordAtPos(SciCall_GetCurrentPos(), false);
                }
                EditSelectionMultiSelectAll();
            }
        }
    }
    break;


    case IDM_EDIT_MOVELINEUP:
        EditMoveUp(Globals.hwndEdit);
        break;


    case IDM_EDIT_MOVELINEDOWN:
        EditMoveDown(Globals.hwndEdit);
        break;


    case IDM_EDIT_DUPLINEORSELECTION:
        if (SciCall_IsSelectionEmpty()) {
            SciCall_LineDuplicate();
        } else {
            SciCall_SelectionDuplicate();
        }
        break;


    case IDM_EDIT_LINETRANSPOSE:
        SciCall_LineTranspose();
        break;


    case IDM_EDIT_DELETELINE: {
        bool const bInLastLn = Sci_InLastLine();
        UserMarkerDeleteAll(Sci_GetCurrentLineNumber());
        SciCall_LineDelete();
        if (bInLastLn) {
            SciCall_DeleteBack();
            SciCall_Home();
        }
    }
    break;


    case IDM_EDIT_DELETELINELEFT: {
        SciCall_DelLineLeft();
    }
    break;


    case IDM_EDIT_DELETELINERIGHT: {
        SciCall_DelLineRight();
    }
    break;


    case IDM_EDIT_INDENT:
        EditIndentBlock(Globals.hwndEdit, SCI_LINEINDENT, true, false);
        break;

    case IDM_EDIT_UNINDENT:
        EditIndentBlock(Globals.hwndEdit, SCI_LINEDEDENT, true, false);
        break;

    case CMD_TAB:
        EditIndentBlock(Globals.hwndEdit, SCI_TAB, Settings.TabBackspaceAlwaysIndents, false);
        break;

    case CMD_BACKTAB:
        EditIndentBlock(Globals.hwndEdit, SCI_BACKTAB, Settings.TabBackspaceAlwaysIndents, false);
        break;

    case CMD_CTRLTAB:
        SciCall_SetUseTabs(true);
        SciCall_SetTabIndents(false);
        EditIndentBlock(Globals.hwndEdit, SCI_TAB, false, false);
        SciCall_SetTabIndents(Globals.fvCurFile.bTabIndents);
        SciCall_SetUseTabs(!Globals.fvCurFile.bTabsAsSpaces);
        break;

    case CMD_CHECK_INDENTATION: {
        EditFileIOStatus status = INIT_FILEIO_STATUS;
        EditIndentationStatistic(Globals.hwndEdit, &status);
        if (ConsistentIndentationCheck(&status)) {
            InfoBoxLng(MB_ICONINFORMATION, nullptr, IDS_MUI_INDENT_CONSISTENT);
        }
    }
    break;

    case CMD_DELETEBACK: {
        EditDeleteMarkerInSelection();
        SciCall_DeleteBack();
    }
    break;

    case CMD_VK_INSERT:
        SciCall_EditToggleOverType();
        break;


    default:
        return false;
    }
    return true;
}


// The column of a path suffix (SplitFilePathLineColNum) is 1-based, -1 when absent;
// EditJumpTo and the /g option count columns as the ZeroBasedColumnIndex setting says.
static int _JumpColumn(int colNum) noexcept
{
    return (colNum > 0) ? (Globals.bZeroBasedColumnIndex ? colNum - 1 : colNum) : 0;
}


//=============================================================================
//
//  EditOpenContainingFolderFromSelection()
//
//  Resolves the current selection (or token at the caret) to a filesystem
//  path and opens Explorer with that file/folder selected.
//
//  Implemented in Notepad3.cpp (not Edit.cpp) because <shlobj.h> defines
//  SORT_ASCENDING / SORT_DESCENDING that collide with Edit.c's SortOrderMask.
//
void EditOpenContainingFolderFromSelection()
{
    std::wstring path;
    if (!ResolveSelectionForOpen(path, nullptr, nullptr, nullptr)) {
        MessageBeep(MB_ICONHAND);
        return;
    }

    ShellRevealInExplorer(path.c_str());
}


//=============================================================================
//
//  EditOpenFileFromSelection()
//
//  Resolves the selection (or token at the caret) to a file path, then loads
//  it into Notepad3 (mirrors the OPEN_IN_NOTEPAD3 branch of the hyperlink
//  handler). For a directory, opens the file-open dialog rooted there.
//
void EditOpenFileFromSelection(HWND hwnd)
{
    UNREFERENCED_PARAMETER(hwnd);

    int  lineNum = -1;
    int  colNum = -1;
    bool isDir = false;
    std::wstring path;
    if (!ResolveSelectionForOpen(path, &lineNum, &colNum, &isDir)) {
        MessageBeep(MB_ICONHAND);
        return;
    }

    bool const bReuseWindow = Flags.bReuseWindow;
    FileLoadFlags fLoadFlags = FLF_None;
    fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
    fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

    bool success = false;
    if (!isDir) {
        if (bReuseWindow) {
            success = FileLoad(path.c_str(), fLoadFlags, 0, 0);
            if (success && lineNum > 0) {
                EditJumpTo(lineNum, _JumpColumn(colNum));
            }
        }
        else {
            WCHAR wchParams[64];
            StringCchPrintf(wchParams, COUNTOF(wchParams), L"%s /g %i,%i",
                            Flags.bSingleFileInstance ? L"/ns" : L"/n", std::clamp<int>(lineNum, 0, INT_MAX), _JumpColumn(colNum));
            success = LaunchNewInstance(Globals.hwndMain, wchParams, path.c_str());
        }
    }
    else {
        if (bReuseWindow) {
            success = _OpenFileInDirectory(path.c_str(), fLoadFlags);
        }
        else {
            WCHAR wchParams[64];
            StringCchPrintf(wchParams, COUNTOF(wchParams), L"%s",
                            Flags.bSingleFileInstance ? L"/ns" : L"/n");
            success = LaunchNewInstance(Globals.hwndMain, wchParams, path.c_str());
        }
    }

    if (!success) {
        MessageBeep(MB_ICONHAND);
    }
}


static void _CopyCurrentDirectory(HWND hwnd)
{
    std::wstring const directory(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
    SetClipboardText(hwnd, directory.c_str(), directory.size());
}

//=============================================================================
//
//  _HandleEditLineManipulation() - Handler for MsgCommand()
//
static bool _HandleEditLineManipulation(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_EDIT_ENCLOSESELECTION: {
        static ENCLOSESELDATA data = {};
        if (EditEncloseSelectionDlg(hwnd, &data)) {
            EditEncloseSelection(data.pwsz1, data.pwsz2);
        }
    }
    break;


    case IDM_EDIT_PADWITHSPACES:
        UndoTransActionBegin();
        EditPadWithSpaces(Globals.hwndEdit, false);
        EndUndoTransAction();
        break;


    case IDM_EDIT_STRIP1STCHAR:
        EditStripFirstCharacter(Globals.hwndEdit);
        break;


    case IDM_EDIT_STRIPLASTCHAR:
        EditStripLastCharacter(Globals.hwndEdit, false, false);
        break;


    case IDM_EDIT_TRIMLINES:
        EditStripLastCharacter(Globals.hwndEdit, false, true);
        break;


    case IDM_EDIT_COMPRESS_BLANKS:
        EditCompressBlanks();
        break;


    case IDM_EDIT_MERGEBLANKLINES:
        EditRemoveBlankLines(Globals.hwndEdit, true, true);
        break;

    case IDM_EDIT_MERGEEMPTYLINES:
        EditRemoveBlankLines(Globals.hwndEdit, true, false);
        break;


    case IDM_EDIT_REMOVEBLANKLINES:
        EditRemoveBlankLines(Globals.hwndEdit, false, true);
        break;


    case IDM_EDIT_REMOVEEMPTYLINES:
        EditRemoveBlankLines(Globals.hwndEdit, false, false);
        break;


    case IDM_EDIT_UNITEDUPLICATELINES:
        EditUniteDuplicateLines(Globals.hwndEdit, false, false);
        break;

    case IDM_EDIT_REMOVEDUPLICATELINES:
        EditUniteDuplicateLines(Globals.hwndEdit, false, true);
        break;


    case IDM_EDIT_CLEAR_MARKER:
        EditBookmarkToggle(Globals.hwndEdit, Sci_GetCurrentLineNumber(), 0);
        break;


    case IDM_EDIT_CUT_MARKED:
        EditFocusMarkedLinesCmd(Globals.hwndEdit, true, true);
        break;


    case IDM_EDIT_COPY_MARKED:
        EditFocusMarkedLinesCmd(Globals.hwndEdit, true, false);
        break;


    case IDM_EDIT_DELETE_MARKED:
        EditFocusMarkedLinesCmd(Globals.hwndEdit, false, true);
        break;


    case IDM_EDIT_MODIFYLINES: {
        static ENCLOSESELDATA data = {};
        if (EditModifyLinesDlg(hwnd, &data)) {
            EditModifyLines(&data);
        }
    }
    break;


    case IDM_EDIT_ALIGN:
        if (EditAlignDlg(hwnd,&s_iAlignMode)) {
            EditAlignText(s_iAlignMode);
        }
        break;


    case IDM_EDIT_SORTLINES:
        if (EditSortDlg(hwnd,&s_iSortOptions)) {
            EditSortLines(Globals.hwndEdit, s_iSortOptions);
        }
        break;


    case IDM_EDIT_COLUMNWRAP: {
        UINT uWrpCol = Globals.iWrapCol;
        if (ColumnWrapDlg(hwnd, IDD_MUI_COLUMNWRAP, &uWrpCol)) {
            Globals.iWrapCol = ClampAnyBounds<int>(static_cast<int>(uWrpCol), SciCall_GetTabWidth(), LONG_LINES_MARKER_LIMIT);
            EditWrapToColumnEx(Globals.hwndEdit, Globals.iWrapCol);
        }
    }
    break;


    case IDM_EDIT_SPLITLINES:
        EditSplitLines(Globals.hwndEdit);
        break;


    case IDM_EDIT_JOINLINES:
        EditJoinLinesEx(false, true);
        break;

    case IDM_EDIT_JOINLN_NOSP:
        EditJoinLinesEx(false, false);
        break;

    case IDM_EDIT_JOINLINES_PARA:
        EditJoinLinesEx(true, true);
        break;


    case IDM_EDIT_CONVERTUPPERCASE:
        SciCall_UpperCase();
        break;


    case IDM_EDIT_CONVERTLOWERCASE:
        SciCall_LowerCase();
        break;


    case IDM_EDIT_INVERTCASE:
        EditInvertCase(Globals.hwndEdit);
        break;


    case IDM_EDIT_TITLECASE:
        EditTitleCase(Globals.hwndEdit);
        break;


    case IDM_EDIT_SENTENCECASE:
        EditSentenceCase(Globals.hwndEdit);
        break;


    case CMD_CTX_UPPERCASE:
        if (SciCall_IsSelectionEmpty() && (s_iCtxMenuClickPos >= 0)) {
            EditSelectWordAtPos(s_iCtxMenuClickPos, false);
        }
        SciCall_UpperCase();
        s_iCtxMenuClickPos = -1;
        break;

    case CMD_CTX_LOWERCASE:
        if (SciCall_IsSelectionEmpty() && (s_iCtxMenuClickPos >= 0)) {
            EditSelectWordAtPos(s_iCtxMenuClickPos, false);
        }
        SciCall_LowerCase();
        s_iCtxMenuClickPos = -1;
        break;

    case CMD_CTX_INVERTCASE:
        if (SciCall_IsSelectionEmpty() && (s_iCtxMenuClickPos >= 0)) {
            EditSelectWordAtPos(s_iCtxMenuClickPos, false);
        }
        EditInvertCase(Globals.hwndEdit);
        s_iCtxMenuClickPos = -1;
        break;

    case CMD_CTX_TITLECASE:
        if (SciCall_IsSelectionEmpty() && (s_iCtxMenuClickPos >= 0)) {
            EditSelectWordAtPos(s_iCtxMenuClickPos, false);
        }
        EditTitleCase(Globals.hwndEdit);
        s_iCtxMenuClickPos = -1;
        break;

    case CMD_CTX_SENTENCECASE:
        if (SciCall_IsSelectionEmpty() && (s_iCtxMenuClickPos >= 0)) {
            EditSelectWordAtPos(s_iCtxMenuClickPos, false);
        }
        EditSentenceCase(Globals.hwndEdit);
        s_iCtxMenuClickPos = -1;
        break;


    case IDM_EDIT_CONVERTTABS:
        EditTabsToSpaces(Globals.fvCurFile.iTabWidth, false);
        break;


    case IDM_EDIT_CONVERTSPACES:
        EditSpacesToTabs(Globals.fvCurFile.iTabWidth, false);
        break;


    case IDM_EDIT_CONVERTTABS2:
        EditTabsToSpaces(Globals.fvCurFile.iTabWidth, true);
        break;


    case IDM_EDIT_CONVERTSPACES2:
        EditSpacesToTabs(Globals.fvCurFile.iTabWidth, true);
        break;


    case IDM_EDIT_INSERT_TAG: {
        static ENCLOSESELDATA data = {};
        UINT repeat = 1;
        if (EditInsertTagDlg(hwnd, &data, &repeat)) {
            while (repeat > 0) {
                EditEncloseSelection(data.pwsz1, data.pwsz2);
                --repeat;
            }
        }
    }
    break;


    case IDM_EDIT_INSERT_ENCODING: {
        cpi_enc_t const iEncoding = Encoding_GetCurrent();
        char chEncStrg[128] = { '\0' };
        WideCharToMultiByteEx(Encoding_SciCP, 0, Encoding_GetLabel(iEncoding), -1, chEncStrg, COUNTOF(chEncStrg), nullptr, nullptr);
        EditReplaceSelection(chEncStrg, false);
    }
    break;


    case IDM_EDIT_INSERT_SHORTDATE:
    case IDM_EDIT_INSERT_LONGDATE:
        EditInsertDateTimeStrg((iLoWParam == IDM_EDIT_INSERT_SHORTDATE), false);
        break;


    case IDM_EDIT_INSERT_FILENAME:
    case IDM_EDIT_INSERT_DIRNAME:
    case IDM_EDIT_INSERT_PATHNAME: {
        if (!Paths.CurrentFile.empty()) {
            if (iLoWParam == IDM_EDIT_INSERT_FILENAME) {
                LPCWSTR const filename = Path_FindFileNamePath(Paths.CurrentFile.c_str());
                SetClipboardText(hwnd, filename, StringCchLenW(filename, 0));
            }
            else if (iLoWParam == IDM_EDIT_INSERT_DIRNAME) {
                _CopyCurrentDirectory(hwnd);
            } else {
                SetClipboardText(hwnd, Paths.CurrentFile.c_str(), Paths.CurrentFile.length());
            }
        } else {
            WCHAR tchUntitled[64];
            GetLngString(IDS_MUI_UNTITLED, tchUntitled, COUNTOF(tchUntitled));
            SetClipboardText(hwnd, tchUntitled, StringCchLenW(tchUntitled, 0));
        }
    }
    break;


    case IDM_EDIT_INSERT_GUID: {
        GUID guid;
        if (SUCCEEDED(CoCreateGuid(&guid))) {
            WCHAR wchBuf[128] = { L'\0' };
            if (StringFromGUID2(guid, wchBuf, COUNTOF(wchBuf))) {
                StrTrim(wchBuf, L"{}");
                SetClipboardText(hwnd, wchBuf, StringCchLenW(wchBuf, 0));
                //char chGuidBuffer[128] = { '\0' };
                //if (WideCharToMultiByte(Encoding_SciCP, 0, wchBuf, -1, chGuidBuffer, (int)COUNTOF(chGuidBuffer), NULL, NULL)) {
                //    EditReplaceSelection(chGuidBuffer, false);
                //}
            }
        }
    }
    break;


    case IDM_EDIT_OPEN_CONTAINING_FOLDER_SEL:
        EditOpenContainingFolderFromSelection();
        break;


    case IDM_EDIT_OPEN_FILE_FROM_SEL:
        EditOpenFileFromSelection(hwnd);
        break;


    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleEditTextTransform() - Handler for MsgCommand()
//
static bool _HandleEditTextTransform(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_EDIT_LINECOMMENT:
    case IDM_EDIT_LINECOMMENT_ADD:
    case IDM_EDIT_LINECOMMENT_REMOVE: {
        WCHAR comment[8] = { L'\0' };
        bool const bAtStart = Lexer_GetLineCommentStrg(comment, COUNTOF(comment));
        if (StrIsNotEmpty(comment)) {
            switch (iLoWParam) {
            case IDM_EDIT_LINECOMMENT_ADD:
                EditToggleLineCommentsSimple(comment, bAtStart, LnCmtMode_t::LNC_ADD);
                break;
            case IDM_EDIT_LINECOMMENT_REMOVE:
                EditToggleLineCommentsSimple(comment, bAtStart, LnCmtMode_t::LNC_REMOVE);
                break;
            default:
                EditToggleLineCommentsSimple(comment, bAtStart, LnCmtMode_t::LNC_TOGGLE);
                break;
            }
        }
    }
    break;


    case IDM_EDIT_LINECOMMENT_BLOCKEDIT: {
        WCHAR comment[8] = { L'\0' };
        bool const bAtStart = Lexer_GetLineCommentStrg(comment, COUNTOF(comment));
        if (StrIsNotEmpty(comment)) {
            EditToggleLineCommentsExtended(comment, bAtStart);
        }
    }
    break;


    case IDM_EDIT_STREAMCOMMENT: {
        static ENCLOSESELDATA data = {};
        Lexer_GetStreamCommentStrgs(data.pwsz1, data.pwsz2, ENCLDATA_SIZE);
        if (StrIsNotEmpty(data.pwsz1)) {
            EditEncloseSelection(data.pwsz1, data.pwsz2);
        }
    }
    break;


    case IDM_EDIT_URLENCODE: {
        EditURLEncode(false);
    }
    break;

    case IDM_EDIT_URLDECODE: {
        EditURLDecode(false);
    } 
    break;


    case IDM_EDIT_BASE64ENCODE: {
        EditBase64Code(Globals.hwndEdit, true, Encoding_GetCurrent());
    }
    break;

    case IDM_EDIT_BASE64DECODE: {
        EditBase64Code(Globals.hwndEdit, false, Encoding_GetCurrent());
    }
    break;

    case IDM_EDIT_B64DECODESEL: {
        cpi_enc_t iEncoding = Encoding_GetCurrent();
        if (!SelectEncodingDlg(hwnd, &iEncoding, false)) {
            break; // no selection
        }
        EditBase64Code(Globals.hwndEdit, false, iEncoding);
    }
    break;


    case IDM_EDIT_URL2PATH: {
        EditURLEncode(true);
    }
    break;

    case IDM_EDIT_PATH2URL: {
        EditURLDecode(true);
    }
    break;


    case IDM_EDIT_INVERTBACKSLASH: {
        EditReplaceAllChr(L'\\', L'/');
    } break;

    case IDM_EDIT_INVERTSLASH: {
        EditReplaceAllChr(L'/', L'\\');
    }
    break;


    case IDM_EDIT_ESCAPECCHARS: {
        EditEscapeCChars(Globals.hwndEdit);
    }
    break;


    case IDM_EDIT_UNESCAPECCHARS: {
        EditUnescapeCChars(Globals.hwndEdit);
    }
    break;


    case IDM_EDIT_CHAR2HEX:
        EditChar2Hex(Globals.hwndEdit);
        break;


    case IDM_EDIT_HEX2CHAR:
        EditHex2Char(Globals.hwndEdit);
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleEditFind() - Handler for MsgCommand()
//
static bool _HandleEditFind(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_EDIT_FINDMATCHINGBRACE:
        EditFindMatchingBrace();
        break;


    case IDM_EDIT_SELTOMATCHINGBRACE:
        EditSelectToMatchingBrace();
        break;


    // Main Bookmark Functions
    case BME_EDIT_BOOKMARKNEXT:
        EditBookmarkNext(Globals.hwndEdit, Sci_GetCurrentLineNumber());
        break;


    case BME_EDIT_BOOKMARKPREV:
        EditBookmarkPrevious(Globals.hwndEdit, Sci_GetCurrentLineNumber());
        break;


    case BME_EDIT_BOOKMARKTOGGLE:
        EditBookmarkToggle(Globals.hwndEdit, Sci_GetCurrentLineNumber(), 0);
        break;


    case BME_EDIT_BOOKMARKCLEAR:
        EditClearAllBookMarks(Globals.hwndEdit);
        break;


    case IDM_EDIT_FIND:
    case IDM_EDIT_REPLACE:
        FindReplaceShowDialog(iLoWParam == IDM_EDIT_REPLACE);
        break;


    case IDM_EDIT_FINDNEXT:
    case IDM_EDIT_FINDPREV:
    case IDM_EDIT_REPLACENEXT:
    case IDM_EDIT_SELTONEXT:
    case IDM_EDIT_SELTOPREV: {

        if (Sci_IsDocEmpty()) {
            break;
        }

        if (Sci_IsMultiSelection()) {
            switch (iLoWParam) {
            case IDM_EDIT_SELTONEXT: {
                SciCall_RotateSelection();
                Sci_ScrollSelectionToView();
            }
            break;

            case IDM_EDIT_SELTOPREV: {
                DocPosU const iMain = SciCall_GetMainSelection();
                if (iMain > 0) {
                    SciCall_SetMainSelection(iMain - 1);
                } else {
                    DocPosU const iNewMain = SciCall_GetSelections() - 1;
                    SciCall_SetMainSelection(iNewMain);
                }
                Sci_ScrollSelectionToView();
            }
            break;

            default:
                break;
            }
            break; // done
        }

        LPEDITFINDREPLACE lpefr = FindReplacePrepare();
        if (!lpefr) {
            break;
        }

        if (IsFindPatternEmpty() && !lpefr->chFindPattern.empty()) {
            if (iLoWParam != IDM_EDIT_REPLACENEXT) {
                SendWMCommand(hwnd, IDM_EDIT_FIND);
            } else {
                SendWMCommand(hwnd, IDM_EDIT_REPLACE);
            }
        } else {

            switch (iLoWParam) {

            case IDM_EDIT_FINDNEXT:
                EditFindNext(Globals.hwndEdit, lpefr, false, false, true);
                break;

            case IDM_EDIT_FINDPREV:
                EditFindPrev(Globals.hwndEdit, lpefr, false, false, true);
                break;

            case IDM_EDIT_REPLACENEXT:
                if (Globals.bReplaceInitialized) {
                    EditReplace(Globals.hwndEdit, lpefr);
                } else {
                    SendWMCommand(hwnd, IDM_EDIT_REPLACE);
                }
                break;

            case IDM_EDIT_SELTONEXT:
            case IDM_EDIT_SELTOPREV:
                if (IsFindPatternEmpty()) {
                    lpefr = FindReplaceUseSelection();
                }
                if (lpefr) {
                    if (iLoWParam == IDM_EDIT_SELTONEXT) {
                        EditFindNext(Globals.hwndEdit, lpefr, true, false, false);
                    } else {
                        EditFindPrev(Globals.hwndEdit, lpefr, true, false, false);
                    }
                }
                break;
            }
        }
    }
    break;


    case CMD_FINDNEXTSEL:
    case CMD_FINDPREVSEL:
    case IDM_EDIT_SAVEFIND: {
        LPEDITFINDREPLACE const lpefr = FindReplaceUseSelection();
        if (lpefr) {
            MRU_Add(Globals.pMRUfind, GetFindPattern().c_str(), 0, -1, -1, nullptr);
            lpefr->fuFlags &= (~(SCFIND_REGEXP | SCFIND_POSIX));
            lpefr->bTransformBS = false;
            lpefr->bWildcardSearch = false;

            switch (iLoWParam) {

            case IDM_EDIT_SAVEFIND:
                break;

            case CMD_FINDNEXTSEL:
                EditFindNext(Globals.hwndEdit, lpefr, false, false, false);
                break;

            case CMD_FINDPREVSEL:
                EditFindPrev(Globals.hwndEdit, lpefr, false, false, false);
                break;
            }
        }
    }
    break;


    case IDM_EDIT_COMPLETEWORD:
        EditAutoCompleteWord(Globals.hwndEdit, true);
        break;


    case IDM_EDIT_GOTOLINE:
        EditLinenumDlg(Globals.hwndEdit);
        break;



    default:
        return false;
    }
    return true;
}


DWORD _SetDefaultDirectoryFromFile(std::wstring& target, LPCWSTR source)
{
    if (!source || !*source) { return ERROR_INVALID_DATA; }
    std::wstring value(Path_DirectoryViewText(source));
    target.swap(value);
    return ERROR_SUCCESS;
}

//=============================================================================
//
//  _HandleViewAndSettingsCommands() - Handler for MsgCommand()
//
static bool _HandleViewAndSettingsCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_VIEW_SCHEME:
        Style_SelectLexerDlg(Globals.hwndEdit);
        break;


    case IDM_VIEW_USE2NDDEFAULT:
        Style_ToggleUse2ndDefault(Globals.hwndEdit);
        break;


    case IDM_VIEW_SCHEMECONFIG:
        if (!IsWindow(Globals.hwndDlgCustomizeSchemes)) {
            Globals.hwndDlgCustomizeSchemes = Style_CustomizeSchemesDlg(Globals.hwndEdit);
        } else {
            SetForegroundWindow(Globals.hwndDlgCustomizeSchemes);
        }
        SendWMCommand(Globals.hwndDlgCustomizeSchemes, IDC_SETCURLEXERTV);
        break;


    case IDM_VIEW_FONT:
    case IDM_VIEW_CURRENTSCHEME:
        if (!IsWindow(Globals.hwndDlgCustomizeSchemes)) {
            Style_SetDefaultFont(Globals.hwndEdit, (iLoWParam == IDM_VIEW_FONT));
        }
        UpdateMargins(true);
        break;


    case IDM_VIEW_VIEWONLY:
        Settings.DocViewOnlyMode = !(Settings.DocViewOnlyMode || Flags.bDocViewOnlyFromFileAttr);
        Flags.bDocViewOnlyFromFileAttr = false;
        UpdateDocumentReadOnlyState();
        UpdateToolbar();
        UpdateTitlebar(hwnd);
        break;


    case IDM_VIEW_WORDWRAP:
        Globals.fvCurFile.bWordWrap = Settings.WordWrap = !Settings.WordWrap;
        _SetWrapIndentMode();
        SciCall_ScrollVertical(Sci_GetCurrentLineNumber(), 0);
        UpdateToolbar();
        break;


    case IDM_SET_WORDWRAPSETTINGS:
        if (WordWrapSettingsDlg(hwnd,IDD_MUI_WORDWRAP, &Settings.WordWrapIndent)) {
            _SetWrapIndentMode();
            _SetWrapVisualFlags(Globals.hwndEdit);
            UpdateToolbar();
        }
        break;


    case IDM_VIEW_WORDWRAPSYMBOLS:
        Settings.ShowWordWrapSymbols = !Settings.ShowWordWrapSymbols;
        _SetWrapVisualFlags(Globals.hwndEdit);
        UpdateToolbar();
        break;


    case IDM_VIEW_LONGLINEMARKER: {
        Settings.MarkLongLines = !Settings.MarkLongLines;
        size_t cnt = 0;
        int    edgeColumns[EDGELINE_NUM_LIMIT] = {};
        if (Settings.MarkLongLines) {
            cnt = ReadVectorFromString(Globals.fvCurFile.wchMultiEdgeLines, edgeColumns, COUNTOF(edgeColumns), 0, LONG_LINES_MARKER_LIMIT, 0, true);
        }
        Style_SetMultiEdgeLine(edgeColumns, cnt);
    }
    break;


    case IDM_SET_LONGLINESETTINGS: {
        int iLongLinesLimit = Defaults.LongLinesLimit;

        if (LongLineSettingsDlg(hwnd, IDD_MUI_LONGLINES, Globals.fvCurFile.wchMultiEdgeLines)) {

            int          edgeColumns[EDGELINE_NUM_LIMIT];
            size_t const cnt = ReadVectorFromString(Globals.fvCurFile.wchMultiEdgeLines, edgeColumns, COUNTOF(edgeColumns), 0, LONG_LINES_MARKER_LIMIT, 0, true);

            if (cnt == 0) {
                Settings.MarkLongLines = false;
            } else if (cnt == 1) {
                iLongLinesLimit = edgeColumns[0];
                Settings.MarkLongLines = true;
                //~Settings.LongLineMode = EDGE_LINE|EDGE_BACKGROUND; // set by Dlg
            } else {
                iLongLinesLimit = edgeColumns[cnt - 1];
                Settings.MarkLongLines = true;
                Settings.LongLineMode = EDGE_MULTILINE;
            }
            Globals.iWrapCol = iLongLinesLimit;
            Settings.LongLinesLimit = iLongLinesLimit;

            // new multi-edge lines setting
            WCHAR col[32];
            Settings.MultiEdgeLines[0] = L'\0';
            for (size_t i = 0; i < cnt; ++i) {
                StringCchPrintf(col, COUNTOF(col), ((i == 0) ? L"%i" : L" %i"), edgeColumns[i]);
                StringCchCat(Settings.MultiEdgeLines, COUNTOF(Settings.MultiEdgeLines), col);
            }
            // make current too
            StringCchCopy(Globals.fvCurFile.wchMultiEdgeLines, COUNTOF(Globals.fvCurFile.wchMultiEdgeLines), Settings.MultiEdgeLines);

            Style_SetMultiEdgeLine(edgeColumns, cnt);
        }
    }
    break;


    case IDS_USE_LOCALE_DATEFMT:
        Settings.PreferredLocale4DateFmt = !Settings.PreferredLocale4DateFmt;
        break;


    case IDM_SET_TABSASSPACES: {
        Settings.TabsAsSpaces = !Settings.TabsAsSpaces;
        Globals.fvCurFile.bTabsAsSpaces = Settings.TabsAsSpaces;
        SciCall_SetUseTabs(!Globals.fvCurFile.bTabsAsSpaces);
    }
    break;


    case IDM_SET_TABSETTINGS:
        if (TabSettingsDlg(hwnd,IDD_MUI_TABSETTINGS,nullptr)) {
            SciCall_SetUseTabs(!Globals.fvCurFile.bTabsAsSpaces);
            SciCall_SetTabIndents(Globals.fvCurFile.bTabIndents);
            SciCall_SetBackSpaceUnIndents(Settings.BackspaceUnindents);
            SciCall_SetTabWidth(Globals.fvCurFile.iTabWidth);
            SciCall_SetIndent(Globals.fvCurFile.iIndentWidth);
            if (SciCall_GetWrapIndentMode() == SC_WRAPINDENT_FIXED) {
                _SetWrapStartIndent();
            }
        }
        break;


    case IDM_VIEW_SHOWINDENTGUIDES:
        Settings.ShowIndentGuides = !Settings.ShowIndentGuides;
        Style_SetIndentGuides(Globals.hwndEdit,Settings.ShowIndentGuides);
        break;


    case IDM_SET_AUTOINDENTTEXT:
        Settings.AutoIndent = !Settings.AutoIndent;
        break;


    case IDM_SET_MULTIPLE_SELECTION:
        Settings.MultipleSelection = !Settings.MultipleSelection;
        SciCall_SetMultipleSelection(Settings.MultipleSelection);
        break;


    case IDM_SET_DEFAULTDIR:
        if (IsCmdEnabled(hwnd, IDM_SET_DEFAULTDIR)) {
            DWORD const error = _SetDefaultDirectoryFromFile(Settings.DefaultDirectoryOverride, Paths.CurrentFile.c_str());
            if (error != ERROR_SUCCESS) { InfoBoxLastError(L"DefaultDirectoryOverride", error); }
        }
        break;


    case IDM_SET_DEFAULTDIR_RESET:
        if (IsCmdEnabled(hwnd, IDM_SET_DEFAULTDIR_RESET)) {
            Settings.DefaultDirectoryOverride.clear();
        }
        break;


    case IDM_VIEW_LINENUMBERS:
        Settings.ShowLineNumbers = !Settings.ShowLineNumbers;
        UpdateMargins(true);
        break;


    case IDM_VIEW_BOOKMARK_MARGIN:
        Settings.ShowBookmarkMargin = !Settings.ShowBookmarkMargin;
        UpdateMargins(true);
        break;

    case IDM_SET_AUTOCOMPLETEWORDS:
        Settings.AutoCompleteWords = !Settings.AutoCompleteWords;
        SciCall_AutoCCancel();
        break;

    case IDM_SET_AUTOCLEXKEYWORDS:
        Settings.AutoCLexerKeyWords = !Settings.AutoCLexerKeyWords;
        SciCall_AutoCCancel();
        break;

    case IDM_SET_ALTERNATE_WORD_SEPS:
        Settings.AccelWordNavigation = !Settings.AccelWordNavigation;
        EditReducedWordSeparatorSet(Globals.hwndEdit, Settings.AccelWordNavigation);
        MarkAllOccurrences(-1, true);
        break;

    case IDM_VIEW_MARKOCCUR_ONOFF:
        Settings.MarkOccurrences = !Settings.MarkOccurrences;
        if (!Settings.MarkOccurrences && FocusedView.HideNonMatchedLines) {
            EditToggleView(Globals.hwndEdit);
        }
        if (IsMarkOccurrencesEnabled()) {
            MarkAllOccurrences(_MQ_FAST, true);
        } else {
            EditClearAllOccurrenceMarkers(Globals.hwndEdit);
        }
        UpdateToolbar();
        break;

    case IDM_VIEW_MARKOCCUR_BOOKMARKS:
        Settings.MarkOccurrencesBookmark = !Settings.MarkOccurrencesBookmark;
        SciCall_MarkerDefine(MARKER_NP3_OCCURRENCE, Settings.MarkOccurrencesBookmark ? SC_MARK_ARROWS : SC_MARK_BACKGROUND);
        break;

    case IDM_VIEW_MARKOCCUR_VISIBLE:
        Settings.MarkOccurrencesMatchVisible = !Settings.MarkOccurrencesMatchVisible;
        MarkAllOccurrences(_MQ_FAST, true);
        break;

    case IDM_VIEW_TOGGLE_VIEW:
        if (FocusedView.HideNonMatchedLines) {
            EditToggleView(Globals.hwndEdit);
            MarkAllOccurrences(_MQ_FAST, true);
        } else {
            EditToggleView(Globals.hwndEdit);
        }
        CheckCmd(GetMenu(hwnd), IDM_VIEW_TOGGLE_VIEW, FocusedView.HideNonMatchedLines);
        UpdateToolbar();
        break;

    case IDM_VIEW_FV_FOLD:
    case IDM_VIEW_FV_BOOKMARK:
    case IDM_VIEW_FV_HIGHLIGHT:
    case IDM_VIEW_FV_BKMRKFOLD:
    case IDM_VIEW_FV_HIGHLGFOLD: {
        int newSetting = Settings.FocusViewMarkerMode;
        switch (iLoWParam) {
        case IDM_VIEW_FV_FOLD:
            newSetting = (FVMM_FOLD);
            break;
        case IDM_VIEW_FV_BOOKMARK:
            newSetting = (FVMM_MARGIN);
            break;
        case IDM_VIEW_FV_HIGHLIGHT:
            newSetting = (FVMM_LN_BACKGR);
            break;
        case IDM_VIEW_FV_BKMRKFOLD:
            newSetting = (FVMM_MARGIN | FVMM_FOLD);
            break;
        case IDM_VIEW_FV_HIGHLGFOLD:
            newSetting = (FVMM_LN_BACKGR | FVMM_FOLD);
            break;
        }
        if (newSetting != Settings.FocusViewMarkerMode) {
            if (FocusedView.HideNonMatchedLines) {
                if ((newSetting & FVMM_FOLD) != (Settings.FocusViewMarkerMode & FVMM_FOLD)) {
                    EditToggleView(Globals.hwndEdit);
                }
            }
            for (int m = MARKER_NP3_1; m < MARKER_NP3_BOOKMARK; ++m) {
                SciCall_MarkerDefine(m, (newSetting & FVMM_LN_BACKGR) ? SC_MARK_BACKGROUND : SC_MARK_BOOKMARK);
            }
            Settings.FocusViewMarkerMode = newSetting;
        }
    }
    break;

    case IDM_VIEW_MARKOCCUR_CASE:
        Settings.MarkOccurrencesMatchCase = !Settings.MarkOccurrencesMatchCase;
        MarkAllOccurrences(-1, true);
        break;

    case IDM_VIEW_MARKOCCUR_WNONE:
        Settings.MarkOccurrencesMatchWholeWords = false;
        Settings.MarkOccurrencesCurrentWord = false;
        MarkAllOccurrences(-1, true);
        break;

    case IDM_VIEW_MARKOCCUR_WORD:
        Settings.MarkOccurrencesMatchWholeWords = true;
        Settings.MarkOccurrencesCurrentWord = false;
        MarkAllOccurrences(-1, true);
        break;

    case IDM_VIEW_MARKOCCUR_CURRENT:
        Settings.MarkOccurrencesMatchWholeWords = false;
        Settings.MarkOccurrencesCurrentWord = true;
        MarkAllOccurrences(-1, true);
        break;

    case IDM_VIEW_FOLDING:
        Settings.ShowCodeFolding = !Settings.ShowCodeFolding;
        FocusedView.ShowCodeFolding = Settings.ShowCodeFolding;
        Style_UpdateFoldingMargin(Globals.hwndEdit, FocusedView.ShowCodeFolding);
        if (!FocusedView.ShowCodeFolding) {
            EditToggleFolds(FOLD_ACTION::EXPAND, true);
        }
        break;


    case IDM_VIEW_TOGGLEFOLDS:
        EditToggleFolds(FOLD_ACTION::SNIFF, SciCall_IsSelectionEmpty());
        break;

    case IDM_VIEW_TOGGLE_CURRENT_FOLD:
        EditToggleFolds(FOLD_ACTION::SNIFF, false);
        break;

    case IDM_VIEW_SHOWBLANKS:
        Settings.ViewWhiteSpace = !Settings.ViewWhiteSpace;
        SciCall_SetViewWS(Settings.ViewWhiteSpace ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
        break;

    case IDM_VIEW_SHOWEOLS:
        Settings.ViewEOLs = !Settings.ViewEOLs;
        SciCall_SetViewEOL(Settings.ViewEOLs);
        break;

    case IDM_VIEW_NONPRINTINGCHARS:
        Settings.ViewNonPrintingChars = !Settings.ViewNonPrintingChars;
        Style_SetNonPrintCharRepresentations(Globals.hwndEdit);
        Sci_InvalidateStyleRedraw();
        break;

    case IDM_VIEW_MATCHBRACES:
        Settings.MatchBraces = !Settings.MatchBraces;
        if (Settings.MatchBraces) {
            EditMatchBrace(Globals.hwndEdit);
        } else {
            SciCall_BraceHighLight(INVALID_POSITION, INVALID_POSITION);
        }
        break;

    case IDM_SET_AUTOCLOSETAGS:
        Settings.AutoCloseTags = !Settings.AutoCloseTags;
        break;

    case IDM_SET_AUTOCLOSEQUOTES:
        Settings.AutoCloseQuotes = !Settings.AutoCloseQuotes;
        break;

    case IDM_SET_AUTOCLOSEBRACKETS:
        Settings.AutoCloseBrackets = !Settings.AutoCloseBrackets;
        break;

    case IDM_VIEW_TOGGLE_HILITCURLN:
    case IDM_VIEW_HILITCURLN_NONE:
    case IDM_VIEW_HILITCURLN_BACK:
    case IDM_VIEW_HILITCURLN_FRAME: {
        int const set = iLoWParam - IDM_VIEW_HILITCURLN_NONE;
        Settings.HighlightCurrentLine = (set >= 0) ? set : ((Settings.HighlightCurrentLine + 1) % 3);
        Style_HighlightCurrentLine(Globals.hwndEdit, Settings.HighlightCurrentLine);
    }
    break;

    case IDM_VIEW_CHGHIST_NONE:
    case IDM_VIEW_CHGHIST_MARGIN:
    case IDM_VIEW_CHGHIST_DOCTXT:
    case IDM_VIEW_CHGHIST_ALL: {
        int const set = iLoWParam - IDM_VIEW_CHGHIST_NONE;
        switch (set) {
        case 0: 
            Settings.ChangeHistoryMode = SC_CHANGE_HISTORY_DISABLED;
            break;
        case 1:
            Settings.ChangeHistoryMode = SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_MARKERS;
            break;
        case 2: 
            Settings.ChangeHistoryMode = SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_INDICATORS;
            break;
        case 3: 
            Settings.ChangeHistoryMode = SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_INDICATORS | SC_CHANGE_HISTORY_MARKERS;
            break;
        default:
            break;
        }
        _ApplyChangeHistoryMode();
        break;
    } 
    break;

    case IDM_VIEW_CHGHIST_TOGGLE_MARGIN:
        if (Settings.ChangeHistoryMode & SC_CHANGE_HISTORY_MARKERS) {
            Settings.ChangeHistoryMode &= ~SC_CHANGE_HISTORY_MARKERS;
            if (!(Settings.ChangeHistoryMode & SC_CHANGE_HISTORY_INDICATORS)) {
                Settings.ChangeHistoryMode = SC_CHANGE_HISTORY_DISABLED;
            }
        }
        else {
            Settings.ChangeHistoryMode |= (SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_MARKERS);
        }
        _ApplyChangeHistoryMode();
        break;

    case IDM_VIEW_CHGHIST_CLEAR_UNDOREDO:
        if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, Constants.SuppressKey.AllowClearUndoHistory, IDS_MUI_ASK_CLEAR_UNDO))) {
            UndoRedoReset();
            UpdateToolbar();
            UpdateMargins(true);
        }
        break;

    case IDM_VIEW_HYPERLINKHOTSPOTS:
        Settings.HyperlinkHotspot = !Settings.HyperlinkHotspot;
        EditUpdateVisibleIndicators();
        ResetMouseDWellTime();
        break;

    case IDM_VIEW_SHOW_HYPLNK_CALLTIP:
        Settings.ShowHypLnkToolTip = !Settings.ShowHypLnkToolTip;
        ResetMouseDWellTime();
        break;

    case IDM_VIEW_COLORDEFHOTSPOTS:
    case IDM_VIEW_COLOR_ARGB:
    case IDM_VIEW_COLOR_RGBA:
    case IDM_VIEW_COLOR_BGRA: {
        Settings.ColorDefHotspot = iLoWParam - IDM_VIEW_COLORDEFHOTSPOTS;
        EditUpdateVisibleIndicators();
        ResetMouseDWellTime();
    }
    break;

    case IDM_VIEW_UNICODE_POINTS:
        Settings.HighlightUnicodePoints = !Settings.HighlightUnicodePoints;
        EditUpdateVisibleIndicators();
        ResetMouseDWellTime();
        break;

    case IDM_VIEW_ZOOMIN: {
        NP3_ZoomIn();
        ShowZoomCallTip();
    }
    break;

    case IDM_VIEW_ZOOMOUT: {
        NP3_ZoomOut();
        ShowZoomCallTip();
    }
    break;

    case IDM_VIEW_RESETZOOM: {
        NP3_ApplyZoom(NP3_DEFAULT_ZOOM);
        ShowZoomCallTip();
    }
    break;

    case IDM_VIEW_CHASING_DOCTAIL: {

        // Mutually exclusive with Clipboard Monitoring: refuse to enable Tail
        // while the pasteboard is active. Disabling Tail is still allowed
        // (although with the mutex in place, Tail can never be ON in that
        // state — belt-and-braces).
        if (s_flagPasteBoard && !FileWatching.MonitoringLog) {
            break;
        }

        InstallFileWatching(false);

        static DocPos _lastCaretPos = -1;
        if (_lastCaretPos == -1) {
            _lastCaretPos = SciCall_GetCurrentPos();
        }

        FileWatching.MonitoringLog = !FileWatching.MonitoringLog; // toggle

        if (FileWatching.MonitoringLog) {
            SetForegroundWindow(hwnd);
            _lastCaretPos = SciCall_GetCurrentPos();
            FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_AUTORELOAD;
            SciCall_SetEndAtLastLine(false); // false(!)
            FileRevert(true);
        }
        else {
            KillTimer(hwnd, ID_LOGROTATETIMER); // cancel any pending log rotation retry
            FileWatching.LogRotateRetryCount = 0;
            FileWatching.FileWatchingMode = Settings.FileWatchingMode;
            SciCall_SetEndAtLastLine(!Settings.ScrollPastEOF);
            SciCall_GotoPos(_lastCaretPos);
        }

        UpdateDocumentReadOnlyState();
        UpdateTitlebar(hwnd);
        InstallFileWatching(true);

        CheckCmd(GetMenu(Globals.hwndMain), IDM_VIEW_CHASING_DOCTAIL, FileWatching.MonitoringLog);
    }
    break;

    case IDM_VIEW_SCROLLPASTEOF:
        Settings.ScrollPastEOF = !Settings.ScrollPastEOF;
        SciCall_SetEndAtLastLine(!Settings.ScrollPastEOF);
        break;

    case IDM_VIEW_TITLEBAR:
        Settings.ShowTitlebar = !Settings.ShowTitlebar;
        if (Settings.ShowTitlebar) {
            SetWindowLong(hwnd, GWL_STYLE, GetWindowLong(hwnd, GWL_STYLE) | WS_CAPTION);
            UpdateTitlebar(hwnd);
        }
        else {
            SetWindowLong(hwnd, GWL_STYLE, GetWindowLong(hwnd, GWL_STYLE) & ~WS_CAPTION);
        }
        UpdateUI(hwnd);      
        break;

    case IDM_VIEW_MENUBAR:
        Settings.ShowMenubar = !Settings.ShowMenubar;
        SetMenu(hwnd, (Settings.ShowMenubar ? Globals.hMainMenu : nullptr));
        DrawMenuBar(Globals.hwndMain);
        break;

    case IDM_VIEW_TOOLBAR:
        Settings.ShowToolbar = !Settings.ShowToolbar;
        ShowWindow(Globals.hwndRebar, (Settings.ShowToolbar ? SW_SHOWDEFAULT : SW_HIDE));
        UpdateUI(hwnd);
        break;

    case IDM_VIEW_CUSTOMIZETB:
        SendMessage(Globals.hwndToolbar,TB_CUSTOMIZE,0,0);
        UpdateUI(hwnd);
        break;

    case IDM_VIEW_TOGGLETB:
        Settings.ToolBarTheme = (Settings.ToolBarTheme + 1) % 3;
        CreateBars(hwnd, Globals.hInstance);
        UpdateUI(hwnd);
        break;

    case IDM_VIEW_LOADTHEMETB:
        if (SelectExternalToolBar(hwnd)) {
            CreateBars(hwnd, Globals.hInstance);
            UpdateUI(hwnd);
        }
        break;

    case IDM_VIEW_DPISCALETB:
        Settings.DpiScaleToolBar = !Settings.DpiScaleToolBar;
        SendMessage(hwnd, WM_THEMECHANGED, 0, 0);
        break;

    case IDM_VIEW_STATUSBAR:
        Settings.ShowStatusbar = !Settings.ShowStatusbar;
        ShowWindow(Globals.hwndStatus, (Settings.ShowStatusbar ? SW_SHOWDEFAULT : SW_HIDE));
        UpdateUI(hwnd);
        break;


    case IDM_VIEW_STICKYWINPOS:
        if (IsCmdEnabled(hwnd, IDM_VIEW_STICKYWINPOS)) {
            Flags.bStickyWindowPosition = !Flags.bStickyWindowPosition; // toggle

            if (Flags.bStickyWindowPosition) {
                InfoBoxLng(MB_OK, Constants.SuppressKey.MsgStickyWinPos, IDS_MUI_STICKYWINPOS);
            }

            if (OpenSettingsFile("IDM_VIEW_STICKYWINPOS")) {

                SaveWindowPositionSettings(!Flags.bStickyWindowPosition);

                if (Flags.bStickyWindowPosition != DefaultFlags.bStickyWindowPosition) {
                    if (Globals.bCanSaveIniFile) {
                        IniSectionSetBool(Constants.Settings2_Section, L"StickyWindowPosition", Flags.bStickyWindowPosition);
                    }
                }
                else {
                    IniSectionDelete(Constants.Settings2_Section, L"StickyWindowPosition", false);
                }
                CloseSettingsFile("IDM_VIEW_STICKYWINPOS", true);
            }
        }
        break;


    case IDM_SET_REUSEWINDOW:
        if (IsCmdEnabled(hwnd, IDM_SET_REUSEWINDOW)) {
            Flags.bReuseWindow = !Flags.bReuseWindow; // reverse
            if (Globals.bCanSaveIniFile) {
                if (Flags.bReuseWindow != DefaultFlags.bReuseWindow) {
                    IniFileSetBool(Paths.IniFile.c_str(), Constants.Settings2_Section, L"ReuseWindow", Flags.bReuseWindow);
                } else {
                    IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, L"ReuseWindow", false);
                }
            }
        }
        break;


    case IDM_SET_SINGLEFILEINSTANCE:
        if (IsCmdEnabled(hwnd, IDM_SET_SINGLEFILEINSTANCE)) {
            Flags.bSingleFileInstance = !Flags.bSingleFileInstance; // reverse
            if (Globals.bCanSaveIniFile) {
                if (Flags.bSingleFileInstance != DefaultFlags.bSingleFileInstance) {
                    IniFileSetBool(Paths.IniFile.c_str(), Constants.Settings2_Section, L"SingleFileInstance", Flags.bSingleFileInstance);
                } else {
                    IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, L"SingleFileInstance", false);
                }
            }
        }
        break;


    case IDM_SET_ALWAYSONTOP:
        if (Settings.AlwaysOnTop) {
            SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
            Settings.AlwaysOnTop = false;
        } else {
            SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);
            Settings.AlwaysOnTop = true;
        }
        UpdateToolbar();
        break;


    case IDM_SET_MINTOTRAY:
        Settings.MinimizeToTray = !Settings.MinimizeToTray;
        break;


    case IDM_SET_TRANSPARENT:
        Settings.TransparentMode = !Settings.TransparentMode;
        SetWindowTransparentMode(hwnd,Settings.TransparentMode, Settings2.OpacityLevel);
        break;


    case IDM_SET_RENDER_TECH_GDI:
    case IDM_SET_RENDER_TECH_D2D:
    case IDM_SET_RENDER_TECH_D2DRETAIN:
    case IDM_SET_RENDER_TECH_D2DDC: {
        int const prevRT = SciCall_GetTechnology();
        Settings.RenderingTechnology = (iLoWParam - IDM_SET_RENDER_TECH_GDI);
        if (prevRT != Settings.RenderingTechnology) {
            SciCall_SetTechnology(Settings.RenderingTechnology);
            Settings.RenderingTechnology = SciCall_GetTechnology(); // switched ?
        }
        int const prevBD = SciCall_GetBidirectional();
        if (prevBD != Settings.Bidirectional) {
            SciCall_SetBidirectional(Settings.Bidirectional);
            Settings.Bidirectional = SciCall_GetBidirectional(); // switched ?
        }
        if ((prevRT != Settings.RenderingTechnology) || (prevBD != Settings.Bidirectional)) {
            Style_ResetCurrentLexer(Globals.hwndEdit);
        }
    }
    break;

    case IDM_SET_RTL_LAYOUT_EDIT:
        Settings.EditLayoutRTL = !Settings.EditLayoutRTL;
        SetWindowLayoutRTL(Globals.hwndEdit, Settings.EditLayoutRTL);
        InvalidateStyleRedraw();
        break;

    case IDM_SET_RTL_LAYOUT_DLG:
        Settings.DialogsLayoutRTL = !Settings.DialogsLayoutRTL;
        SetWindowLayoutRTL(Globals.hwndMain, Settings.DialogsLayoutRTL);
        SetWindowLayoutRTL(Globals.hwndToolbar, Settings.DialogsLayoutRTL);
        SetWindowLayoutRTL(Globals.hwndRebar, Settings.DialogsLayoutRTL);
        SetWindowLayoutRTL(Globals.hwndStatus, Settings.DialogsLayoutRTL);
        break;

    case IDM_SET_BIDIRECTIONAL_NONE:
    case IDM_SET_BIDIRECTIONAL_L2R:
    case IDM_SET_BIDIRECTIONAL_R2L: {
        SciCall_SetBidirectional(iLoWParam - IDM_SET_BIDIRECTIONAL_NONE);
        Settings.Bidirectional = SciCall_GetBidirectional();
    }
    break;

    case IDM_VIEW_WIN_DARK_MODE: {

        if (!IsYesOkay(InfoBoxLng(MB_OKCANCEL | MB_ICONWARNING, Constants.SuppressKey.MsgResetScheme, IDS_MUI_WARN_STYLE_RESET))) {
           break;
        }

        Settings.WinThemeDarkMode = IsSettingDarkMode() ? WIN_DISPL_MODE::WINDSPMOD_LIGHT : WIN_DISPL_MODE::WINDSPMOD_DARK; // toggle non auto!
        SetDarkMode(IsSettingDarkMode());

        Style_DynamicThemesMenuCmd(IDM_THEMES_FACTORY_RESET);

        if (IsWindow(Globals.hwndDlgFindReplace)) {
            //~SendMessage(Globals.hwndDlgFindReplace, WM_THEMECHANGED, 0, 0); ~ (!) incomplete update
            bool const isReplDlg = !!GetDlgItem(Globals.hwndDlgFindReplace, IDC_REPLACE);
            PostWMCommand(hwnd, isReplDlg ? IDM_EDIT_FIND : IDM_EDIT_REPLACE); // swap
            PostWMCommand(hwnd, isReplDlg ? IDM_EDIT_REPLACE : IDM_EDIT_FIND); // restore
            PostMessage(hwnd, WM_SETFOCUS, 0, 0);
        }

        if (IsWindow(Globals.hwndDlgCustomizeSchemes)) {
            //~SendMessage(Globals.hwndDlgCustomizeSchemes, WM_CLOSE, 0, 0); ~ no need for restart
            //~PostWMCommand(hwnd, IDM_VIEW_SCHEMECONFIG);
            SendMessage(Globals.hwndDlgCustomizeSchemes, WM_THEMECHANGED, 0, 0);
            //PostMessage(Globals.hwndDlgCustomizeSchemes, WM_NCACTIVATE, FALSE, -1); // (!)
            //PostMessage(Globals.hwndDlgCustomizeSchemes, WM_NCACTIVATE, TRUE, 0);
            PostMessage(hwnd, WM_SETFOCUS, 0, 0);
        }

        PostMessage(hwnd, WM_THEMECHANGED, 0, 0);
    }
    break;

    case IDM_SET_MUTE_MESSAGEBEEP:
        Settings.MuteMessageBeep = !Settings.MuteMessageBeep;
        break;

    case IDM_SET_RESOLVE_UNC_PATHS:
        Settings.ResolveToUNCPaths = !Settings.ResolveToUNCPaths;
        break;

    case IDM_VIEW_SPLIT_UNDOTYPSEQ_LNBRK:
        Settings.SplitUndoTypingSeqOnLnBreak = !Settings.SplitUndoTypingSeqOnLnBreak;
        break;

    //case IDM_SET_INLINE_IME:
    //  Settings2.IMEInteraction = (Settings2.IMEInteraction == SC_IME_WINDOWED) ? SC_IME_INLINE : SC_IME_WINDOWED;
    //  SciCall_SetIMEInteraction(Settings2.IMEInteraction);
    //  break;

    case IDM_SET_SHOWFILENAMEONLY:
    case IDM_SET_SHOWFILENAMEFIRST:
    case IDM_SET_SHOWFULLPATH:
        Settings.PathNameFormat = iLoWParam - IDM_SET_SHOWFILENAMEONLY;
        StringCchCopy(s_wchTitleExcerpt,COUNTOF(s_wchTitleExcerpt),L"");
        UpdateTitlebar(hwnd);
        break;


    case IDM_SET_SHOWEXCERPT:
        EditGetExcerpt(Globals.hwndEdit,s_wchTitleExcerpt,COUNTOF(s_wchTitleExcerpt));
        UpdateTitlebar(hwnd);
        break;


    case IDM_SET_NOSAVERECENT:
        Settings.SaveRecentFiles = !Settings.SaveRecentFiles;
        break;


    case IDM_SET_NOPRESERVECARET:
        Settings.PreserveCaretPos = !Settings.PreserveCaretPos;
        break;


    case IDM_SET_NOSAVEFINDREPL:
        Settings.SaveFindReplace = !Settings.SaveFindReplace;
        break;


    case IDM_SET_AUTOLOAD_MRU_FILE:
        Settings.AutoLoadMRUFile = !Settings.AutoLoadMRUFile;
        break;


    case IDM_SET_SAVEBEFORERUNNINGTOOLS:
        Settings.SaveBeforeRunningTools = !Settings.SaveBeforeRunningTools;
        break;

    case IDM_SET_EVALTINYEXPRONSEL:
        Settings.EvalTinyExprOnSelection = !Settings.EvalTinyExprOnSelection;
        UpdateStatusbar(false);
        break;

    case IDM_SET_CHANGENOTIFY:
        InstallFileWatching(false);
        if (ChangeNotifyDlg(hwnd)) {
            InstallFileWatching(true);
        }
        break;

    case IDM_SET_AUTOSAVE_BACKUP: {
        int const periodSav = Settings.AutoSaveInterval;
        if (AutoSaveBackupSettingsDlg(hwnd)) {
            if (Settings.AutoSaveOptions & ASB_Periodic) {
                AutoSaveStart(periodSav != Settings.AutoSaveInterval);
            }
            else {
                AutoSaveStop();
            }
        }
    }
    break;

    case IDM_SET_NOESCFUNC:
    case IDM_SET_ESCMINIMIZE:
    case IDM_SET_ESCEXIT:
        Settings.EscFunction = iLoWParam - IDM_SET_NOESCFUNC;
        break;


    case IDM_SET_SAVESETTINGS:
        if (IsCmdEnabled(hwnd, IDM_SET_SAVESETTINGS)) {
            Settings.SaveSettings = !Settings.SaveSettings;
            if (Globals.bCanSaveIniFile) {
                if (Settings.SaveSettings == Defaults.SaveSettings) {
                    IniFileDelete(Paths.IniFile.c_str(), Constants.Settings_Section, L"SaveSettings", false);
                } else {
                    IniFileSetBool(Paths.IniFile.c_str(), Constants.Settings_Section, L"SaveSettings", Settings.SaveSettings);
                }
            }
        }
        break;


    case IDM_SET_SAVESETTINGSNOW:
        if (IsCmdEnabled(hwnd, IDM_SET_SAVESETTINGSNOW)) {
            InvalidateIniAccess();
            CmdSaveSettingsNow();
            UpdateSaveSettingsCmds();
        }
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleHelpCommands() - Handler for MsgCommand()
//
static bool _HandleHelpCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case IDM_HELP_ONLINEDOCUMENTATION:
        ShellExecute(nullptr, nullptr, ONLINE_HELP_WEBSITE, nullptr, nullptr, SW_SHOW);
        break;

    case IDM_HELP_ABOUT: {
        //~HMODULE hRichEdit = LoadLibraryExW(L"RICHED20.DLL", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);  // Use RICHEDIT_CONTROL_VER for control in common_res.h
        HMODULE const hRichEdit = LoadLibraryExW(L"MSFTEDIT.DLL", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);  // Use "RichEdit50W" for control in common_res.h;
        if (hRichEdit) {
            ThemedDialogBox(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_ABOUT), hwnd, AboutDlgProc);
            FreeLibrary(hRichEdit);
        }
    }
    break;

    case IDM_SETPASS:
        if (GetFileKey(Globals.hwndEdit)) {
            SetSaveNeeded(true);
        }
        break;

    case IDM_HELP_CMD:
        DisplayCmdLineHelp(hwnd);
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleCmdCommands() - Handler for MsgCommand()
//
static bool _HandleCmdCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {

    case CMD_ESCAPE: {

        DocLn const  vis1stLine = SciCall_GetFirstVisibleLine();
        DocPos const iCurPos = SciCall_GetCurrentPos();

        int skipLevel = Settings2.ExitOnESCSkipLevel;

        if (SciCall_AutoCActive()) {
            SciCall_AutoCCancel();
            --skipLevel;
        } else if (SciCall_CallTipActive()) {
            Sci_CallTipCancelEx();
            s_bCallTipEscDisabled = true;
            --skipLevel;
        } else if (s_bInMultiEditMode) {
            //~UndoTransActionBegin();
            SciCall_SetIndicatorCurrent(INDIC_NP3_MULTI_EDIT);
            SciCall_IndicatorClearRange(0, Sci_GetDocEndPosition());
            SciCall_ClearSelections();
            //~EndUndoTransAction();
            SciCall_GotoPos(iCurPos);
            SciCall_SetFirstVisibleLine(vis1stLine);
            s_bInMultiEditMode = false;
            --skipLevel;
        }

        if ((!SciCall_IsSelectionEmpty() || Sci_IsMultiOrRectangleSelection()) && (skipLevel == Settings2.ExitOnESCSkipLevel)) {
            Sci_GotoPosChooseCaret(iCurPos);
            skipLevel -= Default_ExitOnESCSkipLevel;
        }

        if ((skipLevel < 0) || (skipLevel == Settings2.ExitOnESCSkipLevel)) {
            switch (Settings.EscFunction) {
            case 1:
                SendMessage(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
                break;

            case 2:
                CloseApplication();
                break;

            default:
                Sci_GotoPosChooseCaret(iCurPos);
                break;
            }
        }
        SciCall_Cancel();
    }
    break;


    case CMD_SHIFTESC:
        FileSave(FSF_EndSession);
        [[fallthrough]];
    case IDT_FILE_EXIT:
        CloseApplication();
        break;


    case CMD_INSERTNEWLINE: {
        UndoTransActionBegin();
        const DocPos iPos = SciCall_GetCurrentPos();
        const DocLn iLine = SciCall_LineFromPosition(iPos);
        if (iLine <= 0) {
            SciCall_GotoLine(0);
            SciCall_NewLine();
            SciCall_GotoLine(0);
        } else {
            SciCall_GotoPos(SciCall_GetLineEndPosition(iLine - 1));
            SciCall_NewLine();
        }
        EndUndoTransAction();
    }
    break;

    case CMD_ENTER_RETURN: {
        _EvalTinyExpr(false);
        SciCall_NewLine();
    }
    break;

    // Newline with toggled auto indent setting
    case CMD_SHIFTCTRLENTER:
        Settings.AutoIndent = !Settings.AutoIndent;
        SciCall_NewLine();
        Settings.AutoIndent = !Settings.AutoIndent;
        break;


    case CMD_CLEAR:
    case IDM_EDIT_CLEAR:
        //~UndoTransActionBegin();
        EditDeleteMarkerInSelection();
        SciCall_Clear();
        //~EndUndoTransAction();
        break;


    case CMD_ARROW_UP:
        if (Sci_IsMultiSelection()) {
            SciCall_Cancel();
        }
        SciCall_LineUp();
        break;

    case CMD_ARROW_DOWN:
        if (Sci_IsMultiSelection()) {
            SciCall_Cancel();
        }
        SciCall_LineDown();
        break;


    case CMD_SCROLLUP:
        if (Sci_IsMultiSelection()) {
            SciCall_LineUpExtend();
        } else {
            //~SciCall_LineScrollUp();
            SciCall_LineScroll(0, -1LL);
        }
        break;


    case CMD_SCROLLDOWN:
        if (Sci_IsMultiSelection()) {
            SciCall_LineDownExtend();
        } else {
            //~SciCall_LineScrollDown();
            SciCall_LineScroll(0, 1LL);
        }
        break;


    case CMD_CTRLLEFT:
        if (Sci_IsMultiSelection()) {
            SciCall_CharLeftExtend();
        } else {
            SciCall_WordLeft();
        }
        break;


    case CMD_CTRLRIGHT:
        if (Sci_IsMultiSelection()) {
            SciCall_CharRightExtend();
        } else {
            SciCall_WordRight();
        }
        break;


    case CMD_PARAGRAPH_UP:
        if (!SciCall_IsSelectionEmpty() && Sci_IsStreamSelection()) {
            SciCall_ParaUpExtend();
        } else {
            SciCall_ParaUp();
        }
        break;


    case CMD_PARAGRAPH_DOWN:
        if (!SciCall_IsSelectionEmpty() && Sci_IsStreamSelection()) {
            SciCall_ParaDownExtend();
        } else {
            SciCall_ParaDown();
        }
        break;


    case CMD_CTRLBACK: {
        DocPos const iPos = SciCall_GetCurrentPos();
        DocPos const iAnchor = SciCall_GetAnchor();
        DocLn  const iLine = SciCall_LineFromPosition(iPos);
        DocPos const iStartPos = SciCall_PositionFromLine(iLine);
        DocPos const iIndentPos = SciCall_GetLineIndentPosition(iLine);

        if (iPos != iAnchor) {
            UndoTransActionBegin();
            SciCall_GotoPos(iPos);
            EndUndoTransAction();
        } else {
            if (iPos == iStartPos) {
                SciCall_DeleteBack();
            } else if (iPos <= iIndentPos) {
                SciCall_DelLineLeft();
            } else {
                SciCall_DelWordLeft();
            }
        }
    }
    break;


    case CMD_CTRLDEL: {
        const DocPos iPos = SciCall_GetCurrentPos();
        const DocPos iAnchor = SciCall_GetAnchor();
        const DocLn iLine = SciCall_LineFromPosition(iPos);
        const DocPos iStartPos = SciCall_PositionFromLine(iLine);
        const DocPos iEndPos = SciCall_GetLineEndPosition(iLine);

        if (iPos != iAnchor) {
            UndoTransActionBegin();
            SciCall_GotoPos(iPos);
            EndUndoTransAction();
        } else {
            if (iStartPos != iEndPos) {
                SciCall_DelWordRight();
            } else { // iStartPos == iEndPos
                UserMarkerDeleteAll(Sci_GetCurrentLineNumber());
                SciCall_LineDelete();
            }
        }
    }
    break;


    case CMD_RECODEDEFAULT: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(Settings.DefaultEncoding);
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RECODEANSI: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(CPI_ANSI_DEFAULT);
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RECODEOEM: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(CPI_OEM);
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RECODEGB18030: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(Encoding_GetByCodePage(54936)); // GB18030
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RELOADASCIIASUTF8: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(CPI_UTF8);
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RELOADFORCEDETECTION: {
        if (!Paths.CurrentFile.empty()) {
            Encoding_Forced(CPI_NONE);
            FileLoadFlags const fLoadFlags = FLF_Reload | FLF_ForceEncDetection;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
        }
    }
    break;


    case CMD_RELOADNOENCODETAGS: {
        if (!Paths.CurrentFile.empty()) {
            bool const _bNoEncodingTags = Settings.NoEncodingTags;
            Settings.NoEncodingTags = true;
            FileLoadFlags fLoadFlags = FLF_Reload;
            fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
            fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;
            FileReload(fLoadFlags, SciCall_GetCurrentPos(), SciCall_GetFirstVisibleLine());
            Settings.NoEncodingTags = _bNoEncodingTags;
        }
    }
    break;


    case CMD_IGNORE_FILE_VARS:
        Flags.NoFileVariables = !Flags.NoFileVariables;
        if (Globals.bCanSaveIniFile) {
            if (Flags.NoFileVariables != DefaultFlags.NoFileVariables) {
                IniFileSetBool(Paths.IniFile.c_str(), Constants.Settings2_Section, L"NoFileVariables", Flags.NoFileVariables);
            } else {
                IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, L"NoFileVariables", false);
            }
        }
        break;


    case CMD_LEXDEFAULT:
        Style_SetDefaultLexer(Globals.hwndEdit);
        break;


    //case CMD_LEXHTML:
    //  Style_SetHTMLLexer(Globals.hwndEdit);
    //  break;


    //case CMD_LEXXML:
    //  Style_SetXMLLexer(Globals.hwndEdit);
    //  break;


    case CMD_INSERT_TIMESTAMP:
        EditInsertDateTimeStrg(true, true);
        break;

    case CMD_UPDATE_TIMESTAMPS:
        EditUpdateTimestamps();
        break;


    case IDM_HELP_ADMINEXE:
        DialogAdminExe(hwnd, true);
        break;

    case IDM_HELP_UPDATEWEBSITE:
        DialogAdminExe(hwnd, false);
        break;

    case CMD_WEBACTION1:
    case CMD_WEBACTION2:
    case CMD_WEBACTION3:
        _RunWebTemplateAction(iLoWParam);
        break;

    /* ~~~
        case CMD_INCLINELIMIT:
        case CMD_DECLINELIMIT:
          if (!Settings.MarkLongLines)
            SendWMCommand(hwnd, IDM_VIEW_LONGLINEMARKER);
          else {
            if (iLoWParam == CMD_INCLINELIMIT)
              Settings.LongLinesLimit++;
            else
              Settings.LongLinesLimit--;
            Globals.fvCurFile.iLongLinesLimit = std::clamp<int>(Settings.LongLinesLimit, 0, LONG_LINES_MARKER_LIMIT);
            SciCall_SetEdgeColumn(Settings.LongLinesLimit);
            //Globals.fvCurFile.iLongLinesLimit = Settings.LongLinesLimit;
          }
          break;
    ~~~ */
        

    case CMD_STRINGIFY: {
        EditEncloseSelection(L"'", L"'");
    }
    break;


    case CMD_STRINGIFY2: {
        EditEncloseSelection(L"\"", L"\"");
    }
    break;


    case CMD_EMBRACE: {
        EditEncloseSelection(L"(", L")");
    }
    break;


    case CMD_EMBRACE2: {
        EditEncloseSelection(L"[", L"]");
    }
    break;


    case CMD_EMBRACE3: {
        EditEncloseSelection(L"{", L"}");
    }
    break;


    case CMD_EMBRACE4: {
        EditEncloseSelection(L"`", L"`");
    }
    break;


    case CMD_INCREASENUM:
        EditModifyNumber(Globals.hwndEdit,true);
        break;


    case CMD_DECREASENUM:
        EditModifyNumber(Globals.hwndEdit,false);
        break;


    case CMD_TOGGLETITLE:
        EditGetExcerpt(Globals.hwndEdit,s_wchTitleExcerpt,COUNTOF(s_wchTitleExcerpt));
        UpdateTitlebar(hwnd);
        break;


    case CMD_JUMP2SELSTART:
        if (!EditSetCaretToSelectionStart() && Sci_IsMultiOrRectangleSelection()) {
            size_t const n = SciCall_GetSelections();
            DocLn const lineStart = SciCall_LineFromPosition(SciCall_GetSelectionNCaret(0));
            DocPos const beg = SciCall_PositionFromLine(lineStart);
            SciCall_ClearSelections(); // needed to reset mode
            SciCall_SetSelection(beg, beg);
            for (size_t i = 1; i < n; ++i) {
                DocPos const pos = SciCall_PositionFromLine(lineStart + i);
                SciCall_AddSelection(pos, pos);
            }
        }
        Sci_ScrollChooseCaret();
        break;

    case CMD_JUMP2SELEND:
        if (!EditSetCaretToSelectionEnd() && Sci_IsMultiOrRectangleSelection()) {
            size_t const n = SciCall_GetSelections();
            DocLn const lineStart = SciCall_LineFromPosition(SciCall_GetSelectionNCaret(0));
            DocPos const beg = SciCall_GetLineEndPosition(lineStart);
            SciCall_ClearSelections(); // needed to reset mode
            SciCall_SetSelection(beg, beg);
            for (size_t i = 1; i < n; ++i) {
                DocPos const pos = SciCall_GetLineEndPosition(lineStart + i);
                SciCall_AddSelection(pos, pos);
            }
        }
        Sci_ScrollChooseCaret();
        break;


    case CMD_COPYPATHNAME: {
        if (!Paths.CurrentFile.empty()) {
            SetClipboardText(hwnd, Paths.CurrentFile.c_str(), Paths.CurrentFile.length());
        } else {
            WCHAR tchUntitled[64] = { L'\0' };
            GetLngString(IDS_MUI_UNTITLED, tchUntitled, COUNTOF(tchUntitled));
            SetClipboardText(hwnd, tchUntitled, StringCchLenW(tchUntitled, 0));
        }
    }
    break;


    case CMD_COPYWINPOS: {
        WININFO const wi = GetMyWindowPlacement(Globals.hwndMain, nullptr, 0, false);
        WCHAR   wchBuf[128] = { L'\0' };
        StringCchPrintf(wchBuf, COUNTOF(wchBuf), L"/pos " WINDOWPOS_STRGFORMAT, wi.x, wi.y, wi.cx, wi.cy, wi.dpi, static_cast<int>(wi.max));
        SetClipboardText(hwnd, wchBuf, StringCchLenW(wchBuf, 0));
    }
    break;


    case CMD_INITIALWINPOS:
        SnapToWinInfoPos(hwnd, g_IniWinInfo, SCREEN_MODE::SCR_NORMAL, SW_SHOWDEFAULT);
        break;

    case CMD_FULLSCRWINPOS: {
        WININFO const wi = GetMyWindowPlacement(hwnd, nullptr, 0, false);
        SnapToWinInfoPos(hwnd, wi, SCREEN_MODE::SCR_FULL_SCREEN, SW_SHOWDEFAULT);
    }
    break;

    case CMD_DEFAULTWINPOS:
        SnapToWinInfoPos(hwnd, g_DefWinInfo, SCREEN_MODE::SCR_NORMAL, SW_SHOWDEFAULT);
        break;

    case CMD_SAVEASDEFWINPOS: {
        WININFO const wi = GetMyWindowPlacement(hwnd, nullptr, 0, false);
        StringCchPrintf(Settings2.DefaultWindowPosition, COUNTOF(Settings2.DefaultWindowPosition), 
                        WINDOWPOS_STRGFORMAT, wi.x, wi.y, wi.cx, wi.cy, wi.dpi, static_cast<int>(wi.max));
        if (Globals.bCanSaveIniFile) {
            // overwrite bad defined default position
            _IniFileWriteDefaultWindowPosition(wi);
        }
        g_DefWinInfo = wi; //~GetWinInfoByFlag(-1); // use current win pos as new default
    }
    break;

    case CMD_CLEARSAVEDWINPOS: {
        g_DefWinInfo = GetFactoryDefaultWndPos(hwnd, 2);
        StringCchCopy(Settings2.DefaultWindowPosition, COUNTOF(Settings2.DefaultWindowPosition), L"");
        WCHAR tchScrnDim[64] = { L'\0' };
        StringCchPrintf(tchScrnDim, COUNTOF(tchScrnDim), L"%ix%i " DEF_WIN_POSITION_STRG,
            GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
        if (Globals.bCanSaveIniFile) {
            IniFileDelete(Paths.IniFile.c_str(), Constants.Window_Section, tchScrnDim, true);
            IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, DEF_WIN_POSITION_STRG, true);
        }
        break;
    }

    case CMD_OPENINIFILE:
        if (!Paths.IniFile.empty()) {
            std::wstring const iniPath(Paths.IniFile);
            SaveAutomaticSettings();
            FileLoad(iniPath.c_str(), FLF_SkipANSICPDetection, 0, 0);
        }
        break;

    case CMD_OPEN_HYPERLINK:
        HandleHotSpotURLClicked(SciCall_GetCurrentPos(), (OPEN_WITH_BROWSER | OPEN_IN_NOTEPAD3));
        break;

    case CMD_COPY_HYPERLINK:
        HandleHotSpotURLClicked(SciCall_GetCurrentPos(), COPY_HYPERLINK);
        break;

    case CMD_FOLDJUMPDOWN:
        EditFoldCmdKey(FOLD_MOVE::DOWN, FOLD_ACTION::SNIFF);
        break;

    case CMD_FOLDJUMPUP:
        EditFoldCmdKey(FOLD_MOVE::UP, FOLD_ACTION::SNIFF);
        break;

    case CMD_FOLDCOLLAPSE:
        EditFoldCmdKey(FOLD_MOVE::NONE, FOLD_ACTION::FOLD);
        break;

    case CMD_FOLDEXPAND:
        EditFoldCmdKey(FOLD_MOVE::NONE, FOLD_ACTION::EXPAND);
        break;



    default:
        return false;
    }
    return true;
}


//=============================================================================
//
//  _HandleToolbarCommands() - Handler for MsgCommand()
//
static const struct { unsigned idt; unsigned idm; } s_ToolbarDispatch[] = {
    { IDT_FILE_NEW,                IDM_FILE_NEW },
    { IDT_VIEW_NEW_WINDOW,         IDM_FILE_NEWWINDOW },
    { IDT_FILE_OPEN,               IDM_FILE_OPEN },
    { IDT_FILE_BROWSE,             IDM_FILE_BROWSE },
    { IDT_FILE_RECENT,             IDM_FILE_RECENT },
    { IDT_FILE_SAVE,               IDM_FILE_SAVE },
    { IDT_EDIT_UNDO,               IDM_EDIT_UNDO },
    { IDT_EDIT_REDO,               IDM_EDIT_REDO },
    { IDT_EDIT_CUT,                IDM_EDIT_CUT },
    { IDT_EDIT_PASTE,              IDM_EDIT_PASTE },
    { IDT_EDIT_FIND,               IDM_EDIT_FIND },
    { IDT_EDIT_REPLACE,            IDM_EDIT_REPLACE },
    { IDT_GREP_WIN_TOOL,           IDM_GREP_WIN_SEARCH },
    { IDT_VIEW_WORDWRAP,           IDM_VIEW_WORDWRAP },
    { IDT_VIEW_ZOOMIN,             IDM_VIEW_ZOOMIN },
    { IDT_VIEW_RESETZOOM,          IDM_VIEW_RESETZOOM },
    { IDT_VIEW_ZOOMOUT,            IDM_VIEW_ZOOMOUT },
    { IDT_VIEW_CHASING_DOCTAIL,    IDM_VIEW_CHASING_DOCTAIL },
    { IDT_VIEW_SCHEME,             IDM_VIEW_SCHEME },
    { IDT_VIEW_SCHEMECONFIG,       IDM_VIEW_SCHEMECONFIG },
    { IDT_FILE_SAVEAS,             IDM_FILE_SAVEAS },
    { IDT_FILE_SAVECOPY,           IDM_FILE_SAVECOPY },
    { IDT_FILE_PRINT,              IDM_FILE_PRINT },
    { IDT_FILE_OPENFAV,            IDM_FILE_OPENFAV },
    { IDT_FILE_ADDTOFAV,           IDM_FILE_ADDTOFAV },
    { IDT_VIEW_TOGGLEFOLDS,        IDM_VIEW_TOGGLEFOLDS },
    { IDT_VIEW_TOGGLE_VIEW,        IDM_VIEW_TOGGLE_VIEW },
    { IDT_VIEW_PIN_ON_TOP,         IDM_SET_ALWAYSONTOP },
    { IDT_FILE_LAUNCH,             IDM_FILE_LAUNCH },
};

static bool _HandleToolbarCommands(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(umsg);
    UNREFERENCED_PARAMETER(lParam);
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    switch (iLoWParam) {
    case IDT_EDIT_COPY:
        if (IsCmdEnabled(hwnd,IDM_EDIT_COPY)) {
            SendWMCommand(hwnd, IDM_EDIT_COPY);
        } else {
            SendWMCommand(hwnd, IDM_EDIT_COPYALL);
        }
        return true;
    case IDT_EDIT_CLEAR:
        if (IsCmdEnabled(hwnd,IDM_EDIT_CLEAR)) {
            SendWMCommand(hwnd, IDM_EDIT_CLEAR);
        } else {
            SciCall_ClearAll();
        }
        return true;
    default:
        break;
    }

    auto const entry = std::ranges::find_if(s_ToolbarDispatch, [iLoWParam](auto const& e) { return e.idt == iLoWParam; });
    if (entry == std::ranges::end(s_ToolbarDispatch)) {
        return false;
    }
    if (IsCmdEnabled(hwnd, entry->idm)) {
        SendWMCommand(hwnd, entry->idm);
    } else {
        SimpleBeep();
    }
    return true;
}


//=============================================================================
//
//  MsgCommand() - Handles WM_COMMAND
//
LRESULT MsgCommand(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    auto const iLoWParam = static_cast<unsigned>(LOWORD(wParam));

    // Accelerators must honor menu availability even when the menubar is hidden.
    if ((HIWORD(wParam) == 1) && !lParam && (GetMenuState(Globals.hMainMenu, iLoWParam, MF_BYCOMMAND) != static_cast<UINT>(-1)) && !IsCmdEnabled(hwnd, iLoWParam)) {
        return FALSE;
    }

    #if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)
    bool const bIsLngMenuCmd = ((iLoWParam >= IDS_MUI_LANG_EN_US) && (iLoWParam < (IDS_MUI_LANG_EN_US + MuiLanguages_CountOf())));
    if (bIsLngMenuCmd) {
        FindReplaceDlgRestore restore = {};
        bool const bHadFindReplace = FindReplaceCaptureDialog(&restore);

        if (!DynamicLanguageMenuCmd(iLoWParam)) {
            return FALSE;
        }
        Style_InsertThemesMenu(Globals.hMainMenu);
        DrawMenuBar(Globals.hwndMain);
        if (bHadFindReplace) {
            FindReplaceRestoreDialog(&restore);
        }
        UpdateToolbar();
        UpdateStatusbar(true);
        return FALSE;
    }
    #endif

    bool const bIsThemesMenuCmd = ((iLoWParam >= IDM_THEMES_FACTORY_RESET) && (iLoWParam < IDM_THEMES_STD_CFG + ThemeItems_CountOf()));
    if (bIsThemesMenuCmd) {
        if (iLoWParam == IDM_THEMES_FACTORY_RESET) {
            if (!IsYesOkay(InfoBoxLng(MB_OKCANCEL | MB_ICONWARNING, Constants.SuppressKey.MsgResetScheme, IDS_MUI_WARN_STYLE_RESET))) {
                return FALSE;
            }
        }
        Style_DynamicThemesMenuCmd(iLoWParam);
        return FALSE;
    }

    switch(iLoWParam) {

    case IDT_TIMER_UPDATE_STATUSBAR:
        _UpdateStatusbarDelayed(static_cast<bool>(lParam));
        return FALSE;

    case IDT_TIMER_UPDATE_TOOLBAR:
        _UpdateToolbarDelayed();
        return FALSE;

    case IDT_TIMER_UPDATE_TITLEBAR:
        _UpdateTitlebarDelayed(reinterpret_cast<HWND>(lParam));
        return FALSE;

    case IDT_TIMER_CALLBACK_MRKALL:
        // A queued editor refresh must not clear the open dialog's occurrence marks.
        if (!IsWindow(Globals.hwndDlgFindReplace)) {
            EditMarkAllOccurrences(Globals.hwndEdit, static_cast<bool>(lParam));
        }
        return FALSE;

    case IDT_TIMER_CLEAR_CALLTIP:
        Sci_CallTipCancelEx();
        return FALSE;

    case IDT_TIMER_UNDO_TRANSACTION:
        _SplitUndoTransaction();
        return FALSE;

    case IDT_TIMER_UPDATE_INDIC:
        EditUpdateVisibleIndicators();
        return FALSE;

    default:
        break;
    }

    if (_HandleFileCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleEncodingCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleEditBasicCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleEditLineManipulation(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleEditTextTransform(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleEditFind(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleViewAndSettingsCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleHelpCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleCmdCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }
    if (_HandleToolbarCommands(hwnd, umsg, wParam, lParam)) { return FALSE; }

    return DefWindowProc(hwnd, umsg, wParam, lParam);
}



//=============================================================================
//
//  MsgSysCommand() - Handles WM_SYSCOMMAND
//
LRESULT MsgSysCommand(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    switch (wParam) {
    case SC_MINIMIZE:
        ShowOwnedPopups(hwnd, false);
        if (Settings.MinimizeToTray) {
            MinimizeWndToTray(hwnd);
        }
        else {
            MinimizeWndToTaskbar(hwnd);
        }
        return FALSE; // swallowed

    case SC_RESTORE: {
        if (Globals.bMinimizedToTray) {
            RestoreWndFromTray(hwnd);
        }
        else {
            RestoreWndFromTaskbar(hwnd);
        }
        ShowOwnedPopups(hwnd, true);
        return FALSE; // swallowed
    }

    case SC_MAXIMIZE:
        break;
    default:
        break;
    }
    return DefWindowProc(hwnd, umsg, wParam, lParam);
}


//=============================================================================
//
//  MsgUahMenuBar() - Handles WM_UAH... commands
//  https://github.com/adzm/win32-custom-menubar-aero-theme
//  https://stackoverflow.com/questions/57177310/how-to-paint-over-white-line-between-menu-bar-and-client-area-of-window
//

#if 0
inline static RECT GetNonclientMenuBorderRect(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    MapRectClientToWndCoords(hwnd, &rc);
    rc.top = rc.bottom + 1;
    rc.bottom += 2;
    return rc;
}
#endif


LRESULT MsgUahMenuBar(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam)
{
    static HTHEME s_darkMenuTheme = nullptr;

    switch (umsg) {

    case WM_UAHINITMENU: {
        if (!s_darkMenuTheme) {
            s_darkMenuTheme = OpenThemeData(hwnd, L"Menu");
        }
    } break;

    case WM_UAHDESTROYWINDOW: {
        if (s_darkMenuTheme) {
            CloseThemeData(s_darkMenuTheme);
            s_darkMenuTheme = nullptr;
        }
    } break;

    case WM_UAHDRAWMENU: {

        if (!UseDarkMode()) {
            break;
        }

        auto* const pUDM = reinterpret_cast<UAHMENU*>(lParam);
        RECT           rc = {};

        // get the menubar rect
        MENUBARINFO mbi = { sizeof(mbi) };
        GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi);

        RECT rcWindow;
        GetWindowRect(hwnd, &rcWindow);

        // the rcBar is offset by the window rect
        rc = mbi.rcBar;
        OffsetRect(&rc, -rcWindow.left, -rcWindow.top);
        // fill line below bar
        //~rc.bottom += 2;
        FillRect(pUDM->hdc, &rc, Globals.hbrDarkModeBkgBrush);

        return TRUE;
    }


    case WM_NCACTIVATE:
    case WM_NCPAINT: {
        // get rid of annoying menu-bar bottom line
        // (only called if in dark mode)

        MENUBARINFO mbi = { sizeof(mbi) };
        if (!GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi)) {
            return FALSE;
        }

        RECT rcClient = {};
        GetClientRect(hwnd, &rcClient);
        MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&rcClient), 2);

        RECT rcWindow = {};
        GetWindowRect(hwnd, &rcWindow);

        OffsetRect(&rcClient, -rcWindow.left, -rcWindow.top);

        // the rcBar is offset by the window rect
        RECT rcAnnoyingLine = rcClient;
        rcAnnoyingLine.bottom = rcAnnoyingLine.top;
        rcAnnoyingLine.top -= 1;

        HDC const hdc = GetWindowDC(hwnd);
        FillRect(hdc, &rcAnnoyingLine, Globals.hbrDarkModeBtnFcBrush); // Globals.hbrDarkModeBkgBrush
        ReleaseDC(hwnd, hdc);

        return TRUE;
    }


    case WM_UAHDRAWMENUITEM: {

        if (!UseDarkMode()) {
            break;
        }

        auto* pUDMI = reinterpret_cast<UAHDRAWMENUITEM*>(lParam);

        HBRUSH const* pbrBackground = &Globals.hbrDarkModeBkgBrush;

        // get the menu item string
        wchar_t      menuString[256] = {};
        MENUITEMINFO mii = { sizeof(mii), MIIM_STRING };
        {
            mii.dwTypeData = menuString;
            mii.cch = (sizeof(menuString) / 2) - 1;

            GetMenuItemInfo(pUDMI->um.hmenu, pUDMI->umi.iPosition, TRUE, &mii);
        }

        // get the item state for drawing

        DWORD dwFlags = DT_CENTER | DT_SINGLELINE | DT_VCENTER;

        int iTextStateID = 0;
        {
            if ((pUDMI->dis.itemState & ODS_INACTIVE) | (pUDMI->dis.itemState & ODS_DEFAULT)) {
                // normal display
                iTextStateID = MPI_NORMAL;
            }
            if (pUDMI->dis.itemState & ODS_HOTLIGHT) {
                // hot tracking
                iTextStateID = MPI_HOT;
                pbrBackground = &Globals.hbrDarkModeBkgHotBrush;
            }
            if (pUDMI->dis.itemState & ODS_SELECTED) {
                // clicked -- MENU_POPUPITEM has no state for this, though MENU_BARITEM does
                iTextStateID = MPI_HOT;
                pbrBackground = &Globals.hbrDarkModeBkgSelBrush;
            }
            if ((pUDMI->dis.itemState & ODS_GRAYED) || (pUDMI->dis.itemState & ODS_DISABLED)) {
                // disabled / grey text
                iTextStateID = MPI_DISABLED;
            }
            if (pUDMI->dis.itemState & ODS_NOACCEL) {
                dwFlags |= DT_HIDEPREFIX;
            }
        }

        DTTOPTS const opts = { sizeof(opts), DTT_TEXTCOLOR, iTextStateID != MPI_DISABLED ? Settings2.DarkModeTxtColor : RGB(0x80, 0x80, 0x80) };

        FillRect(pUDMI->um.hdc, &pUDMI->dis.rcItem, *pbrBackground);
        DrawThemeTextEx(s_darkMenuTheme, pUDMI->um.hdc, MENU_BARITEM, MBI_NORMAL, menuString, mii.cch, dwFlags, &pUDMI->dis.rcItem, &opts);

        return TRUE;

    } break;

    case WM_UAHMEASUREMENUITEM: {

        // allow the default window procedure to handle the message
        // since we don't really care about changing the width
        //LRESULT const res = DefWindowProc(hwnd, umsg, wParam, lParam);

        // but we can modify it here to make it 1/3rd wider and higher for example
        //UAHMEASUREMENUITEM* const pMmi = (UAHMEASUREMENUITEM*)lParam;
        //pMmi->mis.itemWidth = (pMmi->mis.itemWidth * 4) / 3;
        //pMmi->mis.itemHeight = (pMmi->mis.itemHeight * 4) / 3;

        //return res;

    } break;

    default:
        break;
    }

    return DefWindowProc(hwnd, umsg, wParam, lParam);
}


//=============================================================================
//
//  HandleDWellStartEnd()
//
static DocPos prevCaretPosition = -1;

bool _IsFileUrlForTooltip(const char* url, DocPos length)
{
    return url && length >= 5 && StrEqualsAsciiI(std::string_view(url, 5), "file:");
}

// Leaves output unchanged on failure.
DWORD _PrepareFileUrlTooltip(const char* url, DocPos length, std::wstring& output)
{
    if (!url || length <= 0 || length > INT_MAX) { return ERROR_INVALID_DATA; }

    std::wstring text;
    if (ReadConvertedText(text, static_cast<size_t>(length), [url, length](LPWSTR buffer, int capacity) {
            return MultiByteToWideChar(Encoding_SciCP, 0, url, static_cast<int>(length), buffer, capacity);
        }) != ERROR_SUCCESS) {
        return ERROR_INVALID_DATA;
    }
    StrTrim(text.data(), L" \r\n\t");
    SplitFilePathLineNum(text.data(), nullptr);
    text.resize(wcslen(text.c_str()));

    size_t const capacity = max_sz(INTERNET_MAX_URL_LENGTH, text.size() + 1);
    if (capacity > MAXDWORD) { return ERROR_INSUFFICIENT_BUFFER; }
    std::wstring converted(capacity, L'\0');
    auto convertedLength = static_cast<DWORD>(capacity);
    LPCWSTR candidate = text.c_str();
    if (SUCCEEDED(PathCreateFromUrlW(text.c_str(), converted.data(), &convertedLength, 0))) {
        if (!wmemchr(converted.data(), L'\0', converted.size())) { return ERROR_INVALID_DATA; }
        candidate = converted.c_str();
    }
    std::wstring path(candidate);
    Path_NormalizeText(path, Paths.WorkingDirectory.c_str(), true, false, Settings.ResolveToUNCPaths);
    output.swap(path);
    return ERROR_SUCCESS;
}

void HandleDWellStartEnd(const DocPos position, const UINT uid)
{
    static DocPos prevStartPosition = -1;
    static DocPos prevEndPosition = -1;

    if (position >= 0) {
        if (prevCaretPosition < 0) {
            prevCaretPosition = position;
        }
        if (prevStartPosition < 0) {
            prevStartPosition = position;
        }
        if (prevEndPosition < 0) {
            prevEndPosition = position;
        }
    }

    int indicator_id = INDICATOR_CONTAINER;

    switch (uid) {
    case SCN_DWELLSTART: {

        if (position < 0) {
            Sci_CallTipCancelEx();
            prevCaretPosition = -1;
            return;
        }

        if (Settings.HyperlinkHotspot) {
            if (SciCall_IndicatorValueAt(INDIC_NP3_HYPERLINK, position) > 0) {
                indicator_id = INDIC_NP3_HYPERLINK;
                if (position != prevCaretPosition) {
                    Sci_CallTipCancelEx();
                }
            }
        }
        if (IsColorDefHotspotEnabled()) {
            if (SciCall_IndicatorValueAt(INDIC_NP3_COLOR_DEF, position) > 0) {
                indicator_id = INDIC_NP3_COLOR_DEF;
            }
        }
        if (Settings.HighlightUnicodePoints) {
            if (SciCall_IndicatorValueAt(INDIC_NP3_UNICODE_POINT, position) > 0) {
                indicator_id = INDIC_NP3_UNICODE_POINT;
            }
        }

        switch (indicator_id) {

        case INDIC_NP3_HYPERLINK:
            if (!Settings.ShowHypLnkToolTip || SciCall_CallTipActive()) {
                return;
            }
            break;

        case INDIC_NP3_UNICODE_POINT:
            if (!Settings.HighlightUnicodePoints || SciCall_CallTipActive()) {
                return;
            }
            break;

        case INDIC_NP3_COLOR_DEF:
            // ok
            break;

        // nothing to do for these indicators
        case INDICATOR_CONTAINER:
        default:
            return;
        }

        // ----------------------------------------------------------------------

        if ((position < prevStartPosition) || (position > prevEndPosition)) {
            s_bCallTipEscDisabled = false;
        }

        DocPos const firstPos = SciCall_IndicatorStart(indicator_id, position);
        DocPos const lastPos = SciCall_IndicatorEnd(indicator_id, position);
        DocPos const length = (lastPos - firstPos);

        // WebLinks and Color Refs are ASCII only - No need for UTF-8 conversion here

        if (INDIC_NP3_HYPERLINK == indicator_id) {

            if (!s_bCallTipEscDisabled) {

                const char * const pUrlBegin = SciCall_GetRangePointer(firstPos, length);
                if (!pUrlBegin || length <= 0) { return; }

                CHAR chCallTip[MIDSZ_BUFFER] = { L'\0' };

                size_t cch = 0;
                if (_IsFileUrlForTooltip(pUrlBegin, length)) {
                    std::wstring urlPath;
                    DWORD const error = _PrepareFileUrlTooltip(pUrlBegin, length, urlPath);
                    if (error != ERROR_SUCCESS) {
                        DiagLog(L"File URL tooltip preparation failed: %lu\n", error);
                        return;
                    }
 
                    bool found = true;
                    DWORD const attributes = Path_GetFileAttributesPath(urlPath.c_str());
                    if (IsExistingFile(attributes)) {
                        GetLngStringW2MB(IDS_MUI_URL_FILE_EXISTS, chCallTip, static_cast<int>(COUNTOF(chCallTip) >> 1));
                    } else if (IsExistingDirectory(attributes)) {
                        GetLngStringW2MB(IDS_MUI_URL_DIR_EXISTS, chCallTip, static_cast<int>(COUNTOF(chCallTip) >> 1));
                    } else {
                        found = false;
                        GetLngStringW2MB(IDS_MUI_URL_PATH_NOT_FOUND, chCallTip, static_cast<int>(COUNTOF(chCallTip) >> 1));
                    }
                    if (found) {
                        cch = StringCchLenA(chCallTip, COUNTOF(chCallTip));
                        GetLngStringW2MB(IDS_MUI_URL_OPEN_FILE, &chCallTip[cch], static_cast<int>(COUNTOF(chCallTip) - cch));
                    }

                } else { // Web URL

                    StringCchCopyNA(chCallTip, COUNTOF(chCallTip) >> 1, pUrlBegin, length);
                    cch = StringCchLenA(chCallTip, COUNTOF(chCallTip) >> 1);
                    GetLngStringW2MB(IDS_MUI_URL_OPEN_BROWSER, &chCallTip[cch], static_cast<int>(COUNTOF(chCallTip) - cch));

                }

                if (!StrIsEmpty(chCallTip)) {
                    // first show, then set highlight range
                    // SciCall_CallTipSetPosition(true);
                    SciCall_CallTipShow(position, chCallTip);
                    SciCall_CallTipSetHlt(0, static_cast<int>(cch));
                }
            }

        } else if (INDIC_NP3_COLOR_DEF == indicator_id) {

            char chText[MICRO_BUFFER] = { '\0' };
            // Color Refs are ASCII only - No need for UTF-8 conversion here
            StringCchCopyNA(chText, COUNTOF(chText), SciCall_GetRangePointer(firstPos, length), length);
            unsigned int iValue = 0;
            if (sscanf_s(&chText[1], "%x", &iValue) == 1) {
                COLORREF rgb = 0x000000;
                int alpha = SC_ALPHA_OPAQUE;
                if (length >= 8) { // ARGB, RGBA, BGRA
                    switch (Settings.ColorDefHotspot) {
                    case 1:
                        rgb   = ARGB_TO_COLREF(iValue);
                        alpha = ARGB_GET_ALPHA(iValue);
                        break;
                    case 2:
                        rgb   = RGBA_TO_COLREF(iValue);
                        alpha = RGBA_GET_ALPHA(iValue);
                        break;
                    case 3:
                        rgb   = BGRA_TO_COLREF(iValue);
                        alpha = BGRA_GET_ALPHA(iValue);
                        break;
                    case 0:
                    default:
                        break;
                    }
                } else { // RGB
                    rgb   = RGB((iValue >> 16) & 0xFF, (iValue >> 8) & 0xFF, iValue & 0xFF);
                    alpha = SC_ALPHA_OPAQUE;
                }
                COLORREF const fgr = CalcContrastColor(rgb, alpha);

                SciCall_SetIndicatorCurrent(INDIC_NP3_COLOR_DEF_T);
                SciCall_IndicatorFillRange(firstPos, length);
                SciCall_IndicSetHoverFore(INDIC_NP3_COLOR_DEF_T, fgr);

                SciCall_IndicSetAlpha(INDIC_NP3_COLOR_DEF, Sci_ClampAlpha(alpha));
                SciCall_IndicSetHoverFore(INDIC_NP3_COLOR_DEF, rgb);

                SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF, INDIC_FULLBOX);
                SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF_T, INDIC_TEXTFORE);
            }

        } else if (INDIC_NP3_UNICODE_POINT == indicator_id) {

            if (!s_bCallTipEscDisabled) {
                char chHex2Char[MIDSZ_BUFFER] = {'\0'};
                // No need for UTF-8 conversion here and
                StringCchCopyNA(chHex2Char, COUNTOF(chHex2Char), SciCall_GetRangePointer(firstPos, length), length);
                //StrTrimA(chHex2Char, " \t\n\r");

                Hex2Char(chHex2Char, COUNTOF(chHex2Char));
                if (StrIsEmpty(chHex2Char)) {
                    break;
                }

                // first show, then set highlight range
                // SciCall_CallTipSetPosition(true);
                SciCall_CallTipShow(position, chHex2Char);
                SciCall_CallTipSetHlt(0, static_cast<int>(length));
            }
        }

        prevCaretPosition = position;
        prevStartPosition = firstPos;
        prevEndPosition = lastPos;
    }
    break;

    case SCN_DWELLEND: {

        if ((position >= prevStartPosition) && ((position <= prevEndPosition))) {
            return;    // avoid flickering
        }

        Sci_CallTipCancelEx();

        DocPos const curPos = SciCall_GetCurrentPos();
        if ((curPos >= prevStartPosition) && ((curPos <= prevEndPosition))) {
            return;    // no change for if caret in range
        }
        s_bCallTipEscDisabled = false;
        prevCaretPosition = -1;

        // clear SCN_DWELLSTART visual styles
        SciCall_SetIndicatorCurrent(INDIC_NP3_COLOR_DEF_T);
        SciCall_IndicatorClearRange(0, Sci_GetDocEndPosition());

        // hide color of color definition
        SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF, INDIC_HIDDEN);   // hide box
        SciCall_IndicSetHoverStyle(INDIC_NP3_COLOR_DEF_T, INDIC_HIDDEN); // hide txt

        //~ this will destroy rectangular selection on multi-replace ???
        //~ !!! strange side-effects using following statements !!!
        //~~~SciCall_IndicSetAlpha(INDIC_NP3_COLOR_DEF, SC_ALPHA_TRANSPARENT);
        //~~~SciCall_IndicSetFore(INDIC_NP3_COLOR_DEF, RGB(0,0,0));
    }
    break;

    default:
        break;
    }
}

//=============================================================================
//
//  _IsLikelyBarePath()
//
//  Pure prefix-shape check mirroring s_pFileRefRegEx's three arms (Edit.cpp):
//  drive letter, UNC `\\…`, or relative `.\` / `..\` (forward slashes too).
//  Does NOT verify the path exists or follows the full token grammar — used
//  only to decide hyperlink-click routing.
//
static bool _IsLikelyBarePath(LPCWSTR s)
{
    if (!s) {
        return false;
    }
    // Drive-letter: <letter>:[\/]
    if (((s[0] >= L'A' && s[0] <= L'Z') || (s[0] >= L'a' && s[0] <= L'z'))
        && s[1] == L':' && (s[2] == L'\\' || s[2] == L'/')) {
        return true;
    }
    // UNC: \\<host>
    if (s[0] == L'\\' && s[1] == L'\\') {
        return true;
    }
    // Relative: .\, ./, ..\, ../
    if (s[0] == L'.' && (s[1] == L'\\' || s[1] == L'/')) {
        return true;
    }
    if (s[0] == L'.' && s[1] == L'.' && (s[2] == L'\\' || s[2] == L'/')) {
        return true;
    }
    return false;
}


//=============================================================================
//
//  HandleHotSpotURLClicked()
//
//
bool HandleHotSpotURLClicked(const DocPos position, const HYPERLINK_OPS operation)
{
    if (position < 0) {
        return false;
    }

    //~SciCall_PostMsg(WM_LBUTTONUP, MK_LBUTTON, 0);
    Sci_CallTipCancelEx();

    bool bHandled = false;
    if (SciCall_IndicatorValueAt(INDIC_NP3_HYPERLINK, position)) {

        DocPos const firstPos = SciCall_IndicatorStart(INDIC_NP3_HYPERLINK, position);
        DocPos const lastPos = SciCall_IndicatorEnd(INDIC_NP3_HYPERLINK, position);
        DocPos const length = std::min<DocPos>(lastPos - firstPos, INTERNET_MAX_URL_LENGTH);

        if (length < 4) {
            return false;
        }

        const char * const pszText = SciCall_GetRangePointer(firstPos, length);

        WCHAR szTextW[INTERNET_MAX_URL_LENGTH + 1];
        ptrdiff_t const cchTextW = MultiByteToWideChar(Encoding_SciCP, 0, pszText, static_cast<int>(length), szTextW, COUNTOF(szTextW));
        szTextW[cchTextW] = L'\0';
        StrTrim(szTextW, L" \r\n\t");

        const WCHAR* const chkPreFix = L"file://";
        size_t const lenPfx = StringCchLenW(chkPreFix, 0);

        if (operation & SELECT_HYPERLINK) {

            SciCall_SetSelection(firstPos, lastPos);
            bHandled = true;

        } else if (operation & COPY_HYPERLINK) {

            if (cchTextW > 0) {
                auto cchEscapedW = static_cast<DWORD>(length * 3 + 1);
                auto const pszEscapedW = static_cast<LPWSTR>(AllocMem(cchEscapedW * sizeof(WCHAR), HEAP_ZERO_MEMORY));
                if (pszEscapedW) {
                    //~UrlEscape(szTextW, pszEscapedW, &cchEscapedW, (URL_BROWSER_MODE | URL_ESCAPE_AS_UTF8));
                    if (SUCCEEDED(UrlEscapeEx(szTextW, pszEscapedW, &cchEscapedW, false))) {
                        SetClipboardText(Globals.hwndMain, pszEscapedW, cchEscapedW);
                        bHandled = true;
                    }
                    FreeMem(pszEscapedW);
                }
            }

        } else {

            WCHAR szUnEscW[INTERNET_MAX_URL_LENGTH + 1];
            DWORD dCch = COUNTOF(szUnEscW);

            int lineNum = -1;
            int colNum = -1;
            // Use Col-aware splitter so (N), :N:M, ,N suffixes are all stripped
            // — bare-path indicators include these forms.
            SplitFilePathLineColNum(szTextW, &lineNum, &colNum);
            lineNum = std::clamp<int>(lineNum, 0, INT_MAX);

            // A bare Windows path that didn't go through PathCreateFromUrlW.
            // Detected by the file-ref indicator regex (s_pFileRefRegEx in Edit.cpp).
            bool const isFileScheme = UrlIsFileUrl(szTextW);
            bool const isBarePath = !isFileScheme && _IsLikelyBarePath(szTextW);

            if (((operation & OPEN_IN_NOTEPAD3) || (operation & OPEN_NEW_NOTEPAD3)) && (isFileScheme || isBarePath)) {

                bool const bReuseWindow = Flags.bReuseWindow && !(operation & OPEN_NEW_NOTEPAD3);

                if (isFileScheme) {
                    HRESULT const urlResult = PathCreateFromUrlW(szTextW, szUnEscW, &dCch, 0);
                    if (FAILED(urlResult)) {
                        InfoBoxLastError(L"Hyperlink", HRESULT_FACILITY(urlResult) == FACILITY_WIN32 ? HRESULT_CODE(urlResult) : ERROR_INVALID_DATA);
                        return true;
                    }
                    szUnEscW[INTERNET_MAX_URL_LENGTH] = L'\0'; // limit length
                    StrTrim(szUnEscW, L"/");

                    // Discard any trailing #fragment — anchor names are a
                    // markup concept the editor doesn't resolve, but the file
                    // half of the URL should still open cleanly.
                    LPWSTR const hash = StrChrW(szUnEscW, L'#');
                    if (hash) {
                        *hash = L'\0';
                    }
                }
                else {
                    // Bare path: szTextW is already the filesystem path text
                    // (line suffix already stripped above).
                    StringCchCopy(szUnEscW, COUNTOF(szUnEscW), szTextW);
                }

                std::wstring hyperlinkPath(szUnEscW);
                // Anchor relative file:// URLs to the directory of the current
                // document, falling back to the working directory. Never to
                // Paths.ModuleDirectory — that resolves against Notepad3's
                // install dir, which is rarely what the author intended.
                if (!Path_CanonicalizeWithDocAnchorText(hyperlinkPath)) {
                    return true;
                }

                bool success = false;
                FileLoadFlags fLoadFlags = FLF_None;
                fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
                fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;

                WIN32_FILE_ATTRIBUTE_DATA data;
                DWORD const queried = Path_QueryAttributesPath(hyperlinkPath.c_str(), &data);
                if (queried != ERROR_SUCCESS) {
                    InfoBoxLastError(L"Hyperlink", queried);
                    return true;
                }
                DWORD const attributes = data.dwFileAttributes;
                if (IsExistingFile(attributes)) {
                    if (bReuseWindow) {
                        success = FileLoad(hyperlinkPath.c_str(), fLoadFlags, 0, 0);
                        if (success && lineNum > 0) {
                            EditJumpTo(lineNum, _JumpColumn(colNum));
                        }
                    } else {
                        WCHAR wchParams[64];
                        StringCchPrintf(wchParams, COUNTOF(wchParams), L"%s /g %i,%i", Flags.bSingleFileInstance ? L"/ns" : L"/n", lineNum, _JumpColumn(colNum));
                        success = LaunchNewInstance(Globals.hwndMain, wchParams, hyperlinkPath.c_str());
                    }
                }
                else if (IsExistingDirectory(attributes)) {
                    if (bReuseWindow) {
                        success = _OpenFileInDirectory(hyperlinkPath.c_str(), fLoadFlags);
                    } else {
                        WCHAR wchParams[64];
                        StringCchPrintf(wchParams, COUNTOF(wchParams), L"%s", Flags.bSingleFileInstance ? L"/ns" : L"/n");
                        success = LaunchNewInstance(Globals.hwndMain, wchParams, hyperlinkPath.c_str());
                    }
                }
                else {
                    SimpleBeep(); // the link target does not exist
                }
                if (bReuseWindow && success && (lineNum >= 0)) {
                    lineNum = std::clamp<int>(lineNum - 1, 0, INT_MAX);
                    //~SciCall_GotoLine((DocLn)lineNum);
                    SciCall_PostMsg(SCI_GOTOLINE, static_cast<WPARAM>(lineNum), 0);
                }
                bHandled = true;

            } else if (operation & OPEN_WITH_BROWSER) {  // open in web browser or associated application

                bool const bBackground = (operation & OPEN_BACKGROUND) != 0;
                int  const nShowFlag   = bBackground ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL;

                if (bBackground) {
                    // Pin Notepad3 above the about-to-launch browser; SWP_NOACTIVATE keeps focus.
                    // The lock prevents the browser's async SetForegroundWindow from winning.
                    SetWindowPos(Globals.hwndMain, HWND_TOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    LockSetForegroundWindow(LSFW_LOCK);
                }

                [&]() {
                    bool const fileUrl = UrlIsFileUrl(szTextW);
                    if (fileUrl) {
                        // ShellExecuteExW() will handle file-system path correctly for "file://" protocol
                        StringCchCopy(szUnEscW, COUNTOF(szUnEscW), chkPreFix);
                        dCch -= static_cast<DWORD>(lenPfx);
                    }
                    HRESULT const urlResult = fileUrl
                        ? PathCreateFromUrl(szTextW, &szUnEscW[lenPfx], &dCch, 0)
                        : UrlUnescapeW(szTextW, szUnEscW, &dCch, URL_UNESCAPE_AS_UTF8);
                    if (FAILED(urlResult)) {
                        DWORD const error = HRESULT_FACILITY(urlResult) == FACILITY_WIN32
                            ? HRESULT_CODE(urlResult) : ERROR_INVALID_DATA;
                        InfoBoxLastError(L"Hyperlink", error);
                        return;
                    }

                    std::wstring directory;
                    bool directoryPresent = false;
                    if (fileUrl) {
                        directory.assign(Path_DirectoryViewText(&szUnEscW[lenPfx]));
                        directoryPresent = true;
                    }
                    if (directory.empty() && !Paths.CurrentFile.empty()) {
                        directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
                        directoryPresent = true;
                    }

                    if (!Settings2.HyperlinkShellExURLWithApp.empty()) {
                        std::wstring const browserApp = Settings2.HyperlinkShellExURLWithApp;
                        std::wstring const browserArguments = Settings2.HyperlinkShellExURLCmdLnArgs;
                        std::wstring arguments;
                        _PrepareBrowserArguments(szUnEscW, browserArguments, arguments);
                        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
                        sei.fMask = SEE_MASK_DEFAULT;
                        sei.hwnd = nullptr;
                        sei.lpVerb = nullptr;
                        sei.lpFile = browserApp.c_str();
                        sei.lpParameters = arguments.empty() ? szUnEscW : arguments.c_str();
                        sei.lpDirectory = directoryPresent ? directory.c_str() : nullptr;
                        sei.nShow = nShowFlag;
                        bHandled = ShellExecuteExW(&sei);
                    } else {
                        const WCHAR *const lpVerb = StrIsEmpty(Settings2.HyperlinkFileProtocolVerb) ? nullptr : Settings2.HyperlinkFileProtocolVerb;

                        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
                        sei.fMask = SEE_MASK_NOZONECHECKS;
                        sei.hwnd = nullptr;
                        sei.lpVerb = lpVerb;
                        sei.lpFile = szUnEscW;
                        sei.lpParameters = nullptr;
                        sei.lpDirectory = directoryPresent ? directory.c_str() : nullptr;
                        sei.nShow = nShowFlag;
                        bHandled = ShellExecuteExW(&sei);
                    }
                }();

                if (bBackground) {
                    // 600 ms covers the typical browser async-activation window with margin.
                    SetForegroundWindow(Globals.hwndMain);
                    SetTimer(Globals.hwndMain, ID_FGLOCKRELEASETIMER, 600, _ForegroundLockReleaseTimerProc);
                }
            }
        }
    }

    if (!(operation & SELECT_HYPERLINK)) {
        SciCall_SetEmptySelection(position);
    }

    return bHandled;
}


//=============================================================================
//
//  HandleColorDefClicked()
//
void HandleColorDefClicked(HWND hwnd, const DocPos position)
{
    if (SciCall_IndicatorValueAt(INDIC_NP3_COLOR_DEF, position) == 0) {
        return;
    }

    DocPos const firstPos = SciCall_IndicatorStart(INDIC_NP3_COLOR_DEF, position);
    DocPos const lastPos = SciCall_IndicatorEnd(INDIC_NP3_COLOR_DEF, position);
    DocPos const length = (lastPos - firstPos);

    char chText[32] = { '\0' };
    // Color Refs are ASCII only - No need for UTF-8 conversion here
    StringCchCopyNA(chText, COUNTOF(chText), SciCall_GetRangePointer(firstPos, length), length);
    unsigned int iValue = 0;
    if (sscanf_s(&chText[1], "%x", &iValue) == 1) {
        COLORREF rgbCur = 0x000000;
        BYTE     alpha  = 0xFF;
        if (length >= 8) { // ARGB, RGBA, BGRA
            switch (Settings.ColorDefHotspot) {
            case 1:
                rgbCur = ARGB_TO_COLREF(iValue);
                alpha  = ARGB_GET_ALPHA(iValue);
                break;
            case 2:
                rgbCur = RGBA_TO_COLREF(iValue);
                alpha  = RGBA_GET_ALPHA(iValue);
                break;
            case 3:
                rgbCur = BGRA_TO_COLREF(iValue);
                alpha  = BGRA_GET_ALPHA(iValue);
                break;
            case 0:
            default:
                break;
            }
        } else { // RGB
            rgbCur = RGB((iValue >> 16) & 0xFF, (iValue >> 8) & 0xFF, iValue & 0xFF);
            alpha  = 0xFF;
        }

        CHOOSECOLOR cc = { sizeof(CHOOSECOLOR) };
        cc.hwndOwner = hwnd;
        cc.hInstance = reinterpret_cast<HWND>(Globals.hLngResContainer); // Globals.hInstance;
        cc.rgbResult = rgbCur;
        cc.lpCustColors = &g_colorCustom[0];
        cc.Flags = CC_FULLOPEN | CC_RGBINIT | CC_ANYCOLOR;

        // custom hook
        cc.Flags |= CC_ENABLEHOOK;
        cc.lpfnHook = reinterpret_cast<LPCCHOOKPROC>(ColorDialogHookProc);
        WININFO const wi = GetMyWindowPlacement(Globals.hwndEdit, nullptr, 0, false);
        int const offset = f2int(Style_GetCurrentLexerFontSize()) << 1;
        POINT pt = { 0L, 0L };
        pt.x = wi.x + SciCall_PointXFromPosition(SciCall_GetCurrentPos()) + offset;
        pt.y = wi.y + SciCall_PointYFromPosition(SciCall_GetCurrentPos()) + offset;
        cc.lCustData = reinterpret_cast<LPARAM>(&pt);

        // Color.dlg resource template
        cc.Flags |= CC_ENABLETEMPLATE | CC_ENABLETEMPLATEHANDLE;
        cc.lpTemplateName = MAKEINTRESOURCEW(IDD_MUI_SYSCOLOR_DLG);

        COLORREF customBefore[COUNTOF(g_colorCustom)];
        memcpy(customBefore, g_colorCustom, sizeof(customBefore));
        bool const chosen = ChooseColor(&cc);
        if (memcmp(customBefore, g_colorCustom, sizeof(customBefore)) != 0) {
            Style_SetThemeModified(); // the custom colors are part of the theme
        }
        if (!chosen) {
            return;
        }

        COLORREF const rgbNew = cc.rgbResult;

        CHAR wchColor[32] = { L'\0' };
        if (length >= 8) {
            switch (Settings.ColorDefHotspot) {
            case 1:
                StringCchPrintfA(wchColor, COUNTOF(wchColor), "#%02X%02X%02X%02X", static_cast<int>(alpha),
                                 static_cast<int>(GetRValue(rgbNew)), static_cast<int>(GetGValue(rgbNew)), static_cast<int>(GetBValue(rgbNew)));
                break;
            case 2:
                StringCchPrintfA(wchColor, COUNTOF(wchColor), "#%02X%02X%02X%02X",
                                 static_cast<int>(GetRValue(rgbNew)), static_cast<int>(GetGValue(rgbNew)), static_cast<int>(GetBValue(rgbNew)),
                                 static_cast<int>(alpha));
                break;
            case 3:
                StringCchPrintfA(wchColor, COUNTOF(wchColor), "#%02X%02X%02X%02X",
                                 static_cast<int>(GetBValue(rgbNew)), static_cast<int>(GetGValue(rgbNew)), static_cast<int>(GetRValue(rgbNew)),
                                 static_cast<int>(alpha));
                break;
            case 0:
            default:
                break;
            }
        } else {
            StringCchPrintfA(wchColor, COUNTOF(wchColor), "#%02X%02X%02X",
                             static_cast<int>(GetRValue(rgbNew)), static_cast<int>(GetGValue(rgbNew)), static_cast<int>(GetBValue(rgbNew)));
        }

        SciCall_SetTargetRange(firstPos, lastPos);
        Sci_ReplaceTargetTestChgHist(length, wchColor);

        EditUpdateVisibleIndicators();
    }
}


//=============================================================================
//
//  _HandleAutoIndent()
//
static void _HandleAutoIndent(int const charAdded)
{
    // TODO: handle indent after '{' and un-indent on '}' in C/C++ ?
    // in CRLF mode handle LF only...
    int const eol_mode = SciCall_GetEOLMode();
    if (((SC_EOL_CRLF == eol_mode) && (charAdded != '\r')) || (SC_EOL_CRLF != eol_mode)) {
        DocLn const iCurLine = Sci_GetCurrentLineNumber();

        // Move bookmark along with line if inserting lines (pressing return within indent area of line) because Scintilla does not do this for us
        if (iCurLine > 0) {
            //~DocPos const iPrevLineLength = Sci_GetNetLineLength(iCurLine - 1);
            if (SciCall_GetLineEndPosition(iCurLine - 1) == SciCall_GetLineIndentPosition(iCurLine - 1)) {
                int const bitmask = SciCall_MarkerGet(iCurLine - 1) & ALL_MARKERS_BITMASK();
                if (bitmask) {
                    UserMarkerDeleteAll(iCurLine - 1);
                    SciCall_MarkerAddSet(iCurLine, bitmask);
                }
            }

            //~if (iLineLength <= 2)
            {
                DocLn const  iPrevLine       = iCurLine - 1;
                DocPos const iPrevLineLength = SciCall_LineLength(iPrevLine);
                auto* const  pLineBuf        = static_cast<char*>(AllocMem(iPrevLineLength + 1, HEAP_ZERO_MEMORY));
                if (pLineBuf) {
                    SciCall_GetLine_Safe(iPrevLine, pLineBuf);
                    for (char* pPos = pLineBuf; *pPos; pPos++) {
                        if ((*pPos != ' ') && (*pPos != '\t')) {
                            *pPos = '\0';
                            break;
                        }
                    }
                    if (*pLineBuf) {
                        SciCall_AddText(static_cast<DocPos>(StringCchLenA(pLineBuf, SizeOfMem(pLineBuf))), pLineBuf);
                    }
                    FreeMem(pLineBuf);
                }
            }
        }
    }
}


//=============================================================================
//
//  _HandleAutoCloseTags()
//
static void _HandleAutoCloseTags()
{
    if (Sci_IsMultiSelection()) {
        return;
    }
    /// int const lexerID = SciCall_GetLexer();
    /// if (lexerID == SCLEX_HTML || lexerID == SCLEX_XML)
    DocPos const maxSearchBackward = 8192;
    DocLn const  vis1stLine = SciCall_GetFirstVisibleLine();
    DocPos const iCurPos = SciCall_GetCurrentPos();
    DocPos const iHelper = iCurPos - maxSearchBackward;
    DocPos const iStartPos = std::max<DocPos>(0, iHelper);
    DocPos const iSize = iCurPos - iStartPos;

    if (iSize >= 3) {

        const char* const pBegin = SciCall_GetRangePointer(iStartPos, iSize);

        if (pBegin[iSize - 2] != '/') {
            const char* pCur = &pBegin[iSize - 2];
            while (pCur > pBegin && *pCur != '<' && *pCur != '>') {
                --pCur;
            }

            size_t cchIns = 2;
            char replaceBuf[SMALL_BUFFER];
            StringCchCopyA(replaceBuf, COUNTOF(replaceBuf), "</");

            if (*pCur == '<') {
                ++pCur;
                while ((StrChrA(":_-.", *pCur) || IsCharAlphaNumericA(*pCur)) && (cchIns < (COUNTOF(replaceBuf) - 2))) {
                    replaceBuf[cchIns++] = *pCur++;
                }
            }
            replaceBuf[cchIns++] = '>';
            replaceBuf[cchIns] = '\0';

            // except tags w/o closing tags
            const char* const nonClosingTags[9] = { "</base>", "</bgsound>", "</br>", "</embed>", "</hr>", "</img>", "</input>", "</link>", "</meta>" };
            int const         cntCount = COUNTOF(nonClosingTags);

            bool isNonClosingTag = false;
            for (int i = 0; ((i < cntCount) && !isNonClosingTag); ++i) {
                isNonClosingTag = StrEqualsAsciiI(replaceBuf, nonClosingTags[i]);
            }
            if ((cchIns > 3) && !isNonClosingTag) {
                EditReplaceSelection(replaceBuf, false);
                SciCall_GotoPos(iCurPos);
                SciCall_SetFirstVisibleLine(vis1stLine);
            }
        }
    }
}


//=============================================================================
//
//  _HandleInsertCheck()
//

static inline void _SaveSelectionToBuffer()
{
    if (!s_SelectionBuffer) {
        return;
    }
    if (Sci_IsMultiOrRectangleSelection()) {
        s_SelectionBuffer[0] = '\0';
        s_SelectionBuffer[1] = 'X';
        return;
    }
    size_t const len = SciCall_GetSelText(nullptr);
    if ((len + 3) > SizeOfMem(s_SelectionBuffer)) {
        auto* const grown = static_cast<char*>(ReAllocMem(s_SelectionBuffer, len + 3, HEAP_ZERO_MEMORY));
        if (!grown) {
            // keeps the old block; as for a multi-selection, a typed quote or bracket replaces the selection without enclosing it
            s_SelectionBuffer[0] = '\0';
            s_SelectionBuffer[1] = 'X';
            return;
        }
        s_SelectionBuffer = grown;
    }
    Sci_GetSelectionTextN(&s_SelectionBuffer[1], SizeOfMem(s_SelectionBuffer) - 2);
    s_SelectionBuffer[0] = s_SelectionBuffer[1];
}

static inline DocPos _EncloseSelectionBuffer(const char op, const char cl)
{
    if (!s_SelectionBuffer) {
        return 0;
    }
    if (s_SelectionBuffer[0] == '\0' && s_SelectionBuffer[1] == 'X') {
        // IsMultiOrRectangleSelection:
        s_SelectionBuffer[0] = op;
        s_SelectionBuffer[1] = '\0';
        return 1;
    }
    size_t len = s_SelectionBuffer ? strlen(s_SelectionBuffer) : 0;
    len += (len ? 0 : 1); // empty correction
    s_SelectionBuffer[0] = op;
    s_SelectionBuffer[len++] = cl;
    s_SelectionBuffer[len] = '\0';
    return len;
}

static inline void _HandleInsertCheck(const SCNotification* const scn)
{
    if (Sci_IsMultiOrRectangleSelection() || !scn || !(scn->text)) {
        return;
    }
    if (Settings.AutoCloseQuotes) {
        if (scn->length == 1) {
            DocPos len = 0;
            switch (scn->text[0]) {
            case '"':
                if (Sci_GetCurrChar() == '"') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                else {
                    len = _EncloseSelectionBuffer('"', '"');
                }
                break;
            case '\'':
                if (Sci_GetCurrChar() == '\'') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                else {
                    len = _EncloseSelectionBuffer('\'', '\'');
                }
                break;
            case '`':
                if (Sci_GetCurrChar() == '`') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                else {
                    len = _EncloseSelectionBuffer('`', '`');
                }
                break;
            default:
                break;
            }
            if (len) {
                SciCall_ChangeInsertion(len, s_SelectionBuffer);
                if (len == 2) {
                    SciCall_PostMsg(SCI_CHARLEFT, 0, 0);
                }
            }
        }
    }
    if (Settings.AutoCloseBrackets) {
        if (scn->length == 1) {
            DocPos len = 0;
            switch (scn->text[0]) {
            case '[':
                len = _EncloseSelectionBuffer('[', ']');
                break;
            case '{':
                len = _EncloseSelectionBuffer('{', '}');
                break;
            case '(':
                len = _EncloseSelectionBuffer('(', ')');
                break;
            case ')':
                if (Sci_GetCurrChar() == ')') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                break;
            case '}':
                if (Sci_GetCurrChar() == '}') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                break;
            case ']':
                if (Sci_GetCurrChar() == ']') {
                    SciCall_ChangeInsertion(0, ""); // clear
                    SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                }
                break;
            default:
                break;
            }
            if (len) {
                SciCall_ChangeInsertion(len, s_SelectionBuffer);
                if (len == 2) {
                    SciCall_PostMsg(SCI_CHARLEFT, 0, 0);
                }
            }
        }
    }
}

static inline void _HandleDeleteCheck(const SCNotification* const scn)
{
    if (Settings.AutoCloseQuotes) {
        if (scn->length == 1) {
            bool       bDelPair = false;
            char const chrAfter = SciCall_GetCharAt(scn->position);
            switch (scn->text[0]) {
            case '"':
                if (chrAfter == '"')
                    bDelPair = true;
                break;
            case '\'':
                if (chrAfter == '\'')
                    bDelPair = true;
                break;
            case '`':
                if (chrAfter == '`')
                    bDelPair = true;
                break;
            default:
                break;
            }
            if (bDelPair) {
                SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                SciCall_PostMsg(SCI_DELETEBACK, 0, 0);
            }
        }
    }

    if (Settings.AutoCloseBrackets) {
        if (scn->length == 1) {
            bool       bDelPair = false;
            char const chrAfter = SciCall_GetCharAt(scn->position);         
            switch (scn->text[0]) {
            case '[':
                if (chrAfter == ']')
                    bDelPair = true;
                break;
            case '{':
                if (chrAfter == '}')
                    bDelPair = true;
                break;
            case '(':
                if (chrAfter == ')')
                    bDelPair = true;
                break;
            default:
                break;
            }
            if (bDelPair) {
                SciCall_PostMsg(SCI_CHARRIGHT, 0, 0);
                SciCall_PostMsg(SCI_DELETEBACK, 0, 0);
            }
        }       
    }
}


#if 0
//=============================================================================
//
//   _IsIMEOpenInNoNativeMode()
//
static bool  _IsIMEOpenInNoNativeMode()
{
    bool result = false;
    HIMC const himc = ImmGetContext(Globals.hwndEdit);
    if (himc) {
        if (ImmGetOpenStatus(himc)) {
            DWORD dwConversion = IME_CMODE_ALPHANUMERIC, dwSentence = 0;
            if (ImmGetConversionStatus(himc, &dwConversion, &dwSentence)) {
                result = (dwConversion != IME_CMODE_ALPHANUMERIC);
            }
        }
        ImmReleaseContext(Globals.hwndEdit, himc);
    }
    return result;
}
#endif



//=============================================================================
//
//  MsgNotifyLean() - Handles WM_NOTIFY (only absolute neccessary events)
//
//  !!! Set correct SCI_SETMODEVENTMASK in _InitializeSciEditCtrl()
//

inline static LRESULT _MsgNotifyLean(const SCNotification* const scn, bool* bModified)
{

    const auto* const pnmh = reinterpret_cast<const NMHDR*>(scn);

    // --- check only mandatory events (must be fast !!!) ---
    if (pnmh->idFrom != IDC_EDIT) {
        return FALSE;
    }

    switch (pnmh->code) {

    case SCN_MODIFIED: {
        *bModified = false; // init
        int const iModType = scn->modificationType;
        if ((iModType & SC_MULTISTEPUNDOREDO) && !(iModType & SC_LASTSTEPINUNDOREDO)) {
            return TRUE; // wait for last step in multi-step-undo/redo
        }
        bool const bInUndoRedoStep = (iModType & (SC_PERFORMED_UNDO | SC_PERFORMED_REDO));
        if (iModType & SC_MOD_INSERTCHECK) {
            if (!bInUndoRedoStep) {
                if (Settings.SplitUndoTypingSeqOnLnBreak && (scn->length > 0) && ((scn->text[0] == '\r') || (scn->text[0] == '\n'))) {
                    // split the undo transaction BEFORE the line break, so the next transaction
                    // will include both the line break and subsequent auto indentation.
                    _SplitUndoTransaction();
                }
                _HandleInsertCheck(scn);
            }
        }
        if (iModType & (SC_MOD_BEFOREINSERT | SC_MOD_BEFOREDELETE)) {
            *bModified = false; // not yet
            if (!bInUndoRedoStep) {
                if (SciCall_GetUndoSequence() <= 1) {
                    _SaveSelectionToBuffer();
                    bool const bSelEmpty = SciCall_IsSelectionEmpty();
                    bool const bIsMultiRectSel = Sci_IsMultiOrRectangleSelection();
                    // TODO: @@@ Find reason for why this NOP workaround is needed:
                    if (!bSelEmpty && bIsMultiRectSel) {
                        // need to trigger SCI:InvalidateCaret()
                        bool const bAddSelTyping = SciCall_GetAdditionalSelectionTyping();
                        //~SciCall_SetAdditionalSelectionTyping(!bAddSelTyping); // v5.1.1: no check for change, so:
                        SciCall_SetAdditionalSelectionTyping(bAddSelTyping);
                    }
                }
            }
        }
        else if (iModType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)) {
            if (!bInUndoRedoStep) {
                if (iModType & SC_MOD_DELETETEXT) {
                    _HandleDeleteCheck(scn);
                }
            }
            *bModified = true;
            _ReportEditFailure(true);
        }
        if (*bModified) {
            LONG64 const timeout = Settings2.UndoTransactionTimeout;
            if (timeout != 0LL) {
                if (!bInUndoRedoStep) {
                    _DelaySplitUndoTransaction(std::max<long long>(_MQ_IMMEDIATE, timeout));
                }
            }
        }
    } break;

    case SCN_SAVEPOINTREACHED: {
        SetSaveDone();
    } break;

    case SCN_SAVEPOINTLEFT: {
        SetSaveNeeded(false);
    } break;

    case SCN_MODIFYATTEMPTRO: {
        if (FocusedView.HideNonMatchedLines) {
            EditToggleView(Globals.hwndEdit);
        }
        else {
            if ((Settings.DocViewOnlyMode || Flags.bDocViewOnlyFromFileAttr) && !FileWatching.MonitoringLog
                && !IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONINFORMATION, Constants.SuppressKey.QuietKeepReadonlyLock, IDS_MUI_DOCUMENT_VIEWONLY))) {
                SendWMCommand(Globals.hwndMain, IDM_VIEW_VIEWONLY);
            }
            else {
                AttentionBeep(MB_YESNO | MB_ICONINFORMATION);
            }
        }
    } break;

    default:
        break;

    } // switch
    return TRUE;
}


//=============================================================================
//
//  _MsgNotifyFromEdit() - Handles WM_NOTIFY (only absolute neccessary events)
//
//  !!! Set correct SCI_SETMODEVENTMASK in _InitializeSciEditCtrl()
//
static LRESULT _MsgNotifyFromEdit(HWND hwnd, const SCNotification* const scn)
{
    const auto* const pnmh = reinterpret_cast<const NMHDR*>(scn);

    static int _s_indic_click_modifiers = SCMOD_NORM;

    bool bModified = false;
    LRESULT const resMN = _MsgNotifyLean(scn, &bModified);

    switch (pnmh->code) {
    // not send
    //~ case SCN_KEY:
    
    // unused:
    case SCN_HOTSPOTCLICK:
    case SCN_HOTSPOTDOUBLECLICK:
    case SCN_HOTSPOTRELEASECLICK:
        return FALSE;


    case SCN_MODIFIED: {
        /// bModified = set in _MsgNotifyLean() !
        /// NOTE: Mark-Occurrences/visible-indicator refresh and margin-width
        /// update are intentionally NOT done here on every single rapid
        /// SCN_MODIFIED event anymore. Since Scintilla 5.6.6, SCN_UPDATEUI
        /// carries coalesced SC_UPDATE_TEXT / SC_UPDATE_LINE_COUNT flags that
        /// fire once per UI-update cycle instead of once per raw edit (see
        /// SCN_UPDATEUI case below) - cheaper for multi-cursor / bulk edits.
        if (bModified) {
            int const iModType = scn->modificationType;
            if (scn->linesAdded != 0) {
                EditBookmarkAdjustNavigation(SciCall_LineFromPosition(scn->position), scn->linesAdded);
            }
            if (s_bInMultiEditMode && !(iModType & SC_MULTILINEUNDOREDO)) {
                if (!Sci_IsMultiSelection()) {
                    SciCall_SetIndicatorCurrent(INDIC_NP3_MULTI_EDIT);
                    SciCall_IndicatorClearRange(0, Sci_GetDocEndPosition());
                    s_bInMultiEditMode = false;
                }
            }
        }
        return resMN;
    }


    case SCN_AUTOCSELECTION: {
        switch (scn->listCompletionMethod) {
        case SC_AC_TAB:
        case SC_AC_COMMAND:
        case SC_AC_DOUBLECLICK:
            // accepted
            break;

        case SC_AC_FILLUP:
            // see: SciCall_AutoCSetFillups() -> accepted
            break;

        case SC_AC_NEWLINE:
            if (!EditCheckNewLineInACFillUps()) {
                SciCall_AutoCCancel(); // rejected
                SciCall_PostMsg(SCI_NEWLINE, 0, 0);
            }
            break;

        default:
            SciCall_AutoCCancel(); // rejected
            break;
        }
    }
    break;


    case SCN_STYLENEEDED: { 
        // this event needs SCI_SETLEXER(SCLEX_CONTAINER)
        //~EditUpdateIndicators(SciCall_GetEndStyled(), scn->position, false);
    }
    break;


    case SCN_UPDATEUI: {
        static DocPos selCnt = 0;

        int const iUpd = scn->updated;

        if (iUpd & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT)) {
            // Brace Match
            if (Settings.MatchBraces) {
                EditMatchBrace(Globals.hwndEdit);
            }
            bool bMarkOccUpdated = false;
            if (iUpd & SC_UPDATE_SELECTION) {
                // clear marks only, if selection changed
                if (IsMarkOccurrencesEnabled()) {
                    bool const bValidSel = !SciCall_IsSelectionEmpty() && !Sci_IsMultiOrRectangleSelection();
                    if (bValidSel || Settings.MarkOccurrencesCurrentWord) {
                        MarkAllOccurrences(-1, true);
                        bMarkOccUpdated = true;
                    } else {
                        if (Globals.iMarkOccurrencesCount) {
                            EditClearAllOccurrenceMarkers(Globals.hwndEdit);
                        }
                    }
                }
                DocPos const selDiff = (SciCall_GetSelectionEnd() - SciCall_GetSelectionStart());
                if (selDiff != selCnt) {
                    selCnt = selDiff;
                    UpdateToolbar();
                }
            }
            // Scintilla 5.6.6+: coalesced per-UI-update text/line-count refresh,
            // replacing the former per-edit work in the rapid SCN_MODIFIED handler.
            if (iUpd & SC_UPDATE_TEXT) {
                if (IsWindow(Globals.hwndDlgFindReplace)) {
                    PostWMCommand(Globals.hwndDlgFindReplace, IDC_DOC_MODIFIED);
                } else if (!bMarkOccUpdated && IsMarkOccurrencesEnabled()) {
                    MarkAllOccurrences(-1, true);
                }
                // Scintilla 5.6.6 delivers scn->position = earliest changed
                // position since the last SCN_UPDATEUI. Skip the (regex-heavy)
                // visible-hotspot refresh when that change lies entirely below
                // the visible viewport (it cannot affect on-screen indicators).
                DocPos const chgPos = scn->position;
                DocLn const iLastVisLn = std::min<DocLn>(SciCall_DocLineFromVisible(SciCall_GetFirstVisibleLine()) + SciCall_LinesOnScreen(), Sci_GetLastDocLineNumber());
                DocPos const iLastVisPos = SciCall_GetLineEndPosition(iLastVisLn);
                if ((chgPos < 0) || (chgPos <= iLastVisPos)) {
                    _DelayUpdateVisibleIndicators(_MQ_FAST);
                }
            }
            if (iUpd & SC_UPDATE_LINE_COUNT) {
                UpdateMargins(false);
            }
            if (iUpd & SC_UPDATE_CONTENT) {
                UpdateTitlebar(Globals.hwndMain);
                //~ Style and Marker are handled via the SC_UPDATE_TEXT branch above
                //~ (command events are disabled: SciCall_SetCommandEvents(false)).
            }
            UpdateStatusbar(false);

        } else if (iUpd & SC_UPDATE_V_SCROLL) {

            if (IsMarkOccurrencesEnabled() && Settings.MarkOccurrencesMatchVisible) {
                MarkAllOccurrences(-1, false);
            }
            _DelayUpdateVisibleIndicators(_MQ_FAST);
        }
    }
    break;


    case SCN_DWELLSTART:
    case SCN_DWELLEND: {
        HandleDWellStartEnd(scn->position, pnmh->code);
    }
    break;


    case SCN_DOUBLECLICK: {
        HandleHotSpotURLClicked(scn->position, SELECT_HYPERLINK); // COPY_HYPERLINK
    }
    break;


    case SCN_CALLTIPCLICK: {
        if (prevCaretPosition >= 0) {
            //~HandleHotSpotURLClicked(SciCall_CallTipPosStart(), OPEN_WITH_BROWSER);
            HandleHotSpotURLClicked(prevCaretPosition, OPEN_WITH_BROWSER);
        }
    }
    break;


    case SCN_INDICATORCLICK: {
        _s_indic_click_modifiers = scn->modifiers;
    }
    break;


    case SCN_INDICATORRELEASE: {
        if (SciCall_IndicatorValueAt(INDIC_NP3_HYPERLINK, scn->position) > 0) {
            bool const bIsNoSel = Sci_IsSingleSelection() && SciCall_IsSelectionEmpty();
            if ((_s_indic_click_modifiers & SCMOD_ALT) && bIsNoSel)
            {
                if (_s_indic_click_modifiers & SCMOD_CTRL) {
                    HandleHotSpotURLClicked(scn->position, OPEN_NEW_NOTEPAD3);
                } else {
                    HandleHotSpotURLClicked(scn->position, OPEN_IN_NOTEPAD3);
                }
            } else if (_s_indic_click_modifiers & SCMOD_CTRL) {
                // Ctrl+Shift+Click → open in background (browser behind, Notepad3 stays active)
                HYPERLINK_OPS const op = (_s_indic_click_modifiers & SCMOD_SHIFT)
                    ? (OPEN_WITH_BROWSER | OPEN_BACKGROUND)
                    : OPEN_WITH_BROWSER;
                HandleHotSpotURLClicked(scn->position, op); // if applicable (file://)
            }
        } else if (SciCall_IndicatorValueAt(INDIC_NP3_COLOR_DEF, scn->position) > 0) {
            if (_s_indic_click_modifiers & SCMOD_CTRL) {
                HandleColorDefClicked(Globals.hwndEdit, scn->position);
            }
        }
        _s_indic_click_modifiers = SCMOD_NORM;
    }
    break;


    case SCN_CHARADDED: {
        int const ich = scn->ch;
        Sci_CallTipCancelEx();

        //if (IsMouseVanish()) {
        //    showMouseCursor(false);
        //}

        if (Sci_IsMultiSelection()) {
            SciCall_SetIndicatorCurrent(INDIC_NP3_MULTI_EDIT);
            DocPosU const selCount = SciCall_GetSelections();
            for (DocPosU s = 0; s < selCount; ++s) {
                DocPos const pos = SciCall_GetSelectionNStart(s);
                SciCall_IndicatorFillRange(SciCall_PositionBefore(pos), 1);
            }
            s_bInMultiEditMode = true;
        }

        switch (ich) {
        case '\r':
        case '\n':
            if (Settings.AutoIndent) {
                _HandleAutoIndent(ich);
            }
            break;
        case '>':
            if (Settings.AutoCloseTags) {
                _HandleAutoCloseTags();
            }
            break;
        case '?':
            _EvalTinyExpr(true);
            break;
        default:
            break;
        }

        if ((Settings.AutoCompleteWords || Settings.AutoCLexerKeyWords)) {
            if (!EditAutoCompleteWord(Globals.hwndEdit, false)) {
                return FALSE;
            }
        }
    }
    break;

    case SCN_AUTOCCHARDELETED:
        if ((Settings.AutoCompleteWords || Settings.AutoCLexerKeyWords)) {
            if (!EditAutoCompleteWord(Globals.hwndEdit, false)) {
                return FALSE;
            }
        }
        break;


    case SCN_NEEDSHOWN: {
        DocLn const iFirstLine = SciCall_LineFromPosition(scn->position);
        DocLn const iLastLine = SciCall_LineFromPosition(scn->position + scn->length - 1);
        for (DocLn i = iFirstLine; i <= iLastLine; ++i) {
            if (!SciCall_GetLineVisible(i)) {
                SciCall_EnsureVisible(i);
            }
        }
        EditUpdateVisibleIndicators();
    }
    break;


    case SCN_MARGINCLICK: {
        switch (scn->margin) {
        case MARGIN_SCI_FOLDING:
            EditFoldClick(SciCall_LineFromPosition(scn->position), scn->modifiers);
            break;
        case MARGIN_SCI_BOOKMRK:
            EditBookmarkToggle(Globals.hwndEdit, SciCall_LineFromPosition(scn->position), scn->modifiers);
            break;
        case MARGIN_SCI_CHGHIST:
        case MARGIN_SCI_LINENUM:
        //~SciCall_GotoLine(SciCall_LineFromPosition(scn->position));
        // fallthrough
        default:
            return FALSE; // not swallowed
        }
    }
    break;


    case SCN_MARGINRIGHTCLICK: {
        POINT const pt = { -1, -1 };
        MsgContextMenu(hwnd, SCN_MARGINRIGHTCLICK, MAKEWPARAM(pt.x, pt.y), reinterpret_cast<LPARAM>(scn));
    }
    break;


    // ~~~ Not used in Windows ~~~
    // see: CMD_ALTUP / CMD_ALTDOWN
    //case SCN_KEY:
    //  // Also see the corresponding patch in scintilla\src\Editor.cxx
    //  FoldAltArrow(scn->ch, scn->modifiers);
    //  break;


    case SCN_ZOOM:
        SciCall_SetWhiteSpaceSize(MulDiv(Globals.iWhiteSpaceSize, Globals.iZoomPercent, 100));
        SciCall_SetCaretLineFrame(MulDiv(Globals.iCaretOutLineFrameSize, Globals.iZoomPercent, 100));
        UpdateToolbar();
        UpdateMargins(true);
        break;

    default:
        return FALSE; // not swallowed
    }
    return TRUE; // swallowed
}



//=============================================================================
//
//  MsgNotify() - Handles WM_NOTIFY
//
//  !!! Set correct SCI_SETMODEVENTMASK in _InitializeSciEditCtrl()
//
static bool s_tb_reset_already = false;

LRESULT MsgNotify(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(wParam);
    LRESULT result = FALSE;

    const SCNotification* const scn = reinterpret_cast<SCNotification*>(lParam);
    const auto* const pnmh = reinterpret_cast<const NMHDR*>(scn);
    if (pnmh->idFrom == IDC_EDIT && pnmh->code == SCN_MODIFIED &&
        (scn->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))) {
        ++Globals.documentRevision;
    }

    static bool s_running = false;
    if (s_running) {
        return result;
    }
    ReentryGuard const reentryGuard(s_running);

    switch (pnmh->idFrom) {

    case IDC_EDIT: {
        bool bModified = false;
        result = NotifyDocChanged() ? _MsgNotifyFromEdit(hwnd, scn) : _MsgNotifyLean(scn, &bModified);
    } break;

    // ------------------------------------------------------------------------

    case IDC_TOOLBAR:

        switch (pnmh->code) {
        case TBN_QUERYDELETE:
        case TBN_QUERYINSERT:
            // (!) must exist and return true
            result = TRUE;
            break;

        case TBN_BEGINADJUST:
            s_tb_reset_already = false;
            break;

        case TBN_GETBUTTONINFO: {
            if (static_cast<size_t>((reinterpret_cast<LPTBNOTIFY>(lParam))->iItem) < COUNTOF(s_tbbMainWnd)) {
                WCHAR tch[SMALL_BUFFER] = { L'\0' };
                GetLngString(s_tbbMainWnd[(reinterpret_cast<LPTBNOTIFY>(lParam))->iItem].idCommand, tch, COUNTOF(tch));
                StringCchCopyN((reinterpret_cast<LPTBNOTIFY>(lParam))->pszText, (reinterpret_cast<LPTBNOTIFY>(lParam))->cchText, tch, (reinterpret_cast<LPTBNOTIFY>(lParam))->cchText);
                CopyMemory(&(reinterpret_cast<LPTBNOTIFY>(lParam))->tbButton, &s_tbbMainWnd[(reinterpret_cast<LPTBNOTIFY>(lParam))->iItem], sizeof(TBBUTTON));
                result = TRUE;
            }
        } 
        break;

        case TBN_RESET: {
            auto const count = static_cast<int>(SendMessage(Globals.hwndToolbar, TB_BUTTONCOUNT, 0, 0));
            for (int i = 0; i < count; i++) {
                SendMessage(Globals.hwndToolbar, TB_DELETEBUTTON, 0, 0);
            }
            if (s_tb_reset_already) {
                if (Toolbar_SetButtons(Globals.hwndToolbar, IDT_FILE_NEW, Defaults.ToolbarButtons, s_tbbMainWnd, COUNTOF(s_tbbMainWnd)) == 0) {
                    SendMessage(Globals.hwndToolbar, TB_ADDBUTTONS, COUNTOF(s_tbbMainWnd), reinterpret_cast<LPARAM>(s_tbbMainWnd));
                }
            } else {
                if (Toolbar_SetButtons(Globals.hwndToolbar, IDT_FILE_NEW, Settings.ToolbarButtons, s_tbbMainWnd, COUNTOF(s_tbbMainWnd)) == 0) {
                    SendMessage(Globals.hwndToolbar, TB_ADDBUTTONS, COUNTOF(s_tbbMainWnd), reinterpret_cast<LPARAM>(s_tbbMainWnd));
                }
            }
            s_tb_reset_already = !s_tb_reset_already;
        }
        break;

        case TBN_ENDADJUST:
            UpdateToolbar();
            result = TRUE;
            break;

        case NM_CUSTOMDRAW: {
            auto const lpNMTBCustomDraw = reinterpret_cast<LPNMTBCUSTOMDRAW>(lParam);
            result = CDRF_DODEFAULT;
            switch (lpNMTBCustomDraw->nmcd.dwDrawStage) {
            case CDDS_PREPAINT:
                result = CDRF_NOTIFYITEMDRAW;
                break;
            case CDDS_ITEMPREPAINT: {
                //~HDC const hdc = lpNMTBCustomDraw->nmcd.hdc;
                //~if (hdc) {
                //~  SetBkColor(hdc, GetModeBtnfaceColor(UseDarkMode()));
                //~  SetTextColor(hdc, GetModeTextColor(UseDarkMode()));
                //~}
                lpNMTBCustomDraw->clrBtnFace = GetModeBtnfaceColor(UseDarkMode());
                lpNMTBCustomDraw->clrText = GetModeTextColor(UseDarkMode());
                result = TBCDRF_USECDCOLORS;
            }
            break;

            default:
                break;
            }
        }
        break;

        default:
            break;
        }

        break;

    // ------------------------------------------------------------------------

    case IDC_STATUSBAR:
        result = TRUE;
        switch(pnmh->code) {
        case NM_CLICK: { // single click
            auto const pnmm = reinterpret_cast<LPNMMOUSE>(lParam);
            
            if (pnmm->dwItemSpec >= g_vSBSOrder.size()) {
                break;
            }
            switch (g_vSBSOrder[pnmm->dwItemSpec]) {
            case STATUS_EOLMODE: {
                if (Globals.bDocHasInconsistentEOLs) {

                    int const eol_mode = SciCall_GetEOLMode();

                    int const  eol_cmd  = (eol_mode == SC_EOL_CRLF) ? IDM_LINEENDINGS_CRLF :
                                          ((eol_mode == SC_EOL_CR) ? IDM_LINEENDINGS_CR : IDM_LINEENDINGS_LF);

                    UINT const msgid    = (eol_mode == SC_EOL_CRLF) ? IDS_MUI_EOLMODENAME_CRLF :
                                          ((eol_mode == SC_EOL_CR) ? IDS_MUI_EOLMODENAME_CR : IDS_MUI_EOLMODENAME_LF);

                    WCHAR wch[64] = {L'\0'};
                    GetLngString(msgid, wch, COUNTOF(wch));
                    if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_WARN_NORMALIZE_EOLS, wch))) {
                        PostWMCommand(hwnd, eol_cmd);
                    }
                }
            }
            break;

            case STATUS_TINYEXPR:
                // Defer the copy by one double-click interval so a follow-up dblclk
                // (which cycles output mode) cancels it instead of copying first.
                SetTimer(hwnd, ID_TINYEXPRCOPYTIMER, GetDoubleClickTime(), TinyExprCopyTimerProc);
                break;

            default:
                result = FALSE;
                break;
            }
        }
        break;

        case NM_DBLCLK: { // double click
            auto const pnmm = reinterpret_cast<LPNMMOUSE>(lParam);
            result = TRUE;
            switch (g_vSBSOrder[pnmm->dwItemSpec]) {
            case STATUS_DOCLINE:
            case STATUS_DOCCOLUMN:
                PostWMCommand(hwnd, IDM_EDIT_GOTOLINE);
                break;

            case STATUS_CODEPAGE:
                PostWMCommand(hwnd, IDM_ENCODING_SELECT);
                break;

            case STATUS_EOLMODE: {
                int const eol_mode = (SciCall_GetEOLMode() + 1) % 3;
                // skip unusual CR-only mode; should be explicitly set by menu or dialog only, so:
                int const eol_cmd = (eol_mode == SC_EOL_CRLF) ? IDM_LINEENDINGS_CRLF : IDM_LINEENDINGS_LF;
                                    //~((eol_mode == SC_EOL_CR) ? IDM_LINEENDINGS_CR : IDM_LINEENDINGS_LF);
                PostWMCommand(hwnd, eol_cmd);
            }
            break;

            case STATUS_OVRMODE:
                if (s_flagPasteBoard) {
                    PostWMCommand(hwnd, IDM_EDIT_TOGGLE_PASTEBOARD);
                } else {
                    PostWMCommand(hwnd, CMD_VK_INSERT);
                }
                break;

            case STATUS_2ND_DEF:
                PostWMCommand(hwnd, IDM_VIEW_USE2NDDEFAULT);
                break;

            case STATUS_LEXER:
                PostWMCommand(hwnd, IDM_VIEW_SCHEME);
                break;

            case STATUS_TINYEXPR:
                KillTimer(hwnd, ID_TINYEXPRCOPYTIMER); // cancel pending single-click copy
                s_iTinyExprOutMode = static_cast<TE_OUT_MODE_T>((s_iTinyExprOutMode + 1) % TE_OUT_MODE_COUNT);
                UpdateStatusbar(true);
                break;

            default:
                result = FALSE;
                break;
            }
        }
        break;

        case NM_RCLICK: {
            POINT pt = { -1, -1 };
            GetCursorPos(&pt);
            MsgContextMenu(hwnd, 0, reinterpret_cast<WPARAM>(Globals.hwndStatus), MAKELPARAM(pt.x, pt.y));
        } break;

        default:
            break;
        }
        break;

    // ------------------------------------------------------------------------

    default:
        switch(pnmh->code) {
        // ToolTip
        case TTN_NEEDTEXT:
            if (!((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->uFlags & TTF_IDISHWND)) {
                WCHAR tch[SMALL_BUFFER] = { L'\0' };
                GetLngString(static_cast<UINT>(pnmh->idFrom),tch,COUNTOF(tch));
                WCHAR* pttText = (reinterpret_cast<LPTOOLTIPTEXT>(lParam))->szText;
                size_t const ttLen = COUNTOF((reinterpret_cast<LPTOOLTIPTEXT>(lParam))->szText);
                StringCchCopyN(pttText, ttLen, tch,COUNTOF(tch));
                result = TRUE;
            }
            break;

        default:
            break;
        }
        break;
    }

    return result;
}


//=============================================================================
//
//  ParseCommandLine()
//


// -----------------------------------------------------------------------------

DWORD ParseCommandLine()
{
    s_argFilePath.clear();

    LPWSTR lpCmdLine = GetCommandLine();
    if (StrIsEmpty(lpCmdLine)) {
        return ERROR_SUCCESS;
    }

    // Good old console can also send args separated by Tabs
    StrTab2Space(lpCmdLine);

    size_t const commandLength = StringCchLenW(lpCmdLine, 0);
    if (commandLength > static_cast<size_t>(INT_MAX) - 2) { return ERROR_INSUFFICIENT_BUFFER; }
    size_t const len = commandLength + 2;
    std::wstring argumentBuffer1;
    std::wstring argumentBuffer2;
    std::wstring argumentBuffer3;
    argumentBuffer1.resize(len, L'\0');
    argumentBuffer2.resize(len, L'\0');
    argumentBuffer3.resize(len, L'\0');
    LPWSTR const lp1 = argumentBuffer1.data();
    LPWSTR const lp2 = argumentBuffer2.data();
    LPWSTR const lp3 = argumentBuffer3.data();
    DWORD error = ERROR_SUCCESS;

    //assert(!"ParseCommandLine() - ATTACH DEBUGGER NOW");

    // Start with 2nd argument
    ExtractFirstArgument(lpCmdLine, lp1, lp3, static_cast<int>(len));

    bool bContinue = true;
    bool bIsFileArg = false;
    s_flagSetEncoding = CPI_NONE;

    while (bContinue && ExtractFirstArgument(lp3, lp1, lp2, static_cast<int>(len))) {
        // options
        size_t const lp3_len = StringCchLenW(lp3, len);
        bIsFileArg = bIsFileArg || ((lp3[0] == L'"') && (lp3[lp3_len - 1] == L'"'));
        if (!bIsFileArg && (lp1[0] == L'+') && (lp1[1] == L'\0')) {
            Globals.CmdLnFlag_MultiFileArg = 2;
            bIsFileArg = true;
            StringCchCopy(lp3, len, lp2); // next arg
        }
        else if (!bIsFileArg && (lp1[0] == L'-') && (lp1[1] == L'\0')) {
            Globals.CmdLnFlag_MultiFileArg = 1;
            bIsFileArg = true;
            StringCchCopy(lp3, len, lp2); // next arg
        }
        else if (!bIsFileArg && ((*lp1 == L'/') && (*lp2 == '\0')) && (StrStrW(&lp1[1], L"/") != nullptr)) {
            bIsFileArg = true; // WSL2 filepath (at least 2 slashes needed)
        }
        else if (!bIsFileArg && ((*lp1 == L'/') || (*lp1 == L'-'))) {
            StrLTrimI(lp1, L"-/"); // LeftTrim
            ParseCmdLnOption(lp1, lp2, len);
            bIsFileArg = false;
        }
        else {
            bIsFileArg = true;
        }
        // pathname

        if (bIsFileArg) {
            std::wstring fileBuffer;
            fileBuffer.resize(len, L'\0');
            LPWSTR const lpFileBuf = fileBuffer.data();

            size_t const fileArgLen = StringCchLenW(lp3, len);
            s_cchiFileList = static_cast<int>(StringCchLenW(lpCmdLine, len - 2) - fileArgLen);

            error = _PrepareStartupArgument(lp3);

            std::wstring normalized;
            while (error == ERROR_SUCCESS && (s_cFileList < FILE_LIST_SIZE) && ExtractFirstArgument(lp3, lpFileBuf, lp3, static_cast<int>(len))) {
                _NormalizeStartupPath(normalized, lpFileBuf, Paths.WorkingDirectory.c_str(), true);
                std::wstring quoted;
                Path_AppendQuotedSpaces(quoted, normalized, false);
                s_fileList[s_cFileList].swap(quoted);
                ++s_cFileList;
            }
            bContinue = false;
        }
        // Continue with next argument
        if (bContinue) {
            StringCchCopy(lp3, len, lp2);
        }
    }
    return error;
}

void ParseCmdLnOption(LPWSTR lp1, LPWSTR lp2, const size_t len)
{
    static bool bIsNotepadReplacement = false;

    // Encoding
    cpi_enc_t const encoding = Encoding_MatchW(lp1);

    if (StrEqualsOrdinalI(lp1, L"ANSI") || StrEqualsOrdinalI(lp1, L"A") || StrEqualsOrdinalI(lp1, L"MBCS")) {
        s_flagSetEncoding = CPI_ANSI_DEFAULT;
    }
    else if (StrEqualsOrdinalI(lp1, L"UNICODE") || StrEqualsOrdinalI(lp1, L"W")) {
        s_flagSetEncoding = CPI_UNICODEBOM;
    }
    else if (StrEqualsOrdinalI(lp1, L"UNICODEBE") || StrEqualsOrdinalI(lp1, L"UNICODE-BE")) {
        s_flagSetEncoding = CPI_UNICODEBEBOM;
    }
    else if (StrEqualsOrdinalI(lp1, L"UTF8") || StrEqualsOrdinalI(lp1, L"UTF-8")) {
        s_flagSetEncoding = CPI_UTF8;
    }
    else if (StrEqualsOrdinalI(lp1, L"UTF8SIG") || StrEqualsOrdinalI(lp1, L"UTF-8SIG") ||
             StrEqualsOrdinalI(lp1, L"UTF8SIGNATURE") || StrEqualsOrdinalI(lp1, L"UTF-8SIGNATURE") ||
             StrEqualsOrdinalI(lp1, L"UTF8-SIGNATURE") || StrEqualsOrdinalI(lp1, L"UTF-8-SIGNATURE")) {
        s_flagSetEncoding = CPI_UTF8SIGN;
    }
    // maybe parsed encoding
    else if (Encoding_IsValid(encoding)) {
        s_flagSetEncoding = encoding;
    }
    // EOL Mode
    else if (StrEqualsOrdinalI(lp1, L"CRLF") || StrEqualsOrdinalI(lp1, L"CR+LF")) {
        s_flagSetEOLMode = IDM_LINEENDINGS_CRLF - IDM_LINEENDINGS_CRLF + 1;
    }
    else if (StrEqualsOrdinalI(lp1, L"CR")) {
        s_flagSetEOLMode = IDM_LINEENDINGS_CR - IDM_LINEENDINGS_CRLF + 1;
    }
    else if (StrEqualsOrdinalI(lp1, L"LF")) {
        s_flagSetEOLMode = IDM_LINEENDINGS_LF - IDM_LINEENDINGS_CRLF + 1;
    }
    // Shell integration
    else if (StrStartsWithOrdinalI(lp1, L"appid=")) {
        StringCchCopyN(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID),
            lp1 + CONSTSTRGLEN(L"appid="), len - CONSTSTRGLEN(L"appid="));
        StrTrim(Settings2.AppUserModelID, L" \"");
        if (StrIsEmpty(Settings2.AppUserModelID)) {
            StringCchCopy(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID), _W("Rizonesoft.") _W(SAPPNAME));
        }
    }
    else if (StrStartsWithOrdinalI(lp1, L"sysmru=")) {
        WCHAR wch[16];
        StringCchCopyN(wch, COUNTOF(wch), lp1 + CONSTSTRGLEN(L"sysmru="), COUNTOF(wch));
        StrTrim(wch, L" \"");
        if (*wch == L'1') {
            Globals.CmdLnFlag_ShellUseSystemMRU = 2;
        }
        else {
            Globals.CmdLnFlag_ShellUseSystemMRU = 1;
        }
    }
    // Relaunch elevated
    else if (StrStartsWithOrdinalI(lp1, RELAUNCH_ELEVATED_BUF_ARG)) {
        _PrepareElevatedStartupPath(lp1 + CONSTSTRGLEN(RELAUNCH_ELEVATED_BUF_ARG));
        s_IsThisAnElevatedRelaunch = true;
    }

    else {

        switch (*CharUpper(lp1)) {

        case L'N':
            Globals.CmdLnFlag_ReuseWindow = 1;
            if (*CharUpper(lp1 + 1) == L'S') {
                Globals.CmdLnFlag_SingleFileInstance = 2;
            }
            else {
                Globals.CmdLnFlag_SingleFileInstance = 1;
            }
            break;

        case L'R':
            if (*CharUpper(lp1 + 1) == L'P') {
                Flags.bPreserveFileModTime = true;
            }
            else {
                Globals.CmdLnFlag_ReuseWindow = 2;
                if (*CharUpper(lp1 + 1) == L'S') {
                    Globals.CmdLnFlag_SingleFileInstance = 2;
                }
                else {
                    Globals.CmdLnFlag_SingleFileInstance = 1;
                }
            }
            break;

        case L'F':
            if (*(lp1 + 1) == L'0' || *CharUpper(lp1 + 1) == L'O') {
                Globals.CmdLnFlag_NoIniFile = true;
                Paths.IniFile.clear();
            }
            else {
                bool const besideExe = *(lp1 + 1) == L'X'; // read before the argument replaces the option
                if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                    _PrepareIniFileArgument(lp1, besideExe);
                    Globals.CmdLnFlag_NoIniFile = false;
                }
            }
            break;

        case L'I':
            s_flagStartAsTrayIcon = true;
            break;

        case L'O':
            if (*(lp1 + 1) == L'0' || *(lp1 + 1) == L'-' || *CharUpper(lp1 + 1) == L'O') {
                Globals.CmdLnFlag_AlwaysOnTop = 1;
            }
            else {
                Globals.CmdLnFlag_AlwaysOnTop = 2;
            }
            break;

        case L'P': {
            WCHAR* lp = lp1;
            if (StrStartsWithOrdinalI(lp1, L"POS:")) {
                lp += CONSTSTRGLEN(L"POS:") - 1;
            }
            else if (StrStartsWithOrdinalI(lp1, L"POS")) {
                lp += CONSTSTRGLEN(L"POS") - 1;
            }
            else if (*(lp1 + 1) == L':') {
                lp += 1;
            }
            else if (bIsNotepadReplacement) {
                if (*(lp1 + 1) == L'T') {
                    ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len));
                }
                break;
            }
            if (*(lp + 1) == L'0' || *CharUpper(lp + 1) == L'O') {
                Globals.CmdLnFlag_PosParam = true;
                Globals.CmdLnFlag_WindowPos = 1;
            }
            else if (*CharUpper(lp + 1) == L'D' || *CharUpper(lp + 1) == L'S') {
                Globals.CmdLnFlag_PosParam = true;
                Globals.CmdLnFlag_WindowPos = (StrChrI((lp + 1), L'L')) ? 3 : 2;
            }
            else if (StrChrI(L"FLTRBM", *(lp + 1))) {
                WCHAR* p = (lp + 1);
                Globals.CmdLnFlag_PosParam = true;
                Globals.CmdLnFlag_WindowPos = 0;
                while (*p) {
                    switch (*CharUpper(p)) {
                    case L'F':
                        Globals.CmdLnFlag_WindowPos &= ~(4 | 8 | 16 | 32);
                        Globals.CmdLnFlag_WindowPos |= 64;
                        break;
                    case L'L':
                        Globals.CmdLnFlag_WindowPos &= ~(8 | 64);
                        Globals.CmdLnFlag_WindowPos |= 4;
                        break;
                    case L'R':
                        Globals.CmdLnFlag_WindowPos &= ~(4 | 64);
                        Globals.CmdLnFlag_WindowPos |= 8;
                        break;
                    case L'T':
                        Globals.CmdLnFlag_WindowPos &= ~(32 | 64);
                        Globals.CmdLnFlag_WindowPos |= 16;
                        break;
                    case L'B':
                        Globals.CmdLnFlag_WindowPos &= ~(16 | 64);
                        Globals.CmdLnFlag_WindowPos |= 32;
                        break;
                    case L'M':
                        if (Globals.CmdLnFlag_WindowPos == 0) {
                            Globals.CmdLnFlag_WindowPos |= 64;
                        }
                        Globals.CmdLnFlag_WindowPos |= 128;
                        break;
                    }
                    p = CharNext(p);
                }
            }
            else if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                WININFO   wi = INIT_WININFO;
                int       iMaximize = 0;
                int       iZoom = 0;
                int const itok = swscanf_s(lp1, WINDOWPOS_STRGFORMAT L",%i", &wi.x, &wi.y, &wi.cx, &wi.cy, &wi.dpi, &iMaximize, &iZoom);
                if (itok >= 4 && itok <= 7) { // scan successful
                    Globals.CmdLnFlag_PosParam = true;
                    Globals.CmdLnFlag_WindowPos = 0;
                    if (itok == 4) {
                        wi.dpi = USER_DEFAULT_SCREEN_DPI;
                        iMaximize = 0;
                    }
                    else if (itok == 5) { // maybe DPI or Maxi (old)
                        if (wi.dpi < (USER_DEFAULT_SCREEN_DPI >> 2)) {
                            iMaximize = wi.dpi;
                            wi.dpi = USER_DEFAULT_SCREEN_DPI;
                        }
                        else {
                            iMaximize = 0;
                        }
                    }
                    wi.max = !!iMaximize;
                    if (itok == 7) { // optional zoom (File > New Window)
                        wi.zoom = std::clamp<int>(iZoom, NP3_MIN_ZOOM_PERCENT, NP3_MAX_ZOOM_PERCENT);
                    }
                    g_IniWinInfo = wi; // set window placement
                }
            }
        } break;

        case L'T':
            if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                StringCchCopyN(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), lp1, len);
                s_flagKeepTitleExcerpt = true;
            }
            break;

        case L'C':
            s_flagNewFromClipboard = true;
            break;

        case L'B':
            s_flagPasteBoard = true;
            break;

        case L'E':
            if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                s_flagSetEncoding = Encoding_MatchW(lp1);
            }
            break;

        case L'G':
            if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                int const itok = swscanf_s(lp1, L"%i,%i", &s_iInitialLine, &s_iInitialColumn);
                if (itok == 1 || itok == 2) { // scan successful
                    s_flagJumpTo = true;
                }
            }
            break;

        case L'M': {
            bool bFindUp = false;
            bool bMatchCase = false;
            bool bRegex = false;
            bool bDotMatchAll = false;
            bool bTransBS = false;

            if (StrChr(lp1, L'-')) {
                bFindUp = true;
            }
            if (StrChr(lp1, L'C')) {
                bMatchCase = true;
            }
            if (StrChr(lp1, L'R')) {
                bRegex = true;
                bTransBS = true;
            }
            if (StrChr(lp1, L'A')) {
                bDotMatchAll = true;
            }
            if (StrChr(lp1, L'B')) {
                bTransBS = true;
            }
            if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {

                SetFindPattern(lp1);

                g_flagMatchText = 1;
                if (bFindUp) {
                    g_flagMatchText |= 2;
                }
                if (bRegex) {
                    g_flagMatchText |= 4;
                }
                if (bMatchCase) {
                    g_flagMatchText |= 8;
                }
                if (bDotMatchAll) {
                    g_flagMatchText |= 16;
                }
                if (bTransBS) {
                    g_flagMatchText |= 32;
                }
            }
        } break;

        case L'L':
            if (*(lp1 + 1) == L'0' || *(lp1 + 1) == L'-' || *CharUpper(lp1 + 1) == L'O') {
                s_flagChangeNotify = FILE_WATCHING_MODE::FWM_MSGBOX;
            }
            else if (*(lp1 + 1) == L'1' || *(lp1 + 1) == L'+' || *CharUpper(lp1 + 1) == L'X') {
                s_flagChangeNotify = FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
            }
            else {
                s_flagChangeNotify = FILE_WATCHING_MODE::FWM_AUTORELOAD;
            }
            break;

        case L'Q':
            if (*CharUpper(lp1 + 1) == L'S') {
                s_flagSaveOnRelaunch = true;
            }
            else {
                s_flagQuietCreate = true;
            }
            break;

        case L'S':
            if (ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len))) {
                s_schemeArg = lp1;
                s_flagLexerSpecified = true;
            }
            break;

        case L'D':
            s_schemeArg.reset();
            s_iInitialLexer = 0;
            s_flagLexerSpecified = true;
            break;

        case L'H':
            s_schemeArg.reset();
            s_iInitialLexer = Style_GetHTMLLexerID();
            s_flagLexerSpecified = true;
            break;

        case L'X':
            s_schemeArg.reset();
            s_iInitialLexer = Style_GetXMLLexerID();
            s_flagLexerSpecified = true;
            break;

        case L'U':
            if (*CharUpper(lp1 + 1) == L'C') {
                SetEvent(s_hEventAppIsClosing);
            }
            else {
                Flags.bDoRelaunchElevated = true;
            }
            break;

        case L'Y':
            Flags.bSearchPathIfRelative = true;
            break;

        case L'Z':
            ExtractFirstArgument(lp2, lp1, lp2, static_cast<int>(len));
            Globals.CmdLnFlag_MultiFileArg = 1;
            bIsNotepadReplacement = true;
            break;

        case L'?':
            s_flagDisplayHelp = true;
            break;

        case L'V':
            Globals.CmdLnFlag_PrintFileAndLeave = 1;
            if (*CharUpper(lp1 + 1) == L'D') {
                Globals.CmdLnFlag_PrintFileAndLeave = 2; // open printer dialog
            }
            break;

        default:
            break;
        }
    }
}


//=============================================================================
//
//  CheckAutoLoadMostRecent()
//
bool CheckAutoLoadMostRecent()
{
    // Add most recent from file history
    if (Settings.AutoLoadMRUFile && !Globals.CmdLnFlag_SingleFileInstance && s_argFilePath.empty()) {
        if (MRU_Count(Globals.pFileMRU) > 0) {
            std::wstring path(Path_UnQuoteSpacesView(MRU_Enum(Globals.pFileMRU, 0)));
            if (Path_AbsoluteFromAppText(path, true) == ERROR_SUCCESS) {
                s_argFilePath.swap(path);
                s_bAutoLoadedMostRecent = true;
                return true;
            }
            DiagLog(L"Startup: unable to prepare recent file path\n");
        }
    }
    return false;
}


//=============================================================================
//
//  ForgetMissingMostRecent()
//
// After a failed autoload, a most recent file that is still missing (its creation declined) leaves the list:
// otherwise every start would offer to create it again. A file on an absent volume also reads as missing; it stays.
void ForgetMissingMostRecent(LPCWSTR path)
{
    assert(path);
    if (!s_bAutoLoadedMostRecent) {
        return;
    }
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    if ((Path_QueryAttributesPath(path, &attributes) != ERROR_SUCCESS) || IsExistingFile(attributes.dwFileAttributes)) {
        return;
    }
    std::wstring const root(Path_RootViewText(path));
    if ((Path_QueryAttributesPath(root.c_str(), &attributes) == ERROR_SUCCESS) && IsExistingDirectory(attributes.dwFileAttributes)) {
        MRU_Delete(Globals.pFileMRU, 0);
    }
}


//=============================================================================
//
//  _DelayUpdateStatusbar()
//
static void  _DelayUpdateStatusbar(const int delay, const bool bForceRedraw)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_UPDATE_STATUSBAR, bForceRedraw);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  _DelayUpdateToolbar()
//
static void _DelayUpdateToolbar(const LONG64 delay)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_UPDATE_TOOLBAR, 0LL);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  _DelayUpdateTitlebar()
//
static void _DelayUpdateTitlebar(const LONG64 delay, const HWND hwnd)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_UPDATE_TITLEBAR, reinterpret_cast<LPARAM>(hwnd));
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  _DelayClearCallTip()
//
static void _DelayClearCallTip(const LONG64 delay)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_CLEAR_CALLTIP, 0LL);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  _DelaySplitUndoTransaction()
//
static void _DelaySplitUndoTransaction(const LONG64 delay)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_UNDO_TRANSACTION, 0);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  _DelayUpdateVisibleIndicators()
//  Coalesce the (synchronous, regex-heavy) visible-hotspot indicator refresh
//  through the delay queue, so rapid SCN_UPDATEUI(SC_UPDATE_TEXT) and
//  SC_UPDATE_V_SCROLL bursts collapse into a single scan per idle window.
//
static void _DelayUpdateVisibleIndicators(const LONG64 delay)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_UPDATE_INDIC, 0LL);
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(delay));
}


//=============================================================================
//
//  MarkAllOccurrences()
//
void MarkAllOccurrences(const LONG64 delay, const bool bForceClear)
{
    CmdMessageQueue_t mqc = MQ_WM_CMD_INIT(Globals.hwndMain, IDT_TIMER_CALLBACK_MRKALL, bForceClear);
    LONG64 const      timer = (delay < 0) ? Settings2.UpdateDelayMarkAllOccurrences : delay;
    _MQ_AppendCmd(&mqc, _MQ_ms2cycl(timer));
}


//=============================================================================
//
//  UpdateTitlebar()
//
void UpdateTitlebar(const HWND hwnd)
{
    if (!IsWindow(hwnd)) {
        return;
    }
    _DelayUpdateTitlebar(_MQ_STD, hwnd);
}


//=============================================================================
//
//  _UpdateTitlebarDelayed()
//

static void _UpdateTitlebarDelayed(const HWND hwnd)
{
    if (!IsWindow(hwnd)) {
        return;
    }
    if (hwnd == Globals.hwndMain && Settings.ShowTitlebar) {

        TITLEPROPS_T props = {};
        props.iFormat = Settings.PathNameFormat;
        props.bPasteBoard = s_flagPasteBoard;
        props.bIsElevated = s_bIsProcessElevated;
        props.bModified = IsSaveNeeded();
        props.bFileLocked = (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK);
        props.bFileChanged = IsFileChangedFlagSet();
        props.bFileDeleted = IsFileDeletedFlagSet();
        props.bFileReadOnly = IsKnownFileReadOnly();
        props.bViewOnly = Settings.DocViewOnlyMode || Flags.bDocViewOnlyFromFileAttr;

        SetWindowTitle(Globals.hwndMain, Paths.CurrentFile.c_str(), props, s_wchTitleExcerpt, false);
    }
}


//=============================================================================
//
//  UpdateToolbar()
//
void UpdateToolbar()
{
    _DelayUpdateToolbar(_MQ_STD);
    _DelayUpdateStatusbar(_MQ_STD, false);
    _DelayUpdateTitlebar(_MQ_STD, Globals.hwndMain);
}

void UpdateToolbar_Now(const HWND hwnd)
{
    _UpdateToolbarDelayed();
    _UpdateStatusbarDelayed(true);
    _UpdateTitlebarDelayed(hwnd);
}


//=============================================================================

static void  _UpdateToolbarDelayed()
{
    if (!Settings.ShowToolbar) {
        return;
    }

    EnableTool(Globals.hwndToolbar, IDT_FILE_ADDTOFAV, !Paths.CurrentFile.empty());
    EnableTool(Globals.hwndToolbar, IDT_FILE_SAVE, IsSaveNeeded() || IsKeptFileChange() /*&& !bReadOnly*/);
    EnableTool(Globals.hwndToolbar, IDT_FILE_RECENT, (MRU_Count(Globals.pFileMRU) > 0));

    CheckTool(Globals.hwndToolbar, IDT_VIEW_WORDWRAP, Globals.fvCurFile.bWordWrap);
    CheckTool(Globals.hwndToolbar, IDT_VIEW_CHASING_DOCTAIL, FileWatching.MonitoringLog);
    EnableTool(Globals.hwndToolbar, IDT_VIEW_CHASING_DOCTAIL, !s_flagPasteBoard);
    CheckTool(Globals.hwndToolbar, IDT_VIEW_PIN_ON_TOP, Settings.AlwaysOnTop);

    bool const b1 = SciCall_IsSelectionEmpty();
    bool const b2 = !Sci_IsDocEmpty();
    bool const ro = SciCall_GetReadOnly();
    bool const tv = FocusedView.HideNonMatchedLines;

    EnableTool(Globals.hwndToolbar, IDT_EDIT_UNDO, SciCall_CanUndo() && !ro);
    EnableTool(Globals.hwndToolbar, IDT_EDIT_REDO, SciCall_CanRedo() && !ro);
    EnableTool(Globals.hwndToolbar, IDT_EDIT_PASTE, SciCall_CanPaste() && !ro);

    EnableTool(Globals.hwndToolbar, IDT_FILE_LAUNCH, b2);

    EnableTool(Globals.hwndToolbar, IDT_EDIT_FIND, b2);
    //EnableTool(Globals.hwndToolbar, ,b2);
    EnableTool(Globals.hwndToolbar, IDT_EDIT_REPLACE, b2 && !ro);

    EnableTool(Globals.hwndToolbar, IDT_EDIT_CUT, !b1 && !ro);
    EnableTool(Globals.hwndToolbar, IDT_EDIT_COPY, !b1 && !ro);
    EnableTool(Globals.hwndToolbar, IDT_EDIT_CLEAR, !b1 && !ro);

    EnableTool(Globals.hwndToolbar, IDT_VIEW_TOGGLEFOLDS, b2 && (FocusedView.CodeFoldingAvailable && FocusedView.ShowCodeFolding));

    EnableTool(Globals.hwndToolbar, IDT_VIEW_TOGGLE_VIEW, b2 && IsFocusedViewAllowed());
    CheckTool(Globals.hwndToolbar, IDT_VIEW_TOGGLE_VIEW, tv);

    int const zoom = NP3_GetZoomPercent();
    CheckTool(Globals.hwndToolbar, IDT_VIEW_ZOOMIN,    (zoom > NP3_DEFAULT_ZOOM));
    CheckTool(Globals.hwndToolbar, IDT_VIEW_RESETZOOM, (zoom == NP3_DEFAULT_ZOOM));
    CheckTool(Globals.hwndToolbar, IDT_VIEW_ZOOMOUT,   (zoom < NP3_DEFAULT_ZOOM));
}



//=============================================================================
//
//  _CalculateStatusbarSections
//  vSectionWidth[] must be pre-filled with -1
//
constexpr int txtWidth = 80;
using sectionTxt_t = WCHAR[txtWidth];

static void  _CalculateStatusbarSections(sectors_t<int>& vSectionWidth, sectors_t<sectionTxt_t> const& tchStatusBar, bool* bIsUpdNeeded)
{
    // main window width changed ?
    static int s_iWinFormerWidth = -1;
    if (s_iWinFormerWidth != s_WinCurrentWidth) {
        *bIsUpdNeeded = true;
        s_iWinFormerWidth = s_WinCurrentWidth;
    }
    if (!(*bIsUpdNeeded)) {
        return;
    }

    // count fixed and dynamic optimized pixels
    int pxCount = 0;
    for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
        if (g_iStatusbarVisible[i]) {
            if (g_iStatusbarWidthSpec[i] == 0) { // dynamic optimized
                SIZE const size = _StatusCalcTextSize(Globals.hwndStatus, tchStatusBar[i]);
                vSectionWidth[i] = (size.cx + 8L);
            } else if (g_iStatusbarWidthSpec[i] < -1) { // fixed pixel count
                vSectionWidth[i] = -(g_iStatusbarWidthSpec[i]);
            }
            //else { /* 0,-1 : relative counts */ }
            // accumulate
            if (vSectionWidth[i] > 0) {
                pxCount += vSectionWidth[i];
            }
        }
    }

    int const iPropSectTotalWidth = s_WinCurrentWidth - pxCount - STAUSBAR_RIGHT_MARGIN;

    // init proportional section checker
    sectors_t<bool> bIsPropSection = {};
    for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
        if ((g_iStatusbarVisible[i]) && (vSectionWidth[i] < 0)) {
            assert(g_iStatusbarWidthSpec[i] > 0);
            bIsPropSection[i] = true;
        }
    }

    // get min. required widths
    sectors_t<int> vMinWidth = {};
    int iTotalMinWidth = 0;
    for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
        if (bIsPropSection[i]) {
            SIZE const size = _StatusCalcTextSize(Globals.hwndStatus, tchStatusBar[i]);
            int const iMinWidth = (size.cx + 8L);
            vMinWidth[i] = iMinWidth;
            iTotalMinWidth += iMinWidth;
        }
    }

    if (iTotalMinWidth >= iPropSectTotalWidth) {
        for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
            if (bIsPropSection[i]) {
                vSectionWidth[i] = vMinWidth[i];
            }
        }
    } else { // space left for proportional elements
        sectors_t<int> vPropWidth = {};
        int totalCnt = 0;
        for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
            if (bIsPropSection[i]) {
                vPropWidth[i] = iPropSectTotalWidth * g_iStatusbarWidthSpec[i];
                totalCnt += g_iStatusbarWidthSpec[i];
            }
        }
        // normalize
        int const iCeilFloor = (totalCnt + 1) / 2;
        //int iTotalPropWidth = 0;
        for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
            if (bIsPropSection[i]) {
                int const width = (totalCnt > 1) ? ((vPropWidth[i] + iCeilFloor) / totalCnt) : 0;
                vPropWidth[i] = width;
                //iTotalPropWidth += width;
            }
        }
        // check for fitting
        int iOverlappingText = 0;
        int iOvlTxtCount = 0;
        for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
            if (bIsPropSection[i]) {
                if (vMinWidth[i] > vPropWidth[i]) {
                    iOverlappingText += (vMinWidth[i] - vPropWidth[i]);
                    ++iOvlTxtCount;
                }
            }
        }
        if (iOvlTxtCount == 0) {
            // we are fine
            for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
                if (bIsPropSection[i]) {
                    vSectionWidth[i] = vPropWidth[i];
                }
            }
        } else { // handling overlaps
            while (iOverlappingText > 0) {
                const int iNoProgress = iOverlappingText;
                for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
                    if (bIsPropSection[i]) {
                        if (vMinWidth[i] < vPropWidth[i]) {
                            vPropWidth[i] -= 1;
                            --iOverlappingText;
                        } else if (vMinWidth[i] > vPropWidth[i]) {
                            vPropWidth[i] = vMinWidth[i];
                        }
                    }
                    if (iOverlappingText == 0) {
                        break; /* for */
                    }
                }
                if ((iOverlappingText == 0) || (iNoProgress == iOverlappingText)) {
                    break;
                }
            }
            // fill missing widths
            for (int i = 0; i < STATUS_SECTOR_COUNT; ++i) {
                if (bIsPropSection[i]) {
                    vSectionWidth[i] = vPropWidth[i];
                }
            }
        }
    }
}



//=============================================================================
//
//  _InterpMultiSelectionTinyExpr()
//
//
static double _InterpMultiSelectionTinyExpr(std::intptr_t* piExprError)
{
constexpr int _tmpBufCnt = 128;
    char tmpRectSelN[_tmpBufCnt] = { '\0' };

    DocPosU const selCount = SciCall_GetSelections();
    auto const calcBufSize = static_cast<int>(_tmpBufCnt * selCount + 1);
    std::string calc(static_cast<size_t>(calcBufSize), '\0');
    std::wstring calcW(static_cast<size_t>(calcBufSize), L'\0');
    char * const calcBuffer = calc.data();

    size_t bufPos = 0;
    bool bLastCharWasDigit = false;
    bool bAllPlainNumbers = true;
    bool bHasValue = false;
    double numberSum = 0.0;

    for (DocPosU i = 0; i < selCount; ++i) {
        DocPos const posSelStart = SciCall_GetSelectionNStart(i);
        DocPos const posSelEnd = SciCall_GetSelectionNEnd(i);
        auto const cchToCopy = static_cast<size_t>(posSelEnd - posSelStart);
        StringCchCopyNA(tmpRectSelN, _tmpBufCnt, SciCall_GetRangePointer(posSelStart, static_cast<DocPos>(cchToCopy)), cchToCopy);
        StrTrimUTF8(tmpRectSelN, " ");

        if (!StrIsEmpty(tmpRectSelN)) {
            char tmpNumber[_tmpBufCnt] = { '\0' };
            StringCchCopyA(tmpNumber, COUNTOF(tmpNumber), tmpRectSelN);
            StrDelChrA(tmpNumber, chr_currency);

            char *pEnd = nullptr;
            double const numberValue = strtod(tmpNumber, &pEnd);

            if (pEnd && pEnd != tmpNumber) {
                while (*pEnd == ' ' || *pEnd == '\t') {
                    ++pEnd;
                }

                if (*pEnd == '\0') {
                    numberSum += numberValue;
                    bHasValue = true;
                } else {
                    bAllPlainNumbers = false;
                }
            } else {
                bAllPlainNumbers = false;
            }

            size_t const lenN = StringCchLenA(tmpRectSelN, COUNTOF(tmpRectSelN));

            if (bufPos < static_cast<size_t>(calcBufSize) && lenN + 2 <= (static_cast<size_t>(calcBufSize) - bufPos)) {
                if (IsDigitA(tmpRectSelN[0]) && bLastCharWasDigit) {
                    calcBuffer[bufPos++] = '+';
                }

                memcpy(calcBuffer + bufPos, tmpRectSelN, lenN);
                bufPos += lenN;
                calcBuffer[bufPos] = '\0';

                bLastCharWasDigit = IsDigitA(tmpRectSelN[lenN - 1]);
            }
        }
    }

    if (bAllPlainNumbers && bHasValue) {
        *piExprError = 0;
        return numberSum;
    }

    auto const defchar = static_cast<char>(0x24);
    MultiByteToWideChar(Encoding_SciCP, 0, calcBuffer, -1, calcW.data(), calcBufSize);
    WideCharToMultiByte(1252, (WC_COMPOSITECHECK | WC_DISCARDNS), calcW.c_str(), -1, calcBuffer, calcBufSize, &defchar, nullptr);
    StrDelChrA(calcBuffer, chr_currency);

    auto const result = np3::tinyexpr::evaluate(calcBuffer, false);
    *piExprError = result.error;
    return result.value;
}


//=============================================================================
//
//  WaitCursorGuard
//
static void _ShowWaitCursor()
{
    SciCall_SetCursor(SC_CURSORWAIT);
    SciCall_SetVScrollbar(false);
    SciCall_SetHScrollbar(false);
}

WaitCursorGuard::WaitCursorGuard(bool cond, LPCWSTR text)
{
    if (cond) {
        _ShowWaitCursor();
        StatusSetText(Globals.hwndStatus, STATUS_HELP, text);
    }
}

WaitCursorGuard::WaitCursorGuard(bool cond, UINT uid)
{
    if (cond) {
        _ShowWaitCursor();
        StatusSetTextID(Globals.hwndStatus, STATUS_HELP, uid);
    }
}

WaitCursorGuard::~WaitCursorGuard()
{
    SciCall_SetCursor(SC_CURSORNORMAL);
    POINT pt;
    GetCursorPos(&pt);
    SetCursorPos(pt.x, pt.y);
    SciCall_SetHScrollbar(true);
    SciCall_SetVScrollbar(true);
    UpdateStatusbar(true);
}


//=============================================================================
//
//  UpdateStatusbar()
//
//
void UpdateStatusbar(const bool bForceRedraw)
{
    _DelayUpdateStatusbar(_MQ_FAST, bForceRedraw);
}

//=============================================================================

const static WCHAR *const FR_StatusW[] = { L"[>--<]", L"[>>--]", L"[>>-+]", L"[+->]>", L"[--<<]", L"[+-<<]", L"<[<-+]" };


static void  _UpdateStatusbarDelayed(bool bForceRedraw)
{
    bool const bShowStatusbar = Settings.ShowStatusbar;
    bool const bIsWindowFindReplace = IsWindow(Globals.hwndDlgFindReplace);
    if (!bShowStatusbar && !bIsWindowFindReplace) {
        return;
    }

    static sectors_t<sectionTxt_t> tchStatusBar = {};

    // ------------------------------------------------------
    // common calculations
    // ------------------------------------------------------
    DocPos const iPos              = SciCall_GetCurrentPos();
    DocLn  const iLnFromPos        = SciCall_LineFromPosition(iPos);
    DocPos const iLineBegin        = SciCall_PositionFromLine(iLnFromPos);
    DocPos const iLineBack         = SciCall_GetLineEndPosition(iLnFromPos);
    DocPos const iSelStart         = SciCall_GetSelectionStart();
    DocPos const iSelEnd           = SciCall_GetSelectionEnd();

    bool const bIsSelectionEmpty = SciCall_IsSelectionEmpty();
    bool const bIsMultiSelection = Sci_IsMultiOrRectangleSelection();
    bool const bIsSelCharCountable = !bIsSelectionEmpty && !bIsMultiSelection;
    bool bIsUpdateNeeded = bForceRedraw;

    static WCHAR tchLn[32] = { L'\0' };
    static WCHAR tchLines[32] = { L'\0' };

    // ------------------------------------------------------

    if (g_iStatusbarVisible[STATUS_DOCLINE] || bIsWindowFindReplace) {
        static DocLn s_iLnFromPos = -1;
        static DocLn s_iLnCnt = -1;

        if (bForceRedraw || (s_iLnFromPos != iLnFromPos)) {
            StringCchPrintf(tchLn, COUNTOF(tchLn), DOCPOSFMTW, iLnFromPos + 1);
            FormatNumberStr(tchLn, COUNTOF(tchLn), 0);
        }

        DocLn const  iLnCnt = SciCall_GetLineCount();
        if (bForceRedraw || (s_iLnCnt != iLnCnt)) {
            StringCchPrintf(tchLines, COUNTOF(tchLines), DOCPOSFMTW, iLnCnt);
            FormatNumberStr(tchLines, COUNTOF(tchLines), 0);
        }

        if (bForceRedraw || ((s_iLnFromPos != iLnFromPos) || (s_iLnCnt != iLnCnt))) {
            StringCchPrintf(tchStatusBar[STATUS_DOCLINE], txtWidth, L"%s%s / %s%s",
                            g_mxSBPrefix[STATUS_DOCLINE], tchLn, tchLines, g_mxSBPostfix[STATUS_DOCLINE]);
            s_iLnFromPos = iLnFromPos;
            s_iLnCnt = iLnCnt;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    static WCHAR tchCol[32] = { L'\0' };

    if (g_iStatusbarVisible[STATUS_DOCCOLUMN] || bIsWindowFindReplace) {
        DocPos const colOffset = Globals.bZeroBasedColumnIndex ? 0 : 1;

        static DocPos s_iCol = -1;
        DocPos const iCol = SciCall_GetColumn(iPos) + SciCall_GetSelectionNCaretVirtualSpace(0);
        if (bForceRedraw || (s_iCol != iCol)) {
            StringCchPrintf(tchCol, COUNTOF(tchCol), DOCPOSFMTW, iCol + colOffset);
            FormatNumberStr(tchCol, COUNTOF(tchCol), 0);
        }

        static DocPos s_iCols = -1;
        static WCHAR tchCols[32] = { L'\0' };
        DocPos const iCols = SciCall_GetColumn(iLineBack);
        if (bForceRedraw || (s_iCols != iCols)) {
            StringCchPrintf(tchCols, COUNTOF(tchCols), DOCPOSFMTW, iCols);
            FormatNumberStr(tchCols, COUNTOF(tchCols), 0);
        }

        if (bForceRedraw || ((s_iCol != iCol) || (s_iCols != iCols))) {
            StringCchPrintf(tchStatusBar[STATUS_DOCCOLUMN], txtWidth, L"%s%s / %s%s",
                            g_mxSBPrefix[STATUS_DOCCOLUMN], tchCol, tchCols, g_mxSBPostfix[STATUS_DOCCOLUMN]);

            s_iCol = iCol;
            s_iCols = iCols;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_DOCCHAR]) {
        static WCHAR tchChr[32] = { L'\0' };
        static WCHAR tchChrs[32] = { L'\0' };
        static DocPos s_iChr = -1;
        DocPos const chrOffset = Globals.bZeroBasedCharacterCount ? 0 : 1;

        DocPos const iChr = SciCall_CountCharacters(iLineBegin, iPos);
        if (bForceRedraw || (s_iChr != iChr)) {
            StringCchPrintf(tchChr, COUNTOF(tchChr), DOCPOSFMTW, iChr + chrOffset);
            FormatNumberStr(tchChr, COUNTOF(tchChr), 0);
        }

        static DocPos s_iChrs = -1;
        DocPos const iChrs = SciCall_CountCharacters(iLineBegin, iLineBack);
        if (bForceRedraw || (s_iChrs != iChrs)) {
            StringCchPrintf(tchChrs, COUNTOF(tchChrs), DOCPOSFMTW, iChrs);
            FormatNumberStr(tchChrs, COUNTOF(tchChrs), 0);
        }

        if ((s_iChr != iChr) || (s_iChrs != iChrs)) {
            StringCchPrintf(tchStatusBar[STATUS_DOCCHAR], txtWidth, L"%s%s / %s%s",
                            g_mxSBPrefix[STATUS_DOCCHAR], tchChr, tchChrs, g_mxSBPostfix[STATUS_DOCCHAR]);

            s_iChr = iChr;
            s_iChrs = iChrs;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_UNICODEPT]) {

        static WCHAR     tchChr[32] = { L'\0' };
        static UINT64    s_wChr = L'\0';
        static int const len = sizeof(UINT64) / sizeof(WCHAR);

        DocPos const iPosAfter = SciCall_PositionAfter(iPos);
        auto const chrLen = static_cast<int>(iPosAfter - iPos);

        char chChrs[8] = { '\0' };
        struct Sci_TextRangeFull tr = { { iPos, iPosAfter }, chChrs };
        SciCall_GetTextRangeFull(&tr);

        UINT64 wChr = L'\0';
        MultiByteToWideChar(Encoding_SciCP, 0, chChrs, chrLen, reinterpret_cast<LPWSTR>(&wChr), len);

        if (bForceRedraw || (s_wChr != wChr)) {
            if (wChr <= 0x7F)
                StringCchPrintf(tchChr, COUNTOF(tchChr), L"0x%.4X (ASC:%i)", LOWORD(wChr), LOWORD(wChr));
            else if (wChr <= 0xFFFF)
                StringCchPrintf(tchChr, COUNTOF(tchChr), L"0x%.4X (DEC:%i)", LOWORD(wChr), LOWORD(wChr));
            else
                StringCchPrintf(tchChr, COUNTOF(tchChr), L"0x%.4X 0x%.4X", LOWORD(wChr), HIWORD(wChr));
        }
        if (bForceRedraw || (s_wChr != wChr)) {
            StringCchPrintf(tchStatusBar[STATUS_UNICODEPT], txtWidth, L"%s%s%s",
                g_mxSBPrefix[STATUS_UNICODEPT], tchChr, g_mxSBPostfix[STATUS_UNICODEPT]);
            s_wChr = wChr;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    static WCHAR tchSel[32] = { L'\0' };

    // number of selected chars in statusbar
    if (g_iStatusbarVisible[STATUS_SELECTION] || g_iStatusbarVisible[STATUS_SELCTBYTES] || bIsWindowFindReplace) {
        static bool s_bIsSelCountable = false;
        static bool s_bIsMultiSelection = false;
        static DocPos s_iSelStart = -1;
        static DocPos s_iSelEnd = -1;

        if (bForceRedraw || ((s_bIsSelCountable != bIsSelCharCountable) || (s_iSelStart != iSelStart)
                             || (s_iSelEnd != iSelEnd)) || (s_bIsMultiSelection != bIsMultiSelection)) {
            static WCHAR tchSelB[64] = { L'\0' };
            if (bIsSelCharCountable) {
                DocPos const iSel = Flags.bHugeFileLoadState ? (iSelEnd - iSelStart) : SciCall_CountCharacters(iSelStart, iSelEnd);
                StringCchPrintf(tchSel, COUNTOF(tchSel), DOCPOSFMTW, iSel);
                FormatNumberStr(tchSel, COUNTOF(tchSel), 0);
                StrFormatByteSizeEx(static_cast<ULONGLONG>(iSelEnd - iSelStart), SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, tchSelB, COUNTOF(tchSelB));
            } else if (bIsMultiSelection) {
                StringCchPrintf(tchSel, COUNTOF(tchSel), L"# " DOCPOSFMTW, SciCall_GetSelections());
                tchSelB[0] = L'0';
                tchSelB[1] = L'\0';
            } else {
                tchSel[0] = L'-';
                tchSel[1] = L'-';
                tchSel[2] = L'\0';
                tchSelB[0] = L'0';
                tchSelB[1] = L'\0';
            }

            if (Flags.bHugeFileLoadState) {
                StringCchPrintf(tchStatusBar[STATUS_SELECTION], txtWidth, L"%s%s%s",
                                g_mxSBPrefix[STATUS_SELCTBYTES], tchSel, g_mxSBPostfix[STATUS_SELCTBYTES]);
            } else {
                StringCchPrintf(tchStatusBar[STATUS_SELECTION], txtWidth, L"%s%s%s",
                                g_mxSBPrefix[STATUS_SELECTION], tchSel, g_mxSBPostfix[STATUS_SELECTION]);
            }
            StringCchPrintf(tchStatusBar[STATUS_SELCTBYTES], txtWidth, L"%s%s%s",
                            g_mxSBPrefix[STATUS_SELCTBYTES], tchSelB, g_mxSBPostfix[STATUS_SELCTBYTES]);

            s_bIsSelCountable = bIsSelCharCountable;
            s_bIsMultiSelection = bIsMultiSelection;
            s_iSelStart = iSelStart;
            s_iSelEnd = iSelEnd;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    // number of selected lines in statusbar
    if (bShowStatusbar && g_iStatusbarVisible[STATUS_SELCTLINES]) {
        static bool s_bIsSelectionEmpty = true;
        static DocLn s_iLinesSelected = -1;
        static bool s_bIsMultiSelection = false;

        DocLn const iLineStart = SciCall_LineFromPosition(iSelStart);
        DocLn const iLineEnd = SciCall_LineFromPosition(iSelEnd);
        DocPos const iStartOfLinePos = SciCall_PositionFromLine(iLineEnd);

        DocLn const iLinesSelected = ((iSelStart != iSelEnd) && (iStartOfLinePos != iSelEnd)) ? ((iLineEnd - iLineStart) + 1) : (iLineEnd - iLineStart);

        if (bForceRedraw || ((s_bIsSelectionEmpty != bIsSelectionEmpty) || (s_iLinesSelected != iLinesSelected))
            || (s_bIsMultiSelection != bIsMultiSelection)) {
            static WCHAR tchLinesSelected[32] = { L'\0' };
            if (bIsSelectionEmpty || bIsMultiSelection) {
                tchLinesSelected[0] = L'-';
                tchLinesSelected[1] = L'-';
                tchLinesSelected[2] = L'\0';
            } else {
                StringCchPrintf(tchLinesSelected, COUNTOF(tchLinesSelected), DOCPOSFMTW, iLinesSelected);
                FormatNumberStr(tchLinesSelected, COUNTOF(tchLinesSelected), 0);
            }
            StringCchPrintf(tchStatusBar[STATUS_SELCTLINES], txtWidth, L"%s%s%s",
                            g_mxSBPrefix[STATUS_SELCTLINES], tchLinesSelected, g_mxSBPostfix[STATUS_SELCTLINES]);

            s_bIsSelectionEmpty = bIsSelectionEmpty;
            s_bIsMultiSelection = bIsMultiSelection;
            s_iLinesSelected = iLinesSelected;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    // try calculate expression of selection
    if (bShowStatusbar && g_iStatusbarVisible[STATUS_TINYEXPR]) {
        static WCHAR tchExpression[80] = { L'\0' }; // fits "0b" + 64 bits + NUL with headroom
        static std::intptr_t s_iExErr     = -3;
        s_dExpression    = 0.0;
        s_bExprIsLogical = false;
        StringCchPrintf(tchExpression, COUNTOF(tchExpression), L"%s--",
                        s_pszTinyExprModePrefixW[s_iTinyExprOutMode]);

        if (Settings.EvalTinyExprOnSelection) {
            if (bIsSelCharCountable) {
                static char chSeBuf[LARGE_BUFFER] = { '\0' };
                static WCHAR wchSelBuf[LARGE_BUFFER] = { L'\0' };
                DocPos const iSelLen = SciCall_GetSelText(nullptr);
                if (static_cast<size_t>(iSelLen) < COUNTOF(chSeBuf)) { // should be fast !
                    SciCall_GetSelText(chSeBuf);
                    //~StrDelChrA(chExpression, " \r\n\t\v");
                    StrDelChrA(chSeBuf, "\r\n");
                    StrTrimUTF8(chSeBuf, "= ?");

                    auto const defchar = static_cast<char>(0x24);
                    MultiByteToWideChar(Encoding_SciCP, 0, chSeBuf, -1, wchSelBuf, LARGE_BUFFER);
                    WideCharToMultiByte(1252, (WC_COMPOSITECHECK | WC_DISCARDNS), wchSelBuf, -1, chSeBuf, LARGE_BUFFER, &defchar, nullptr);
                    StrDelChrA(chSeBuf, chr_currency);

                    auto const result = np3::tinyexpr::evaluate(chSeBuf);
                    s_dExpression    = result.value;
                    s_iExprError     = result.error;
                    s_bExprIsLogical = result.logical;
                } else {
                    s_iExprError = -1;
                }
            } else if (Sci_IsMultiOrRectangleSelection() && !bIsSelectionEmpty) {
                // Multi-/rect-selection concatenates fragments into a synthesized
                // expression; the user-typed source isn't preserved, so don't
                // try to classify it as logical.
                s_dExpression = _InterpMultiSelectionTinyExpr(&s_iExprError);
            } else {
                s_iExprError = -2;
            }
        } else {
            s_iExprError = -3;
        }

        if (!s_iExprError) {
            TinyExprToString(tchExpression, COUNTOF(tchExpression), s_dExpression, s_bExprIsLogical);
        } else if (s_iExprError > 0) {
            StringCchPrintf(tchExpression, COUNTOF(tchExpression), L"%s^[" _W(TE_INT_FMT) L"]",
                            s_pszTinyExprModePrefixW[s_iTinyExprOutMode], s_iExprError);
        }

        if (bForceRedraw || (!s_iExprError || (s_iExErr != s_iExprError))) {
            StringCchPrintf(tchStatusBar[STATUS_TINYEXPR], txtWidth, L"%s%s%s ",
                            g_mxSBPrefix[STATUS_TINYEXPR], tchExpression, g_mxSBPostfix[STATUS_TINYEXPR]);

            s_iExErr = s_iExprError;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    static WCHAR tchOccOf[50] = { L'\0' };
    static WCHAR tchOcc2[24] = { L'\0' };

    // number of occurrence marks found
    if (g_iStatusbarVisible[STATUS_OCCURRENCE] || bIsWindowFindReplace) {
        static DocPosU s_iSeletionMarkNumber = 0;
        static DocPosU s_iMarkOccurrencesCount = 0;
        static bool s_bMOVisible = false;
        if (bForceRedraw || ((s_bMOVisible != Settings.MarkOccurrencesMatchVisible) ||
                             (s_iSeletionMarkNumber != Globals.iSelectionMarkNumber) ||
                             (s_iMarkOccurrencesCount != Globals.iMarkOccurrencesCount))) {
            if (Globals.iMarkOccurrencesCount) {
                StringCchPrintf(tchOccOf, COUNTOF(tchOccOf), DOCPOSFMTW, Globals.iSelectionMarkNumber);
                FormatNumberStr(tchOccOf, COUNTOF(tchOccOf), 0);
                StringCchPrintf(tchOcc2, COUNTOF(tchOcc2), DOCPOSFMTW, Globals.iMarkOccurrencesCount);
                FormatNumberStr(tchOcc2, COUNTOF(tchOcc2), 0);
                StringCchCat(tchOccOf, COUNTOF(tchOccOf), L"/");
                StringCchCat(tchOccOf, COUNTOF(tchOccOf), tchOcc2);
                
            } else {
                StringCchCopy(tchOccOf, COUNTOF(tchOccOf), L"-/-");
            }
            if (Settings.MarkOccurrencesMatchVisible) {
                StringCchCat(tchOccOf, COUNTOF(tchOccOf), L"(V)");
            }

            StringCchPrintf(tchStatusBar[STATUS_OCCURRENCE], txtWidth, L"%s%s%s",
                            g_mxSBPrefix[STATUS_OCCURRENCE], tchOccOf, g_mxSBPostfix[STATUS_OCCURRENCE]);

            s_bMOVisible = Settings.MarkOccurrencesMatchVisible;
            s_iSeletionMarkNumber = Globals.iSelectionMarkNumber;
            s_iMarkOccurrencesCount = Globals.iMarkOccurrencesCount;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    // number of replaced pattern
    static WCHAR tchRepl[64] = L"--";
    bool const bShowReplacementCount = bShowStatusbar && g_iStatusbarVisible[STATUS_OCCREPLACE];
    if (bShowReplacementCount || bIsWindowFindReplace) {
        static DocPosU s_iReplacedOccurrences = 0;
        if (bForceRedraw || (s_iReplacedOccurrences != Globals.iReplacedOccurrences)) {
            if (Globals.iReplacedOccurrences) {
                StringCchPrintf(tchRepl, COUNTOF(tchRepl), DOCPOSFMTW, Globals.iReplacedOccurrences);
                FormatNumberStr(tchRepl, COUNTOF(tchRepl), 0);
            } else {
                StringCchCopy(tchRepl, COUNTOF(tchRepl), L"--");
            }

            s_iReplacedOccurrences = Globals.iReplacedOccurrences;
            if (bShowReplacementCount) {
                StringCchPrintf(tchStatusBar[STATUS_OCCREPLACE], txtWidth, L"%s%s%s",
                                g_mxSBPrefix[STATUS_OCCREPLACE], tchRepl, g_mxSBPostfix[STATUS_OCCREPLACE]);
                bIsUpdateNeeded = true;
            }
        }
    }
    // ------------------------------------------------------

    // get number of bytes in current encoding
    if (bShowStatusbar && g_iStatusbarVisible[STATUS_DOCSIZE]) {
        static DocPos s_iTextLength = -1;
        DocPos const iTextLength = SciCall_GetTextLength();
        if (bForceRedraw || (s_iTextLength != iTextLength)) {
            static WCHAR tchBytes[32] = { L'\0' };
            StrFormatByteSizeEx(static_cast<ULONGLONG>(iTextLength), SFBS_FLAGS_ROUND_TO_NEAREST_DISPLAYED_DIGIT, tchBytes, COUNTOF(tchBytes));

            StringCchPrintf(tchStatusBar[STATUS_DOCSIZE], txtWidth, L"%s%s%s",
                            g_mxSBPrefix[STATUS_DOCSIZE], tchBytes, g_mxSBPostfix[STATUS_DOCSIZE]);

            s_iTextLength = iTextLength;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_CODEPAGE]) {
        static cpi_enc_t s_iEncoding = CPI_NONE;
        static bool      s_bUTF8WithNul = false;
        cpi_enc_t const  iEncoding   = Encoding_GetCurrent();
        bool const       bUTF8WithNul = Globals.bDocUTF8WithNul && Encoding_MaybeUTF8(iEncoding);
        if (bForceRedraw || (s_iEncoding != iEncoding) || (s_bUTF8WithNul != bUTF8WithNul)) {
            StringCchPrintf(tchStatusBar[STATUS_CODEPAGE], txtWidth, L"%s%s%s%s",
                            g_mxSBPrefix[STATUS_CODEPAGE], Encoding_GetLabel(iEncoding), (bUTF8WithNul ? L" +NUL" : L""), g_mxSBPostfix[STATUS_CODEPAGE]);

            s_iEncoding = iEncoding;
            s_bUTF8WithNul = bUTF8WithNul;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    const WCHAR* const _LF_f    = L"%sLF%s";
    const WCHAR* const _LFi_f   = L"%sLF*%s";
    const WCHAR* const _CR_f    = L"%sCR%s";
    const WCHAR* const _CRi_f   = L"%sCR*%s";
    const WCHAR* const _CRLF_f  = L"%sCR+LF%s";
    const WCHAR* const _CRLFi_f = L"%sCR+LF*%s";

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_EOLMODE]) {
        static int s_iEOLMode = -1;
        int const eol_mode = SciCall_GetEOLMode();

        if (bForceRedraw || (s_iEOLMode != eol_mode)) {
            if (eol_mode == SC_EOL_LF) {
                StringCchPrintf(tchStatusBar[STATUS_EOLMODE], txtWidth, (Globals.bDocHasInconsistentEOLs ? _LFi_f : _LF_f),
                                g_mxSBPrefix[STATUS_EOLMODE], g_mxSBPostfix[STATUS_EOLMODE]);
            } else if (eol_mode == SC_EOL_CR) {
                StringCchPrintf(tchStatusBar[STATUS_EOLMODE], txtWidth, (Globals.bDocHasInconsistentEOLs ? _CRi_f : _CR_f),
                                g_mxSBPrefix[STATUS_EOLMODE], g_mxSBPostfix[STATUS_EOLMODE]);
            } else {
                StringCchPrintf(tchStatusBar[STATUS_EOLMODE], txtWidth, (Globals.bDocHasInconsistentEOLs ? _CRLFi_f : _CRLF_f),
                                g_mxSBPrefix[STATUS_EOLMODE], g_mxSBPostfix[STATUS_EOLMODE]);
            }
            s_iEOLMode = eol_mode;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_OVRMODE]) {
        static int  s_bIsOVR = -1;   // int for -1 sentinel (first-paint trigger)
        static bool s_bPasteBoard = false;
        bool const bIsOVR = SciCall_GetOverType();
        if (bForceRedraw || (s_bIsOVR != static_cast<int>(bIsOVR)) || (s_bPasteBoard != s_flagPasteBoard)) {
            if (s_flagPasteBoard) {
                StringCchPrintf(tchStatusBar[STATUS_OVRMODE], txtWidth, L"%sCBS%s",
                                g_mxSBPrefix[STATUS_OVRMODE], g_mxSBPostfix[STATUS_OVRMODE]);
            } else if (bIsOVR) {
                StringCchPrintf(tchStatusBar[STATUS_OVRMODE], txtWidth, L"%sOVR%s",
                                g_mxSBPrefix[STATUS_OVRMODE], g_mxSBPostfix[STATUS_OVRMODE]);
            } else {
                StringCchPrintf(tchStatusBar[STATUS_OVRMODE], txtWidth, L"%sINS%s",
                                g_mxSBPrefix[STATUS_OVRMODE], g_mxSBPostfix[STATUS_OVRMODE]);
            }
            s_bIsOVR = static_cast<int>(bIsOVR);
            s_bPasteBoard = s_flagPasteBoard;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_2ND_DEF]) {
        static bool s_bUse2ndDefault = true;
        bool const bUse2ndDefault = Style_GetUse2ndDefault();
        if (bForceRedraw || (s_bUse2ndDefault != bUse2ndDefault)) {
            if (bUse2ndDefault)
                StringCchPrintf(tchStatusBar[STATUS_2ND_DEF], txtWidth, L"%s2ND%s",
                                g_mxSBPrefix[STATUS_2ND_DEF], g_mxSBPostfix[STATUS_2ND_DEF]);
            else
                StringCchPrintf(tchStatusBar[STATUS_2ND_DEF], txtWidth, L"%sSTD%s",
                                g_mxSBPrefix[STATUS_2ND_DEF], g_mxSBPostfix[STATUS_2ND_DEF]);

            s_bUse2ndDefault = bUse2ndDefault;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    if (bShowStatusbar && g_iStatusbarVisible[STATUS_LEXER]) {
        static int s_iCurLexer = -1;
        int const iCurLexer = Style_GetCurrentLexerRID();
        if (bForceRedraw || (s_iCurLexer != iCurLexer)) {
            static WCHAR tchLexerName[MINI_BUFFER];
            if (Style_IsCurLexerStandard()) {
                Style_GetLexerDisplayName(nullptr, tchLexerName, MINI_BUFFER);    // don't distinguish between STD/2ND
            } else {
                Style_GetLexerDisplayName(Style_GetCurrentLexerPtr(), tchLexerName, MINI_BUFFER);
            }

            StringCchPrintf(tchStatusBar[STATUS_LEXER], txtWidth, L"%s%s%s",
                            g_mxSBPrefix[STATUS_LEXER], tchLexerName, g_mxSBPostfix[STATUS_LEXER]);

            s_iCurLexer = iCurLexer;
            bIsUpdateNeeded = true;
        }
    }
    // ------------------------------------------------------

    // ====  Statusbar widths  ====

    sectors_t<int> g_vStatusbarSectionWidth = SectorsFilledWith(-1);

    if (bShowStatusbar) {
        _CalculateStatusbarSections(g_vStatusbarSectionWidth, tchStatusBar, &bIsUpdateNeeded);
    }

    if (bShowStatusbar && bIsUpdateNeeded) {
        sectors_t<int> aStatusbarSections = {};
        BYTE cnt = 0;
        int totalWidth = 0;
        for (int const id : g_vSBSOrder) {
            if ((id >= 0) && (g_vStatusbarSectionWidth[id] >= 0)) {
                totalWidth += g_vStatusbarSectionWidth[id];
                aStatusbarSections[cnt++] = totalWidth;
            }
        }

        if (cnt > 0) {
            aStatusbarSections[cnt - 1] = -1; // expand to right edge
        } else {
            aStatusbarSections[0] = -1;
            Settings.ShowStatusbar = false;
        }


        SendMessage(Globals.hwndStatus, WM_SETREDRAW, FALSE, 0);

        SIZE const size = _StatusCalcTextSize(Globals.hwndStatus, L"X");
        SendMessage(Globals.hwndStatus, SB_SETMINHEIGHT, MAKEWPARAM(size.cy + 2, 0), 0);

        SendMessage(Globals.hwndStatus, SB_SETPARTS, static_cast<WPARAM>(cnt), reinterpret_cast<LPARAM>(aStatusbarSections.data()));
        cnt = 0;
        for (int const id : g_vSBSOrder) {
            if ((id >= 0) && (g_vStatusbarSectionWidth[id] >= 0)) {
                StatusSetText(Globals.hwndStatus, cnt++, tchStatusBar[id]);
            }
        }

        SendMessage(Globals.hwndStatus, WM_SETREDRAW, TRUE, 0);
        // bErase=TRUE: SB_SETPARTS may have shifted part boundaries; without a
        // background erase the control's own separator pixels at OLD positions
        // linger (ghost separators / artefacts at segment starts after file
        // load or new/clear). WS_EX_COMPOSITED keeps this flicker-free.
        InvalidateRect(Globals.hwndStatus, nullptr, TRUE);

    }
    // --------------------------------------------------------------------------

    // update Find/Replace dialog (if any)
    if (bIsWindowFindReplace) {
        const WCHAR* const SBFMT = L" %s%s / %s     %s%s     %s%s     %s%s     %s%s     (  %s  )              ";

        static WCHAR tchFRStatus[128] = { L'\0' };
        StringCchPrintf(tchFRStatus, COUNTOF(tchFRStatus), SBFMT,
                        g_mxSBPrefix[STATUS_DOCLINE], tchLn, tchLines,
                        g_mxSBPrefix[STATUS_DOCCOLUMN], tchCol,
                        g_mxSBPrefix[STATUS_SELECTION], tchSel,
                        g_mxSBPrefix[STATUS_OCCURRENCE], tchOccOf,
                        g_mxSBPrefix[STATUS_OCCREPLACE], tchRepl,
                        FR_StatusW[static_cast<int>(Globals.FindReplaceMatchFoundState)]);

        SetWindowText(GetDlgItem(Globals.hwndDlgFindReplace, IDS_FR_STATUS_TEXT), tchFRStatus);
    }

}


//=============================================================================
//
//  UpdateMargins()
//
//
void UpdateMargins(const bool bForce)
{
    Style_UpdateAllMargins(Globals.hwndEdit, bForce);
}


//=============================================================================
//
//  UpdateSaveSettingsCmds()
//
//
enum class IniAccessStatus { Unavailable, Pending, Writable };

struct IniAccessState {
    std::wstring path;
    std::wstring fallback;
    bool softLocked = false;
    bool exclusive = false;
    bool loadOnly = false;
    ULONG serial = 0;
    IniAccessStatus status = IniAccessStatus::Unavailable;
};

struct IniAccessRun {
    std::wstring path;
    HWND hwnd;
    ULONG serial;
    bool loadOnly;
};

static IniAccessState s_iniAccess;
static std::atomic<bool> s_iniAccessWorker = false;
static ULONG s_iniAccessInFlightSerial = 0;
static SRWLOCK s_iniAccessPostLock = SRWLOCK_INIT;
static bool s_iniAccessStopping = false;

static bool IniAccessMatches()
{
    return s_iniAccess.path == Paths.IniFile && s_iniAccess.fallback == Paths.IniFileDefault &&
        s_iniAccess.softLocked == Flags.bSettingsFileSoftLocked &&
        s_iniAccess.exclusive == (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK) &&
        s_iniAccess.loadOnly == IsLoadOnlyIniFile();
}

static void InvalidateIniAccess()
{
    if (++s_iniAccess.serial == 0) { ++s_iniAccess.serial; }
    s_iniAccess.status = IniAccessStatus::Unavailable;
    Globals.bCanSaveIniFile = false;
}

static void StopIniAccess()
{
    AcquireSRWLockExclusive(&s_iniAccessPostLock);
    s_iniAccessStopping = true;
    ReleaseSRWLockExclusive(&s_iniAccessPostLock);
    InvalidateIniAccess();
}

static bool CanSaveIniAutomatically()
{
    return s_iniAccess.status == IniAccessStatus::Writable && IniAccessMatches() && Globals.bCanSaveIniFile;
}

static bool SaveAutomaticSettings()
{
    return CanSaveIniAutomatically() && SaveAllSettings(false);
}

static unsigned int WINAPI IniAccessObserver(LPVOID parameter) noexcept
{
    auto* const run = static_cast<IniAccessRun*>(parameter);
    bool const writable = CanAccessPathWithPolicy(run->path.c_str(), GENERIC_WRITE, run->loadOnly);
    AcquireSRWLockShared(&s_iniAccessPostLock);
    bool const posted = !s_iniAccessStopping &&
        PostMessage(run->hwnd, WM_INIACCESSCHECKED, run->serial, writable ? 1 : 0);
    ReleaseSRWLockShared(&s_iniAccessPostLock);
    if (!posted) { s_iniAccessWorker = false; }
    delete run;
    return 0;
}

static void RequestIniAccessCheck()
{
    if (!IniAccessMatches()) {
        InvalidateIniAccess();
        s_iniAccess.path = Paths.IniFile;
        s_iniAccess.fallback = Paths.IniFileDefault;
        s_iniAccess.softLocked = Flags.bSettingsFileSoftLocked;
        s_iniAccess.exclusive = FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
        s_iniAccess.loadOnly = IsLoadOnlyIniFile();
    }

    Globals.bCanSaveIniFile = false;
    if (s_iniAccess.path.empty() || s_iniAccess.loadOnly || (s_iniAccess.softLocked && s_iniAccess.exclusive)) {
        s_iniAccess.status = IniAccessStatus::Unavailable;
        return;
    }
    s_iniAccess.status = IniAccessStatus::Pending;
    if (s_iniAccessWorker.exchange(true)) { return; }

    if (++s_iniAccess.serial == 0) { ++s_iniAccess.serial; }
    s_iniAccessInFlightSerial = s_iniAccess.serial;
    auto* const run = new (std::nothrow) IniAccessRun{
        s_iniAccess.path, Globals.hwndMain, s_iniAccess.serial, s_iniAccess.loadOnly
    };
    if (!run) {
        s_iniAccessWorker = false;
        s_iniAccess.status = IniAccessStatus::Unavailable;
        return;
    }
    auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, IniAccessObserver, run, 0, nullptr));
    if (!thread) {
        delete run;
        s_iniAccessWorker = false;
        s_iniAccess.status = IniAccessStatus::Unavailable;
        return;
    }
    CloseHandle(thread);
}

static void RenderSaveSettingsCmds()
{
    bool const bSoftLocked = Flags.bSettingsFileSoftLocked;
    bool const bHaveIniFile = !Paths.IniFile.empty();
    bool const bHaveFallbackIniFile = !Paths.IniFileDefault.empty();
    bool const bCanSav = Globals.bCanSaveIniFile = CanSaveIniAutomatically();

    HMENU const hmenu = Globals.hMainMenu;

    CheckCmd(hmenu, IDM_SET_SAVESETTINGS, Settings.SaveSettings && !bSoftLocked);

    EnableCmd(hmenu, IDM_SET_SAVESETTINGS, bCanSav && !bSoftLocked);
    EnableCmd(hmenu, IDM_SET_SAVESETTINGSNOW, (bHaveIniFile || bHaveFallbackIniFile) && !bSoftLocked);
    EnableCmd(hmenu, CMD_OPENINIFILE, bHaveIniFile && !bSoftLocked);

    EnableCmd(hmenu, IDM_SET_REUSEWINDOW, bCanSav);
    EnableCmd(hmenu, IDM_SET_SINGLEFILEINSTANCE, bCanSav);
    EnableCmd(hmenu, IDM_VIEW_STICKYWINPOS, bCanSav);
    EnableCmd(hmenu, CMD_SAVEASDEFWINPOS, bCanSav);
    EnableCmd(hmenu, IDM_SET_NOSAVERECENT, bCanSav);
    EnableCmd(hmenu, IDM_SET_NOPRESERVECARET, Settings.SaveRecentFiles && bCanSav);
    EnableCmd(hmenu, IDM_SET_NOSAVEFINDREPL, bCanSav);
    EnableCmd(hmenu, IDM_SET_AUTOLOAD_MRU_FILE, bCanSav);

    DrawMenuBar(Globals.hwndMain);
}

void UpdateSaveSettingsCmds()
{
    if (!IsAppClosing()) { RequestIniAccessCheck(); }
    RenderSaveSettingsCmds();
}

static LRESULT HandleIniAccessChecked(WPARAM wParam, LPARAM lParam)
{
    if (static_cast<ULONG>(wParam) != s_iniAccessInFlightSerial) { return 0; }
    s_iniAccessWorker = false;
    if (static_cast<ULONG>(wParam) == s_iniAccess.serial && IniAccessMatches() &&
        s_iniAccess.status == IniAccessStatus::Pending) {
        s_iniAccess.status = lParam ? IniAccessStatus::Writable : IniAccessStatus::Unavailable;
        Globals.bCanSaveIniFile = lParam != 0;
        RenderSaveSettingsCmds();
    } else if (s_iniAccess.status == IniAccessStatus::Pending && !s_iniAccessWorker) {
        UpdateSaveSettingsCmds();
    }
    return 0;
}

// A save starts a check: closing right after it must not take the pending result for an unavailable file.
static void WaitForIniAccessCheck()
{
    constexpr ULONGLONG timeout = 1000;
    ULONGLONG const start = GetTickCount64();
    while (s_iniAccess.status == IniAccessStatus::Pending && GetTickCount64() - start < timeout) {
        MSG msg;
        if (PeekMessage(&msg, Globals.hwndMain, WM_INIACCESSCHECKED, WM_INIACCESSCHECKED, PM_REMOVE | PM_QS_POSTMESSAGE)) {
            HandleIniAccessChecked(msg.wParam, msg.lParam);
        } else {
            Sleep(10);
        }
    }
}


//=============================================================================
//
//  UndoRedoRecordingStart()
//
static void _UndoRedoRecordingStart()
{
    SciCall_SetUndoCollection(true);
    SciCall_EmptyUndoBuffer();
    SciCall_SetSavePoint();
    SciCall_SetChangeHistory(Settings.ChangeHistoryMode);
    SciCall_SetUndoSelectionHistory(SC_UNDO_SELECTION_HISTORY_ENABLED | SC_UNDO_SELECTION_HISTORY_SCROLL);
    UpdateMargins(true);
}

//=============================================================================
//
//  UndoRedoRecordingStop()
//
static void _UndoRedoRecordingStop()
{
    while (SciCall_GetUndoSequence() > 0)
        SciCall_EndUndoAction();
    SciCall_EmptyUndoBuffer();
    SciCall_SetSavePoint();
    SciCall_SetChangeHistory(SC_CHANGE_HISTORY_DISABLED);
    SciCall_SetUndoSelectionHistory(SC_UNDO_SELECTION_HISTORY_DISABLED);
    SciCall_SetUndoCollection(false);
}

//=============================================================================
//
//  UndoRedoReset()
//
void UndoRedoReset()
{
    _UndoRedoRecordingStop();
    _UndoRedoRecordingStart();
}


//=============================================================================
//
//  BeginUndoActionSelection()
//
LONG BeginUndoActionSelection()
{
    if (SciCall_GetUndoCollection()) {
        SciCall_BeginUndoAction();
        if (SciCall_GetUndoSequence() == 1) {
            DisableDocChangeNotification();
        }
    }
    return 0L;
}


//=============================================================================
//
//  EndUndoActionSelection()
//
void EndUndoActionSelection(const LONG token)
{
    UNREFERENCED_PARAMETER(token);
    if (SciCall_GetUndoCollection()) {
        SciCall_EndUndoAction();
        if (SciCall_GetUndoSequence() == 0) {
            EnableDocChangeNotification(EVM_Default);
            _ReportEditFailure(true); // the action's changes sent no notification
        }
    }
}


static inline bool IsFileVarLogFile()
{
    DocPos const len = SciCall_GetTextLength();
    if (len < 4) {
        return false;
    }
    char tch[6] = { '\0' };
    SciCall_GetText(COUNTOF(tch) - 1, tch); // up to 5 bytes, null-terminated
    if (memcmp(tch, ".LOG", 4) != 0) {
        return false;
    }
    return (len == 4) || (tch[4] == '\r') || (tch[4] == '\n');
}

//=============================================================================
//
//  FileIO()
//
//
bool FileIO(bool fLoad, LPCWSTR path, EditFileIOStatus* status,
    FileLoadFlags fLoadFlags, FileSaveFlags fSaveFlags, bool bSetSavePoint, HANDLE hSaveTarget, std::shared_ptr<FileRead> read)
{
    if (!path) {
        assert("FileIO: path must be non-null" && false);
        DiagLog(L"FileIO: path must be non-null\n");
        Globals.dwLastError = ERROR_INVALID_PARAMETER;
        return false;
    }
    bool bSuccess = false;

    if (fLoad) {
        bSuccess = EditLoadFile(Globals.hwndEdit, path, status, fLoadFlags, bSetSavePoint, std::move(read));
        if (bSuccess) {
            _ReportEditFailure(true);
            // A failed query keeps the previous view-only state.
            if (status->fileSnapshot.dwFileAttributes != INVALID_FILE_ATTRIBUTES) {
                Flags.bDocViewOnlyFromFileAttr = IsReadOnly(status->fileSnapshot.dwFileAttributes);
            }
        }
        UpdateDocumentReadOnlyState();
    }
    else {
        int idx = 0;
        if (MRU_FindPath(Globals.pFileMRU, path, &idx)) {
            bool const bSkipCaretMRU = !Settings.PreserveCaretPos || IsFileVarLogFile();
            Globals.pFileMRU->iEncoding[idx] = status->iEncoding;
            Globals.pFileMRU->iCaretPos[idx] = bSkipCaretMRU ? -1 : SciCall_GetCurrentPos();
            Globals.pFileMRU->iSelAnchPos[idx] = bSkipCaretMRU ? -1 : SciCall_GetAnchor();

            Globals.pFileMRU->bookMarks[idx] = EditGetBookmarkList(Globals.hwndEdit);
        }
        bSuccess = EditSaveFile(Globals.hwndEdit, path, status, fSaveFlags, Flags.bPreserveFileModTime, hSaveTarget);
    }
    return bSuccess;
}


//=============================================================================
//
//  ConsistentIndentationCheck()
//
//
bool ConsistentIndentationCheck(EditFileIOStatus* status)
{
    bool const hasTabOrSpaceIndent = (status->indentCount[I_TAB_LN] > 0) && (status->indentCount[I_SPC_LN] > 0);
    bool const hasMixedIndents = (status->indentCount[I_MIX_LN] > 0);
    //bool const hasIrregularIndentDepth = (status->indentCount[I_TAB_MOD_X] > 0) || (status->indentCount[I_SPC_MOD_X] > 0);

    if (hasTabOrSpaceIndent || hasMixedIndents /*|| hasIrregularIndentDepth */) {

        if (WarnIndentationDlg(Globals.hwndMain, status)) {

            bool const useTabs = SciCall_GetUseTabs();
            SciCall_SetUseTabs(status->iGlobalIndent == I_TAB_LN);

            EditIndentBlock(Globals.hwndEdit, SCI_LINEINDENT, true, true);
            EditIndentBlock(Globals.hwndEdit, SCI_LINEDEDENT, true, true);

            SciCall_SetUseTabs(useTabs);

            Sci_GotoPosChooseCaret(0);

        } else {
            status->iGlobalIndent = I_MIX_LN;
            return false;
        }
    }
    return true;
}


//=============================================================================
//
//  FileLoad()
//
//

static inline void _ResetFileWatchingMode() {
    if (FileWatching.MonitoringLog) {
        KillTimer(Globals.hwndMain, ID_LOGROTATETIMER);
        FileWatching.LogRotateRetryCount = 0;
        FileWatching.MonitoringLog = false;
        SciCall_SetEndAtLastLine(!Settings.ScrollPastEOF);
        UpdateDocumentReadOnlyState();
        CheckCmd(GetMenu(Globals.hwndMain), IDM_VIEW_CHASING_DOCTAIL, false);
    }

    FileWatching.FileWatchingMode = Settings.FileWatchingMode;
}

// Shows the Open dialog in directory and loads the selected file.
static bool _OpenFileInDirectory(LPCWSTR directory, FileLoadFlags fLoadFlags)
{
    std::wstring file;
    return OpenFileDlg(Globals.hwndMain, file, directory) && FileLoad(file.c_str(), fLoadFlags, 0, 0);
}

static void _ReportFailedLoad(LPCWSTR path)
{
    WCHAR displayName[80];
    Path_GetDisplayNamePath(displayName, 80, path, L"<unknown>", false);
    InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_LOADFILE, displayName);
}

// A failed load keeps the current file and its watch state, unless it cleared the document.
static void _HandleFailedLoad(const EditFileIOStatus& status, LPCWSTR path)
{
    if (status.bTextDiscarded) {
        FileLoad(L"", FLF_New | FLF_DontSave, 0, 0); // Save must not write the empty document over a file
    }
    if (status.bOutOfMemory) {
        InfoBoxLastError(path, ERROR_NOT_ENOUGH_MEMORY);
    }
    else if (status.bTextDiscarded || !(status.bSizeReported || status.bUnknownExt || status.bLoadCanceled)) {
        _ReportFailedLoad(path);
    }
    InstallFileWatching(true);
}

// What a load needs to know about its file before reading it.
struct LoadTarget {
    std::wstring path; // normalized
    std::wstring base = Paths.WorkingDirectory;
    std::wstring currentFile = Paths.CurrentFile;
    std::wstring iniFile = Paths.IniFile;
    bool searchPath = Flags.bSearchPathIfRelative;
    bool resolveUNC = Settings.ResolveToUNCPaths;
    bool reload = false; // a reload needs the path only
    bool isCurrentFile = false;
    bool isSettingsFile = false;
    DWORD error = ERROR_SUCCESS;
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    bool canceled = false;
};

// As a load resolves it (long names, real path); best effort: a wait that is given up leaves it as it is.
static void _NormalizeDocumentPath(std::wstring& path)
{
    auto const result = std::make_shared<std::wstring>(path);
    if (RunFileJob(path.c_str(), [result, base = Paths.WorkingDirectory, resolveUNC = Settings.ResolveToUNCPaths](const std::atomic<bool>&) {
            Path_NormalizeText(*result, base.c_str(), true, false, resolveUNC);
        })) {
        path = *result;
    }
}

// The shell looks at the file.
static void _AddToRecentDocs()
{
    if (Flags.ShellUseSystemMRU) {
        (void)RunFileJob(Paths.CurrentFile.c_str(), [path = Paths.CurrentFile](const std::atomic<bool>&) { AddFilePathToRecentDocs(path.c_str()); });
    }
}

// Null if the user canceled or the job could not run.
static std::shared_ptr<LoadTarget> _ResolveLoadTarget(LPCWSTR path, bool reload)
{
    auto const target = std::make_shared<LoadTarget>();
    target->path = path;
    target->reload = reload;
    bool const resolved = RunFileJob(path, [target](const std::atomic<bool>& canceled) {
        // best-effort
        Path_NormalizeText(target->path, target->base.c_str(), true, target->searchPath, target->resolveUNC);
        LPCWSTR const file = target->path.c_str();
        target->isSettingsFile = Path_StrgComparePathText(file, target->iniFile.c_str(), target->base.c_str(), true, target->resolveUNC) == 0;
        if (!target->reload) {
            target->isCurrentFile = Path_StrgComparePathText(file, target->currentFile.c_str(), target->base.c_str(), true, target->resolveUNC) == 0;
            target->error = Path_QueryAttributesPath(file, &target->attributes);
        }
        target->canceled = canceled;
    });
    if (!resolved) {
        _ReportFailedLoad(path);
        return nullptr;
    }
    return target->canceled ? nullptr : target;
}

// Creates an empty file; its time stamp goes to status.
static DWORD _CreateDocumentFile(LPCWSTR path, EditFileIOStatus* status)
{
    struct Creation {
        std::wstring path;
        DWORD error = ERROR_SUCCESS;
        bool hasWriteTime = false;
        FILETIME writeTime = {};
    };
    auto const creation = std::make_shared<Creation>();
    creation->path = path;
    if (!RunFileJob(path, [creation](const std::atomic<bool>& canceled) {
            if (canceled) {
                creation->error = ERROR_OPERATION_ABORTED;
                return;
            }
            HandlePtr const file = MakeHandlePtr(Path_CreateFilePath(creation->path.c_str(), GENERIC_READ | GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
            creation->error = file ? ERROR_SUCCESS : GetLastError();
            creation->hasWriteTime = file && GetFileTime(file.get(), nullptr, nullptr, &creation->writeTime);
        })) {
        return ERROR_OPERATION_ABORTED;
    }
    status->hasFileSnapshot = creation->hasWriteTime;
    status->fileSnapshot.ftLastWriteTime = creation->writeTime;
    return creation->error;
}

// A reload ignores path and reads Paths.CurrentFile after the save prompt; read: its file, if a background job read it.
static bool _FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos curPos, const DocLn visLn,
                      std::shared_ptr<FileRead> read = nullptr)
{
    bool fSuccess = false;
    bool const bReloadFile = (fLoadFlags & FLF_Reload);

    EditFileIOStatus fioStatus = INIT_FILEIO_STATUS;
    fioStatus.iEOLMode = Settings.DefaultEOLMode;
    fioStatus.iEncoding = Settings.DefaultEncoding;

    if (IsWaitingForFileJob()) {
        return false;
    }
    if (!(fLoadFlags & FLF_DontSave)) {
        if (!FileSave(FSF_Ask)) {
            return false;
        }
    }
    // An edit during a wait below was not part of the save question.
    auto const isEdited = [revision = Globals.documentRevision] { return revision != Globals.documentRevision && IsSaveNeeded(); };
    if (bReloadFile && !FinishBackgroundSave(std::nullopt, false)) {
        return false;
    }

    EditBookmarkResetNavigation();

    if (fLoadFlags & FLF_New) {

        ResetEncryption();
        DropBackgroundSave();
        if (FocusedView.HideNonMatchedLines) {
            EditToggleView(Globals.hwndEdit);
        }

        if (!s_IsThisAnElevatedRelaunch) {
            Flags.bPreserveFileModTime = DefaultFlags.bPreserveFileModTime;
        }

        InstallFileWatching(false);
        Paths.CurrentFile.clear();
        SetFileObservationData(true, nullptr);
        Flags.bDocViewOnlyFromFileAttr = false;
        SetKnownFileReadOnly(false);
        _SetEnumWindowsItems(Globals.hwndMain);
        if (!s_flagKeepTitleExcerpt) {
            StringCchCopy(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), L"");
        }
        FileVars_GetFromData(nullptr, 0, &Globals.fvCurFile); // init-reset

        EditSetNewText(Globals.hwndEdit, "", 0, false, false);
        UpdateDocumentReadOnlyState();

        SciCall_SetEOLMode(Settings.DefaultEOLMode);
        Encoding_Current(Settings.DefaultEncoding);

        Style_SetDefaultLexer(Globals.hwndEdit);

        SetSaveDone();

        // Restart file watching
        AutoSaveStop();
        if (Settings.ResetFileWatching) {
            _ResetFileWatchingMode();
        }
        InstallFileWatching(true);

        Flags.bSettingsFileSoftLocked = false;
        UpdateSaveSettingsCmds();

        UndoRedoReset();

        UpdateToolbar();
        UpdateMargins(true);
        if (NP3_GetZoomPercent() != NP3_DEFAULT_ZOOM) {
            ShowZoomCallTip();
        }

        return true;
    }

    // Read only after the save prompt: Save As replaces the current file.
    LPCWSTR const source = bReloadFile ? Paths.CurrentFile.c_str() : path;
    std::wstring openPath;
    if (*source) {
        openPath.assign(source);
    }
    else if (!OpenFileDlg(Globals.hwndMain, openPath, L"")) {
        return false;
    }
    std::shared_ptr<LoadTarget> target;
    if (!read) {
        target = _ResolveLoadTarget(openPath.c_str(), bReloadFile);
        if (!target || (!bReloadFile && target->isCurrentFile)) {
            return false;
        }
        openPath = target->path;
    }
    if (!bReloadFile && Flags.bSingleFileInstance) {

        HWND hwnd = nullptr;
        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, openPath.c_str());
        if (lookup == InstanceLookupResult::Failed) {
            return false;
        }
        if (lookup == InstanceLookupResult::Found) {
            if (!s_bInitAppDone || IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONQUESTION, Constants.SuppressKey.InfoInstanceExist, IDS_MUI_ASK_INSTANCE_EXISTS))) {
                if (IsIconic(hwnd)) {
                    ShowWindowAsync(hwnd, SW_RESTORE);
                }
                if (!IsWindowVisible(hwnd)) {
                    SendMessage(hwnd, WM_TRAYMESSAGE, 0, WM_LBUTTONDBLCLK);
                    SendMessage(hwnd, WM_TRAYMESSAGE, 0, WM_LBUTTONUP);
                }
                LockSetForegroundWindow(LSFW_UNLOCK);
                SetForegroundWindow(hwnd);
            }
            return false;
        }
    }

    // A failed query must not offer to create a file that may exist.
    bool missing = false;
    if (!bReloadFile) {
        if (target->error != ERROR_SUCCESS) {
            InfoBoxLastError(openPath.c_str(), target->error);
            return false;
        }
        missing = !IsExistingFile(target->attributes.dwFileAttributes);
    }
    if (isEdited()) {
        return false;
    }

    // Ask to create a new file...
    if (missing) {
        bool bCreateFile = s_flagQuietCreate;
        if (!bCreateFile) {

            WCHAR szDisplayName[MAX_PATH_EXPLICIT] = { L'\0' };
            GetLngString(IDS_MUI_UNTITLED, szDisplayName, COUNTOF(szDisplayName));
            Path_GetDisplayNamePath(szDisplayName, COUNTOF(szDisplayName), openPath.c_str(), nullptr, false);

            if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONQUESTION, nullptr, IDS_MUI_ASK_CREATE, szDisplayName))) {
                _CanonicalizeWorkingPath(openPath);
                bCreateFile = true;
            }
        }
        if (bCreateFile) {
            Globals.dwLastError = _CreateDocumentFile(openPath.c_str(), &fioStatus);
            if (isEdited()) {
                return false;
            }
            fSuccess = (Globals.dwLastError == ERROR_SUCCESS);
            if (fSuccess) {
                ResetEncryption();
                FileVars_GetFromData(nullptr, 0, &Globals.fvCurFile); // init/reset
                Flags.bDocViewOnlyFromFileAttr = false; // created writable: FileIO's query does not run for it
                EditSetNewText(Globals.hwndEdit, "", 0, false, false);
                SciCall_SetEOLMode(Settings.DefaultEOLMode);
                Style_SetDefaultLexer(Globals.hwndEdit);
                if (Encoding_IsValid(Encoding_Forced(CPI_GET))) {
                    fioStatus.iEncoding = Encoding_Forced(CPI_GET);
                    Encoding_Current(fioStatus.iEncoding);
                }
                else {
                    fioStatus.iEncoding = Globals.fvCurFile.iEncoding;
                    Encoding_Current(Globals.fvCurFile.iEncoding);
                }
            }
        }
        else {
            return false;
        }
    }
    else {
        int idx = 0;
        if (!bReloadFile && MRU_FindPath(Globals.pFileMRU, openPath.c_str(), &idx)) {
            fioStatus.iEncoding = Globals.pFileMRU->iEncoding[idx];
            if (Encoding_IsValid(fioStatus.iEncoding)) {
                Encoding_SrcWeak(fioStatus.iEncoding);
            }
        }
        else {
            fioStatus.iEncoding = Encoding_GetCurrent();
        }

        fSuccess = FileIO(true, openPath.c_str(), &fioStatus, fLoadFlags, FSF_None, !(bReloadFile || s_IsThisAnElevatedRelaunch), nullptr, read);
    }

    bool bUnknownLexer = s_flagLexerSpecified;

    if (fSuccess) {

        DropBackgroundSave();

        // keep change-history on reload (!)
        if (!bReloadFile) {
            UndoRedoReset();
        }

        if (!s_IsThisAnElevatedRelaunch) {
            Flags.bPreserveFileModTime = DefaultFlags.bPreserveFileModTime;
        }

        InstallFileWatching(false); // terminate previous before changing the current path
        Paths.CurrentFile = openPath;
        SetKnownFileReadOnly(Flags.bDocViewOnlyFromFileAttr); // after the stop: a running watch of the previous file would overwrite it

        _SetEnumWindowsItems(Globals.hwndMain);

        if (!s_flagKeepTitleExcerpt) {
            StringCchCopy(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), L"");
        }

        if (!s_flagLexerSpecified) { // flagLexerSpecified will be cleared
            bUnknownLexer = !Style_SetLexerFromFile(Globals.hwndEdit, Paths.CurrentFile.c_str());
        }
        SciCall_SetEOLMode(fioStatus.iEOLMode);
        Encoding_Current(fioStatus.iEncoding); // load may change encoding

        int     idx = 0;
        DocPos  iCaretPos = -1;
        DocPos  iAnchorPos = -1;
        LPCWSTR pszBookMarks = L"";
        if (!bReloadFile && MRU_FindPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), &idx)) {
            iCaretPos = Globals.pFileMRU->iCaretPos[idx];
            iAnchorPos = Globals.pFileMRU->iSelAnchPos[idx];
            pszBookMarks = Globals.pFileMRU->bookMarks[idx].c_str();
        }
        if (!(Flags.bDoRelaunchElevated || s_IsThisAnElevatedRelaunch)) {
            if (MRU_AddPathChecked(Globals.pFileMRU, Paths.CurrentFile.c_str(), Flags.RelativeFileMRU, Flags.PortableMyDocs,
                                   fioStatus.iEncoding, iCaretPos, iAnchorPos, pszBookMarks, nullptr)) {
                pszBookMarks = Globals.pFileMRU->bookMarks[0].c_str();
            }
        }

        EditSetBookmarkList(Globals.hwndEdit, pszBookMarks);
        if (IsFindPatternEmpty()) {
            SetFindPattern(MRU_Enum(Globals.pMRUfind, 0).c_str());
        }

        // Install watching of the current file
        AutoSaveStop();
        if (!bReloadFile && Settings.ResetFileWatching) {
            _ResetFileWatchingMode();
        }

        // consistent settings file handling (if loaded in editor)
        if (target) {
            Flags.bSettingsFileSoftLocked = target->isSettingsFile;
        }

        // the .LOG feature ... (initial open only)
        if (!bReloadFile && IsFileVarLogFile()) {
            Sci_SetCaretScrollDocEnd();
            UndoTransActionBegin();
            SciCall_NewLine();
            SendWMCommand(Globals.hwndMain, IDM_EDIT_INSERT_SHORTDATE);
            SciCall_DocumentEnd();
            SciCall_NewLine();
            EndUndoTransAction();
        }

        if (!bReloadFile) {
            UpdateSaveSettingsCmds();
        }

        // set historic caret/selection  pos (suppressed for .LOG files - datetime placement wins)
        if (!IsFileVarLogFile() && !FileWatching.MonitoringLog && (s_flagChangeNotify != FILE_WATCHING_MODE::FWM_AUTORELOAD)) {
            if ((iCaretPos >= 0) && (iAnchorPos >= 0)) {
                Sci_SetStreamSelection(iAnchorPos, iCaretPos, true);
                Sci_ScrollSelectionToView();
            }
            else {
                Sci_GotoPosChooseCaret(0);
            }
        }

        // Show warning: Unicode file loaded as ANSI
        if (fioStatus.bUnicodeErr) {
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_UNICODE);
        }

        // Show inconsistent line endings warning
        Globals.bDocHasInconsistentEOLs = fioStatus.bInconsistentEOLs;
        Globals.bDocUTF8WithNul = fioStatus.bUTF8WithNul;

        bool const bCheckFile = !Globals.CmdLnFlag_PrintFileAndLeave && !fioStatus.bEncryptedRaw && !(fioStatus.bUnknownExt && bUnknownLexer) && !bReloadFile;
        //&& (fioStatus.iEncoding == Settings.DefaultEncoding) ???

        bool const bCheckEOL = bCheckFile && !fioStatus.bMaybeBinary && Globals.bDocHasInconsistentEOLs && Settings.WarnInconsistEOLs;

        if (bCheckEOL && !Style_MaybeBinaryFile(Globals.hwndEdit, Paths.CurrentFile.c_str())) {
            if (WarnLineEndingDlg(Globals.hwndMain, &fioStatus)) {
                UndoTransActionBegin();
                SciCall_ConvertEOLs(fioStatus.iEOLMode);
                EndUndoTransAction();
                Globals.bDocHasInconsistentEOLs = false;
            }
            SciCall_SetEOLMode(fioStatus.iEOLMode);
        }

        // Show inconsistent indentation
        fioStatus.iGlobalIndent = I_MIX_LN; // init

        bool const bCheckIndent = bCheckFile && !fioStatus.bMaybeBinary && !Flags.bHugeFileLoadState && Settings.WarnInconsistentIndents;

        bool const bIndentChecked = bCheckIndent && !Style_MaybeBinaryFile(Globals.hwndEdit, Paths.CurrentFile.c_str());
        if (bIndentChecked) {
            EditIndentationStatistic(Globals.hwndEdit, &fioStatus);
            ConsistentIndentationCheck(&fioStatus);
        }

        if (Settings.AutoDetectIndentSettings && !Globals.CmdLnFlag_PrintFileAndLeave) {
            // a skipped check left no statistic; a conversion in the check made its statistic stale
            if (!bIndentChecked || (fioStatus.iGlobalIndent != I_MIX_LN)) {
                EditIndentationStatistic(Globals.hwndMain, &fioStatus); // new statistic needed
            }
            Globals.fvCurFile.bTabsAsSpaces = (fioStatus.indentCount[I_TAB_LN] < fioStatus.indentCount[I_SPC_LN]) ? true : false;
            SciCall_SetUseTabs(!Globals.fvCurFile.bTabsAsSpaces);
        }

        InstallFileWatchingImpl(true, true, fioStatus.hasFileSnapshot ? &fioStatus.fileSnapshot : nullptr);
        if (!(Flags.bDoRelaunchElevated || s_IsThisAnElevatedRelaunch)) {
            _AddToRecentDocs();
        }
    }
    else {
        _HandleFailedLoad(fioStatus, openPath.c_str());
    }

    if (curPos > 0) {
        SciCall_GotoPos(curPos);
    }
    if (visLn > 0) {
        SciCall_SetFirstVisibleLine(visLn);
    }

    UpdateMargins(true);
    if (NP3_GetZoomPercent() != NP3_DEFAULT_ZOOM) {
        ShowZoomCallTip();
    }
    UpdateToolbar_Now(Globals.hwndMain);

    return fSuccess;
}



bool FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos curPos, const DocLn visLn)
{
    if (!path || (fLoadFlags & FLF_Reload)) {
        assert("FileLoad: path must be non-null; reloads use FileReload" && false);
        DiagLog(L"FileLoad: path must be non-null; reloads use FileReload\n");
        return false;
    }
    return _FileLoad(path, fLoadFlags, curPos, visLn);
}

bool FileReload(const FileLoadFlags fLoadFlags, const DocPos curPos, const DocLn visLn)
{
    return _FileLoad(L"", fLoadFlags | FLF_Reload, curPos, visLn);
}


//=============================================================================
//
//  FileRevert()
//
static bool _FileRevert(bool bIgnoreCmdLnEnc, std::shared_ptr<FileRead> read)
{
    if (Paths.CurrentFile.empty()) {
        return false;
    }

    DocPos const curPos = SciCall_GetCurrentPos();
    DocLn const  firstVisibleLine = SciCall_GetFirstVisibleLine();
    DocLn const  curLineNum = Sci_GetCurrentLineNumber();
    DocPos const curColumnNum = Sci_GetCurrentColumnNumber();

    bool const bIsAtDocEnd = (curLineNum >= (Sci_GetLastDocLineNumber() - Settings2.CurrentLineVerticalSlop));

    Encoding_SrcWeak(CPI_NONE);
    if (bIgnoreCmdLnEnc) {
        Encoding_Forced(CPI_NONE);  // ignore history too
    } else {
        Encoding_SrcWeak(Encoding_GetCurrent());
    }

    //~InstallFileWatching(false); // terminate
    FileLoadFlags fLoadFlags = FLF_DontSave | FLF_Reload;
    fLoadFlags |= Settings.SkipUnicodeDetection ? FLF_SkipUnicodeDetect : FLF_None;
    fLoadFlags |= Settings.SkipANSICodePageDetection ? FLF_SkipANSICPDetection : FLF_None;
    bool const result = _FileLoad(L"", fLoadFlags, curPos, firstVisibleLine, std::move(read));
    //~InstallFileWatching(true);

    if (result) {
        bool bPreserveView = !IsFileVarLogFile();
        if (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_AUTORELOAD) {
            if (bIsAtDocEnd || (s_flagChangeNotify == FILE_WATCHING_MODE::FWM_AUTORELOAD)) {
                bPreserveView = false;
            }
        }
        if (bPreserveView) {
            Sci_GotoPosChooseCaret(SciCall_FindColumn(curLineNum, curColumnNum));
        }
        else { // watch document end
            Sci_SetCaretScrollDocEnd();
        }
        SetSaveDone();
    }

    UpdateToolbar();
    UpdateMargins(true);

    return result;
}

bool FileRevert(bool bIgnoreCmdLnEnc)
{
    return _FileRevert(bIgnoreCmdLnEnc, nullptr);
}


//=============================================================================
//
//  DoElevatedRelaunch()
//
//
// The event an elevated relaunch sets once it has loaded the snapshot; both sides derive it from the snapshot's unique name.
static std::wstring _RelaunchLoadedEventName(LPCWSTR snapshot)
{
    std::wstring name(L"Local\\Notepad3_Relaunch_");
    name += Path_FindFileNamePath(snapshot);
    return name;
}

bool DoElevatedRelaunch(EditFileIOStatus* pFioStatus, bool bAutoSaveOnRelaunch)
{
    if (IsWaitingForFileJob() || !FinishBackgroundSave(std::nullopt, false)) {
        Globals.dwLastError = ERROR_BUSY;
        return false;
    }
    SaveAutomaticSettings();

    Flags.bDoRelaunchElevated = true;

    WCHAR wchFlags[32] = { L'\0' };
    if (IsAppClosing()) {
        StringCchCat(wchFlags, COUNTOF(wchFlags), L"/UC ");
    }
    if (bAutoSaveOnRelaunch) {
        StringCchCat(wchFlags, COUNTOF(wchFlags), L"/QS ");
    }
    if (Flags.bPreserveFileModTime) {
        StringCchCat(wchFlags, COUNTOF(wchFlags), L"/RP ");
    }

    DocPos const iCurPos = SciCall_GetCurrentPos();
    int const iCurLn = static_cast<int>(SciCall_LineFromPosition(iCurPos)) + 1;
    int const iCurCol = static_cast<int>(SciCall_GetColumn(iCurPos)) + 1;
    WININFO const wi = GetMyWindowPlacement(Globals.hwndMain, nullptr, 0, false);

    WCHAR wchTempFileName[MAX_PATH_EXPLICIT + 1] = { L'\0' };
    WCHAR wchTempPathBuffer[MAX_PATH_EXPLICIT + 1] = { L'\0' };
    std::wstring snapshot;
    bool guardCreated = false;
    bool snapshotCreated = false;
    bool sameAsGuard = false;
    bool launched = false;
    bool keepFiles = false; // an unconfirmed child may still own the snapshot
    // Held until the child confirms its load: others may read the snapshot, not change, replace or delete it.
    HANDLE snapshotFile = INVALID_HANDLE_VALUE;
    HANDLE loaded = nullptr;
    HANDLE child = nullptr;
    DWORD const error = [&]() -> DWORD {
        if (!pFioStatus) {
            return ERROR_INVALID_PARAMETER;
        }
        DWORD const tempLength = GetTempPathW(MAX_PATH_EXPLICIT, wchTempPathBuffer);
        if (!tempLength || tempLength >= MAX_PATH_EXPLICIT) {
            return tempLength ? ERROR_INSUFFICIENT_BUFFER : GetLastError();
        }
        if (!GetTempFileNameW(wchTempPathBuffer, L"NP3", 0, wchTempFileName)) {
            return GetLastError();
        }
        guardCreated = true;
        snapshot.assign(wchTempFileName);
        size_t const dot = snapshot.find_last_of(L'.');
        if (dot == std::wstring::npos) {
            return ERROR_INVALID_NAME;
        }
        snapshot.resize(dot);
        snapshot += !Paths.CurrentFile.empty() ? Path_FindExtensionPath(Paths.CurrentFile.c_str()) : L".txt";
        sameAsGuard = StrEqualsOrdinalI(snapshot.c_str(), wchTempFileName);
        snapshotFile = Path_CreateFilePath(snapshot.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                           sameAsGuard ? OPEN_EXISTING : CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (snapshotFile == INVALID_HANDLE_VALUE) {
            return GetLastError();
        }
        snapshotCreated = !sameAsGuard;
        Globals.dwLastError = ERROR_SUCCESS;
        // the elevated instance's save applies the fixes; a cancelled relaunch leaves the document unchanged
        if (!FileIO(false, snapshot.c_str(), pFioStatus, FLF_None, FSF_SaveCopy | FSF_AsIs, true, snapshotFile)) {
            return Globals.dwLastError ? Globals.dwLastError : ERROR_WRITE_FAULT;
        }
        WCHAR encoding[80] = { L'\0' };
        Encoding_GetNameW(Encoding_GetCurrent(), encoding, COUNTOF(encoding));
        WCHAR position[160] = { L'\0' };
        if (FAILED(StringCchPrintfW(position, COUNTOF(position), L"/pos " WINDOWPOS_STRGFORMAT L" /g %i,%i ",
                wi.x, wi.y, wi.cx, wi.cy, wi.dpi, static_cast<int>(wi.max), iCurLn, iCurCol))) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        std::wstring args(wchFlags);
        args += L"/";
        args += encoding;
        args += L" ";
        args += position;
        args += L"/" RELAUNCH_ELEVATED_BUF_ARG L"\"";
        args += snapshot;
        args += L"\" ";
        if (!Paths.CurrentFile.empty()) {
            args += L" \"";
            args += Paths.CurrentFile;
            args += L"\"";
        }
        loaded = CreateEventW(nullptr, TRUE, FALSE, _RelaunchLoadedEventName(snapshot.c_str()).c_str());
        if (!loaded) {
            return GetLastError();
        }
        if (!RelaunchElevated(args.c_str(), &child)) {
            DWORD const launchError = GetLastError();
            return launchError ? launchError : ERROR_GEN_FAILURE;
        }
        // the launch returns after the child's first idle moment, usually after its load
        HANDLE const waitFor[] = { loaded, child };
        DWORD const waited = child ? WaitForMultipleObjects(2, waitFor, FALSE, RELAUNCH_LOADED_TIMEOUT_MS)
                                   : WaitForSingleObject(loaded, RELAUNCH_LOADED_TIMEOUT_MS);
        if (waited == WAIT_TIMEOUT) {
            keepFiles = true;
            InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_RELAUNCH_UNCONFIRMED, snapshot.c_str());
            return ERROR_TIMEOUT;
        }
        if (waited != WAIT_OBJECT_0) {
            return (waited == WAIT_FAILED) ? GetLastError() : ERROR_PROCESS_ABORTED;
        }
        launched = true;
        SetSaveDone();
        return ERROR_SUCCESS;
    }();
    if (loaded) {
        CloseHandle(loaded);
    }
    if (child) {
        CloseHandle(child);
    }
    if (snapshotFile != INVALID_HANDLE_VALUE) {
        CloseHandle(snapshotFile);
    }
    // the child cannot delete a held snapshot, so it is removed here after a confirmed load as well
    if (!keepFiles) {
        if (snapshotCreated) {
            (void)Path_DeleteFilePath(snapshot.c_str()); // best effort
        }
        if (guardCreated) {
            DeleteFileW(wchTempFileName);
        }
    }
    if (!launched) {
        Globals.dwLastError = error ? error : ERROR_GEN_FAILURE;
        Flags.bDoRelaunchElevated = false;
    }
    return Flags.bDoRelaunchElevated;
}


//=============================================================================

static void _MRU_UpdateSession()
{
    int idx = 0;
    if (MRU_FindPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), &idx)) {
        bool const bSkipCaretMRU = !Settings.PreserveCaretPos || IsFileVarLogFile();
        Globals.pFileMRU->iEncoding[idx] = Encoding_GetCurrent();
        Globals.pFileMRU->iCaretPos[idx] = bSkipCaretMRU ? -1 : SciCall_GetCurrentPos();
        Globals.pFileMRU->iSelAnchPos[idx] = bSkipCaretMRU ? -1 : (Sci_IsMultiOrRectangleSelection() ? -1 : SciCall_GetAnchor());
        Globals.pFileMRU->bDirty[idx] = true;
        Globals.pFileMRU->bookMarks[idx] = EditGetBookmarkList(Globals.hwndEdit);
    }
}

static void _MRU_AddSession()
{
    bool const   bIsLogFile = IsFileVarLogFile();
    cpi_enc_t    const iCurrEnc = Encoding_GetCurrent();
    const DocPos iCaretPos = bIsLogFile ? -1 : SciCall_GetCurrentPos();
    const DocPos iAnchorPos = bIsLogFile ? -1 : (Sci_IsMultiOrRectangleSelection() ? -1 : SciCall_GetAnchor());
    std::wstring const bookMarks = EditGetBookmarkList(Globals.hwndEdit);
    MRU_AddPath(Globals.pFileMRU, Paths.CurrentFile.c_str(), Flags.RelativeFileMRU, Flags.PortableMyDocs, iCurrEnc, iCaretPos, iAnchorPos, bookMarks.c_str());
}

// ----------------------------------------------------------------------------
//
//  FileSave()
//
//
void _PrepareSaveDialogDirectory(std::wstring& directory, const std::wstring& lastCopyDirectory, bool saveCopy)
{
    if (saveCopy && !lastCopyDirectory.empty()) {
        directory = lastCopyDirectory;
    } else {
        directory.assign(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
    }
}

void _RememberSaveCopyDirectory(std::wstring& lastCopyDirectory, LPCWSTR file)
{
    assert(file);
    std::wstring_view const directory = Path_DirectoryViewText(file);
    if (directory.empty()) {
        lastCopyDirectory.clear();
    } else {
        lastCopyDirectory.assign(directory);
    }
}

static void _FinishSave(const FileSaveFlags fSaveFlags, const EditFileIOStatus& status)
{
    bool const bSaveCopy = (fSaveFlags & FSF_SaveCopy) != 0;
    if (!bSaveCopy) {
        SetFileObservationData(true, status.hasFileSnapshot ? &status.fileSnapshot : nullptr);
    }
    if (bSaveCopy || Flags.bDoRelaunchElevated) {
        _MRU_UpdateSession();
        return;
    }
    _MRU_AddSession();
    _AddToRecentDocs();
    if ((fSaveFlags & FSF_SaveAs) && Settings.ResetFileWatching) {
        _ResetFileWatchingMode();
    }
    InstallFileWatching(true);
}

// An automatic save asks nothing. Its failure stops the timer (the next edit restarts it) and is
// reported once, until a save succeeds or the user saves. At shutdown the save question follows
// instead; a failure at suspend is reported.
static bool s_bAutoSaveFailureReported = false;

static void _ReportAutoSaveFailure(bool report)
{
    AutoSaveStop();
    if (report && !s_bAutoSaveFailureReported) {
        s_bAutoSaveFailureReported = true;
        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_SAVEFILE, Paths.CurrentFile.c_str());
    }
}

// Path_QueryAttributesPath in a job; ERROR_OPERATION_ABORTED if the user gave it up.
static DWORD _QueryFileState(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* attributes)
{
    struct Query {
        std::wstring path;
        DWORD error = ERROR_SUCCESS;
        WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    };
    auto const query = std::make_shared<Query>();
    query->path = path;
    if (!RunFileJob(path, [query](const std::atomic<bool>&) { query->error = Path_QueryAttributesPath(query->path.c_str(), &query->attributes); })) {
        return ERROR_OPERATION_ABORTED;
    }
    *attributes = query->attributes;
    return query->error;
}

bool FileSave(FileSaveFlags fSaveFlags)
{
    if (IsWaitingForFileJob()) {
        return false;
    }
    (void)FinishBackgroundSave(std::nullopt, false); // after a cancel the user can still discard the document or save it to another drive

    bool fSuccess = false;
    bool bWatchStopped = false;
    FileSaveFlags const passedFlags = fSaveFlags & FSF_AutoSave; // reaches EditSaveFile on every path
    bool const bAutoSave = (fSaveFlags & FSF_AutoSave) != 0;
    if (!bAutoSave) {
        s_bAutoSaveFailureReported = false;
    }

    EditFileIOStatus fioStatus = INIT_FILEIO_STATUS;
    fioStatus.iEncoding        = Encoding_GetCurrent();
    fioStatus.iEOLMode         = SciCall_GetEOLMode();

    bool bIsEmptyNewFile = false;
    if (Flags.SaveBlankNewFile) {
        bIsEmptyNewFile = (Paths.CurrentFile.empty() && (SciCall_GetTextLength() <= 0LL));
    }
    else {
        if (Paths.CurrentFile.empty()) {
            DocPos const cchText = SciCall_GetTextLength();
            if (cchText <= 0) {
                bIsEmptyNewFile = true;
            }
            else {
                struct Sci_TextToFindFull ft = { { 0, 0 }, "\\S+", { 0, 0 } };
                ft.chrg.cpMax = Sci_GetDocEndPosition();
                DocPos const iPos = SciCall_FindTextFull(SCFIND_REGEXP, &ft);
                bIsEmptyNewFile = ((iPos < 0) || (iPos >= ft.chrg.cpMax));
            }
        }
    }

    // a kept file change is written by an explicit save only: a prompt would offer to overwrite the external change with an unmodified buffer
    bool const bKeptChange = IsKeptFileChange() && !(fSaveFlags & FSF_Ask);
    bool const bSaveNeeded = (IsSaveNeeded() || bKeptChange || (Settings.FixTrailingBlanks && EditHasTrailingBlanks())) && !bIsEmptyNewFile;

    if (!(fSaveFlags & FSF_SaveAs) && !(fSaveFlags & FSF_SaveAlways) && !bSaveNeeded) {
        _MRU_UpdateSession();
        AutoSaveStop();
        return true;
    }

    if (fSaveFlags & FSF_Ask) {
        // File or "Untitled" ...
        WCHAR wchFileName[XHUGE_BUFFER] = { L'\0' };

        GetLngString(IDS_MUI_UNTITLED, wchFileName, COUNTOF(wchFileName));
        if (!Paths.CurrentFile.empty()) {
            // Format as "<filename>\n=>\n<dir>" for readability
            std::wstring const directory(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
            WCHAR wchFileOnly[MAX_PATH_EXPLICIT] = { L'\0' };
            WCHAR wchDirDisplay[MAX_PATH_EXPLICIT] = { L'\0' };
            Path_GetDisplayNamePath(wchFileOnly, COUNTOF(wchFileOnly), Paths.CurrentFile.c_str(), nullptr, true);
            Path_GetDisplayNamePath(wchDirDisplay, COUNTOF(wchDirDisplay), directory.c_str(), nullptr, false);
            StringCchPrintfW(wchFileName, COUNTOF(wchFileName), L"\n%s\n\n➤ [%s]", wchFileOnly, wchDirDisplay);
        }

        bool const  bDiscardOptOut = Settings2.DiscardOnClosingUntitledPasteBoard && Paths.CurrentFile.empty() && IsPasteBoardActive();
        UINT const  uMsgType = MB_YESNOCANCEL | MB_ICONWARNING | (bDiscardOptOut ? MB_DEFBUTTON2 : 0L);
        LPCWSTR const lpSuppressKey = bDiscardOptOut ? Constants.SuppressKey.MsgDiscardUntitled : nullptr;
        INT_PTR const answer = InfoBoxLng(uMsgType, lpSuppressKey, IDS_MUI_ASK_SAVE, wchFileName);
        switch (LOWORD(answer)) // InfoBoxLng packs suppression-mode in HIWORD; LOWORD holds the actual button ID
        {
        case IDCANCEL:
            return false;
        case IDNO:
            _MRU_UpdateSession();
            AutoSaveStop();
            return true;
        default:
            // proceed
            break;
        }
    }

    // Read only, or changed by another program...
    DWORD queried = ERROR_SUCCESS;
    if (!(fSaveFlags & FSF_SaveAs) && !(fSaveFlags & FSF_SaveCopy) && !Paths.CurrentFile.empty()) {
        WIN32_FILE_ATTRIBUTE_DATA target = {};
        queried = _QueryFileState(Paths.CurrentFile.c_str(), &target);
        bool const bReadOnly = (queried == ERROR_SUCCESS) && IsReadOnly(target.dwFileAttributes);
        bool const bChanged = (queried == ERROR_SUCCESS) && IsUnseenFileChange(target);
        if (queried == ERROR_SUCCESS) {
            SetKnownFileReadOnly(bReadOnly);
        }
        if (bReadOnly) {
            UpdateToolbar();
        }
        if (bAutoSave && (bReadOnly || bChanged)) {
            Globals.dwLastError = bReadOnly ? ERROR_FILE_READ_ONLY : ERROR_FILE_INVALID;
            _ReportAutoSaveFailure(true);
            return false;
        }
        if (bReadOnly) {
            INT_PTR const answer = InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_READONLY_SAVE, Paths.CurrentFile.c_str());
            if (IsYesOkay(answer)) {
                fSaveFlags |= FSF_SaveAs;
            } else {
                return false;
            }
        } else if (bChanged && !IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2, nullptr, IDS_MUI_SAVE_CHANGED_FILE,
                                                     Paths.CurrentFile.c_str()))) {
            return false;
        }
    }

    // Save As...
    bool const bSaveAsDialog = (fSaveFlags & FSF_SaveAs) || (fSaveFlags & FSF_SaveCopy) || Paths.CurrentFile.empty();
    if (bSaveAsDialog && bAutoSave) {
        AutoSaveStop(); // an untitled document waits for the user to name it
        return false;
    }
    std::wstring filePath;
    if (bSaveAsDialog) {

        static std::wstring lastSaveCopyDir;

        std::wstring directory;
        _PrepareSaveDialogDirectory(directory, lastSaveCopyDir, (fSaveFlags & FSF_SaveCopy) != 0);
        LPCWSTR const fileName = Path_FindFileNamePath(Paths.CurrentFile.c_str());
        filePath.assign(fileName ? fileName : L"");

        bool const ok = SaveFileDlg(Globals.hwndMain, filePath, directory);
        if (ok) {
            if (!(fSaveFlags & FSF_SaveCopy)) {
                if (fSaveFlags & FSF_SaveAs) {
                    SaveAutomaticSettings(); // session on old file ends, save side-by-side settings
                }
                InstallFileWatching(false); // terminate
                bWatchStopped = true;
                fSaveFlags |= FSF_EndSession;
            }
            fSuccess = FileIO(false, filePath.c_str(), &fioStatus, FLF_None, fSaveFlags, true);
            
            if (fSuccess) {
                if (!(fSaveFlags & FSF_SaveCopy)) {
                    _NormalizeDocumentPath(filePath);
                    Paths.CurrentFile = filePath;
                    if (fioStatus.hasFileSnapshot) {
                        Flags.bDocViewOnlyFromFileAttr = IsReadOnly(fioStatus.fileSnapshot.dwFileAttributes);
                        SetKnownFileReadOnly(Flags.bDocViewOnlyFromFileAttr);
                    }
                    UpdateDocumentReadOnlyState();
                    UpdateTitlebar(Globals.hwndMain);
                    _SetEnumWindowsItems(Globals.hwndMain);
                    if (!s_flagKeepTitleExcerpt) {
                        StringCchCopy(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt), L"");
                    }
                    Style_SetLexerFromFile(Globals.hwndEdit, Paths.CurrentFile.c_str());
                } else {
                    _RememberSaveCopyDirectory(lastSaveCopyDir, filePath.c_str());
                }
            }
        }
        if (!ok) {
            return false;
        }

    } else if (queried != ERROR_SUCCESS) {
        Globals.dwLastError = queried; // a file whose state is unknown is not overwritten
    } else {
        InstallFileWatching(false); // terminate
        bWatchStopped = true;
        fSuccess = FileIO(false, Paths.CurrentFile.c_str(), &fioStatus, FLF_None, FSF_EndSession | passedFlags, true);
    }

    if (fSuccess) {

        _FinishSave(fSaveFlags, fioStatus);

        // if current file is settings/config file: ask to start
        if (Flags.bSettingsFileSoftLocked && !IsAppClosing() && !bAutoSave) {
            ///~ LoadSettings(); NOT all settings will be applied ...
            WCHAR tch[256] = { L'\0' };
            if (Settings.SaveSettings) { LoadLngStringW(IDS_MUI_RELOADCFGSEX, tch, COUNTOF(tch)); }
            UINT const typ = Settings.SaveSettings ? (MB_YESNO | MB_ICONWARNING) : (MB_YESNO | MB_ICONINFORMATION);
            LONG const answer = InfoBoxLng(typ, Constants.SuppressKey.ReloadExSavedCfg, IDS_MUI_RELOADSETTINGS, tch);
            if (IsYesOkay(answer)) {
                ///~SaveAllSettings(true); ~ already saved (CurrentFile)
                // Save before reading the path: Save As replaces the current file.
                if (FileSave(FSF_Ask) && DialogNewWindow(Globals.hwndMain, false, Paths.CurrentFile.c_str(), nullptr)) {
                    CloseApplication();
                }
            }
        }

    } else if (!fioStatus.bCancelDataLoss) {

        if (bAutoSave) {
            _ReportAutoSaveFailure(true);
        } else if (bSaveAsDialog) {
            // Elevation and directory recreation below act on the current file, not the chosen one.
            InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_ERR_SAVEFILE, filePath.c_str());
        } else if (!s_bIsProcessElevated && (Globals.dwLastError == ERROR_ACCESS_DENIED)) {
            INT_PTR const answer = InfoBoxLng(MB_YESNO | MB_ICONSHIELD, nullptr, IDS_MUI_ERR_ACCESSDENIED, Paths.CurrentFile.c_str(), _W(SAPPNAME));
            if (IsYesOkay(answer)) {
                if (DoElevatedRelaunch(&fioStatus, true)) {
                    CloseApplication();
                } else {
                    ResetEvent(s_hEventAppIsClosing);
                    if (Globals.dwLastError != ERROR_TIMEOUT) {
                        InfoBoxLng(MB_ICONWARNING, nullptr, IDS_MUI_ERR_SAVEFILE, Paths.CurrentFile.c_str());
                    }
                }
            }
        } else if (Globals.dwLastError == ERROR_PATH_NOT_FOUND) {
            INT_PTR const answer = InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_ERR_PATHNOTFOUND, Paths.CurrentFile.c_str());
            if (IsYesOkay(answer)) {
                // Recreate the directory tree (pattern from Config.cpp CreateIniFile)
                bool bDirCreated = false;
                std::wstring const directory(Path_DirectoryViewText(Paths.CurrentFile.c_str()));
                if (!directory.empty()) {
                    HRESULT const hr = Path_CreateDirectoryExPath(directory.c_str());
                    bDirCreated = SUCCEEDED(hr) || (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS));
                }

                if (bDirCreated) {
                    InstallFileWatching(false);
                    fSuccess = FileIO(false, Paths.CurrentFile.c_str(), &fioStatus, FLF_None, FSF_EndSession | passedFlags, true);
                    if (fSuccess) {
                        _FinishSave(fSaveFlags, fioStatus);
                    } else {
                        InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_ERR_SAVEFILE, Paths.CurrentFile.c_str());
                    }
                } else {
                    InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_ERR_SAVEFILE, Paths.CurrentFile.c_str());
                }
            } else {
                // User declined — offer Save As
                fSuccess = FileSave(FSF_SaveAs);
            }
        } else {
            InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_ERR_SAVEFILE, Paths.CurrentFile.c_str());
        }
    }

    if (fSuccess) {
        AutoSaveStop();
        s_bAutoSaveFailureReported = false;
    }
    else if (bWatchStopped && !Flags.bDoRelaunchElevated) {
        InstallFileWatching(true); // a failed save keeps the current file
    }
    if (fSuccess && fioStatus.bEditedDuringSave) {
        AutoSaveStart(false);
    }
    if (fSuccess && (fSaveFlags & FSF_Ask) && (fioStatus.bEditedDuringSave || IsSaveNeeded())) {
        fSuccess = false; // edited during a wait: the caller discards or replaces the document
    }

    UpdateToolbar();

    return fSuccess;
}


// ============================================================================
//
// CountRunningInstances()
//
//
static BOOL CALLBACK _EnumWndCountProc(HWND hwnd, LPARAM lParam) noexcept
{
    WCHAR szClassName[64] = { L'\0' };
    if (GetClassName(hwnd, szClassName, COUNTOF(szClassName))) {
        if (wcscmp(szClassName, s_wchWndClass) == 0) {
            *reinterpret_cast<int*>(lParam) += 1;
        }
    }
    return TRUE;
}

int CountRunningInstances() {

    int count = 0;
    EnumWindows(_EnumWndCountProc, reinterpret_cast<LPARAM>(&count));
    return count;
}


/******************************************************************************
*
* ActivatePrevInst()
*
* Tries to find and activate an already open Notepad3 Window
*
*
******************************************************************************/

// The strings follow wchData in this order, each terminated: file path, scheme name, title excerpt, find pattern.
void _SendStartupParams(HWND hwnd, LPCWSTR filePath, bool report)
{
    bool const fileSpecified = (filePath != nullptr);
    std::wstring data(fileSpecified ? filePath : L"");
    data += L'\0';
    if (s_flagLexerSpecified && s_schemeArg) {
        data += *s_schemeArg;
    }
    data += L'\0';
    size_t const cchTitleExcerpt = fileSpecified ? StringCchLenW(s_wchTitleExcerpt, COUNTOF(s_wchTitleExcerpt)) : 0;
    data.append(s_wchTitleExcerpt, cchTitleExcerpt);
    data += L'\0';
    if (!IsFindPatternEmpty()) {
        data += GetFindPattern();
    }
    data += L'\0';

    size_t const cb = offsetof(np3params, wchData) + (data.size() * sizeof(WCHAR));
    LPnp3params const params = _AllocateStartupParams(std::max<size_t>(cb, sizeof(np3params)), report);
    if (!params) { return; }
    params->flagFileSpecified = fileSpecified;
    params->flagChangeNotify = fileSpecified ? s_flagChangeNotify : FILE_WATCHING_MODE::FWM_DONT_CARE;
    params->flagQuietCreate = (fileSpecified && s_flagQuietCreate) ? 1 : 0;
    params->flagLexerSpecified = s_flagLexerSpecified ? 1 : 0;
    params->iInitialLexer = (s_flagLexerSpecified && s_schemeArg) ? -1 : s_iInitialLexer;
    params->flagJumpTo = s_flagJumpTo ? 1 : 0;
    params->iInitialLine = s_iInitialLine;
    params->iInitialColumn = s_iInitialColumn;
    params->flagSetEncoding = s_flagSetEncoding;
    params->flagSetEOLMode = s_flagSetEOLMode;
    params->flagTitleExcerpt = (cchTitleExcerpt != 0) ? 1 : 0;
    params->flagMatchText = g_flagMatchText;
    CopyMemory(&params->wchData, data.data(), data.size() * sizeof(WCHAR));

    COPYDATASTRUCT cds = {};
    cds.dwData = DATA_NOTEPAD3_PARAMS;
    cds.cbData = static_cast<DWORD>(SizeOfMem(params));
    cds.lpData = params;
    SendMessage(hwnd, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
    FreeMem(params);
}

bool ActivatePrevInst(const bool bSetForground)
{
    HWND           hwnd = nullptr;

    if ((!Flags.bReuseWindow && !Flags.bSingleFileInstance) || s_flagStartAsTrayIcon || s_flagNewFromClipboard || s_flagPasteBoard) {
        return false;
    }

    if (Flags.bSingleFileInstance && !s_argFilePath.empty()) {

        _NormalizeStartupPath(s_argFilePath, s_argFilePath.c_str(), Paths.WorkingDirectory.c_str(), Flags.bSearchPathIfRelative);

        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, s_argFilePath.c_str());
        if (lookup == InstanceLookupResult::Failed) {
            return true;
        }
        if (lookup == InstanceLookupResult::Found) {

            // Enabled
            if (IsWindowEnabled(hwnd)) {

                // Make sure the previous window won't pop up a change notification message
                //SendMessage(hwnd,WM_CHANGENOTIFYCLEAR,0,0);

                if (IsIconic(hwnd)) {
                    ShowWindowAsync(hwnd, SW_RESTORE);
                }
                if (!IsWindowVisible(hwnd)) {
                    SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONDBLCLK);
                    SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONUP);
                }
                if (bSetForground) {
                    SetForegroundWindow(hwnd);
                }
                _SendStartupParams(hwnd, nullptr, bSetForground);
                return true;
            }
            // IsWindowEnabled()
            if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_ERR_PREVWINDISABLED))) {
                return false;
            }
            return true;
        }
    }

    if (!Flags.bReuseWindow) {
        return false;
    }


    hwnd = nullptr;
    if (!EnumWindows(_EnumWndProc, reinterpret_cast<LPARAM>(&hwnd)) && (hwnd != nullptr)) {
        // Enabled
        if (hwnd && IsWindowEnabled(hwnd)) {

            // Make sure the previous window won't pop up a change notification message
            //SendMessage(hwnd,WM_CHANGENOTIFYCLEAR,0,0);

            if (IsIconic(hwnd)) {
                ShowWindowAsync(hwnd, SW_RESTORE);
            }
            if (!IsWindowVisible(hwnd)) {
                SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONDBLCLK);
                SendMessage(hwnd,WM_TRAYMESSAGE,0,WM_LBUTTONUP);
            }
            // always set foreground (ignoring: bSetForground here)
            SetForegroundWindow(hwnd);

            if (!s_argFilePath.empty()) {
                _SendStartupParams(hwnd, s_argFilePath.c_str(), bSetForground);
                s_argFilePath.clear();
            }
            return true;
        }
        // IsWindowEnabled()
        return !IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_ERR_PREVWINDISABLED));
    }
    return false;
}


//=============================================================================
//
//  LaunchNewInstance()
//
//
static bool _PrepareNewInstanceArguments(LPCWSTR parameters, LPCWSTR position, LPCWSTR filePath, std::wstring& result)
{
    size_t const parameterLength = parameters ? wcslen(parameters) : 0;
    size_t const positionLength = position ? wcslen(position) : 0;
    size_t const fileLength = position ? wcslen(filePath) : 0;
    if (parameterLength > CMDLN_LENGTH_LIMIT ||
        (position && (positionLength > CMDLN_LENGTH_LIMIT - parameterLength ||
            CMDLN_LENGTH_LIMIT - parameterLength - positionLength < 4 ||
            fileLength > CMDLN_LENGTH_LIMIT - parameterLength - positionLength - 4))) {
        InfoBoxLastError(L"LaunchNewInstance", ERROR_INSUFFICIENT_BUFFER);
        return false;
    }

    std::wstring arguments = parameters ? parameters : L"";
    if (position) {
        arguments += L" ";
        arguments += position;
        arguments += L" \"";
        arguments += filePath;
        arguments += L"\"";
    }
    result.swap(arguments);
    return true;
}

bool LaunchNewInstance(HWND hwnd, LPCWSTR lpszParameter, LPCWSTR lpszFilePath)
{
    if (hwnd && !IsWindow(hwnd)) {
        return false;
    }
    bool res = false;
    std::wstring executable;
    if (!Path_GetModuleFilePathText(executable)) {
        InfoBoxLastError(L"LaunchNewInstance", ERROR_FILE_NOT_FOUND);
        return false;
    }
    std::wstring const filePathSnapshot = lpszFilePath ? lpszFilePath : L"";
    bool const hasFilePath = !filePathSnapshot.empty();
    std::wstring const directory = hasFilePath
        ? std::wstring(Path_DirectoryViewText(filePathSnapshot.c_str()))
        : Paths.WorkingDirectory;
    WCHAR wchPos[80] = { L'\0' };
    if (hasFilePath) {
        int const offset = Settings2.LaunchInstanceWndPosOffset;
        int const bFullVisible = Settings2.LaunchInstanceFullVisible;
        int const instCnt = CountRunningInstances();
        WININFO const wi = GetMyWindowPlacement(hwnd, nullptr, offset * instCnt, bFullVisible);
        StringCchPrintf(wchPos, COUNTOF(wchPos), L"-pos " WINDOWPOS_STRGFORMAT, wi.x, wi.y, wi.cx, wi.cy, wi.dpi, static_cast<int>(wi.max));
    }

    std::wstring parameters;
    if (_PrepareNewInstanceArguments(lpszParameter, hasFilePath ? wchPos : nullptr, filePathSnapshot.c_str(), parameters)) {
        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_DEFAULT;
        sei.hwnd = hwnd;
        sei.lpVerb = nullptr;
        sei.lpFile = executable.c_str();
        sei.lpParameters = parameters.c_str();
        sei.lpDirectory = directory.c_str();
        sei.nShow = SW_NORMAL;
        res = ShellExecuteExW(&sei);
    }

    return res;
}


//=============================================================================
//
//  RelaunchMultiInst()
//
//
bool RelaunchMultiInst()
{
    if (Flags.MultiFileArg && (s_cFileList > 1)) {
        std::wstring sourceCommand(GetCommandLine());
        size_t maxFileLength = 0;
        for (int i = 0; i < s_cFileList; i++) {
            maxFileLength = std::max<size_t>(maxFileLength, s_fileList[i].size());
        }
        constexpr size_t positionCapacity = 80;
        constexpr size_t extraCapacity = positionCapacity + COUNTOF(L" /n - ") + 1;
        size_t const len = sourceCommand.size() + maxFileLength + extraCapacity;
        std::wstring command(len, L'\0');
        if (s_cchiFileList < 0 || static_cast<size_t>(s_cchiFileList) > sourceCommand.size()) {
            InfoBoxLastError(L"RelaunchMultiInst", ERROR_INVALID_DATA);
            return true;
        }
        StrTab2Space(sourceCommand.data());
        sourceCommand.resize(static_cast<size_t>(s_cchiFileList));

        int fileListOffset = s_cchiFileList;
        WCHAR* const start = sourceCommand.data();
        WCHAR const* separator = start + s_cchiFileList;
        while (separator > start && separator[-1] == L' ') { --separator; }
        bool const hasSeparator = separator > start && (separator[-1] == L'-' || separator[-1] == L'+') &&
            (separator == start + 1 || separator[-2] == L' ');
        WCHAR* pwch = CharPrev(start, StrEndW(start, 0));
        int k = 0;
        while (pwch >= start && (*pwch == L' ' || *pwch == L'-' || *pwch == L'+')) {
            *pwch = L' ';
            if (k++ > 1) {
                --fileListOffset;
            }
            if (pwch == start) { break; }
            pwch = CharPrev(start, pwch);
        }
        s_cchiFileList = fileListOffset;

        int const offset = Settings2.LaunchInstanceWndPosOffset;
        bool reported = false;

        for (int i = 0; i < s_cFileList; i++) {

            WININFO wi = g_IniWinInfo;
            wi.x += (i * offset);
            wi.y += (i * offset);
            WCHAR wchPos[positionCapacity] = { L'\0' };
            if (!Globals.CmdLnFlag_PosParam) {
                StringCchPrintf(wchPos, COUNTOF(wchPos), L" -pos " WINDOWPOS_STRGFORMAT, wi.x, wi.y, wi.cx, wi.cy, wi.dpi, static_cast<int>(wi.max));
            }
            size_t const pl = StringCchLenW(wchPos, COUNTOF(wchPos)) + 1;

            StringCchCopy(command.data(), len, sourceCommand.c_str());
            StringCchCat(command.data(), len, wchPos);
            size_t const insertAt = hasSeparator ? static_cast<size_t>(fileListOffset) + pl : StringCchLenW(command.c_str(), len);
            StringCchCopy(command.data() + insertAt, len - insertAt, L" /n - ");
            StringCchCat(command.data(), len, s_fileList[i].c_str());

            STARTUPINFO si = { sizeof(STARTUPINFO) };
            PROCESS_INFORMATION pi = {};
            // one failed launch is reported, the remaining files are still tried
            if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, false, CREATE_NEW_PROCESS_GROUP, nullptr, Paths.WorkingDirectory.c_str(), &si, &pi)) {
                if (!reported) {
                    InfoBoxLastError(s_fileList[i].c_str(), GetLastError());
                    reported = true;
                }
                s_fileList[i].clear();
                continue;
            }
            s_fileList[i].clear();
            WaitForSingleObject(pi.hProcess, 125); // pause 125ms to start next
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }

        s_argFilePath.clear();
        return true;
    }

    for (int i = 0; i < s_cFileList; i++) {
        s_fileList[i].clear();
    }

    return false;
}


// Removes the unquoted /u and -u arguments in place and reports an unquoted INI-file option (/f, /f0, /fo, /fx).
// An argument ends at a blank, a quoted one at its closing quote as in ExtractFirstArgument().
// The other text keeps its blanks: an unquoted file name is the rest of the line as written.
static bool _StripElevationArgument(std::wstring& args)
{
    bool hasIniArgument = false;
    size_t pos = 0;
    while (pos < args.size()) {
        if (args[pos] == L' ') {
            ++pos;
            continue;
        }
        size_t const start = pos;
        if (args[pos] == L'"') {
            ++pos;
            // an escaped quote does not close the argument
            while ((pos < args.size()) && !((args[pos] == L'"') && (args[pos - 1] != L'\\'))) {
                ++pos;
            }
            if (pos < args.size()) {
                ++pos;
            }
        }
        else {
            while ((pos < args.size()) && (args[pos] != L' ')) {
                ++pos;
            }
        }
        std::wstring_view const argument(args.data() + start, pos - start);
        if (StrEqualsOrdinalI(argument, L"/u") || StrEqualsOrdinalI(argument, L"-u")) {
            while ((pos < args.size()) && (args[pos] == L' ')) {
                ++pos;
            }
            args.erase(start, pos - start);
            pos = start;
            continue;
        }
        if (argument.starts_with(L'/') || argument.starts_with(L'-')) {
            // as ParseCommandLine() reads it: any run of '/' and '-', then f, f0, fo or fx
            std::wstring_view option = argument;
            while (option.starts_with(L'/') || option.starts_with(L'-')) {
                option.remove_prefix(1);
            }
            if (StrEqualsOrdinalI(option, L"f") || StrEqualsOrdinalI(option, L"f0") ||
                StrEqualsOrdinalI(option, L"fo") || StrEqualsOrdinalI(option, L"fx")) {
                hasIniArgument = true;
            }
        }
    }
    args.erase(0, args.find_first_not_of(L' '));
    args.erase(args.find_last_not_of(L' ') + 1);
    return hasIniArgument;
}


//=============================================================================
//
//  RelaunchElevated()
//
//
bool RelaunchElevated(LPCWSTR lpNewCmdLnArgs, HANDLE* phProcess)
{
    if (!Flags.bDoRelaunchElevated ||
            s_bIsProcessElevated || s_IsThisAnElevatedRelaunch || s_bIsRunAsAdmin ||
            s_flagDisplayHelp) {
        return false; // reject initial RelaunchElevated() try
    }

    bool res = false;
    DWORD const error = [&]() -> DWORD {
        std::wstring args;
        if (StrIsNotEmpty(lpNewCmdLnArgs)) {
            if (wcslen(lpNewCmdLnArgs) > CMDLN_LENGTH_LIMIT) {
                return ERROR_INSUFFICIENT_BUFFER;
            }
            args = lpNewCmdLnArgs;
        }
        else {
            LPCWSTR const command = GetCommandLine();
            size_t const length = wcslen(command);
            if (length >= INT_MAX) {
                return ERROR_INSUFFICIENT_BUFFER;
            }
            std::wstring executable(length + 1, L'\0');
            args.resize(length + 1, L'\0');
            ExtractFirstArgument(command, executable.data(), args.data(), static_cast<int>(args.size()));
            args.resize(wcslen(args.c_str()));
        }
        if (!_StripElevationArgument(args) && !Paths.IniFile.empty() && !IsLoadOnlyIniFile()) {
            args.insert(0, L"/f \"" + Paths.IniFile + L"\" ");
        }
        if (args.size() > CMDLN_LENGTH_LIMIT) {
            return ERROR_INSUFFICIENT_BUFFER;
        }
        if (args.empty()) {
            return ERROR_SUCCESS;
        }
        std::wstring executable;
        if (!Path_GetModuleFilePathText(executable)) {
            return ERROR_GEN_FAILURE;
        }
        STARTUPINFO si = { sizeof(STARTUPINFO) };
        GetStartupInfo(&si);

        SHELLEXECUTEINFO sei = { sizeof(SHELLEXECUTEINFO) };
        sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC | SEE_MASK_UNICODE | SEE_MASK_HMONITOR | SEE_MASK_NOZONECHECKS | SEE_MASK_WAITFORINPUTIDLE |
                    (phProcess ? SEE_MASK_NOCLOSEPROCESS : 0);
        sei.hwnd = GetForegroundWindow();
        sei.hMonitor = MonitorFromWindow(sei.hwnd, MONITOR_DEFAULTTONEAREST);
        sei.lpVerb = L"runas";
        sei.lpFile = executable.c_str();
        sei.lpParameters = args.c_str();
        sei.lpDirectory = Paths.WorkingDirectory.c_str();
        sei.nShow = si.wShowWindow ? si.wShowWindow : SW_SHOWNORMAL;
        res = ShellExecuteExW(&sei);
        if (res && phProcess) {
            *phProcess = sei.hProcess; // may be null
        }
        return res ? ERROR_SUCCESS : GetLastError();
    }();
    if (!res) {
        SetLastError(error);
    }
    return res;
}


//=============================================================================
//
//  ShowNotifyIcon()
//
//
void ShowNotifyIcon(HWND hwnd,bool bAdd)
{
    if (!IsWindow(hwnd)) {
        return;
    }
    HICON hIcon = nullptr;
    UINT const dpi = Scintilla_GetWindowDPI(hwnd);
    LoadIconWithScaleDown(Globals.hInstance, MAKEINTRESOURCE(IDR_MAINWND),
                          Scintilla_GetSystemMetricsForDpi(SM_CXSMICON, dpi), Scintilla_GetSystemMetricsForDpi(SM_CYSMICON, dpi), &hIcon);

    NOTIFYICONDATA nid = { sizeof(NOTIFYICONDATA) };
    nid.hWnd = hwnd;
    nid.uID = 0;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYMESSAGE;
    nid.hIcon = hIcon;
    StringCchCopy(nid.szTip,COUNTOF(nid.szTip), _W(SAPPNAME));

    if (bAdd) {
        Shell_NotifyIcon(NIM_ADD,&nid);
    } else {
        Shell_NotifyIcon(NIM_DELETE,&nid);
    }
}


//=============================================================================
//
//  SetNotifyIconTitle()
//
void SetNotifyIconTitle(HWND hwnd)
{
    if (!IsWindow(hwnd)) {
        return;
    }
    NOTIFYICONDATA nid = { sizeof(NOTIFYICONDATA) };
    nid.hWnd = hwnd;
    nid.uID = 0;
    nid.uFlags = NIF_TIP;
    nid.szTip[0] = L'\0';

    WCHAR tchTitle[256] = { L'\0' };
    if (StrIsNotEmpty(s_wchTitleExcerpt)) {
        WCHAR tchFormat[128] = { L'\0' };
        GetLngString(IDS_MUI_TITLEEXCERPT,tchFormat,COUNTOF(tchFormat));
        StringCchPrintf(tchTitle,COUNTOF(tchTitle),tchFormat,s_wchTitleExcerpt);
    }
    else if (!Paths.CurrentFile.empty()) {
        StringCchCopy(tchTitle, COUNTOF(tchTitle), Path_FindFileNamePath(Paths.CurrentFile.c_str()));
    } else {
        GetLngString(IDS_MUI_UNTITLED, tchTitle, COUNTOF(tchTitle) - 4);
    }
    if (IsSaveNeeded()) {
        StringCchCat(nid.szTip, COUNTOF(nid.szTip), DOCMODDIFYD);
    } 
    if (IsFileChangedFlagSet()) {
        if (IsFileDeletedFlagSet()) {
            StringCchCatN(nid.szTip, COUNTOF(nid.szTip), Settings2.FileDeletedIndicator, COUNTOF(Settings2.FileDeletedIndicator));
        } else {
            StringCchCatN(nid.szTip, COUNTOF(nid.szTip), Settings2.FileChangedIndicator, COUNTOF(Settings2.FileChangedIndicator));
        }
        StringCchCat(nid.szTip, COUNTOF(nid.szTip), L" ");
    }
    StringCchCat(nid.szTip, COUNTOF(nid.szTip), tchTitle);

    Shell_NotifyIcon(NIM_MODIFY,&nid);
}


//=============================================================================
//
//  ResetMouseDWellTime()
//
void ResetMouseDWellTime()
{
    //~if (Settings.ShowHypLnkToolTip || IsColorDefHotspotEnabled() || Settings.HighlightUnicodePoints) {
    //~    SciCall_SetMouseDWellTime(USER_TIMER_MINIMUM << 4);
    //~} else {
    //~    Sci_DisableMouseDWellNotification();
    //~}
    SciCall_SetMouseDWellTime(500); // needed for "Mouse cursor vanish handling (hide while typing)"
}

//=============================================================================
//
//  NP3 Zoom Helpers — percentage-based zoom with Scintilla's additive zoom API
//
//  Scintilla zoom is additive: sizeZoomed = fontSize + zoomLevel * FontSizeMultiplier
//  NP3 displays percentage (100% = normal). Conversion uses GLOBAL_INITIAL_FONTSIZE.
//

static int ZoomPercentToSciLevel(int percent)
{
    // zoomLevel = baseFontSizeSM * (percent - 100) / 10000
    // where baseFontSizeSM = GLOBAL_INITIAL_FONTSIZE * 100 (FontSizeMultiplier units)
    __int64 const raw = static_cast<__int64>(NP3_ZOOM_BASE_FONT_SIZE) * (percent - 100);
    return static_cast<int>((raw >= 0) ? (raw + 5000) / 10000 : (raw - 5000) / 10000);
}

void NP3_ApplyZoom(int percent)
{
    percent = std::clamp<int>(percent, NP3_MIN_ZOOM_PERCENT, NP3_MAX_ZOOM_PERCENT);
    Globals.iZoomPercent = percent;
    SciCall_SetZoom(ZoomPercentToSciLevel(percent));
}

void NP3_ZoomIn()
{
    int const curLevel = SciCall_GetZoom();
    int percent = Globals.iZoomPercent;
    if (percent < 200) {
        percent += 10;
    } else if (percent < 500) {
        percent += 25;
    } else {
        percent += 50;
    }
    percent = std::min<int>(percent, NP3_MAX_ZOOM_PERCENT);
    int newLevel = ZoomPercentToSciLevel(percent);
    if ((newLevel <= curLevel) && (percent < NP3_MAX_ZOOM_PERCENT)) { // at the limit: its level, not one beyond
        newLevel = curLevel + 1;
    }
    Globals.iZoomPercent = percent;
    SciCall_SetZoom(newLevel);
}

void NP3_ZoomOut()
{
    int const curLevel = SciCall_GetZoom();
    int percent = Globals.iZoomPercent;
    percent -= 10;
    percent = std::max<int>(percent, NP3_MIN_ZOOM_PERCENT);
    int newLevel = ZoomPercentToSciLevel(percent);
    if ((newLevel >= curLevel) && (percent > NP3_MIN_ZOOM_PERCENT)) { // at the limit: its level, not one beyond
        newLevel = curLevel - 1;
    }
    Globals.iZoomPercent = percent;
    SciCall_SetZoom(newLevel);
}

int NP3_GetZoomPercent()
{
    return Globals.iZoomPercent;
}

//=============================================================================
//
//  _GetZoomCallTipViewport()
//
static bool _GetZoomCallTipViewport(RECT* rcViewport)
{
    if (!GetClientRect(Globals.hwndEdit, rcViewport)) {
        return false;
    }
    rcViewport->left += SciCall_GetMarginLeft();
    int const margins = SciCall_GetMargins();
    for (int i = 0; i < margins; ++i) {
        rcViewport->left += SciCall_GetMarginWidthN(i);
    }
    rcViewport->right -= SciCall_GetMarginRight();
    return !IsRectEmpty(rcViewport);
}


//=============================================================================
//
//  _GetZoomCallTipCaret()
//
static DocPos _GetZoomCallTipCaret(const RECT* rcViewport)
{
    DocPos const pos = SciCall_GetCurrentPos();
    if (!SciCall_GetLineVisible(SciCall_LineFromPosition(pos))) {
        return -1;
    }
    POINT const pt = { static_cast<LONG>(SciCall_PointXFromPosition(pos)), static_cast<LONG>(SciCall_PointYFromPosition(pos)) };
    return PtInRect(rcViewport, pt) ? pos : -1;
}


//=============================================================================
//
//  _FindZoomCallTip()
//
static BOOL CALLBACK _FindZoomCallTip(HWND hwnd, LPARAM lParam) noexcept
{
    if (GetWindow(hwnd, GW_OWNER) != GetAncestor(Globals.hwndEdit, GA_ROOT)) {
        return TRUE;
    }
    WCHAR className[32] = { L'\0' };
    if (!GetClassName(hwnd, className, COUNTOF(className)) || wcscmp(className, L"CallTip") != 0) {
        return TRUE;
    }
    // Scintilla's CTWndProc stores the editor's direct pointer in window extra bytes.
    auto const sci = reinterpret_cast<LONG_PTR>(SciCall_GetDirectPointer());
    if (!sci || GetWindowLongPtr(hwnd, 0) != sci) {
        return TRUE;
    }

    *reinterpret_cast<HWND*>(lParam) = hwnd;
    return FALSE;
}


//=============================================================================
//
//  _GetZoomCallTipWindow()
//
static HWND _GetZoomCallTipWindow(RECT* rcTip)
{
    HWND hwnd = nullptr;
    EnumThreadWindows(GetCurrentThreadId(), _FindZoomCallTip, reinterpret_cast<LPARAM>(&hwnd));
    return (hwnd && GetWindowRect(hwnd, rcTip)) ? hwnd : nullptr;
}


//=============================================================================
//
//  _PositionZoomCallTip()
//
static void _PositionZoomCallTip(const RECT* rcViewport, const POINT* mouse)
{
    RECT rcTip;
    HWND const hwnd = _GetZoomCallTipWindow(&rcTip);
    if (!hwnd) {
        return;
    }

    LONG const width = rcTip.right - rcTip.left;
    LONG const height = rcTip.bottom - rcTip.top;
    int const gap = ScaleIntToDPI(Globals.hwndEdit, 4);
    LONG x = std::max<long>(rcViewport->left, rcViewport->right - width - gap);
    LONG y = std::min<long>(rcViewport->top + gap, std::max<long>(rcViewport->top, rcViewport->bottom - height));
    RECT rcPosition = { x, y, x + width, y + height };
    if (mouse) {
        SetRect(&rcPosition, mouse->x, mouse->y, mouse->x + 1, mouse->y + 1);
    }
    MONITORINFO mi = { sizeof(mi) };
    bool const hasMonitor = GetMonitorInfo(MonitorFromRect(&rcPosition, MONITOR_DEFAULTTONEAREST), &mi);
    if (mouse) {
        RECT bounds = *rcViewport;
        if (hasMonitor && !IntersectRect(&bounds, rcViewport, &mi.rcWork)) {
            bounds = mi.rcWork;
        }
        x = mouse->x + gap;
        y = mouse->y + gap;
        if (x + width > bounds.right) {
            x = mouse->x - width - gap;
        }
        if (y + height > bounds.bottom) {
            y = mouse->y - height - gap;
        }
        x = std::max<long>(bounds.left, std::min<long>(x, bounds.right - width));
        y = std::max<long>(bounds.top, std::min<long>(y, bounds.bottom - height));
    }
    if (hasMonitor) {
        x = std::max<long>(mi.rcWork.left, std::min<long>(x, mi.rcWork.right - width));
        y = std::max<long>(mi.rcWork.top, std::min<long>(y, mi.rcWork.bottom - height));
    }
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}


//=============================================================================
//
//  _KeepZoomCallTipOverEditor()
//
// With margins wider than the client (high zoom) the tip falls back to Scintilla's text anchor,
// which can lie beyond the editor and put the tip on the next monitor.
static void _KeepZoomCallTipOverEditor()
{
    RECT rcTip;
    RECT rcEditor;
    HWND const hwnd = _GetZoomCallTipWindow(&rcTip);
    if (!hwnd || !GetWindowRect(Globals.hwndEdit, &rcEditor)) {
        return;
    }
    MONITORINFO mi = { sizeof(mi) };
    bool const hasMonitor = GetMonitorInfo(MonitorFromRect(&rcEditor, MONITOR_DEFAULTTONEAREST), &mi);
    RECT rcOverlap;
    bool const overEditor = IntersectRect(&rcOverlap, &rcTip, &rcEditor);
    bool const inWorkArea = !hasMonitor || (IntersectRect(&rcOverlap, &rcTip, &mi.rcWork) && EqualRect(&rcOverlap, &rcTip));
    if (overEditor && inWorkArea) {
        return;
    }

    LONG const width = rcTip.right - rcTip.left;
    LONG const height = rcTip.bottom - rcTip.top;
    LONG x = std::max<long>(rcEditor.left, std::min<long>(rcTip.left, rcEditor.right - width));
    LONG y = std::max<long>(rcEditor.top, std::min<long>(rcTip.top, rcEditor.bottom - height));
    if (hasMonitor) {
        x = std::max<long>(mi.rcWork.left, std::min<long>(x, mi.rcWork.right - width));
        y = std::max<long>(mi.rcWork.top, std::min<long>(y, mi.rcWork.bottom - height));
    }
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}


//=============================================================================
//
//  ShowZoomCallTip()
//
void ShowZoomCallTip()
{
    static char chToolTip[64] = { '\0' };
    int const   delayClr = Settings2.ZoomTooltipTimeout;
    if (delayClr < (_MQ_TIMER_CYCLE << 3)) {
        Sci_CallTipCancelEx();
        return;
    }

    StringCchPrintfA(chToolTip, COUNTOF(chToolTip), "Zoom: %i%%", NP3_GetZoomPercent());

    RECT rcViewport;
    bool const hasViewport = Settings2.ZoomTooltipPosition != ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_UPPER_LEFT && _GetZoomCallTipViewport(&rcViewport);
    POINT origin = { 0, 0 };
    bool const hasScreenViewport = hasViewport && ClientToScreen(Globals.hwndEdit, &origin);
    POINT mouse = { 0, 0 };
    bool const atMouse = hasScreenViewport && Settings2.ZoomTooltipPosition == ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_MOUSE
                        && GetCursorPos(&mouse) && ScreenToClient(Globals.hwndEdit, &mouse) && PtInRect(&rcViewport, mouse);
    DocPos pos = -1;
    if (atMouse) {
        pos = SciCall_GetCurrentPos(); // Only used to create and measure the popup.
    } else if (hasViewport && (Settings2.ZoomTooltipPosition == ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_CARET || Settings2.ZoomTooltipPosition == ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_MOUSE)) {
        pos = _GetZoomCallTipCaret(&rcViewport);
    }
    bool const useLegacyAnchor = pos < 0;
    int const iXOff = SciCall_GetXOffset();
    if (useLegacyAnchor) {
        pos = SciCall_PositionFromLine(SciCall_GetFirstVisibleLine());
        SciCall_SetXOffset(-4); // move away from margin
    }
    SciCall_CallTipSetPosition(useLegacyAnchor);
    SciCall_CallTipShow(pos, chToolTip);
    if (useLegacyAnchor) {
        SciCall_SetXOffset(iXOff);
    }

    if (hasScreenViewport && (Settings2.ZoomTooltipPosition == ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_UPPER_RIGHT || atMouse)) {
        OffsetRect(&rcViewport, origin.x, origin.y);
        if (atMouse) {
            mouse.x += origin.x;
            mouse.y += origin.y;
        }
        _PositionZoomCallTip(&rcViewport, atMouse ? &mouse : nullptr);
    }
    _KeepZoomCallTipOverEditor();
    _DelayClearCallTip(delayClr);
}


//=============================================================================
//
//  ShowWrapAroundCallTip()
//
void ShowWrapAroundCallTip(bool forwardSearch)
{
    static char chToolTip[80<<2] = { '\0' };
    int const   delayClr = Settings2.WrapAroundTooltipTimeout;
    if (delayClr >= (_MQ_TIMER_CYCLE << 3)) {
        WCHAR wchToolTip[80] = { '\0' };
        if (forwardSearch) {
            GetLngString(IDS_MUI_WRAPSEARCH_FWD, wchToolTip, COUNTOF(wchToolTip));
        } else {
            GetLngString(IDS_MUI_WRAPSEARCH_BCK, wchToolTip, COUNTOF(wchToolTip));
        }
        //StringCchCat(wchToolTip, COUNTOF(wchToolTip), FR_StatusW[static_cast<int>(Globals.FindReplaceMatchFoundState)]);
        WideCharToMultiByte(Encoding_SciCP, 0, wchToolTip, -1, chToolTip, static_cast<int>(COUNTOF(chToolTip)), nullptr, nullptr);
        SciCall_CallTipShow(SciCall_GetCurrentPos(), chToolTip);
        _DelayClearCallTip(delayClr);
    } else {
        Sci_CallTipCancelEx();
    }
}


//=============================================================================
//
//  ShowBraceMatchCallTip()
//
void ShowBraceMatchCallTip(DocPos pos, UINT idsMsg)
{
    static char chToolTip[80<<2] = { '\0' };
    int const   delayClr = Settings2.WrapAroundTooltipTimeout;
    if (delayClr >= (_MQ_TIMER_CYCLE << 3)) {
        WCHAR wchToolTip[80] = { L'\0' };
        GetLngString(idsMsg, wchToolTip, COUNTOF(wchToolTip));
        WideCharToMultiByte(Encoding_SciCP, 0, wchToolTip, -1, chToolTip, static_cast<int>(COUNTOF(chToolTip)), nullptr, nullptr);
        SciCall_CallTipShow(pos, chToolTip);
        _DelayClearCallTip(delayClr);
    } else {
        Sci_CallTipCancelEx();
    }
}


//=============================================================================
//
//  PasteBoardTimerProc()
//
void CALLBACK PasteBoardTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept {

    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(dwTime);

    if (!s_flagPasteBoard) { return; }

    int const debounceMs = std::max<int>(0, Settings2.PasteBoardDebounceMs);
    if ((s_iLastCopyTime > 0) && ((GetTicks_ms() - s_iLastCopyTime) > static_cast<LONG64>(debounceMs))) {

        // Skip if clipboard hasn't changed since last paste (sequence number check)
        DWORD const dwCurrentSeqNo = GetClipboardSequenceNumber();
        if (s_bLastPasteSeqNoValid && (dwCurrentSeqNo == s_dwLastPasteSeqNo)) {
            s_iLastCopyTime = 0;
            return;
        }

        if (SciCall_CanPaste()) {
            bool const bAutoIndent2 = Settings.AutoIndent;
            Settings.AutoIndent = false;
            LimitNotifyEvents();
            UndoTransActionBegin();

            // Paste at the current caret position. Pre-pend the configured
            // separator unless this is the first paste of the session OR the
            // caret is already at a line start.
            DocPos const curPos = SciCall_GetCurrentPos();
            bool const bAtLineStart = (curPos == Sci_GetLineStartPosition(curPos));
            bool const bSkipSep = s_bPasteBoardFirstPaste || bAtLineStart;

            if (!bSkipSep) {
                if (Settings2.PasteBoardSeparator[0] == L'\x01') {
                    // configured default: one document EOL between entries
                    SciCall_NewLine();
                }
                else if (Settings2.PasteBoardSeparator[0] != L'\0') {
                    // custom separator inserted verbatim — user controls all newlines in the string
                    char sepBuf[MICRO_BUFFER * 3] = { '\0' };
                    int const sepLen = WideCharToMultiByte(Encoding_SciCP, 0, Settings2.PasteBoardSeparator, -1,
                                                           sepBuf, static_cast<int>(sizeof(sepBuf) - 1), nullptr, nullptr);
                    if (sepLen > 0) {
                        SciCall_ReplaceSel(sepBuf);
                    }
                }
                // if '\0' (empty): no separator, entries joined directly
            }
            if (Settings2.PasteBoardAddTimestamp) {
                char tsBuf[32] = { '\0' };
                SYSTEMTIME st;
                GetLocalTime(&st);
                StringCchPrintfA(tsBuf, COUNTOF(tsBuf), "[%02u:%02u:%02u] ", st.wHour, st.wMinute, st.wSecond);
                SciCall_ReplaceSel(tsBuf);
            }
            SciCall_Paste();
            EndUndoTransAction();
            RestoreNotifyEvents();
            Sci_ScrollSelectionToView();
            Settings.AutoIndent = bAutoIndent2;
            s_dwLastPasteSeqNo = dwCurrentSeqNo;
            s_bLastPasteSeqNoValid = true;
            s_bPasteBoardFirstPaste = false;
        }
        s_iLastCopyTime = 0;
    }
}


// forward declarations for timer procs (defined after InstallFileWatching)
static void CALLBACK LogRotateTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept;
static void CALLBACK AtomicSaveTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept;

//=============================================================================
//
//  MsgFileChangeNotify() - Handles WM_FILECHANGEDNOTIFY
//
static inline bool IsStaleFileWatchMessage(WPARAM wParam, LPARAM lParam)
{
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const stale = !wParam || static_cast<ULONG>(wParam) != s_fileWatch.generation ||
        static_cast<ULONG>(lParam) != s_fileWatch.baselineVersion;
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return stale;
}

static bool GetFileWatchObservation(WPARAM wParam, LPARAM lParam, WIN32_FILE_ATTRIBUTE_DATA* attributes)
{
    AcquireSRWLockShared(&s_fileWatch.lock);
    bool const valid = static_cast<ULONG>(wParam) == s_fileWatch.generation &&
        static_cast<ULONG>(lParam) == s_fileWatch.baselineVersion && s_fileWatch.hasObservation;
    if (valid) { *attributes = s_fileWatch.observed; }
    ReleaseSRWLockShared(&s_fileWatch.lock);
    return valid;
}

static bool ResetFileWatchFromObservation(WPARAM wParam, LPARAM lParam, bool resetFlags)
{
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    bool const stale = static_cast<ULONG>(wParam) != s_fileWatch.generation ||
        static_cast<ULONG>(lParam) != s_fileWatch.baselineVersion;
    bool const valid = !stale && s_fileWatch.hasObservation;
    if (valid) {
        SetFileObservationDataLocked(resetFlags,
            IsExistingFile(s_fileWatch.observed.dwFileAttributes) ? &s_fileWatch.observed : nullptr);
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    if (!valid) {
        if (stale) { RepostStaleFileWatchChange(); }
        else { RearmFileWatchNotification(); }
    }
    return valid;
}

static void _RevertChangedFile(std::shared_ptr<FileRead> read)
{
    DocPos const iCurPos = SciCall_GetCurrentPos();
    _FileRevert(false, std::move(read));
    if (!FileWatching.MonitoringLog && (s_flagChangeNotify != FILE_WATCHING_MODE::FWM_AUTORELOAD)) {
        Sci_GotoPosChooseCaret(iCurPos);
    }
    UpdateDocumentReadOnlyState();
}

LRESULT MsgFileChangeNotify(HWND hwnd, WPARAM wParam, LPARAM lParam)
{
    if (!IsWindow(hwnd) || IsAppClosing()) { return TRUE; }
    if (IsWaitingForFileJob()) {
        RearmFileWatchNotification();
        return TRUE;
    }
    if (IsStaleFileWatchMessage(wParam, lParam)) {
        RepostStaleFileWatchChange();
        return TRUE;
    }
    if (s_logRotationActive) { return TRUE; }

    static bool s_running = false;
    if (s_running) {
        return TRUE;
    }
    ReentryGuard const reentryGuard(s_running);

    // A failed query is not a deletion: keep the document state.
    WIN32_FILE_ATTRIBUTE_DATA attributes;
    DWORD const queried = GetFileWatchObservation(wParam, lParam, &attributes) ? ERROR_SUCCESS : ERROR_RETRY;
    if (queried != ERROR_SUCCESS) {
        DiagLog(L"File change check: attribute query failed: %lu\n", queried);
        RearmFileWatchNotification();
    }
    else if (IsExistingFile(attributes.dwFileAttributes)) {
        KillTimer(Globals.hwndMain, ID_ATOMICSAVETIMER);

        bool bRevertFile = IsSaveNeeded();

        switch (FileWatching.FileWatchingMode) {
        case FILE_WATCHING_MODE::FWM_AUTORELOAD:
            StartBackgroundReload(wParam, lParam);
            bRevertFile = false;
            break;

        case FILE_WATCHING_MODE::FWM_MSGBOX: {
            LONG const answer = InfoBoxLng(MB_FILECHANGEDNOTIFY | MB_ICONWARNING, nullptr, IDS_MUI_FILECHANGENOTIFY);
            switch (LOWORD(answer)) {
            case IDCANCEL:
            case IDABORT:
                if (!ResetFileWatchFromObservation(wParam, lParam, false)) { return TRUE; }
                FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_INDICATORSILENT;
                SetSaveNeeded(true);
                bRevertFile = false;
                UpdateToolbar();
                break;

            case IDIGNORE:
            case IDCONTINUE:
                UndoRedoReset();
                FileRevert(false);
                FileWatching.MonitoringLog = false; // will be reset in IDM_VIEW_CHASING_DOCTAIL
                UpdateDocumentReadOnlyState();
                PostWMCommand(Globals.hwndMain, IDM_VIEW_CHASING_DOCTAIL);
                bRevertFile = false; // done already
                break;

            case IDTRYAGAIN:
            case IDCLOSE:
            default:
                if (!ResetFileWatchFromObservation(wParam, lParam, true)) { return TRUE; }
                bRevertFile = true;
                break;
            }
        } break;

        case FILE_WATCHING_MODE::FWM_DONT_CARE:
        case FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK:
            if (!ResetFileWatchFromObservation(wParam, lParam, true)) { return TRUE; }
            break;

        case FILE_WATCHING_MODE::FWM_INDICATORSILENT:
            bRevertFile = false;
            UpdateToolbar();
            break;

        case FILE_WATCHING_MODE::FWM_NO_INIT:
        default:
            assert("Invalid FileWatching Mode!" && 0);
            break;
        }

        if (bRevertFile) {
            _RevertChangedFile(nullptr);
        }
    }
    else { // file has been deleted

        // Use timer to handle atomic save (delete + rename) pattern without blocking UI
        SetTimer(Globals.hwndMain, ID_ATOMICSAVETIMER, 100, AtomicSaveTimerProc);
    }

    return TRUE;
}


//=============================================================================
//
//  InstallFileWatching()
//
//=============================================================================

static inline bool PostFileWatchChange(HWND hwnd, ULONG generation)
{
    bool retry = false;
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    if (generation == s_fileWatch.generation && (s_fileWatch.changed || s_fileWatch.deleted) && !s_fileWatch.notified) {
        retry = !PostMessage(hwnd, WM_FILECHANGEDNOTIFY, generation, static_cast<LPARAM>(static_cast<ULONG_PTR>(s_fileWatch.baselineVersion)));
        s_fileWatch.notified = !retry;
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    return retry;
}
// ----------------------------------------------------------------------------

static bool RequestFileWatchCheck(FileWatchCheck check)
{
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    bool const available = s_fileWatch.run && s_fileWatch.check == FileWatchCheck::None;
    if (available) {
        s_fileWatch.check = check;
        if (++s_fileWatch.checkSerial == 0) { ++s_fileWatch.checkSerial; }
        s_fileWatch.checkVersion = s_fileWatch.baselineVersion;
        s_fileWatch.checkCompleted = s_fileWatch.checkPosted = false;
        SetEvent(s_fileWatch.run->baselineChanged);
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    return available;
}

static bool PostFileWatchCheck(HWND hwnd, ULONG generation)
{
    bool retry = false;
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    if (generation == s_fileWatch.generation && s_fileWatch.check != FileWatchCheck::None &&
        s_fileWatch.checkCompleted && !s_fileWatch.checkPosted) {
        retry = !PostMessage(hwnd, WM_FILEWATCHCHECKED, generation, static_cast<LPARAM>(s_fileWatch.checkSerial));
        s_fileWatch.checkPosted = !retry;
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    return retry;
}

static INT_PTR CALLBACK FileWatchWarningDlgProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM) noexcept
{
    switch (message) {
    case WM_INITDIALOG: {
        WCHAR text[256] = {};
        GetLngString(IDS_MUI_FILEWATCH_UNAVAILABLE, text, COUNTOF(text));
        SetDlgItemText(hwnd, IDC_INFOBOXTEXT, text);
        ShowWindow(GetDlgItem(hwnd, IDC_INFOBOXCHECK), SW_HIDE);
        CenterDlgInParent(hwnd, false);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) != IDOK && LOWORD(wParam) != IDCANCEL) { break; }
        [[fallthrough]];
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return TRUE;
    case WM_DESTROY:
        s_fileWatchWarning = nullptr;
        break;
    }
    return FALSE;
}

static void ReportFileWatchUnavailable()
{
    s_fileWatch.unavailable = true;
    if (!IsWindow(s_fileWatchWarning)) {
        s_fileWatchWarning = CreateThemedDialogParam(Globals.hLngResContainer, MAKEINTRESOURCE(IDD_MUI_INFOBOX),
            Globals.hwndMain, FileWatchWarningDlgProc, 0);
        if (s_fileWatchWarning) { ShowWindow(s_fileWatchWarning, SW_SHOWNOACTIVATE); }
        else { DiagLog(L"File monitoring is unavailable; warning could not be displayed\n"); }
    }
}
// ----------------------------------------------------------------------------

static LRESULT HandleFileWatchFailure(WPARAM wParam, LPARAM)
{
    if (static_cast<ULONG>(wParam) == s_fileWatch.generation && !IsAppClosing()) {
        AcquireSRWLockExclusive(&s_fileWatch.lock);
        FileWatchRun* const run = s_fileWatch.run;
        s_fileWatch.run = nullptr;
        ReleaseSRWLockExclusive(&s_fileWatch.lock);
        if (run) { ReleaseFileWatchRun(run); }
        ReportFileWatchUnavailable();
        UpdateToolbar();
    }
    return 0;
}

#define LOG_ROTATE_INTERVAL 500
#define LOG_ROTATE_MAX_RETRIES 20  // * LOG_ROTATE_INTERVAL = 10 seconds

static void CALLBACK LogRotateTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept {

    UNREFERENCED_PARAMETER(dwTime);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(hwnd);

    if (!s_logRotationActive) { return; }
    if (++FileWatching.LogRotateRetryCount >= LOG_ROTATE_MAX_RETRIES ||
        GetTicks_ms() - s_logRotationStarted >= LOG_ROTATE_INTERVAL * LOG_ROTATE_MAX_RETRIES) {
        KillTimer(Globals.hwndMain, ID_LOGROTATETIMER);
        s_logRotationActive = false;
        FileWatching.LogRotateRetryCount = 0;
        PostWMCommand(Globals.hwndMain, IDM_VIEW_CHASING_DOCTAIL);
    } else {
        (void)RequestFileWatchCheck(FileWatchCheck::LogRotation);
    }
}
// ----------------------------------------------------------------------------

static void CALLBACK AtomicSaveTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept {

    UNREFERENCED_PARAMETER(dwTime);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(hwnd);

    KillTimer(Globals.hwndMain, ID_ATOMICSAVETIMER); // one-shot

    if (!RequestFileWatchCheck(FileWatchCheck::AtomicSave)) {
        RearmFileWatchNotification();
        AcquireSRWLockShared(&s_fileWatch.lock);
        bool const active = s_fileWatch.run != nullptr;
        ReleaseSRWLockShared(&s_fileWatch.lock);
        if (active && !IsAppClosing()) {
            SetTimer(Globals.hwndMain, ID_ATOMICSAVETIMER, 500, AtomicSaveTimerProc);
        }
    }
}
// ----------------------------------------------------------------------------

static LRESULT HandleFileWatchCheck(WPARAM wParam, LPARAM lParam)
{
    FileWatchCheck check = FileWatchCheck::None;
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    bool succeeded = false;
    ULONG version = 0;
    AcquireSRWLockExclusive(&s_fileWatch.lock);
    if (static_cast<ULONG>(wParam) == s_fileWatch.generation &&
        static_cast<ULONG>(lParam) == s_fileWatch.checkSerial &&
        s_fileWatch.checkCompleted && s_fileWatch.check != FileWatchCheck::None) {
        check = s_fileWatch.check;
        version = s_fileWatch.checkVersion;
        succeeded = s_fileWatch.checkSucceeded && version == s_fileWatch.baselineVersion &&
            s_fileWatch.hasObservation &&
            s_fileWatch.checkObservation.dwFileAttributes == s_fileWatch.observed.dwFileAttributes &&
            SameFileWatchState(s_fileWatch.checkObservation, s_fileWatch.observed);
        attributes = s_fileWatch.checkObservation;
        s_fileWatch.check = FileWatchCheck::None;
    }
    ReleaseSRWLockExclusive(&s_fileWatch.lock);
    if (check == FileWatchCheck::None || IsAppClosing()) { return 0; }

    if (check == FileWatchCheck::LogRotation && !s_logRotationActive) { return 0; }
    if (!succeeded) {
        if (check == FileWatchCheck::AtomicSave) {
            RearmFileWatchNotification();
            SetTimer(Globals.hwndMain, ID_ATOMICSAVETIMER, 500, AtomicSaveTimerProc);
        }
        return 0;
    }

    if (IsExistingFile(attributes.dwFileAttributes)) {
        if (check == FileWatchCheck::LogRotation) {
            KillTimer(Globals.hwndMain, ID_LOGROTATETIMER);
            s_logRotationActive = false;
            FileWatching.LogRotateRetryCount = 0;
        }
        AcquireSRWLockExclusive(&s_fileWatch.lock);
        bool const current = static_cast<ULONG>(wParam) == s_fileWatch.generation &&
            version == s_fileWatch.baselineVersion;
        if (current) {
            SetFileObservationDataLocked(true, &attributes);
            version = s_fileWatch.baselineVersion;
            s_fileWatch.changed = true;
            s_fileWatch.notified = PostMessage(Globals.hwndMain, WM_FILECHANGEDNOTIFY, wParam,
                static_cast<LPARAM>(version)) != FALSE;
            if (!s_fileWatch.notified && s_fileWatch.run) {
                SetEvent(s_fileWatch.run->baselineChanged);
            }
        }
        ReleaseSRWLockExclusive(&s_fileWatch.lock);
    } else if (check == FileWatchCheck::AtomicSave) {
        if (FileWatching.MonitoringLog) {
            FileWatching.LogRotateRetryCount = 0;
            s_logRotationStarted = GetTicks_ms();
            s_logRotationActive = true;
            SetTimer(Globals.hwndMain, ID_LOGROTATETIMER, LOG_ROTATE_INTERVAL, LogRotateTimerProc);
            SetSaveNeeded(true);
        }
        else {
            InstallFileWatching(false);
            if (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_MSGBOX) {
                if (IsYesOkay(InfoBoxLng(MB_YESNO | MB_ICONWARNING, nullptr, IDS_MUI_FILECHANGENOTIFY2))) {
                    FileSave(FSF_SaveAlways);
                }
                else {
                    SetSaveNeeded(true);
                }
            } else {
                SetSaveNeeded(true);
            }
        }
    }
    return 0;
}
// ----------------------------------------------------------------------------


static unsigned int WINAPI FileChangeObserver(LPVOID parameter) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    auto* const run = static_cast<FileWatchRun*>(parameter);
    constexpr DWORD retryInterval = 100;
    HANDLE directoryChange = INVALID_HANDLE_VALUE;
    if (!run->directory.empty() && WaitForSingleObject(run->cancel, 0) == WAIT_TIMEOUT) {
        directoryChange = FindFirstChangeNotificationW(run->directory.c_str(), FALSE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
            FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
    }

    LONG64 nextPoll = GetTicks_ms() + run->interval;
    bool probe = true; // Reconcile after registration, even if registration failed.
    bool retry = false;
    bool retryCheck = false;
    bool waitFailed = false;
    while (WaitForSingleObject(run->cancel, 0) == WAIT_TIMEOUT) {
        bool const push = IS_VALID_HANDLE(directoryChange);
        bool const periodic = run->periodic || !push;
        bool const pollNow = periodic && GetTicks_ms() >= nextPoll;
        ULONG requested = 0;
        if (probe || pollNow) {
            AcquireSRWLockShared(&s_fileWatch.lock);
            if (run->generation == s_fileWatch.generation &&
                s_fileWatch.check != FileWatchCheck::None && !s_fileWatch.checkCompleted) {
                requested = s_fileWatch.checkSerial;
            }
            ReleaseSRWLockShared(&s_fileWatch.lock);
            ProbeFileWatch(run->file.c_str(), run->generation);
            if (requested) {
                AcquireSRWLockExclusive(&s_fileWatch.lock);
                if (run->generation == s_fileWatch.generation &&
                    s_fileWatch.check != FileWatchCheck::None && s_fileWatch.checkSerial == requested &&
                    !s_fileWatch.checkCompleted) {
                    s_fileWatch.checkSucceeded = s_fileWatch.hasObservation &&
                        s_fileWatch.checkVersion == s_fileWatch.baselineVersion;
                    if (s_fileWatch.checkSucceeded) { s_fileWatch.checkObservation = s_fileWatch.observed; }
                    s_fileWatch.checkCompleted = true;
                }
                ReleaseSRWLockExclusive(&s_fileWatch.lock);
            }
        }
        if (!requested && (retry || pollNow || (probe && run->immediate))) {
            retry = PostFileWatchChange(run->hwnd, run->generation);
        }
        if (requested || retryCheck) {
            retryCheck = PostFileWatchCheck(run->hwnd, run->generation);
        }
        if (pollNow) { nextPoll = GetTicks_ms() + run->interval; }

        DWORD timeout = (retry || retryCheck) ? retryInterval : INFINITE;
        if (periodic) {
            LONG64 const remaining = nextPoll - GetTicks_ms();
            auto const untilPoll = static_cast<DWORD>(remaining > 0 ? remaining : 0);
            if (untilPoll < timeout) { timeout = untilPoll; }
        }

        HANDLE const events[] = { run->cancel, run->baselineChanged, directoryChange };
        DWORD const wait = WaitForMultipleObjects(push ? 3 : 2, events, FALSE, timeout);
        if (wait == WAIT_OBJECT_0) { break; }
        if (wait == WAIT_OBJECT_0 + 2 && push) {
            if (!FindNextChangeNotification(directoryChange)) {
                FindCloseChangeNotification(directoryChange);
                directoryChange = INVALID_HANDLE_VALUE;
            }
        } else if (wait != WAIT_TIMEOUT && wait != WAIT_OBJECT_0 + 1) {
            if (!push) {
                waitFailed = true;
                break;
            }
            // The directory's share may be offline: go on polling here, not on the window's timer.
            FindCloseChangeNotification(directoryChange);
            directoryChange = INVALID_HANDLE_VALUE;
        }
        probe = wait != WAIT_TIMEOUT;
    }

    if (waitFailed) {
        do {
            AcquireSRWLockShared(&s_fileWatch.lock);
            bool const done = run->generation != s_fileWatch.generation ||
                PostMessage(run->hwnd, WM_FILEWATCHFAILED, run->generation, 0);
            ReleaseSRWLockShared(&s_fileWatch.lock);
            if (done) { break; }
        } while (WaitForSingleObject(run->cancel, retryInterval) == WAIT_TIMEOUT);
    }
    if (IS_VALID_HANDLE(directoryChange)) { FindCloseChangeNotification(directoryChange); }
    --s_fileWatchWorkers;
    ReleaseFileWatchRun(run);
    return waitFailed ? 1 : 0;
}
// ----------------------------------------------------------------------------

static bool StartFileWatch()
{
    auto* const run = new (std::nothrow) FileWatchRun{};
    if (!run) { return false; }

    run->refs = 1;
    run->hwnd = Globals.hwndMain;
    run->generation = s_fileWatch.generation;
    run->cancel = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    run->baselineChanged = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!Paths.CurrentFile.empty()) {
        run->file.assign(Paths.CurrentFile);
    }
    // Poll-only watches no directory: the observer polls, so a query that blocks (an offline share) stalls it, not the window.
    if (Settings2.FileWatchingMethod != FILE_WATCHING_METHOD::FWMTH_POLL) {
        run->directory.assign(Path_DirectoryViewText(run->file.c_str()));
    }
    run->periodic = Settings2.FileWatchingMethod == FILE_WATCHING_METHOD::FWMTH_BOTH;
    run->immediate = !run->periodic || FileWatching.FileCheckInterval <= MIN_FC_POLL_INTERVAL;
    run->interval = static_cast<DWORD>(FileWatching.FileCheckInterval);
    if (!run->cancel || !run->baselineChanged || run->file.empty()) {
        ReleaseFileWatchRun(run);
        return false;
    }

    if (++s_fileWatchWorkers > MAX_FILE_WATCH_WORKERS) {
        --s_fileWatchWorkers;
        ReleaseFileWatchRun(run);
        return false;
    }
    run->refs = 2; // The UI and worker each own a reference.
    auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, FileChangeObserver, run, 0, nullptr));
    if (!thread) {
        --s_fileWatchWorkers;
        run->refs = 1;
        ReleaseFileWatchRun(run);
        return false;
    }
    CloseHandle(thread);
    s_fileWatch.run = run; // Only the UI reads or writes the active run pointer.
    if (IsWindow(s_fileWatchWarning)) { DestroyWindow(s_fileWatchWarning); }
    return true;
}

struct FileLock {
    std::wstring path;
    DWORD queried = ERROR_SUCCESS;
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    HandlePtr file; // open only for an existing, writable file, or if the query failed
    DWORD error = ERROR_SUCCESS;
};

static HandlePtr s_currentFileLock;

// Null for a missing or read-only file, and after a failure, which chooses another watching mode.
static HandlePtr _LockCurrentFile()
{
    auto const lock = std::make_shared<FileLock>();
    lock->path = Paths.CurrentFile;
    bool const bLockTried = RunFileJob(lock->path.c_str(), [lock](const std::atomic<bool>&) {
        LPCWSTR const path = lock->path.c_str();
        lock->queried = Path_QueryAttributesPath(path, &lock->attributes);
        // A failed query attempts the lock, whose open reports any failure.
        if (lock->queried == ERROR_SUCCESS && (!IsExistingFile(lock->attributes.dwFileAttributes) || IsReadOnly(lock->attributes.dwFileAttributes))) {
            return;
        }
        lock->file = MakeHandlePtr(Path_CreateFilePath(path, GENERIC_READ | GENERIC_WRITE,
                                                       FILE_SHARE_READ, // 0 => NO FILE_SHARE_RW
                                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        lock->error = lock->file ? ERROR_SUCCESS : GetLastError();
    });
    if (bLockTried && lock->queried == ERROR_SUCCESS) {
        if (!IsExistingFile(lock->attributes.dwFileAttributes)) {
            return nullptr;
        }
        SetKnownFileReadOnly(IsReadOnly(lock->attributes.dwFileAttributes));
        if (IsReadOnly(lock->attributes.dwFileAttributes)) {
            PostWMCommand(Globals.hwndMain, IDM_FILE_READONLY); // try to gain access
            return nullptr;
        }
    }
    Globals.dwLastError = bLockTried ? lock->error : ERROR_OPERATION_ABORTED;
    if (Globals.dwLastError == ERROR_SUCCESS) {
        return std::move(lock->file);
    }

    WCHAR wchDisplayName[MAX_PATH_EXPLICIT];
    GetLngString(IDS_MUI_UNTITLED, wchDisplayName, COUNTOF(wchDisplayName));
    Path_GetDisplayNamePath(wchDisplayName, COUNTOF(wchDisplayName), Paths.CurrentFile.c_str(), nullptr, false);
    InfoBoxLng(MB_ICONERROR, nullptr, IDS_MUI_FILELOCK_ERROR, wchDisplayName);

    // need to chose another mode
    FILE_WATCHING_MODE const fwm = Settings.FileWatchingMode;
    FileWatching.FileWatchingMode = (fwm != FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK) ? fwm : FILE_WATCHING_MODE::FWM_MSGBOX;
    return nullptr;
}

static void InstallFileWatchingImpl(bool install, bool resetFlags, const WIN32_FILE_ATTRIBUTE_DATA* baseline)
{
    StopFileWatch(Globals.hwndMain);
    s_currentFileLock.reset();

    if (resetFlags) { SetFileObservationData(true, install ? baseline : nullptr); }
    // A background save's write is not an external change; its end installs the watch.
    if (!install || Flags.bSettingsFileSoftLocked || IsBackgroundSavePending()) {
        UpdateToolbar();
        return;
    }

    bool const bExclusiveLock = FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK;
    bool const bWatchFile = FileWatching.FileWatchingMode != FILE_WATCHING_MODE::FWM_DONT_CARE && !bExclusiveLock;
    if (!Paths.CurrentFile.empty()) {
        if (bWatchFile) {
            if (!StartFileWatch()) {
                ReportFileWatchUnavailable();
            }
        }
        else if (bExclusiveLock) {
            s_currentFileLock = _LockCurrentFile();
            if (FileWatching.FileWatchingMode != FILE_WATCHING_MODE::FWM_EXCLUSIVELOCK) {
                InstallFileWatching(true);
            }
        }
    }

    UpdateSaveSettingsCmds(); // (!) reflection
    UpdateToolbar();
}

void InstallFileWatching(const bool bInstall)
{
    InstallFileWatchingImpl(bInstall, false, nullptr);
}


//=============================================================================
//
//  AutoSaveStart()
//

static bool s_bAutoSaveTimerSet = false;

void        AutoSaveStart(bool bReset)
{
    if ((Settings.AutoSaveOptions & ASB_Periodic) && Settings.AutoSaveInterval >= USER_TIMER_MINIMUM) {
        if (bReset || !s_bAutoSaveTimerSet) {
            s_bAutoSaveTimerSet = true;
            SetTimer(Globals.hwndMain, ID_AUTOSAVETIMER, Settings.AutoSaveInterval, AutoSaveTimerProc);
        }
        return;
    }
    if (s_bAutoSaveTimerSet) {
        s_bAutoSaveTimerSet = false;
        KillTimer(Globals.hwndMain, ID_AUTOSAVETIMER);
    }
}


//=============================================================================
//
//  AutoSaveStop()
//
void AutoSaveStop()
{
    if (s_bAutoSaveTimerSet) {
        s_bAutoSaveTimerSet = false;
        KillTimer(Globals.hwndMain, ID_AUTOSAVETIMER);
    }
}


//=============================================================================
//
//  Background save: the periodic automatic save writes on a worker while the user edits.
//
struct BackgroundSave {
    std::shared_ptr<FileCommit> commit;
    ULONGLONG revision = 0;
};
static BackgroundSave s_backgroundSave;

static bool IsBackgroundSavePending()
{
    return s_backgroundSave.commit && s_backgroundSave.commit->path == Paths.CurrentFile;
}

static void DropBackgroundSave()
{
    s_backgroundSave = {};
    KillTimer(Globals.hwndMain, ID_BACKGROUNDSAVETIMER);
}

static void CompleteBackgroundSave(bool report)
{
    BackgroundSave const save = s_backgroundSave;
    bool const current = IsBackgroundSavePending();
    DropBackgroundSave();
    if (!current) {
        return; // Save As replaced the current file
    }
    FileCommit const& commit = *save.commit;
    if (commit.succeeded) {
        s_bAutoSaveFailureReported = false;
        SetFileObservationData(true, commit.state ? &*commit.state : nullptr);
        SetKnownFileReadOnly(commit.state && IsReadOnly(commit.state->dwFileAttributes));
        if (save.revision == Globals.documentRevision) {
            SetSaveDone();
            AutoSaveStop();
        }
        _MRU_UpdateSession();
        InstallFileWatching(true);
        return;
    }
    Globals.dwLastError = commit.error;
    if (commit.error == ERROR_FILE_READ_ONLY) {
        SetKnownFileReadOnly(true);
    }
    // These modes tell the user about the change themselves, but only once.
    bool const watched = commit.changed && !IsFileChangeNotified() && (FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_MSGBOX ||
                                            FileWatching.FileWatchingMode == FILE_WATCHING_MODE::FWM_AUTORELOAD);
    InstallFileWatching(true);
    _ReportAutoSaveFailure(report && !watched);
}

static void CALLBACK BackgroundSaveTimerProc(HWND, UINT, UINT_PTR, DWORD) noexcept
{
    if (s_backgroundSave.commit && s_backgroundSave.commit->done && !IsWaitingForFileJob()) {
        CompleteBackgroundSave(true);
    }
}

// False if the save has not ended: the user gave it up, or it outlasts the timeout, which shows no dialog.
static bool FinishBackgroundSave(std::optional<DWORD> timeout, bool report)
{
    if (!s_backgroundSave.commit) {
        return true;
    }
    if (!s_backgroundSave.commit->done) {
        (void)(timeout ? WaitForFileJob(*timeout) : WaitForFileJob());
    }
    if (!s_backgroundSave.commit->done) {
        return !IsBackgroundSavePending();
    }
    CompleteBackgroundSave(report);
    return true;
}

static void StartBackgroundSave(bool report)
{
    if (IsWaitingForFileJob() || IsBackgroundSavePending()) {
        return;
    }
    if (Paths.CurrentFile.empty()) {
        AutoSaveStop(); // an untitled document waits for the user to name it
        return;
    }
    if (!CanStartFileJob(Paths.CurrentFile.c_str())) {
        return;
    }
    EditFileIOStatus status = INIT_FILEIO_STATUS;
    status.iEncoding = Encoding_GetCurrent();
    status.iEOLMode = SciCall_GetEOLMode();
    auto const commit = std::make_shared<FileCommit>();
    if (!EditPrepareSave(Globals.hwndEdit, Paths.CurrentFile.c_str(), &status, FSF_AutoSave, Flags.bPreserveFileModTime, *commit)) {
        if (!status.bCancelDataLoss) {
            _ReportAutoSaveFailure(report);
        }
        return;
    }
    if (!commit->OwnsData()) {
        FileSave(FSF_AutoSave); // no memory for a copy: write while the editor waits
        return;
    }
    commit->automatic = true;
    commit->expected = GetFileWatchBaseline();
    InstallFileWatching(false);
    bool const started = StartFileJob(commit->path.c_str(), [commit](const std::atomic<bool>& canceled) {
        CommitFile(*commit, canceled);
        commit->done = true;
    }, true);
    if (!started) {
        InstallFileWatching(true);
        return;
    }
    s_backgroundSave = { commit, Globals.documentRevision };
    SetTimer(Globals.hwndMain, ID_BACKGROUNDSAVETIMER, 100, BackgroundSaveTimerProc);
}

// Saves for a shutdown or suspend, which leave little time. False if the document is not saved by then;
// a save that takes longer goes on in the background.
static bool AutoSaveNow(bool report)
{
    if (IsWaitingForFileJob()) {
        return false;
    }
    ULONGLONG const deadline = GetTickCount64() + 2000;
    auto const remaining = [deadline] {
        ULONGLONG const now = GetTickCount64();
        return now < deadline ? static_cast<DWORD>(deadline - now) : 0;
    };
    if (!FinishBackgroundSave(remaining(), false)) {
        return false;
    }
    if (IsSaveNeeded()) {
        (void)WaitForFileJob(remaining()); // a background reload
        StartBackgroundSave(report);
        (void)FinishBackgroundSave(remaining(), report);
    }
    return !IsSaveNeeded();
}

//=============================================================================
//
//  Background reload: the automatic reload reads on a worker while the user goes on.
//
struct BackgroundReload {
    std::shared_ptr<FileRead> read;
    ULONGLONG revision = 0;
    WPARAM generation = 0; // the change notification it answers
    LPARAM baselineVersion = 0;
};
static BackgroundReload s_backgroundReload;

static void CompleteBackgroundReload()
{
    BackgroundReload const reload = std::exchange(s_backgroundReload, {});
    KillTimer(Globals.hwndMain, ID_BACKGROUNDRELOADTIMER);
    if (IsStaleFileWatchMessage(reload.generation, reload.baselineVersion)) {
        RepostStaleFileWatchChange(); // saved or replaced meanwhile
        return;
    }
    if (s_logRotationActive) {
        return;
    }
    if (reload.read->error == ERROR_OPERATION_ABORTED) {
        RearmFileWatchNotification(); // canceled by a wait for another job
        return;
    }
    if (reload.revision != Globals.documentRevision && IsSaveNeeded()) {
        UpdateToolbar(); // the edit wins; the change stays unseen, so that a save asks
        return;
    }
    _RevertChangedFile(reload.read);
}

static void CALLBACK BackgroundReloadTimerProc(HWND, UINT, UINT_PTR, DWORD) noexcept
{
    if (s_backgroundReload.read && s_backgroundReload.read->done && !IsWaitingForFileJob()) {
        CompleteBackgroundReload();
    }
}

static void StartBackgroundReload(WPARAM wParam, LPARAM lParam)
{
    auto const read = std::make_shared<FileRead>();
    read->path = Paths.CurrentFile;
    // A larger file is only opened: the user is asked before it is read.
    ULONGLONG const warningSize = static_cast<ULONGLONG>(Settings2.FileLoadWarningMB) << 20;
    ULONGLONG const sizeLimit = warningSize ? std::min<ULONGLONG>(warningSize, INT32_MAX) : INT32_MAX;
    if (s_backgroundReload.read || !StartFileJob(read->path.c_str(), [read, sizeLimit](const std::atomic<bool>& canceled) {
            OpenFileRead(*read, canceled);
            if (!read->error && read->FileSize() < sizeLimit) {
                ReadFileData(*read, canceled);
            }
            read->done = true;
        })) {
        RearmFileWatchNotification();
        return;
    }
    s_backgroundReload = { read, Globals.documentRevision, wParam, lParam };
    SetTimer(Globals.hwndMain, ID_BACKGROUNDRELOADTIMER, 50, BackgroundReloadTimerProc);
}

//=============================================================================
//
//  AutoSaveDoWork()
//
void AutoSaveDoWork()
{
    if (IsSaveNeeded()) {
        StartBackgroundSave(true);
    }
}

//=============================================================================
//
//  AutoSaveTimerProc()
//
void CALLBACK AutoSaveTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept
{
    UNREFERENCED_PARAMETER(hwnd);
    UNREFERENCED_PARAMETER(uMsg);
    UNREFERENCED_PARAMETER(idEvent);
    UNREFERENCED_PARAMETER(dwTime);

    AutoSaveDoWork();
}


///  End of Notepad3.cpp  ///
