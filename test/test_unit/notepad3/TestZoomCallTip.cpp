#include "AppFakes.h"
#include "Config/Config.h"
#include "Config/IniFile.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <array>
#include <climits>
#include <string>
#include <vector>

namespace {

using Rect = std::array<LONG, 4>; // left, top, width, height

Rect WindowRect(HWND hwnd)
{
    RECT rc = {};
    REQUIRE(GetWindowRect(hwnd, &rc));
    return { rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top };
}

// An editor of 640 x 480 pixels in a hidden top-level window, its text between margins of 38 and 8 pixels; the
// document's line n starts at position 10 n, line 10 is the first visible. Scintilla's call-tip is a hidden popup of
// the editor that showing the tip moves to placement; the zoom indicator's timeout is 3.2 seconds, the work area huge.
class ZoomFixture {
public:
    ZoomFixture()
    {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.lpfnWndProc = DefWindowProcW;
        wc.cbWndExtra = sizeof(LONG_PTR);
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"CallTip";
        // A failed case can leave a popup, and with it the class.
        REQUIRE((RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS));
        owner = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 100, 100, 640, 480, nullptr, nullptr, wc.hInstance, nullptr);
        REQUIRE(owner);
        Globals.hwndEdit = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 640, 480, owner, nullptr, wc.hInstance, nullptr);
        REQUIRE(Globals.hwndEdit);
        Tip(96, 24);
        ClientToScreen(Globals.hwndEdit, &origin);
        Settings2.ZoomTooltipTimeout = 3200;
        app.workArea = RECT{ -32000, -32000, 32000, 32000 };
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            switch (message) {
            case SCI_GETDIRECTPOINTER: return reinterpret_cast<LRESULT>(&editorInstance);
            case SCI_GETMARGINLEFT: return 6;
            case SCI_GETMARGINRIGHT: return 8;
            case SCI_GETMARGINS: return 2;
            case SCI_GETMARGINWIDTHN: return wParam == 0 ? 20 : 12;
            case SCI_GETCURRENTPOS: return currentPos;
            case SCI_LINEFROMPOSITION: return static_cast<LRESULT>(wParam) / 10;
            case SCI_GETLINEVISIBLE: return caretLineVisible;
            case SCI_POINTXFROMPOSITION: return caret.x;
            case SCI_POINTYFROMPOSITION: return caret.y;
            case SCI_GETFIRSTVISIBLELINE: return 10;
            case SCI_POSITIONFROMLINE: return static_cast<LRESULT>(wParam) * 10;
            case SCI_GETXOFFSET: return xOffset;
            case SCI_SETXOFFSET: xOffset = static_cast<int>(wParam); ++offsetChanges; return 0;
            case SCI_CALLTIPSETPOSITION: above = wParam != 0; return 0;
            case SCI_CALLTIPCANCEL: ++cancels; return 0;
            case SCI_CALLTIPSHOW:
                shows.push_back({ static_cast<DocPos>(wParam), above, xOffset, reinterpret_cast<const char*>(lParam) });
                SetWindowPos(tip, nullptr, placement.x, placement.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            default: return 0;
            }
        });
    }
    ~ZoomFixture()
    {
        DestroyWindow(tip);
        DestroyWindow(owner);
        UnregisterClassW(L"CallTip", GetModuleHandleW(nullptr));
    }
    ZoomFixture(const ZoomFixture&) = delete;
    ZoomFixture& operator=(const ZoomFixture&) = delete;

    // Replaces the editor's call-tip popup by one of this size.
    void Tip(int width, int height)
    {
        if (tip) { DestroyWindow(tip); }
        tip = CreateWindowExW(0, L"CallTip", L"", WS_POPUP, 0, 0, width, height, Globals.hwndEdit, nullptr, GetModuleHandleW(nullptr), nullptr);
        REQUIRE(tip);
        SetWindowLongPtrW(tip, 0, reinterpret_cast<LONG_PTR>(&editorInstance));
    }
    // Zooms in from 115 to 125 percent.
    void Zoom()
    {
        shows.clear();
        offsetChanges = 0;
        cancels = 0;
        app.cursorQueries = 0;
        Globals.iZoomPercent = 115;
        MsgCommand(nullptr, WM_COMMAND, MAKEWPARAM(IDM_VIEW_ZOOMIN, 0), 0);
    }
    // The pointer over the editor's client point (x, y).
    void Pointer(LONG x, LONG y) const { app.cursor = { origin.x + x, origin.y + y }; }
    Rect At(LONG x, LONG y) const { return { origin.x + x, origin.y + y, TipWidth(), TipHeight() }; }
    Rect TipRect() const { return WindowRect(tip); }
    LONG TipWidth() const { return WindowRect(tip)[2]; }
    LONG TipHeight() const { return WindowRect(tip)[3]; }

    // The one show, or none.
    struct Show { DocPos pos; bool above; int xOffset; std::string text; };
    Show const& Shown() const
    {
        REQUIRE(shows.size() == 1);
        return shows.front();
    }
    // Shown at the first visible line, above it and scrolled off the margin, the scrolling restored afterwards.
    void CheckUpperLeft() const
    {
        CHECK(Shown().pos == 100);
        CHECK(Shown().above);
        CHECK(Shown().xOffset == -4);
        CHECK(xOffset == 120);
        CHECK(offsetChanges == 2);
    }
    // Shown below the caret, the scrolling untouched.
    void CheckAtCaret() const
    {
        CHECK(Shown().pos == 400);
        CHECK_FALSE(Shown().above);
        CHECK(offsetChanges == 0);
    }

    char editorInstance = 0;
    HWND owner = nullptr;
    HWND tip = nullptr;
    POINT origin = {};
    POINT placement = {};
    DocPos currentPos = 400;
    POINT caret = { 100, 100 };
    bool caretLineVisible = true;
    int xOffset = 120;
    int offsetChanges = 0;
    bool above = false;
    int cancels = 0;
    std::vector<Show> shows;
};

}

TEST_CASE("The zoom indicator position loads 0 to 3 from the settings and falls back to the upper left", "[notepad3][zoom]")
{
    TemporaryDirectory const directory(L"np3-zoom-");
    Paths.IniFile = (directory.path / L"Notepad3.ini").wstring();
    REQUIRE(IniFileSetString(Paths.IniFile.c_str(), L"Settings2", L"IMEInteraction", L"0")); // no Scintilla to ask
    auto const load = []() {
        Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_MOUSE;
        LoadSettings();
        MRU_Destroy(Globals.pFileMRU);
        MRU_Destroy(Globals.pMRUfind);
        MRU_Destroy(Globals.pMRUreplace);
        return static_cast<int>(Settings2.ZoomTooltipPosition);
    };
    CHECK(load() == 0);
    for (int const value : { -1, 0, 1, 2, 3, 4, INT_MAX }) {
        CAPTURE(value);
        REQUIRE(IniFileSetString(Paths.IniFile.c_str(), L"Settings2", L"ZoomTooltipPosition", std::to_wstring(value).c_str()));
        CHECK(load() == ((value >= 0 && value <= 3) ? value : 0));
    }
}

TEST_CASE("At the upper left the zoom indicator shows the percentage at the first visible line", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_UPPER_LEFT;
    fixture.Zoom();
    fixture.CheckUpperLeft();
    CHECK(fixture.Shown().text == "Zoom: 125%");
    CHECK(app.cursorQueries == 0);
}

TEST_CASE("A zoom indicator timeout below eight timer cycles only cancels the call-tip", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    constexpr int threshold = USER_TIMER_MINIMUM << 4; // _MQ_TIMER_CYCLE << 3
    Settings2.ZoomTooltipTimeout = GENERATE(0, threshold - 1);
    fixture.above = true;
    fixture.Zoom();
    CHECK(fixture.shows.empty());
    CHECK(fixture.cancels == 1);
    CHECK_FALSE(fixture.above);
    CHECK(fixture.offsetChanges == 0);
    Settings2.ZoomTooltipTimeout = threshold;
    fixture.Zoom();
    fixture.CheckUpperLeft();
}

TEST_CASE("At the caret the zoom indicator shows below a caret in the text area, else at the upper left", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_CARET;
    fixture.Zoom();
    fixture.CheckAtCaret();

    struct Case { const char* name; POINT caret; bool lineVisible; } const fallbacks[] = {
        { "above the text", { 100, -1 }, true },
        { "left of the text, in the margins", { 37, 100 }, true },
        { "at the right margin", { 632, 100 }, true },
        { "below the text", { 100, 480 }, true },
        { "in a folded line", { 100, 100 }, false },
    };
    for (Case const& c : fallbacks) {
        CAPTURE(c.name);
        fixture.caret = c.caret;
        fixture.caretLineVisible = c.lineVisible;
        fixture.Zoom();
        fixture.CheckUpperLeft();
    }
    fixture.caret = { 100, 100 };
    fixture.caretLineVisible = true;
    REQUIRE(SetWindowPos(Globals.hwndEdit, nullptr, 0, 0, 20, 20, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
    fixture.Zoom();
    INFO("no text area between the margins");
    fixture.CheckUpperLeft();
}

TEST_CASE("At the mouse the zoom indicator measures at the caret and moves next to the pointer", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_MOUSE;
    fixture.Tip(120, 32);
    fixture.Pointer(300, 240);

    SECTION("Below and right of the pointer, by 4 pixels")
    {
        fixture.Zoom();
        fixture.CheckAtCaret();
        CHECK(app.cursorQueries == 1);
        CHECK(fixture.TipRect() == fixture.At(304, 244));
    }
    SECTION("Wherever the caret is")
    {
        struct Case { const char* name; POINT caret; bool lineVisible; } const carets[] = {
            { "left of the text, in virtual space", { -100, 100 }, true },
            { "above the text", { -100, -1 }, true },
            { "in a folded line", { 100, 100 }, false },
        };
        for (Case const& c : carets) {
            CAPTURE(c.name);
            fixture.caret = c.caret;
            fixture.caretLineVisible = c.lineVisible;
            fixture.Zoom();
            fixture.CheckAtCaret();
            CHECK(fixture.TipRect() == fixture.At(304, 244));
        }
    }
    SECTION("In an empty document")
    {
        fixture.currentPos = 0;
        fixture.Pointer(500, 400);
        fixture.Zoom();
        CHECK(fixture.Shown().pos == 0);
        CHECK(fixture.TipRect() == fixture.At(504, 404));
    }
    SECTION("Left of and above a pointer near the text area's lower right")
    {
        fixture.Pointer(630, 478);
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(506, 442));
    }
    SECTION("By the editor's DPI")
    {
        app.dpi = 192;
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(308, 248));
    }
    SECTION("Flipped before kept in the work area")
    {
        app.workArea = RECT{ fixture.origin.x, fixture.origin.y, fixture.origin.x + 400, fixture.origin.y + 480 };
        fixture.Pointer(398, 478);
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(274, 442));
    }
}

TEST_CASE("Without a pointer over the text the mouse setting shows the zoom indicator at the caret", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_MOUSE;
    fixture.Tip(120, 32);
    fixture.Pointer(300, 240);

    // Scintilla places the tip at the screen's origin; it is kept over the editor.
    SECTION("Outside the editor")
    {
        fixture.Pointer(700, 240);
        fixture.Zoom();
        fixture.CheckAtCaret();
        CHECK(fixture.TipRect() == fixture.At(0, 0));
    }
    SECTION("Over the margins")
    {
        fixture.Pointer(10, 100);
        fixture.Zoom();
        fixture.CheckAtCaret();
        CHECK(fixture.TipRect() == fixture.At(0, 0));
    }
    SECTION("Outside the editor, with the caret outside the text")
    {
        fixture.Pointer(700, 240);
        fixture.caret.y = -1;
        fixture.Zoom();
        fixture.CheckUpperLeft();
    }
    SECTION("A failed pointer query")
    {
        app.cursorFails = true;
        fixture.Zoom();
        fixture.CheckAtCaret();
        CHECK(fixture.TipRect() == fixture.At(0, 0));
    }
    SECTION("A failed conversion to client coordinates")
    {
        app.screenToClientFails = true;
        fixture.Zoom();
        fixture.CheckAtCaret();
        CHECK(fixture.TipRect() == fixture.At(0, 0));
    }
}

TEST_CASE("At the upper right the zoom indicator moves to the text area's corner on every zoom", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_UPPER_RIGHT;
    HWND const otherTip = CreateWindowExW(0, L"CallTip", L"", WS_POPUP, 10, 20, 96, 24, Globals.hwndEdit, nullptr, GetModuleHandleW(nullptr), nullptr);
    HWND const otherOwner = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    HWND const foreignTip = CreateWindowExW(0, L"CallTip", L"", WS_POPUP, 30, 40, 96, 24, otherOwner, nullptr, GetModuleHandleW(nullptr), nullptr);
    REQUIRE(otherTip);
    REQUIRE(foreignTip);
    SetWindowLongPtrW(foreignTip, 0, reinterpret_cast<LONG_PTR>(&fixture.editorInstance));
    HWND const active = GetActiveWindow();
    HWND const focus = GetFocus();

    fixture.Zoom();
    fixture.CheckUpperLeft();
    CHECK(fixture.TipRect() == fixture.At(632 - 96 - 4, 4));
    fixture.Zoom();
    CHECK(fixture.TipRect() == fixture.At(632 - 96 - 4, 4));
    CHECK(WindowRect(otherTip) == Rect{ 10, 20, 96, 24 });
    CHECK(WindowRect(foreignTip) == Rect{ 30, 40, 96, 24 });
    CHECK_FALSE(IsWindowVisible(fixture.tip));
    CHECK(GetActiveWindow() == active);
    CHECK(GetFocus() == focus);

    fixture.Tip(120, 32);
    app.dpi = 192;
    fixture.Zoom();
    CHECK(fixture.TipRect() == fixture.At(632 - 120 - 8, 8));
    app.dpi = USER_DEFAULT_SCREEN_DPI;

    app.workArea = RECT{ 0, 0, fixture.origin.x + 600, fixture.origin.y + 400 };
    fixture.Zoom();
    CHECK(fixture.TipRect() == fixture.At(600 - 120, 4));
    app.monitorInfoFails = true;
    fixture.Zoom();
    CHECK(fixture.TipRect() == fixture.At(632 - 120 - 4, 4));

    DestroyWindow(foreignTip);
    DestroyWindow(otherOwner);
    DestroyWindow(otherTip);
}

TEST_CASE("A zoom indicator Scintilla places beyond the editor or the work area moves back over the editor", "[notepad3][zoom]")
{
    ZoomFixture fixture;
    Settings2.ZoomTooltipPosition = ZOOM_TOOLTIP_POSITION::ZOOM_TOOLTIP_UPPER_LEFT;
    fixture.Tip(120, 32);
    app.workArea = RECT{ 0, 0, fixture.origin.x + 700, fixture.origin.y + 580 };

    SECTION("Beyond the editor's right edge")
    {
        fixture.placement = { fixture.origin.x + 700, fixture.origin.y + 50 };
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(640 - 120, 50));
    }
    SECTION("Over the editor inside the work area")
    {
        fixture.placement = { fixture.origin.x + 200, fixture.origin.y + 50 };
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(200, 50));
    }
    SECTION("Wider than the editor")
    {
        fixture.Tip(800, 32);
        fixture.placement = { fixture.origin.x + 650, fixture.origin.y + 50 };
        fixture.Zoom();
        CHECK(fixture.TipRect() == fixture.At(700 - 800, 50));
    }
}
