#include <windows.h>
#include <shobjidl.h>
#include <strsafe.h>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>

static bool failCanonical, failRelative, failAbsolute, exists = true, queryFails, loadBitmap = true;
static int writes, deletes, logs, dialogCalls;
static bool selectFile = true;
static bool renderDirty;
static HBITMAP renderBitmap;
static std::wstring selected = L"C:\\toolbar\\a_very_long_toolbar_bitmap_name.bmp";
static std::wstring iniDefault, iniHot, iniDisabled;
static std::wstring g_tchToolbarBitmap, g_tchToolbarBitmapHot, g_tchToolbarBitmapDisabled;
static struct { bool bCanSaveIniFile = true; } Globals;
static struct { std::wstring IniFile; std::wstring ModuleDirectory; } Paths;
static struct { int ToolBarTheme = 0; } Settings;
constexpr size_t CMDLN_LENGTH_LIMIT = 8192;
constexpr size_t MIDSZ_BUFFER = 512;
constexpr size_t PATHLONG_MAX_CCH = 32768;
constexpr int IDS_MUI_FILTER_BITMAP = 1;
constexpr int IDR_MAINWNDTB = 101;
constexpr int IDR_MAINWNDTB2 = 102;
#define COUNTOF(a) (sizeof(a) / sizeof((a)[0]))

static void DiagLog(LPCWSTR, ...) { ++logs; }
static DWORD Path_CanonicalizeText(std::wstring&, LPCWSTR)
{
    if (failCanonical) { failCanonical = false; return ERROR_OUTOFMEMORY; }
    return ERROR_SUCCESS;
}
static DWORD Path_RelativeToAppText(std::wstring&, bool, bool, bool)
{
    if (failRelative) { failRelative = false; return ERROR_OUTOFMEMORY; }
    return ERROR_SUCCESS;
}
static DWORD Path_AbsoluteFromAppText(std::wstring&, bool) { if (failAbsolute) { failAbsolute = false; return ERROR_OUTOFMEMORY; } return ERROR_SUCCESS; }
static void Path_AppendText(std::wstring& path, LPCWSTR name)
{
    path += L"\\";
    path += name;
}
static DWORD Path_QueryAttributesPath(LPCWSTR, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (queryFails) { return ERROR_ACCESS_DENIED; }
    data->dwFileAttributes = exists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}
static bool IsExistingFile(DWORD attributes) { return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY); }
static LPCWSTR Path_FindFileNamePath(LPCWSTR path)
{
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? separator + 1 : path;
}
static LPCWSTR Path_FindExtensionPath(LPCWSTR path)
{
    LPCWSTR const name = Path_FindFileNamePath(path);
    LPCWSTR const dot = wcsrchr(name, L'.');
    return dot ? dot : name + wcslen(name);
}
static std::wstring_view Path_DirectoryViewText(LPCWSTR path)
{
    LPCWSTR const name = Path_FindFileNamePath(path);
    return std::wstring_view(path, name > path ? static_cast<size_t>(name - path - 1) : 0);
}
static void GetLngString(int, LPWSTR text, size_t count) { StringCchCopyW(text, count, L"Bitmap"); }
static void PrepareFilterStr(LPWSTR) {}
static bool FileOpenDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR, LPCWSTR, DWORD)
{
    if (!initial) { std::abort(); }
    ++dialogCalls;
    if (!selectFile) { return false; }
    path = selected;
    return true;
}
static void IniFileSetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR) { ++writes; }
static void IniFileDelete(LPCWSTR, LPCWSTR, LPCWSTR, bool) { ++deletes; }
static void IniSectionDelete(LPCWSTR, LPCWSTR, bool) { ++deletes; }
static HBITMAP _LoadToolbarBitmapFile(LPCWSTR) { return loadBitmap ? reinterpret_cast<HBITMAP>(1) : nullptr; }
static HANDLE TestLoadImage(HINSTANCE, LPCWSTR, UINT, int, int, UINT) { return reinterpret_cast<HANDLE>(2); }
#undef LoadImage
#define LoadImage TestLoadImage
static void IniSectionGetStringNoQuotes(LPCWSTR, LPCWSTR key, LPCWSTR, LPWSTR out, size_t count)
{
    const std::wstring& value = wcscmp(key, L"BitmapDefault") == 0 ? iniDefault :
        (wcscmp(key, L"BitmapHot") == 0 ? iniHot : iniDisabled);
    StringCchCopyW(out, count, value.c_str());
}

#include "ToolbarPaths.inc"

static int failures;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main()
{
    iniDefault = L"default-long-bitmap-setting";
    iniHot = L"hot-long-bitmap-setting";
    iniDisabled = L"disabled-long-bitmap-setting";
    LoadToolbarSettings();
    CHECK(g_tchToolbarBitmap == iniDefault && g_tchToolbarBitmapHot == iniHot && g_tchToolbarBitmapDisabled == iniDisabled);
    std::wstring previous = g_tchToolbarBitmap;

    writes = deletes = logs = 0;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(writes == 3 && deletes == 0 && Settings.ToolBarTheme == 2);
    CHECK(g_tchToolbarBitmap == selected);
    CHECK(g_tchToolbarBitmapHot == L"C:\\toolbar\\a_very_long_toolbar_bitmap_nameHot.bmp");
    CHECK(g_tchToolbarBitmapDisabled == L"C:\\toolbar\\a_very_long_toolbar_bitmap_nameDisabled.bmp");

    previous = g_tchToolbarBitmap;
    std::wstring const previousHot = g_tchToolbarBitmapHot;
    std::wstring const previousDisabled = g_tchToolbarBitmapDisabled;
    for (int failure = 0; failure < 2; ++failure) {
        writes = deletes = logs = 0;
        int const previousCalls = dialogCalls;
        Settings.ToolBarTheme = 0;
        if (failure == 0) { failRelative = true; }
        else { failCanonical = true; }
        CHECK(!SelectExternalToolBar(nullptr));
        CHECK(dialogCalls == previousCalls + 1 && writes == 0 && deletes == 0 && logs == 1 && Settings.ToolBarTheme == 0);
        CHECK(g_tchToolbarBitmap == previous && g_tchToolbarBitmapHot == previousHot && g_tchToolbarBitmapDisabled == previousDisabled);
    }
    // Without a writable INI the choice and its variants hold for the session; nothing is written.
    Globals.bCanSaveIniFile = false;
    g_tchToolbarBitmapHot = L"old-hot";
    g_tchToolbarBitmapDisabled.clear();
    writes = deletes = 0;
    CHECK(SelectExternalToolBar(nullptr) && writes == 0 && deletes == 0 && g_tchToolbarBitmap == selected);
    CHECK(g_tchToolbarBitmapHot == L"C:\\toolbar\\a_very_long_toolbar_bitmap_nameHot.bmp");
    CHECK(g_tchToolbarBitmapDisabled == L"C:\\toolbar\\a_very_long_toolbar_bitmap_nameDisabled.bmp");
    exists = false;
    CHECK(SelectExternalToolBar(nullptr) && writes == 0 && deletes == 0);
    CHECK(g_tchToolbarBitmapHot.empty() && g_tchToolbarBitmapDisabled.empty());
    exists = true;
    Globals.bCanSaveIniFile = true;
    g_tchToolbarBitmapHot = previousHot;
    g_tchToolbarBitmapDisabled = previousDisabled;
    g_tchToolbarBitmap = previous;

    selectFile = false;
    writes = deletes = 0;
    CHECK(!SelectExternalToolBar(nullptr) && writes == 0 && deletes == 0);
    CHECK(g_tchToolbarBitmap == previous && g_tchToolbarBitmapHot == previousHot && g_tchToolbarBitmapDisabled == previousDisabled);
    selectFile = true;

    std::wstring const path = L"C:\\a_long_directory\\toolbar.bmp";
    previous = g_tchToolbarBitmap;
    logs = 0;
    failRelative = true;
    CHECK(!_SetToolbarBitmapPath(g_tchToolbarBitmap, path.c_str()) && g_tchToolbarBitmap == previous && logs == 1);
    CHECK(_SetToolbarBitmapPath(g_tchToolbarBitmap, path.c_str()) && g_tchToolbarBitmap == path);
    writes = deletes = 0;
    exists = false;
    _UpdateToolbarBitmapVariant(L"C:\\a_long_directory", L"Hot.bmp", g_tchToolbarBitmapHot, L"BitmapHot");
    CHECK(g_tchToolbarBitmapHot.empty() && deletes == 1);
    exists = true;
    deletes = logs = 0;
    // A failed query is not a missing file: the variant keeps its setting.
    g_tchToolbarBitmapHot = previousHot;
    queryFails = true;
    _UpdateToolbarBitmapVariant(L"C:\\a_long_directory", L"Hot.bmp", g_tchToolbarBitmapHot, L"BitmapHot");
    CHECK(g_tchToolbarBitmapHot == previousHot && writes == 0 && deletes == 0 && logs == 1);
    queryFails = false;

    bool dirty = false;
    bool preparationFailed = false;
    g_tchToolbarBitmapDisabled = L"C:\\a_long_directory\\toolbarDisabled.bmp";
    previous = g_tchToolbarBitmapDisabled;
    failAbsolute = true;
    CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled == previous && preparationFailed && !dirty && deletes == 0);
    CHECK(_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled == previous && !preparationFailed && !dirty);
    for (bool const checkExists : { true, false }) {
        queryFails = true;
        CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", checkExists, &dirty, &preparationFailed));
        CHECK(g_tchToolbarBitmapDisabled == previous && preparationFailed && !dirty && deletes == 0);
        queryFails = false;
    }
    exists = false;
    CHECK(!_LoadConfiguredToolbarBitmap(g_tchToolbarBitmapDisabled, L"BitmapDisabled", true, &dirty, &preparationFailed));
    CHECK(g_tchToolbarBitmapDisabled.empty() && !preparationFailed && dirty && deletes == 1);

    exists = true;
    Settings.ToolBarTheme = 2;
    previous = g_tchToolbarBitmap;
    failAbsolute = true;
    deletes = 0;
    TestRenderToolbar();
    CHECK(Settings.ToolBarTheme == 2 && g_tchToolbarBitmap == previous && !renderDirty && deletes == 0);
    CHECK(renderBitmap == reinterpret_cast<HBITMAP>(2));
    loadBitmap = false;
    TestRenderToolbar();
    CHECK(Settings.ToolBarTheme == 0 && g_tchToolbarBitmap.empty() && renderDirty && deletes == 1);
    CHECK(renderBitmap == reinterpret_cast<HBITMAP>(2));
    return failures ? 1 : 0;
}
