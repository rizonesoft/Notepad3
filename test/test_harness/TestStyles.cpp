#include <stdio.h>
#include <wchar.h>
#include "Helpers.h"
#include "Styles.h"

PEDITLEXER Style_SniffShebang(char* text);
PEDITLEXER Style_MatchLexer(LPCWSTR match, bool checkNames);
PEDITLEXER Style_WildcardMatchLexer(LPCWSTR fileName);

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main(void)
{
    char python[] = "#!/usr/bin/env -S python3.11 -u\n";
    char shell[] = "#! C:\\bin\\bash-5.2\n";
    char unknown[] = "#!/usr/bin/unknown\n";
    char noShebang[] = "python\n";
    CHECK(Style_SniffShebang(python) == &lexPY);
    CHECK(Style_SniffShebang(shell) == &lexBASH);
    CHECK(Style_SniffShebang(unknown) == NULL);
    CHECK(Style_SniffShebang(noShebang) == NULL);

    wcscpy_s(lexCPP.szExtensions, ARRAYSIZE(lexCPP.szExtensions), L"cpp; c; *.hpp; Makefile");
    wcscpy_s(lexPY.szExtensions, ARRAYSIZE(lexPY.szExtensions), L"py; *.pyw; .pythonrc; \\legacy");
    CHECK(Style_MatchLexer(L"cpp", false) == &lexCPP);
    CHECK(Style_MatchLexer(L"CPP", false) == &lexCPP);
    CHECK(Style_MatchLexer(L"cp", false) == NULL);
    CHECK(Style_MatchLexer(L"python-mode", true) == &lexPY);
    CHECK(Style_MatchLexer(L"x", true) == NULL);
    CHECK(Style_WildcardMatchLexer(L"HEADER.HPP") == &lexCPP);
    CHECK(Style_WildcardMatchLexer(L"Makefile") == NULL);
    CHECK(Style_WildcardMatchLexer(L".pythonrc") == &lexPY);
    CHECK(Style_WildcardMatchLexer(L"legacy") == NULL);
    CHECK(Style_WildcardMatchLexer(L"unknown.zzz") == NULL);
    CHECK(Style_WildcardMatchLexer(L"") == NULL);

    // color definition hotspot formats of #80112233: red 0x11, green 0x22, blue 0x33 for ARGB
    CHECK(ARGB_TO_COLREF(0x80112233u) == RGB(0x11, 0x22, 0x33) && ARGB_GET_ALPHA(0x80112233u) == 0x80);
    CHECK(RGBA_TO_COLREF(0x80112233u) == RGB(0x80, 0x11, 0x22));
    CHECK(BGRA_TO_COLREF(0x80112233u) == RGB(0x22, 0x11, 0x80));

    if (failures) return 1;
    puts("Styles selection tests passed.");
    return 0;
}
