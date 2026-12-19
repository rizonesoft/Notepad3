#include "MiniPathFakes.h"
#include <catch_amalgamated.hpp>
#include <cstdlib>
#include <cwctype>
#include <filesystem>

// ---- MiniPath globals and the functions of units the suite does not compile ----

HINSTANCE g_hInstance = nullptr;
HMODULE g_hLngResContainer = nullptr;
WCHAR g_UsedLngLocaleName[LOCALE_NAME_MAX_LENGTH] = L"";
std::wstring g_wchIniFile;
std::wstring g_wchIniFile2;
std::wstring g_wchNP3IniFile;
SETTINGS_T Settings;
SETTINGS_T Defaults;
SETTINGS2_T Settings2;
int flagNoReuseWindow = 0;
int flagPortableMyDocs = 0;
int flagNoFadeHidden = 0;
int flagToolbarLook = 0;
int flagPosParam = 0;
HWND hwndMain = nullptr;
std::wstring lpFilterArg;

int messageBoxes;

int DirList_GetItem(HWND, int, LPDLITEM) { return -1; }
LANGID GetLangIdByLocaleName(LPCWSTR) { return 0; }
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer)
{
    if (cchBuffer > 0) { *pszPrefLocaleName_out = L'\0'; }
    return false;
}
DWORD MsgBoxLastError(LPCWSTR, DWORD) { ++messageBoxes; return 0; }

// ---- Folders ----

std::wstring testBase;
std::wstring documentsDir;
std::wstring appDataDir;
std::wstring profileDir;
std::wstring desktopDir;
std::wstring favoritesDir;
std::wstring programsDir;
std::wstring modulePath;
std::wstring appDir;
int writeFailures;
int resizeFailures;

namespace {

void SetKnownFolders()
{
    documentsDir = testBase + L"\\docs";
    appDataDir = testBase + L"\\appdata";
    profileDir = testBase + L"\\home";
    desktopDir = testBase + L"\\desktop";
    favoritesDir = testBase + L"\\favorites";
    programsDir = std::wstring(1, testBase[0] == L'W' ? L'V' : L'W') + L":\\Program Files";
}

// Runs before Catch2's main: the folders, MPTEST_DIR and COM for the shell links.
const bool initialized = [] {
    WCHAR exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    PathRemoveFileSpecW(exe);
    // A folder per process: ctest runs test cases in parallel.
    testBase = std::wstring(exe) + L"\\mp\\" + std::to_wstring(GetCurrentProcessId());
    testBase[0] = static_cast<wchar_t>(std::towupper(testBase[0]));
    SetKnownFolders();
    SHCreateDirectoryExW(nullptr, testBase.c_str(), nullptr);
    std::atexit([] {
        std::error_code error;
        std::filesystem::remove_all(testBase, error);
    });
    SetEnvironmentVariableW(L"MPTEST_DIR", (testBase + L"\\env").c_str());
    return SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
}();

}

void ResetFakes()
{
    REQUIRE(initialized);
    writeFailures = 0;
    resizeFailures = 0;
    SetKnownFolders();
    ResetIniFileCache();
    g_wchIniFile.clear();
    g_wchIniFile2.clear();
    g_wchNP3IniFile.clear();
    Settings = SETTINGS_T{};
    Defaults = SETTINGS_T{};
    SetApp(testBase + L"\\app");
}

// ---- Fakes for MiniPathFaults.h ----

DWORD WINAPI TestMpGetModuleFileNameW(HMODULE, LPWSTR buffer, DWORD cch)
{
    if (modulePath.size() >= cch) { return 0; }
    StringCchCopyW(buffer, cch, modulePath.c_str());
    return static_cast<DWORD>(modulePath.size());
}

BOOL WINAPI TestMpWriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped)
{
    if (writeFailures > 0) {
        --writeFailures;
        WriteFile(file, buffer, size / 2, written, overlapped);
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    return WriteFile(file, buffer, size, written, overlapped);
}

BOOL WINAPI TestMpSetEndOfFile(HANDLE file)
{
    if (resizeFailures > 0) {
        --resizeFailures;
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    return SetEndOfFile(file);
}

HRESULT WINAPI TestMpGetKnownFolderPath(REFKNOWNFOLDERID id, DWORD, HANDLE, PWSTR* path)
{
    *path = nullptr;
    std::wstring const* value = nullptr;
    if (id == FOLDERID_Documents) { value = &documentsDir; }
    else if (id == FOLDERID_RoamingAppData) { value = &appDataDir; }
    else if (id == FOLDERID_Profile) { value = &profileDir; }
    else if (id == FOLDERID_Desktop) { value = &desktopDir; }
    else if (id == FOLDERID_Favorites) { value = &favoritesDir; }
    else if (id == FOLDERID_ProgramFiles || id == FOLDERID_ProgramFilesX86) { value = &programsDir; }
    if (!value || value->empty()) { return E_FAIL; }
    size_t const bytes = (value->size() + 1) * sizeof(wchar_t);
    *path = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
    if (!*path) { return E_OUTOFMEMORY; }
    CopyMemory(*path, value->c_str(), bytes);
    return S_OK;
}

// ---- Helpers ----

void SetApp(const std::wstring& dir, LPCWSTR exeName)
{
    appDir = dir;
    modulePath = dir + L"\\" + exeName;
    Path_ReleaseCaches();
    MakeDir(dir);
}

void MakeDir(const std::wstring& dir) { SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); }

std::wstring FreshDir(const std::wstring& name)
{
    std::wstring const dir = testBase + L"\\" + name;
    std::error_code error;
    std::filesystem::remove_all(dir, error);
    MakeDir(dir);
    return dir;
}

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

void WriteText(const std::wstring& path, const char* text)
{
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(file != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
    CloseHandle(file);
}

std::string ReadText(const std::wstring& path)
{
    std::string text;
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { return text; }
    char buffer[4096];
    DWORD read = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read) { text.append(buffer, read); }
    CloseHandle(file);
    return text;
}

std::wstring IniGet(const std::wstring& file, LPCWSTR section, LPCWSTR key)
{
    std::wstring value;
    IniFileGetString(file.c_str(), section, key, L"<none>", value);
    return value;
}

void LoadFrom(const std::wstring& ini, const std::wstring& np3Ini)
{
    g_wchIniFile = ini;
    g_wchNP3IniFile = np3Ini;
    Settings = SETTINGS_T{};
    Defaults = SETTINGS_T{};
    InitDefaultSettings();
    LoadSettings();
}
