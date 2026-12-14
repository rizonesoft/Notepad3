#include <windows.h>
#include <cstdio>
#include <string>

using DocPos = long long;
using DocLn = long long;
using FileLoadFlags = unsigned;
constexpr FileLoadFlags FLF_None = 0, FLF_DontSave = 1, FLF_New = 2, FLF_Reload = 4, FLF_SkipUnicodeDetect = 8, FLF_SkipANSICPDetection = 16;
constexpr int CPI_NONE = -1;
constexpr UINT IDS_MUI_ERR_LOADFILE = 13000;
enum class FILE_WATCHING_MODE { FWM_MSGBOX, FWM_AUTORELOAD };
struct EditFileIOStatus { bool bUnknownExt, bOutOfMemory, bTextDiscarded, bSizeReported; };

static struct { std::wstring CurrentFile; } Paths;
static struct { bool SkipUnicodeDetection, SkipANSICodePageDetection; } Settings;
static struct { int CurrentLineVerticalSlop; } Settings2;
static struct { FILE_WATCHING_MODE FileWatchingMode; } FileWatching;
static FILE_WATCHING_MODE s_flagChangeNotify = FILE_WATCHING_MODE::FWM_MSGBOX;

static int newLoads, memoryBoxes, loadBoxes, installs, saveDone;
static bool reloadResult;

static bool FileLoad(LPCWSTR path, FileLoadFlags flags, DocPos, DocLn) {
    if (*path == L'\0' && flags == (FLF_New | FLF_DontSave)) { ++newLoads; }
    return true;
}
static int internalBoxes;
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) {
    if (error == ERROR_NOT_ENOUGH_MEMORY) { ++memoryBoxes; }
    if (error == ERROR_INTERNAL_ERROR) { ++internalBoxes; }
    return error;
}
constexpr int SC_STATUS_OK = 0, SC_STATUS_FAILURE = 1, SC_STATUS_BADALLOC = 2, SC_STATUS_WARN_REGEX = 1001;
static int sciStatus;
static int SciCall_GetStatus() { return sciStatus; }
static void SciCall_SetStatus(int status) { sciStatus = status; }
static bool Sci_IsStatusFailure() { return sciStatus > SC_STATUS_OK && sciStatus < 1000; }
static LONG InfoBoxLng(UINT, LPCWSTR, UINT id, ...) {
    if (id == IDS_MUI_ERR_LOADFILE) { ++loadBoxes; }
    return 0;
}
static void Path_GetDisplayNamePath(LPWSTR name, int, LPCWSTR path, LPCWSTR, bool) { wcscpy_s(name, 80, path); }
static void InstallFileWatching(bool install) { installs += install ? 1 : 0; }

static DocPos SciCall_GetCurrentPos() { return 5; }
static DocLn SciCall_GetFirstVisibleLine() { return 0; }
static DocLn Sci_GetCurrentLineNumber() { return 0; }
static DocPos Sci_GetCurrentColumnNumber() { return 5; }
static DocLn Sci_GetLastDocLineNumber() { return 10; }
static void Encoding_SrcWeak(int) {}
static int Encoding_Forced(int) { return CPI_NONE; }
static int Encoding_GetCurrent() { return 0; }
static bool FileReload(FileLoadFlags flags, DocPos, DocLn) { return (flags & FLF_Reload) && reloadResult; }
static bool IsFileVarLogFile() { return false; }
static void Sci_GotoPosChooseCaret(DocPos) {}
static DocPos SciCall_FindColumn(DocLn, DocPos) { return 0; }
static void Sci_SetCaretScrollDocEnd() {}
static void SetSaveDone() { ++saveDone; }
static void UpdateToolbar() {}
static void UpdateMargins(bool) {}

#include "FileLoadFailure.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
static void Reset() { newLoads = memoryBoxes = loadBoxes = installs = saveDone = 0; }

int main() {
    // An intact document keeps its file and watcher, and reports the failure.
    _HandleFailedLoad({ false, false, false, false }, L"locked.txt");
    CHECK(newLoads == 0 && loadBoxes == 1 && memoryBoxes == 0 && installs == 1);

    // A failure the size check or the unknown-extension question reported is not reported again.
    Reset();
    _HandleFailedLoad({ false, false, false, true }, L"huge.txt");
    CHECK(loadBoxes == 0 && memoryBoxes == 0 && installs == 1);
    Reset();
    _HandleFailedLoad({ true, false, false, false }, L"unknown.xyz");
    CHECK(loadBoxes == 0 && memoryBoxes == 0);

    // A read error after an accepted large-file warning is reported.
    Reset();
    _HandleFailedLoad({ false, false, false, false }, L"huge.txt");
    CHECK(loadBoxes == 1 && memoryBoxes == 0);
    Reset();
    _HandleFailedLoad({ false, true, false, false }, L"huge.txt");
    CHECK(newLoads == 0 && memoryBoxes == 1 && loadBoxes == 0);

    // A cleared document is detached from the file, whatever the failure.
    Reset();
    _HandleFailedLoad({ false, true, true, false }, L"huge.txt");
    CHECK(newLoads == 1 && memoryBoxes == 1 && loadBoxes == 0 && installs == 1);
    Reset();
    _HandleFailedLoad({ false, false, true, true }, L"huge.txt");
    CHECK(newLoads == 1 && memoryBoxes == 0 && loadBoxes == 1);

    // A Scintilla failure is reported by its kind and cleared; a recurring one is cleared without a box
    // until the report is rearmed; a warning is not a failure.
    Reset();
    sciStatus = SC_STATUS_BADALLOC;
    _ReportEditFailure();
    _ReportEditFailure();
    CHECK(memoryBoxes == 1 && sciStatus == SC_STATUS_OK);
    sciStatus = SC_STATUS_BADALLOC;
    _ReportEditFailure();
    CHECK(memoryBoxes == 1 && sciStatus == SC_STATUS_OK);
    _ReportEditFailure(true);
    sciStatus = SC_STATUS_FAILURE;
    _ReportEditFailure();
    CHECK(internalBoxes == 1 && memoryBoxes == 1 && sciStatus == SC_STATUS_OK);
    sciStatus = SC_STATUS_WARN_REGEX;
    _ReportEditFailure();
    CHECK(internalBoxes == 1 && memoryBoxes == 1 && sciStatus == SC_STATUS_WARN_REGEX);
    sciStatus = SC_STATUS_OK;

    // A failed reload keeps the document's save state.
    Reset();
    Paths.CurrentFile = L"current.txt";
    reloadResult = false;
    CHECK(!FileRevert(false) && saveDone == 0);
    reloadResult = true;
    CHECK(FileRevert(false) && saveDone == 1);
    Paths.CurrentFile.clear();
    CHECK(!FileRevert(false) && saveDone == 1);
    return failures ? 1 : 0;
}
