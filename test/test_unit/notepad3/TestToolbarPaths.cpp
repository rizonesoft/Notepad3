#include "AppFakes.h"
#include "Config/Config.h"
#include "Config/IniFile.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "PathLib.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <commctrl.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

// External toolbar bitmaps as real files next to a real INI in a temporary directory.
class ToolbarFixture {
public:
    ToolbarFixture()
        : directory(L"np3-toolbar-"),
          previous{ g_tchToolbarBitmap, g_tchToolbarBitmapHot, g_tchToolbarBitmapDisabled }
    {
        Paths.IniFile = (directory.path / L"Notepad3.ini").wstring();
        Globals.bCanSaveIniFile = true;
        g_tchToolbarBitmap.clear();
        g_tchToolbarBitmapHot.clear();
        g_tchToolbarBitmapDisabled.clear();
    }
    ~ToolbarFixture()
    {
        g_tchToolbarBitmap = previous[0];
        g_tchToolbarBitmapHot = previous[1];
        g_tchToolbarBitmapDisabled = previous[2];
    }
    ToolbarFixture(const ToolbarFixture&) = delete;
    ToolbarFixture& operator=(const ToolbarFixture&) = delete;

    // A 24-bit bitmap of 31 buttons of the given height, or of a width too small for them.
    std::wstring Bitmap(std::wstring const& name, int height = 20, bool suitable = true) const
    {
        int const width = suitable ? height * 31 : height;
        int const stride = (width * 3 + 3) & ~3;
        BITMAPINFOHEADER info = { sizeof(info), width, height, 1, 24, BI_RGB };
        BITMAPFILEHEADER file = { 0x4D42, 0, 0, 0, sizeof(file) + sizeof(info) };
        file.bfSize = file.bfOffBits + static_cast<DWORD>(stride * height);
        std::filesystem::path const path = directory.path / name;
        std::ofstream stream(path, std::ios::binary);
        stream.write(reinterpret_cast<const char*>(&file), sizeof(file));
        stream.write(reinterpret_cast<const char*>(&info), sizeof(info));
        std::vector<char> const pixels(static_cast<size_t>(stride * height), '\x40');
        stream.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
        return path.wstring();
    }

    // A key's value, or <none>; reading a missing INI would report a lock error.
    std::wstring Ini(LPCWSTR key) const
    {
        if (!std::filesystem::exists(Paths.IniFile)) { return L"<none>"; }
        std::wstring value;
        IniFileGetString(Paths.IniFile.c_str(), L"Toolbar Images", key, L"<none>", value);
        return value;
    }
    void SetIni(LPCWSTR key, std::wstring const& value) const
    {
        REQUIRE(IniFileSetString(Paths.IniFile.c_str(), L"Toolbar Images", key, value.c_str()));
    }

    // A setting as the product resolves it.
    static std::wstring Absolute(std::wstring path)
    {
        REQUIRE(Path_AbsoluteFromAppText(path, true) == ERROR_SUCCESS);
        return path;
    }

    TemporaryDirectory const directory;

private:
    std::wstring const previous[3];
};

// CreateBars on a hidden main window; the bars go with it.
class BarsFixture : public ToolbarFixture {
public:
    BarsFixture()
        : main(CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW, 0, 0, 400, 300, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr))
    {
        REQUIRE(main);
    }
    ~BarsFixture()
    {
        if (Globals.hwndToolbar) {
            for (UINT const message : { TB_GETIMAGELIST, TB_GETHOTIMAGELIST, TB_GETDISABLEDIMAGELIST }) {
                ImageList_Destroy(reinterpret_cast<HIMAGELIST>(SendMessageW(Globals.hwndToolbar, message, 0, 0)));
            }
        }
        DestroyWindow(main);
    }
    BarsFixture(const BarsFixture&) = delete;
    BarsFixture& operator=(const BarsFixture&) = delete;

    void Create() const { CreateBars(main, Globals.hInstance); }

    // The button height of a toolbar image list; 0 without one.
    static int ButtonHeight(UINT message)
    {
        auto const list = reinterpret_cast<HIMAGELIST>(SendMessageW(Globals.hwndToolbar, message, 0, 0));
        int cx = 0;
        int cy = 0;
        if (list) { ImageList_GetIconSize(list, &cx, &cy); }
        return cy;
    }

private:
    HWND const main;
};

}

TEST_CASE("Loading the settings reads the external toolbar bitmaps", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    std::wstring const longName(300, L'b');
    fixture.SetIni(L"BitmapDefault", L"default\\" + longName + L".bmp");
    fixture.SetIni(L"BitmapHot", L"hot.bmp");
    fixture.SetIni(L"BitmapDisabled", L"disabled.bmp");
    REQUIRE(IniFileSetString(Paths.IniFile.c_str(), L"Settings2", L"IMEInteraction", L"0")); // no Scintilla to ask
    LoadSettings();
    CHECK(g_tchToolbarBitmap == L"default\\" + longName + L".bmp");
    CHECK(g_tchToolbarBitmapHot == L"hot.bmp");
    CHECK(g_tchToolbarBitmapDisabled == L"disabled.bmp");
    MRU_Destroy(Globals.pFileMRU);
    MRU_Destroy(Globals.pMRUfind);
    MRU_Destroy(Globals.pMRUreplace);
}

TEST_CASE("A chosen toolbar bitmap is stored with the variants beside it", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    std::wstring const chosen = fixture.Bitmap(L"a_very_long_toolbar_bitmap_name.bmp");
    std::wstring const hot = fixture.Bitmap(L"a_very_long_toolbar_bitmap_nameHot.bmp");
    std::wstring const disabled = fixture.Bitmap(L"a_very_long_toolbar_bitmap_nameDisabled.bmp");
    app.openChoice = chosen;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(Settings.ToolBarTheme == 2);
    CHECK(ToolbarFixture::Absolute(g_tchToolbarBitmap) == chosen);
    CHECK(ToolbarFixture::Absolute(g_tchToolbarBitmapHot) == hot);
    CHECK(ToolbarFixture::Absolute(g_tchToolbarBitmapDisabled) == disabled);
    CHECK(fixture.Ini(L"BitmapDefault") == g_tchToolbarBitmap);
    CHECK(fixture.Ini(L"BitmapHot") == g_tchToolbarBitmapHot);
    CHECK(fixture.Ini(L"BitmapDisabled") == g_tchToolbarBitmapDisabled);
}

TEST_CASE("A missing variant is cleared and its setting deleted", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    std::wstring const chosen = fixture.Bitmap(L"toolbar.bmp");
    fixture.SetIni(L"BitmapHot", L"old-hot.bmp");
    fixture.SetIni(L"BitmapDisabled", L"old-disabled.bmp");
    g_tchToolbarBitmapHot = L"old-hot.bmp";
    g_tchToolbarBitmapDisabled = L"old-disabled.bmp";
    app.openChoice = chosen;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(g_tchToolbarBitmapHot.empty());
    CHECK(g_tchToolbarBitmapDisabled.empty());
    CHECK(fixture.Ini(L"BitmapHot") == L"<none>");
    CHECK(fixture.Ini(L"BitmapDisabled") == L"<none>");
}

TEST_CASE("Without a writable INI the choice holds for the session only", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    std::wstring const chosen = fixture.Bitmap(L"toolbar.bmp");
    std::wstring const hot = fixture.Bitmap(L"toolbarHot.bmp");
    fixture.SetIni(L"BitmapDisabled", L"old-disabled.bmp");
    g_tchToolbarBitmapDisabled = L"old-disabled.bmp";
    Globals.bCanSaveIniFile = false;
    app.openChoice = chosen;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(ToolbarFixture::Absolute(g_tchToolbarBitmap) == chosen);
    CHECK(ToolbarFixture::Absolute(g_tchToolbarBitmapHot) == hot);
    CHECK(g_tchToolbarBitmapDisabled.empty());
    CHECK(fixture.Ini(L"BitmapDefault") == L"<none>");
    CHECK(fixture.Ini(L"BitmapHot") == L"<none>");
    CHECK(fixture.Ini(L"BitmapDisabled") == L"old-disabled.bmp");
}

TEST_CASE("A cancelled or unprepared choice changes nothing", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    std::wstring const chosen = fixture.Bitmap(L"toolbar.bmp");
    fixture.Bitmap(L"toolbarHot.bmp");
    g_tchToolbarBitmap = L"previous.bmp";
    g_tchToolbarBitmapHot = L"previous-hot.bmp";
    app.openChoice = chosen;
    int diagnostics = 1;

    SECTION("Cancelled")
    {
        app.openChoice.reset();
        diagnostics = 0;
    }
    SECTION("The path cannot be canonicalized")
    {
        app.canonicalizeError = ERROR_OUTOFMEMORY;
    }
    SECTION("The path cannot be made relative")
    {
        app.relativeError = ERROR_OUTOFMEMORY;
    }
    CHECK_FALSE(SelectExternalToolBar(nullptr));
    CHECK(app.openDialogs.size() == 1);
    CHECK(app.diagnostics == diagnostics);
    CHECK(Settings.ToolBarTheme != 2);
    CHECK(g_tchToolbarBitmap == L"previous.bmp");
    CHECK(g_tchToolbarBitmapHot == L"previous-hot.bmp");
    CHECK(fixture.Ini(L"BitmapDefault") == L"<none>");
}

TEST_CASE("A failed variant query keeps the variant's setting", "[notepad3][toolbar]")
{
    ToolbarFixture fixture;
    app.openChoice = fixture.Bitmap(L"toolbar.bmp");
    fixture.SetIni(L"BitmapHot", L"old-hot.bmp");
    g_tchToolbarBitmapHot = L"old-hot.bmp";
    app.queryError = ERROR_ACCESS_DENIED;
    CHECK(SelectExternalToolBar(nullptr));
    CHECK(g_tchToolbarBitmapHot == L"old-hot.bmp");
    CHECK(fixture.Ini(L"BitmapHot") == L"old-hot.bmp");
    CHECK(app.diagnostics == 2);
}

TEST_CASE("The toolbar shows the configured bitmaps", "[notepad3][toolbar]")
{
    BarsFixture fixture;
    Settings.ToolBarTheme = 2;
    g_tchToolbarBitmap = fixture.Bitmap(L"toolbar.bmp", 20);
    g_tchToolbarBitmapHot = fixture.Bitmap(L"toolbarHot.bmp", 20);
    g_tchToolbarBitmapDisabled = fixture.Bitmap(L"toolbarDisabled.bmp", 20);
    fixture.Create();
    CHECK(Settings.ToolBarTheme == 2);
    CHECK(BarsFixture::ButtonHeight(TB_GETIMAGELIST) == 20);
    CHECK(BarsFixture::ButtonHeight(TB_GETHOTIMAGELIST) == 20);
    CHECK(BarsFixture::ButtonHeight(TB_GETDISABLEDIMAGELIST) == 20);
    CHECK(app.messages.empty());
}

TEST_CASE("A missing configured toolbar bitmap falls back to the built-in one and is forgotten", "[notepad3][toolbar]")
{
    BarsFixture fixture;
    Settings.ToolBarTheme = 2;
    g_tchToolbarBitmap = (fixture.directory.path / L"gone.bmp").wstring();
    fixture.SetIni(L"BitmapDefault", g_tchToolbarBitmap);
    fixture.Create();
    CHECK(Settings.ToolBarTheme == 0);
    CHECK(g_tchToolbarBitmap.empty());
    CHECK(fixture.Ini(L"BitmapDefault") == L"<none>");
    CHECK(BarsFixture::ButtonHeight(TB_GETIMAGELIST) == 16);
    REQUIRE(app.messages.size() == 1);
    CHECK(app.messages[0].starts_with(L"Not loaded "));
}

TEST_CASE("An unsuitable toolbar bitmap is shown with a warning", "[notepad3][toolbar]")
{
    BarsFixture fixture;
    Settings.ToolBarTheme = 2;
    g_tchToolbarBitmap = fixture.Bitmap(L"narrow.bmp", 20, false);
    fixture.Create();
    CHECK(Settings.ToolBarTheme == 2);
    REQUIRE(app.messages.size() == 1);
    CHECK(app.messages[0].starts_with(L"Unsuitable "));
}

TEST_CASE("A toolbar bitmap that cannot be prepared keeps its setting for the next start", "[notepad3][toolbar]")
{
    BarsFixture fixture;
    Settings.ToolBarTheme = 2;
    g_tchToolbarBitmap = fixture.Bitmap(L"toolbar.bmp", 20);
    fixture.SetIni(L"BitmapDefault", g_tchToolbarBitmap);

    SECTION("The path cannot be made absolute")
    {
        app.absoluteError = ERROR_OUTOFMEMORY;
    }
    SECTION("The attribute query fails")
    {
        app.queryError = ERROR_ACCESS_DENIED;
    }
    std::wstring const configured = g_tchToolbarBitmap;
    fixture.Create();
    CHECK(Settings.ToolBarTheme == 2);
    CHECK(g_tchToolbarBitmap == configured);
    CHECK(fixture.Ini(L"BitmapDefault") == configured);
    CHECK(BarsFixture::ButtonHeight(TB_GETIMAGELIST) == 16);
    CHECK(app.diagnostics == 1);
}

TEST_CASE("A missing toolbar variant is forgotten", "[notepad3][toolbar]")
{
    BarsFixture fixture;
    Settings.ToolBarTheme = 2;
    g_tchToolbarBitmap = fixture.Bitmap(L"toolbar.bmp", 20);
    g_tchToolbarBitmapHot = (fixture.directory.path / L"gone-hot.bmp").wstring();
    fixture.SetIni(L"BitmapHot", g_tchToolbarBitmapHot);
    fixture.Create();
    CHECK(g_tchToolbarBitmapHot.empty());
    CHECK(fixture.Ini(L"BitmapHot") == L"<none>");
    CHECK(BarsFixture::ButtonHeight(TB_GETHOTIMAGELIST) == 0);
    CHECK(app.messages.empty());
}
