#include "Styles.h"
#include "StylesFakes.h"
#include <catch_amalgamated.hpp>
#include <cstring>
#include <string>

namespace {

struct Extensions {
    Extensions() { ResetStylesFakes(); }
    ~Extensions()
    {
        Restore(lexCPP, cpp);
        Restore(lexPY, py);
        Restore(lexMAK, make);
        styles.lexerID = SCLEX_NULL;
        Style_SetLexer(nullptr, &lexStandard);
    }
    static void Restore(EDITLEXER& lexer, const std::wstring& extensions)
    {
        StringCchCopyW(lexer.szExtensions, COUNTOF(lexer.szExtensions), extensions.c_str());
    }
    std::wstring const cpp = lexCPP.szExtensions;
    std::wstring const py = lexPY.szExtensions;
    std::wstring const make = lexMAK.szExtensions;
};

}

TEST_CASE("A style's size and case are no value when missing or not numeric", "[styles]")
{
    CHECK(Style_StrGetSizeInt(L"bold; size:12") == 12);
    CHECK(Style_StrGetSizeInt(L"size:-3") == -3);
    CHECK_FALSE(Style_StrGetSizeInt(L"size:abc").has_value());
    CHECK_FALSE(Style_StrGetSizeInt(L"bold").has_value());
    CHECK(Style_StrGetCase(L"case: U") == SC_CASE_UPPER);
    CHECK(Style_StrGetCase(L"case:l") == SC_CASE_LOWER);
    CHECK_FALSE(Style_StrGetCase(L"case:x").has_value());
}

TEST_CASE_METHOD(Extensions, "A shebang, an extension or a file name pattern selects the lexer", "[styles]")
{
    char python[] = "#!/usr/bin/env -S python3.11 -u\n";
    char shell[] = "#! C:\\bin\\bash-5.2\n";
    char unknown[] = "#!/usr/bin/unknown\n";
    char noShebang[] = "python\n";
    CHECK(Style_SniffShebang(python) == &lexPY);
    CHECK(Style_SniffShebang(shell) == &lexBASH);
    CHECK(Style_SniffShebang(unknown) == nullptr);
    CHECK(Style_SniffShebang(noShebang) == nullptr);

    Restore(lexCPP, L"cpp; c; *.hpp; Makefile");
    Restore(lexPY, L"py; *.pyw; .pythonrc; \\legacy");
    CHECK(Style_MatchLexer(L"cpp", false) == &lexCPP);
    CHECK(Style_MatchLexer(L"CPP", false) == &lexCPP);
    CHECK(Style_MatchLexer(L"cp", false) == nullptr);
    CHECK(Style_MatchLexer(L"python-mode", true) == &lexPY);
    CHECK(Style_MatchLexer(L"x", true) == nullptr);
    CHECK(Style_WildcardMatchLexer(L"HEADER.HPP") == &lexCPP);
    CHECK(Style_WildcardMatchLexer(L"Makefile") == nullptr);
    CHECK(Style_WildcardMatchLexer(L".pythonrc") == &lexPY);
    CHECK(Style_WildcardMatchLexer(L"legacy") == nullptr);
    CHECK(Style_WildcardMatchLexer(L"unknown.zzz") == nullptr);
    CHECK(Style_WildcardMatchLexer(L"") == nullptr);
}

TEST_CASE_METHOD(Extensions, "A binary extension counts without magic bytes, the magic for any extension", "[styles]")
{
    styles.text = "plain text";
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\disk.iso"));
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\Tool.EXE"));
    CHECK_FALSE(Style_MaybeBinaryFile(nullptr, L"C:\\d\\notes.txt"));
    CHECK_FALSE(Style_MaybeBinaryFile(nullptr, L"C:\\d\\binary"));
    CHECK_FALSE(Style_MaybeBinaryFile(nullptr, L"C:\\d\\a.in"));
    styles.text = "MZ\x90";
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\notes.txt"));
}

TEST_CASE_METHOD(Extensions, "The file filter trims entries and keeps file name patterns as they are", "[styles]")
{
    Restore(lexMAK, L"Makefile*; mak; make ; cmakelists.txt");
    styles.lexerID = SCLEX_MAKEFILE;
    Style_SetLexer(nullptr, &lexMAK);
    REQUIRE(Style_GetCurrentLexerPtr() == &lexMAK);
    Paths.CurrentFile = L"C:\\d\\x.mk";
    WCHAR filter[256];
    WCHAR defExt[64] = L"";
    CHECK(Style_GetFileFilterStr(filter, COUNTOF(filter), defExt, COUNTOF(defExt), true));
    static const WCHAR expected[] = L"Makefiles (Makefile*;*.mak;*.make;cmakelists.txt;*.mk)\0Makefile*;*.mak;*.make;cmakelists.txt;*.mk\0All\0*.*\0";
    CHECK(std::memcmp(filter, expected, sizeof(expected)) == 0);
    // A file name pattern is not the default extension.
    CHECK(std::wstring(defExt) == L"mak");
    Paths.CurrentFile = L"C:\\d\\x.make";
    CHECK(Style_GetFileFilterStr(filter, COUNTOF(filter), defExt, COUNTOF(defExt), false));
    static const WCHAR expectedOpen[] = L"All\0*.*\0Makefiles (Makefile*;*.mak;*.make;cmakelists.txt)\0Makefile*;*.mak;*.make;cmakelists.txt\0";
    CHECK(std::memcmp(filter, expectedOpen, sizeof(expectedOpen)) == 0);
    Paths.CurrentFile.clear();
}

TEST_CASE("The color formats of a definition hotspot read #80112233 as their byte order says", "[styles]")
{
    CHECK(ARGB_TO_COLREF(0x80112233u) == RGB(0x11, 0x22, 0x33));
    CHECK(ARGB_GET_ALPHA(0x80112233u) == 0x80);
    CHECK(RGBA_TO_COLREF(0x80112233u) == RGB(0x80, 0x11, 0x22));
    CHECK(BGRA_TO_COLREF(0x80112233u) == RGB(0x22, 0x11, 0x80));
}
