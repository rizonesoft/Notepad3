// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* MuiLanguage.c                                                               *
*   General MUI Language support functions                                    *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/



#include "TargetVersion.h"
#include "Helpers.h"

#include <cassert>
#include <clocale>
#include <commctrl.h>
#include <muiload.h>

#include "PathLib.h"
#include "Config/IniFile.h"
#include "Dialogs.h"
#include "Encoding.h"

#include "MuiLanguage.h"

//=============================================================================


//=============================================================================
//
//  GetMUILanguageIndexByLocaleName
//  deprecated LANGID (!!!)
//
LANGID GetLangIdByLocaleName(LPCWSTR pLocaleName) {

    if (StrIsNotEmpty(pLocaleName)) {
        WCHAR wchLngLocalName[LOCALE_NAME_MAX_LENGTH + 1];
        int res = ResolveLocaleName(pLocaleName, wchLngLocalName, COUNTOF(wchLngLocalName));
        if (res > 0) {
            // get LANGID
            DWORD value = 0;
            res = GetLocaleInfoEx(wchLngLocalName, LOCALE_ILANGUAGE | LOCALE_RETURN_NUMBER, reinterpret_cast<LPWSTR>(&value), sizeof(value) / sizeof(WCHAR));
            if (res > 0) {
                return static_cast<LANGID>(value);
            }
        }
    }
    return 1033; // (!) en-US, not MUI_BASE_LNG_ID
}
//=============================================================================
//=============================================================================

grepWinLng_t grepWinLangFileName[] = {
    { L"en-US", L"" },  // build-in language
    { L"af-ZA", L"Afrikaans.lang" },
    { L"be-BY", L"Belarusian.lang" },
    { L"de-DE", L"German.lang" },
    { L"el-GR", L"Greek.lang" },
    { L"en-GB", L"English British.lang" }, // translation in progress
    { L"es-ES", L"Spanish.lang" },
    { L"fi-FI", L"Finnish.lang" }, // translation in progress
    { L"fr-FR", L"French.lang" },
    { L"hi-IN", L"Hindi.lang" },
    { L"hu-HU", L"Hungarian.lang" },
    { L"id-ID", L"Indonesian.lang" }, // translation in progress
    { L"it-IT", L"Italian.lang" },
    { L"ja-JP", L"Japanese.lang" },
    { L"ko-KR", L"Korean.lang" },
    { L"nl-NL", L"Dutch.lang" },
    { L"pl-PL", L"Polish.lang" },
    { L"pt-BR", L"Portuguese Brazilian.lang" },
    { L"pt-PT", L"Portuguese.lang" },
    { L"ru-RU", L"Russian.lang" },
    { L"sk-SK", L"Slovak.lang" },
    { L"sv-SE", L"Swedish.lang" },
    { L"tr-TR", L"Turkish.lang" },
    { L"vi-VN", L"Vietnamese.lang" }, // translation in progress
    { L"zh-CN", L"Chinese Simplified.lang" },
    { L"zh-TW", L"Chinese Traditional.lang" }
};

unsigned grepWinLang_CountOf() {
    return COUNTOF(grepWinLangFileName);
};

// -----------------------------------------------------------------------------

grepWinLng_t grepWinLangFileNamePortableApps[] = {
    { L"en-US", L"" },  // build-in language
    { L"af-ZA", L"Afrikaans.lang" },
    { L"be-BY", L"Belarusian.lang" },
    { L"de-DE", L"German.lang" },
    { L"el-GR", L"Greek.lang" },
    { L"en-GB", L"" }, // not in grepWinPortable (yet)
    { L"es-ES", L"Spanish.lang" },
    { L"fi-FI", L"" }, // not in grepWinPortable (yet)
    { L"fr-FR", L"French.lang" },
    { L"hi-IN", L"Hindi.lang" },
    { L"hu-HU", L"Hungarian.lang" },
    { L"id-ID", L"" }, // not in grepWinPortable (yet)
    { L"it-IT", L"Italian.lang" },
    { L"ja-JP", L"Japanese.lang" },
    { L"ko-KR", L"Korean.lang" },
    { L"nl-NL", L"Dutch.lang" },
    { L"pl-PL", L"Polish.lang" },
    { L"pt-BR", L"Portuguese_Brazilian.lang" },
    { L"pt-PT", L"Portuguese.lang" },
    { L"ru-RU", L"Russian.lang" },
    { L"sk-SK", L"Slovak.lang" },
    { L"sv-SE", L"Swedish.lang" },
    { L"tr-TR", L"Turkish.lang" },
    { L"vi-VN", L"" },  // not in grepWinPortable (yet)
    { L"zh-CN", L"ChineseSimplified.lang" },
    { L"zh-TW", L"ChineseTraditional.lang" }
};

unsigned grepWinLangPortApps_CountOf() {
    return COUNTOF(grepWinLangFileNamePortableApps);
};

//=============================================================================
//
//  _LngStrToMultiLngStr
//
//
static bool _LngStrToMultiLngStr(LPWSTR const pLngStr, LPWSTR pLngMultiStr, size_t cchLngMultiStrCnt) {

    bool rtnVal = true;

    size_t strLen = StringCchLenW(pLngStr, 0);

    if ((strLen > 0) && pLngMultiStr && (cchLngMultiStrCnt > 0)) {

        WCHAR *lngMultiStrPtr = pLngMultiStr;
        WCHAR *last = pLngStr + (Has_UTF16_BOM(reinterpret_cast<char *>(pLngStr), (strLen * sizeof(WCHAR))) ? 1 : 0);
        while (last && rtnVal) {
            // make sure you validate the user input
            WCHAR *next = StrNextTok(last, L",; :");
            if (next) {
                *next = L'\0';
            }
            strLen = StringCchLenW(last, LOCALE_NAME_MAX_LENGTH);
            if (strLen && IsValidLocaleName(last)) {
                lngMultiStrPtr[0] = L'\0';
                rtnVal &= SUCCEEDED(StringCchCatW(lngMultiStrPtr, (cchLngMultiStrCnt - (lngMultiStrPtr - pLngMultiStr)), last));
                lngMultiStrPtr += strLen + 1;
            }
            last = (next ? next + 1 : next);
        }
        // make sure there is a double null term for the multi-string
        if (rtnVal && (cchLngMultiStrCnt - (lngMultiStrPtr - pLngMultiStr))) {
            lngMultiStrPtr[0] = L'\0';
        } else { // fail and guard anyone whom might use the multi-string
            lngMultiStrPtr[0] = L'\0';
            lngMultiStrPtr[1] = L'\0';
        }
    }
    return rtnVal;
}


//=============================================================================
//
//  SetMuiLocaleAll
//
static void SetMuiLocaleAll(LPCWSTR pszLocaleStr) {
    if (pszLocaleStr) {
        const WCHAR *const pszLocaleCur = _wsetlocale(LC_ALL, pszLocaleStr);
        if (pszLocaleCur && !StrEqualsOrdinalI(pszLocaleStr, pszLocaleCur)) {
            //const _locale_t pCurLocale = _get_current_locale();
            _wsetlocale(LC_ALL, L""); // system standard
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
            WCHAR msg[128];
            StringCchPrintf(msg, COUNTOF(msg), L"Can't set desired locale '%s', using '%s' instead!",
                pszLocaleStr, pszLocaleCur ? pszLocaleCur : L"<default>");
            InfoBoxLastError(msg, ERROR_MUI_INVALID_LOCALE_NAME);
#endif
        }
    }
}


//=============================================================================
//
//  SetMuiLanguage
//
void SetMuiLanguage(const unsigned muiLngIndex) {

    const WCHAR *pLocaleName = MUI_BASE_LNG_ID;
    if (muiLngIndex < MuiLanguages_CountOf()) {
        pLocaleName = MUI_LanguageDLLs[muiLngIndex].LocaleName;
    }

    if (!IsSameLocale(pLocaleName, Globals.CurrentLngLocaleName)) {

        // == MUI_LanguageDLLs[langIdx].LocaleName
        StringCchCopy(Globals.CurrentLngLocaleName, COUNTOF(Globals.CurrentLngLocaleName), pLocaleName);

        SetMuiLocaleAll(pLocaleName);

        WCHAR wchLanguagesList[(LOCALE_NAME_MAX_LENGTH + 1) * 2 + 4] = { L'\0' };
        WCHAR wchLanguagesBuffer[(LOCALE_NAME_MAX_LENGTH + 1) * 2 + 4] = { L'\0' };
        StringCchPrintf(wchLanguagesList, COUNTOF(wchLanguagesList), L"%s;%s", pLocaleName, MUI_BASE_LNG_ID);
        _LngStrToMultiLngStr(wchLanguagesList, wchLanguagesBuffer, COUNTOF(wchLanguagesBuffer));
        ULONG cnt = 2;
        SetProcessPreferredUILanguages(MUI_LANGUAGE_NAME, wchLanguagesBuffer, &cnt);

        // deprecated:
        LANGID const langID = GetLangIdByLocaleName(pLocaleName);
        SetThreadUILanguage(langID);
        InitMUILanguage(langID); // MUI Language for common controls

        const WCHAR *const SettingName = L"PreferredLanguageLocaleName";

        if (!IsSameLocale(Settings2.PreferredLanguageLocaleName, pLocaleName)) {

            StringCchCopyW(Settings2.PreferredLanguageLocaleName, COUNTOF(Settings2.PreferredLanguageLocaleName), pLocaleName);

            if (Globals.bCanSaveIniFile && !Globals.bIniFileFromScratch) {
                if (!StrEqualsOrdinalI(Settings2.PreferredLanguageLocaleName, Default_PreferredLanguageLocaleName)) {
                    IniFileSetString(Paths.IniFile.c_str(), Constants.Settings2_Section, SettingName, Settings2.PreferredLanguageLocaleName);
                } else {
                    IniFileDelete(Paths.IniFile.c_str(), Constants.Settings2_Section, SettingName, false);
                }
            }
        }
    }
}


//=============================================================================
//=============================================================================


extern sectors_t<prefix_t> g_mxSBPrefix;
extern sectors_t<prefix_t> g_mxSBPostfix;


MUILANGUAGE MUI_LanguageDLLs[] = {
    { IDS_MUI_LANG_EN_US,  L"en-US",   L"English (United States)\t\t\t[%s]",       true, false },
    // ----------------------------
    { IDS_MUI_LANG_AF_ZA,  L"af-ZA",   L"Afrikaans (Suid-Afrika)\t\t\t[%s]",       false, false },
    { IDS_MUI_LANG_BE_BY,  L"be-BY",   L"Беларуская (Беларусь)\t\t\t[%s]",         false, false },
    { IDS_MUI_LANG_DE_DE,  L"de-DE",   L"Deutsch (Deutschland)\t\t\t[%s]",         false, false },
    { IDS_MUI_LANG_EL_GR,  L"el-GR",   L"Ελληνικά (Ελλάδα)\t\t\t[%s]",             false, false },
    { IDS_MUI_LANG_EN_GB,  L"en-GB",   L"English (United Kingdom)\t\t\t[%s]",      false, false },
    { IDS_MUI_LANG_ES_ES,  L"es-ES",   L"Español (España)\t\t\t[%s]",              false, false },
    { IDS_MUI_LANG_FI_FI,  L"fi-FI",   L"suomi (Suomi)\t\t\t[%s]",                 false, false },
    { IDS_MUI_LANG_FR_FR,  L"fr-FR",   L"Français (France)\t\t\t[%s]",             false, false },
    { IDS_MUI_LANG_HI_IN,  L"hi-IN",   L"हिन्दी (भारत)\t\t\t[%s]",                    false, false },
    { IDS_MUI_LANG_HU_HU,  L"hu-HU",   L"Magyar (Magyarország)\t\t\t[%s]",         false, false },
    { IDS_MUI_LANG_ID_ID,  L"id-ID",   L"Bahasa Indonesia (Indonesia)\t\t\t[%s]",  false, false },
    { IDS_MUI_LANG_IT_IT,  L"it-IT",   L"Italiano (Italia)\t\t\t[%s]",             false, false },
    { IDS_MUI_LANG_JP_JP,  L"ja-JP",   L"日本語 (日本)\t\t\t[%s]",                   false, false },
    { IDS_MUI_LANG_KO_KR,  L"ko-KR",   L"한국어 (대한민국)\t\t\t[%s]",                false, false },
    { IDS_MUI_LANG_NL_NL,  L"nl-NL",   L"Nederlands (Nederland)\t\t\t[%s]",        false, false },
    { IDS_MUI_LANG_PL_PL,  L"pl-PL",   L"Polski (Polska)\t\t\t[%s]",               false, false },
    { IDS_MUI_LANG_PT_BR,  L"pt-BR",   L"Português Brasileiro (Brasil)\t\t\t[%s]", false, false },
    { IDS_MUI_LANG_PT_PT,  L"pt-PT",   L"Português (Portugal)\t\t\t[%s]",          false, false },
    { IDS_MUI_LANG_RU_RU,  L"ru-RU",   L"Русский (Pоссия)\t\t\t[%s]",              false, false },
    { IDS_MUI_LANG_SK_SK,  L"sk-SK",   L"Slovenčina (Slovensko)\t\t\t[%s]",        false, false },
    { IDS_MUI_LANG_SV_SE,  L"sv-SE",   L"Svenska (Sverige)\t\t\t[%s]",             false, false },
    { IDS_MUI_LANG_TR_TR,  L"tr-TR",   L"Türkçe (Türkiye)\t\t\t[%s]",              false, false },
    { IDS_MUI_LANG_VI_VN,  L"vi-VN",   L"Tiếng Việt (Việt Nam)\t\t\t[%s]",         false, false },
    { IDS_MUI_LANG_ZH_CN,  L"zh-CN",   L"简体中文 (中国大陆)\t\t\t[%s]",              false, false },
    { IDS_MUI_LANG_ZH_TW,  L"zh-TW",   L"正體中文 (中國台灣)\t\t\t[%s]",              false, false }
};

//NUM_OF_MUI_LANGUAGES
unsigned MuiLanguages_CountOf()
{
    return static_cast<unsigned>(COUNTOF(MUI_LanguageDLLs));
};



//=============================================================================
//
//  GetMUILanguageIndexByLocaleName
//
unsigned GetMUILanguageIndexByLocaleName(LPCWSTR pLocaleName) {

    for (unsigned lng = 0; lng < MuiLanguages_CountOf(); ++lng) {
        if (StrEqualsOrdinalI(pLocaleName, MUI_LanguageDLLs[lng].LocaleName)) {
            return lng;
        }
    }
    return 0;
}


#if defined(HAVE_DYN_LOAD_LIBS_MUI_LNGS)

//=============================================================================
//
//  CheckAvailableLanguages
//
static bool s_bFullLngScanDone = false;

static bool _CheckLanguageDLL(unsigned lng)
{
    if (lng == 0 || lng >= MuiLanguages_CountOf()) {
        return (lng == 0); // internal (index 0) is always available
    }
    if (!IsValidLocaleName(MUI_LanguageDLLs[lng].LocaleName)) {
        return false;
    }
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
    WCHAR wchLngLocalName[LOCALE_NAME_MAX_LENGTH + 1];
    if (ResolveLocaleName(MUI_LanguageDLLs[lng].LocaleName, wchLngLocalName, COUNTOF(wchLngLocalName))) {
        assert(IsSameLocale(MUI_LanguageDLLs[lng].LocaleName, wchLngLocalName) && "Problem with Locale Name of Language!");
    }
#endif
    WCHAR wchRelPath[SMALL_BUFFER] = { L'\0' };
    StringCchPrintf(wchRelPath, COUNTOF(wchRelPath), L"lng/%s/np3lng.dll.mui", MUI_LanguageDLLs[lng].LocaleName);
    std::wstring path(wchRelPath);
    // A relative path would be resolved against the current directory.
    DWORD queried = Path_AbsoluteFromAppText(path, false);
    WIN32_FILE_ATTRIBUTE_DATA attributes = {};
    if (queried == ERROR_SUCCESS) { queried = Path_QueryAttributesPath(path.c_str(), &attributes); }
    if (queried != ERROR_SUCCESS) {
        DiagLog(L"Language DLL check failed: %lu\n", queried);
    }
    bool const bAvail = queried == ERROR_SUCCESS && IsExistingFile(attributes.dwFileAttributes);
    MUI_LanguageDLLs[lng].bHasDLL = bAvail;
    return bAvail;
}

void EnsureLanguageDLLsChecked()
{
    if (s_bFullLngScanDone) {
        return;
    }

    unsigned count = 1; // internal instance always available
    for (unsigned lng = 1; lng < MuiLanguages_CountOf(); ++lng) {
        if (_CheckLanguageDLL(lng)) {
            ++count;
        }
    }
    Globals.uAvailLngCount = count;
    if (count < 2) {
        Settings.PreferredLocale4DateFmt = false;
    }
    s_bFullLngScanDone = true;
}


//=============================================================================
//
//  GetUserPreferredLanguage
//  ~~~ GetUserDefaultLocaleName(pszPrefLocaleName_out, int cchBuffer);
//
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer)
{
    ULONG numLngs = 0;
    DWORD cchLngsBuffer = 0;
    WCHAR wchLngLocalName[LOCALE_NAME_MAX_LENGTH + 1] = { L'\0' };
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &numLngs, nullptr, &cchLngsBuffer)) {
        auto * const pwszLngsBuffer = static_cast<WCHAR*>(AllocMem((cchLngsBuffer + 2) * sizeof(WCHAR), HEAP_ZERO_MEMORY));
        if (pwszLngsBuffer) {
            if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &numLngs, pwszLngsBuffer, &cchLngsBuffer) && (numLngs > 0)) {
                // get the first (list ordered by preference)
                StringCchCopy(wchLngLocalName, COUNTOF(wchLngLocalName), pwszLngsBuffer);
            } else {
                numLngs = 0;
            }
            FreeMem(pwszLngsBuffer);
        } else {
            numLngs = 0;
        }
    }
    if (!numLngs) { // last try
        numLngs = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SNAME, reinterpret_cast<LPWSTR>(wchLngLocalName), COUNTOF(wchLngLocalName)) > 1 ? 1 : 0;
    }
    if (numLngs) {
        StringCchCopy(pszPrefLocaleName_out, cchBuffer, wchLngLocalName);
    }
    return numLngs;
}


//=============================================================================
//
//  LoadLanguageResources
//
void LoadLanguageResources(LPCWSTR pLocaleName) {

    FreeLanguageResources(); // reset
    Globals.hLngResContainer = nullptr; // (!) unlink from instance resources

    unsigned const iInternalLngIndex = std::max<unsigned int>(0, GetMUILanguageIndexByLocaleName(MUI_BASE_LNG_ID));

    // Check only the preferred locale's DLL on startup.
    unsigned iLngIndex = MuiLanguages_CountOf();
    for (unsigned lng = 0; lng < MuiLanguages_CountOf(); ++lng) {
        if (StrEqualsOrdinalI(MUI_LanguageDLLs[lng].LocaleName, pLocaleName)) {
            iLngIndex = lng;
            if (lng > 0 && !s_bFullLngScanDone) {
                _CheckLanguageDLL(lng); // check only the preferred locale
            }
            break;
        }
    }
    // set the appropriate fallback list
    WCHAR tchAvailLngs[2 * (LOCALE_NAME_MAX_LENGTH + 1)] = { L'\0' };
    if (iLngIndex < MuiLanguages_CountOf() && MUI_LanguageDLLs[iLngIndex].bHasDLL && (iLngIndex > 0)) {
        StringCchCatW(tchAvailLngs, COUNTOF(tchAvailLngs), MUI_LanguageDLLs[iLngIndex].LocaleName);
        StringCchCatW(tchAvailLngs, COUNTOF(tchAvailLngs), L";");
    }
    StringCchCatW(tchAvailLngs, COUNTOF(tchAvailLngs), MUI_LanguageDLLs[iInternalLngIndex].LocaleName); // en-US fallback

    // NOTES:
    // an application developer that makes the assumption the fallback list provided by the
    // system / OS is entirely sufficient may or may not be making a good assumption based  mostly on:
    // A. your choice of languages installed with your application
    // B. the languages on the OS at application install time
    // C. the OS users propensity to install/uninstall language packs
    // D. the OS users propensity to change language settings

    WCHAR tchUserLangMultiStrg[LARGE_BUFFER] = { L'\0' };
    if (!_LngStrToMultiLngStr(tchAvailLngs, tchUserLangMultiStrg, COUNTOF(tchUserLangMultiStrg))) {
        InfoBoxLastError(L"Trying to load available Language resources!", ERROR_MUI_INVALID_LOCALE_NAME);
    }
    ULONG langCount = 0;
    // using SetProcessPreferredUILanguages is recommended for new applications (esp. multi-threaded applications)
    SetProcessPreferredUILanguages(0, L"\0\0", &langCount); // clear
    if (!SetProcessPreferredUILanguages(MUI_LANGUAGE_NAME, tchUserLangMultiStrg, &langCount) || (langCount == 0)) {
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
        InfoBoxLastError(L"Trying to set preferred Language!", ERROR_RESOURCE_LANG_NOT_FOUND);
#endif
    }

    // obtains access to the proper resource container
    // for standard Win32 resource loading this is normally a PE module - use LoadLibraryEx

    if (iLngIndex == iInternalLngIndex) {

        Globals.hLngResContainer = Globals.hInstance;
        MUI_LanguageDLLs[iInternalLngIndex].bIsActive = true;

    } else if ((iLngIndex < MuiLanguages_CountOf()) && MUI_LanguageDLLs[iLngIndex].bHasDLL) {

        LANGID const langID = GetLangIdByLocaleName(MUI_LanguageDLLs[iLngIndex].LocaleName);
        // absolute: the default DLL search path holds System32 only (see wWinMain)
        std::wstring path(L"lng/np3lng.dll");
        if (Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS) {
            Globals.hLngResContainer = LoadMUILibrary(path.c_str(), MUI_LANGUAGE_NAME | MUI_LANGUAGE_EXACT, langID);
        }

        if (Globals.hLngResContainer) {
            MUI_LanguageDLLs[iLngIndex].bIsActive = true;
            MUI_LanguageDLLs[iInternalLngIndex].bIsActive = false;
        } else {
            //InfoBoxLastError(L"LoadMUILibrary", 0);
            iLngIndex = MuiLanguages_CountOf(); // not found
        }
    }

    if (!Globals.hLngResContainer || (iLngIndex >= MuiLanguages_CountOf())) {
        // fallback to MUI_BASE_LNG_ID
        Globals.hLngResContainer = Globals.hInstance;
        MUI_LanguageDLLs[iInternalLngIndex].bIsActive = true;
        iLngIndex = iInternalLngIndex;

        InfoBoxLng(MB_ICONWARNING, Constants.SuppressKey.MsgPrefLanguageNotAvailable, IDS_WARN_PREF_LNG_NOT_AVAIL, pLocaleName);
        int const noMsg = IniFileGetLong(Paths.IniFile.c_str(), Constants.SectionSuppressedMessages, Constants.SuppressKey.MsgPrefLanguageNotAvailable, 0);
        if (noMsg && Globals.bCanSaveIniFile) {
            IniFileSetString(Paths.IniFile.c_str(), Constants.Settings2_Section, L"PreferredLanguageLocaleName", MUI_LanguageDLLs[iInternalLngIndex].LocaleName);
        }
    }

    // LoadString can still resolve the previous language until the thread UI language is set.
    SetMuiLanguage(iLngIndex);

    // ===  update language dependent items  ===

    for (cpi_enc_t enc = 0; enc < Encoding_CountOf(); ++enc) {
        Encoding_SetLabel(enc);
    }

    // ------------------------------------------------------------
    const WCHAR* const StatusBar_Section = L"Statusbar Settings";
    // ------------------------------------------------------------

    WCHAR tchStatusBar[MIDSZ_BUFFER] = { L'\0' };
    WCHAR tchDefaultStrg[MIDSZ_BUFFER] = { L'\0' };

    GetLngString(IDS_MUI_STATUSBAR_PREFIXES, tchDefaultStrg, COUNTOF(tchDefaultStrg));
    IniFileGetString(Paths.IniFile.c_str(), StatusBar_Section, L"SectionPrefixes", tchDefaultStrg, tchStatusBar, COUNTOF(tchStatusBar));
    ReadStrgsFromCSV(tchStatusBar, g_mxSBPrefix.data(), STATUS_SECTOR_COUNT, MICRO_BUFFER, L"_PRFX_");

    GetLngString(IDS_MUI_STATUSBAR_POSTFIXES, tchDefaultStrg, COUNTOF(tchDefaultStrg));
    IniFileGetString(Paths.IniFile.c_str(), StatusBar_Section, L"SectionPostfixes", tchDefaultStrg, tchStatusBar, COUNTOF(tchStatusBar));
    ReadStrgsFromCSV(tchStatusBar, g_mxSBPostfix.data(), STATUS_SECTOR_COUNT, MICRO_BUFFER, L"_POFX_");
}


//=============================================================================
//
//  FreeLanguageResources
//
//
void FreeLanguageResources() {

    CloseNonModalDialogs();
    unsigned const iInternalLngIndex = GetMUILanguageIndexByLocaleName(MUI_BASE_LNG_ID);
    if (Globals.hLngResContainer != Globals.hInstance) {
        FreeMUILibrary(Globals.hLngResContainer);
        Globals.hLngResContainer = Globals.hInstance;
    }
    for (unsigned i = 0; i < MuiLanguages_CountOf(); ++i) {
        MUI_LanguageDLLs[i].bIsActive = (iInternalLngIndex == i);
    }
}


//=============================================================================
//
//  InitLanguageMenu
//
//

void InitLanguageMenu(HMENU hPopup)
{
    // The Settings popup starts with this command until its language items are inserted.
    if (GetMenuItemID(hPopup, 0) != IDM_SET_TABSASSPACES) {
        return;
    }

    EnsureLanguageDLLsChecked();
    if (Globals.uAvailLngCount < 2) {
        return;
    }

    HMENU const hLanguage = CreatePopupMenu();
    if (!hLanguage) {
        return;
    }

    WCHAR wchMenuItemFmt[128] = { L'\0' };
    WCHAR wchMenuItemStrg[196] = { L'\0' };
    for (unsigned lng = 0; lng < MuiLanguages_CountOf(); ++lng) {
        if (MUI_LanguageDLLs[lng].bHasDLL) {
            StringCchCopy(wchMenuItemFmt, COUNTOF(wchMenuItemFmt), MUI_LanguageDLLs[lng].MenuItem);
            StringCchPrintfW(wchMenuItemStrg, COUNTOF(wchMenuItemStrg), wchMenuItemFmt, MUI_LanguageDLLs[lng].LocaleName);
            UINT const flags = MF_STRING | (MUI_LanguageDLLs[lng].bIsActive ? MF_CHECKED : MF_UNCHECKED);
            AppendMenu(hLanguage, flags, MUI_LanguageDLLs[lng].rid, wchMenuItemStrg);
        }
    }

    GetLngString(IDS_MUI_MENU_LANGUAGE, wchMenuItemStrg, COUNTOF(wchMenuItemStrg));
    if (!InsertMenu(hPopup, 0, MF_BYPOSITION | MF_POPUP | MF_STRING, reinterpret_cast<UINT_PTR>(hLanguage), wchMenuItemStrg)) {
        DestroyMenu(hLanguage);
        return;
    }
    GetLngString(IDS_USE_LOCALE_DATEFMT, wchMenuItemStrg, COUNTOF(wchMenuItemStrg));
    UINT const flags = MF_STRING | (Settings.PreferredLocale4DateFmt ? MF_CHECKED : MF_UNCHECKED);
    InsertMenu(hPopup, 1, MF_BYPOSITION | flags, IDS_USE_LOCALE_DATEFMT, wchMenuItemStrg);
    InsertMenu(hPopup, 2, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
}

//=============================================================================
//
//  DynamicLanguageMenuCmd() - Handles IDS_MUI_LANG_XX_YY messages
//
bool DynamicLanguageMenuCmd(int cmd) {

    // consecutive resource IDs
    unsigned const iLngIdx = ((cmd >= IDS_MUI_LANG_EN_US) ?
                             (cmd - IDS_MUI_LANG_EN_US) : MuiLanguages_CountOf());
    if (iLngIdx >= MuiLanguages_CountOf() || MUI_LanguageDLLs[iLngIdx].bIsActive) {
        return false;
    }

    DestroyMenu(Globals.hMainMenu);

    LoadLanguageResources(MUI_LanguageDLLs[iLngIdx].LocaleName);

    Globals.hMainMenu = LoadMenu(Globals.hLngResContainer, MAKEINTRESOURCE(IDR_MUI_MAINMENU));
    if (!Globals.hMainMenu) {
        InfoBoxLastError(L"LoadMenu()", 0);
        CloseApplication();
        return false;
    }

    SetMenu(Globals.hwndMain, (Settings.ShowMenubar ? Globals.hMainMenu : nullptr));
    return true;
}


#endif  // HAVE_DYN_LOAD_LIBS_MUI_LNGS


//=============================================================================
//
//  LoadLngStringW()
//
int LoadLngStringW(UINT uID, LPWSTR lpBuffer, int nBufferMax)
{
    const int nLen = LoadStringW(Globals.hLngResContainer, uID, lpBuffer, nBufferMax);
    return (nLen ? nLen : LoadStringW(Globals.hInstance, uID, lpBuffer, nBufferMax));
}

//=============================================================================
//
//  LoadLngStringW2MB()
//
int LoadLngStringW2MB(UINT uID, LPSTR lpBuffer, int nBufferMax)
{
    int len = 0;
    auto * const pBuffer = static_cast<WCHAR *>(AllocMem(sizeof(WCHAR) * nBufferMax, HEAP_ZERO_MEMORY));
    if (pBuffer) {
        const int nLen = LoadStringW(Globals.hLngResContainer, uID, pBuffer, nBufferMax);
        if (nLen == 0) {
            LoadStringW(Globals.hInstance, uID, pBuffer, nBufferMax);
        }
        len = WideCharToMultiByte(Encoding_SciCP, 0, pBuffer, -1, lpBuffer, nBufferMax, nullptr, nullptr);
        FreeMem(pBuffer);
    }
    return len;
}

//=============================================================================
//
//  LoadLngStringA()
//
int LoadLngStringA(UINT uID, LPSTR lpBuffer, int nBufferMax)
{
    const int nLen = LoadStringA(Globals.hLngResContainer, uID, lpBuffer, nBufferMax);
    return (nLen != 0) ? nLen : LoadStringA(Globals.hInstance, uID, lpBuffer, nBufferMax);
}


//=============================================================================
//
//  FormatLngStringW()
//
int FormatLngStringW(LPWSTR lpOutput, int nOutput, UINT uIdFormat, ...)
{
    auto* const pBuffer = static_cast<WCHAR*>(AllocMem(sizeof(WCHAR) * nOutput, HEAP_ZERO_MEMORY));
    if (pBuffer) {
        if (LoadLngStringW(uIdFormat, pBuffer, nOutput)) {
            // va_list, not &uIdFormat+1 — the latter walks the stack and breaks on ARM64
            // where the first 8 varargs are in X0–X7 registers.
            va_list args = nullptr;
            va_start(args, uIdFormat);
            StringCchVPrintfW(lpOutput, nOutput, pBuffer, args);
            va_end(args);
        }
        FreeMem(pBuffer);
        return static_cast<int>(StringCchLenW(lpOutput, nOutput));
    }
    return 0;
}

//=============================================================================
//
//  FormatLngStringA()
//
int FormatLngStringA(LPSTR lpOutput, int nOutput, UINT uIdFormat, ...)
{
    auto* const pBuffer = static_cast<CHAR*>(AllocMem(sizeof(CHAR) * nOutput, HEAP_ZERO_MEMORY));
    if (pBuffer) {
        if (LoadLngStringA(uIdFormat, pBuffer, nOutput)) {
            va_list args = nullptr;
            va_start(args, uIdFormat);
            StringCchVPrintfA(lpOutput, nOutput, pBuffer, args);
            va_end(args);
        }
        FreeMem(pBuffer);
        return static_cast<int>(StringCchLenA(lpOutput, nOutput));
    }
    return 0;
}


//=============================================================================


///   End of MuiLanguage.c   ///
