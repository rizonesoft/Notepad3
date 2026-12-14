#include <windows.h>
#include <wininet.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
CONSTANTS_T const Constants{};

static WCHAR const s_wchWndClass[] = L"Notepad3Test";
static std::wstring nestedPath;
static bool triggerNested;
static bool nestedFound;
static HWND nestedWindow;
static bool failFirstWindow;
static int errors;
static DWORD lastError;
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; lastError = error; return error; }
static HWND const firstWindow = reinterpret_cast<HWND>(1);
static HWND const secondWindow = reinterpret_cast<HWND>(2);
static LPCWSTR firstWindowPath = L"C:\\lookup\\inner.txt";
static LPCWSTR secondWindowPath = L"C:\\lookup\\outer.txt";
#define IDC_FILENAME 123

static int TestGetClassName(HWND, LPWSTR output, int capacity)
{
    return SUCCEEDED(StringCchCopyW(output, capacity, s_wchWndClass)) ? 12 : 0;
}
static HWND TestGetDlgItem(HWND hwnd, int) { return hwnd; }
static LRESULT TestSendMessageTimeout(HWND hwnd, UINT, WPARAM capacity, LPARAM buffer, UINT, UINT, PDWORD_PTR result);
static BOOL TestEnumWindows(WNDENUMPROC callback, LPARAM context)
{
    if (!callback(firstWindow, context)) return FALSE;
    return callback(secondWindow, context);
}
#undef GetClassName
#undef GetDlgItem
#undef SendMessageTimeout
#undef EnumWindows
#define GetClassName TestGetClassName
#define GetDlgItem TestGetDlgItem
#define SendMessageTimeout TestSendMessageTimeout
#define EnumWindows TestEnumWindows

#include "InstanceLookup.inc"

static LRESULT TestSendMessageTimeout(HWND hwnd, UINT, WPARAM capacity, LPARAM buffer, UINT, UINT, PDWORD_PTR result)
{
    if (triggerNested) {
        triggerNested = false;
        nestedFound = FindOtherInstance(&nestedWindow, nestedPath.c_str()) == InstanceLookupResult::Found;
    }
    if (hwnd == firstWindow && failFirstWindow) return 0;
    LPCWSTR const path = hwnd == firstWindow ? firstWindowPath : secondWindowPath;
    StringCchCopyW(reinterpret_cast<LPWSTR>(buffer), capacity, path);
    *result = wcslen(reinterpret_cast<LPCWSTR>(buffer));
    return 1;
}

static int registeredSnapshots, openedDrops, launchedDrops, focusedWindows;
struct DropEntry { std::wstring eff; std::wstring orig; bool snapshot = false; };
static bool _RegisterDropForDispatch(LPCWSTR, bool) { ++registeredSnapshots; return true; }
static LRESULT _OnDropOneFile(HWND, LPCWSTR, WININFO*) { ++openedDrops; return 0; }
static BOOL TestSetForegroundWindow(HWND) { ++focusedWindows; return TRUE; }
static LONG InfoBoxLng(UINT, LPCWSTR, UINT, ...) { return 0; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return {}; }
static bool DialogNewWindow(HWND, bool, LPCWSTR, WININFO*) { ++launchedDrops; return true; }
#undef SetForegroundWindow
#define SetForegroundWindow TestSetForegroundWindow
#ifndef IDS_MUI_DROP_CAP_EXCEEDED
#define IDS_MUI_DROP_CAP_EXCEEDED 1
#endif
#include "InstanceCallers.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.WorkingDirectory = L"C:\\lookup";
    nestedPath = L"C:\\lookup\\inner.txt";
    std::wstring const outerPath = L"C:\\lookup\\outer.txt";
    std::wstring const missingPath = L"C:\\lookup\\missing.txt";
    HWND found = nullptr;
    CHECK(FindOtherInstance(&found, outerPath.c_str()) == InstanceLookupResult::Found && found == secondWindow);
    CHECK(FindOtherInstance(&found, missingPath.c_str()) == InstanceLookupResult::NotFound && !found);
    CHECK(FindOtherInstance(&found, L"") == InstanceLookupResult::NotFound && !found);
    CHECK(FindOtherInstance(&found, L"C:\\LOOKUP\\OUTER.TXT") == InstanceLookupResult::Found && found == secondWindow);
    LPCWSTR const dottedPath = L"C:\\lookup\\folder\\..\\outer.txt";
    CHECK(Path_StrgComparePathText(dottedPath, outerPath.c_str(), Paths.WorkingDirectory.c_str(), true, false) == 0);
    CHECK(FindOtherInstance(&found, dottedPath) == InstanceLookupResult::Found && found == secondWindow);
    WCHAR tempDirectory[MAX_PATH];
    WCHAR tempFile[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, tempDirectory) && GetTempFileNameW(tempDirectory, L"np3", 0, tempFile));
    std::wstring const linkFile = std::wstring(tempFile) + L".link";
    CHECK(CreateHardLinkW(linkFile.c_str(), tempFile, nullptr));
    secondWindowPath = linkFile.c_str(); // another instance holds the file under a hard link
    CHECK(FindOtherInstance(&found, tempFile) == InstanceLookupResult::Found && found == secondWindow);
    DeleteFileW(linkFile.c_str());
    DeleteFileW(tempFile);
    secondWindowPath = outerPath.c_str();
    failFirstWindow = true;
    CHECK(FindOtherInstance(&found, outerPath.c_str()) == InstanceLookupResult::Found && found == secondWindow);
    failFirstWindow = false;
    triggerNested = true;
    CHECK(FindOtherInstance(&found, outerPath.c_str()) == InstanceLookupResult::Found);
    CHECK(nestedFound && nestedWindow == firstWindow && found == secondWindow);

    std::wstring boundary = L"C:\\lookup\\";
    boundary.resize(INTERNET_MAX_URL_LENGTH - 1, L'x');
    std::wstring longer = boundary + L"x";
    secondWindowPath = boundary.c_str();
    CHECK(FindOtherInstance(&found, boundary.c_str()) == InstanceLookupResult::Found && found == secondWindow);
    secondWindowPath = longer.c_str();
    CHECK(FindOtherInstance(&found, boundary.c_str()) == InstanceLookupResult::NotFound && !found);
    CHECK(FindOtherInstance(&found, longer.c_str()) == InstanceLookupResult::Found && found == secondWindow);
    std::wstring maxPath = L"C:\\lookup\\";
    maxPath.resize(PATHLONG_MAX_CCH - 1, L'x');
    std::wstring tooLong = maxPath + L"x";
    secondWindowPath = maxPath.c_str();
    CHECK(FindOtherInstance(&found, maxPath.c_str()) == InstanceLookupResult::Found && found == secondWindow);
    secondWindowPath = tooLong.c_str();
    int const beforeOversized = errors;
    CHECK(FindOtherInstance(&found, maxPath.c_str()) == InstanceLookupResult::Failed && !found);
    CHECK(errors == beforeOversized + 1 && lastError == ERROR_INSUFFICIENT_BUFFER);
    firstWindowPath = tooLong.c_str();
    secondWindowPath = L"C:\\lookup\\outer.txt";
    CHECK(FindOtherInstance(&found, outerPath.c_str()) == InstanceLookupResult::Failed && !found);
    CHECK(errors == beforeOversized + 2 && lastError == ERROR_INSUFFICIENT_BUFFER);
    firstWindowPath = L"C:\\lookup\\inner.txt";
    secondWindowPath = L"C:\\lookup\\outer.txt";

    firstWindowPath = tooLong.c_str();
    CHECK(!TestLoadLookup(outerPath.c_str()));
    CHECK(TestStartupLookup(outerPath.c_str()));
    firstWindowPath = L"C:\\lookup\\inner.txt";
    Flags.bSingleFileInstance = true;
    DropEntry entry{ outerPath, outerPath };
    TestDropLookup(entry, false);
    CHECK(focusedWindows == 1 && registeredSnapshots == 1 && openedDrops == 0 && launchedDrops == 0);
    entry.orig = missingPath;
    TestDropLookup(entry, false);
    CHECK(openedDrops == 1 && registeredSnapshots == 2 && launchedDrops == 0);
    TestDropLookup(entry, true);
    CHECK(launchedDrops == 1);
    std::printf("Instance lookup checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
