#include "AppFakes.h"
#include "Config/Config.h"
#include "Config/IniFile.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "resource.h"
#include "Scintilla.h"
#include "SciLexer.h"
#include <catch_amalgamated.hpp>
#include <shlwapi.h>
#include <wininet.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace {

// An environment variable while it is in scope.
class EnvironmentVariable {
public:
    EnvironmentVariable(LPCWSTR name, LPCWSTR value) : name(name) { REQUIRE(SetEnvironmentVariableW(name, value)); }
    ~EnvironmentVariable() { SetEnvironmentVariableW(name, nullptr); }
    EnvironmentVariable(const EnvironmentVariable&) = delete;
    EnvironmentVariable& operator=(const EnvironmentVariable&) = delete;

private:
    LPCWSTR const name;
};

// The web templates of a document C:\Notes\readme.md that exists, is clean unless dirty, and has "selected text"
// selected with the caret in it: two selection templates and the file preview, opened by the default browser.
class WebFixture {
public:
    struct Range { DocPos start, end; };

    WebFixture() : previousWatching(FileWatching)
    {
        FileWatching.FileWatchingMode = FILE_WATCHING_MODE::FWM_DONT_CARE;
        Flags.ShellUseSystemMRU = false;
        Paths.CurrentFile = L"C:\\Notes\\readme.md";
        app.attributes = FILE_ATTRIBUTE_NORMAL;
        Settings.SaveBeforeRunningTools = false;
        Settings2.WebTemplate1 = L"https://example.test/?q=%s";
        Settings2.WebTemplate2 = L"https://example.test/second/%s";
        Settings2.WebTemplate3 = L"${FILE_URL}";
        Settings2.HyperlinkShellExURLWithApp.clear();
        Settings2.HyperlinkShellExURLCmdLnArgs = L"\"${URL}\"";
        Settings2.WebTmpl1MenuName[0] = Settings2.WebTmpl2MenuName[0] = Settings2.WebTmpl3MenuName[0] = L'\0';
        Select("selected text");
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            switch (message) {
            case SCI_GETMODIFY: return dirty;
            case SCI_GETTEXTLENGTH:
            case SCI_GETLENGTH: return static_cast<LRESULT>(document.size());
            case SCI_POSITIONAFTER: return static_cast<LRESULT>(wParam) + 1;
            case SCI_MARKERNEXT: return -1; // no bookmarks
            case SCI_GETSELECTIONS: return static_cast<LRESULT>(ranges.size());
            case SCI_SELECTIONISRECTANGLE: return rectangular;
            case SCI_GETSELECTIONEMPTY:
                return std::ranges::all_of(ranges, [](Range const& range) { return range.start == range.end; });
            case SCI_GETSELECTIONNSTART:
            case SCI_GETSELECTIONNANCHOR: return ranges.at(wParam).start;
            case SCI_GETSELECTIONNEND:
            case SCI_GETSELECTIONNCARET: return ranges.at(wParam).end;
            case SCI_GETSELECTIONSTART: return std::ranges::min(ranges, {}, &Range::start).start;
            case SCI_GETSELECTIONEND: return std::ranges::max(ranges, {}, &Range::end).end;
            case SCI_GETCURRENTPOS: return caret;
            case SCI_GETRANGEPOINTER: return reinterpret_cast<LRESULT>(document.data() + wParam);
            case SCI_GETSELTEXT:
                if (lParam) { std::memcpy(reinterpret_cast<char*>(lParam), selectedText.c_str(), selectedText.size() + 1); }
                return static_cast<LRESULT>(selectedText.size());
            case SCI_INDICATORVALUEAT: return wParam == INDIC_NP3_HYPERLINK && hyperlink;
            case SCI_GETCHANGEHISTORY: return Settings.ChangeHistoryMode;
            case SCI_GETLEXER: return SCLEX_NULL;
            case SCI_SETSAVEPOINT: dirty = false; return 0;
            default: return 0;
            }
        });
    }
    ~WebFixture() { FileWatching = previousWatching; }
    WebFixture(const WebFixture&) = delete;
    WebFixture& operator=(const WebFixture&) = delete;

    // One selection of all of the UTF-8 text; empty for none.
    void Select(std::string const& text)
    {
        document = text;
        ranges = { { 0, static_cast<DocPos>(text.size()) } };
        selectedText = text;
        rectangular = false;
    }
    // Several selections of the text, in the order Scintilla numbers them.
    void Select(std::string const& text, std::vector<Range> const& selections, bool rectangle = false)
    {
        document = text;
        ranges = selections;
        selectedText.clear();
        rectangular = rectangle;
    }

    static void Run(UINT command) { MsgCommand(nullptr, WM_COMMAND, MAKEWPARAM(command, 0), 0); }

    std::string document;
    std::vector<Range> ranges;
    std::string selectedText;
    bool rectangular = false;
    DocPos caret = 0;
    bool hyperlink = false;
    bool dirty = false;

private:
    FILEWATCHING_T const previousWatching;
};

// The file preview, opened by an explicit browser with the default arguments, without a selection.
class PreviewFixture : public WebFixture {
public:
    PreviewFixture()
    {
        Settings2.WebTemplate1 = L"${FILE_URL}";
        Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe";
        Select("");
    }
};

// The product's main menu, and its editor context menu.
class MenuFixture {
public:
    MenuFixture()
        : bar(LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU))),
          popups(LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_POPUPMENU))),
          context(GetSubMenu(popups, 0))
    {
        REQUIRE(bar);
        REQUIRE(context);
        Globals.hMainMenu = bar;
    }
    ~MenuFixture()
    {
        DestroyMenu(popups);
        DestroyMenu(bar);
    }
    MenuFixture(const MenuFixture&) = delete;
    MenuFixture& operator=(const MenuFixture&) = delete;

    // The menu as WM_INITMENU prepares it.
    static void Init(HMENU menu) { MsgInitMenu(nullptr, reinterpret_cast<WPARAM>(menu), 0); }
    static bool Enabled(HMENU menu, UINT command) { return !(GetMenuState(menu, command, MF_BYCOMMAND) & MF_GRAYED); }
    static std::wstring Text(HMENU menu, UINT command)
    {
        WCHAR text[SMALL_BUFFER]{};
        GetMenuStringW(menu, command, text, ARRAYSIZE(text), MF_BYCOMMAND);
        return text;
    }

    HMENU const bar;
    HMENU const popups;
    HMENU const context;
};

// The settings as LoadSettings reads them from a real INI file.
class SettingsFixture {
public:
    SettingsFixture() : directory(L"np3-webtemplates-")
    {
        Paths.IniFile = (directory.path / L"Notepad3.ini").wstring();
        Set(L"IMEInteraction", L"0"); // no Scintilla to ask
    }
    void Set(LPCWSTR key, std::wstring const& value) const
    {
        REQUIRE(IniFileSetString(Paths.IniFile.c_str(), L"Settings2", key, value.c_str()));
    }
    static void Load()
    {
        LoadSettings();
        MRU_Destroy(Globals.pFileMRU);
        MRU_Destroy(Globals.pMRUfind);
        MRU_Destroy(Globals.pMRUreplace);
    }

private:
    TemporaryDirectory const directory;
};

AppFakes::Launch const& Launched()
{
    REQUIRE(app.launches.size() == 1);
    return app.launches.front();
}

// The one error reported, and nothing launched.
DWORD Reported()
{
    CHECK(app.launches.empty());
    REQUIRE(app.errors.size() == 1);
    return app.errors.front().error;
}

}

TEST_CASE("A selection template opens its URL with the selection through the shell, in the document's directory", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == L"https://example.test/?q=selected text");
    CHECK(Launched().directory == L"C:\\Notes");
    CHECK(Launched().parameters.empty());
    CHECK(Launched().className.empty());
    CHECK(Launched().mask == SEE_MASK_NOZONECHECKS);
    CHECK(app.associationQueries == 0);
}

TEST_CASE("An untitled document's selection template opens without a directory", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Paths.CurrentFile.clear();
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().directory == std::nullopt);
}

TEST_CASE("A selection format takes the selection's first line, with its escapes, width and precision", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    auto const [format, selection, url] = GENERATE(table<std::wstring, std::string, std::wstring>({
        { L"https://example.test/%%25?q=%8.3s", "selected text", L"https://example.test/%25?q=     sel" },
        { L"https://example.test/?q=%s", "x", L"https://example.test/?q=x" },
        { L"https://example.test/?q=%s", "first\rsecond", L"https://example.test/?q=first" },
        { L"https://example.test/?q=%s", "first\nsecond", L"https://example.test/?q=first" },
        { L"https://example.test/?q=%s", "first\tsecond", L"https://example.test/?q=first" },
        { L"https://example.test/?q=%s", "\nignored", L"https://example.test/?q=" } }));
    CAPTURE(selection);
    Settings2.WebTemplate1 = format;
    fixture.Select(selection);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
}

TEST_CASE("A selection template does nothing without a selection", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings2.WebTemplate1 = GENERATE(L"https://example.test/?q=%s", L"https://example.test/?q=${SEL}");
    fixture.Select("");
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(app.launches.empty());
    CHECK(app.errors.empty());
}

TEST_CASE("A selection format expands environment variables after formatting, and not the selection placeholder", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    EnvironmentVariable const prefix(L"NP3_PCT_TEST", L"https://example.test");
    EnvironmentVariable const selected(L"NP3_WEBTEMPLATE_TEST", L"prefix%20/");
    EnvironmentVariable const s(L"S", L"variable");
    auto const [format, selection, url] = GENERATE(table<std::wstring, std::string, std::wstring>({
        { L"%NP3_PCT_TEST%/?q=%s&p=100%%", "selected text", L"https://example.test/?q=selected text&p=100%" },
        { L"https://example.test/?q=%s%%20more", "selected text", L"https://example.test/?q=selected text%20more" },
        { L"https://example.test/?q=%s", "%NP3_WEBTEMPLATE_TEST%", L"https://example.test/?q=prefix%20/" } }));
    Settings2.WebTemplate1 = format;
    fixture.Select(selection);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
    CHECK(app.errors.empty());
}

TEST_CASE("The selection token is percent-encoded UTF-8 and replaces every occurrence, without reading the selection as a template", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    auto const [format, selection, url] = GENERATE(table<std::wstring, std::string, std::wstring>({
        { L"https://example.test/%20?q=${SEL}&again=${SEL}", "text${SEL}%s",
          L"https://example.test/%20?q=text%24%7BSEL%7D%25s&again=text%24%7BSEL%7D%25s" },
        { L"https://example.test/?q=${SEL}", "a b&=?/#%+~_.-\U0001F600",
          L"https://example.test/?q=a%20b%26%3D%3F%2F%23%25%2B~_.-%F0%9F%98%80" },
        { L"https://example.test/?q=${SEL}", "%20", L"https://example.test/?q=%2520" } }));
    CAPTURE(selection);
    Settings2.WebTemplate1 = format;
    fixture.Select(selection);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
}

TEST_CASE("The selection token takes a single selection's first line", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    auto const [format, selection, url] = GENERATE(table<std::wstring, std::string, std::wstring>({
        { L"https://example.test/?q=${SEL}", "first\tignored", L"https://example.test/?q=first" },
        { L"https://example.test/?q=${SEL}", "first\r\n" + std::string(INTERNET_MAX_URL_LENGTH + 1, 'x'),
          L"https://example.test/?q=first" },
        { L"https://example.test/${SEL}${SEL}/${sel}", "\nignored", L"https://example.test//${sel}" } }));
    Settings2.WebTemplate1 = format;
    fixture.Select(selection);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
}

TEST_CASE("The selection token's selection has its environment variables expanded before encoding, never across the token", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    EnvironmentVariable const selected(L"NP3_SEL_TEST", L"expanded &\u00e9");
    EnvironmentVariable const across(L"NP3_CROSS_TEST", L"unexpected");
    auto const [format, selection, url] = GENERATE(table<std::wstring, std::string, std::wstring>({
        { L"https://example.test/?q=${SEL}", "%NP3_SEL_TEST%", L"https://example.test/?q=expanded%20%26%C3%A9" },
        { L"https://example.test/%${SEL}%", "NP3_CROSS_TEST", L"https://example.test/%NP3_CROSS_TEST%" } }));
    Settings2.WebTemplate1 = format;
    fixture.Select(selection);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
}

TEST_CASE("A selection that is not valid Unicode, or does not expand, is reported and not opened", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}";
    DWORD expected = ERROR_SUCCESS;
    SECTION("An unpaired surrogate")
    {
        EnvironmentVariable const unpaired(L"NP3_SEL_TEST", std::wstring(1, static_cast<WCHAR>(0xD800)).c_str());
        fixture.Select("%NP3_SEL_TEST%");
        WebFixture::Run(CMD_WEBACTION1);
        expected = ERROR_NO_UNICODE_TRANSLATION;
    }
    SECTION("A failed expansion of several selections")
    {
        fixture.Select("one\ntwo", { { 0, 3 }, { 4, 7 } });
        app.expandError = ERROR_ACCESS_DENIED;
        WebFixture::Run(CMD_WEBACTION1);
        expected = ERROR_ACCESS_DENIED;
    }
    SECTION("Several selections with a NUL")
    {
        fixture.Select(std::string("a\0b", 3), { { 0, 3 }, { 3, 3 } });
        WebFixture::Run(CMD_WEBACTION1);
        expected = ERROR_INVALID_DATA;
    }
    CHECK(Reported() == expected);
}

TEST_CASE("A template with both the selection token and a selection format is reported", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}&legacy=%s";
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Reported() == ERROR_INVALID_PARAMETER);
}

TEST_CASE("The selection token joins several selections with spaces, in their order or a rectangle's rows", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}";
    std::wstring url;
    SECTION("Several selections in Scintilla's order")
    {
        fixture.Select("one\ntwo\nthree", { { 4, 7 }, { 0, 3 }, { 8, 13 } });
        url = L"https://example.test/?q=two%20one%20three";
    }
    SECTION("A rectangle by rows")
    {
        fixture.Select("one\ntwo\nthree", { { 8, 13 }, { 0, 3 }, { 4, 7 } }, true);
        url = L"https://example.test/?q=one%20two%20three";
    }
    SECTION("Line breaks and tabs become spaces, without losing text")
    {
        fixture.Select("a\r\nb\tc", { { 0, 4 }, { 4, 6 } });
        url = L"https://example.test/?q=a%20b%20%20c";
    }
    SECTION("Each value is encoded, the spaces between them are not")
    {
        fixture.Select("a&b\n%20", { { 0, 3 }, { 4, 7 } });
        url = L"https://example.test/?q=a%26b%20%2520";
    }
    SECTION("UTF-8, with the template's environment variables expanded")
    {
        Settings2.WebTemplate1 = L"https://example.test/%NP3_SEL_TEST%/${SEL}";
        fixture.Select("\xCE\xB1\n\xE4\xB8\xAD", { { 0, 2 }, { 3, 6 } });
        url = L"https://example.test/prefix/%CE%B1%20%E4%B8%AD";
    }
    EnvironmentVariable const prefix(L"NP3_SEL_TEST", L"prefix");
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == url);
}

TEST_CASE("Several selections are expanded each, and line breaks the expansion brings become spaces", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    std::wstring url;
    SECTION("Separators are no environment variable names")
    {
        EnvironmentVariable const selected(L"NP3_SEL_TEST", L"expanded");
        EnvironmentVariable const separator(L"20", L"wrong");
        Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}&q2=${SEL}";
        fixture.Select("%NP3_SEL_TEST%xy", { { 0, 14 }, { 14, 14 }, { 14, 16 } });
        WebFixture::Run(CMD_WEBACTION1);
        url = L"https://example.test/?q=expanded%20%20xy&q2=expanded%20%20xy";
    }
    SECTION("Expanded line breaks")
    {
        EnvironmentVariable const selected(L"NP3_SEL_TEST", L"a\r\nb\tc");
        Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}";
        fixture.Select("%NP3_SEL_TEST%x", { { 0, 14 }, { 14, 15 } });
        WebFixture::Run(CMD_WEBACTION1);
        url = L"https://example.test/?q=a%20b%20c%20x";
    }
    CHECK(Launched().file == url);
}

TEST_CASE("Several empty selections open nothing, and a selection format takes the selected text's first line", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    SECTION("Empty selections")
    {
        Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}";
        fixture.Select("abc", { { 0, 0 }, { 2, 2 } });
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(app.launches.empty());
        CHECK(app.errors.empty());
    }
    SECTION("A selection format")
    {
        fixture.Select("one\ntwo", { { 4, 7 }, { 0, 3 } });
        fixture.selectedText = "two\none";
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(Launched().file == L"https://example.test/?q=two");
    }
}

TEST_CASE("An explicit browser gets a selection URL in its arguments, which keep their text without a placeholder", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe";
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    std::wstring arguments;
    SECTION("Placeholders")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs = L"--new-window \"${URL}\"";
        arguments = L"--new-window \"https://example.test/second/selected text\"";
    }
    SECTION("No arguments")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs.clear();
    }
    SECTION("Arguments without a placeholder")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs = L"--new-window";
        arguments = L"--new-window";
    }
    SECTION("A placeholder in the URL is not replaced")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs = L"${URL}|${URL}";
        fixture.Select("${URL}");
        arguments = L"https://example.test/second/${URL}|https://example.test/second/${URL}";
    }
    SECTION("An empty URL removes adjacent placeholders")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs = L"--${URL}${URL}end";
        Settings2.WebTemplate2 = L"%s";
        fixture.Select("\nignored");
        arguments = L"--end";
    }
    WebFixture::Run(CMD_WEBACTION2);
    CHECK(Launched().file == L"C:\\Browser\\browser.exe");
    CHECK(Launched().parameters == arguments);
    CHECK(Launched().mask == SEE_MASK_DEFAULT);
    CHECK(app.saves.empty());
    CHECK(app.messages.empty());
    CHECK(app.errors.empty());
}

TEST_CASE("A file template opens the current file's URL in an explicit browser, in its directory", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    std::wstring arguments = L"\"file:///C:/Notes/readme.md\"";
    SECTION("Without a selection") {}
    SECTION("A selection does not matter") { fixture.Select("unrelated selected text"); }
    SECTION("Without arguments, the URL alone")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs.clear();
        arguments = L"file:///C:/Notes/readme.md";
    }
    SECTION("Every file token is replaced")
    {
        Settings2.WebTemplate1 = L"${FILE_URL}#again=${FILE_URL}";
        arguments = L"\"file:///C:/Notes/readme.md#again=file:///C:/Notes/readme.md\"";
    }
    SECTION("The current file is read before the launch can change it")
    {
        app.onLaunch = [](SHELLEXECUTEINFOW const&) { Paths.CurrentFile.assign(256, L'x'); };
    }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == L"C:\\Browser\\browser.exe");
    CHECK(Launched().parameters == arguments);
    CHECK(Launched().directory == L"C:\\Notes");
    CHECK(Launched().className.empty());
    CHECK((Launched().mask & SEE_MASK_FLAG_NO_UI));
    CHECK(app.saves.empty());
    CHECK(app.associationQueries == 0);
}

TEST_CASE("A file template opens the URL in the https protocol's browser, never by the file's association", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    Settings2.HyperlinkShellExURLWithApp.clear();
    Settings2.HyperlinkShellExURLCmdLnArgs = L"--ignored-explicit-browser-arguments";
    SECTION("A short browser class") {}
    SECTION("A long browser class") { app.browserClass.assign(2048, L'x'); }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == L"file:///C:/Notes/readme.md");
    CHECK(Launched().parameters.empty());
    CHECK(Launched().directory == L"C:\\Notes");
    CHECK(Launched().className == app.browserClass);
    CHECK((Launched().mask & SEE_MASK_CLASSNAME));
    CHECK(app.associationQueries == 2);
    CHECK(app.errors.empty());
}

TEST_CASE("Without the https protocol's browser a file template is reported, before saving", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    Settings2.HyperlinkShellExURLWithApp.clear();
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    DWORD expected = ERROR_NO_ASSOCIATION;
    SECTION("The length query fails")
    {
        app.associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    }
    SECTION("The read fails")
    {
        app.associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
        app.associationFailsOnRead = true;
    }
    SECTION("The read finds its buffer too small")
    {
        app.associationError = E_POINTER;
        app.associationFailsOnRead = true;
        expected = ERROR_INSUFFICIENT_BUFFER;
    }
    SECTION("The class is empty")
    {
        app.browserClass.clear();
    }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Reported() == expected);
    CHECK(app.saves.empty());
    CHECK(app.messages.empty());
}

TEST_CASE("An explicit browser needs no https protocol's browser", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    app.associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Launched().file == L"C:\\Browser\\browser.exe");
    CHECK(app.associationQueries == 0);
    CHECK(app.errors.empty());
}

TEST_CASE("A file template whose browser fails to start is reported once, without the shell's error UI", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    SECTION("An explicit browser") {}
    SECTION("The https protocol's browser") { Settings2.HyperlinkShellExURLWithApp.clear(); }
    app.launchError = ERROR_FILE_NOT_FOUND;
    WebFixture::Run(CMD_WEBACTION1);
    CHECK((Launched().mask & SEE_MASK_FLAG_NO_UI));
    REQUIRE(app.errors.size() == 1);
    CHECK(app.errors[0].error == ERROR_FILE_NOT_FOUND);
}

TEST_CASE("A file template of an untitled document, or an empty template, does nothing", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    SECTION("Untitled, with an explicit browser") { Paths.CurrentFile.clear(); }
    SECTION("Untitled, with the https protocol's browser")
    {
        Paths.CurrentFile.clear();
        Settings2.HyperlinkShellExURLWithApp.clear();
    }
    SECTION("An empty template") { Settings2.WebTemplate1.clear(); }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(app.launches.empty());
    CHECK(app.saves.empty());
    CHECK(app.messages.empty());
    CHECK(app.associationQueries == 0);
}

TEST_CASE("A file template asks to save a changed document first, and opens the file as saved", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    SECTION("Yes saves, then opens")
    {
        app.infoBoxAnswer = IDYES;
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(app.saves.size() == 1);
        CHECK(Launched().parameters == L"\"file:///C:/Notes/readme.md\"");
    }
    SECTION("No opens without saving")
    {
        app.infoBoxAnswer = IDNO;
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(app.saves.empty());
        CHECK(Launched().parameters == L"\"file:///C:/Notes/readme.md\"");
    }
    SECTION("Cancel opens nothing")
    {
        app.infoBoxAnswer = IDCANCEL;
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(app.launches.empty());
    }
    SECTION("A failed save opens nothing")
    {
        app.infoBoxAnswer = IDYES;
        app.saveError = ERROR_DISK_FULL;
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(app.launches.empty());
    }
    SECTION("The file and directory are read after saving")
    {
        app.infoBoxAnswer = IDYES;
        app.onSave = [](AppFakes::Save const&) { Paths.CurrentFile = L"D:\\Moved\\new name.md"; };
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(Launched().parameters == L"\"file:///D:/Moved/new%20name.md\"");
        CHECK(Launched().directory == L"D:\\Moved");
    }
    SECTION("The settings are read before a save can change them")
    {
        app.infoBoxAnswer = IDYES;
        app.onSave = [](AppFakes::Save const&) {
            Settings2.WebTemplate1.assign(256, L'x');
            Settings2.HyperlinkShellExURLWithApp.assign(256, L'y');
            Settings2.HyperlinkShellExURLCmdLnArgs.assign(256, L'z');
        };
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(Launched().file == L"C:\\Browser\\browser.exe");
        CHECK(Launched().parameters == L"\"file:///C:/Notes/readme.md\"");
    }
    REQUIRE_FALSE(app.messages.empty());
}

TEST_CASE("A file template is checked before saving: no selection format or token, and arguments with a placeholder", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    EnvironmentVariable const token(L"NP3_SEL_TOKEN_TEST", L"${SEL}");
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    SECTION("A selection format") { Settings2.WebTemplate1 = L"${FILE_URL}?selection=%s"; }
    SECTION("The selection token") { Settings2.WebTemplate1 = L"${FILE_URL}?selection=${SEL}"; }
    SECTION("The selection token from an environment variable")
    {
        Settings2.WebTemplate1 = L"${FILE_URL}?selection=%NP3_SEL_TOKEN_TEST%";
    }
    SECTION("Arguments without a placeholder") { Settings2.HyperlinkShellExURLCmdLnArgs = L"--new-window"; }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Reported() == ERROR_INVALID_PARAMETER);
    CHECK(app.saves.empty());
    CHECK(app.messages.empty());
}

TEST_CASE("A file template expands environment variables before inserting the URL", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    EnvironmentVariable const prefix(L"NP3_WEBTEMPLATE_TEST", L"prefix%20/");
    Settings2.WebTemplate1 = L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}";
    SECTION("Expanded")
    {
        Paths.CurrentFile = L"C:\\Notes\\%NP3_WEBTEMPLATE_TEST%.md";
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(Launched().parameters == L"\"prefix%20/file:///C:/Notes/%25NP3_WEBTEMPLATE_TEST%25.md\"");
    }
    SECTION("A failed expansion is reported")
    {
        app.expandError = ERROR_ACCESS_DENIED;
        WebFixture::Run(CMD_WEBACTION1);
        CHECK(Reported() == ERROR_ACCESS_DENIED);
    }
}

TEST_CASE("A file URL keeps special characters, non-ASCII names and UNC paths", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    Paths.CurrentFile = GENERATE(L"C:\\Notes\\a b#100%.md", L"C:\\Notes\\\u00E4\u4E2D.md", L"\\\\server\\share\\a b#100%.md",
                                 L"C:\\Notes\\%TEMP%.md", L"C:\\Notes\\${FILE_URL}-${URL}.md");
    CAPTURE(Paths.CurrentFile);
    std::wstring const file = Paths.CurrentFile;
    WebFixture::Run(CMD_WEBACTION1);
    std::wstring const& arguments = Launched().parameters;
    REQUIRE(arguments.size() > 2);
    std::wstring const url = arguments.substr(1, arguments.size() - 2);
    WCHAR decoded[INTERNET_MAX_URL_LENGTH]{};
    DWORD count = ARRAYSIZE(decoded);
    REQUIRE(SUCCEEDED(PathCreateFromUrlW(url.c_str(), decoded, &count, 0)));
    CHECK(decoded == file);
    if (file.find(L'#') != std::wstring::npos) { CHECK(url.find(L"%23") != std::wstring::npos); }
    if (file.find(L'%') != std::wstring::npos) { CHECK(url.find(L"%25") != std::wstring::npos); }
}

TEST_CASE("A file that is missing, unreadable or has no file URL is reported and not opened", "[notepad3][webtemplates]")
{
    PreviewFixture fixture;
    DWORD expected = ERROR_SUCCESS;
    SECTION("Missing")
    {
        app.attributes = INVALID_FILE_ATTRIBUTES;
        expected = ERROR_FILE_NOT_FOUND;
    }
    SECTION("Unreadable")
    {
        app.queryError = ERROR_ACCESS_DENIED;
        expected = ERROR_ACCESS_DENIED;
    }
    SECTION("A long-path prefix")
    {
        Paths.CurrentFile = GENERATE(L"\\\\?\\C:\\Notes\\readme.md", L"\\\\?\\UNC\\server\\share\\readme.md");
        expected = ERROR_INVALID_NAME;
    }
    SECTION("A path as long as a URL")
    {
        Paths.CurrentFile = L"C:\\" + std::wstring(INTERNET_MAX_URL_LENGTH, L'x');
        expected = ERROR_INVALID_NAME;
    }
    SECTION("A buffer too small for the URL")
    {
        app.fileUrlError = E_POINTER;
        expected = ERROR_INSUFFICIENT_BUFFER;
    }
    SECTION("Another conversion failure, reported as a displayable error")
    {
        app.fileUrlError = E_FAIL;
        expected = static_cast<DWORD>(E_FAIL);
        WCHAR message[512]{};
        CHECK(FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, expected, 0, message,
                             ARRAYSIZE(message), nullptr) != 0);
    }
    WebFixture::Run(CMD_WEBACTION1);
    CHECK(Reported() == expected);
}

TEST_CASE("Each web template command runs its own template, the third as a file preview or a selection template", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    Settings.SaveBeforeRunningTools = true;
    fixture.dirty = true;
    app.infoBoxAnswer = IDNO;
    SECTION("The second, a file preview")
    {
        Settings2.WebTemplate2 = L"${FILE_URL}";
        WebFixture::Run(CMD_WEBACTION2);
        CHECK(Launched().file == L"file:///C:/Notes/readme.md");
        CHECK(Launched().className == app.browserClass);
    }
    SECTION("The third, a file preview by default")
    {
        WebFixture::Run(CMD_WEBACTION3);
        CHECK(Launched().file == L"file:///C:/Notes/readme.md");
        CHECK(Launched().className == app.browserClass);
    }
    SECTION("The third, with an explicit browser")
    {
        Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe";
        WebFixture::Run(CMD_WEBACTION3);
        CHECK(Launched().file == L"C:\\Browser\\browser.exe");
        CHECK(Launched().parameters == L"\"file:///C:/Notes/readme.md\"");
        CHECK(app.associationQueries == 0);
    }
    SECTION("The third, a selection template, which does not ask to save")
    {
        Settings2.WebTemplate3 = L"https://example.test/third/%s";
        fixture.Select("third");
        WebFixture::Run(CMD_WEBACTION3);
        CHECK(Launched().file == L"https://example.test/third/third");
        CHECK(app.messages.empty());
        CHECK(app.associationQueries == 0);
    }
}

TEST_CASE("A selection template's command is enabled over a selection holding the caret, off a hyperlink", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    MenuFixture const menus;
    bool enabled = false;
    SECTION("In the selection") { enabled = true; }
    SECTION("Without a selection") { fixture.Select(""); }
    SECTION("The caret outside") { fixture.caret = 100; }
    SECTION("On a hyperlink") { fixture.hyperlink = true; }
    MenuFixture::Init(menus.bar);
    CHECK(MenuFixture::Enabled(menus.bar, CMD_WEBACTION1) == enabled);
    CHECK(MenuFixture::Enabled(menus.bar, CMD_WEBACTION2) == enabled);
    CHECK(MenuFixture::Enabled(menus.bar, CMD_WEBACTION3));
}

TEST_CASE("Over several selections only templates with the selection token alone are enabled", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    MenuFixture const menus;
    Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}";
    bool const rectangle = GENERATE(false, true);
    bool const contextMenu = GENERATE(false, true);
    fixture.Select("one\ntwo", { { 0, 3 }, { 4, 7 } }, rectangle);
    bool enabled = false;
    SECTION("In the selections") { enabled = true; }
    SECTION("Empty selections") { fixture.Select("one\ntwo", { { 0, 0 }, { 4, 4 } }, rectangle); }
    SECTION("The caret outside") { fixture.caret = 100; }
    SECTION("On a hyperlink") { fixture.hyperlink = true; }
    SECTION("With a selection format too") { Settings2.WebTemplate1 = L"https://example.test/?q=${SEL}&legacy=%s"; }
    HMENU const menu = contextMenu ? menus.context : menus.bar;
    MenuFixture::Init(menu);
    CHECK(MenuFixture::Enabled(menu, CMD_WEBACTION1) == enabled);
    CHECK_FALSE(MenuFixture::Enabled(menu, CMD_WEBACTION2));
    CHECK(MenuFixture::Enabled(menu, CMD_WEBACTION3));
}

TEST_CASE("A file template's command is enabled for a document with a file, whatever is selected", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    MenuFixture const menus;
    Settings2.WebTemplate2 = L"${FILE_URL}";
    fixture.Select("");
    fixture.hyperlink = true;
    bool const contextMenu = GENERATE(false, true);
    bool enabled = true;
    SECTION("With the https protocol's browser") {}
    SECTION("With an explicit browser") { Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe"; }
    SECTION("Untitled")
    {
        Paths.CurrentFile.clear();
        enabled = false;
    }
    SECTION("An empty template")
    {
        Settings2.WebTemplate2.clear();
        enabled = false;
    }
    HMENU const menu = contextMenu ? menus.context : menus.bar;
    MenuFixture::Init(menu);
    CHECK_FALSE(MenuFixture::Enabled(menu, CMD_WEBACTION1));
    CHECK(MenuFixture::Enabled(menu, CMD_WEBACTION2) == enabled);
    CHECK(app.associationQueries == 0);
}

TEST_CASE("The web template commands are labelled by their names, or keep their labels, with the main menu's shortcut", "[notepad3][webtemplates]")
{
    WebFixture fixture;
    MenuFixture const menus;
    SECTION("The product's labels")
    {
        MenuFixture::Init(menus.bar);
        MenuFixture::Init(menus.context);
        CHECK(MenuFixture::Text(menus.bar, CMD_WEBACTION1) == L"Web Template &1\tCtrl+Shift+1");
        CHECK(MenuFixture::Text(menus.context, CMD_WEBACTION1) == L"Open Web Action 1\tCtrl+Shift+1");
        CHECK(MenuFixture::Text(menus.bar, CMD_WEBACTION3) == L"Preview current file &3\tCtrl+Shift+3");
        CHECK(MenuFixture::Text(menus.context, CMD_WEBACTION3) == L"Preview current file\tCtrl+Shift+3");
    }
    SECTION("Translated labels")
    {
        ModifyMenuW(menus.bar, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING, CMD_WEBACTION1, L"Webvorlage &1\tStrg+Umschalt+1");
        ModifyMenuW(menus.context, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING, CMD_WEBACTION1, L"Webaktion 1");
        MenuFixture::Init(menus.bar);
        MenuFixture::Init(menus.context);
        CHECK(MenuFixture::Text(menus.bar, CMD_WEBACTION1) == L"Webvorlage &1\tStrg+Umschalt+1");
        CHECK(MenuFixture::Text(menus.context, CMD_WEBACTION1) == L"Webaktion 1\tStrg+Umschalt+1");
    }
    SECTION("Names, also on a repeated preparation")
    {
        wcscpy_s(Settings2.WebTmpl1MenuName, L"Preview current file");
        wcscpy_s(Settings2.WebTmpl2MenuName, L"Search selected text");
        wcscpy_s(Settings2.WebTmpl3MenuName, L"My Markdown preview");
        for (int i = 0; i < 2; ++i) {
            MenuFixture::Init(menus.bar);
            MenuFixture::Init(menus.context);
        }
        for (HMENU const menu : { menus.bar, menus.context }) {
            CHECK(MenuFixture::Text(menu, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1");
            CHECK(MenuFixture::Text(menu, CMD_WEBACTION2) == L"Search selected text\tCtrl+Shift+2");
            CHECK(MenuFixture::Text(menu, CMD_WEBACTION3) == L"My Markdown preview\tCtrl+Shift+3");
        }
    }
}

TEST_CASE("Ctrl+Shift+1 to 3 run the web templates, and nothing else", "[notepad3][webtemplates]")
{
    HACCEL const table = LoadAcceleratorsW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MAINWND));
    REQUIRE(table);
    int const count = CopyAcceleratorTableW(table, nullptr, 0);
    std::vector<ACCEL> keys(static_cast<size_t>(count));
    REQUIRE(CopyAcceleratorTableW(table, keys.data(), count) == count);
    std::map<WORD, std::vector<WORD>> commands;
    for (ACCEL const& key : keys) {
        if ((key.fVirt & (FVIRTKEY | FCONTROL | FSHIFT | FALT)) == (FVIRTKEY | FCONTROL | FSHIFT)) {
            commands[key.key].push_back(key.cmd);
        }
    }
    CHECK(commands['1'] == std::vector<WORD>{ CMD_WEBACTION1 });
    CHECK(commands['2'] == std::vector<WORD>{ CMD_WEBACTION2 });
    CHECK(commands['3'] == std::vector<WORD>{ CMD_WEBACTION3 });
}

TEST_CASE("Loading the settings reads the web templates and their names, with defaults", "[notepad3][webtemplates]")
{
    SettingsFixture const settings;
    SECTION("Defaults")
    {
        SettingsFixture::Load();
        CHECK(Settings2.WebTemplate1 == L"https://google.com/search?q=%s");
        CHECK(Settings2.WebTemplate2 == L"https://en.wikipedia.org/w/index.php?search=%s");
        CHECK(Settings2.WebTemplate3 == L"${FILE_URL}");
        CHECK(Settings2.WebTmpl1MenuName == std::wstring());
    }
    SECTION("Configured, an empty third template too")
    {
        settings.Set(L"WebTemplate1", L"${FILE_URL}");
        settings.Set(L"WebTmpl1MenuName", L"Existing preview");
        settings.Set(L"WebTemplate2", L"https://custom.test/%s");
        settings.Set(L"WebTemplate3", L"");
        SettingsFixture::Load();
        CHECK(Settings2.WebTemplate1 == L"${FILE_URL}");
        CHECK(Settings2.WebTmpl1MenuName == std::wstring(L"Existing preview"));
        CHECK(Settings2.WebTemplate2 == L"https://custom.test/%s");
        CHECK(Settings2.WebTemplate3.empty());
    }
}

TEST_CASE("Loaded web template names are cut at 40 UTF-16 units, before a split surrogate pair", "[notepad3][webtemplates]")
{
    SettingsFixture const settings;
    SECTION("Plain names")
    {
        settings.Set(L"WebTmpl1MenuName", std::wstring(39, L'a'));
        settings.Set(L"WebTmpl2MenuName", L"\"" + std::wstring(40, L'b') + L"\"");
        settings.Set(L"WebTmpl3MenuName", std::wstring(60, L'c'));
        SettingsFixture::Load();
        CHECK(Settings2.WebTmpl1MenuName == std::wstring(39, L'a'));
        CHECK(Settings2.WebTmpl2MenuName == std::wstring(40, L'b'));
        CHECK(Settings2.WebTmpl3MenuName == std::wstring(40, L'c'));
    }
    SECTION("Surrogate pairs")
    {
        settings.Set(L"WebTmpl1MenuName", std::wstring(38, L'd') + L"\U0001F600");
        settings.Set(L"WebTmpl2MenuName", std::wstring(39, L'e') + L"\U0001F600");
        settings.Set(L"WebTmpl3MenuName", L"\"" + std::wstring(39, L'f') + L"\U0001F600\"");
        SettingsFixture::Load();
        CHECK(Settings2.WebTmpl1MenuName == std::wstring(38, L'd') + L"\U0001F600");
        CHECK(Settings2.WebTmpl2MenuName == std::wstring(39, L'e'));
        CHECK(Settings2.WebTmpl3MenuName == std::wstring(39, L'f'));
    }
}

TEST_CASE("Reloading empty file dialog filters keeps the loaded ones", "[notepad3][webtemplates]")
{
    SettingsFixture const settings;
    settings.Set(L"FileDlgFilters", L"Text|*.txt");
    SettingsFixture::Load();
    settings.Set(L"FileDlgFilters", L"");
    SettingsFixture::Load();
    CHECK(Settings2.FileDlgFilters == L"Text|*.txt");
}
