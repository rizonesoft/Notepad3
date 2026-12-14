#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <new>
#include <stdexcept>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Dialogs.h"
#include "..\..\src\VersionEx.h"
SETTINGS2_T Settings2{};
GLOBALS_T Globals{};
PATHS_T Paths{};

static bool failNew;
static int updates;
static WCHAR title[MIDSZ_BUFFER];

void* operator new(size_t size) {
    if (failNew) {
        failNew = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

void DiagLog(const wchar_t*, ...) {}
static int GetLngString(UINT id, LPWSTR output, int size) {
    LPCWSTR value = id == 1 ? L"Untitled" : id == 2 ? L"\"%s\"" : L"Locked";
    return SUCCEEDED(StringCchCopyW(output, size, value)) ? static_cast<int>(wcslen(output)) : 0;
}
static int FormatLngStringW(LPWSTR output, int size, UINT, ...) {
    return SUCCEEDED(StringCchCopyW(output, size, L"Notepad3")) ? 8 : 0;
}
static BOOL TestSetWindowText(HWND, LPCWSTR text) {
    ++updates;
    StringCchCopyW(title, COUNTOF(title), text);
    return TRUE;
}
#define IDS_MUI_UNTITLED 1
#define IDS_MUI_TITLEEXCERPT 2
#define IDS_MUI_FILELOCKED 3
#define IDS_MUI_APPTITLE_PASTEBOARD 4
#define IDS_MUI_APPTITLE_ELEVATED 5
#undef SetWindowText
#define SetWindowText TestSetWindowText
bool s_bFreezeAppTitle = false;
#include "TitleInfo.inc"
#include "TitleWindow.inc"
#include "TitleInfoCleanup.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    WCHAR excerpt[MIDSZ_BUFFER]{};
    TITLEPROPS_T props{};
    LPCWSTR const path = L"C:\\Notes\\some file.txt";
    LPCWSTR const sameCase = L"c:\\NOTES\\SOME FILE.TXT";
    LPCWSTR const other = L"C:\\Elsewhere\\other.txt";
    LPCWSTR const empty = L"";

    SetWindowTitle(nullptr, path, props, excerpt, false);
    CHECK(updates == 1 && wcsstr(title, L"some file.txt") != nullptr);
    SetWindowTitle(nullptr, sameCase, props, excerpt, false);
    CHECK(updates == 1);
    SetWindowTitle(nullptr, other, props, excerpt, false);
    CHECK(updates == 2 && wcsstr(title, L"other.txt") != nullptr);
    props.iFormat = 1;
    SetWindowTitle(nullptr, other, props, excerpt, false);
    CHECK(updates == 3 && wcsstr(title, L"other.txt [C:\\Elsewhere]") != nullptr);
    SetWindowTitle(nullptr, path, props, excerpt, false);
    SetWindowTitle(nullptr, sameCase, props, excerpt, true);
    CHECK(wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
    failNew = true;
    SetWindowTitle(nullptr, sameCase, props, excerpt, true);
    CHECK(failNew && wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
    failNew = false;
    int const priorUpdates = updates;
    props.iFormat = 2;
    SetWindowTitle(nullptr, path, props, excerpt, false);
    CHECK(updates == priorUpdates + 1 && wcsstr(title, L"C:\\Notes\\some file.txt") != nullptr);
    SetWindowTitle(nullptr, empty, props, excerpt, false);
    CHECK(updates == priorUpdates + 2 && wcsstr(title, L"Untitled") != nullptr);
    SetWindowTitle(nullptr, empty, props, excerpt, false);
    CHECK(updates == priorUpdates + 3);
    s_bFreezeAppTitle = true;
    SetWindowTitle(nullptr, path, props, excerpt, true);
    CHECK(updates == priorUpdates + 3);
    s_bFreezeAppTitle = false;

    SetWindowTitle(nullptr, path, props, excerpt, false);
    props.iFormat = 0;
    SetWindowTitle(nullptr, path, props, excerpt, false);
    CHECK(wcsstr(title, L"some file.txt") != nullptr);
    StringCchCopyW(excerpt, COUNTOF(excerpt), L"Excerpt");
    SetWindowTitle(nullptr, other, props, excerpt, false);
    excerpt[0] = L'\0';
    SetWindowTitle(nullptr, other, props, excerpt, false);
    CHECK(wcsstr(title, L"other.txt") != nullptr);

    CleanupDlgResources();
    props.iFormat = 1;
    LPCWSTR const shortPath = L"C:\\a";
    SetWindowTitle(nullptr, shortPath, props, excerpt, false);
    const int beforeUpdates = updates;
    SetWindowTitle(nullptr, path, props, excerpt, false);
    CHECK(updates == beforeUpdates + 1);
    CHECK(wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
    SetWindowTitle(nullptr, shortPath, props, excerpt, false);
    CHECK(updates == beforeUpdates + 2 && wcsstr(title, L"a [C:\\]") != nullptr);
    SetWindowTitle(nullptr, path, props, excerpt, false);
    CHECK(updates == beforeUpdates + 3);
    SetWindowTitle(nullptr, sameCase, props, excerpt, false);
    CHECK(updates == beforeUpdates + 3);

    CleanupDlgResources();
    SetWindowTitle(nullptr, other, props, excerpt, false);
    CHECK(wcsstr(title, L"other.txt [C:\\Elsewhere]") != nullptr);

    struct DirectoryCase { LPCWSTR path; LPCWSTR directory; } const cases[] = {
        { L"C:\\file.txt", L"C:\\" },
        { L"C:\\folder \\file.txt", L"C:\\folder" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"file.txt", L"file.txt" },
    };
    CHECK(Path_DirectoryViewText(nullptr).empty());
    for (auto const& test : cases) {
        std::wstring_view const view = Path_DirectoryViewText(test.path);
        CHECK(view.data() == test.path && view == test.directory);
        SetWindowTitle(nullptr, test.path, props, excerpt, true);
        std::wstring const expected = std::wstring(L" [") + test.directory + L"]";
        CHECK(wcsstr(title, expected.c_str()) != nullptr);
    }

    std::wstring longPath = L"C:\\" + std::wstring(MIDSZ_BUFFER + 32, L'x') + L"\\file.txt";
    SetWindowTitle(nullptr, longPath.c_str(), props, excerpt, true);
    CHECK(wcslen(title) == COUNTOF(title) - 1 && title[COUNTOF(title) - 2] == L'x');

    CleanupDlgResources();
    if (failures) { return 1; }
    std::puts("Window title tests passed");
    return 0;
}
