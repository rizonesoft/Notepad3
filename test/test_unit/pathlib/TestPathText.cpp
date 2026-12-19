#include "PathLibFakes.h"
#include "PathLib.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <string_view>

namespace {

void CheckQuoting(LPCWSTR input, bool force, LPCWSTR quoted, LPCWSTR unquoted)
{
    std::wstring result;
    Path_AppendQuotedSpaces(result, input, force);
    CHECK(result == quoted);
    CHECK(Path_UnQuoteSpacesView(result) == unquoted);
}

// A base directory that does not exist; canonicalization joins without touching the disk.
std::wstring Base()
{
    WCHAR temp[MAX_PATH];
    DWORD const length = GetTempPathW(ARRAYSIZE(temp), temp);
    REQUIRE(length > 0);
    REQUIRE(length < ARRAYSIZE(temp));
    return std::wstring(temp) + L"np3-pathlib-" + std::to_wstring(GetCurrentProcessId());
}

}

TEST_CASE("The file name and extension are found in every path form", "[pathlib][text]")
{
    struct NameCase { LPCWSTR input; LPCWSTR file; LPCWSTR ext; } const nameCases[] = {
        { L"", L"", L"" },
        { L"name.txt", L"name.txt", L".txt" },
        { L"name", L"name", L"" },
        { L"archive.tar.gz", L"archive.tar.gz", L".gz" },
        { L"C:", L"", L"" },
        { L"C:relative.txt", L"relative.txt", L".txt" },
        { L"C:sub\\name.ext", L"name.ext", L".ext" },
        { L"\\\\?\\C:relative.txt", L"relative.txt", L".txt" },
        { L"C:\\", L"", L"" },
        { L"C:\\a.b\\file.txt", L"file.txt", L".txt" },
        { L"C:\\dir.name\\file", L"file", L"" },
        { L"C:\\dir\\", L"", L"" },
        { L"C:/folder/name.ext", L"name.ext", L".ext" },
        { L"C:/", L"", L"" },
        { L"folder/child\\file.ext", L"file.ext", L".ext" },
        { L"/relative/file.txt", L"file.txt", L".txt" },
        { L"folder\\", L"", L"" },
        { L".hidden", L".hidden", L".hidden" },
        { L"\\\\server\\share", L"", L"" },
        { L"\\\\server\\share\\", L"", L"" },
        { L"\\\\server\\share.ext", L"", L"" },
        { L"\\\\server\\\\file.txt", L"", L"" },
        { L"\\\\server/share\\file.txt", L"file.txt", L".txt" },
        { L"\\\\server/share/file.txt", L"file.txt", L".txt" },
        { L"\\\\server\\share\\file.txt", L"file.txt", L".txt" },
        { L"\\\\?\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\.\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\?\\C:\\folder\\item.txt", L"item.txt", L".txt" },
        { L"\\\\.\\device\\file.txt", L"file.txt", L".txt" },
        { L"file.\U0001F600", L"file.\U0001F600", L".\U0001F600" }
    };
    CHECK_FALSE(Path_IsValidUNCPath(L""));
    CHECK(Path_FindFileNamePath(nullptr) == nullptr);
    CHECK(Path_FindExtensionPath(nullptr) == nullptr);
    for (const auto& c : nameCases) {
        CAPTURE(c.input);
        size_t const length = wcslen(c.input);
        LPCWSTR const file = Path_FindFileNamePath(c.input);
        LPCWSTR const ext = Path_FindExtensionPath(c.input);
        REQUIRE(file);
        REQUIRE(ext);
        CHECK(std::wstring_view(file) == c.file);
        CHECK(std::wstring_view(ext) == c.ext);
        CHECK(file == c.input + length - wcslen(c.file));
        CHECK(ext == c.input + length - wcslen(c.ext));
    }
}

TEST_CASE("Paths compare case-insensitively and by prefix", "[pathlib][text]")
{
    std::wstring const empty;
    CHECK(Path_StrgComparePathText(L"C:\\work\\folder", L"c:\\WORK\\folder", nullptr, false, false) == 0);
    CHECK(Path_StrgComparePathText(empty.c_str(), empty.c_str(), nullptr, false, false) == -1);
    CHECK(Path_StrgComparePathText(L"C:\\work\\folder", empty.c_str(), nullptr, false, false) == 1);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", nullptr, false, false) == 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"C:\\Work\\Other.txt", nullptr, false, false) < 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"", nullptr, false, false) > 0);
    CHECK(Path_StrgComparePathText(L"", L"C:\\Work\\File.txt", nullptr, false, false) < 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT") == 0);

    std::wstring const base = Base();
    std::wstring const expected = base + L"\\two.txt";
    CHECK(Path_StrgComparePathText(L"one\\..\\two.txt", expected.c_str(), base.c_str(), true, false) == 0);
    CHECK(Path_StrgComparePathText(L"one\\..\\two.txt", L"C:\\Work\\Other.txt", base.c_str(), true, false) != 0);
    CHECK(Path_StrgComparePathText(L"", L"C:\\Work\\File.txt", base.c_str(), true, false) < 0);

    // An exact match must not allocate, so it survives allocation failure.
    TestFailNew(1);
    int const exact = Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", nullptr, false, false);
    bool const allocated = TestNewFailed();
    TestFailNew(0);
    CHECK(exact == 0);
    CHECK_FALSE(allocated);

    struct PrefixCase { LPCWSTR prefix; LPCWSTR target; bool result; } const prefixCases[] = {
        { L"C:\\folder", L"c:\\FOLDER\\child", true },
        { L"C:\\folder", L"C:\\folder2", false },
        { L"C:\\folder", L"C:\\folder", true },
        { L"C:\\folder\\", L"C:\\folder\\child", true },
        { L"C:\\", L"C:\\folder", true },
        { L"C:\\\u00C4rger", L"C:\\\u00E4rger\\child", true },
        { L"C:\\folder\\..\\item", L"C:\\item\\child", true },
        { L"C:/folder", L"C:\\folder\\child", true },
        { L"C:\\longer", L"C:\\long", false },
        { L"", L"C:\\folder", false },
        { L"\\\\server\\share", L"\\\\SERVER\\share\\file", true }
    };
    for (const auto& c : prefixCases) {
        CAPTURE(c.prefix, c.target);
        CHECK(Path_IsPrefixText(c.prefix, c.target) == c.result);
    }
}

TEST_CASE("Paths are appended, quoted, cut to their directory and given an extension", "[pathlib][text]")
{
    std::wstring path = L"C:\\work\\folder";
    Path_AppendText(path, L"..\\file name.txt");
    CHECK(path == L"C:\\work\\file name.txt");
    CHECK(std::wstring_view(Path_FindFileNamePath(path.c_str())) == L"file name.txt");
    CHECK(std::wstring_view(Path_FindExtensionPath(path.c_str())) == L".txt");
    CheckQuoting(path.c_str(), false, L"\"C:\\work\\file name.txt\"", L"C:\\work\\file name.txt");

    struct AppendCase { LPCWSTR base; LPCWSTR more; LPCWSTR result; } const appendCases[] = {
        { L"C:\\base", L"child\\..\\file", L"C:\\base\\file" },
        { L"C:\\base\\", L"child", L"C:\\base\\child" },
        { L"C:\\base", L"\\child", L"C:\\child" },
        { L"\\\\?\\C:\\base", L"\\child", L"\\\\?\\C:\\child" },
        { L"\\\\server\\share\\folder", L"/child", L"\\\\server\\share\\child" },
        { L"", L"child", L"child" },
        { L"C:\\base\\..", L"", L"C:\\base\\.." },
        { L"\\\\server\\share\\folder", L"..\\file", L"\\\\server\\share\\file" },
        { L"C:\\base", L"D:\\other\\file", L"D:\\other\\file" },
        { L"C:\\base", L"\\\\server\\share\\file", L"\\\\server\\share\\file" },
        { L"C:\\base", L"\\\\?\\D:\\file", L"\\\\?\\D:\\file" },
        { L"C:\\base", L"D:file", L"D:file" },
        { L"c:\\base", L"C:file", L"c:\\base\\file" }
    };
    for (const auto& c : appendCases) {
        CAPTURE(c.base, c.more);
        std::wstring text(c.base);
        Path_AppendText(text, c.more);
        CHECK(text == c.result);
    }
    path = L"C:\\base\\folder";
    Path_AppendText(path, Path_FindFileNamePath(path.c_str()));
    CHECK(path == L"C:\\base\\folder\\folder");
    path.clear();
    Path_AppendText(path, L"");
    CHECK(path.empty());

    struct RemoveSpecCase { LPCWSTR input; LPCWSTR result; } const removeSpecCases[] = {
        { L"", L"" },
        { L"filename.txt", L"filename.txt" },
        { L"C:\\", L"C:\\" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\", L"\\\\?\\C:\\" },
        { L"\\\\?\\C:\\file.txt", L"\\\\?\\C:\\" },
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\folder\\", L"C:\\folder" },
        { L"C:\\\x03a9\\file.txt", L"C:\\\x03a9" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"folder \\file.txt", L"folder" }
    };
    for (const auto& c : removeSpecCases) {
        CAPTURE(c.input);
        CHECK(Path_DirectoryViewText(c.input) == c.result);
    }

    struct QuoteCase { LPCWSTR input; bool force; LPCWSTR quoted; LPCWSTR unquoted; } const quoteCases[] = {
        { L"", false, L"", L"" },
        { L"", true, L"\"\"", L"" },
        { L"simple", false, L"simple", L"simple" },
        { L"simple", true, L"\"simple\"", L"simple" },
        { L"two words", false, L"\"two words\"", L"two words" },
        { L"two\twords", false, L"two\twords", L"two\twords" },
        { L"\"already quoted", false, L"\"already quoted", L"already quoted" },
        { L"\"\x03a9\"", false, L"\"\x03a9\"", L"\x03a9" },
        { L"\x3000\"name\"\x3000", false, L"\x3000\"name\"\x3000", L"\x3000\"name\"\x3000" },
        { L" \"\" spaced \"\" ", false, L"\" \"\" spaced \"\" \"", L"spaced" },
        // a quoted trailing backslash would escape the closing quote; a root keeps its meaning
        { L"\\\\srv\\my share\\", false, L"\"\\\\srv\\my share\"", L"\\\\srv\\my share" },
        { L"C:\\my dir\\\\", false, L"\"C:\\my dir\"", L"C:\\my dir" },
        { L"D:\\", true, L"\"D:\\.\"", L"D:\\." },
        { L"\\", true, L"\"\\.\"", L"\\." },
        { L"D:", true, L"\"D:\"", L"D:" },
        { L"no\\space\\", false, L"no\\space\\", L"no\\space\\" }
    };
    for (const auto& c : quoteCases) {
        CAPTURE(c.input, c.force);
        CheckQuoting(c.input, c.force, c.quoted, c.unquoted);
    }

    struct ExtensionCase { LPCWSTR base; LPCWSTR extension; LPCWSTR result; } const extensionCases[] = {
        { L"C:\\folder.name\\file.txt", L"ini", L"C:\\folder.name\\file.ini" },
        { L"C:\\folder\\file", L".log", L"C:\\folder\\file.log" },
        { L"C:\\folder\\file.old", L"", L"C:\\folder\\file" },
        { L"C:\\folder\\.hidden", L"txt", L"C:\\folder\\.txt" },
        { L"C:\\folder\\file", L".", L"C:\\folder\\file." },
        { L"", L"txt", L".txt" }
    };
    for (const auto& c : extensionCases) {
        CAPTURE(c.base, c.extension);
        path = c.base;
        Path_RenameExtensionText(path, c.extension);
        CHECK(path == c.result);
    }
    LPCWSTR const stems[][2] = {
        { L"", L"" }, { L"name", L"name" }, { L"C:\\folder.name\\file.txt", L"C:\\folder.name\\file" },
        { L"C:\\folder\\.hidden", L"C:\\folder\\" }, { L"%SystemRoot%\\x.ini", L"%SystemRoot%\\x" }
    };
    LPCWSTR const suffixes[][2] = { { L"", L"" }, { L"ini", L".ini" }, { L".log", L".log" }, { L".", L"." } };
    for (const auto& stem : stems) {
        for (const auto& suffix : suffixes) {
            CAPTURE(stem[0], suffix[0]);
            path = stem[0];
            Path_RenameExtensionText(path, suffix[0]);
            CHECK(path == std::wstring(stem[1]) + suffix[1]);
        }
    }
    path = L"C:\\folder\\name.longextension";
    Path_RenameExtensionText(path, Path_FindExtensionPath(path.c_str()));
    CHECK(path == L"C:\\folder\\name.longextension");
}

TEST_CASE("Path_CanonicalizeText resolves dots, separators, quotes and blanks", "[pathlib][text]")
{
    std::wstring path = L"..\\child\\..\\name";
    CHECK(Path_IsRelativePath(path.c_str()));
    CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
    CHECK(path == L"..\\name");
    path = L" \t\"C:/folder/../name\" \r\n";
    CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
    CHECK(path == L"C:\\name");
    path = L" \"C:\\folder\\\u3000\U0001f600\" ";
    CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
    CHECK(path == L"C:\\folder\\\u3000\U0001f600");
    // a code unit above the byte range whose low byte is a blank (0x0B) is part of the name
    path = L"C:\\folder\\test\u4E0B";
    CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
    CHECK(path == L"C:\\folder\\test\u4E0B");
    struct CanonicalCase { LPCWSTR input; LPCWSTR result; } const canonicalCases[] = {
        { L"C:\\a\\..", L"C:\\" },
        { L"C:\\..\\x", L"C:\\x" },
        { L"C:\\a\\..\\..\\x", L"C:\\x" },
        { L"C:\\.", L"C:\\" },
        { L"C:\\a\\b\\..\\c", L"C:\\a\\c" },
        { L"\\\\server\\share\\..\\x", L"\\\\server\\share\\x" },
        { L"\\\\server\\share\\a\\..\\..\\x", L"\\\\server\\share\\x" },
        { L"\\\\?\\C:\\..\\x", L"\\\\?\\C:\\x" },
        { L"\\\\?\\UNC\\server\\share\\..\\x", L"\\\\?\\UNC\\server\\share\\x" },
        { L"\\..\\x", L"\\x" },
        { L"..\\x", L"..\\x" }
    };
    for (const auto& c : canonicalCases) {
        CAPTURE(c.input);
        path = c.input;
        CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
        CHECK(path == c.result);
    }

    std::wstring const base = Base();
    path = L"one\\..\\two.txt";
    CHECK(Path_CanonicalizeText(path, base.c_str()) == ERROR_SUCCESS);
    CHECK(path == base + L"\\two.txt");
    path = L"relative\\item.txt";
    std::wstring other = path;
    CHECK(Path_CanonicalizeText(path, path.c_str()) == Path_CanonicalizeText(other, L"relative\\item.txt"));
    CHECK(path == other);
    path = L"one\\..\\two.txt";
    Path_NormalizeText(path, base.c_str(), false, false, false);
    CHECK(path == base + L"\\two.txt");
    path = L"\\rooted\\two.txt";
    CHECK(Path_CanonicalizeText(path, L"D:\\Work\\Folder") == ERROR_SUCCESS);
    CHECK(path == L"D:\\rooted\\two.txt");
    path = L"%TEMP%\\subdir\\..\\item.txt";
    other = path;
    Path_NormalizeText(path, path.c_str(), false, false, false);
    Path_NormalizeText(other, L"%TEMP%\\subdir\\..\\item.txt", false, false, false);
    CHECK_FALSE(path.empty());
    CHECK(path == other);

    std::wstring const longPath = L"C:\\" + std::wstring(297, L'a');
    path = longPath;
    CHECK(Path_CanonicalizeText(path, nullptr) == ERROR_SUCCESS);
    CHECK((path == longPath || path == L"\\\\?\\" + longPath));
}

TEST_CASE("Roots, UNC paths and relative paths are recognized", "[pathlib][text]")
{
    CHECK(Path_IsValidUNCPath(L"\\\\server\\share\\folder"));
    CHECK_FALSE(Path_IsRelativePath(L"\\\\server\\share\\folder"));

    struct RootCase { LPCWSTR input; bool validUNC; bool stripped; LPCWSTR result; } const rootCases[] = {
        { L"relative\\file", false, false, L"relative\\file" },
        { L"C:relative.txt", false, true, L"C:relative.txt" },
        { L"C:\\folder\\file", false, true, L"C:\\" },
        { L"C:/folder/file", false, true, L"C:/" },
        { L"\\\\server", false, true, L"\\\\server" },
        { L"\\\\server\\share", true, true, L"\\\\server\\share" },
        { L"\\\\server/share/folder", true, true, L"\\\\server/share/" },
        { L"\\\\server\\share\\folder", true, true, L"\\\\server\\share\\" },
        { L"\\\\?\\UNC\\server\\share\\folder", true, true, L"\\\\?\\UNC\\server\\share\\" },
        { L"\\\\.\\UNC\\server\\share\\folder", true, true, L"\\\\.\\UNC\\server\\share\\" }
    };
    for (const auto& c : rootCases) {
        CAPTURE(c.input);
        CHECK(Path_IsValidUNCPath(c.input) == c.validUNC);
        CHECK(Path_RootViewText(c.input) == (c.stripped ? c.result : L""));
    }
    // a view is not read past its length, even when its source continues
    std::wstring_view const serverOnly = std::wstring_view(L"\\\\server\\share\\folder").substr(0, 8);
    CHECK_FALSE(Path_IsValidUNCPath(serverOnly));
    CHECK(Path_RootViewText(serverOnly) == L"\\\\server");
    CHECK(Path_RootViewText(std::wstring_view(L"C:\\folder").substr(0, 2)) == L"C:");

    CHECK(Path_IsRelativePath(nullptr));
    struct RelativeCase { LPCWSTR input; bool relative; bool rootRelative; } const relativeCases[] = {
        { L"", true, false }, { L"file.exe", true, false }, { L"..\\file.exe", true, false },
        { L"C:file.exe", true, false }, { L"C:\\file.exe", false, false }, { L"\\rooted", true, true },
        { L"\\\\server\\share", false, false }, { L"\\\\server\\share\\file", false, false },
        { L"\\\\?\\C:\\file", false, false }, { L"\\\\?\\UNC\\server\\share\\file", false, false },
        { L"\\\\.\\UNC\\server\\share\\file", false, false }, { L"\\\\.\\device\\file", false, false },
        { L"\\\\?\\Volume{00000000-0000-0000-0000-000000000000}\\file", false, false },
        { L"/rooted", true, true },
        { L":\\file", true, false }, { L"0:\\file", true, false }, { L"@:\\file", true, false },
        { L"\"C:\\one.txt\" \"C:\\two.txt\"", true, false }
    };
    for (const auto& c : relativeCases) {
        CAPTURE(c.input);
        CHECK(Path_IsRelativePath(c.input) == c.relative);
        CHECK(Path_IsRootRelativePath(c.input) == c.rootRelative);
    }
    struct LongCase { LPCWSTR prefix; bool relative; } const longCases[] = {
        { L"relative\\", true }, { L"C:\\", false }, { L"\\\\server\\share\\", false },
        { L"\\\\?\\C:\\", false }, { L"\\\\?\\UNC\\server\\share\\", false },
        { L"\\\\?\\Volume{00000000-0000-0000-0000-000000000000}\\", false }
    };
    for (const auto& c : longCases) {
        CAPTURE(c.prefix);
        std::wstring const input = std::wstring(c.prefix) + std::wstring(MAX_PATH + 5, L'x');
        CHECK(Path_IsRelativePath(input.c_str()) == c.relative);
        CHECK_FALSE(Path_IsRootRelativePath(input.c_str()));
    }
}

TEST_CASE("Path_GetDisplayNamePath abbreviates the name to its buffer", "[pathlib][text]")
{
    struct DisplayCase {
        LPCWSTR source;
        LPCWSTR replacement;
        DWORD capacity;
        bool stripPath;
        LPCWSTR result;
    } const displayCases[] = {
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, 25, true, L"abcdefghijklmnopqrst.txt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, 16, true, L"abc ... txt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, 13, true, L"a ... xt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, 12, true, L"abcdefghijk" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", nullptr, 16, false, L"C:\\ ... txt" },
        { L"C:\\folder\\", nullptr, 16, true, L"" },
        { L"", L"fallback", 16, true, L"fallback" },
        { L"", nullptr, 16, true, L"unchanged" },
        { L"C:\\file", nullptr, 0, true, L"unchanged" }
    };
    for (const auto& c : displayCases) {
        CAPTURE(c.source, c.capacity, c.stripPath);
        WCHAR display[64] = L"unchanged";
        Path_GetDisplayNamePath(display, c.capacity, c.source, c.replacement, c.stripPath);
        CHECK(std::wstring_view(display) == c.result);
    }
    WCHAR const surrogateName[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', 0xD83D, 0xDE00, L'x', L'\0' };
    WCHAR truncated[12] = {};
    Path_GetDisplayNamePath(truncated, ARRAYSIZE(truncated), surrogateName, nullptr, false);
    CHECK(std::wstring_view(truncated) == L"0123456789");
    // the abbreviation keeps a pair whole before and after the infix
    WCHAR abbreviated[16] = {};
    Path_GetDisplayNamePath(abbreviated, ARRAYSIZE(abbreviated), L"ab\U0001F600cdefghijklmnopqrstuvwxyz", nullptr, false);
    CHECK(std::wstring_view(abbreviated) == L"ab ... wxyz");
    Path_GetDisplayNamePath(abbreviated, ARRAYSIZE(abbreviated), L"abcdefghijklmnopqrstuvwx\U0001F600yz", nullptr, false);
    CHECK(std::wstring_view(abbreviated) == L"abc ... yz");
    WCHAR displayAlias[64] = L"C:\\folder\\abcdefghijklmnopqrst.txt";
    Path_GetDisplayNamePath(displayAlias, 16, displayAlias, nullptr, true);
    CHECK(std::wstring_view(displayAlias) == L"abc ... txt");
}

TEST_CASE("Path_RelativePathToText relates two paths on the same root", "[pathlib][text]")
{
    struct RelativeCase {
        LPCWSTR from;
        DWORD fromAttributes;
        LPCWSTR to;
        DWORD toAttributes;
        bool sameRoot;
        LPCWSTR result;
    } const relativeCases[] = {
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\dir\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"file.txt" },
        { L"C:\\base\\source.txt", FILE_ATTRIBUTE_NORMAL, L"C:\\base\\target.txt", FILE_ATTRIBUTE_NORMAL, true, L"target.txt" },
        { L"C:\\base\\one\\file.txt", FILE_ATTRIBUTE_NORMAL, L"C:\\base\\two\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"..\\two\\file.txt" },
        { L"C:\\base\\alpha", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\beta", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\beta\\" },
        { L"C:\\base\\alpha\\\\", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\beta\\", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\beta\\" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, true, L"" },
        { L"C:\\", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"base\\file.txt" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"D:\\other\\dir\\", FILE_ATTRIBUTE_DIRECTORY, false, L"D:\\other\\dir\\" },
        { L"\\\\server\\share\\one\\", FILE_ATTRIBUTE_DIRECTORY, L"\\\\server\\share\\two\\", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\two\\" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"D:\\other\\file.txt", FILE_ATTRIBUTE_NORMAL, false, L"D:\\other\\file.txt" },
        { L"\\\\server\\share\\one\\file", FILE_ATTRIBUTE_NORMAL, L"\\\\server\\share\\two\\file", FILE_ATTRIBUTE_NORMAL, true, L"..\\two\\file" },
        { L"relative\\one", FILE_ATTRIBUTE_NORMAL, L"relative\\two", FILE_ATTRIBUTE_NORMAL, false, L"relative\\two" },
        { L"C:\\a\\b", FILE_ATTRIBUTE_DIRECTORY, L"C:\\a\\b2\\f.txt", FILE_ATTRIBUTE_NORMAL, true, L"..\\b2\\f.txt" },
        { L"C:\\a\\b\\c", FILE_ATTRIBUTE_DIRECTORY, L"C:\\a\\b", FILE_ATTRIBUTE_NORMAL, true, L"..\\..\\b" },
        { L"C:\\\u00C4rger", FILE_ATTRIBUTE_DIRECTORY, L"C:\\\u00E4rger\\f.txt", FILE_ATTRIBUTE_NORMAL, true, L"f.txt" }
    };
    std::wstring relative = L"previous";
    for (const auto& c : relativeCases) {
        CAPTURE(c.from, c.to);
        RelativePathResult const result = Path_RelativePathToText(relative, c.from, c.fromAttributes, c.to, c.toAttributes);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK(result.relative == c.sameRoot);
        CHECK(relative == c.result);
    }

    SECTION("The receiver may alias either input")
    {
        std::wstring path = L"C:\\base\\dir";
        std::wstring other = L"C:\\base\\dir\\file.txt";
        RelativePathResult result = Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK(result.relative);
        CHECK(path == L"file.txt");
        path = L"C:\\base\\dir";
        result = Path_RelativePathToText(other, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK(result.relative);
        CHECK(other == L"file.txt");
        other = L"D:\\other\\file.txt";
        result = Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK_FALSE(result.relative);
        CHECK(path == L"D:\\other\\file.txt");
        path = L"C:\\base\\dir";
        result = Path_RelativePathToText(other, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK_FALSE(result.relative);
        CHECK(other == L"D:\\other\\file.txt");
        result = Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, path.c_str(), FILE_ATTRIBUTE_DIRECTORY);
        CHECK(result.error == ERROR_SUCCESS);
        CHECK(result.relative);
        CHECK(path.empty());
    }

    SECTION("An empty input is invalid and keeps the receiver")
    {
        LPCWSTR const quotedEmpty = L"\"\"";
        LPCWSTR const file = L"D:\\other\\file.txt";
        relative = L"previous";
        for (auto const& [from, to] : { std::pair{ L"", file }, std::pair{ file, L"" },
                                        std::pair{ quotedEmpty, file }, std::pair{ file, quotedEmpty } }) {
            CAPTURE(from, to);
            RelativePathResult const result = Path_RelativePathToText(relative, from, FILE_ATTRIBUTE_NORMAL, to, FILE_ATTRIBUTE_NORMAL);
            CHECK(result.error == ERROR_INVALID_PARAMETER);
            CHECK_FALSE(result.relative);
        }
        CHECK(relative == L"previous");
    }
}
