#include <windows.h>
#include <strsafe.h>
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <string>

typedef ptrdiff_t DocPos;
#define FATAL_RECOVERY_PATH_CCH MAX_PATH
#define COUNTOF(a) (sizeof(a) / sizeof((a)[0]))
constexpr int SC_STATUS_OK = 0;

static struct { std::wstring CurrentFile; } Paths;
static std::string documentText;
static bool pointerFails, pointerSetsFailure;
static int status;
static void SciCall_SetStatus(int value) { status = value; }
static DocPos SciCall_GetTextLength() { return static_cast<DocPos>(documentText.size()); }
static const char* SciCall_GetCharacterPointer()
{
    if (pointerSetsFailure) { status = 1; }
    return pointerFails ? nullptr : documentText.c_str();
}
static bool Sci_IsStatusFailure() { return status != SC_STATUS_OK; }
static LPCWSTR Path_FindFileNamePath(LPCWSTR path)
{
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? separator + 1 : path;
}
static WCHAR s_recoveryDirectory[FATAL_RECOVERY_PATH_CCH];

#include "RecoveryCopy.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static std::wstring directory;

static int CountFiles()
{
    WIN32_FIND_DATAW data;
    HANDLE const find = FindFirstFileW((directory + L"\\*").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) { return 0; }
    int count = 0;
    do {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { ++count; }
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return count;
}

static std::string ReadFileText(LPCWSTR path)
{
    std::string text;
    HANDLE const file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) { return "<missing>"; }
    char buffer[4096];
    DWORD read = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &read, NULL) && read) { text.append(buffer, read); }
    CloseHandle(file);
    return text;
}

static bool StartsWith(const std::wstring& text, const std::wstring& prefix) { return text.compare(0, prefix.size(), prefix) == 0; }
static bool EndsWith(const std::wstring& text, LPCWSTR suffix)
{
    size_t const length = wcslen(suffix);
    return text.size() >= length && text.compare(text.size() - length, length, suffix) == 0;
}

int main()
{
    WCHAR temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    WCHAR name[64];
    StringCchPrintfW(name, COUNTOF(name), L"np3-recovery-%lu", GetCurrentProcessId());
    directory = std::wstring(temp) + name;
    CreateDirectoryW(directory.c_str(), NULL);
    StringCchCopyW(s_recoveryDirectory, COUNTOF(s_recoveryDirectory), directory.c_str());
    WCHAR path[FATAL_RECOVERY_PATH_CCH];

    // An untitled document is written byte for byte under a per-process name; an earlier sticky
    // Scintilla failure does not block the copy.
    documentText = "line 1\r\n\xc3\xa4 end";
    status = 1;
    CHECK(_WriteRecoveryCopy(path) == ERROR_SUCCESS);
    WCHAR prefix[96];
    StringCchPrintfW(prefix, COUNTOF(prefix), L"\\Untitled.recovered-%lu-", GetCurrentProcessId());
    CHECK(StartsWith(path, directory + prefix) && EndsWith(path, L".txt"));
    CHECK(ReadFileText(path) == documentText);
    DeleteFileW(path);

    // The document's file name names the copy, cut to 64 characters.
    Paths.CurrentFile = L"C:\\docs\\" + std::wstring(100, L'a') + L".cpp";
    documentText.clear();
    CHECK(_WriteRecoveryCopy(path) == ERROR_SUCCESS);
    CHECK(StartsWith(path, directory + L"\\" + std::wstring(64, L'a') + L".recovered-"));
    CHECK(ReadFileText(path).empty());
    DeleteFileW(path);

    // A failed character pointer or status writes no file.
    documentText = "text";
    pointerFails = true;
    CHECK(_WriteRecoveryCopy(path) == ERROR_NOT_ENOUGH_MEMORY && CountFiles() == 0);
    pointerFails = false;
    pointerSetsFailure = true;
    CHECK(_WriteRecoveryCopy(path) == ERROR_NOT_ENOUGH_MEMORY && CountFiles() == 0);
    pointerSetsFailure = false;

    // Without a prepared or existing directory nothing is written.
    StringCchCopyW(s_recoveryDirectory, COUNTOF(s_recoveryDirectory), (directory + L"\\missing").c_str());
    CHECK(_WriteRecoveryCopy(path) == ERROR_PATH_NOT_FOUND && CountFiles() == 0);
    s_recoveryDirectory[0] = L'\0';
    CHECK(_WriteRecoveryCopy(path) == ERROR_PATH_NOT_FOUND);

    RemoveDirectoryW(directory.c_str());
    if (failures) { return 1; }
    std::puts("Recovery copy checks passed.");
    return 0;
}
