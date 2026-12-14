#include <windows.h>
#include <shobjidl.h>
#include <string>
#include <cstdio>
#include <cwchar>
#include "..\..\src\TypeDefs.h"

static int failures, opens, saves, imports, exports, errors;
static bool dialogResult, operationResult, themesExist;
static bool maximumFilter;
static bool filterCorrect;
static int flagsSeen;
static WCHAR operationPath[32];
#define IDS_MUI_FILTER_INI 1
#define IDS_MUI_EXPORT_FAIL 2
static LPCWSTR Path_FindFileNamePath(LPCWSTR) { return L"theme.ini"; }
static void _EnsureThemesDirectory(std::wstring& directory) {
    if (themesExist) { directory = L"C:\\Themes"; }
}
static bool ExpectedInitial(LPCWSTR initial) {
    return initial && wcscmp(initial, themesExist ? L"C:\\Themes" : L"") == 0;
}
static void GetLngString(int, LPWSTR output, int size) {
    if (maximumFilter) {
        output[0] = L'X';
        output[1] = L'|';
        for (int i = 2; i < size - 1; ++i) { output[i] = L'x'; }
        output[size - 1] = L'\0';
        return;
    }
    wcscpy_s(output, size, L"INI files|*.ini|All files|*.*|");
}
static void PrepareFilterStr(LPWSTR text) {
    for (; *text; ++text) { if (*text == L'|') { *text = L'\0'; } }
}
static bool CheckFilter(LPCWSTR filter) {
    if (maximumFilter) {
        return filter[0] == L'X' && filter[1] == L'\0' &&
            wcslen(filter + 2) == EXTENSIONS_FILTER_BUFFER - 2 &&
            filter[EXTENSIONS_FILTER_BUFFER + 1] == L'\0';
    }
    static const WCHAR expected[] = L"INI files\0*.ini\0All files\0*.*\0";
    return memcmp(filter, expected, sizeof(expected)) == 0;
}
static bool FileOpenDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, int flags) {
    ++opens;
    filterCorrect = CheckFilter(filter) && wcscmp(extension, L"ini") == 0 && ExpectedInitial(initial);
    flagsSeen = flags;
    if (dialogResult) { path = L"C:\\Themes\\theme.ini"; }
    return dialogResult;
}
static bool FileSaveDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, int flags) {
    ++saves;
    filterCorrect = CheckFilter(filter) && wcscmp(extension, L"ini") == 0 && ExpectedInitial(initial);
    flagsSeen = flags;
    if (dialogResult) { path = L"C:\\Themes\\theme.ini"; }
    return dialogResult;
}
static bool Style_ImportFromFile(LPCWSTR path) {
    wcscpy_s(operationPath, path);
    ++imports;
    return operationResult;
}
static bool Style_ExportToFile(LPCWSTR path, bool) {
    wcscpy_s(operationPath, path);
    ++exports;
    return operationResult;
}
static int InfoBoxLng(UINT, LPCWSTR, int, ...) { ++errors; return 0; }
#include "ThemeDialogs.inc"

#define CHECK(expr) do { if (!(expr)) { std::printf("line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
static void Reset() {
    opens = saves = imports = exports = errors = flagsSeen = 0;
    filterCorrect = maximumFilter = false;
    dialogResult = operationResult = themesExist = true;
}
int main() {
    Reset();
    CHECK(Style_Import(nullptr));
    CHECK(opens == 1 && imports == 1 && filterCorrect);
    CHECK(wcscmp(operationPath, L"C:\\Themes\\theme.ini") == 0);
    CHECK(flagsSeen == (FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));
    Reset();
    themesExist = false;
    dialogResult = false;
    CHECK(!Style_Import(nullptr));
    CHECK(opens == 1 && imports == 0 && filterCorrect);
    Reset();
    CHECK(Style_Export(nullptr));
    CHECK(saves == 1 && exports == 1 && filterCorrect);
    CHECK(wcscmp(operationPath, L"C:\\Themes\\theme.ini") == 0);
    CHECK(flagsSeen == (FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));
    Reset();
    operationResult = false;
    CHECK(!Style_Export(nullptr));
    CHECK(saves == 1 && exports == 1 && errors == 1);
    Reset();
    maximumFilter = true;
    CHECK(Style_Import(nullptr));
    CHECK(filterCorrect);
    std::printf("Theme dialog checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
