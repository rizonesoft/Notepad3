#include "AppFakes.h"
#include "Edit.h"
#include "Encoding.h"
#include "FindReplace.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// The edit control's notifications on a document with a selection; what the product posts to the edit window is
// collected from a message-only window standing in for it.
class NotificationFixture {
public:
    NotificationFixture()
        : previousEditWindow(g_hwndEditWindow), previousHwndEdit(Globals.hwndEdit), previousBuffer(s_SelectionBuffer),
          editWindow(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr))
    {
        REQUIRE(editWindow);
        g_hwndEditWindow = editWindow;
        Globals.hwndEdit = editWindow;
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
            case SCI_GETTEXTLENGTH: return textLength.value_or(static_cast<DocPos>(text.size()));
            case SCI_GETTEXT: {
                if (onTextRead) {
                    auto callback = std::move(onTextRead);
                    onTextRead = nullptr;
                    callback();
                }
                size_t const count = std::min<size_t>(static_cast<size_t>(wParam), text.size());
                auto* const output = reinterpret_cast<char*>(lParam);
                std::memcpy(output, text.data(), count);
                output[count] = '\0';
                return static_cast<LRESULT>(count);
            }
            case SCI_GETMODEVENTMASK:
                if (onMaskRead) {
                    auto callback = std::move(onMaskRead);
                    onMaskRead = nullptr;
                    callback();
                }
                return eventMask;
            case SCI_SETMODEVENTMASK: eventMask = static_cast<int>(wParam); return 0;
            case SCI_GETDOCPOINTER:
                if (onDocumentRead) {
                    auto callback = std::move(onDocumentRead);
                    onDocumentRead = nullptr;
                    callback();
                }
                return document;
            case SCI_GETEOLMODE:
                if (onEolRead) {
                    auto callback = std::move(onEolRead);
                    onEolRead = nullptr;
                    callback();
                }
                return eolMode;
            case SCI_CONVERTEOLS:
                if (onConvert) { onConvert(); }
                return 0;
            case SCI_GETLINECOUNT:
                if (onLineCount) { onLineCount(); }
                return 0;
            default: return 0;
            }
        });
    }
    ~NotificationFixture()
    {
        FreeMem(s_SelectionBuffer);
        s_SelectionBuffer = previousBuffer;
        g_hwndEditWindow = previousEditWindow;
        Globals.hwndEdit = previousHwndEdit;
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
    std::string text;
    std::optional<DocPos> textLength;
    bool multiSelection = false;
    char charAt = '\0';
    int status = SC_STATUS_OK;
    int eventMask = EVM_None;
    int eolMode = SC_EOL_CRLF;
    sptr_t document = 1;
    std::function<void()> onMaskRead;
    std::function<void()> onDocumentRead;
    std::function<void()> onEolRead;
    std::function<void()> onTextRead;
    std::function<void()> onConvert;
    std::function<void()> onLineCount;
    std::vector<std::string> insertions;

private:
    HWND const previousEditWindow;
    HWND const previousHwndEdit;
    char* const previousBuffer;
    HWND const editWindow;
};

}

TEST_CASE("Text changes and suppressed notification regions advance the document revision", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    ULONGLONG const before = Globals.documentRevision;
    bool advances = true;
    SECTION("An insertion") { NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x"); }
    SECTION("A deletion during a multi-step undo")
    {
        NotificationFixture::Notify(SC_MOD_DELETETEXT | SC_PERFORMED_UNDO | SC_MULTISTEPUNDOREDO, "x");
    }
    SECTION("A notification-suppressed region")
    {
        int const mask = DisableDocChangeNotification();
        ULONGLONG const suppressed = Globals.documentRevision;
        CHECK(suppressed != before);
        EnableDocChangeNotification(mask);
        CHECK(Globals.documentRevision != suppressed);
    }
    SECTION("A forced dirty request of an already dirty document")
    {
        SetSaveNeeded(true);
        ULONGLONG const dirty = Globals.documentRevision;
        SetSaveNeeded(true);
        CHECK(Globals.documentRevision != dirty);
    }
    SECTION("Marking occurrences")
    {
        Settings.MarkOccurrences = true;
        EditMarkAllOccurrences(nullptr, true);
        advances = false;
    }
    SECTION("A notification without a text change")
    {
        NotificationFixture::Notify(SC_MOD_BEFOREINSERT);
        advances = false;
    }
    CHECK((Globals.documentRevision != before) == advances);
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
