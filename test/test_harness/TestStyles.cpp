#include <stdio.h>
#include <wchar.h>
#include "Helpers.h"
#include "Styles.h"
#include "resource.h"

PEDITLEXER Style_SniffShebang(char* text);
PEDITLEXER Style_MatchLexer(LPCWSTR match, bool checkNames);
PEDITLEXER Style_WildcardMatchLexer(LPCWSTR fileName);

PATHS_T Paths{};
SETTINGS2_T Settings2{};
static const char* sciText = "";
void TestSciGetText(size_t length, char* text) { strncpy_s(text, length + 1, sciText, _TRUNCATE); }
LPCWSTR TestFindExtension(LPCWSTR path) { return PathFindExtensionW(path); }
int TestGetLngString(UINT id, LPWSTR text, int capacity) {
    StringCchCopyW(text, capacity, (id == IDS_MUI_FILTER_ALL) ? L"All|*.*|" : L"Makefiles");
    return 1;
}
void TestPrepareFilterStr(LPWSTR filter) {
    for (; *filter; ++filter) { if (*filter == L'|') { *filter = L'\0'; } }
}
PEDITLEXER TestCurrentLexerPtr() { return &lexMAK; }

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main(void)
{
    // a missing or non-numeric value is no value, so the caller's default stays
    CHECK(Style_StrGetSizeInt(L"bold; size:12") == 12);
    CHECK(Style_StrGetSizeInt(L"size:-3") == -3);
    CHECK(!Style_StrGetSizeInt(L"size:abc").has_value());
    CHECK(!Style_StrGetSizeInt(L"bold").has_value());
    CHECK(Style_StrGetCase(L"case: U") == SC_CASE_UPPER);
    CHECK(Style_StrGetCase(L"case:l") == SC_CASE_LOWER);
    CHECK(!Style_StrGetCase(L"case:x").has_value());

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

    // a binary extension counts without magic bytes; the magic counts for any extension
    sciText = "plain text";
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\disk.iso"));
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\Tool.EXE"));
    CHECK(!Style_MaybeBinaryFile(nullptr, L"C:\\d\\notes.txt"));
    CHECK(!Style_MaybeBinaryFile(nullptr, L"C:\\d\\binary"));
    CHECK(!Style_MaybeBinaryFile(nullptr, L"C:\\d\\a.in"));
    sciText = "MZ\x90";
    CHECK(Style_MaybeBinaryFile(nullptr, L"C:\\d\\notes.txt"));

    // entries are trimmed; filename patterns stay as they are and are not the default extension
    wcscpy_s(lexMAK.szExtensions, ARRAYSIZE(lexMAK.szExtensions), L"Makefile*; mak; make ; cmakelists.txt");
    Paths.CurrentFile = L"C:\\d\\x.mk";
    WCHAR filter[256];
    WCHAR defExt[64] = L"";
    CHECK(Style_GetFileFilterStr(filter, ARRAYSIZE(filter), defExt, ARRAYSIZE(defExt), true));
    static const WCHAR expected[] = L"Makefiles (Makefile*;*.mak;*.make;cmakelists.txt;*.mk)\0Makefile*;*.mak;*.make;cmakelists.txt;*.mk\0All\0*.*\0";
    CHECK(memcmp(filter, expected, sizeof(expected)) == 0);
    CHECK(wcscmp(defExt, L"mak") == 0);
    Paths.CurrentFile = L"C:\\d\\x.make";
    CHECK(Style_GetFileFilterStr(filter, ARRAYSIZE(filter), defExt, ARRAYSIZE(defExt), false));
    static const WCHAR expectedOpen[] = L"All\0*.*\0Makefiles (Makefile*;*.mak;*.make;cmakelists.txt)\0Makefile*;*.mak;*.make;cmakelists.txt\0";
    CHECK(memcmp(filter, expectedOpen, sizeof(expectedOpen)) == 0);

    // color definition hotspot formats of #80112233: red 0x11, green 0x22, blue 0x33 for ARGB
    CHECK(ARGB_TO_COLREF(0x80112233u) == RGB(0x11, 0x22, 0x33) && ARGB_GET_ALPHA(0x80112233u) == 0x80);
    CHECK(RGBA_TO_COLREF(0x80112233u) == RGB(0x80, 0x11, 0x22));
    CHECK(BGRA_TO_COLREF(0x80112233u) == RGB(0x22, 0x11, 0x80));

    if (failures) return 1;
    puts("Styles selection tests passed.");
    return 0;
}
