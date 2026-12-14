#include <windows.h>
#include <strsafe.h>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Exercise the production directory-selection functions with an in-memory path layer.
constexpr size_t PATHLONG_MAX_CCH = 32768;
constexpr size_t MAX_PATH_EXPLICIT = MAX_PATH;
struct {
    std::wstring CurrentFile;
    std::wstring WorkingDirectory;
    std::wstring ModuleDirectory;
} Paths;
struct {
    std::wstring DefaultDirectoryOverride;
    bool SaveRecentFiles;
} Settings;
struct { std::wstring DefaultDirectory; } Settings2;
struct { std::vector<std::wstring>* pFileMRU; } Globals;
static int FOLDERID_Documents;
static std::vector<std::wstring> directories;

static std::wstring_view Path_DirectoryViewText(LPCWSTR path) {
    std::wstring_view view(path);
    size_t const slash = view.find_last_of(L'\\');
    if (slash != std::wstring_view::npos) { view = view.substr(0, slash + 1); }
    while (!view.empty() && view.back() == L'\\') { view.remove_suffix(1); }
    return view;
}
static bool Path_IsRelativePath(LPCWSTR path) {
    return std::filesystem::path(path).is_relative();
}
static DWORD Path_CanonicalizeText(std::wstring& path, LPCWSTR base) {
    if (Path_IsRelativePath(path.c_str())) {
        path = (std::filesystem::path(base) / path).wstring();
    }
    path = std::filesystem::path(path).lexically_normal().wstring();
    return ERROR_SUCCESS;
}
static std::wstring_view Path_UnQuoteSpacesView(std::wstring_view path) {
    while (!path.empty() && (path.front() == L'"' || path.front() == L' ')) { path.remove_prefix(1); }
    while (!path.empty() && (path.back() == L'"' || path.back() == L' ')) { path.remove_suffix(1); }
    return path;
}
static DWORD Path_AbsoluteFromAppText(std::wstring& path, bool) {
    return Path_CanonicalizeText(path, Paths.ModuleDirectory.c_str());
}
static DWORD Path_GetFileAttributesPath(LPCWSTR path) {
    for (const auto& dir : directories) {
        if (dir == path) { return FILE_ATTRIBUTE_DIRECTORY; }
    }
    return INVALID_FILE_ATTRIBUTES;
}
static std::wstring failQueryPath;
static DWORD failQueryError;
static DWORD Path_QueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (failQueryPath == path) { return failQueryError; }
    data->dwFileAttributes = Path_GetFileAttributesPath(path);
    return ERROR_SUCCESS;
}
static bool IsExistingFile(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}
static bool IsExistingDirectory(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}
static bool Path_IsDirectoryWritablePath(LPCWSTR path) { return IsExistingDirectory(Path_GetFileAttributesPath(path)); }
static DWORD Path_GetKnownFolderText(const int&, std::wstring& output) { output = L"C:\\Documents"; return ERROR_SUCCESS; }
static int MRU_Count(std::vector<std::wstring>* mru) { return static_cast<int>(mru->size()); }
static std::wstring MRU_Enum(std::vector<std::wstring>* mru, int index) {
    return mru->at(index);
}

#include "OpenDialogDirectory.inc"

int wmain() {
    std::wstring output;
    std::vector<std::wstring> mru;
    Paths = { L"", L"C:\\Working", L"C:\\App" };
    Settings = { L"", true };
    Settings2 = { L"" };
    Globals = { &mru };
    directories = { L"C:\\Working", L"C:\\Recent", L"C:\\Current",
                    L"C:\\Override", L"C:\\Default", L"C:\\Explicit", L"C:\\App\\Recent", L"C:\\" };
    int failures = 0;
    const auto check = [&](const char* name, LPCWSTR expected, bool open = true, LPCWSTR initial = L"") {
        DWORD const error = open ? _ResolveOpenInitialDir(initial, output) : _CanonicalizeInitialDir(initial, output, true);
        if (error != ERROR_SUCCESS || output != expected) {
            std::cerr << "FAIL: " << name << '\n';
            ++failures;
        }
        output.clear();
    };
    const auto checkError = [&](const char* name, DWORD expected) {
        if (_ResolveOpenInitialDir(L"", output) != expected || !output.empty()) {
            std::cerr << "FAIL: " << name << '\n';
            ++failures;
        }
        output.clear();
    };
    check("empty history", L"C:\\Working");
    mru = { L"C:\\Recent\\deleted.txt" };
    check("existing parent of missing recent file", L"C:\\Recent");
    mru = { L"C:\\file.txt" };
    check("drive root is preserved", L"C:\\");
    mru = { L"" };
    check("empty history entry", L"C:\\Working");
    mru = { L"C:\\Recent\\deleted.txt" };
    Settings.SaveRecentFiles = false;
    check("history disabled", L"C:\\Working");
    Settings.SaveRecentFiles = true;
    check("save does not use history", L"C:\\Working", false);
    mru = { L"C:\\Missing\\file.txt", L"C:\\Recent\\older.txt" };
    check("missing newest directory skips older entries", L"C:\\Working");
    Paths.WorkingDirectory = L"Recent";
    check("relative working directory uses shared fallback", L"C:\\App\\Recent");
    Paths.WorkingDirectory = L"C:\\Working";
    mru = { L"\"Recent\\file.txt\"" };
    check("quoted relative history", L"C:\\App\\Recent");
    check("relative explicit directory is app-relative", L"C:\\App\\Recent", true, L"Recent");
    Settings2.DefaultDirectory = L"C:\\Default";
    check("configured default precedes history", L"C:\\Default");
    Settings.DefaultDirectoryOverride = L"C:\\Override";
    check("menu default precedes configured default", L"C:\\Override");
    Paths.CurrentFile = L"C:\\Current\\file.txt";
    check("current file precedes defaults", L"C:\\Current");
    check("explicit directory precedes current file", L"C:\\Explicit", true, L"C:\\Explicit");
    Paths.CurrentFile.clear();
    Settings.DefaultDirectoryOverride.clear();
    Settings2.DefaultDirectory.clear();
    mru = { L"C:\\Recent\\" + std::wstring(PATHLONG_MAX_CCH - 10, L'x') };
    check("maximum-length history entry", L"C:\\Recent");
    mru[0].push_back(L'x');
    checkError("oversized history entry", ERROR_INSUFFICIENT_BUFFER);
    // A failed query falls back like a missing directory.
    mru = { L"C:\\Recent\\file.txt" };
    failQueryPath = L"C:\\Recent";
    failQueryError = ERROR_ACCESS_DENIED;
    check("failed history query falls back", L"C:\\Working");
    mru.clear();
    failQueryPath = L"C:\\Working";
    check("failed directory query falls back to Documents", L"C:\\Documents");
    failQueryPath.clear();
    Paths.WorkingDirectory = L"C:\\Missing";
    check("invalid working directory falls back to Documents", L"C:\\Documents");
    if (failures) { return 1; }
    std::cout << "Open-directory cases passed.\n";
    return 0;
}
