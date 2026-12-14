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

static void TestPreparedFind()
{
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    efr.chFindPattern = L"current";
    SetFindPattern(L"last");
    CHECK(_EditGetFindStrg(NULL, &efr, true) == L"current");
    CHECK(std::wcscmp(GetFindPattern(), L"current") == 0);

    efr.chFindPattern = L"";
    SetFindPattern(L"last");
    CHECK(_EditGetFindStrg(NULL, &efr, true) == L"last");
    CHECK(std::wcscmp(efr.chFindPattern.c_str(), L"last") == 0);

    efr.chFindPattern = L"";
    SetFindPattern(L"");
    Settings.SearchByClipboardIfEmpty = true;
    clipboardText = L"clipboard";
    mruText = L"history";
    clipboardReads = mruReads = 0;
    CHECK(_EditGetFindStrg(NULL, &efr, true) == L"clipboard");
    CHECK(clipboardReads == 1 && mruReads == 0);

    efr.chFindPattern = L"";
    SetFindPattern(L"");
    clipboardText = L"";
    CHECK(_EditGetFindStrg(NULL, &efr, true) == L"history");
    CHECK(mruReads == 1);
    efr.chFindPattern = L"";
    SetFindPattern(L"");
    mruText = L"";
    bool preparationFailed = true;
    CHECK(_EditGetFindStrg(NULL, &efr, true, &preparationFailed).empty() && !preparationFailed);
    mruText = L"history";

    efr.chFindPattern = L"a*b?c";
    efr.bWildcardSearch = true;
    efr.fuFlags = 0;
    CHECK(_EditGetFindStrg(NULL, &efr, false) == L"a.*b.c");
    CHECK((efr.fuFlags & SCFIND_REGEXP) != 0);
    CHECK(std::wcscmp(GetFindPattern(), L"a*b?c") == 0);

    efr.bWildcardSearch = false;
    efr.fuFlags = 0;
    efr.bTransformBS = true;
    efr.chFindPattern = L"a\\tb";
    CHECK(_EditGetFindStrg(NULL, &efr, false) == L"a\tb");
    efr.fuFlags = SCFIND_REGEXP;
    CHECK(_EditGetFindStrg(NULL, &efr, false) == L"a\\tb");

    wchar_t longText[5001];
    std::wmemset(longText, L'x', 5000);
    longText[5000] = L'\0';
    efr.fuFlags = 0;
    efr.bTransformBS = false;
    efr.chFindPattern = longText;
    CHECK(_EditGetFindStrg(NULL, &efr, false).size() == 5000);
    efr.chFindPattern = L"";
    SetFindPattern(L"");
    clipboardText = longText;
    CHECK(_EditGetFindStrg(NULL, &efr, true).size() == FNDRPL_BUFFER);
    CHECK(clipboardCapacity == FNDRPL_BUFFER + 1);
    efr.chFindPattern = L"";
    SetFindPattern(L"");
    clipboardText = L"";
    mruText = longText;
    CHECK(_EditGetFindStrg(NULL, &efr, true).size() == FNDRPL_BUFFER);

    efr.chFindPattern = L"a*b";
    efr.bWildcardSearch = true;
    efr.fuFlags = 0;
    int const before = diagnostics;
    failPatternHeap = true;
    CHECK(_EditGetFindStrg(NULL, &efr, false).empty());
    CHECK(!failPatternHeap && diagnostics == before + 1 && efr.fuFlags == 0);
    CHECK(std::wcscmp(GetFindPattern(), L"a*b") == 0);
    efr.chFindPattern.clear();
}

static void TestReplacementText()
{
    EDITFINDREPLACE efr = INIT_EFR_DATA;
    int message = SCI_REPLACETARGET;
    efr.chReplaceTemplate = L"\u00e9\U0001f600";
    char* result = _GetReplaceString(NULL, &efr, &message);
    CHECK(result && std::strcmp(result, "\xc3\xa9\xf0\x9f\x98\x80") == 0);
    FreeMem(result);
    efr.chReplaceTemplate = L"";
    result = _GetReplaceString(NULL, &efr, &message);
    CHECK(result && !*result);
    FreeMem(result);
    efr.chReplaceTemplate = L"a\\tb";
    efr.bTransformBS = true;
    result = _GetReplaceString(NULL, &efr, &message);
    CHECK(result && std::strcmp(result, "a\tb") == 0);
    FreeMem(result);
    efr.bTransformBS = false;
    efr.fuFlags = SCFIND_REGEXP;
    efr.chReplaceTemplate = L"\\1";
    result = _GetReplaceString(NULL, &efr, &message);
    CHECK(result && std::strcmp(result, "\\1") == 0 && message == SCI_REPLACETARGETRE);
    FreeMem(result);
    Settings.ReplaceByClipboardTag = true;
    efr.chReplaceTemplate = L"^c";
    result = _GetReplaceString(NULL, &efr, &message);
    CHECK(result && std::strcmp(result, "clipboard") == 0 && message == SCI_REPLACETARGET);
    FreeMem(result);
    Settings.ReplaceByClipboardTag = false;
    for (int failure = 1; failure <= 2; ++failure) {
        failReplacementConversionAt = failure;
        CHECK(!_GetReplaceString(NULL, &efr, &message) && failReplacementConversionAt == 0);
    }
    failPatternHeap = true;
    CHECK(!_GetReplaceString(NULL, &efr, &message) && !failPatternHeap);
}

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    FindReplaceInit();
    CHECK(IsFindPatternEmpty() && LengthOfFindPattern() == 0);

    SetFindPattern(L"wide \u00e9");
    CHECK(!IsFindPatternEmpty() && LengthOfFindPattern() == 6);
    CHECK(std::wcscmp(GetFindPattern(), L"wide \u00e9") == 0);
    SetFindPatternMB("utf8 \xf0\x9f\x98\x80");
    CHECK(std::wcscmp(GetFindPattern(), L"utf8 \U0001f600") == 0);
    CHECK(LengthOfFindPattern() == 7);
    CHECK(SetFindPatternMB("\xff") && std::wcscmp(GetFindPattern(), L"\ufffd") == 0);
    CHECK(SetFindPatternMB(NULL) && IsFindPatternEmpty());
    SetFindPattern(L"prefix suffix");
    SetFindPattern(GetFindPattern() + 7);
    CHECK(std::wcscmp(GetFindPattern(), L"suffix") == 0);
    SetFindPattern(NULL);
    CHECK(IsFindPatternEmpty() && LengthOfFindPattern() == 0);

    SetFindPattern(L"previous");
    for (int failure = 1; failure <= 2; ++failure) {
        int const before = diagnostics;
        failConversionAt = failure;
        CHECK(!SetFindPatternMB("replacement"));
        CHECK(failConversionAt == 0 && diagnostics == before + 1);
        CHECK(std::wcscmp(GetFindPattern(), L"previous") == 0);
    }

    selectionData.chFindPattern.clear();
    selectionText = "selection \xc3\xa9";
    CHECK(FindReplaceUseSelection() == &selectionData);
    CHECK(prepared == 1 && std::wcscmp(GetFindPattern(), L"selection \u00e9") == 0);
    CHECK(std::wcscmp(selectionData.chFindPattern.c_str(), L"selection \u00e9") == 0);
    char longSelection[256];
    std::memset(longSelection, 'y', 255);
    longSelection[255] = '\0';
    selectionText = longSelection;
    failConversionAt = 2;
    CHECK(FindReplaceUseSelection() == NULL);
    CHECK(failConversionAt == 0 && prepared == 1);
    CHECK(std::wcscmp(GetFindPattern(), L"selection \u00e9") == 0);
    selectionText = "";
    CHECK(FindReplaceUseSelection() == NULL && prepared == 1);
    selectionData.chFindPattern.clear();
    TestDialogSync();
    TestPreparedFind();
    TestReplacementText();
    FindReplaceRelease();
    if (failures) { return 1; }
    std::puts("Find pattern tests passed.");
    return 0;
}
