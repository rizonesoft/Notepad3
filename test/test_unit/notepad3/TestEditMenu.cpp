#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "SciLexer.h"
#include <catch_amalgamated.hpp>

TEST_CASE("Swap is enabled only over a selection, with something to paste, in a writable document", "[notepad3][menu]")
{
    bool selection = true;
    bool canPaste = true;
    bool readOnly = false;
    bool enabled = false;
    SECTION("A selection and a clipboard") { enabled = true; }
    SECTION("No selection") { selection = false; }
    SECTION("Nothing to paste") { canPaste = false; }
    SECTION("A read-only document") { readOnly = true; }

    scintilla.Install([&](UINT message, WPARAM, LPARAM) -> LRESULT {
        switch (message) {
        case SCI_GETSELECTIONEMPTY: return !selection;
        case SCI_CANPASTE: return canPaste;
        case SCI_GETREADONLY: return readOnly;
        case SCI_GETSELECTIONS: return 1;
        case SCI_GETLEXER: return SCLEX_NULL;
        default: return 0;
        }
    });
    HMENU const bar = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    REQUIRE(bar);
    Globals.hMainMenu = bar;
    MsgInitMenu(nullptr, reinterpret_cast<WPARAM>(bar), 0);
    CHECK(!(GetMenuState(bar, IDM_EDIT_SWAP, MF_BYCOMMAND) & MF_GRAYED) == enabled);
    DestroyMenu(bar);
}

TEST_CASE("The read-only file check shows the last known state without querying the file", "[notepad3][menu]")
{
    bool known = false;
    SECTION("Read-only") { known = true; }
    SECTION("Writable") {}

    scintilla.Install([](UINT message, WPARAM, LPARAM) -> LRESULT {
        switch (message) {
        case SCI_GETSELECTIONS: return 1;
        case SCI_GETLEXER: return SCLEX_NULL;
        default: return 0;
        }
    });
    Paths.CurrentFile = L"\\\\offline\\share\\file.txt";
    bool queried = false;
    app.onQuery = [&] { queried = true; };
    HMENU const bar = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    REQUIRE(bar);
    Globals.hMainMenu = bar;
    s_fileWatch.readOnly = known;
    MsgInitMenu(nullptr, reinterpret_cast<WPARAM>(bar), 0);
    s_fileWatch.readOnly = false;
    CHECK_FALSE(queried); // a query blocks while an offline share does not answer
    CHECK(((GetMenuState(bar, IDM_FILE_READONLY, MF_BYCOMMAND) & MF_CHECKED) != 0) == known);
    DestroyMenu(bar);
}
