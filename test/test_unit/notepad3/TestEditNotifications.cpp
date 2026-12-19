#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <vector>

namespace {

// The edit control's notifications on a document with a selection; what the product posts to the edit window is
// collected from a message-only window standing in for it.
class NotificationFixture {
public:
    NotificationFixture()
        : previousEditWindow(g_hwndEditWindow), previousBuffer(s_SelectionBuffer),
          editWindow(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr))
    {
        REQUIRE(editWindow);
        g_hwndEditWindow = editWindow;
        s_SelectionBuffer = static_cast<char*>(AllocMem(128, HEAP_ZERO_MEMORY));
        REQUIRE(s_SelectionBuffer);
        Settings2.UndoTransactionTimeout = 0;
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            switch (message) {
            case SCI_GETSELECTIONS: return multiSelection ? 2 : 1;
            case SCI_GETSELTEXT: return static_cast<LRESULT>(selection.size());
            case SCI_GETRANGEPOINTER: return reinterpret_cast<LRESULT>(selection.c_str());
            case SCI_GETCHARAT: return charAt;
            case SCI_CHANGEINSERTION:
                insertions.emplace_back(reinterpret_cast<const char*>(lParam), static_cast<size_t>(wParam));
                return 0;
            case SCI_GETSTATUS: return status;
            case SCI_SETSTATUS: status = static_cast<int>(wParam); return 0;
            default: return 0;
            }
        });
    }
    ~NotificationFixture()
    {
        FreeMem(s_SelectionBuffer);
        s_SelectionBuffer = previousBuffer;
        g_hwndEditWindow = previousEditWindow;
        DestroyWindow(editWindow);
    }
    NotificationFixture(const NotificationFixture&) = delete;
    NotificationFixture& operator=(const NotificationFixture&) = delete;

    static void Notify(int modificationType, const char* text = nullptr, DocPos position = 0)
    {
        SCNotification scn = {};
        scn.nmhdr.idFrom = IDC_EDIT;
        scn.nmhdr.code = SCN_MODIFIED;
        scn.modificationType = modificationType;
        scn.position = position;
        scn.text = text;
        scn.length = text ? static_cast<Sci_Position>(strlen(text)) : 0;
        MsgNotify(nullptr, 0, reinterpret_cast<LPARAM>(&scn));
    }

    // Types a character over the selection: Scintilla saves the selection, then checks the insertion.
    static void Type(const char* character)
    {
        Notify(SC_MOD_BEFOREINSERT);
        Notify(SC_MOD_INSERTCHECK, character);
    }

    // The messages posted to the edit window, in order.
    std::vector<UINT> Posted() const
    {
        std::vector<UINT> messages;
        MSG msg;
        while (PeekMessageW(&msg, editWindow, 0, 0, PM_REMOVE)) { messages.push_back(msg.message); }
        return messages;
    }

    std::string selection;
    bool multiSelection = false;
    char charAt = '\0';
    int status = SC_STATUS_OK;
    std::vector<std::string> insertions;

private:
    HWND const previousEditWindow;
    char* const previousBuffer;
    HWND const editWindow;
};

}

TEST_CASE("A typed quote or bracket encloses the selection", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    Settings.AutoCloseQuotes = true;
    Settings.AutoCloseBrackets = true;
    auto const [selection, typed, expected] = GENERATE(table<std::string, std::string, std::string>({
        { "word", "\"", "\"word\"" },
        { "word", "'", "'word'" },
        { "word", "[", "[word]" },
        { "", "(", "()" },
        { "", "`", "``" } }));
    fixture.selection = selection;
    NotificationFixture::Type(typed.c_str());
    CHECK(fixture.insertions == std::vector<std::string>{ expected });
    // an empty pair puts the caret between the two
    std::vector<UINT> const left = expected.size() == 2 ? std::vector<UINT>{ SCI_CHARLEFT } : std::vector<UINT>{};
    CHECK(fixture.Posted() == left);
}

TEST_CASE("A selection that was a multi-selection is replaced by the typed character alone", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    Settings.AutoCloseBrackets = true;
    fixture.selection = "word";
    fixture.multiSelection = true;
    NotificationFixture::Notify(SC_MOD_BEFOREINSERT);
    fixture.multiSelection = false;
    NotificationFixture::Notify(SC_MOD_INSERTCHECK, "[");
    CHECK(fixture.insertions == std::vector<std::string>{ "[" });
}

TEST_CASE("The selection buffer grows for a long selection, and keeps its block when it cannot", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    Settings.AutoCloseBrackets = true;
    fixture.selection = std::string(299, 'x');

    SECTION("Grown")
    {
        NotificationFixture::Type("{");
        CHECK(fixture.insertions == std::vector<std::string>{ "{" + fixture.selection + "}" });
    }
    SECTION("A failed reallocation inserts only the typed character")
    {
        char* const before = s_SelectionBuffer;
        app.failReAlloc = true;
        NotificationFixture::Type("{");
        CHECK(fixture.insertions == std::vector<std::string>{ "{" });
        CHECK(s_SelectionBuffer == before);
    }
}

TEST_CASE("Deleting an opening quote or bracket deletes its closing partner", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    auto const [quotes, brackets, deleted, after, pair] = GENERATE(table<bool, bool, std::string, char, bool>({
        { false, true, "[", ']', true },
        { false, true, "{", '}', true },
        { false, true, "(", ')', true },
        { false, true, "{", ')', false },
        { false, true, "(", '}', false },
        { false, true, "\"", '"', false },
        { false, false, "{", '}', false },
        { true, false, "\"", '"', true },
        { true, false, "'", '\'', true } }));
    Settings.AutoCloseQuotes = quotes;
    Settings.AutoCloseBrackets = brackets;
    fixture.charAt = after;
    NotificationFixture::Notify(SC_MOD_DELETETEXT, deleted.c_str(), 7);
    std::vector<UINT> const expected = pair ? std::vector<UINT>{ SCI_CHARRIGHT, SCI_DELETEBACK } : std::vector<UINT>{};
    CHECK(fixture.Posted() == expected);
}

TEST_CASE("A Scintilla failure is reported once by its kind until an edit rearms the report", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    _ReportEditFailure(true);

    fixture.status = SC_STATUS_BADALLOC;
    _ReportEditFailure();
    CHECK(fixture.status == SC_STATUS_OK);
    fixture.status = SC_STATUS_BADALLOC;
    _ReportEditFailure();
    CHECK(fixture.status == SC_STATUS_OK);
    REQUIRE(app.errors.size() == 1);
    CHECK(app.errors[0].context == L"Edit");
    CHECK(app.errors[0].error == ERROR_NOT_ENOUGH_MEMORY);

    NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    fixture.status = SC_STATUS_FAILURE;
    _ReportEditFailure();
    CHECK(fixture.status == SC_STATUS_OK);
    REQUIRE(app.errors.size() == 2);
    CHECK(app.errors[1].error == ERROR_INTERNAL_ERROR);

    // a warning is no failure
    _ReportEditFailure(true);
    fixture.status = SC_STATUS_WARN_REGEX;
    _ReportEditFailure();
    CHECK(fixture.status == SC_STATUS_WARN_REGEX);
    CHECK(app.errors.size() == 2);
}
