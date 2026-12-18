static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void TestDialogSync()
{
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.chFindPattern = L"old find";
    efr.chReplaceTemplate = L"old replacement";
    efr.bStateChanged = false;
    dialogHasReplace = true;
    dialogFind = L"new find";
    dialogReplace = L"new replacement";
    dialogMatchCase = true;
    CHECK(_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    CHECK(std::wcscmp(efr.chFindPattern.c_str(), dialogFind) == 0);
    CHECK(std::wcscmp(efr.chReplaceTemplate.c_str(), dialogReplace) == 0);
    CHECK((efr.fuFlags & SCFIND_MATCHCASE) && efr.bStateChanged);
    efr.bStateChanged = false;
    CHECK(_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    CHECK(!efr.bStateChanged);
    dialogHasReplace = false;
    dialogFind = L"";
    CHECK(_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    CHECK(efr.chFindPattern.empty());
    CHECK(std::wcscmp(efr.chReplaceTemplate.c_str(), dialogReplace) == 0);

    dialogHasReplace = true;
    wchar_t longFind[256];
    wchar_t longReplace[256];
    std::wmemset(longFind, L'f', 255);
    std::wmemset(longReplace, L'r', 255);
    longFind[255] = longReplace[255] = L'\0';
    dialogFind = longFind;
    dialogReplace = longReplace;
    dialogMatchCase = false;
    efr.bStateChanged = false;
    dialogFailRead = IDC_REPLACETEXT;
    CHECK(!_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    CHECK(efr.chFindPattern.empty() && !efr.bStateChanged);
    dialogFailRead = 0;
    dialogMissingFind = true;
    CHECK(!_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    dialogMissingFind = false;
    dialogShortRead = true;
    CHECK(!_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    dialogShortRead = false;
    dialogGrowingControl = IDC_FINDTEXT;
    dialogLengthCalls = 0;
    CHECK(!_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    dialogGrowingControl = 0;
    CHECK(efr.chFindPattern.empty() && !efr.bStateChanged);
    CHECK(_SetSearchFlags(reinterpret_cast<HWND>(1), &efr));
    CHECK(std::wcscmp(efr.chFindPattern.c_str(), longFind) == 0);
    CHECK(std::wcscmp(efr.chReplaceTemplate.c_str(), longReplace) == 0);
    CHECK(!(efr.fuFlags & SCFIND_MATCHCASE) && efr.bStateChanged);
    CHECK(_SetFindComboTextMB(reinterpret_cast<HWND>(1), "text \xc3\xa9"));
    CHECK(std::wcscmp(dialogSetText, L"text \u00e9") == 0);
    char longUtf8[256];
    std::memset(longUtf8, 'a', 255);
    longUtf8[255] = '\0';
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failConversionAt = failure;
        CHECK(!_SetFindComboTextMB(reinterpret_cast<HWND>(1), longUtf8));
        CHECK(failConversionAt == 0 && diagnostics == before + 1);
    }
    dialogSetTextFailure = true;
    CHECK(!_SetFindComboTextMB(reinterpret_cast<HWND>(1), "new"));
    dialogSetTextFailure = false;
    CHECK(std::wcscmp(dialogSetText, L"text \u00e9") == 0);
    efr.chFindPattern.clear();
    efr.chReplaceTemplate.clear();
}

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    FindReplaceInit();
    TestDialogSync();
    FindReplaceRelease();
    if (failures) { return 1; }
    std::puts("Find pattern tests passed.");
    return 0;
}
