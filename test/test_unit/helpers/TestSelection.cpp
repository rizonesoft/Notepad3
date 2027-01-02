#include "HelpersFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <wininet.h>

namespace {

struct SelectionFixture {
    std::wstring exePath;
    std::wstring exeDirectory;

    SelectionFixture()
    {
        ResetFakes();
        WCHAR module[MAX_PATH];
        REQUIRE(GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) > 0);
        exePath = module;
        exeDirectory = Path_DirectoryViewText(module);
        Paths.CurrentFile = exePath;
        Paths.WorkingDirectory = exeDirectory;
    }
    ~SelectionFixture()
    {
        Paths.CurrentFile.clear();
        Paths.WorkingDirectory.clear();
        SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", nullptr);
    }
    bool IsExe(const std::wstring& path) const
    {
        return Path_StrgComparePathText(path.c_str(), exePath.c_str(), exeDirectory.c_str(), true, false) == 0;
    }
};

std::wstring Extract(bool expected = true)
{
    std::wstring token(L"stale");
    CHECK(ExtractSelectionOrTokenAtCaret(token) == expected);
    return token;
}

// A stale value shows that the function clears its output on every path.
SelectionPathKind Resolve(LPCWSTR token, std::wstring& output)
{
    output = L"stale-output";
    return ResolveSelectionToPath(token, output);
}

}

TEST_CASE("ExtractSelectionOrTokenAtCaret takes the selection or the token at the caret", "[helpers][selection]")
{
    struct Case { const char* text; DocPos length; DocPos start; DocPos end; DocPos caret; LPCWSTR expected; };
    auto const c = GENERATE(
        Case{ "  '<some path.txt>'  \nignored", 29, 0, 29, 0, L"some path.txt" },
        Case{ "abc\tdef", 7, 0, 7, 0, L"abc" },
        Case{ "a\0b", 3, 0, 3, 0, L"a" },
        Case{ "a\xc3\xa4.txt", 7, 0, 7, 0, L"a\u00e4.txt" },
        Case{ "before file.c:42, after", 23, 0, 0, 10, L"file.c:42" },
        Case{ "[x](path with (x).txt)", 22, 0, 0, 6, L"path with (x).txt" },
        Case{ " , ", 3, 0, 0, 1, L"" });
    ResetFakes();
    SetDocument(c.text, c.length, c.start, c.end, c.caret);
    CHECK(Extract() == c.expected);
}

TEST_CASE("ExtractSelectionOrTokenAtCaret reports a failed read or conversion", "[helpers][selection]")
{
    ResetFakes();
    SetSelectedDocument("long selection for allocation failure");
    DWORD expectedError = ERROR_SUCCESS;
    SECTION("range pointer") {
        document.failRange = true;
        expectedError = ERROR_INVALID_DATA;
    }
    SECTION("conversion size") {
        failConversionCall = 1;
        expectedError = ERROR_NO_UNICODE_TRANSLATION;
    }
    SECTION("conversion") {
        failConversionCall = 2;
        expectedError = ERROR_NO_UNICODE_TRANSLATION;
    }
    CHECK(Extract(false).empty());
    CHECK(reportedErrors == 1);
    CHECK(reportedError == expectedError);
}

TEST_CASE_METHOD(SelectionFixture, "ResolveSelectionForOpen strips the line and column and resolves the path", "[helpers][selection]")
{
    std::string selected(MAX_PATH * 4, '\0');
    int const converted = WideCharToMultiByte(CP_UTF8, 0, exePath.c_str(), -1, selected.data(), static_cast<int>(selected.size()), nullptr, nullptr);
    REQUIRE(converted > 0);
    selected.resize(static_cast<size_t>(converted) - 1);
    auto const [suffix, expectedColumn] = GENERATE(std::pair{ ":42", -1 }, std::pair{ ":42:7", 7 });
    selected += suffix;
    SetSelectedDocument(selected.c_str());

    std::wstring path;
    int line = 0;
    int column = 0;
    bool isDir = true;
    CHECK(ResolveSelectionForOpen(path, &line, &column, &isDir));
    CHECK(line == 42);
    CHECK(column == expectedColumn);
    CHECK_FALSE(isDir);
    CHECK(IsExe(path));

    document.failRange = true;
    CHECK_FALSE(ResolveSelectionForOpen(path, &line, &column, &isDir));
    CHECK(line == -1);
    CHECK(column == -1);
    CHECK(reportedErrors == 1);
    CHECK(reportedError == ERROR_INVALID_DATA);
}

TEST_CASE_METHOD(SelectionFixture, "ResolveSelectionToPath resolves files and directories", "[helpers][selection]")
{
    std::wstring resolved;
    SECTION("an absolute path") {
        CHECK(Resolve(exePath.c_str(), resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("a file name against the document directory") {
        CHECK(Resolve(PathFindFileNameW(exePath.c_str()), resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("a file name against the working directory without a document") {
        Paths.CurrentFile.clear();
        CHECK(Resolve(PathFindFileNameW(exePath.c_str()), resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("quoting and surrounding whitespace") {
        std::wstring const wrapped = GENERATE_COPY(L" \t\"" + exePath + L"\"\t ", L"\v'<" + exePath + L">'\f");
        CHECK(Resolve(wrapped.c_str(), resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("a file URL") {
        WCHAR url[INTERNET_MAX_URL_LENGTH + 1];
        DWORD urlLength = ARRAYSIZE(url);
        REQUIRE(SUCCEEDED(UrlCreateFromPathW(exePath.c_str(), url, &urlLength, 0)));
        CHECK(Resolve(url, resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("an environment variable") {
        REQUIRE(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", exePath.c_str()));
        CHECK(Resolve(L"%NP3_HELPERS_TEST_EXE_PATH%", resolved) == SelectionPathKind::File);
        CHECK(IsExe(resolved));
    }
    SECTION("a directory") {
        CHECK(Resolve(exeDirectory.c_str(), resolved) == SelectionPathKind::Directory);
    }
}

TEST_CASE_METHOD(SelectionFixture, "ResolveSelectionToPath falls back to stripping a malformed file URL", "[helpers][selection]")
{
    std::wstring longUrl(L"file:///");
    longUrl.append(INTERNET_MAX_URL_LENGTH + 23, L'a');
    WCHAR urlPath[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlPathLength = ARRAYSIZE(urlPath);
    REQUIRE(FAILED(PathCreateFromUrlW(longUrl.c_str(), urlPath, &urlPathLength, 0)));
    std::wstring fallback;
    std::wstring resolved;
    CHECK(Resolve(longUrl.c_str() + 8, fallback) == SelectionPathKind::None);
    CHECK(Resolve(longUrl.c_str(), resolved) == SelectionPathKind::None);
    CHECK(Path_StrgComparePathText(resolved.c_str(), fallback.c_str(), exeDirectory.c_str(), true, false) == 0);
}

TEST_CASE_METHOD(SelectionFixture, "ResolveSelectionToPath returns None for missing, empty and failed paths", "[helpers][selection]")
{
    std::wstring resolved;
    SECTION("a missing file keeps its resolution") {
        CHECK(Resolve(L"np3-test-file-that-does-not-exist", resolved) == SelectionPathKind::None);
        CHECK_FALSE(resolved.empty());
    }
    SECTION("an empty token") {
        LPCWSTR const token = GENERATE(L"", L" \"<>\" ");
        CHECK(Resolve(token, resolved) == SelectionPathKind::None);
        CHECK(resolved.empty());
    }
    SECTION("a failed query reports its error instead of reading as a missing path") {
        queryError = ERROR_ACCESS_DENIED;
        CHECK(Resolve(exePath.c_str(), resolved) == SelectionPathKind::None);
        CHECK(reportedErrors == 1);
        CHECK(reportedError == ERROR_ACCESS_DENIED);
    }
}

TEST_CASE_METHOD(SelectionFixture, "ResolveSelectionToPath reports no error for text that cannot name a path", "[helpers][selection]")
{
    std::wstring resolved;
    SECTION("by the file system") {
        LPCWSTR const token = GENERATE(L"//", L"std::string", L"what?");
        CAPTURE(token);
        CHECK(Resolve(token, resolved) == SelectionPathKind::None);
        CHECK(reportedErrors == 0);
    }
    SECTION("by the error of the query") {
        queryError = GENERATE(as<DWORD>{}, ERROR_INVALID_NAME, ERROR_BAD_PATHNAME, ERROR_BAD_NETPATH);
        CAPTURE(queryError);
        CHECK(Resolve(L"//comment", resolved) == SelectionPathKind::None);
        CHECK(reportedErrors == 0);
    }
}

TEST_CASE_METHOD(SelectionFixture, "Path_CanonicalizeWithDocAnchorText anchors to the document, then the working directory", "[helpers][selection]")
{
    Paths.WorkingDirectory = L"C:\\different-working-directory";
    std::wstring path(L"relative.txt");
    SECTION("the document directory") {
        CHECK(Path_CanonicalizeWithDocAnchorText(path));
        CHECK(Path_StrgComparePathText(path.c_str(), (exeDirectory + L"\\relative.txt").c_str(), nullptr, false, false) == 0);
        CHECK(reportedErrors == 0);
    }
    SECTION("the working directory without a document") {
        Paths.CurrentFile.clear();
        CHECK(Path_CanonicalizeWithDocAnchorText(path));
        CHECK(path == L"C:\\different-working-directory\\relative.txt");
    }
    SECTION("the working directory when the document has no directory") {
        Paths.CurrentFile = L"\\file.txt";
        Paths.WorkingDirectory = L"C:\\fallback";
        CHECK(Path_CanonicalizeWithDocAnchorText(path));
        CHECK(path == L"C:\\fallback\\relative.txt");
    }
    SECTION("an absolute path is unchanged") {
        Paths.CurrentFile = L"C:\\a-long-document-directory\\file.txt";
        path = Paths.CurrentFile;
        CHECK(Path_CanonicalizeWithDocAnchorText(path));
        CHECK(path == L"C:\\a-long-document-directory\\file.txt");
    }
    SECTION("a relative document anchors like Path_CanonicalizeText against its directory") {
        Paths.CurrentFile = L"folder\\file.txt";
        path = Paths.CurrentFile;
        std::wstring expected(path);
        REQUIRE(Path_CanonicalizeText(expected, std::wstring(Path_DirectoryViewText(path.c_str())).c_str()) == ERROR_SUCCESS);
        CHECK(Path_CanonicalizeWithDocAnchorText(path));
        CHECK(path == expected);
    }
}

TEST_CASE("Path_DirectoryViewText returns the directory part of the path, none of a null path", "[helpers][selection]")
{
    CHECK(Path_DirectoryViewText(nullptr).empty());
    auto const [input, expected] = GENERATE(table<LPCWSTR, LPCWSTR>({
        { L"", L"" },
        { L"filename.txt", L"filename.txt" },
        { L"C:\\", L"C:\\" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\file.txt", L"\\\\?\\C:\\" },
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\folder\\", L"C:\\folder" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"folder \\file.txt", L"folder" },
        { L"\\\\server\\share\\folder\\file.txt", L"\\\\server\\share\\folder" } }));
    std::wstring_view const directory = Path_DirectoryViewText(input);
    CHECK(directory == expected);
    CHECK((directory.empty() || directory.data() == input));
}
