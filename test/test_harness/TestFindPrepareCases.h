static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Settings.EFR_Data = INIT_EFR_DATA;
    Settings.EFR_Data.chFindPattern = L"settings";
    Settings.EFR_Data.chReplaceTemplate = L"replacement";
    FindReplaceInit();
    SetFindPattern(L"initial");
    CHECK(FindReplacePrepare() == &s_FindReplaceData);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"initial") == 0);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"initial") == 0);
    CHECK(!_EditGetFindStrg(NULL, &s_FindReplaceData, false).empty());
    CHECK(_SetFindComboTextMB(reinterpret_cast<HWND>(1), "initial"));

    wchar_t longPattern[256];
    std::wmemset(longPattern, L'x', 255);
    longPattern[255] = L'\0';
    SetFindPattern(longPattern);
    CHECK(FindReplacePrepare() == &s_FindReplaceData);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), longPattern) == 0);

    Globals.hwndDlgFindReplace = reinterpret_cast<HWND>(1);
    dialogHasReplace = true;
    dialogFind = L"visible";
    dialogReplace = L"visible replacement";
    dialogMatchCase = true;
    CHECK(FindReplacePrepare() == &Settings.EFR_Data);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"visible") == 0);
    CHECK((Settings.EFR_Data.fuFlags & SCFIND_MATCHCASE) != 0);

    dialogFind = L"unread";
    dialogFailRead = IDC_FINDTEXT;
    CHECK(FindReplacePrepare() == NULL);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"visible") == 0);
    dialogFailRead = 0;
    dialogFind = L"visible";

    SetFindPattern(L"command pattern");
    g_flagMatchText = 4 | 8 | 16 | 32;
    CHECK(FindReplacePrepare() == &Settings.EFR_Data);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"command pattern") == 0);
    CHECK((Settings.EFR_Data.fuFlags & (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL)) ==
          (SCFIND_REGEXP | SCFIND_MATCHCASE | SCFIND_DOT_MATCH_ALL));
    CHECK(Settings.EFR_Data.bTransformBS && Settings.EFR_Data.bRegExprSearch);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);

    g_flagMatchText = 0;
    selectionText = "selected";
    CHECK(FindReplaceUseSelection() == &Settings.EFR_Data);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"selected") == 0);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);

    testWorkingForDestroy = &s_FindReplaceData;
    selectionText = "saved selection";
    dialogMenuEnabled = false;
    TestSaveFindCommand(Globals.hwndDlgFindReplace, &s_FindReplaceData);
    CHECK(dialogSavedPatterns == 0 && dialogTextUpdates == 1);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);
    dialogMenuEnabled = true;
    dialogTextUpdates = 0;
    TestSaveFindCommand(Globals.hwndDlgFindReplace, &s_FindReplaceData);
    CHECK(dialogSavedPatterns == 1 && dialogTextUpdates == 1);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"saved selection") == 0);
    dialogFind = L"visible";
    CHECK(_SetSearchFlags(Globals.hwndDlgFindReplace, &s_FindReplaceData));

    selectionText = "selection";
    Globals.bFindReplCopySelOrClip = true;
    dialogSetTextFailure = true;
    CHECK(!TestCopySelection(Globals.hwndDlgFindReplace, IDC_FINDTEXT, &s_FindReplaceData));
    CHECK(!Globals.bFindReplCopySelOrClip);
    dialogSetTextFailure = false;
    Globals.bFindReplCopySelOrClip = true;
    CHECK(TestCopySelection(Globals.hwndDlgFindReplace, IDC_FINDTEXT, &s_FindReplaceData));
    CHECK(std::wcscmp(dialogSetText, L"selection") == 0);
    selectionText = "";
    for (int failure = 1; failure <= 2; ++failure) {
        Globals.bFindReplCopySelOrClip = true;
        failWideConversionAt = failure;
        CHECK(!TestCopySelection(Globals.hwndDlgFindReplace, IDC_FINDTEXT, &s_FindReplaceData));
        CHECK(failWideConversionAt == 0);
    }
    // The box gets the pattern as typed, not the one prepared for the search.
    UINT const flags = s_FindReplaceData.fuFlags;
    s_FindReplaceData.chFindPattern = L"*.txt";
    s_FindReplaceData.bWildcardSearch = true;
    Globals.bFindReplCopySelOrClip = true;
    CHECK(TestCopySelection(Globals.hwndDlgFindReplace, IDC_FINDTEXT, &s_FindReplaceData));
    CHECK(std::wcscmp(dialogSetText, L"*.txt") == 0);
    s_FindReplaceData.bWildcardSearch = false;
    s_FindReplaceData.fuFlags = flags;
    dialogFind = L"visible";

    dialogAllChecked = true;
    dialogFailRead = IDC_FINDTEXT;
    TestAllOccurrencesCommand(Globals.hwndDlgFindReplace, &s_FindReplaceData);
    CHECK(dialogMarkRequests == 0 && dialogMarkerClears == 0 && dialogVisibilityChanges == 0);
    dialogFailRead = 0;
    TestAllOccurrencesCommand(Globals.hwndDlgFindReplace, &s_FindReplaceData);
    CHECK(dialogMarkRequests == 1 && dialogMarkerClears == 0 && dialogVisibilityChanges == 1);
    dialogAllChecked = false;
    TestAllOccurrencesCommand(Globals.hwndDlgFindReplace, &s_FindReplaceData);
    CHECK(dialogMarkerClears == 1 && dialogVisibilityChanges == 2);

    Globals.bFindReplCopySelOrClip = false;
    dialogFailRead = IDC_FINDTEXT;
    FindReplaceShowDialog(false);
    CHECK(dialogDestroyCalls == 0 && dialogCreateCalls == 0 && dialogSwitchCommands == 0);
    CHECK(!Globals.bFindReplCopySelOrClip);
    dialogFailRead = 0;
    FindReplaceShowDialog(false);
    CHECK(dialogDestroyCalls == 1 && dialogCreateCalls == 1 && dialogSwitchCommands == 1);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"visible") == 0);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"visible") == 0);

    SetFindPattern(L"command pattern");
    Globals.hwndDlgFindReplace = reinterpret_cast<HWND>(1);
    g_flagMatchText = 4 | 8 | 16 | 32;
    CHECK(FindReplacePrepare() == &Settings.EFR_Data);
    _PersistFindReplaceData(&s_FindReplaceData);
    CHECK(std::wcscmp(Settings.EFR_Data.chFindPattern.c_str(), L"visible") == 0);
    CHECK(std::wcscmp(Settings.EFR_Data.chReplaceTemplate.c_str(), L"visible replacement") == 0);
    CHECK(std::wcscmp(s_FindReplaceData.chFindPattern.c_str(), L"command pattern") == 0);

    Globals.hwndDlgFindReplace = NULL;
    ReleaseEFR(&Settings.EFR_Data);
    FindReplaceRelease();
    if (failures) { return 1; }
    std::puts("Find preparation tests passed.");
    return 0;
}
