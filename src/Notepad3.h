// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Notepad3.h                                                                  *
*   Global definitions and declarations                                       *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once
#ifndef _NP3_NOTEPAD3_H_
#define _NP3_NOTEPAD3_H_

#include <memory>
#include "TypeDefs.h"
#include "SciCall.h"


//==== Main Window ============================================================

#define ONLINE_HELP_WEBSITE L"https://rizonesoft.com/documents/notepad3"

//==== Data Type for WM_COPYDATA ==============================================
#define DATA_NOTEPAD3_PARAMS 0xFB10
struct np3params {
    int                 flagFileSpecified;
    FILE_WATCHING_MODE  flagChangeNotify;
    int                 flagLexerSpecified;
    int                 iInitialLexer;
    int                 flagQuietCreate;
    int                 flagJumpTo;
    int                 iInitialLine;
    int                 iInitialColumn;
    cpi_enc_t           flagSetEncoding;
    int                 flagSetEOLMode;
    int                 flagTitleExcerpt;
    int                 flagMatchText;
    WCHAR               wchData;
};
using LPnp3params = np3params*;


//==== Ids ====================================================================
#define IDC_STATUSBAR    (0xFB00)
#define IDC_TOOLBAR      (0xFB01)
#define IDC_REBAR        (0xFB02)
#define IDC_EDIT         (0xFB03)
#define IDC_EDITFRAME    (0xFB04)
#define IDC_FILENAME     (0xFB05)
#define IDC_REUSELOCK    (0xFB06)
#define IDC_MARGIN       (0xFB07)
#define IDC_NCAREA       (0xFB08)



//==== Notifications ==========================================================
#define WM_TRAYMESSAGE             (WM_USER + 1)       // Callback Message from System Tray
#define WM_FILECHANGEDNOTIFY       (WM_USER + 2)       // Change Notifications
#define WM_FILEWATCHFAILED         (WM_USER + 3)       // Observer stopped after a wait failure
#define IDC_FILEMRU_UPDATE_VIEW    (WM_USER + 4)
//#define WM_CHANGENOTIFYCLEAR     (WM_USER + 5)
// WM_USER + 6 was the asynchronous taskbar request; do not reuse it.
#define WM_NEWWINDOWCONFIRM        (WM_USER + 7)       // Taskbar Shift+Click: return whether launch succeeded
#define WM_FATALRECOVERY           (WM_USER + 8)       // FatalTerminateHandler: FATAL_RECOVERY_QUERY or _WRITE
#define WM_FILEWATCHCHECKED        (WM_USER + 9)       // Result of a watch-thread check
#define WM_INIACCESSCHECKED        (WM_USER + 10)      // Result of an INI access check

//==== Timer ==================================================================
#define ID_WATCHTIMER       (0xA000)        // File Watching
#define ID_PASTEBOARDTIMER  (0xA001)        // Paste Board
#define ID_AUTOSAVETIMER    (0xA002)        // Auto Save Timer
#define ID_LOGROTATETIMER   (0xA003)        // Log Rotation Retry
#define ID_ATOMICSAVETIMER  (0xA005)        // Atomic Save Detection
#define ID_DEFERMINIMIZETIMER (0xA006)      // Deferred minimize on /B + /I startup
#define ID_TINYEXPRCOPYTIMER  (0xA007)      // TinyExpr status-bar single-click copy debounce
#define ID_FGLOCKRELEASETIMER (0xA008)      // Release LockSetForegroundWindow after background URL launch
#define ID_BACKGROUNDSAVETIMER (0xA009)     // End of a background autosave
#define ID_BACKGROUNDRELOADTIMER (0xA00A)   // End of a background reload's read


//==== Reuse Window Lock Timeout ==============================================
#define REUSEWINDOWLOCKTIMEOUT  (1000)


//==== Function Declarations ==================================================
[[nodiscard]] bool InitApplication(const HINSTANCE hInstance);
//~bool InitToolbarWndClass(const HINSTANCE hInstance);
HWND InitInstance(const HINSTANCE hInstance, int nCmdShow);
void CreateBars(HWND hwnd, HINSTANCE hInstance);
WININFO GetFactoryDefaultWndPos(HWND hwnd, const int flagsPos);
WININFO GetWinInfoByFlag(HWND hwnd, const int flagsPos);
int  CountRunningInstances();
bool ActivatePrevInst(const bool bSetForground);
bool LaunchNewInstance(HWND hwnd, LPCWSTR lpszParameter, LPCWSTR lpszFilePath);
[[nodiscard]] bool RelaunchMultiInst();
[[nodiscard]] bool RelaunchElevated(LPCWSTR lpNewCmdLnArgs, HANDLE* phProcess = nullptr); // *phProcess: the child, to close
// True once the elevated instance has loaded the snapshot. An unconfirmed load (ERROR_TIMEOUT) is reported here and keeps the snapshot.
[[nodiscard]] bool DoElevatedRelaunch(EditFileIOStatus* pFioStatus, bool bAutoSaveOnRelaunch);
void ShowNotifyIcon(HWND hwnd, bool bAdd);
void SetNotifyIconTitle(HWND hwnd);
void SetSaveDone();

DWORD ParseCommandLine();
bool CheckAutoLoadMostRecent();
void ForgetMissingMostRecent(LPCWSTR path);
void ShowZoomCallTip();
void ShowWrapAroundCallTip(bool forwardSearch);
void ShowBraceMatchCallTip(DocPos pos, UINT idsMsg);

void   NP3_ZoomIn();
void   NP3_ZoomOut();
void   NP3_ApplyZoom(int percent);
int    NP3_GetZoomPercent();

void MarkAllOccurrences(const LONG64 delay, const bool bForceClear);

void UpdateToolbar();
void UpdateToolbar_Now(const HWND hwnd);
void UpdateStatusbar(const bool bForceRedraw);
void UpdateMargins(const bool bForce);
void UpdateSaveSettingsCmds();
void UpdateTitlebar(const HWND hwnd);
void UpdateDocumentReadOnlyState();

void ResetMouseDWellTime();

void UndoRedoReset();
LONG BeginUndoActionSelection();
void EndUndoActionSelection(LONG token);

void HandleDWellStartEnd(const DocPos position, const UINT uid);
bool HandleHotSpotURLClicked(const DocPos position, const HYPERLINK_OPS operation);
void HandleColorDefClicked(HWND hwnd, const DocPos position);

extern int g_flagMatchText;

bool ConsistentIndentationCheck(EditFileIOStatus* status);

// path is non-null; "" shows the Open dialog. Reloads use FileReload.
bool FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos curPos, const DocLn visLn);
// Reloads Paths.CurrentFile, read after the save prompt.
bool FileReload(const FileLoadFlags fLoadFlags, const DocPos curPos, const DocLn visLn);
bool FileSave(FileSaveFlags fSaveFlags);
bool FileRevert(bool bIgnoreCmdLnEnc);
struct FileRead;
bool FileIO(bool fLoad, LPCWSTR path, EditFileIOStatus* status,
            FileLoadFlags fLoadFlags, FileSaveFlags fSaveFlags, bool bSetSavePoint, HANDLE hSaveTarget = nullptr,
            std::shared_ptr<FileRead> read = nullptr);

void CALLBACK PasteBoardTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept;
bool          IsPasteBoardActive();
void          InstallFileWatching(const bool bInstall);

void AutoSaveStart(bool bReset);
void AutoSaveStop();
void AutoSaveDoWork();
void CALLBACK AutoSaveTimerProc(HWND hwnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) noexcept;


LRESULT CALLBACK MainWndProc(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam) noexcept;
LRESULT MsgCreate(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgEndSession(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);
LRESULT MsgThemeChanged(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgDPIChanged(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgSize(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgDrawItem(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgDropFiles(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgCopyData(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgContextMenu(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);
LRESULT MsgEnterMenuLoop(HWND hwnd, WPARAM wParam);
LRESULT MsgInitMenu(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgExitMenuLoop(HWND hwnd, WPARAM wParam);
LRESULT MsgNotify(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgFileChangeNotify(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgTrayMessage(HWND hwnd, WPARAM wParam, LPARAM lParam);
//~LRESULT MsgKeyDown(HWND hwnd, WPARAM wParam, LPARAM lParam);
LRESULT MsgCommand(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);
LRESULT MsgSysCommand(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);
LRESULT MsgUahMenuBar(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);

//LRESULT MsgNonClientAreaPaint(HWND hwnd, UINT umsg, WPARAM wParam, LPARAM lParam);

// ----------------------------------------------------------------------------

// textMayChange: the document counts as edited, because the suppressed notifications cannot tell.
int  DisableDocChangeNotification(bool textMayChange = true);
void EnableDocChangeNotification(const int evm, bool textMayChange = true);

// The guard macros open a block holding an RAII guard, so a guarded function may own C++ objects.
class NotifyEventsGuard
{
public:
    explicit NotifyEventsGuard(bool textMayChange = true)
        : _textMayChange(textMayChange), _evm(DisableDocChangeNotification(textMayChange)) { SendMessage(Globals.hwndEdit, WM_SETREDRAW, FALSE, 0); }
    ~NotifyEventsGuard()
    {
        EnableDocChangeNotification(_evm, _textMayChange);
        SendMessage(Globals.hwndEdit, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(Globals.hwndEdit, nullptr, TRUE);
    }
    NotifyEventsGuard(const NotifyEventsGuard&) = delete;
    NotifyEventsGuard& operator=(const NotifyEventsGuard&) = delete;

private:
    bool const _textMayChange;
    int const _evm;
};

#define LimitNotifyEvents()     { NotifyEventsGuard const _evm_;
#define LimitNotifyEventsKeepText() { NotifyEventsGuard const _evm_(false);
#define RestoreNotifyEvents()   ;}

// ----------------------------------------------------------------------------

// undo/redo transaction wrapper (selection history handled by Scintilla)
class UndoTransactionGuard
{
public:
    UndoTransactionGuard() : _token(BeginUndoActionSelection()) {}
    ~UndoTransactionGuard() { EndUndoActionSelection(_token); }
    UndoTransactionGuard(const UndoTransactionGuard&) = delete;
    UndoTransactionGuard& operator=(const UndoTransactionGuard&) = delete;

private:
    LONG const _token;
};

#define UndoTransActionBegin()  { UndoTransactionGuard const _token_;
#define EndUndoTransAction()    ;}

// ----------------------------------------------------------------------------

// Shows the wait cursor (when cond) and restores the cursor, the scroll bars and the status bar.
class WaitCursorGuard
{
public:
    WaitCursorGuard(bool cond, LPCWSTR text);
    WaitCursorGuard(bool cond, UINT uid);
    ~WaitCursorGuard();
    WaitCursorGuard(const WaitCursorGuard&) = delete;
    WaitCursorGuard& operator=(const WaitCursorGuard&) = delete;
};

#define BeginWaitCursor(cond, text)    { WaitCursorGuard const _wcg_((cond), static_cast<LPCWSTR>(text)); LimitNotifyEvents()
#define BeginWaitCursorUID(cond, uid)  { WaitCursorGuard const _wcg_((cond), static_cast<UINT>(uid)); LimitNotifyEvents()
#define EndWaitCursor()                RestoreNotifyEvents(); }

// ----------------------------------------------------------------------------

inline void UserMarkerDeleteAll(const DocLn ln)
{
    //~~~ SciCall_MarkerDelete(line, -1);
    constexpr int bitmask = ALL_MARKERS_BITMASK();
    int           markers = SciCall_MarkerGet(ln);
    while (markers & bitmask) {
        for (int m = 0; m <= MARKER_NP3_BOOKMARK; ++m) {
            if (TEST_BIT<int>(m, markers)) {
                SciCall_MarkerDelete(ln, m);
            }
        }
        markers = SciCall_MarkerGet(ln);
    }
}

// ----------------------------------------------------------------------------


#endif //_NP3_NOTEPAD3_H_
///   End of Notepad3.h   ///
