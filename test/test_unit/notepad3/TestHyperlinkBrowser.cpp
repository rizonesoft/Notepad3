#include "AppFakes.h"
#include "Notepad3.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <optional>
#include <string>
#include <vector>

namespace {

// A hyperlink over the whole document, opened in a browser from a main window that is a message-only window.
class HyperlinkFixture {
public:
    HyperlinkFixture()
        : main(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr))
    {
        REQUIRE(main);
        Globals.hwndMain = main;
        Paths.CurrentFile = L"C:\\Notes\\readme.md";
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM) -> LRESULT {
            switch (message) {
            case SCI_INDICATORVALUEAT: return wParam == INDIC_NP3_HYPERLINK ? 1 : 0;
            case SCI_INDICATORSTART: return 0;
            case SCI_INDICATOREND: return static_cast<LRESULT>(url.size());
            case SCI_GETRANGEPOINTER: return reinterpret_cast<LRESULT>(url.data());
            case SCI_CALLTIPCANCEL:
            case SCI_CALLTIPSETPOSITION:
            case SCI_SETEMPTYSELECTION: return 0;
            default: FAIL("Unexpected Scintilla message " << message); return 0;
            }
        });
    }
    ~HyperlinkFixture() { DestroyWindow(main); }
    HyperlinkFixture(const HyperlinkFixture&) = delete;
    HyperlinkFixture& operator=(const HyperlinkFixture&) = delete;

    bool Open(std::string link, bool background = false)
    {
        url = std::move(link);
        return HandleHotSpotURLClicked(1, background ? static_cast<HYPERLINK_OPS>(OPEN_WITH_BROWSER | OPEN_BACKGROUND) : OPEN_WITH_BROWSER);
    }

    // Whether the timer that releases the foreground lock was set; it is killed.
    bool LockReleasePending() const { return KillTimer(main, ID_FGLOCKRELEASETIMER) != FALSE; }

    std::string url;

private:
    HWND const main;
};

AppFakes::Launch const& Launched()
{
    REQUIRE(app.launches.size() == 1);
    return app.launches.front();
}

}

TEST_CASE("A hyperlink opens in the configured browser with each URL placeholder replaced once", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe";
    Settings2.HyperlinkShellExURLCmdLnArgs = L"--open \"${URL}\" \"${URL}\"";
    CHECK(fixture.Open("https://example.test/${URL}"));
    CHECK(Launched().file == L"C:\\Browser\\browser.exe");
    CHECK(Launched().parameters == L"--open \"https://example.test/${URL}\" \"https://example.test/${URL}\"");
    CHECK(Launched().directory == L"C:\\Notes");
    CHECK(Launched().mask == SEE_MASK_DEFAULT);
    CHECK(Launched().show == SW_SHOWNORMAL);
}

TEST_CASE("The configured browser gets the URL alone without arguments, and arguments without a placeholder as they are", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    Settings2.HyperlinkShellExURLWithApp = L"browser";
    std::wstring expected;
    SECTION("Without arguments")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs.clear();
        expected = L"https://example.test/";
    }
    SECTION("Without a placeholder")
    {
        Settings2.HyperlinkShellExURLCmdLnArgs = L"--new-window";
        expected = L"--new-window";
    }
    CHECK(fixture.Open("https://example.test/"));
    CHECK(Launched().parameters == expected);
}

TEST_CASE("The configured browser is read before its launch can change the setting", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe";
    app.onLaunch = [](SHELLEXECUTEINFOW const&) { Settings2.HyperlinkShellExURLWithApp.assign(256, L'y'); };
    CHECK(fixture.Open("https://example.test/"));
    CHECK(Launched().file == L"C:\\Browser\\browser.exe");
}

TEST_CASE("A hyperlink whose browser fails to start stays unhandled, without a report", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    app.launchError = ERROR_FILE_NOT_FOUND;
    SECTION("The configured browser") { Settings2.HyperlinkShellExURLWithApp = L"C:\\Browser\\browser.exe"; }
    SECTION("The shell's") {}
    CHECK_FALSE(fixture.Open("https://example.test/"));
    CHECK(app.launches.size() == 1);
    CHECK(app.errors.empty());
}

TEST_CASE("A web hyperlink goes to the shell in the current document's directory, or in none for an untitled one", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    std::optional<std::wstring> directory;
    SECTION("A document with a file") { directory = L"C:\\Notes"; }
    SECTION("An untitled document") { Paths.CurrentFile.clear(); }
    CHECK(fixture.Open("https://example.test/"));
    CHECK(Launched().file == L"https://example.test/");
    CHECK(Launched().directory == directory);
    CHECK(Launched().mask == SEE_MASK_NOZONECHECKS);
}

TEST_CASE("A file hyperlink goes to the shell in its own directory", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    CHECK(fixture.Open("file:///D:/folder/file.txt"));
    CHECK(Launched().file == L"file://D:\\folder\\file.txt");
    CHECK(Launched().directory == L"D:\\folder");
}

TEST_CASE("A hyperlink opened in the background keeps the window in front and releases the foreground lock later", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    CHECK(fixture.Open("https://example.test/", true));
    CHECK(Launched().show == SW_SHOWNOACTIVATE);
    CHECK(app.foregroundLocks == std::vector<UINT>{ LSFW_LOCK });
    CHECK(app.foregroundWindows == std::vector<HWND>{ Globals.hwndMain });
    CHECK(fixture.LockReleasePending());
}

TEST_CASE("A hyperlink that does not convert is reported and not opened, and a background lock is still released", "[notepad3][hyperlink]")
{
    HyperlinkFixture fixture;
    app.failUrlConversion = true;
    std::string const link = GENERATE("https://example.test/", "file:///D:/folder/file.txt");
    CAPTURE(link);
    DWORD expected = ERROR_INVALID_DATA;
    SECTION("A failure without a Win32 code") {}
    SECTION("A Win32 failure")
    {
        app.urlConversionError = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        expected = ERROR_INSUFFICIENT_BUFFER;
    }
    CHECK_FALSE(fixture.Open(link, true));
    CHECK(app.launches.empty());
    REQUIRE(app.errors.size() == 1);
    CHECK(app.errors[0].context == L"Hyperlink");
    CHECK(app.errors[0].error == expected);
    CHECK(app.foregroundLocks == std::vector<UINT>{ LSFW_LOCK });
    CHECK(app.foregroundWindows == std::vector<HWND>{ Globals.hwndMain });
    CHECK(fixture.LockReleasePending());
}
