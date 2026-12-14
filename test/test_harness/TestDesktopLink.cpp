#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <cstdio>
#include <string>
#include <new>
#include <stdexcept>
#include "TypeDefs.h"
#include "PathLib.h"
#include "TestDesktopLinkFakes.h"
SETTINGS_T Settings{};

static bool failModule;
static bool failNewLink;
static bool unterminatedLink;
static bool maxLengthLink;

static DWORD TestDesktopFolderText(REFKNOWNFOLDERID, std::wstring& output) {
    output = L"C:\\Desktop";
    return ERROR_SUCCESS;
}
static bool TestModuleFilePathText(std::wstring& output) {
    if (failModule) { return false; }
    output = moduleText;
    return true;
}
static BOOL WINAPI TestNewLinkInfo(LPCWSTR, LPCWSTR, LPWSTR output, BOOL*, UINT) {
    if (failNewLink) { return FALSE; }
    if (unterminatedLink) {
        wmemset(output, L'x', MAX_PATH);
        return TRUE;
    }
    if (maxLengthLink) {
        wmemset(output, L'x', MAX_PATH - 1);
        output[MAX_PATH - 1] = L'\0';
        return TRUE;
    }
    return SUCCEEDED(StringCchCopyW(output, MAX_PATH, L"C:\\Desktop\\test.lnk"));
}
#define Path_GetKnownFolderText TestDesktopFolderText
#define Path_GetModuleFilePathText TestModuleFilePathText
#define SHGetNewLinkInfoW TestNewLinkInfo
#define CoCreateInstance TestCoCreateInstance
static bool StrIsEmptyW(LPCWSTR text) { return !text || !*text; }
#define Path_CreateDeskLnk TestCreateDeskLnk
#include "DesktopLink.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    InstallDesktopLinkFakes();

    LPCWSTR const document = L"C:\\Work Folder\\document.txt";
    CHECK(Path_CreateDeskLnk(document, L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
    CHECK(wcscmp(shortcutFilename, L"C:\\Desktop\\test.lnk") == 0);
    CHECK(saves == 1 && linkReleases == 1 && persistReleases == 1);
    LPCWSTR const quoted = L"\"C:\\Work Folder\\document.txt\"";
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = false;
    unterminatedLink = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    unterminatedLink = false;
    failSave = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 3 && linkReleases == 3 && persistReleases == 3);
    failSave = false;
    maxLengthLink = true;
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    CHECK(wcslen(shortcutFilename) == MAX_PATH - 1);
    maxLengthLink = false;
    for (int setter = 1; setter <= 3; ++setter) {
        int const before = saves;
        int const beforeLinks = linkReleases;
        int const beforePersist = persistReleases;
        failSetter = setter;
        CHECK(!Path_CreateDeskLnk(quoted, L"description"));
        CHECK(saves == before && linkReleases == beforeLinks + 1 && persistReleases == beforePersist + 1);
    }
    failSetter = 0;
    failModule = true;
    int const before = saves;
    int const beforeModuleLinks = linkReleases;
    int const beforeModulePersist = persistReleases;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == before && linkReleases == beforeModuleLinks + 1 && persistReleases == beforeModulePersist);
    failModule = false;
    mutateModuleDuringQuery = true;
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    mutateModuleDuringQuery = false;
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
    int const beforeEmpty = saves;
    CHECK(Path_CreateDeskLnk(L"", L"description") && saves == beforeEmpty);
    std::printf("Desktop shortcut checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
