#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "TestSaveFileDialogFakes.h"
GLOBALS_T Globals{};
SETTINGS2_T Settings2{};

static int errors;
static DWORD reportedError;
static DWORD resolveError;
static WCHAR resolvedDirectory[512];

void DiagLog(const wchar_t*, ...) {}
DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static int _ConvertFilterStrToSpec(LPCWSTR, COMDLG_FILTERSPEC** spec) { *spec = nullptr; return 0; }
static void TestFreeMem(void*) {}
bool Style_GetFileFilterStr(LPWSTR filter, int, LPWSTR extension, int, bool save) {
    (void)save;
    filter[0] = extension[0] = L'\0';
    return true;
}
static DWORD canonicalizeError;
DWORD _CanonicalizeInitialDir(LPCWSTR initialDir, std::wstring& directory, bool writable) {
    if (!writable) { std::abort(); }
    StringCchCopyW(resolvedDirectory, ARRAYSIZE(resolvedDirectory), initialDir);
    if (canonicalizeError) { return canonicalizeError; }
    directory = *initialDir ? initialDir : L"C:\\fallback";
    return ERROR_SUCCESS;
}
DWORD _ResolveOpenInitialDir(LPCWSTR initialDir, std::wstring& directory) {
    StringCchCopyW(resolvedDirectory, ARRAYSIZE(resolvedDirectory), initialDir);
    if (resolveError) { return resolveError; }
    directory = *initialDir ? initialDir : L"C:\\fallback";
    return ERROR_SUCCESS;
}

#define CoCreateInstance TestCoCreateInstance
#define SHCreateItemFromParsingName TestCreateItem
#define FreeMem TestFreeMem
#include "SaveFileDialog.inc"
#undef CoCreateInstance
#undef SHCreateItemFromParsingName
#undef FreeMem

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    InstallFileDialogFakes();
    showMode = 0;
    errors = 0;
    std::wstring appPath = L"file.txt";
    CHECK(SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == expectedPath && wcscmp(resolvedDirectory, L"C:\\initial") == 0);
    CHECK(wcscmp(initialDirectory, L"C:\\initial") == 0);
    appPath = L"file.txt";
    CHECK(SaveFileDlg(nullptr, appPath, L""));
    CHECK(appPath == expectedPath && resolvedDirectory[0] == L'\0');
    CHECK(wcscmp(initialDirectory, L"C:\\fallback") == 0);
    appPath = L"file.txt";
    showMode = 1;
    CHECK(!SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == L"file.txt" && errors == 0);
    showMode = 0;
    int const savesBefore = dialogReleases;
    canonicalizeError = ERROR_OUTOFMEMORY;
    CHECK(!SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == L"file.txt" && errors == 1 && reportedError == ERROR_OUTOFMEMORY && dialogReleases == savesBefore);
    canonicalizeError = ERROR_SUCCESS;

    showMode = 0;
    errors = 0;
    std::wstring openPath = L"file.txt";
    CHECK(OpenFileDlg(nullptr, openPath, L"C:\\directory"));
    CHECK(openPath == expectedPath && wcscmp(resolvedDirectory, L"C:\\directory") == 0);
    CHECK(wcscmp(capturedFile, L"file.txt") == 0 && wcscmp(initialDirectory, L"C:\\directory") == 0);
    openPath.clear();
    capturedFile[0] = L'\0';
    CHECK(OpenFileDlg(nullptr, openPath, L""));
    CHECK(openPath == expectedPath && resolvedDirectory[0] == L'\0' && capturedFile[0] == L'\0');
    CHECK(wcscmp(initialDirectory, L"C:\\fallback") == 0);
    openPath = L"file.txt";
    showMode = 1;
    CHECK(!OpenFileDlg(nullptr, openPath, L"C:\\directory"));
    CHECK(openPath == L"file.txt" && errors == 0);
    showMode = 0;
    int const previousShows = openShows;
    resolveError = ERROR_INSUFFICIENT_BUFFER;
    CHECK(!OpenFileDlg(nullptr, openPath, L""));
    CHECK(openPath == L"file.txt" && openShows == previousShows);
    CHECK(errors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    resolveError = ERROR_SUCCESS;
    for (bool save : { false, true }) {
        std::wstring empty;
        capturedFile[0] = L'\0';
        int const previousDialogs = dialogReleases;
        int const previousItems = itemReleases;
        showMode = 0;
        CHECK(save ? FileSaveDlg(nullptr, empty, L"C:\\initial", nullptr, nullptr, 0)
                   : FileOpenDlg(nullptr, empty, L"C:\\initial", nullptr, nullptr, 0));
        CHECK(empty == expectedPath && capturedFile[0] == L'\0');
        CHECK(dialogReleases == previousDialogs + 1 && itemReleases == previousItems + 2);
        std::wstring selected = L"C:\\old\\file.txt";
        errors = 0;
        showMode = 0;
        bool const accepted = save ? FileSaveDlg(nullptr, selected, L"C:\\initial", nullptr, nullptr, 0)
                                   : FileOpenDlg(nullptr, selected, L"C:\\initial", nullptr, nullptr, 0);
        CHECK(accepted && selected == expectedPath && errors == 0);
        CHECK(wcscmp(capturedFile, L"file.txt") == 0 && wcscmp(initialDirectory, L"C:\\initial") == 0);
        showMode = 0;
        int const showsBefore = openShows;
        CHECK(!(save ? FileSaveDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)
                     : FileOpenDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)));
        CHECK(selected == expectedPath && errors == 0 && openShows == showsBefore);
        CHECK(dialogReleases == previousDialogs + 2);
        showMode = 1;
        CHECK(!(save ? FileSaveDlg(nullptr, selected, L"", nullptr, nullptr, 0)
                     : FileOpenDlg(nullptr, selected, L"", nullptr, nullptr, 0)));
        CHECK(selected == expectedPath && errors == 0);
        for (showMode = 3; showMode <= 5; ++showMode) {
            CHECK(!(save ? FileSaveDlg(nullptr, selected, L"", nullptr, nullptr, 0)
                         : FileOpenDlg(nullptr, selected, L"", nullptr, nullptr, 0)));
            CHECK(selected == expectedPath && errors == showMode - 2);
            CHECK(reportedError == static_cast<DWORD>(showMode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
        }
    }
    if (failures) { return 1; }
    std::puts("File dialog checks passed");
    return 0;
}
