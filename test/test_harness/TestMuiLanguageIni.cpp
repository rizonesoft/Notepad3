#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <cstdlib>
#include "Config\Config.h"

int iniSets = 0;
int iniDeletes = 0;
sectors_t<prefix_t> g_mxSBPrefix;
sectors_t<prefix_t> g_mxSBPostfix;

[[noreturn]] static void Unexpected(const char* name)
{
    std::fprintf(stderr, "Unexpected application stub: %s\n", name);
    std::abort();
}

bool testLanguageLoad = false; // LoadLanguageResources may read defaults
int absoluteCalls = 0;
int absoluteFailAt = 0; // fails that call, counted from 1
int queryCalls = 0;
int diagnostics = 0;
DWORD Path_AbsoluteFromAppText(std::wstring& path, bool)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    if (++absoluteCalls == absoluteFailAt) { return ERROR_PATH_NOT_FOUND; }
    path.insert(0, L"C:\\app\\");
    return ERROR_SUCCESS;
}
DWORD Path_QueryAttributesPath(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    ++queryCalls;
    *data = {};
    data->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    return ERROR_SUCCESS;
}
void DiagLog(const wchar_t*, ...)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    ++diagnostics;
}
size_t IniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR def, LPWSTR out, size_t cch)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    StringCchCopyW(out, cch, def);
    return wcslen(out);
}
bool IniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++iniSets; return true; }
long IniFileGetLong(LPCWSTR, LPCWSTR, LPCWSTR, long def)
{
    if (!testLanguageLoad) { Unexpected(__func__); }
    return def;
}
bool IniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++iniDeletes; return true; }
