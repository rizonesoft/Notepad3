#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <string>

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static struct { std::wstring OpenWithDir; std::wstring FavoritesDir; } Settings = { L"open", L"favorites" };
static struct { bool NoFadeHidden; } Flags = { false };
static bool initResult;
static int fillResult;
static int iconCalls;
static int endCalls;
static DWORD reportedError;
static LPCWSTR reportedContext;
static DWORD browseError;

#define DL_ALLOBJECTS 224
#define DS_NAME 0
#define EndDialog TestEndDialog

static bool DirList_Init(HWND, LPCWSTR) { SetLastError(ERROR_ACCESS_DENIED); return initResult; }
static std::wstring filledDirectory;
static int DirList_Fill(HWND, LPCWSTR directory, DWORD, LPCWSTR, bool, bool, int, bool) {
    filledDirectory = directory;
    return fillResult;
}
static void DirList_StartIconThread(HWND) { ++iconCalls; }
static BOOL TestEndDialog(HWND, INT_PTR result) { CHECK(result == IDCANCEL); ++endCalls; return TRUE; }
static void InfoBoxLastError(LPCWSTR context, DWORD error) { reportedContext = context; reportedError = error; }
static DWORD Path_BrowseDirectoryText(HWND, LPCWSTR, std::wstring& directory) {
    if (browseError == ERROR_SUCCESS) { directory = L"selected"; }
    return browseError;
}
#include "BrowseDirectorySetting.inc"
struct DLITEM;
using LPDLITEM = DLITEM*;
#include "DirListDialog.inc"

static INT_PTR Init(HWND hwnd, DirListDialog* data) {
#include "DirListInit.inc"
    return FALSE;
}

static INT_PTR Browse(HWND hwnd, DirListDialog* data) {
#include "DirListBrowse.inc"
    return FALSE;
}

static void Reset()
{
    iconCalls = endCalls = 0;
    reportedError = 0;
    reportedContext = nullptr;
}

int main()
{
    std::wstring directory = L"previous";
    Reset(); browseError = ERROR_CANCELLED;
    CHECK(!_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"previous" && !reportedContext);
    Reset(); browseError = ERROR_OUTOFMEMORY;
    CHECK(!_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"previous" && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"test") == 0);
    Reset(); browseError = ERROR_SUCCESS;
    CHECK(_BrowseDirectorySetting(nullptr, L"title", directory, L"test"));
    CHECK(directory == L"selected" && !reportedContext);

    for (int favorite = 0; favorite != 2; ++favorite) {
        LPCWSTR context = favorite ? L"FavoritesDlg" : L"OpenWithDlg";
        std::wstring* const setting = favorite ? &Settings.FavoritesDir : &Settings.OpenWithDir;
        DirListDialog dialog = { nullptr, setting, nullptr, nullptr, 0, 0, 0, 0, context, nullptr };

        Reset(); initResult = false; fillResult = 0;
        CHECK(Init(nullptr, &dialog) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0 && reportedError == ERROR_ACCESS_DENIED);
        CHECK(reportedContext && wcscmp(reportedContext, context) == 0);

        Reset(); initResult = true; fillResult = -1;
        CHECK(Init(nullptr, &dialog) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0);
        Reset();
        CHECK(Browse(nullptr, &dialog) == TRUE);
        CHECK(endCalls == 1 && iconCalls == 0);

        Reset(); fillResult = 0; filledDirectory.clear();
        CHECK(Init(nullptr, &dialog) == FALSE);
        CHECK(endCalls == 0 && iconCalls == 1 && filledDirectory == *setting);
        Reset(); filledDirectory.clear();
        CHECK(Browse(nullptr, &dialog) == FALSE);
        CHECK(endCalls == 0 && iconCalls == 1 && filledDirectory == *setting);
    }
    if (failures) return 1;
    puts("Directory-list dialog branch tests passed.");
    return 0;
}
