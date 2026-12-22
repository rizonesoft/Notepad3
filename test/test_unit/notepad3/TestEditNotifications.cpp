#include "AppFakes.h"
#include "DocumentSaveCoordinator.h"
#include "Edit.h"
#include "Encoding.h"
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

struct RevisionSaveWork : DocumentSaveWork {
    RevisionSaveWork(HANDLE started, HANDLE release, DocumentSaveSnapshot snapshot)
        : started(started), release(release), snapshot(std::move(snapshot)) {}

    void Execute() noexcept override
    {
        SetEvent(started);
        waitResult = WaitForSingleObject(release, 10000);
        bytesIntact = snapshot.length == 3 && std::memcmp(snapshot.bytes.get(), "a\0b", 3) == 0;
    }

    HANDLE started;
    HANDLE release;
    DocumentSaveSnapshot snapshot;
    DWORD waitResult = WAIT_FAILED;
    bool bytesIntact = false;
};

struct SnapshotFileWork : DocumentSaveWork {
    SnapshotFileWork(HANDLE started, HANDLE release, std::wstring path, DocumentSaveSnapshot snapshot, bool utf16 = false)
        : started(started), release(release), path(std::move(path)), snapshot(std::move(snapshot)), utf16(utf16) {}

    void Execute() noexcept override
    {
        SetEvent(started);
        waitResult = WaitForSingleObject(release, 10000);
        if (waitResult != WAIT_OBJECT_0) { return; }
        WCHAR converted[64] = {};
        const char* data = snapshot.bytes.get();
        length = snapshot.length;
        if (utf16) {
            length = EditEncodeSaveUtf16(data, static_cast<DocPos>(snapshot.length), converted, ARRAYSIZE(converted), true, true);
            if (!length) {
                conversionError = GetLastError();
                return;
            }
            data = reinterpret_cast<const char*>(converted);
        }
        HandlePtr const file = MakeHandlePtr(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                                        FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!file) {
            openError = GetLastError();
            return;
        }
        writeResult = WriteFileXLWithResult(file.get(), data, length);
    }

    HANDLE started;
    HANDLE release;
    std::wstring path;
    DocumentSaveSnapshot snapshot;
    bool utf16;
    size_t length = 0;
    DWORD waitResult = WAIT_FAILED;
    DWORD openError = ERROR_SUCCESS;
    DWORD conversionError = ERROR_SUCCESS;
    FileWriteXLResult writeResult{};
};

struct LegacyConversionWork : DocumentSaveWork {
    LegacyConversionWork(HANDLE started, HANDLE release, DocumentSaveSnapshot snapshot, size_t capacity)
        : started(started), release(release), snapshot(std::move(snapshot)), capacity(capacity) {}

    void Execute() noexcept override
    {
        SetEvent(started);
        waitResult = WaitForSingleObject(release, 10000);
        if (waitResult != WAIT_OBJECT_0) { return; }
        WCHAR wide[64] = {};
        size_t const wideBytes = EditEncodeSaveUtf16(snapshot.bytes.get(), static_cast<DocPos>(snapshot.length),
                                                     wide, ARRAYSIZE(wide), false, false);
        if (wideBytes) {
            length = EditEncodeSaveCodePage(wide, wideBytes / sizeof(WCHAR), 1252, WC_NO_BEST_FIT_CHARS,
                                            output, capacity, &usedDefault);
        }
        if (!length) { error = GetLastError(); }
    }

    HANDLE started;
    HANDLE release;
    DocumentSaveSnapshot snapshot;
    size_t capacity;
    char output[128] = {};
    size_t length = 0;
    BOOL usedDefault = FALSE;
    DWORD waitResult = WAIT_FAILED;
    DWORD error = ERROR_SUCCESS;
};

struct ReleaseSaveThread {
    HANDLE release;
    HANDLE thread = nullptr;
    ~ReleaseSaveThread()
    {
        SetEvent(release);
        if (thread) {
            WaitForSingleObject(thread, 10000);
            CloseHandle(thread);
        }
    }
};

struct RestoreCurrentFile {
    std::wstring previous = Paths.CurrentFile;
    ~RestoreCurrentFile() { Paths.CurrentFile = std::move(previous); }
};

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

TEST_CASE("Document revisions reject edits and suppressed notification regions", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentTextRevision const before = CaptureDocumentTextRevision();
    REQUIRE(IsDocumentTextRevisionCurrent(before));

    SECTION("An insertion")
    {
        NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    }
    SECTION("A deletion during a multi-step undo")
    {
        NotificationFixture::Notify(SC_MOD_DELETETEXT | SC_PERFORMED_UNDO | SC_MULTISTEPUNDOREDO, "x");
    }
    SECTION("A notification-suppressed region")
    {
        int const mask = DisableDocChangeNotification();
        CHECK_FALSE(IsDocumentTextRevisionCurrent(before));
        DocumentTextRevision const suppressed = CaptureDocumentTextRevision();
        CHECK_FALSE(IsDocumentTextRevisionCurrent(suppressed));
        EnableDocChangeNotification(mask);
        CHECK_FALSE(IsDocumentTextRevisionCurrent(suppressed));
    }
    SECTION("The document changes")
    {
        fixture.document = 2;
    }
    SECTION("A new logical document reuses the same Scintilla pointer")
    {
        ++Globals.documentIdentity;
    }
    CHECK_FALSE(IsDocumentTextRevisionCurrent(before));
}

TEST_CASE("Save preprocessing precedes the owned document snapshot", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    struct RestoreSettings {
        bool fixLineEndings = Settings.FixLineEndings;
        bool fixTrailingBlanks = Settings.FixTrailingBlanks;
        bool inconsistent = Globals.bDocHasInconsistentEOLs;
        ~RestoreSettings()
        {
            Settings.FixLineEndings = fixLineEndings;
            Settings.FixTrailingBlanks = fixTrailingBlanks;
            Globals.bDocHasInconsistentEOLs = inconsistent;
        }
    } restore;
    Settings.FixLineEndings = true;
    Settings.FixTrailingBlanks = false;
    fixture.eventMask = EVM_Default;
    fixture.text = "line\r\n";
    fixture.onConvert = [&] {
        fixture.text = "line\n";
        NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    };
    FileSaveFlags flags = FSF_None;
    bool converts = true;
    SECTION("Ordinary save") {}
    SECTION("Save Copy") { flags = FSF_SaveCopy; }
    SECTION("Autosave") { flags = FSF_AutoSave; converts = false; }
    SECTION("As-is save") { flags = FSF_AsIs; converts = false; }
    DocumentTextRevision const before = CaptureDocumentTextRevision();
    EditPrepareFileSave(Globals.hwndEdit, flags);
    CHECK(IsDocumentTextRevisionCurrent(before) == !converts);
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    std::string const expected = converts ? "line\n" : "line\r\n";
    CHECK(std::string(snapshot.bytes.get(), snapshot.length) == expected);
    CHECK(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    fixture.text += "edit";
    NotificationFixture::Notify(SC_MOD_INSERTTEXT, "edit");
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    CHECK(std::string(snapshot.bytes.get(), snapshot.length) == expected);
}

TEST_CASE("A preprocessing failure prevents capturing a save snapshot", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    bool const previousFixLineEndings = Settings.FixLineEndings;
    bool const previousFixTrailingBlanks = Settings.FixTrailingBlanks;
    bool const previousInconsistent = Globals.bDocHasInconsistentEOLs;
    struct RestoreSettings {
        bool fixLineEndings;
        bool fixTrailingBlanks;
        bool inconsistent;
        ~RestoreSettings()
        {
            Settings.FixLineEndings = fixLineEndings;
            Settings.FixTrailingBlanks = fixTrailingBlanks;
            Globals.bDocHasInconsistentEOLs = inconsistent;
        }
    } restore{ previousFixLineEndings, previousFixTrailingBlanks, previousInconsistent };
    Settings.FixLineEndings = true;
    Settings.FixTrailingBlanks = false;
    Globals.bDocHasInconsistentEOLs = true;
    fixture.eventMask = EVM_Default;
    fixture.text = "original";
    fixture.onConvert = [&] { fixture.status = SC_STATUS_BADALLOC; };
    EditPrepareFileSave(Globals.hwndEdit, FSF_None);
    DocumentSaveSnapshot snapshot;
    CHECK(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::ScintillaFailure);
    CHECK_FALSE(snapshot.bytes);
    CHECK(fixture.text == "original");
    CHECK_FALSE(Globals.bDocHasInconsistentEOLs);
}

TEST_CASE("Save preprocessing continues after a reentrant document switch", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    struct RestoreState {
        bool fixLineEndings = Settings.FixLineEndings;
        bool fixTrailingBlanks = Settings.FixTrailingBlanks;
        bool inconsistent = Globals.bDocHasInconsistentEOLs;
        ULONGLONG identity = Globals.documentIdentity;
        ~RestoreState()
        {
            Settings.FixLineEndings = fixLineEndings;
            Settings.FixTrailingBlanks = fixTrailingBlanks;
            Globals.bDocHasInconsistentEOLs = inconsistent;
            Globals.documentIdentity = identity;
        }
    } restore;
    Settings.FixLineEndings = true;
    Settings.FixTrailingBlanks = true;
    fixture.eventMask = EVM_Default;
    sptr_t observedDocument = 0;
    fixture.onConvert = [&] {
        fixture.document = 2;
        ++Globals.documentIdentity;
    };
    fixture.onLineCount = [&] { observedDocument = fixture.document; };
    EditPrepareFileSave(Globals.hwndEdit, FSF_None);
    CHECK(observedDocument == 2);
}

TEST_CASE("A nested document modification invalidates the revision", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentTextRevision nested = {};
    bool captured = false;
    fixture.onMaskRead = [&] {
        nested = CaptureDocumentTextRevision();
        captured = IsDocumentTextRevisionCurrent(nested);
        NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    };
    NotificationFixture::Notify(SC_MOD_BEFOREINSERT);
    REQUIRE(captured);
    CHECK_FALSE(IsDocumentTextRevisionCurrent(nested));
}

TEST_CASE("A revision cannot validate if a modification occurs during validation", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentTextRevision const before = CaptureDocumentTextRevision();
    SECTION("A nested edit") {
        fixture.onMaskRead = [] { NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x"); };
    }
    SECTION("The editor window changes") {
        fixture.onMaskRead = [] { Globals.hwndEdit = nullptr; };
    }
    CHECK_FALSE(IsDocumentTextRevisionCurrent(before));
}

TEST_CASE("A non-text notification does not invalidate a document revision", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentTextRevision const before = CaptureDocumentTextRevision();
    NotificationFixture::Notify(SC_MOD_BEFOREINSERT);
    CHECK(IsDocumentTextRevisionCurrent(before));
}

TEST_CASE("Forced dirty requests invalidate outstanding document revisions", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    SetSaveDone();

    DocumentTextRevision const clean = CaptureDocumentTextRevision();
    SetSaveNeeded(true);
    CHECK_FALSE(IsDocumentTextRevisionCurrent(clean));

    DocumentTextRevision const alreadyDirty = CaptureDocumentTextRevision();
    SetSaveNeeded(true);
    CHECK_FALSE(IsDocumentTextRevisionCurrent(alreadyDirty));

    DocumentTextRevision const beforeClear = CaptureDocumentTextRevision();
    SetSaveDone();
    CHECK_FALSE(IsDocumentTextRevisionCurrent(beforeClear));
}

TEST_CASE("Save policy snapshots reject changed output settings", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    cpi_enc_t const previousEncoding = Encoding_GetCurrent();
    Encoding_Current(CPI_UTF8);
    UINT const previousCodePage = g_Encodings[CPI_UTF8].uCodePage;
    DocumentSavePolicy const policy = CaptureDocumentSavePolicy();
    CHECK(IsDocumentSavePolicyCurrent(policy));

    SECTION("Encoding") { Encoding_Current(CPI_UNICODEBOM); }
    SECTION("Encoding code page") { g_Encodings[CPI_UTF8].uCodePage = previousCodePage + 1; }
    SECTION("Line ending mode") { fixture.eolMode = SC_EOL_LF; }
    SECTION("Line ending preprocessing") { Settings.FixLineEndings = !Settings.FixLineEndings; }
    SECTION("Trailing blank preprocessing") { Settings.FixTrailingBlanks = !Settings.FixTrailingBlanks; }
    SECTION("Atomic replacement") { Settings2.AtomicFileSave = !Settings2.AtomicFileSave; }
    SECTION("Timestamp preservation") { Flags.bPreserveFileModTime = !Flags.bPreserveFileModTime; }

    CHECK_FALSE(IsDocumentSavePolicyCurrent(policy));
    g_Encodings[CPI_UTF8].uCodePage = previousCodePage;
    if (previousEncoding != CPI_NONE) { Encoding_Current(previousEncoding); }
}

TEST_CASE("Save input validation rejects changes during Scintilla reads", "[notepad3][editnotify]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentTextRevision const revision = CaptureDocumentTextRevision();
    DocumentSavePolicy const policy = CaptureDocumentSavePolicy();
    REQUIRE(IsDocumentSaveInputsCurrent(revision, policy));

    SECTION("A policy change during revision validation") {
        fixture.onMaskRead = [] { Settings.FixTrailingBlanks = !Settings.FixTrailingBlanks; };
    }
    SECTION("An edit during policy validation") {
        fixture.onEolRead = [] { NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x"); };
    }
    SECTION("A new logical document during policy validation") {
        fixture.onEolRead = [] { ++Globals.documentIdentity; };
    }
    SECTION("The editor window changes during policy validation") {
        fixture.onEolRead = [] { Globals.hwndEdit = nullptr; };
    }
    SECTION("A Scintilla failure is already present") {
        fixture.status = SC_STATUS_BADALLOC;
    }
    SECTION("A Scintilla failure occurs during policy validation") {
        fixture.onEolRead = [&] { fixture.status = SC_STATUS_BADALLOC; };
    }
    CHECK_FALSE(IsDocumentSaveInputsCurrent(revision, policy));
}

TEST_CASE("A document save snapshot rejects Scintilla failure during completion validation", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text = "original";
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    REQUIRE(IsDocumentSaveSnapshotInputsCurrent(snapshot));

    SECTION("A prior failure") { fixture.status = SC_STATUS_BADALLOC; }
    SECTION("A failure during validation") {
        fixture.onEolRead = [&] { fixture.status = SC_STATUS_BADALLOC; };
    }
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    CHECK(fixture.status == SC_STATUS_BADALLOC);
}

TEST_CASE("A Scintilla warning does not invalidate a document save snapshot", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    SECTION("A prior warning") { fixture.status = SC_STATUS_WARN_REGEX; }
    SECTION("A warning during validation") {
        fixture.onEolRead = [&] { fixture.status = SC_STATUS_WARN_REGEX; };
    }
    CHECK(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    CHECK(fixture.status == SC_STATUS_WARN_REGEX);
}

TEST_CASE("A document save snapshot owns exact binary text", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    SECTION("Empty document") {}
    SECTION("Embedded NUL") { fixture.text.assign("a\0b", 3); }
    std::string const expected = fixture.text;
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    REQUIRE(snapshot.bytes);
    CHECK(snapshot.length == expected.size());
    CHECK(std::string(snapshot.bytes.get(), snapshot.length) == expected);
    CHECK(snapshot.bytes[snapshot.length] == '\0');
    fixture.text = "changed";
    CHECK(std::string(snapshot.bytes.get(), snapshot.length) == expected);
    CHECK(IsDocumentSaveInputsCurrent(snapshot.revision, snapshot.policy));
}

TEST_CASE("A document save snapshot rejects a changed current path", "[notepad3][editnotify][documentsave]")
{
    RestoreCurrentFile restorePath;
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text = "original";
    Paths.CurrentFile = L"C:\\original.txt";
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    CHECK(snapshot.currentPath == L"C:\\original.txt");
    REQUIRE(IsDocumentSaveSnapshotInputsCurrent(snapshot));

    SECTION("The current path changes after capture") {
        Paths.CurrentFile = L"C:\\other.txt";
    }
    SECTION("The current path changes during validation") {
        fixture.onEolRead = [] { Paths.CurrentFile = L"C:\\other.txt"; };
    }
    SECTION("The current path becomes unnamed") {
        Paths.CurrentFile.clear();
    }
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
}

TEST_CASE("An unnamed document snapshot becomes stale when it acquires a path", "[notepad3][editnotify][documentsave]")
{
    RestoreCurrentFile restorePath;
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    Paths.CurrentFile.clear();
    DocumentSaveSnapshot snapshot;
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    CHECK(snapshot.currentPath.empty());
    REQUIRE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
    Paths.CurrentFile = L"C:\\new.txt";
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(snapshot));
}

TEST_CASE("A document save snapshot rejects failures and reentrant changes", "[notepad3][editnotify][documentsave]")
{
    RestoreCurrentFile restorePath;
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text = "original";
    Paths.CurrentFile = L"C:\\original.txt";
    DocumentSnapshotResult expected = DocumentSnapshotResult::Stale;
    SECTION("Allocation failure") {
        app.failAllocAt = 1;
        expected = DocumentSnapshotResult::NoMemory;
    }
    SECTION("Invalid length") {
        fixture.textLength = -1;
        expected = DocumentSnapshotResult::InvalidLength;
    }
    SECTION("A Scintilla failure") {
        fixture.onTextRead = [&] { fixture.status = SC_STATUS_BADALLOC; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    SECTION("A Scintilla failure during initial policy capture") {
        fixture.onEolRead = [&] { fixture.status = SC_STATUS_BADALLOC; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    SECTION("A failed document-pointer read returns zero") {
        fixture.onDocumentRead = [&] { fixture.document = 0; fixture.status = SC_STATUS_BADALLOC; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    SECTION("A failed event-mask read returns zero") {
        fixture.onMaskRead = [&] { fixture.eventMask = EVM_None; fixture.status = SC_STATUS_BADALLOC; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    SECTION("A Scintilla failure during final input validation") {
        fixture.onTextRead = [&] { fixture.onEolRead = [&] { fixture.status = SC_STATUS_BADALLOC; }; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    SECTION("The document changes during the read") {
        fixture.onTextRead = [&] {
            fixture.text = "modified";
            NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
        };
    }
    SECTION("The output policy changes during the read") {
        fixture.onTextRead = [&] { fixture.eolMode = SC_EOL_LF; };
    }
    SECTION("The line ending mode changes in the final Scintilla call") {
        fixture.onTextRead = [&] {
            fixture.onEolRead = [&] { fixture.onEolRead = [&] { fixture.eolMode = SC_EOL_LF; }; };
        };
    }
    SECTION("The document identity changes during the read") {
        fixture.onTextRead = [] { ++Globals.documentIdentity; };
    }
    SECTION("The current path changes during initial policy capture") {
        fixture.onEolRead = [] { Paths.CurrentFile = L"C:\\other.txt"; };
    }
    SECTION("The current path changes during the read") {
        fixture.onTextRead = [] { Paths.CurrentFile = L"C:\\other.txt"; };
    }
    SECTION("The current path changes in the final Scintilla call") {
        fixture.onTextRead = [&] {
            fixture.onEolRead = [&] { fixture.onEolRead = [] { Paths.CurrentFile = L"C:\\other.txt"; }; };
        };
    }
    SECTION("A short read without notification") {
        fixture.onTextRead = [&] { fixture.text = "short"; };
    }
    SECTION("Notifications are suppressed") { fixture.eventMask = EVM_None; }
    DocumentSaveSnapshot snapshot;
    CHECK(CaptureDocumentSaveSnapshot(snapshot) == expected);
    CHECK_FALSE(snapshot.bytes);
}

TEST_CASE("A failed recapture retains the prior document snapshot", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text = "original";
    DocumentSaveSnapshot snapshot;
    REQUIRE(CaptureDocumentSaveSnapshot(snapshot) == DocumentSnapshotResult::Captured);
    char const* const previous = snapshot.bytes.get();
    DocumentSnapshotResult expected = DocumentSnapshotResult::NoMemory;
    SECTION("Allocation failure") { app.failAllocAt = 1; }
    SECTION("Scintilla failure during validation") {
        fixture.onEolRead = [&] { fixture.status = SC_STATUS_BADALLOC; };
        expected = DocumentSnapshotResult::ScintillaFailure;
    }
    CHECK(CaptureDocumentSaveSnapshot(snapshot) == expected);
    CHECK(snapshot.bytes.get() == previous);
    CHECK(std::string(snapshot.bytes.get(), snapshot.length) == "original");
}

TEST_CASE("A blocked coordinated save preserves snapshot validation across document changes", "[notepad3][editnotify][documentsave]")
{
    RestoreCurrentFile restorePath;
    Paths.CurrentFile = L"C:\\original.txt";
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text.assign("a\0b", 3);
    SetSaveDone();
    struct ResetDirty {
        ~ResetDirty() { SetSaveDone(); }
    } resetDirty;
    std::unique_ptr<void, decltype(&CloseHandle)> const started(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    std::unique_ptr<void, decltype(&CloseHandle)> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE((started && release));
    ReleaseSaveThread cleanup{ release.get() };
    DocumentSaveCoordinator coordinator;
    ULONGLONG const identity = GetDocumentIdentity();
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, identity) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        DocumentSaveSnapshot snapshot;
        if (CaptureDocumentSaveSnapshot(snapshot) != DocumentSnapshotResult::Captured) { return {}; }
        return std::unique_ptr<DocumentSaveWork>(new (std::nothrow) RevisionSaveWork(started.get(), release.get(), std::move(snapshot)));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(DuplicateHandle(GetCurrentProcess(), coordinator.CompletionHandle(), GetCurrentProcess(), &cleanup.thread,
                            0, FALSE, DUPLICATE_SAME_ACCESS));
    REQUIRE(WaitForSingleObject(started.get(), 5000) == WAIT_OBJECT_0);

    bool expectedCurrent = false;
    bool discarded = false;
    SECTION("No change") { expectedCurrent = true; }
    SECTION("A text edit") {
        fixture.text = "changed";
        NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
        coordinator.DocumentEdited(identity);
    }
    SECTION("A forced dirty request") {
        SetSaveNeeded(true);
        coordinator.DocumentEdited(identity);
    }
    SECTION("The output policy changes") { fixture.eolMode = SC_EOL_LF; }
    SECTION("The current path changes") { Paths.CurrentFile = L"C:\\other.txt"; }
    SECTION("The document is replaced") {
        ++Globals.documentIdentity;
        coordinator.DiscardDocument(identity);
        discarded = true;
    }

    REQUIRE(SetEvent(release.get()));
    REQUIRE(WaitForSingleObject(cleanup.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& work = static_cast<RevisionSaveWork const&>(*completion.work);
    CHECK(work.waitResult == WAIT_OBJECT_0);
    CHECK(work.bytesIntact);
    CHECK(coordinator.CanApply(completion.ticket) == !discarded);
    CHECK(IsDocumentSaveSnapshotInputsCurrent(work.snapshot) == expectedCurrent);
    CHECK(coordinator.Acknowledge(completion.ticket, true));
}

TEST_CASE("A prepared snapshot survives an edit before a worker writes it", "[notepad3][editnotify][documentsave]")
{
    TemporaryDirectory const directory(L"np3-snapshot-write-");
    std::filesystem::path const file = directory.path / L"snapshot.txt";
    {
        std::ofstream stream(file, std::ios::binary);
        REQUIRE(stream);
        stream << "original";
        stream.flush();
        REQUIRE(stream.good());
    }
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text.assign("a\0b", 3);
    struct RestoreSettings {
        bool fixLineEndings = Settings.FixLineEndings;
        bool fixTrailingBlanks = Settings.FixTrailingBlanks;
        bool inconsistent = Globals.bDocHasInconsistentEOLs;
        ~RestoreSettings()
        {
            Settings.FixLineEndings = fixLineEndings;
            Settings.FixTrailingBlanks = fixTrailingBlanks;
            Globals.bDocHasInconsistentEOLs = inconsistent;
        }
    } restoreSettings;
    Settings.FixLineEndings = true;
    Settings.FixTrailingBlanks = false;
    FileSaveFlags flags = FSF_AutoSave;
    std::string expected("a\0b", 3);
    std::string expectedFile = expected;
    bool utf16 = false;
    bool conversionFails = false;
    SECTION("Autosave retains binary bytes") {}
    SECTION("Explicit save snapshots preprocessed bytes") {
        flags = FSF_None;
        fixture.text = "a\r\n";
        expected = "a\n";
        fixture.onConvert = [&] {
            fixture.text = expected;
            NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
        };
    }
    SECTION("The worker converts a preprocessed snapshot to UTF-16BE") {
        flags = FSF_None;
        fixture.text = "a\r\n";
        expected = "a\n";
        expectedFile = std::string("\xFE\xFF\x00\x61\x00\x0A", 6);
        utf16 = true;
        fixture.onConvert = [&] {
            fixture.text = expected;
            NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
        };
    }
    SECTION("Failed worker conversion leaves the target unchanged") {
        fixture.text.assign(64, 'x');
        expected = fixture.text;
        expectedFile = "original";
        utf16 = true;
        conversionFails = true;
    }
    if (!utf16) { expectedFile = expected; }
    cpi_enc_t const previousEncoding = Encoding_GetCurrent();
    struct RestoreEncoding {
        cpi_enc_t previous;
        ~RestoreEncoding() { if (previous != CPI_NONE) { Encoding_Current(previous); } }
    } restoreEncoding{ previousEncoding };
    cpi_enc_t const saveEncoding = utf16 ? CPI_UNICODEBEBOM : CPI_UTF8;
    Encoding_Current(saveEncoding);

    std::unique_ptr<void, decltype(&CloseHandle)> const started(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    std::unique_ptr<void, decltype(&CloseHandle)> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE((started && release));
    ReleaseSaveThread cleanup{ release.get() };
    DocumentSaveCoordinator coordinator;
    ULONGLONG const identity = GetDocumentIdentity();
    auto const kind = flags == FSF_AutoSave ? DocumentSaveKind::Automatic : DocumentSaveKind::Explicit;
    REQUIRE(coordinator.Request(kind, identity) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        EditPrepareFileSave(Globals.hwndEdit, flags);
        DocumentSaveSnapshot snapshot;
        if (CaptureDocumentSaveSnapshot(snapshot) != DocumentSnapshotResult::Captured) { return {}; }
        if (snapshot.policy.encoding != saveEncoding || snapshot.policy.encryptionRequired) { return {}; }
        return std::unique_ptr<DocumentSaveWork>(
            new (std::nothrow) SnapshotFileWork(started.get(), release.get(), file.wstring(), std::move(snapshot), utf16));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(DuplicateHandle(GetCurrentProcess(), coordinator.CompletionHandle(), GetCurrentProcess(), &cleanup.thread,
                            0, FALSE, DUPLICATE_SAME_ACCESS));
    REQUIRE(WaitForSingleObject(started.get(), 5000) == WAIT_OBJECT_0);

    fixture.text = "edited while waiting";
    NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    coordinator.DocumentEdited(identity);
    {
        std::ifstream stream(file, std::ios::binary);
        REQUIRE(stream);
        CHECK(std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()) == "original");
    }
    REQUIRE(SetEvent(release.get()));
    REQUIRE(WaitForSingleObject(cleanup.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& work = static_cast<SnapshotFileWork const&>(*completion.work);
    CHECK(work.waitResult == WAIT_OBJECT_0);
    CHECK(work.openError == ERROR_SUCCESS);
    CHECK(work.conversionError == (conversionFails ? DWORD{ ERROR_INSUFFICIENT_BUFFER } : DWORD{ ERROR_SUCCESS }));
    CHECK(work.writeResult.Succeeded(expectedFile.size()) == !conversionFails);
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(work.snapshot));
    {
        std::ifstream stream(file, std::ios::binary);
        REQUIRE(stream);
        CHECK(std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()) == expectedFile);
    }
    CHECK(coordinator.Acknowledge(completion.ticket, !conversionFails && work.writeResult.Succeeded(expectedFile.size())));
}

TEST_CASE("A worker reports legacy conversion loss for an owned snapshot", "[notepad3][editnotify][documentsave]")
{
    NotificationFixture fixture;
    fixture.eventMask = EVM_Default;
    fixture.text = "A\xE2\x82\xAC";
    std::string expected("A\x80", 2);
    bool loss = false;
    bool failure = false;
    size_t capacity = 128;
    SECTION("Lossless conversion") {}
    SECTION("Lossy conversion awaits a UI decision") {
        fixture.text += "\xE6\x97\xA5";
        expected += "?";
        loss = true;
    }
    SECTION("Insufficient output") {
        capacity = 1;
        failure = true;
    }
    std::unique_ptr<void, decltype(&CloseHandle)> const started(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    std::unique_ptr<void, decltype(&CloseHandle)> const release(CreateEventW(nullptr, TRUE, FALSE, nullptr), CloseHandle);
    REQUIRE((started && release));
    ReleaseSaveThread cleanup{ release.get() };
    DocumentSaveCoordinator coordinator;
    ULONGLONG const identity = GetDocumentIdentity();
    REQUIRE(coordinator.Request(DocumentSaveKind::Explicit, identity) == DocumentSaveRequest::Queued);
    auto const factory = [&](DocumentSaveTicket) noexcept -> std::unique_ptr<DocumentSaveWork> {
        DocumentSaveSnapshot snapshot;
        if (CaptureDocumentSaveSnapshot(snapshot) != DocumentSnapshotResult::Captured) { return {}; }
        return std::unique_ptr<DocumentSaveWork>(
            new (std::nothrow) LegacyConversionWork(started.get(), release.get(), std::move(snapshot), capacity));
    };
    REQUIRE(coordinator.StartNext(factory).status == DocumentSaveStart::Started);
    REQUIRE(DuplicateHandle(GetCurrentProcess(), coordinator.CompletionHandle(), GetCurrentProcess(), &cleanup.thread,
                            0, FALSE, DUPLICATE_SAME_ACCESS));
    REQUIRE(WaitForSingleObject(started.get(), 5000) == WAIT_OBJECT_0);
    fixture.text = "edited while waiting";
    NotificationFixture::Notify(SC_MOD_INSERTTEXT, "x");
    coordinator.DocumentEdited(identity);
    REQUIRE(SetEvent(release.get()));
    REQUIRE(WaitForSingleObject(cleanup.thread, 5000) == WAIT_OBJECT_0);
    DocumentSaveCompletion completion;
    REQUIRE(coordinator.Collect(completion) == DocumentSaveCollect::Completed);
    REQUIRE(completion.work);
    auto const& work = static_cast<LegacyConversionWork const&>(*completion.work);
    CHECK(work.waitResult == WAIT_OBJECT_0);
    CHECK(work.error == (failure ? DWORD{ ERROR_INSUFFICIENT_BUFFER } : DWORD{ ERROR_SUCCESS }));
    CHECK(work.length == (failure ? 0 : expected.size()));
    if (!failure) { CHECK(std::string(work.output, work.length) == expected); }
    CHECK((work.usedDefault != FALSE) == loss);
    CHECK_FALSE(IsDocumentSaveSnapshotInputsCurrent(work.snapshot));
    CHECK(coordinator.Acknowledge(completion.ticket, false));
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
