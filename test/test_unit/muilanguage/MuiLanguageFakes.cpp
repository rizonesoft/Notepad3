#include "MuiLanguageFakes.h"
#include "Fakes.h"

// notepad3_tests' constants: the product's names, without its suppression keys.
CONSTANTS_T const Constants = { 2, L"minipath.exe", L"grepWin.exe", L"Settings", L"Settings2", L"Window", L"Styles",
                                L"Suppressed Messages" };
WCHAR Default_PreferredLanguageLocaleName[] = L"en-US";
sectors_t<prefix_t> g_mxSBPrefix;
sectors_t<prefix_t> g_mxSBPostfix;

bool testLanguageLoad;
int iniSets;
int iniDeletes;
int infoBoxes;
int absoluteCalls;
int absoluteFailAt;
int queryCalls;
int diagnostics;

void ResetMuiLanguageFakes()
{
    testLanguageLoad = false;
    iniSets = 0;
    iniDeletes = 0;
    infoBoxes = 0;
    absoluteCalls = 0;
    absoluteFailAt = 0;
    queryCalls = 0;
    diagnostics = 0;
    Globals.hndlProcessHeap = GetProcessHeap();
    Globals.hInstance = GetModuleHandleW(nullptr);
}

// Only LoadLanguageResources may read defaults, settings and paths.
static void UnlessLoading(const char* function)
{
    if (!testLanguageLoad) { Unexpected(function); }
}

void MuiCloseNonModalDialogs(void) { UnlessLoading(__func__); }
void MuiCloseApplication(void) { Unexpected(__func__); }
LONG InfoBoxLng(UINT, LPCWSTR, UINT, ...) { UnlessLoading(__func__); ++infoBoxes; return IDOK; }

DWORD MuiAbsoluteFromAppText(std::wstring& path, bool)
{
    UnlessLoading(__func__);
    if (++absoluteCalls == absoluteFailAt) { return ERROR_PATH_NOT_FOUND; }
    path.insert(0, L"C:\\app\\");
    return ERROR_SUCCESS;
}

DWORD MuiQueryAttributesPath(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    UnlessLoading(__func__);
    ++queryCalls;
    *data = {};
    data->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    return ERROR_SUCCESS;
}

void MuiDiagLog(const wchar_t*, ...)
{
    UnlessLoading(__func__);
    ++diagnostics;
}

size_t MuiIniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR def, LPWSTR out, size_t cch)
{
    UnlessLoading(__func__);
    StringCchCopyW(out, cch, def);
    return wcslen(out);
}

bool MuiIniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++iniSets; return true; }

long MuiIniFileGetLong(LPCWSTR, LPCWSTR, LPCWSTR, long def)
{
    UnlessLoading(__func__);
    return def;
}

bool MuiIniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++iniDeletes; return true; }
