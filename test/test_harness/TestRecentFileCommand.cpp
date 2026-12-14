#include <windows.h>
#include <cassert>
#include <cstdio>
#include <string>

using FileLoadFlags = unsigned;
constexpr int IDM_FILE_RECENT = 1;
constexpr int FSF_Ask = 1;
constexpr FileLoadFlags FLF_None = 0, FLF_DontSave = 1, FLF_SkipUnicodeDetect = 2, FLF_SkipANSICPDetection = 4;
static struct { void* pFileMRU; } Globals;
static struct { bool SkipUnicodeDetection, SkipANSICodePageDetection; } Settings;
static int count = 1, dialogCalls, loads;
static bool saveResult = true, dialogResult = true;
static FileLoadFlags loadFlags;
static std::wstring selected = L"C:\\long path\\recent.txt", loaded;

static int MRU_Count(void*) { return count; }
static bool FileSave(int) { return saveResult; }
static bool FileMRUDlg(HWND, std::wstring& result) {
    ++dialogCalls;
    if (dialogResult) { result = selected; }
    return dialogResult;
}
static bool FileLoad(LPCWSTR path, FileLoadFlags flags, int, int) {
    ++loads; loaded = path ? path : L""; loadFlags = flags; return true;
}

#include "RecentFileCommand.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    count = 0;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 0 && loads == 0);
    count = 1;
    saveResult = false;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 0 && loads == 0);
    saveResult = true;
    dialogResult = false;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 1 && loads == 0);
    dialogResult = true;
    Settings.SkipUnicodeDetection = true;
    Settings.SkipANSICodePageDetection = true;
    TestRecentFileCommand(nullptr);
    CHECK(loads == 1 && loaded == selected && loadFlags == (FLF_DontSave | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection));
    return failures ? 1 : 0;
}
