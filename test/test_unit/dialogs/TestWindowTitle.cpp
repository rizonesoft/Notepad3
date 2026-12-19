#include "DialogsFakes.h"
#include "Allocation.h"
#include "Dialogs.h"
#include <catch_amalgamated.hpp>
#include <string>

extern bool s_bFreezeAppTitle;

namespace {

constexpr LPCWSTR path = L"C:\\Notes\\some file.txt";
constexpr LPCWSTR sameCase = L"c:\\NOTES\\SOME FILE.TXT";
constexpr LPCWSTR other = L"C:\\Elsewhere\\other.txt";

// The title cache of Dialogs.cpp, cleared before and after; SetWindowTitle keeps its last properties and excerpt.
class TitleFixture {
public:
    TitleFixture()
    {
        ResetDialogsFakes();
        CleanupDlgResources();
    }
    ~TitleFixture() { CleanupDlgResources(); }
    TitleFixture(const TitleFixture&) = delete;
    TitleFixture& operator=(const TitleFixture&) = delete;

    // Sets the title of path; returns whether the window text was set.
    bool Set(LPCWSTR file, bool force = false)
    {
        size_t const before = dialogs.windowTexts.size();
        SetWindowTitle(nullptr, file, props, excerpt, force);
        return dialogs.windowTexts.size() > before;
    }
    std::wstring const& Title() const
    {
        REQUIRE_FALSE(dialogs.windowTexts.empty());
        return dialogs.windowTexts.back();
    }

    TITLEPROPS_T props{};
    WCHAR excerpt[MIDSZ_BUFFER]{};
};

}

TEST_CASE("The window title shows the file and is set again only when something shown changes", "[dialogs][title]")
{
    TitleFixture title;
    REQUIRE(title.Set(path, true));
    CHECK(title.Title() == L"some file.txt - Notepad3");

    SECTION("The same path in another case keeps the title, without allocating")
    {
        failAllocation = true;
        bool const set = title.Set(sameCase);
        failAllocation = false;
        CHECK_FALSE(set);
    }
    SECTION("Another file sets it")
    {
        CHECK(title.Set(other));
        CHECK(title.Title() == L"other.txt - Notepad3");
    }
    SECTION("The format shows the directory, or the full path")
    {
        title.props.iFormat = 1;
        CHECK(title.Set(path));
        CHECK(title.Title() == L"some file.txt [C:\\Notes] - Notepad3");
        title.props.iFormat = 2;
        CHECK(title.Set(path));
        CHECK(title.Title() == L"C:\\Notes\\some file.txt - Notepad3");
        title.props.iFormat = 0;
        CHECK(title.Set(path));
        CHECK(title.Title() == L"some file.txt - Notepad3");
    }
    SECTION("The directory is the one of the path first shown")
    {
        title.props.iFormat = 1;
        CHECK(title.Set(path));
        CHECK(title.Title() == L"some file.txt [C:\\Notes] - Notepad3");
        CHECK(title.Set(sameCase, true));
        CHECK(title.Title() == L"some file.txt [C:\\Notes] - Notepad3");
    }
    SECTION("Without a file, the title says untitled every time")
    {
        CHECK(title.Set(L""));
        CHECK(title.Title() == L"Untitled - Notepad3");
        CHECK(title.Set(L""));
    }
    SECTION("A changed excerpt replaces the file name until it is cleared")
    {
        wcscpy_s(title.excerpt, L"Excerpt");
        CHECK(title.Set(path));
        CHECK(title.Title().find(L"some file.txt") == std::wstring::npos);
        title.excerpt[0] = L'\0';
        CHECK(title.Set(path));
        CHECK(title.Title() == L"some file.txt - Notepad3");
    }
    SECTION("Modified and locked files are marked")
    {
        title.props.bModified = true;
        title.props.bFileLocked = true;
        CHECK(title.Set(path));
        CHECK(title.Title() == L"* some file.txt <Exclusive> - Notepad3");
    }
    SECTION("A frozen title is not set, even when forced")
    {
        s_bFreezeAppTitle = true;
        bool const set = title.Set(other, true);
        s_bFreezeAppTitle = false;
        CHECK_FALSE(set);
    }
    SECTION("A title longer than the buffer is cut")
    {
        title.props.iFormat = 1;
        std::wstring const longPath = L"C:\\" + std::wstring(MIDSZ_BUFFER + 32, L'x') + L"\\file.txt";
        CHECK(title.Set(longPath.c_str()));
        CHECK(title.Title().size() == MIDSZ_BUFFER - 1);
        CHECK(title.Title().back() == L'x');
    }
}

TEST_CASE("The window title shows the directory of a root, a share or a relative path", "[dialogs][title]")
{
    TitleFixture title;
    title.props.iFormat = 1;
    auto const [file, shown] = GENERATE(table<LPCWSTR, LPCWSTR>({
        { L"C:\\file.txt", L"file.txt [C:\\]" },
        { L"C:\\folder \\file.txt", L"file.txt [C:\\folder]" },
        { L"\\\\server\\share\\file.txt", L"file.txt [\\\\server\\share]" },
        { L"folder\\/file.txt", L"file.txt [folder\\]" } }));
    CHECK(title.Set(file, true));
    CHECK(title.Title() == std::wstring(shown) + L" - Notepad3");
}

TEST_CASE("Additional title information follows the application name", "[dialogs][title]")
{
    TitleFixture title;
    auto const shown = [&title] {
        REQUIRE(title.Set(path, true));
        return title.Title();
    };
    SetAdditionalTitleInfo(L"UTF-8");
    AppendAdditionalTitleInfo(L" - Forced");
    CHECK(shown() == L"some file.txt - Notepad3 - UTF-8 - Forced");
    SetAdditionalTitleInfo(L"UTF-8 \U0001F600");
    AppendAdditionalTitleInfo(nullptr);
    CHECK(shown() == L"some file.txt - Notepad3 - UTF-8 \U0001F600");
    SetAdditionalTitleInfo(L"");
    CHECK(shown() == L"some file.txt - Notepad3");
    SetAdditionalTitleInfo(L"other");
    SetAdditionalTitleInfo(nullptr);
    CHECK(shown() == L"some file.txt - Notepad3");
}
