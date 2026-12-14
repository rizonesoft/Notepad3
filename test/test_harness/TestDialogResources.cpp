// Ownership of dialog GDI objects, image lists, and the InfoBox error message.
#include <windows.h>
#include <commctrl.h>
#include <strsafe.h>
#include <stdio.h>
#include <wchar.h>
#include <set>

#define CHECK(expr) do { if (!(expr)) { printf("Failed at line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static uintptr_t nextHandle = 0x1000;
static std::set<uintptr_t> liveBitmaps;
static std::set<uintptr_t> liveImageLists;
static int invalidReleases;

static HBITMAP NewBitmap()
{
    uintptr_t const h = nextHandle++;
    liveBitmaps.insert(h);
    return (HBITMAP)h;
}

static BOOL FakeDeleteObject(HGDIOBJ obj)
{
    if (liveBitmaps.erase((uintptr_t)obj) == 0) {
        ++invalidReleases;
        return FALSE;
    }
    return TRUE;
}

// Static control: with copyMode set it displays a copy of each bitmap, as STM_SETIMAGE does for alpha pixels.
static HBITMAP staticShown;
static bool copyMode;
static HIMAGELIST buttonList;

static LRESULT FakeSendDlgItemMessage(HWND, int, UINT msg, WPARAM, LPARAM lParam)
{
    if (msg == STM_GETIMAGE) {
        return (LRESULT)staticShown;
    }
    HBITMAP const prev = staticShown;
    staticShown = (copyMode && lParam) ? NewBitmap() : (HBITMAP)lParam;
    return (LRESULT)prev;
}

static LRESULT FakeSendMessage(HWND, UINT msg, WPARAM, LPARAM lParam)
{
    BUTTON_IMAGELIST* const bi = (BUTTON_IMAGELIST*)lParam;
    if (msg == BCM_GETIMAGELIST) {
        bi->himl = buttonList;
    } else if (msg == BCM_SETIMAGELIST) {
        buttonList = bi->himl;
    }
    return TRUE;
}

static HANDLE FakeLoadImage(HINSTANCE, LPCWSTR, UINT, int, int, UINT) { return NewBitmap(); }
static int FakeGetObject(HANDLE, int, LPVOID) { return 0; }
static HWND FakeGetDlgItem(HWND, int) { return (HWND)1; }
static HBITMAP ResampleImageBitmap(HWND, HBITMAP hbmp, int, int)
{
    FakeDeleteObject(hbmp);
    return NewBitmap();
}
static int GetDlgCtrlWidth(HWND, int) { return 16; }
static int GetDlgCtrlHeight(HWND, int) { return 16; }

static HIMAGELIST FakeImageList_Create(int, int, UINT, int, int)
{
    uintptr_t const h = nextHandle++;
    liveImageLists.insert(h);
    return (HIMAGELIST)h;
}
static int FakeImageList_AddMasked(HIMAGELIST, HBITMAP, COLORREF) { return 0; }
static BOOL FakeImageList_Destroy(HIMAGELIST himl)
{
    if (himl && (liveImageLists.erase((uintptr_t)himl) == 0)) {
        ++invalidReleases;
    }
    return himl != NULL;
}

constexpr int LARGE_BUFFER = 512;
constexpr int INFOBOX_MSG_BUFFER = 4096;

static DWORD FakeFormatMessage(DWORD, LPCVOID, DWORD, DWORD, LPWSTR buffer, DWORD size, va_list*)
{
    StringCchCopyW(buffer, size, L"Access denied.");
    return 14;
}

typedef struct { HINSTANCE hInstance; HINSTANCE hLngResContainer; HWND hwndMain; WCHAR CurrentLngLocaleName[LOCALE_NAME_MAX_LENGTH + 1]; } TestGlobals;
static TestGlobals Globals;
static struct { bool DialogsLayoutRTL; } Settings;
#define IDD_MUI_INFOBOX 1
#define IDS_MUI_ERR_DLG_FORMAT 2
static LANGID GetLangIdByLocaleName(LPCWSTR) { return 0; }
static int GetLngString(UINT, LPWSTR buffer, int cch) { return SUCCEEDED(StringCchCopyW(buffer, cch, L"%s %s %u")) ? 8 : 0; }
static HWND FakeGetFocus() { return NULL; }
static INT_PTR CALLBACK _InfoBoxLngDlgProc(HWND, UINT, WPARAM, LPARAM) { return FALSE; }

static INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCWSTR, HWND, DLGPROC, LPARAM lParam);
static bool dialogShown;
static WCHAR shownMessage[128];

#undef SendDlgItemMessage
#undef SendMessage
#undef LoadImage
#undef GetObject
#undef FormatMessage
#define SendDlgItemMessage FakeSendDlgItemMessage
#define SendMessage FakeSendMessage
#define LoadImage FakeLoadImage
#define GetObject FakeGetObject
#define GetDlgItem FakeGetDlgItem
#define DeleteObject FakeDeleteObject
#define ImageList_Create FakeImageList_Create
#define ImageList_AddMasked FakeImageList_AddMasked
#define ImageList_Destroy FakeImageList_Destroy
#define FormatMessage FakeFormatMessage
#define GetFocus FakeGetFocus
#define StringCchLenW(s, n) wcslen(s)
#define COUNTOF(a) ARRAYSIZE(a)

#include "DialogResources.inc"

// The message stays with the caller whether or not the dialog is shown.
static INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCWSTR, HWND, DLGPROC, LPARAM lParam)
{
    if (!dialogShown) {
        return -1;
    }
    LPINFOBOXLNG const msgBox = (LPINFOBOXLNG)lParam;
    StringCchCopyW(shownMessage, ARRAYSIZE(shownMessage), msgBox->lpstrMessage);
    return IDOK;
}

static bool NoLeaks()
{
    return liveBitmaps.empty() && liveImageLists.empty() && (invalidReleases == 0);
}

int main(void)
{
    HWND const hwnd = (HWND)1;

    for (bool copy : { false, true }) {
        copyMode = copy;
        HBITMAP const first = NewBitmap();
        SetBitmapControl(hwnd, 1, first);
        SetBitmapControl(hwnd, 1, NewBitmap());
        SetBitmapControl(hwnd, 1, NULL);
        CHECK(staticShown == NULL);
        CHECK(NoLeaks());
    }
    copyMode = false;
    HBITMAP const same = NewBitmap();
    SetBitmapControl(hwnd, 1, same);
    SetBitmapControl(hwnd, 1, same);
    CHECK(liveBitmaps.count((uintptr_t)same) == 1);
    SetBitmapControl(hwnd, 1, NULL);
    CHECK(NoLeaks());

    SetBitmapControlResample(hwnd, 1, NewBitmap(), 8, 8);
    SetBitmapControl(hwnd, 1, NULL);
    CHECK(NoLeaks());

    MakeBitmapButton(hwnd, 1, 1, -1, -1);
    MakeBitmapButton(hwnd, 1, 1, -1, -1);
    CHECK(liveImageLists.size() == 1);
    DeleteBitmapButton(hwnd, 1);
    CHECK(NoLeaks());

    for (bool shown : { false, true }) {
        dialogShown = shown;
        shownMessage[0] = L'\0';
        CHECK(InfoBoxLastError(L"Save", ERROR_ACCESS_DENIED) == ERROR_ACCESS_DENIED);
        CHECK(!shown || (wcscmp(shownMessage, L"Save Access denied. 5") == 0));
        CHECK(NoLeaks());
    }

    puts("Dialog resource tests passed");
    return 0;
}
