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
struct EditFileIOStatus { bool bUnknownExt, bOutOfMemory, bTextDiscarded; };

static struct { std::wstring CurrentFile; } Paths;
static struct { bool bHugeFileLoadState; } Flags;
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
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) {
    if (error == ERROR_NOT_ENOUGH_MEMORY) { ++memoryBoxes; }
    return error;
}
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
static void Reset() { newLoads = memoryBoxes = loadBoxes = installs = saveDone = 0; Flags.bHugeFileLoadState = false; }

int main() {
    // An intact document keeps its file and watcher, and reports the failure.
    _HandleFailedLoad({ false, false, false }, L"locked.txt");
    CHECK(newLoads == 0 && loadBoxes == 1 && memoryBoxes == 0 && installs == 1);

    // After an accepted large-file warning only the out-of-memory failure is reported.
    Reset();
    Flags.bHugeFileLoadState = true;
    _HandleFailedLoad({ false, false, false }, L"huge.txt");
    CHECK(loadBoxes == 0 && memoryBoxes == 0 && installs == 1);
    Reset();
    Flags.bHugeFileLoadState = true;
    _HandleFailedLoad({ false, true, false }, L"huge.txt");
    CHECK(newLoads == 0 && memoryBoxes == 1 && loadBoxes == 0);

    // A cleared document is detached from the file, whatever the failure.
    Reset();
    Flags.bHugeFileLoadState = true;
    _HandleFailedLoad({ false, true, true }, L"huge.txt");
    CHECK(newLoads == 1 && memoryBoxes == 1 && loadBoxes == 0 && installs == 1);
    Reset();
    Flags.bHugeFileLoadState = true;
    _HandleFailedLoad({ false, false, true }, L"huge.txt");
    CHECK(newLoads == 1 && memoryBoxes == 0 && loadBoxes == 1);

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
