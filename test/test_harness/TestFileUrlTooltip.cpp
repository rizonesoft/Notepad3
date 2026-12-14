#include <windows.h>
#include <shlwapi.h>
#include <wininet.h>
#include <algorithm>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};

static int diagnostics;
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static WCHAR checkedPath[PATHLONG_MAX_CCH];
static char lastTip[512];
static size_t lastHighlight;
static int classification;
static DWORD TestFileAttributes(LPCWSTR path) {
    StringCchCopyW(checkedPath, COUNTOF(checkedPath), path);
    return classification == 1 ? FILE_ATTRIBUTE_NORMAL : classification == 2 ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
}
#define Path_GetFileAttributesPath TestFileAttributes
[[maybe_unused]] static void GetLngStringW2MB(int id, char* output, int capacity) {
    StringCchPrintfA(output, capacity, "%d", id);
}
#define IDS_MUI_URL_FILE_EXISTS 1
#define IDS_MUI_URL_DIR_EXISTS 2
#define IDS_MUI_URL_PATH_NOT_FOUND 3
#define IDS_MUI_URL_OPEN_FILE 4
static constexpr UINT Encoding_SciCP = CP_UTF8;
static bool failUrlConversion;
static bool unterminatedUrlResult;
static int failTextConversionAt;
static int TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH text, int length, LPWSTR output, int capacity) {
    if (failTextConversionAt && --failTextConversionAt == 0) { return 0; }
    return MultiByteToWideChar(codePage, flags, text, length, output, capacity);
}
#define MultiByteToWideChar TestMultiByteToWideChar
static HRESULT TestPathCreateFromUrl(LPCWSTR url, LPWSTR path, DWORD* length, DWORD flags) {
    if (unterminatedUrlResult) {
        std::fill_n(path, *length, L'x');
        return S_OK;
    }
    return failUrlConversion ? E_FAIL : PathCreateFromUrlW(url, path, length, flags);
}
#define PathCreateFromUrlW TestPathCreateFromUrl

#include "FileUrlTooltip.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.WorkingDirectory = L"C:\\startup";
    classification = 1;
    TestFileUrl("file:///C:/test%20file.txt:42");
    CHECK(wcscmp(checkedPath, L"C:\\test file.txt") == 0);
    CHECK(strcmp(lastTip, "14") == 0 && lastHighlight == 1);
    classification = 2;
    TestFileUrl("file:///C:/folder");
    CHECK(wcscmp(checkedPath, L"C:\\folder") == 0);
    CHECK(strcmp(lastTip, "24") == 0 && lastHighlight == 1);
    classification = 0;
    TestFileUrl("file:///C:/missing");
    CHECK(wcscmp(checkedPath, L"C:\\missing") == 0);
    CHECK(strcmp(lastTip, "3") == 0 && lastHighlight == 0);
    failUrlConversion = true;
    TestFileUrl("file:///C:/fallback.txt:42");
    CHECK(wcscmp(checkedPath, L"C:\\startup\\file://\\C:\\fallback.txt") == 0);
    failUrlConversion = false;
    char const* const url = "file:///C:/a-long-tooltip-path.txt";
    std::wstring path;
    unterminatedUrlResult = true;
    CHECK(_PrepareFileUrlTooltip(url, strlen(url), path) == ERROR_INVALID_DATA && path.empty());
    unterminatedUrlResult = false;
    CHECK(_PrepareFileUrlTooltip(nullptr, 1, path) == ERROR_INVALID_DATA && path.empty());
    CHECK(_PrepareFileUrlTooltip(url, 0, path) == ERROR_INVALID_DATA && path.empty());
#if defined(_WIN64)
    CHECK(_PrepareFileUrlTooltip(url, (DocPos)INT_MAX + 1, path) == ERROR_INVALID_DATA && path.empty());
#endif
    for (int failure = 1; failure <= 2; ++failure) {
        failTextConversionAt = failure;
        CHECK(_PrepareFileUrlTooltip(url, strlen(url), path) == ERROR_INVALID_DATA && !failTextConversionAt && path.empty());
    }
    std::string boundaryUrl = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH - 11, 'a');
    CHECK(boundaryUrl.size() == INTERNET_MAX_URL_LENGTH);
    CHECK(_PrepareFileUrlTooltip(boundaryUrl.data(), (DocPos)boundaryUrl.size(), path) == ERROR_SUCCESS && !path.empty());
    path.clear();
    std::string longUrl = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH, 'a');
    failUrlConversion = true;
    CHECK(_PrepareFileUrlTooltip(longUrl.data(), (DocPos)longUrl.size(), path) == ERROR_SUCCESS && !path.empty());
    CHECK(path.size() > INTERNET_MAX_URL_LENGTH);
    path.clear();
    failUrlConversion = false;
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    char* const pages = static_cast<char*>(VirtualAlloc(nullptr, info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    CHECK(pages != nullptr);
    if (pages) {
        DWORD oldProtect = 0;
        CHECK(VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &oldProtect));
        char* const edge = pages + info.dwPageSize - 5;
        memcpy(edge, "FiLe:", 5);
        CHECK(_IsFileUrlForTooltip(edge, 5));
        CHECK(!_IsFileUrlForTooltip(edge + 1, 4));
        CHECK(!_IsFileUrlForTooltip(nullptr, 5));
        CHECK(VirtualFree(pages, 0, MEM_RELEASE));
    }
    std::printf("File URL tooltip characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
