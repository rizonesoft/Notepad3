// encoding: UTF-8
// Notepad3.cpp's TinyExpr formatting, elevation state, startup arguments, instance lookup, file URL tooltips, file
// watch state, dropped files, save directories, edit failures, the selection buffer, the recovery directory and the
// toolbar bitmaps, with external linkage for the unit tests.
#pragma once

#include "TypeDefs.h"
#include "Helpers.h"
#include "Notepad3.h"
#include <shellapi.h>
#include <optional>
#include <string>
#include <vector>

// TinyExpr++ output mode (process-local, cycled by double-click on STATUS_TINYEXPR)
enum TE_OUT_MODE_T {
    TE_OUT_DEC = 0,
    TE_OUT_HEX = 1,
    TE_OUT_BIN = 2,
    TE_OUT_MODE_COUNT = 3,
};

extern TE_OUT_MODE_T s_iTinyExprOutMode;
void TinyExprToStringA(LPSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical);
void TinyExprToString(LPWSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical);

extern bool s_bIsProcessElevated;

// The startup arguments: the file, the files of a multi-file command line and their offset in it, the snapshot of an
// elevated relaunch, and what a single-file instance hands over.
#define FILE_LIST_SIZE 32
extern std::wstring s_argFilePath;
extern std::wstring s_fileList[FILE_LIST_SIZE];
extern int s_cFileList;
extern int s_cchiFileList;
extern std::wstring s_relaunchElevatedFile;
extern bool s_IsThisAnElevatedRelaunch;
extern bool s_flagLexerSpecified;
extern std::optional<std::wstring> s_schemeArg;
extern WCHAR s_wchTitleExcerpt[MIDSZ_BUFFER];
extern FILE_WATCHING_MODE s_flagChangeNotify;
extern bool s_flagQuietCreate;
extern bool s_bAutoLoadedMostRecent;
extern int s_iInitialLexer;

DWORD _PrepareStartupArgument(LPCWSTR text);
void _PrepareElevatedStartupPath(LPCWSTR text);
void ParseCmdLnOption(LPWSTR lp1, LPWSTR lp2, const size_t len);
bool _InitializeStartupDirectories();
void _ReportEarlyStartupError(DWORD error);
LPnp3params _AllocateStartupParams(size_t size, bool report);
void _SendStartupParams(HWND hwnd, LPCWSTR filePath, bool report);
LPnp3params _CopyStartupParams(PCOPYDATASTRUCT pcds);

// The main window class, and the other instance whose window holds a file.
extern WCHAR s_wchWndClass[64];
enum class InstanceLookupResult { NotFound, Found, Failed };
InstanceLookupResult FindOtherInstance(HWND* phwnd, LPCWSTR path);

bool _IsFileUrlForTooltip(const char* url, DocPos length);
DWORD _PrepareFileUrlTooltip(const char* url, DocPos length, std::wstring& output);

struct DocumentTextRevision {
    HWND edit;
    sptr_t document;
    ULONGLONG identity;
    ULONGLONG revision;
    bool observable;
};
void SetSaveNeeded(bool bSetFlagForced);
ULONGLONG GetDocumentIdentity();
DocumentTextRevision CaptureDocumentTextRevision();
bool IsDocumentTextRevisionCurrent(const DocumentTextRevision& revision);

// UI-thread snapshot of save inputs; it does not capture an encryption key or operation identity.
struct DocumentSavePolicy {
    cpi_enc_t encoding;
    UINT codePage;
    int eolMode;
    bool fixLineEndings;
    bool fixTrailingBlanks;
    bool atomicSave;
    bool preserveTimeStamp;
    bool encryptionRequired;
};
DocumentSavePolicy CaptureDocumentSavePolicy();
bool IsDocumentSavePolicyCurrent(const DocumentSavePolicy& policy);
// Partial validation only: current path, operation identity and encryption material require separate checks.
bool IsDocumentSaveInputsCurrent(const DocumentTextRevision& revision, const DocumentSavePolicy& policy);

struct DocumentSaveSnapshot {
    // The last owner may release the buffer on a worker after its UI owner is gone.
    struct HeapDeleter {
        HANDLE heap = nullptr;
        void operator()(char* data) const noexcept { if (data) { HeapFree(heap, 0, data); } }
    };
    std::unique_ptr<char[], HeapDeleter> bytes{ nullptr, HeapDeleter{} };
    size_t length = 0;
    DocumentTextRevision revision{};
    DocumentSavePolicy policy{};
    std::wstring currentPath;
};
enum class DocumentSnapshotResult { Captured, Stale, InvalidLength, NoMemory, ScintillaFailure };
// UI thread only; the caller must keep the editor and its direct-call target alive throughout capture.
DocumentSnapshotResult CaptureDocumentSaveSnapshot(DocumentSaveSnapshot& snapshot);
// Partial validation only: a matching current path is not a target or operation identity, nor a path-change history.
bool IsDocumentSaveSnapshotInputsCurrent(const DocumentSaveSnapshot& snapshot);

// The watched file's state, shared with the watcher thread under the lock.
struct FileWatchRun;
enum class FileWatchCheck { None, AtomicSave, LogRotation };
struct FileWatchState {
    SRWLOCK lock;
    ULONG generation;
    ULONG baselineVersion;
    WIN32_FILE_ATTRIBUTE_DATA baseline;
    bool hasBaseline;
    WIN32_FILE_ATTRIBUTE_DATA seen; // the file at the last probe: a further write re-arms a kept change
    bool hasSeen;
    WIN32_FILE_ATTRIBUTE_DATA observed;
    bool hasObservation;
    FileWatchCheck check;
    ULONG checkSerial;
    ULONG checkVersion;
    bool checkCompleted;
    bool checkPosted;
    bool checkSucceeded;
    WIN32_FILE_ATTRIBUTE_DATA checkObservation;
    bool changed; // set until the change is handled (reload, save, new file)
    bool deleted;
    bool notified; // the current change or deletion is posted
    bool rearm; // the window's query of a posted change failed: the next successful probe posts it again
    bool readOnly; // the file's read-only attribute at the last successful query
    bool unavailable;
    FileWatchRun* run;
};
extern FileWatchState s_fileWatch;

// A dropped file, and the snapshot that stands in for an ephemeral one; the snapshots this instance deletes.
struct DropEntry {
    std::wstring orig;
    std::wstring eff;
    bool isDir = false;
    bool isOk = false;
    bool snapshot = false;
    DWORD error = ERROR_SUCCESS;
};
DWORD _PrepareDropEntry(HDROP drop, UINT index, DropEntry& entry);
extern std::vector<std::wstring> s_dropSnapshots;
bool _RegisterDropSnapshot(LPCWSTR path);
void _CleanupDropSnapshots(bool dropAll);
void _PruneOldDropSnapshots(DWORD maxAgeSecs);

// The Save dialog's initial directory and the one a Save Copy remembers; the default directory override.
void _PrepareSaveDialogDirectory(std::wstring& directory, const std::wstring& lastCopyDirectory, bool saveCopy);
void _RememberSaveCopyDirectory(std::wstring& lastCopyDirectory, LPCWSTR file);
DWORD _SetDefaultDirectoryFromFile(std::wstring& target, LPCWSTR source);

// Reports Scintilla's sticky failure status once until rearmed.
void _ReportEditFailure(bool bRearm = false);

// The selection before an insertion, which a typed quote or bracket encloses.
extern char* s_SelectionBuffer;

// Where FatalTerminateHandler's recovery copy goes; empty until prepared.
extern WCHAR s_recoveryDirectory[FATAL_RECOVERY_PATH_CCH];

// The external toolbar bitmaps, relative to the program directory where possible.
extern std::wstring g_tchToolbarBitmap;
extern std::wstring g_tchToolbarBitmapHot;
extern std::wstring g_tchToolbarBitmapDisabled;
bool SelectExternalToolBar(HWND hwnd);
