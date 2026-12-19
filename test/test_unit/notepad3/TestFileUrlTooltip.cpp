#include "AppFakes.h"
#include "Notepad3.h"
#include "Notepad3Internal.h"
#include "Scintilla.h"
#include <catch_amalgamated.hpp>
#include <shlwapi.h>
#include <wininet.h>
#include <fstream>
#include <string>

namespace {

// A hyperlink under the mouse over a file URL, with its call tip recorded: the URL's file and folder exist.
class TooltipFixture {
public:
    TooltipFixture()
    {
        std::ofstream(temporary.path / L"test file.txt").put('x');
        std::filesystem::create_directory(temporary.path / L"folder");
        Settings.HyperlinkHotspot = true;
        Settings.ShowHypLnkToolTip = true;
        Settings.ColorDefHotspot = 0;
        Settings.HighlightUnicodePoints = false;
        Paths.WorkingDirectory = L"C:\\startup";
        scintilla.Install([this](UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            switch (message) {
            case SCI_INDICATORVALUEAT: return wParam == INDIC_NP3_HYPERLINK ? 1 : 0;
            case SCI_CALLTIPCANCEL:
            case SCI_CALLTIPSETPOSITION: return 0;
            case SCI_CALLTIPACTIVE: return 0;
            case SCI_INDICATORSTART: return 0;
            case SCI_INDICATOREND: return static_cast<LRESULT>(url.size());
            case SCI_GETRANGEPOINTER: return reinterpret_cast<LRESULT>(url.data());
            case SCI_CALLTIPSHOW: tip = reinterpret_cast<const char*>(lParam); return 0;
            case SCI_CALLTIPSETHLT: highlight = static_cast<int>(lParam); return 0;
            default: FAIL("Unexpected Scintilla message " << message); return 0;
            }
        });
    }

    // The tooltip of a file URL to a path in the temporary directory, with a line number.
    void Hover(std::wstring const& name)
    {
        std::wstring const path = (temporary.path / name).wstring();
        WCHAR wide[INTERNET_MAX_URL_LENGTH];
        DWORD length = ARRAYSIZE(wide);
        REQUIRE(SUCCEEDED(UrlCreateFromPathW(path.c_str(), wide, &length, 0)));
        int const size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
        REQUIRE(size > 0);
        url.assign(static_cast<size_t>(size) - 1, '\0');
        REQUIRE(WideCharToMultiByte(CP_UTF8, 0, wide, -1, url.data(), size, nullptr, nullptr) == size);
        url += ":42";
        HandleDWellStartEnd(4, SCN_DWELLSTART);
    }

    TemporaryDirectory const temporary{ L"np3-tooltip-" };
    std::string url;
    std::string tip;
    int highlight = -1;
};

}

TEST_CASE("A file URL's call tip says whether its path is a file, a folder or missing, and offers to open what exists", "[notepad3][tooltip]")
{
    TooltipFixture fixture;

    SECTION("A file, without its line number")
    {
        fixture.Hover(L"test file.txt");
        CHECK(fixture.tip == "File\nOpen");
        CHECK(fixture.highlight == 4);
    }
    SECTION("A folder")
    {
        fixture.Hover(L"folder");
        CHECK(fixture.tip == "Directory\nOpen");
        CHECK(fixture.highlight == 9);
    }
    SECTION("Missing")
    {
        fixture.Hover(L"missing.txt");
        CHECK(fixture.tip == "Missing");
        CHECK(fixture.highlight == 0);
    }
    SECTION("A URL that does not convert is taken as a path")
    {
        app.failUrlConversion = true;
        fixture.Hover(L"test file.txt");
        CHECK(fixture.tip == "Missing");
    }
}

TEST_CASE("A file URL that does not convert is resolved as a relative path without its line number", "[notepad3][tooltip]")
{
    Paths.WorkingDirectory = L"C:\\startup";
    app.failUrlConversion = true;
    std::string const url = "file:///C:/fallback.txt:42";
    std::wstring path;
    CHECK(_PrepareFileUrlTooltip(url.data(), static_cast<DocPos>(url.size()), path) == ERROR_SUCCESS);
    CHECK(path == L"C:\\startup\\file://\\C:\\fallback.txt");
}

TEST_CASE("A file URL's path is not prepared from an invalid range or an unterminated conversion, and the output stays", "[notepad3][tooltip]")
{
    std::string const url = "file:///C:/a-long-tooltip-path.txt";
    std::wstring path = L"previous";

    SECTION("No text")
    {
        CHECK(_PrepareFileUrlTooltip(nullptr, 1, path) == ERROR_INVALID_DATA);
    }
    SECTION("Empty")
    {
        CHECK(_PrepareFileUrlTooltip(url.data(), 0, path) == ERROR_INVALID_DATA);
    }
#if defined(_WIN64)
    SECTION("Longer than a conversion takes")
    {
        CHECK(_PrepareFileUrlTooltip(url.data(), static_cast<DocPos>(INT_MAX) + 1, path) == ERROR_INVALID_DATA);
    }
#endif
    SECTION("Unterminated")
    {
        app.unterminatedUrlConversion = true;
        CHECK(_PrepareFileUrlTooltip(url.data(), static_cast<DocPos>(url.size()), path) == ERROR_INVALID_DATA);
    }
    CHECK(path == L"previous");
}

TEST_CASE("A file URL's path may be as long as a URL, and longer when it does not convert", "[notepad3][tooltip]")
{
    std::wstring path;

    SECTION("A URL of the longest length")
    {
        std::string const url = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH - 11, 'a');
        REQUIRE(url.size() == INTERNET_MAX_URL_LENGTH);
        CHECK(_PrepareFileUrlTooltip(url.data(), static_cast<DocPos>(url.size()), path) == ERROR_SUCCESS);
        CHECK_FALSE(path.empty());
    }
    SECTION("Longer, unconverted")
    {
        app.failUrlConversion = true;
        std::string const url = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH, 'a');
        CHECK(_PrepareFileUrlTooltip(url.data(), static_cast<DocPos>(url.size()), path) == ERROR_SUCCESS);
        CHECK(path.size() > INTERNET_MAX_URL_LENGTH);
    }
}

TEST_CASE("A file URL is recognized from its first five characters, in any case", "[notepad3][tooltip]")
{
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    auto* const pages = static_cast<char*>(VirtualAlloc(nullptr, info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    REQUIRE(pages);
    DWORD previous = 0;
    REQUIRE(VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &previous));
    // the text ends at an inaccessible page
    char* const edge = pages + info.dwPageSize - 5;
    memcpy(edge, "FiLe:", 5);
    CHECK(_IsFileUrlForTooltip(edge, 5));
    CHECK_FALSE(_IsFileUrlForTooltip(edge + 1, 4));
    CHECK_FALSE(_IsFileUrlForTooltip(nullptr, 5));
    CHECK(VirtualFree(pages, 0, MEM_RELEASE));
}
