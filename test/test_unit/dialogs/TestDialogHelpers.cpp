#include "DialogsFakes.h"
#include "Allocation.h"
#include "Dialogs.h"
#include "DialogsInternal.h"
#include "Helpers.h"
#include "../../language/common_res.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <cwchar>

namespace {

DWORD GdiObjects() { return GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS); }

// A hidden window with a bitmap static and a push button.
class BitmapWindow {
public:
    static constexpr int idStatic = 1;
    static constexpr int idButton = 2;
    BitmapWindow()
        : hwnd(CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr))
    {
        REQUIRE(hwnd);
        REQUIRE(CreateWindowExW(0, L"STATIC", L"", WS_CHILD | SS_BITMAP, 0, 0, 16, 16, hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(idStatic)), nullptr, nullptr));
        REQUIRE(CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | BS_PUSHBUTTON, 0, 20, 16, 16, hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(idButton)), nullptr, nullptr));
    }
    ~BitmapWindow() { DestroyWindow(hwnd); }
    BitmapWindow(const BitmapWindow&) = delete;
    BitmapWindow& operator=(const BitmapWindow&) = delete;
    HWND hwnd;
};

// A 16x16 bitmap; with alpha pixels the static control displays a copy of it.
HBITMAP NewBitmap(bool alpha)
{
    BITMAPINFO info = {};
    info.bmiHeader = { sizeof(BITMAPINFOHEADER), 16, 16, 1, 32, BI_RGB };
    void* bits = nullptr;
    HBITMAP const bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    REQUIRE(bitmap);
    std::memset(bits, alpha ? 0x80 : 0, 16 * 16 * 4);
    return bitmap;
}

bool Alive(HBITMAP bitmap)
{
    BITMAP data;
    return GetObjectW(bitmap, sizeof(data), &data) != 0;
}

}

TEST_CASE("A message box's default button follows its button set and MB_DEFBUTTONn", "[dialogs][infobox]")
{
    struct { UINT type; int expected; } const buttons[] = {
        { MB_OK, IDOK }, { MB_OK | MB_DEFBUTTON2, IDOK },
        { MB_YESNO, IDYES }, { MB_YESNO | MB_DEFBUTTON2, IDNO },
        { MB_OKCANCEL, IDOK }, { MB_OKCANCEL | MB_DEFBUTTON2, IDCANCEL },
        { MB_YESNOCANCEL, IDOK }, { MB_YESNOCANCEL | MB_DEFBUTTON2, IDNO }, { MB_YESNOCANCEL | MB_DEFBUTTON3, IDCANCEL },
        { MB_RETRYCANCEL, IDRETRY }, { MB_RETRYCANCEL | MB_DEFBUTTON2, IDCANCEL },
        { MB_ABORTRETRYIGNORE, IDABORT }, { MB_ABORTRETRYIGNORE | MB_DEFBUTTON2, IDRETRY },
        { MB_ABORTRETRYIGNORE | MB_DEFBUTTON3, IDIGNORE },
        { MB_CANCELTRYCONTINUE, IDCANCEL }, { MB_CANCELTRYCONTINUE | MB_DEFBUTTON2, IDRETRY },
        { MB_CANCELTRYCONTINUE | MB_DEFBUTTON3, IDCONTINUE },
        { MB_FILECHANGEDNOTIFY, 0 },
    };
    for (auto const& button : buttons) {
        CAPTURE(button.type);
        CHECK(_InfoBoxLng_GetDefaultBtnId(button.type | MB_ICONWARNING) == button.expected);
    }
}

TEST_CASE("A file dialog filter becomes its name and spec pairs", "[dialogs][filter]")
{
    COMDLG_FILTERSPEC* spec = reinterpret_cast<COMDLG_FILTERSPEC*>(1);
    SECTION("No filter, an empty one or a name without a spec give no pairs")
    {
        CHECK(_ConvertFilterStrToSpec(nullptr, &spec) == 0);
        CHECK(spec == nullptr);
        spec = reinterpret_cast<COMDLG_FILTERSPEC*>(1);
        CHECK(_ConvertFilterStrToSpec(L"", &spec) == 0);
        CHECK(spec == nullptr);
        CHECK(_ConvertFilterStrToSpec(L"Name\0", &spec) == 0);
        CHECK(spec == nullptr);
    }
    SECTION("The pairs point into the filter")
    {
        static const WCHAR filter[] = L"Text\0*.txt\0All\0*.*\0";
        REQUIRE(_ConvertFilterStrToSpec(filter, &spec) == 2);
        REQUIRE(spec);
        CHECK(spec[0].pszName == filter);
        CHECK(std::wcscmp(spec[0].pszSpec, L"*.txt") == 0);
        CHECK(spec[1].pszName == filter + 11);
        CHECK(std::wcscmp(spec[1].pszSpec, L"*.*") == 0);
        FreeMem(spec);
    }
    SECTION("A trailing name without a spec is dropped")
    {
        REQUIRE(_ConvertFilterStrToSpec(L"Text\0*.txt\0Orphan\0", &spec) == 1);
        REQUIRE(spec);
        CHECK(std::wcscmp(spec[0].pszSpec, L"*.txt") == 0);
        FreeMem(spec);
    }
#ifndef __SANITIZE_ADDRESS__
    // AddressSanitizer serves HeapAlloc itself and ignores the fixed heap.
    SECTION("A failed allocation gives no pairs")
    {
        ExhaustedHeap const exhausted;
        CHECK(_ConvertFilterStrToSpec(L"Text\0*.txt\0", &spec) == 0);
        CHECK(spec == nullptr);
    }
#endif
}

TEST_CASE("InfoBoxLastError reports the context, the system text and the code, and returns the code", "[dialogs][infobox]")
{
    ResetDialogsFakes();
    SECTION("The given code")
    {
        CHECK(DialogsInfoBoxLastError(L"Save", ERROR_ACCESS_DENIED) == ERROR_ACCESS_DENIED);
        REQUIRE(dialogs.messages.size() == 1);
        std::wstring const& message = dialogs.messages.front();
        CAPTURE(message);
        CHECK(message.starts_with(L"Save|"));
        CHECK(message.ends_with(L"|5"));
        CHECK(message.size() > std::wcslen(L"Save||5"));
    }
    SECTION("The last error when the code is 0")
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        CHECK(DialogsInfoBoxLastError(L"Open", 0) == ERROR_FILE_NOT_FOUND);
        REQUIRE(dialogs.messages.size() == 1);
        CHECK(dialogs.messages.front().ends_with(L"|2"));
    }
    SECTION("A message box that cannot be shown")
    {
        dialogs.messageResult = -1;
        CHECK(DialogsInfoBoxLastError(L"Save", ERROR_ACCESS_DENIED) == ERROR_ACCESS_DENIED);
    }
}

TEST_CASE("Bitmap controls and buttons delete the bitmaps and image lists they replace", "[dialogs][bitmap]")
{
    ResetDialogsFakes();
    {
        // A button's first image list leaves GDI objects with the process; GDI counts no later image list.
        BitmapWindow const first;
        MakeBitmapButton(first.hwnd, BitmapWindow::idButton, IDB_OPEN, -1, -1);
        DeleteBitmapButton(first.hwnd, BitmapWindow::idButton);
    }
    BitmapWindow const window;
    DWORD const before = GdiObjects();

    SECTION("A static control, with and without a displayed copy")
    {
        bool const alpha = GENERATE(false, true);
        CAPTURE(alpha);
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, NewBitmap(alpha));
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, NewBitmap(alpha));
        CHECK(GdiObjects() == before + 1);
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, nullptr);
    }
    SECTION("The bitmap the control shows stays")
    {
        HBITMAP const same = NewBitmap(false);
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, same);
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, same);
        CHECK(Alive(same));
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, nullptr);
        CHECK_FALSE(Alive(same));
    }
    SECTION("A resampled bitmap")
    {
        SetBitmapControlResample(window.hwnd, BitmapWindow::idStatic, NewBitmap(false), 8, 8);
        SetBitmapControl(window.hwnd, BitmapWindow::idStatic, nullptr);
    }
    SECTION("A bitmap button made twice")
    {
        MakeBitmapButton(window.hwnd, BitmapWindow::idButton, IDB_OPEN, -1, -1);
        BUTTON_IMAGELIST list = {};
        REQUIRE(SendDlgItemMessageW(window.hwnd, BitmapWindow::idButton, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&list)));
        CHECK(ImageList_GetImageCount(list.himl) == 1);
        MakeBitmapButton(window.hwnd, BitmapWindow::idButton, IDB_OPEN, -1, -1);
        CHECK(dialogs.imageLists == 1);
        DeleteBitmapButton(window.hwnd, BitmapWindow::idButton);
        CHECK(dialogs.imageLists == 0);
    }
    SECTION("A bitmap button made again after its deletion")
    {
        MakeBitmapButton(window.hwnd, BitmapWindow::idButton, IDB_OPEN, -1, -1);
        DeleteBitmapButton(window.hwnd, BitmapWindow::idButton);
        BUTTON_IMAGELIST list = {};
        SendDlgItemMessageW(window.hwnd, BitmapWindow::idButton, BCM_GETIMAGELIST, 0, reinterpret_cast<LPARAM>(&list));
        // A kept handle would be destroyed again by the next MakeBitmapButton, whichever list reuses it.
        CHECK(list.himl == nullptr);
        MakeBitmapButton(window.hwnd, BitmapWindow::idButton, IDB_OPEN, -1, -1);
        CHECK(dialogs.imageLists == 1);
        DeleteBitmapButton(window.hwnd, BitmapWindow::idButton);
        CHECK(dialogs.imageLists == 0);
    }
    CHECK(GdiObjects() == before);
}
