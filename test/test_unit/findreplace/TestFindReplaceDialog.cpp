#include "FindReplaceFakes.h"
#include "../dialogs/DialogsFakes.h"
#include "FindReplace.h"
#include "Notepad3.h"
#include "resource.h"
#include <catch_amalgamated.hpp>
#include <string>

namespace {

using TextFault = FindReplaceFakes::TextFault;

// The find or replace dialog of FindReplaceShowDialog, from the templates of the test executable, hidden and
// on an empty document. The copy of the selection on its first command is off unless a test asks for it.
class Dialog {
public:
    explicit Dialog(bool replace)
    {
        ResetDialogsFakes();
        ResetFindReplaceFakes();
        InstallDialogDocument();
        FindReplaceShowDialog(replace);
        REQUIRE(Globals.hwndDlgFindReplace);
        Globals.bFindReplCopySelOrClip = false;
    }
    ~Dialog()
    {
        if (IsWindow(Globals.hwndDlgFindReplace)) { DestroyWindow(Globals.hwndDlgFindReplace); }
        g_flagMatchText = 0;
        ReleaseEFR(&Settings.EFR_Data);
        FindReplaceRelease();
    }
    Dialog(const Dialog&) = delete;
    Dialog& operator=(const Dialog&) = delete;

    static HWND Window() { return Globals.hwndDlgFindReplace; }
    static std::wstring Text(int id)
    {
        WCHAR text[512] = L"";
        GetDlgItemTextW(Window(), id, text, ARRAYSIZE(text));
        return text;
    }
    static void SetText(int id, const std::wstring& text) { REQUIRE(SetDlgItemTextW(Window(), id, text.c_str())); }
    static void Check(int id, bool checked) { CheckDlgButton(Window(), id, checked ? BST_CHECKED : BST_UNCHECKED); }
    static void Command(int id, int code = 0)
    {
        SendMessageW(Window(), WM_COMMAND, MAKEWPARAM(id, code), reinterpret_cast<LPARAM>(GetDlgItem(Window(), id)));
    }
};

void Fault(TextFault fault, int id)
{
    findReplace.textFault = fault;
    findReplace.textFaultId = id;
}

}

TEST_CASE("With the dialog open, preparing takes its boxes and options into the settings", "[findreplace][dialog]")
{
    SECTION("The replace dialog sets the pattern, the replacement and the options")
    {
        Dialog const dialog(true);
        Dialog::SetText(IDC_FINDTEXT, L"new find");
        Dialog::SetText(IDC_REPLACETEXT, L"new replacement");
        Dialog::Check(IDC_FINDCASE, true);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.chFindPattern == L"new find");
        CHECK(Settings.EFR_Data.chReplaceTemplate == L"new replacement");
        CHECK((Settings.EFR_Data.fuFlags & SCFIND_MATCHCASE) != 0);
        CHECK(Settings.EFR_Data.bStateChanged);

        // the delayed mark-all command syncs and resets the change state
        Dialog::Command(IDT_TIMER_CALLBACK_MRKALL);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK_FALSE(Settings.EFR_Data.bStateChanged);
        Dialog::Check(IDC_FINDCASE, false);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.bStateChanged);
        CHECK((Settings.EFR_Data.fuFlags & SCFIND_MATCHCASE) == 0);

        std::wstring const longFind(255, L'f');
        std::wstring const longReplace(255, L'r');
        Dialog::SetText(IDC_FINDTEXT, longFind);
        Dialog::SetText(IDC_REPLACETEXT, longReplace);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.chFindPattern == longFind);
        CHECK(Settings.EFR_Data.chReplaceTemplate == longReplace);
    }
    SECTION("The find dialog keeps the replacement")
    {
        Dialog const dialog(true);
        Dialog::SetText(IDC_REPLACETEXT, L"kept");
        FindReplaceShowDialog(false);
        REQUIRE(GetDlgItem(Dialog::Window(), IDC_REPLACETEXT) == nullptr);
        Dialog::SetText(IDC_FINDTEXT, L"");
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.chFindPattern.empty());
        CHECK(Settings.EFR_Data.chReplaceTemplate == L"kept");
    }
    SECTION("Regular expression search sets the regex flag and clears wildcard search")
    {
        Dialog const dialog(false);
        Dialog::Check(IDC_WILDCARDSEARCH, true);
        Dialog::Check(IDC_FINDREGEXP, true);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.bRegExprSearch);
        CHECK((Settings.EFR_Data.fuFlags & SCFIND_REGEXP) != 0);
        CHECK_FALSE(Settings.EFR_Data.bWildcardSearch);
        CHECK(IsDlgButtonChecked(Dialog::Window(), IDC_WILDCARDSEARCH) == BST_UNCHECKED);
    }
    SECTION("A command-line pattern replaces the dialog's pattern and sets the search mode")
    {
        Dialog const dialog(true);
        Dialog::SetText(IDC_FINDTEXT, L"visible");
        SetFindPattern(L"command pattern");
        g_flagMatchText = 4 | 8 | 16 | 32;
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        CHECK(Settings.EFR_Data.chFindPattern == L"command pattern");
        CHECK((Settings.EFR_Data.fuFlags & (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL)) ==
              (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL));
        CHECK(Settings.EFR_Data.bTransformBS);
        CHECK(Settings.EFR_Data.bRegExprSearch);
    }
}

TEST_CASE("A dialog box that cannot be read fails the preparation and keeps the settings", "[findreplace][dialog]")
{
    Dialog const dialog(true);
    Dialog::SetText(IDC_FINDTEXT, L"visible");
    Dialog::SetText(IDC_REPLACETEXT, L"visible replacement");
    REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
    Dialog::SetText(IDC_FINDTEXT, L"changed");
    int const before = findReplace.diagnostics;

    SECTION("A failed read of the replacement") { Fault(TextFault::Read, IDC_REPLACETEXT); }
    SECTION("A failed read of the pattern") { Fault(TextFault::Read, IDC_FINDTEXT); }
    SECTION("A read shorter than the length") { Fault(TextFault::ShortRead, IDC_FINDTEXT); }
    SECTION("A text that grows while it is read") { Fault(TextFault::Grow, IDC_FINDTEXT); }
    SECTION("A missing find box") { DestroyWindow(GetDlgItem(Dialog::Window(), IDC_FINDTEXT)); }

    CHECK(FindReplacePrepare() == nullptr);
    CHECK(findReplace.diagnostics == before + 1);
    CHECK(Settings.EFR_Data.chFindPattern == L"visible");
    CHECK(Settings.EFR_Data.chReplaceTemplate == L"visible replacement");
}

TEST_CASE("Opening the find box copies the selection, or else the pattern as typed", "[findreplace][dialog]")
{
    Dialog const dialog(false);
    Dialog::SetText(IDC_FINDTEXT, L"visible");
    REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
    int const before = findReplace.diagnostics;
    Globals.bFindReplCopySelOrClip = true;

    SECTION("The selection is converted from UTF-8")
    {
        findReplace.selection = "text \xc3\xa9";
        Dialog::Command(IDC_FINDTEXT, CBN_EDITCHANGE);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"text \u00e9");
        CHECK(findReplace.diagnostics == before);
    }
    SECTION("A failed conversion of the selection keeps the box")
    {
        int const failure = GENERATE(1, 2);
        CAPTURE(failure);
        findReplace.selection = std::string(255, 'a');
        findReplace.failMultiByteAt = failure;
        Dialog::Command(IDC_FINDTEXT, CBN_EDITCHANGE);
        CHECK(findReplace.failMultiByteAt == 0);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"visible");
        CHECK(findReplace.diagnostics == before + 1);
    }
    SECTION("A box that refuses the text keeps it")
    {
        findReplace.selection = "selection";
        Fault(TextFault::Set, IDC_FINDTEXT);
        Dialog::Command(IDC_FINDTEXT, CBN_EDITCHANGE);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"visible");
        CHECK(findReplace.diagnostics == before + 1);
    }
    SECTION("Without a selection, a wildcard pattern stays as typed")
    {
        Dialog::SetText(IDC_FINDTEXT, L"*.txt");
        Dialog::Check(IDC_WILDCARDSEARCH, true);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        Globals.bFindReplCopySelOrClip = true;
        Dialog::Command(IDC_FINDTEXT, CBN_EDITCHANGE);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"*.txt");
        CHECK(findReplace.diagnostics == before);
    }
    SECTION("Without a selection, a failed conversion of the pattern keeps the box")
    {
        int const failure = GENERATE(1, 2);
        CAPTURE(failure);
        findReplace.failWideCharAt = failure;
        Dialog::Command(IDC_FINDTEXT, CBN_EDITCHANGE);
        CHECK(findReplace.failWideCharAt == 0);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"visible");
        CHECK(findReplace.diagnostics == before + 1);
    }
    CHECK_FALSE(Globals.bFindReplCopySelOrClip);
}

TEST_CASE("Save find puts the selection into the find box when its command is enabled", "[findreplace][dialog]")
{
    HMENU const menu = CreateMenu();
    REQUIRE(menu);
    REQUIRE(AppendMenuW(menu, MF_STRING, IDM_EDIT_SAVEFIND, L"Save find"));
    Globals.hMainMenu = menu;
    {
        Dialog const dialog(false);
        Dialog::SetText(IDC_FINDTEXT, L"visible");
        Dialog::Check(IDC_FINDREGEXP, true);
        REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
        findReplace.selection = "saved selection";

        SECTION("A disabled command keeps the pattern")
        {
            EnableMenuItem(menu, IDM_EDIT_SAVEFIND, MF_BYCOMMAND | MF_GRAYED);
            Dialog::Command(IDACC_SAVEFIND);
            CHECK(findReplace.mruAdded.empty());
            CHECK(Dialog::Text(IDC_FINDTEXT) == L"visible");
        }
        SECTION("An enabled command saves the selection to the history and searches it as text")
        {
            Dialog::Command(IDACC_SAVEFIND);
            CHECK(findReplace.mruAdded == std::vector<std::wstring>{ L"saved selection" });
            CHECK(Dialog::Text(IDC_FINDTEXT) == L"saved selection");
            REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
            CHECK(Settings.EFR_Data.chFindPattern == L"saved selection");
            CHECK((Settings.EFR_Data.fuFlags & SCFIND_REGEXP) == 0);
        }
        CHECK(IsDlgButtonChecked(Dialog::Window(), IDC_FINDREGEXP) == BST_UNCHECKED);
    }
    Globals.hMainMenu = nullptr;
    DestroyMenu(menu);
}

TEST_CASE("Mark occurrences enables Focused View, or disables it and clears the marks", "[findreplace][dialog]")
{
    Dialog const dialog(false);
    HWND const focusedView = GetDlgItem(Dialog::Window(), IDC_TOGGLE_VISIBILITY);
    Dialog::Check(IDC_ALL_OCCURRENCES, true);
    Dialog::Command(IDC_ALL_OCCURRENCES);
    CHECK(IsWindowEnabled(focusedView));

    int const clears = findReplace.indicatorClears;
    Dialog::Check(IDC_ALL_OCCURRENCES, false);
    Dialog::Command(IDC_ALL_OCCURRENCES);
    CHECK_FALSE(IsWindowEnabled(focusedView));
    CHECK(findReplace.indicatorClears > clears);

    // a dialog that cannot be read changes nothing
    int const before = findReplace.diagnostics;
    Fault(TextFault::Read, IDC_FINDTEXT);
    Dialog::Check(IDC_ALL_OCCURRENCES, true);
    Dialog::Command(IDC_ALL_OCCURRENCES);
    CHECK_FALSE(IsWindowEnabled(focusedView));
    CHECK(findReplace.diagnostics == before + 1);
}

TEST_CASE("Switching between find and replace keeps the pattern, unless the dialog cannot be read", "[findreplace][dialog]")
{
    Dialog const dialog(false);
    Dialog::SetText(IDC_FINDTEXT, L"visible");
    HWND const find = Dialog::Window();

    SECTION("A failed read keeps the find dialog")
    {
        int const before = findReplace.diagnostics;
        Fault(TextFault::Read, IDC_FINDTEXT);
        FindReplaceShowDialog(true);
        CHECK(Dialog::Window() == find);
        CHECK(GetDlgItem(find, IDC_REPLACE) == nullptr);
        CHECK(findReplace.diagnostics > before);
        CHECK_FALSE(Globals.bFindReplCopySelOrClip);
    }
    SECTION("The replace dialog opens with the pattern")
    {
        FindReplaceShowDialog(true);
        CHECK_FALSE(IsWindow(find));
        REQUIRE(Dialog::Window());
        CHECK(GetDlgItem(Dialog::Window(), IDC_REPLACE) != nullptr);
        CHECK(Dialog::Text(IDC_FINDTEXT) == L"visible");
        CHECK(Settings.EFR_Data.chFindPattern == L"visible");
    }
}

TEST_CASE("Closing the dialog keeps its texts in the settings, also after a command-line search", "[findreplace][dialog]")
{
    Dialog const dialog(true);
    Dialog::SetText(IDC_FINDTEXT, L"visible");
    Dialog::SetText(IDC_REPLACETEXT, L"visible replacement");
    SetFindPattern(L"command pattern");
    g_flagMatchText = 4 | 8 | 16 | 32;
    REQUIRE(FindReplacePrepare() == &Settings.EFR_Data);
    CHECK(Settings.EFR_Data.chFindPattern == L"command pattern");

    DestroyWindow(Dialog::Window());
    CHECK(Globals.hwndDlgFindReplace == nullptr);
    CHECK(Settings.EFR_Data.chFindPattern == L"visible");
    CHECK(Settings.EFR_Data.chReplaceTemplate == L"visible replacement");
    CHECK(findReplace.mruAdded.empty());
}
