#include <windows.h>
#include <shlwapi.h>
#include <wininet.h>
#include <strsafe.h>
#include "..\..\language\common_res.h"
#include "..\..\src\TypeDefs.h"
#include <cstdlib>
#include <algorithm>
#include <iostream>
#include <map>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

static bool trackBrowserAllocation = false;
static void* browserAllocation = nullptr;
static size_t browserAllocationSize = 0;
void* operator new(size_t size) {
    if (void* memory = std::malloc(size ? size : 1)) {
        if (trackBrowserAllocation) {
            browserAllocation = memory;
            browserAllocationSize = size;
            trackBrowserAllocation = false;
        }
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

// Extracted settings and commands; INI, editor, paths, saves and launches are stubbed.
constexpr size_t PATHLONG_MAX_CCH = 0x8000;
#define COUNTOF(value) _countof(value)

PATHS_T Paths{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
GLOBALS_T Globals{};
std::wstring selection;
struct TestSelectionRange {
    DocPos start;
    DocPos end;
};
std::string selectionDocument;
std::vector<TestSelectionRange> selectionRanges;
bool rectangularSelection = false;
std::wstring savedPath;
bool saveResult = true;
bool reloadDuringSave = false;
bool reloadDuringLaunch = false;
bool changePathDuringLaunch = false;
bool fileExists = true;
bool launchResult = true;
HRESULT conversionError = S_OK;
HRESULT associationError = S_OK;
bool associationFailureOnRead = false;
bool zeroAssociationLength = false;
bool browserQueriesOnly = true;
int associationQueries = 0;
bool environmentExpansionFails = false;
int oversizedBufferCalls = 0;
int conversionCalls = 0;
std::wstring defaultBrowserClass;
int saves = 0;
DWORD reportedError = 0;
int reportedErrors = 0;
LPCWSTR reportedContext = nullptr;
bool mutatePathDuringPlacement = false;
bool failInstanceModuleLookup = false;
bool mutateModuleDuringPlacement = false;
std::wstring instanceModule = L"C:\\Program Files\\Notepad3.exe";
int foregroundLocks = 0;
int foregroundRestores = 0;
int foregroundTimers = 0;
bool failUrlConversion = false;
HRESULT urlConversionError = E_FAIL;
bool enabled[CMD_WEBACTION3 + 1]{};
std::map<std::wstring, std::wstring> iniValues;
struct Launch {
    std::wstring file;
    std::wstring arguments;
    std::wstring directory;
    std::wstring className;
    ULONG mask;
    int show;
    bool nullDirectory;
};
std::vector<Launch> launches;

bool StrIsNotEmpty(LPCWSTR value) { return value && *value; }
bool StrIsEmpty(LPCWSTR value) { return !value || !*value; }
DWORD Path_ExpandEnvironment(std::wstring& text) {
    if (environmentExpansionFails) { return ERROR_ACCESS_DENIED; }
    DWORD const size = ExpandEnvironmentStringsW(text.c_str(), nullptr, 0);
    std::wstring expanded(size, L'\0');
    expanded.resize(ExpandEnvironmentStringsW(text.c_str(), expanded.data(), size) - 1);
    text.swap(expanded);
    return ERROR_SUCCESS;
}
DWORD Path_GetFileAttributesPath(LPCWSTR) {
    return fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
DWORD queryError = ERROR_SUCCESS;
DWORD Path_QueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (queryError != ERROR_SUCCESS) { return queryError; }
    data->dwFileAttributes = Path_GetFileAttributesPath(path);
    return ERROR_SUCCESS;
}
bool IsExistingFile(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}
std::wstring_view Path_DirectoryViewText(LPCWSTR text) {
    if (!text) { return {}; }
    std::wstring_view path(text);
    size_t const separator = path.find_last_of(L'\\');
    if (separator != std::wstring_view::npos) {
        path = path.substr(0, separator == 2 ? 3 : separator);
    }
    return path;
}
bool Path_GetModuleFilePathText(std::wstring& output) {
    if (failInstanceModuleLookup) { return false; }
    output = instanceModule;
    return true;
}
int CountRunningInstances() { return 2; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
    if (mutatePathDuringPlacement) { Paths.CurrentFile[0] = L'D'; }
    if (mutateModuleDuringPlacement) { instanceModule = L"D:\\changed\\Notepad3.exe"; }
    return { 10, 20, 800, 600, false, 100, 96 };
}
BOOL TestIsWindow(HWND) { return FALSE; }
size_t EditGetSelectedText(LPWSTR buffer, size_t count) {
    if (selection.size() >= count) { buffer[0] = L'\0'; return 0; }
    wcscpy_s(buffer, count, selection.c_str());
    return selection.size() + 1;
}
#define Encoding_SciCP CP_UTF8
DocPosU SciCall_GetSelections() { return selectionRanges.empty() ? 1 : selectionRanges.size(); }
bool SciCall_IsSelectionRectangle() { return rectangularSelection; }
bool SciCall_IsSelectionEmpty() {
    return std::all_of(selectionRanges.begin(), selectionRanges.end(),
        [](const TestSelectionRange& range) { return range.start == range.end; });
}
DocPos SciCall_GetSelectionNStart(DocPosU n) { return selectionRanges[n].start; }
DocPos SciCall_GetSelectionNEnd(DocPosU n) { return selectionRanges[n].end; }
DocPos SciCall_GetSelectionNCaret(DocPosU n) { return selectionRanges[n].end; }
DocPos SciCall_GetSelectionNAnchor(DocPosU n) { return selectionRanges[n].start; }
DocPos SciCall_GetSelectionNCaretVirtualSpace(DocPosU) { return 0; }
DocPos SciCall_GetSelectionNAnchorVirtualSpace(DocPosU) { return 0; }
char* SciCall_GetRangePointer(DocPos start, DocPos) {
    return selectionDocument.data() + start;
}
bool FileSave(int) {
    ++saves;
    if (saveResult && !savedPath.empty()) { Paths.CurrentFile = savedPath; }
    if (reloadDuringSave) {
        Settings2.WebTemplate3.assign(256, L'x');
        Settings2.HyperlinkShellExURLWithApp.assign(256, L'y');
        Settings2.HyperlinkShellExURLCmdLnArgs.assign(256, L'z');
    }
    return saveResult;
}
DWORD InfoBoxLastError(LPCWSTR context, DWORD error) {
    ++reportedErrors;
    reportedContext = context;
    reportedError = error ? error : GetLastError();
    return reportedError;
}
BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    if (reloadDuringLaunch) { Settings2.HyperlinkShellExURLWithApp.assign(256, L'y'); }
    if (changePathDuringLaunch) { Paths.CurrentFile.assign(256, L'x'); }
    launches.push_back({ info->lpFile, info->lpParameters ? info->lpParameters : L"",
                        info->lpDirectory ? info->lpDirectory : L"",
                        info->lpClass ? info->lpClass : L"", info->fMask, info->nShow, !info->lpDirectory });
    if (!launchResult) { SetLastError(ERROR_FILE_NOT_FOUND); }
    return launchResult;
}
#define ShellExecuteExW TestShellExecuteExW
HRESULT TestUrlCreateFromPathW(PCWSTR path, PWSTR url, DWORD* count, DWORD flags) {
    ++conversionCalls;
    const DWORD expected = static_cast<DWORD>(wcslen(path) * 3 + COUNTOF(L"file:///"));
    if (*count != expected) { ++oversizedBufferCalls; return E_OUTOFMEMORY; }
    return FAILED(conversionError) ? conversionError : UrlCreateFromPathW(path, url, count, flags);
}
#define UrlCreateFromPathW TestUrlCreateFromPathW
HRESULT TestAssocQueryStringW(ASSOCF flags, ASSOCSTR kind, LPCWSTR association,
                             LPCWSTR extra, LPWSTR output, DWORD* count) {
    ++associationQueries;
    browserQueriesOnly = browserQueriesOnly && (flags & ASSOCF_IS_PROTOCOL) != 0
        && kind == ASSOCSTR_PROGID && wcscmp(association, L"https") == 0 && !extra;
    if (FAILED(associationError) && (!associationFailureOnRead || output)) {
        if (output && *count >= 2) { output[0] = L'X'; output[1] = L'\0'; }
        return associationError;
    }
    const DWORD required = static_cast<DWORD>(defaultBrowserClass.size() + 1);
    if (!output) {
        *count = zeroAssociationLength ? 0 : required;
        browserAllocation = nullptr;
        browserAllocationSize = 0;
        trackBrowserAllocation = *count > 16;
        return S_FALSE;
    }
    if (required > 16) {
        const uintptr_t start = reinterpret_cast<uintptr_t>(browserAllocation);
        const uintptr_t buffer = reinterpret_cast<uintptr_t>(output);
        if (!browserAllocation || buffer < start || buffer - start > browserAllocationSize ||
            *count > (browserAllocationSize - (buffer - start)) / sizeof(WCHAR)) {
            ++oversizedBufferCalls;
            return E_OUTOFMEMORY;
        }
    }
    if (*count < required) { *count = required; return E_POINTER; }
    if (*count != required) { ++oversizedBufferCalls; return E_OUTOFMEMORY; }
    wcscpy_s(output, *count, defaultBrowserClass.c_str());
    *count = required;
    return S_OK;
}
#define AssocQueryStringW TestAssocQueryStringW
void EnableCmd(HMENU menu, int id, bool state) {
    enabled[id] = state;
    EnableMenuItem(menu, id, MF_BYCOMMAND | (state ? MF_ENABLED : MF_GRAYED));
}
struct TestIni {
    LPCWSTR GetValue(LPCWSTR, LPCWSTR key, LPCWSTR fallback, bool*) const {
        const auto value = iniValues.find(key);
        return value == iniValues.end() ? fallback : value->second.c_str();
    }
};
TestIni s_INI, s_TMPINI;
#include "IniStringReaders.inc"

void LoadWebTemplateSettings() {
    LPCWSTR const IniSecSettings2 = L"Settings2";
    WCHAR pPathBuffer[PATHLONG_MAX_CCH]{};
#include "WebTemplateSettings.inc"
}
void LoadFileFilterSettings() {
    LPCWSTR const IniSecSettings2 = L"Settings2";
    WCHAR pPathBuffer[PATHLONG_MAX_CCH]{};
#include "FileFilterSettings.inc"
}

#include "WebTemplateHelpers.inc"

#define IsWindow TestIsWindow
#include "LaunchNewInstance.inc"
#undef IsWindow

#define PrepareTestBrowserArguments(url, arguments) _PrepareBrowserArguments(url, Settings2.HyperlinkShellExURLCmdLnArgs, arguments)

void RunAction(int iLoWParam = CMD_WEBACTION1) {
    bool const useSingleRange = selectionRanges.empty() && !selection.empty();
    if (useSingleRange) {
        int const wideLength = (int)selection.size();
        int const bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, selection.data(), wideLength, nullptr, 0, nullptr, nullptr);
        selectionDocument.resize(bytes);
        if (bytes) {
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, selection.data(), wideLength, selectionDocument.data(), bytes, nullptr, nullptr);
            selectionRanges.push_back({ 0, bytes });
        }
    }
    switch (iLoWParam) {
#include "WebTemplateCommands.inc"
    }
    if (useSingleRange) {
        selectionRanges.clear();
        selectionDocument.clear();
    }
}
void UpdateMenuOn(HMENU hmenu, bool se, bool mrs, bool bPosInSel, bool bIsHLink) {
#include "WebTemplateMenu.inc"
}
void UpdateMenu(bool se, bool mrs, bool bPosInSel, bool bIsHLink) {
    UpdateMenuOn(Globals.hMainMenu, se, mrs, bPosInSel, bIsHLink);
}
bool RunHyperlinkBrowser(LPCWSTR szUnEscW, LPCWSTR path, int nShowFlag) {
    bool bHandled = false;
    std::wstring directory = path ? path : L"";
    bool const directoryPresent = path != nullptr;
#include "HyperlinkBrowser.inc"
    return bHandled;
}
void UrlUnescapeEx(LPWSTR url, LPWSTR output, DWORD* length) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return; }
    UrlUnescapeW(url, output, length, URL_UNESCAPE_AS_UTF8);
}
HRESULT TestPathCreateFromUrl(LPCWSTR url, LPWSTR output, DWORD* length, DWORD flags) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return urlConversionError; }
    return PathCreateFromUrlW(url, output, length, flags);
}
HRESULT TestUrlUnescape(LPWSTR url, LPWSTR output, DWORD* length, DWORD flags) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return urlConversionError; }
    return UrlUnescapeW(url, output, length, flags);
}
BOOL TestSetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
BOOL TestLockSetForegroundWindow(UINT) { ++foregroundLocks; return TRUE; }
BOOL TestSetForegroundWindow(HWND) { ++foregroundRestores; return TRUE; }
UINT_PTR TestSetTimer(HWND, UINT_PTR, UINT, TIMERPROC) { ++foregroundTimers; return 1; }
void CALLBACK _ForegroundLockReleaseTimerProc(HWND, UINT, UINT_PTR, DWORD) {}
#define SetWindowPos TestSetWindowPos
#define LockSetForegroundWindow TestLockSetForegroundWindow
#define SetForegroundWindow TestSetForegroundWindow
#define SetTimer TestSetTimer
#define ID_FGLOCKRELEASETIMER 1
#undef PathCreateFromUrl
#define PathCreateFromUrl TestPathCreateFromUrl
#define UrlUnescapeW TestUrlUnescape
bool RunHyperlinkShell(LPCWSTR input, int nShowFlag, bool bBackground = false) {
    WCHAR szTextW[INTERNET_MAX_URL_LENGTH + 1]{};
    WCHAR szUnEscW[INTERNET_MAX_URL_LENGTH + 1]{};
    StringCchCopyW(szTextW, COUNTOF(szTextW), input);
    DWORD dCch = COUNTOF(szUnEscW);
    LPCWSTR const chkPreFix = L"file://";
    size_t const lenPfx = 7;
    bool bHandled = false;
#include "HyperlinkShell.inc"
    return bHandled;
}
#undef SetWindowPos
#undef LockSetForegroundWindow
#undef SetForegroundWindow
#undef SetTimer
#undef PathCreateFromUrl
#undef UrlUnescapeW
HMENU CreateActionMenu(bool mainMenu) {
    HMENU actions = CreatePopupMenu();
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION1,
        mainMenu ? L"Web Template &1\tCtrl+Shift+1" : L"Open Web Action 1");
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION2,
        mainMenu ? L"Web Template &2\tCtrl+Shift+2" : L"Open Web Action 2");
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION3,
        mainMenu ? L"Preview current file &3\tCtrl+Shift+3" : L"Preview current file");
    if (!mainMenu) { return actions; }
    HMENU file = CreatePopupMenu();
    HMENU root = CreateMenu();
    AppendMenuW(file, MF_POPUP, reinterpret_cast<UINT_PTR>(actions), L"Launch");
    AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"File");
    return root;
}
std::wstring MenuText(HMENU menu, UINT id) {
    WCHAR text[SMALL_BUFFER]{};
    GetMenuStringW(menu, id, text, COUNTOF(text), MF_BYCOMMAND);
    return text;
}

int wmain() {
    std::wstring& first = Settings2.WebTemplate1;
    std::wstring& second = Settings2.WebTemplate2;
    std::wstring& third = Settings2.WebTemplate3;
    std::wstring& app = Settings2.HyperlinkShellExURLWithApp;
    std::wstring& arguments = Settings2.HyperlinkShellExURLCmdLnArgs;
    Paths.WorkingDirectory = L"C:\\Work";
    Globals.hMainMenu = CreateActionMenu(true);
    const auto reset = [&] {
        Paths.CurrentFile = L"C:\\Notes\\readme.md";
        first = L"https://example.test/?q=%s";
        second = L"https://example.test/second/%s";
        third = L"${FILE_URL}";
        app = L"";
        arguments = L"\"${URL}\"";
        Settings2.WebTmpl1MenuName[0] = Settings2.WebTmpl2MenuName[0] = Settings2.WebTmpl3MenuName[0] = L'\0';
        iniValues.clear();
        Settings.SaveBeforeRunningTools = false;
        selection = L"selected text";
        selectionDocument.clear();
        selectionRanges.clear();
        rectangularSelection = false;
        savedPath.clear();
        saveResult = fileExists = launchResult = true;
        queryError = ERROR_SUCCESS;
        reloadDuringSave = false;
        reloadDuringLaunch = false;
        changePathDuringLaunch = false;
        conversionError = S_OK;
        associationError = S_OK;
        associationFailureOnRead = false;
        zeroAssociationLength = false;
        browserQueriesOnly = true;
        associationQueries = 0;
        environmentExpansionFails = false;
        trackBrowserAllocation = false;
        browserAllocation = nullptr;
        browserAllocationSize = 0;
        oversizedBufferCalls = 0;
        conversionCalls = 0;
        defaultBrowserClass = L"NP3.TestHttpsBrowser";
        saves = 0;
        reportedError = 0;
        reportedErrors = 0;
        reportedContext = nullptr;
        mutatePathDuringPlacement = false;
        failInstanceModuleLookup = mutateModuleDuringPlacement = false;
        instanceModule = L"C:\\Program Files\\Notepad3.exe";
        foregroundLocks = foregroundRestores = foregroundTimers = 0;
        failUrlConversion = false;
        urlConversionError = E_FAIL;
        launches.clear();
    };
    int failures = 0;
    int checks = 0;
    const auto check = [&](const char* name, bool result) {
        ++checks;
        if (!result) { std::cerr << "FAIL: " << name << '\n'; ++failures; }
    };
    using IniReader = size_t (*)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, size_t);
    for (IniReader read : {TmpCacheGetString, IniSectionGetString, IniSectionGetStringNoQuotes}) {
        WCHAR buffer[4]{};
        iniValues[L"unicode"] = L"ab\U0001F600";
        size_t length = read(L"s", L"unicode", L"", buffer, COUNTOF(buffer));
        check("INI string reader avoids a split surrogate at the boundary",
            length == 2 && std::wstring(buffer) == L"ab");
        length = read(L"s", L"unicode", L"", buffer, 3);
        check("INI string reader retains a full prefix before the pair",
            length == 2 && std::wstring(buffer) == L"ab");
        length = read(L"s", L"missing", L"x\U0001F600", buffer, COUNTOF(buffer));
        check("INI string reader retains a complete pair in the default",
            length == 3 && std::wstring(buffer) == L"x\U0001F600");
        iniValues[L"lone"] = std::wstring(L"ab") + static_cast<WCHAR>(0xD83D);
        length = read(L"s", L"lone", L"", buffer, COUNTOF(buffer));
        check("INI string reader copies a value that fits whole",
            length == 3 && buffer[2] == static_cast<WCHAR>(0xD83D));
        length = read(L"s", L"unicode", L"", buffer, 1);
        check("INI string reader terminates a one-unit buffer",
            length == 0 && buffer[0] == L'\0');
        buffer[0] = L'z';
        length = read(L"s", L"unicode", L"", buffer, 0);
        check("INI string reader handles zero capacity", length == 0 && buffer[0] == L'z');
    }
    WCHAR quoted[41]{};
    iniValues[L"quoted"] = L"\"" + std::wstring(40, L'b') + L"\"";
    check("quoted INI string keeps the full bounded value",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 40
        && std::wstring(quoted) == std::wstring(40, L'b'));
    iniValues[L"quoted"] = L"\"ab'cd\"";
    WCHAR truncated[4]{};
    check("quoted INI string retains an interior quote at the truncation boundary",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", truncated, COUNTOF(truncated)) == 3
        && std::wstring(truncated) == L"ab'");
    iniValues[L"quoted"] = L"'\"a'b\"'";
    check("INI string reader trims multiple quotes at either end",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 3
        && std::wstring(quoted) == L"a'b");
    iniValues[L"quoted"] = L"\"'";
    check("INI string reader handles quote-only values",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 0
        && quoted[0] == L'\0');
    reset();
    check("new instance quotes file and passes window position",
        LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\some file.txt")
        && launches.size() == 1 && launches[0].file == L"C:\\Program Files\\Notepad3.exe"
        && launches[0].arguments == L"/n -pos 10,20,800,600,96,0 \"C:\\Notes\\some file.txt\""
        && launches[0].directory == L"C:\\Notes" && launches[0].show == SW_NORMAL);
    reset();
    check("new instance without file uses working directory and original parameters",
        LaunchNewInstance(nullptr, L"/n", nullptr) && launches.size() == 1
        && launches[0].arguments == L"/n" && launches[0].directory == L"C:\\Work");
    reset();
    check("new instance keeps a drive-root directory",
        LaunchNewInstance(nullptr, L"/n", L"C:\\file.txt") && launches.size() == 1
        && launches[0].directory == L"C:\\");
    reset();
    mutatePathDuringPlacement = true;
    check("new instance snapshots the file before placement reentry",
        LaunchNewInstance(nullptr, L"/n", Paths.CurrentFile.c_str()) && launches.size() == 1
        && launches[0].arguments.find(L"C:\\Notes\\readme.md") != std::wstring::npos
        && launches[0].directory == L"C:\\Notes");
    reset();
    mutateModuleDuringPlacement = true;
    check("new instance snapshots the executable before placement reentry",
        LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt") && launches.size() == 1
        && launches[0].file == L"C:\\Program Files\\Notepad3.exe");
    reset();
    failInstanceModuleLookup = true;
    check("new instance reports module lookup failure",
        !LaunchNewInstance(nullptr, L"/n", nullptr) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_FILE_NOT_FOUND);
    reset();
    launchResult = false;
    check("new instance propagates shell launch failure",
        !LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt") && launches.size() == 1);
    reset();
    check("new instance rejects invalid owner",
        !LaunchNewInstance(reinterpret_cast<HWND>(1), L"/n", L"C:\\Notes\\a.txt") && launches.empty());
    reset();
    const std::wstring prefix = L"/n -pos 10,20,800,600,96,0 \"";
    std::wstring longFile = L"C:\\Notes\\";
    longFile.append(CMDLN_LENGTH_LIMIT - prefix.size() - 1 - longFile.size(), L'x');
    check("new instance accepts a command at the length limit",
        LaunchNewInstance(nullptr, L"/n", longFile.c_str()) && launches.size() == 1
        && launches[0].arguments == prefix + longFile + L"\"");
    reset();
    longFile += L'x';
    check("new instance rejects an oversized command instead of launching a truncated one",
        !LaunchNewInstance(nullptr, L"/n", longFile.c_str()) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    reset();
    const std::wstring longParameters(CMDLN_LENGTH_LIMIT + 1, L'x');
    check("new instance rejects oversized parameters without a file",
        !LaunchNewInstance(nullptr, longParameters.c_str(), nullptr) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    reset();
    check("new instance treats absent parameters as empty",
        LaunchNewInstance(nullptr, nullptr, nullptr) && launches.size() == 1
        && launches[0].arguments.empty() && launches[0].directory == L"C:\\Work");
    reset();
    RunAction();
    check("legacy selection URL and shell fallback", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=selected text"
        && launches[0].directory == L"C:\\Notes" && launches[0].arguments.empty()
        && launches[0].className.empty() && associationQueries == 0
        && launches[0].mask == SEE_MASK_NOZONECHECKS);
    reset();
    first = L"https://example.test/%%25?q=%8.3s";
    RunAction();
    check("legacy format preserves escapes, width and precision", launches.size() == 1
        && launches[0].file == L"https://example.test/%25?q=     sel");
    reset();
    selection = L"\nignored";
    RunAction();
    check("legacy selection truncation can yield an empty argument", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=");
    reset();
    selection = L"x";
    RunAction();
    check("legacy single-character selection", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=x");
    reset();
    selection.clear();
    RunAction();
    check("legacy empty selection", launches.empty());
    for (const WCHAR delimiter : { L'\r', L'\n', L'\t' }) {
        reset();
        selection = std::wstring(L"first") + delimiter + L"second";
        RunAction();
        check("legacy selection delimiter truncation", launches.size() == 1
            && launches[0].file == L"https://example.test/?q=first");
    }
    reset();
    first = L"https://example.test/%20?q=${SEL}&again=${SEL}";
    selection = L"text${SEL}%s";
    RunAction();
    check("selection token encodes and replaces all occurrences without reprocessing selection",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/%20?q=text%24%7BSEL%7D%25s&again=text%24%7BSEL%7D%25s");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selection = L"a b&=?/#%+~_.-\U0001F600";
    RunAction();
    check("selection token encodes reserved characters and UTF-8 bytes",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/?q=a%20b%26%3D%3F%2F%23%25%2B~_.-%F0%9F%98%80");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selection = L"%20";
    RunAction();
    check("selection percent escapes are encoded as literal input",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=%2520");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selection = L"first\tignored";
    RunAction();
    check("selection token truncates at the first delimiter",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=first");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selection = L"first\r\n" + std::wstring(INTERNET_MAX_URL_LENGTH + 1, L'x');
    RunAction();
    check("single selection discards a long suffix before conversion",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=first");
    reset();
    first = L"https://example.test/${SEL}${SEL}/${sel}";
    selection = L"\nignored";
    RunAction();
    check("truncated empty selection removes adjacent case-sensitive tokens",
        launches.size() == 1 && launches[0].file == L"https://example.test//${sel}");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selection.clear();
    RunAction();
    check("selection token requires a selection", launches.empty());
    reset();
    first = L"https://example.test/?q=${SEL}&legacy=%s";
    RunAction();
    check("mixed selection token and legacy format are rejected",
        launches.empty() && reportedErrors == 1 && reportedError == ERROR_INVALID_PARAMETER);
    reset();
    first = L"https://example.test/?q=${SEL}";
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"expanded &\u00e9");
    selection = L"%NP3_SEL_TEST%";
    RunAction();
    check("selection token expands environment variables before encoding",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=expanded%20%26%C3%A9");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    first = L"https://example.test/%${SEL}%";
    selection = L"NP3_CROSS_TEST";
    SetEnvironmentVariableW(L"NP3_CROSS_TEST", L"unexpected");
    RunAction();
    check("environment variables cannot span a selection-token boundary",
        launches.size() == 1 && launches[0].file == L"https://example.test/%NP3_CROSS_TEST%");
    SetEnvironmentVariableW(L"NP3_CROSS_TEST", nullptr);
    reset();
    first = L"https://example.test/?q=${SEL}";
    std::wstring invalidSelection;
    check("encoder rejects an unpaired UTF-16 surrogate",
        _AppendEncodedWebTemplateSelection(invalidSelection, std::wstring(1, static_cast<WCHAR>(0xD800)), false)
        == ERROR_NO_UNICODE_TRANSLATION && invalidSelection.empty());
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "one\ntwo\nthree";
    selectionRanges = { { 4, 7 }, { 0, 3 }, { 8, 13 } };
    RunAction();
    check("multi-selection token follows clipboard stream order",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=two%20one%20three");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "one\ntwo\nthree";
    selectionRanges = { { 8, 13 }, { 0, 3 }, { 4, 7 } };
    rectangularSelection = true;
    RunAction();
    check("rectangular selection token follows clipboard row order",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=one%20two%20three");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "a\r\nb\tc";
    selectionRanges = { { 0, 4 }, { 4, 6 } };
    RunAction();
    check("multi-selection token replaces CRLF and tabs without dropping content",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%20b%20%20c");
    reset();
    first = L"https://example.test/?q=${SEL}&q2=${SEL}";
    selectionDocument = "%NP3_SEL_TEST%xy";
    selectionRanges = { { 0, 14 }, { 14, 14 }, { 14, 16 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"expanded");
    SetEnvironmentVariableW(L"20", L"wrong");
    RunAction();
    check("multi-selection expands fragments without treating separators as environment variables",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/?q=expanded%20%20xy&q2=expanded%20%20xy");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    SetEnvironmentVariableW(L"20", nullptr);
    reset();
    first = L"https://example.test/%NP3_SEL_TEST%/${SEL}";
    selectionDocument = "\xCE\xB1\n\xE4\xB8\xAD";
    selectionRanges = { { 0, 2 }, { 3, 6 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"prefix");
    RunAction();
    check("multi-selection expands template fragments and percent-encodes UTF-8 text",
        launches.size() == 1 && launches[0].file == L"https://example.test/prefix/%CE%B1%20%E4%B8%AD");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "a&b\n%20";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    RunAction();
    check("multi-selection encodes each value but not the generated separator",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%26b%20%2520");
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "%NP3_SEL_TEST%x";
    selectionRanges = { { 0, 14 }, { 14, 15 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"a\r\nb\tc");
    RunAction();
    check("multi-selection also replaces line breaks introduced by environment expansion",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%20b%20c%20x");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "abc";
    selectionRanges = { { 0, 0 }, { 2, 2 } };
    RunAction();
    check("empty multi-selection does not launch", launches.empty() && reportedErrors == 0);
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument.assign("a\0b", 3);
    selectionRanges = { { 0, 3 }, { 3, 3 } };
    RunAction();
    check("multi-selection containing NUL is rejected rather than launched partially",
        launches.empty() && reportedError == ERROR_INVALID_DATA && reportedErrors == 1);
    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "one\ntwo";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    environmentExpansionFails = true;
    RunAction();
    check("multi-selection environment expansion failure reports without launching",
        launches.empty() && reportedError == ERROR_ACCESS_DENIED && reportedErrors == 1);
    reset();
    first = L"https://example.test/?q=%s";
    selectionDocument = "one\ntwo";
    selectionRanges = { { 4, 7 }, { 0, 3 } };
    selection = L"two\none";
    RunAction();
    check("legacy percent selection retains its first-line behavior for multiple selections",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=two");
    reset();
    SetEnvironmentVariableW(L"NP3_PCT_TEST", L"https://example.test");
    first = L"%NP3_PCT_TEST%/?q=%s&p=100%%";
    RunAction();
    check("environment variable in a percent template is expanded, not formatted",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=selected text&p=100%" && reportedErrors == 0);
    SetEnvironmentVariableW(L"NP3_PCT_TEST", nullptr);
    reset();
    SetEnvironmentVariableW(L"S", L"variable");
    first = L"https://example.test/?q=%s%%20more";
    RunAction();
    check("selection placeholder before an escaped percent sign is not read as the variable s",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=selected text%20more" && reportedErrors == 0);
    SetEnvironmentVariableW(L"S", nullptr);
    reset();
    check("HTTP hyperlink uses the current document directory",
        RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.size() == 1
        && launches[0].directory == L"C:\\Notes" && !launches[0].nullDirectory);
    reset();
    Paths.CurrentFile.clear();
    check("HTTP hyperlink without a current file passes no directory",
        RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.size() == 1
        && launches[0].nullDirectory);
    reset();
    check("file hyperlink uses its own directory",
        RunHyperlinkShell(L"file:///D:/folder/file.txt", SW_SHOWNORMAL) && launches.size() == 1
        && !launches[0].nullDirectory && launches[0].directory.find(L"D:\\folder") != std::wstring::npos);
    for (LPCWSTR input : { L"https://example.test/", L"file:///D:/folder/file.txt" }) {
        reset();
        failUrlConversion = true;
        check("failed hyperlink conversion reports without launching",
            !RunHyperlinkShell(input, SW_SHOWNOACTIVATE, true) && launches.empty() && reportedErrors == 1
            && reportedError == ERROR_INVALID_DATA
            && foregroundLocks == 1 && foregroundRestores == 1 && foregroundTimers == 1);
    }
    reset();
    failUrlConversion = true;
    urlConversionError = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    check("hyperlink conversion reports Win32 failure codes",
        !RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    reset();
    app = L"C:\\Browser\\browser.exe";
    arguments = L"--new-window \"${URL}\"";
    Settings.SaveBeforeRunningTools = true;
    RunAction(CMD_WEBACTION2);
    check("second slot and shared browser arguments", launches.size() == 1
        && launches[0].file == app.c_str()
        && launches[0].arguments == L"--new-window \"https://example.test/second/selected text\""
        && launches[0].mask == SEE_MASK_DEFAULT);
    check("legacy templates do not save", saves == 0);
    arguments = L"";
    launches.clear();
    RunAction();
    check("legacy empty arguments remain unchanged", launches.size() == 1
        && launches[0].arguments.empty() && reportedError == 0);
    arguments = L"--new-window";
    launches.clear();
    RunAction();
    check("legacy arguments without URL token remain unchanged", launches.size() == 1
        && launches[0].arguments == L"--new-window" && reportedError == 0 && saves == 0);
    arguments = L"${URL}|${URL}";
    selection = L"${URL}";
    launches.clear();
    RunAction();
    check("browser arguments replace each token without reprocessing inserted URL",
        launches.size() == 1
        && launches[0].arguments == L"https://example.test/?q=${URL}|https://example.test/?q=${URL}");
    first = L"%s";
    arguments = L"--${URL}${URL}end";
    selection = L"\nignored";
    launches.clear();
    RunAction();
    check("empty URL removes adjacent browser argument tokens",
        launches.size() == 1 && launches[0].arguments == L"--end");
    reset();
    arguments.clear();
    std::wstring preparedArguments = L"unchanged";
    PrepareTestBrowserArguments(L"https://example.test/", preparedArguments);
    check("empty argument text is treated as empty", preparedArguments.empty());
    reset();
    reset();
    app = L"C:\\Browser\\browser.exe";
    arguments = L"--open \"${URL}\" \"${URL}\"";
    check("hyperlink browser replaces all URL tokens without reprocessing the URL",
        RunHyperlinkBrowser(L"https://example.test/${URL}", Paths.CurrentFile.c_str(), SW_SHOWNOACTIVATE)
        && launches.size() == 1 && launches[0].file == app.c_str()
        && launches[0].arguments == L"--open \"https://example.test/${URL}\" \"https://example.test/${URL}\""
        && launches[0].directory == Paths.CurrentFile.c_str()
        && launches[0].mask == SEE_MASK_DEFAULT && launches[0].show == SW_SHOWNOACTIVATE);
    arguments = L"";
    launches.clear();
    check("empty hyperlink browser arguments fall back to the URL",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile.c_str(), SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"https://example.test/");
    arguments = L"--new-window";
    launches.clear();
    check("hyperlink browser arguments without a URL token remain unchanged",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile.c_str(), SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"--new-window");
    launchResult = false;
    launches.clear();
    check("hyperlink browser launch failure remains unhandled",
        !RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile.c_str(), SW_SHOWNORMAL)
        && launches.size() == 1 && reportedErrors == 0);
    launchResult = true;
    launches.clear();
    app = L"browser";
    arguments.clear();
    check("empty hyperlink arguments fall back to the URL",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile.c_str(), SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"https://example.test/"
        && reportedErrors == 0);
    app = L"C:\\Browser\\browser.exe";
    launches.clear();
    reloadDuringLaunch = true;
    check("hyperlink browser path survives a reentrant settings reload",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile.c_str(), SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].file == L"C:\\Browser\\browser.exe");
    reset();
    UpdateMenu(false, false, true, false);
    check("legacy menu selection available", enabled[CMD_WEBACTION1] && enabled[CMD_WEBACTION2]);
    UpdateMenu(true, false, false, false);
    check("legacy menu selection required", !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);
    UpdateMenu(false, false, true, true);
    check("legacy hyperlink context unavailable", !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);

    reset();
    first = L"https://example.test/?q=${SEL}";
    selectionDocument = "one\ntwo";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    UpdateMenu(false, true, true, false);
    check("multi-selection enables selection token but not legacy format",
        enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2] && enabled[CMD_WEBACTION3]);
    HMENU multiContext = CreateActionMenu(false);
    UpdateMenuOn(multiContext, false, true, true, false);
    check("multi-selection token is enabled in the context menu",
        (GetMenuState(multiContext, CMD_WEBACTION1, MF_BYCOMMAND) & MF_GRAYED) == 0
        && (GetMenuState(multiContext, CMD_WEBACTION2, MF_BYCOMMAND) & MF_GRAYED) != 0);
    DestroyMenu(multiContext);
    RunAction();
    check("enabled multi-selection action launches joined selections",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=one%20two");
    rectangularSelection = true;
    selectionRanges = { { 4, 7 }, { 0, 3 } };
    launches.clear();
    UpdateMenu(false, true, true, false);
    RunAction();
    check("rectangular selection enables action and launches in row order",
        enabled[CMD_WEBACTION1] && launches.size() == 1
        && launches[0].file == L"https://example.test/?q=one%20two");
    UpdateMenu(true, true, true, false);
    check("empty multi-selection disables selection token", !enabled[CMD_WEBACTION1]);
    UpdateMenu(false, true, false, false);
    check("selection token is disabled outside the selection", !enabled[CMD_WEBACTION1]);
    UpdateMenu(false, true, true, true);
    check("selection token is disabled over a hyperlink", !enabled[CMD_WEBACTION1]);
    first = L"https://example.test/?q=${SEL}&legacy=%s";
    UpdateMenu(false, true, true, false);
    check("mixed selection formats remain disabled for multi-selection", !enabled[CMD_WEBACTION1]);

    const auto preview = [&] {
        reset();
        first = L"${FILE_URL}";
        app = L"C:\\Browser\\browser.exe";
        selection.clear();
    };
    preview();
    RunAction();
    check("file preview without selection", launches.size() == 1
        && launches[0].file == app.c_str()
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\""
        && launches[0].directory == L"C:\\Notes" && saves == 0
        && launches[0].className.empty() && associationQueries == 0);
    preview();
    changePathDuringLaunch = true;
    RunAction();
    check("launch directory survives current-file mutation during Shell call",
        launches.size() == 1 && launches[0].directory == L"C:\\Notes");
    reset();
    Paths.CurrentFile.clear();
    RunAction();
    check("untitled document provides a null Shell directory",
        launches.size() == 1 && launches[0].nullDirectory);
    preview();
    arguments = L"";
    RunAction();
    check("empty browser arguments still pass the file URL", launches.size() == 1
        && launches[0].arguments == L"file:///C:/Notes/readme.md");
    preview();
    arguments = L"--new-window";
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("browser arguments without URL token rejected before saving",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    selection = L"unrelated selected text";
    RunAction();
    check("file preview ignores selection", launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    UpdateMenu(true, true, false, true);
    check("file menu ignores selection and hyperlink context", enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);
    first = L"https://example.test/?q=%s";
    second = L"${FILE_URL}";
    UpdateMenu(true, false, false, false);
    RunAction(CMD_WEBACTION2);
    check("second slot has independent file mode", !enabled[CMD_WEBACTION1] && enabled[CMD_WEBACTION2]
        && launches.size() == 2 && launches[1].arguments == L"\"file:///C:/Notes/readme.md\"");
    preview();
    Paths.CurrentFile.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction();
    check("untitled is disabled and never saves or launches", !enabled[CMD_WEBACTION1] && saves == 0 && launches.empty());
    preview();
    app = L"";
    UpdateMenu(true, true, false, true);
    RunAction();
    check("default browser receives file URL without using its extension association",
        enabled[CMD_WEBACTION1] && launches.size() == 1 && associationQueries == 2 && browserQueriesOnly
        && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].arguments.empty() && launches[0].directory == L"C:\\Notes"
        && launches[0].className == defaultBrowserClass
        && (launches[0].mask & SEE_MASK_CLASSNAME) != 0);
    preview();
    app = L"";
    defaultBrowserClass.assign(2048, L'x');
    RunAction();
    check("long default browser class remains intact",
        launches.size() == 1 && launches[0].className == defaultBrowserClass
        && associationQueries == 2 && reportedErrors == 0);
    preview();
    app = L"";
    zeroAssociationLength = true;
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("zero browser buffer length reports no association before saving",
        launches.empty() && saves == 0 && associationQueries == 1
        && reportedError == ERROR_NO_ASSOCIATION && reportedErrors == 1);
    preview();
    app = L"";
    arguments = L"--ignored-explicit-browser-arguments";
    first = L"https://example.test/?q=%s";
    second = L"${FILE_URL}";
    Paths.CurrentFile = L"C:\\Notes\\a b#100%.md";
    Settings.SaveBeforeRunningTools = true;
    RunAction(CMD_WEBACTION2);
    check("second slot defaults to browser and ignores explicit-app arguments",
        launches.size() == 1 && saves == 1 && reportedError == 0
        && launches[0].file == L"file:///C:/Notes/a%20b%23100%25.md"
        && launches[0].arguments.empty() && launches[0].className == defaultBrowserClass);
    preview();
    app = L"";
    Paths.CurrentFile.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction();
    check("untitled default-browser preview is disabled without querying or saving",
        !enabled[CMD_WEBACTION1] && associationQueries == 0 && saves == 0 && launches.empty());
    for (const bool failOnRead : { false, true }) {
        preview();
        app = L"";
        associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
        associationFailureOnRead = failOnRead;
        Settings.SaveBeforeRunningTools = true;
        RunAction();
        check("failed browser lookup reports error without save or extension fallback",
            launches.empty() && saves == 0 && reportedError == ERROR_NO_ASSOCIATION
            && associationQueries == (failOnRead ? 2 : 1));
    }
    preview();
    app = L"";
    associationError = E_POINTER;
    associationFailureOnRead = true;
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("undersized browser-query buffer reports a buffer error, not invalid pointer",
        launches.empty() && saves == 0 && reportedError == ERROR_INSUFFICIENT_BUFFER
        && associationQueries == 2);
    preview();
    associationError = E_FAIL;
    associationFailureOnRead = true;
    std::wstring unchangedBrowserClass = L"unchanged";
    check("failed browser read does not publish a partial result",
        _GetDefaultBrowserClass(unchangedBrowserClass) == E_FAIL
        && unchangedBrowserClass == L"unchanged" && associationQueries == 2);
    preview();
    std::wstring alias = L"${FILE_URL}";
    check("target may alias the source template",
        _PrepareWebTemplate(alias.c_str(), alias, app, arguments) && alias == L"file:///C:/Notes/readme.md");
    preview();
    app = L"";
    defaultBrowserClass.clear();
    RunAction();
    check("empty default browser class never uses file association",
        launches.empty() && reportedError == ERROR_NO_ASSOCIATION);
    preview();
    app = L"";
    launchResult = false;
    RunAction();
    check("default browser launch failure reports once without shell error UI or association retry",
        launches.size() == 1 && launches[0].className == defaultBrowserClass
        && reportedError == ERROR_FILE_NOT_FOUND && reportedErrors == 1
        && (launches[0].mask & SEE_MASK_FLAG_NO_UI) != 0);
    preview();
    associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    RunAction();
    check("explicit browser overrides missing default browser",
        launches.size() == 1 && launches[0].file == app.c_str() && associationQueries == 0
        && reportedError == 0);
    preview();
    first = L"";
    UpdateMenu(false, false, true, false);
    RunAction();
    check("empty template is disabled", !enabled[CMD_WEBACTION1] && launches.empty());
    preview();
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("save accepted or declined previews disk version", saves == 1 && launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    preview();
    Settings.SaveBeforeRunningTools = true;
    savedPath = L"D:\\Moved\\new name.md";
    RunAction();
    check("path and working directory reacquired after save", saves == 1 && launches.size() == 1
        && launches[0].arguments == L"\"file:///D:/Moved/new%20name.md\""
        && launches[0].directory == L"D:\\Moved");
    preview();
    Settings.SaveBeforeRunningTools = true;
    saveResult = false;
    RunAction();
    check("save cancellation or failure aborts", saves == 1 && launches.empty());
    preview();
    fileExists = false;
    RunAction();
    check("missing disk file reports error without launch",
        launches.empty() && reportedError == ERROR_FILE_NOT_FOUND);
    preview();
    queryError = ERROR_ACCESS_DENIED;
    RunAction();
    check("failed disk file query reports its error without launch",
        launches.empty() && reportedError == ERROR_ACCESS_DENIED);

    for (const auto* path : { L"C:\\Notes\\a b#100%.md", L"C:\\Notes\\\u00E4\u4E2D.md",
                             L"\\\\server\\share\\a b#100%.md", L"C:\\Notes\\%TEMP%.md",
                             L"C:\\Notes\\${FILE_URL}-${URL}.md" }) {
        preview();
        Paths.CurrentFile = path;
        RunAction();
        bool matches = false;
        if (launches.size() == 1 && launches[0].arguments.size() > 2) {
            const std::wstring url = launches[0].arguments.substr(1, launches[0].arguments.size() - 2);
            WCHAR decoded[INTERNET_MAX_URL_LENGTH]{};
            DWORD count = COUNTOF(decoded);
            matches = SUCCEEDED(PathCreateFromUrlW(url.c_str(), decoded, &count, 0))
                && Paths.CurrentFile == decoded;
            if (Paths.CurrentFile.find(L'#') != std::wstring::npos) {
                matches = matches && url.find(L"%23") != std::wstring::npos;
            }
            if (Paths.CurrentFile.find(L'%') != std::wstring::npos) {
                matches = matches && url.find(L"%25") != std::wstring::npos;
            }
        }
        check("file URL preserves special characters and UNC identity", matches);
    }
    preview();
    first = L"${FILE_URL}#again=${FILE_URL}";
    RunAction();
    check("all file tokens replaced", launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md#again=file:///C:/Notes/readme.md\"");
    preview();
    SetEnvironmentVariableW(L"NP3_WEBTEMPLATE_TEST", L"prefix%20/");
    reset();
    selection = L"%NP3_WEBTEMPLATE_TEST%";
    RunAction();
    check("legacy selection expands environment variables after formatting",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=prefix%20/");
    preview();
    first = L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}";
    Paths.CurrentFile = L"C:\\Notes\\%NP3_WEBTEMPLATE_TEST%.md";
    RunAction();
    check("environment expansion precedes literal URL insertion", launches.size() == 1
        && launches[0].arguments == L"\"prefix%20/file:///C:/Notes/%25NP3_WEBTEMPLATE_TEST%25.md\"");
    preview();
    first = L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}";
    environmentExpansionFails = true;
    RunAction();
    check("environment expansion failure reports an error without launch",
        launches.empty() && reportedErrors == 1 && reportedError == ERROR_ACCESS_DENIED);
    SetEnvironmentVariableW(L"NP3_WEBTEMPLATE_TEST", nullptr);
    preview();
    first = L"${FILE_URL}?selection=%s";
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("mixed file and selection templates rejected before save",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    first = L"${FILE_URL}?selection=${SEL}";
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("mixed file and selection tokens rejected before save",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    first = L"${FILE_URL}?selection=%NP3_SEL_TOKEN_TEST%";
    SetEnvironmentVariableW(L"NP3_SEL_TOKEN_TEST", L"${SEL}");
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("file template rejects selection token introduced by environment expansion",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    SetEnvironmentVariableW(L"NP3_SEL_TOKEN_TEST", nullptr);
    for (const auto& path : { std::wstring(L"\\\\?\\C:\\Notes\\readme.md"),
                             std::wstring(L"\\\\?\\UNC\\server\\share\\readme.md"),
                             std::wstring(L"C:\\") + std::wstring(INTERNET_MAX_URL_LENGTH, L'x') }) {
        preview();
        Paths.CurrentFile = path;
        RunAction();
        check("unsupported path fails without truncated launch", launches.empty() && reportedError != 0);
    }
    preview();
    conversionError = E_POINTER;
    RunAction();
    check("conversion failure reports error without launch",
        launches.empty() && reportedError == ERROR_INSUFFICIENT_BUFFER);
    preview();
    conversionError = E_FAIL;
    RunAction();
    WCHAR errorMessage[512]{};
    check("generic conversion error remains displayable", launches.empty() && reportedError != 0
        && FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
            reportedError, 0, errorMessage, COUNTOF(errorMessage), nullptr) != 0);
    preview();
    launchResult = false;
    RunAction();
    check("explicit browser launch failure reports once without shell error UI or fallback",
        launches.size() == 1 && reportedError == ERROR_FILE_NOT_FOUND && reportedErrors == 1
        && (launches[0].mask & SEE_MASK_FLAG_NO_UI) != 0);

    preview();
    wcscpy_s(Settings2.WebTmpl1MenuName, L"Preview current file");
    wcscpy_s(Settings2.WebTmpl2MenuName, L"Search selected text");
    UpdateMenu(true, false, false, false);
    check("main Launch menu uses configured labels and shortcuts",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION2) == L"Search selected text\tCtrl+Shift+2");
    HMENU context = CreateActionMenu(false);
    EnableMenuItem(context, CMD_WEBACTION1, MF_BYCOMMAND | MF_GRAYED);
    EnableMenuItem(context, CMD_WEBACTION2, MF_BYCOMMAND | MF_GRAYED);
    UpdateMenuOn(context, true, true, false, true);
    check("context menu uses configured labels and shortcuts",
        MenuText(context, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1"
        && MenuText(context, CMD_WEBACTION2) == L"Search selected text\tCtrl+Shift+2");
    check("real popup enables file mode without selection and keeps selection mode disabled",
        GetMenuState(context, CMD_WEBACTION1, MF_BYCOMMAND) == MF_ENABLED
        && (GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) & MF_GRAYED) != 0);
    UpdateMenuOn(context, true, false, false, false);
    check("repeated popup initialization does not duplicate shortcuts",
        MenuText(context, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1");
    first = L"https://example.test/?q=%s";
    second = L"${FILE_URL}";
    UpdateMenuOn(context, true, false, false, false);
    check("second popup slot independently enables file mode without selection",
        (GetMenuState(context, CMD_WEBACTION1, MF_BYCOMMAND) & MF_GRAYED) != 0
        && GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) == MF_ENABLED);
    app = L"";
    UpdateMenuOn(context, true, false, false, false);
    check("popup enables default-browser file preview without selection or association queries",
        GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) == MF_ENABLED && associationQueries == 0);
    DestroyMenu(context);

    reset();
    iniValues[L"WebTmpl1MenuName"] = std::wstring(39, L'a');
    iniValues[L"WebTmpl2MenuName"] = L"\"" + std::wstring(40, L'b') + L"\"";
    iniValues[L"WebTmpl3MenuName"] = std::wstring(60, L'c');
    LoadWebTemplateSettings();
    context = CreateActionMenu(false);
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("custom menu names are bounded at 40 UTF-16 units with shortcut hints",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == std::wstring(39, L'a') + L"\tCtrl+Shift+1"
        && MenuText(context, CMD_WEBACTION1) == std::wstring(39, L'a') + L"\tCtrl+Shift+1"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION2) == std::wstring(40, L'b') + L"\tCtrl+Shift+2"
        && MenuText(context, CMD_WEBACTION2) == std::wstring(40, L'b') + L"\tCtrl+Shift+2"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION3) == std::wstring(40, L'c') + L"\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == std::wstring(40, L'c') + L"\tCtrl+Shift+3");
    DestroyMenu(context);

    iniValues[L"WebTmpl1MenuName"] = std::wstring(38, L'd') + L"\U0001F600";
    iniValues[L"WebTmpl2MenuName"] = std::wstring(39, L'e') + L"\U0001F600";
    iniValues[L"WebTmpl3MenuName"] = L"\"" + std::wstring(39, L'f') + L"\U0001F600\"";
    LoadWebTemplateSettings();
    check("menu name truncation preserves complete UTF-16 surrogate pairs",
        std::wstring(Settings2.WebTmpl1MenuName) == std::wstring(38, L'd') + L"\U0001F600"
        && std::wstring(Settings2.WebTmpl2MenuName) == std::wstring(39, L'e')
        && std::wstring(Settings2.WebTmpl3MenuName) == std::wstring(39, L'f'));

    preview();
    HMENU originalMain = Globals.hMainMenu;
    Globals.hMainMenu = CreateActionMenu(true);
    ModifyMenuW(Globals.hMainMenu, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING,
        CMD_WEBACTION1, L"Webvorlage &1\tStrg+Umschalt+1");
    context = CreateActionMenu(false);
    ModifyMenuW(context, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING, CMD_WEBACTION1, L"Webaktion 1");
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("default labels and localized shortcut suffixes are preserved",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == L"Webvorlage &1\tStrg+Umschalt+1"
        && MenuText(context, CMD_WEBACTION1) == L"Webaktion 1\tStrg+Umschalt+1");
    DestroyMenu(context);
    DestroyMenu(Globals.hMainMenu);
    Globals.hMainMenu = originalMain;

    reset();
    LoadWebTemplateSettings();
    selection.clear();
    UpdateMenu(true, true, false, true);
    RunAction(CMD_WEBACTION3);
    check("third slot defaults to browser file preview without changing search availability",
        !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2] && enabled[CMD_WEBACTION3]
        && launches.size() == 1 && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].className == defaultBrowserClass && launches[0].arguments.empty());
    reset();
    Settings.SaveBeforeRunningTools = true;
    reloadDuringSave = true;
    app = L"C:\\Browser\\browser.exe";
    RunAction(CMD_WEBACTION3);
    check("web action snapshots template and browser settings across a reentrant save",
        saves == 1 && launches.size() == 1 && launches[0].file == L"C:\\Browser\\browser.exe"
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    reset();
    LoadWebTemplateSettings();
    launches.clear();
    selection = L"needle";
    RunAction(CMD_WEBACTION1);
    RunAction(CMD_WEBACTION2);
    check("configuration keeps the original first and second search defaults",
        launches.size() == 2 && launches[0].file == L"https://google.com/search?q=needle"
        && launches[1].file == L"https://en.wikipedia.org/w/index.php?search=needle" && saves == 0);
    reset();
    iniValues[L"WebTemplate1"] = L"${FILE_URL}";
    iniValues[L"WebTmpl1MenuName"] = L"Existing preview";
    iniValues[L"WebTemplate2"] = L"https://custom.test/%s";
    LoadWebTemplateSettings();
    selection.clear();
    RunAction(CMD_WEBACTION1);
    RunAction(CMD_WEBACTION3);
    check("existing first-slot preview is preserved rather than migrated",
        first == L"${FILE_URL}" && std::wstring(Settings2.WebTmpl1MenuName) == L"Existing preview"
        && second == L"https://custom.test/%s" && launches.size() == 2
        && launches[0].file == launches[1].file && launches[1].className == defaultBrowserClass);
    reset();
    iniValues[L"WebTemplate3"] = L"https://example.test/third/%s";
    LoadWebTemplateSettings();
    Settings.SaveBeforeRunningTools = true;
    selection = L"third";
    UpdateMenu(false, false, true, false);
    RunAction(CMD_WEBACTION3);
    check("third slot can be configured as a selection template without acquiring save behavior",
        enabled[CMD_WEBACTION3] && launches.size() == 1
        && launches[0].file == L"https://example.test/third/third" && saves == 0 && associationQueries == 0);
    reset();
    Paths.CurrentFile.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction(CMD_WEBACTION3);
    check("untitled third-slot preview never saves, queries or launches",
        !enabled[CMD_WEBACTION3] && saves == 0 && associationQueries == 0 && launches.empty());
    reset();
    iniValues[L"WebTemplate3"] = L"";
    LoadWebTemplateSettings();
    UpdateMenu(false, false, true, false);
    RunAction(CMD_WEBACTION3);
    check("explicitly empty third template stays disabled",
        !enabled[CMD_WEBACTION3] && launches.empty() && associationQueries == 0);
    reset();
    iniValues[L"FileDlgFilters"] = L"Text|*.txt";
    LoadFileFilterSettings();
    iniValues[L"FileDlgFilters"] = L"";
    LoadFileFilterSettings();
    check("empty file filters on reload preserve the previous setting",
        Settings2.FileDlgFilters == L"Text|*.txt");
    reset();
    app = L"C:\\Browser\\browser.exe";
    RunAction(CMD_WEBACTION3);
    check("third slot honors the shared explicit browser override",
        launches.size() == 1 && launches[0].file == app.c_str()
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"" && associationQueries == 0);

    reset();
    LoadWebTemplateSettings();
    selection.clear();
    originalMain = Globals.hMainMenu;
    Globals.hMainMenu = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    context = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_POPUPMENU));
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("production main and context menus expose default preview with its shortcut",
        MenuText(Globals.hMainMenu, CMD_WEBACTION3) == L"Preview current file &3\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == L"Preview current file\tCtrl+Shift+3"
        && GetMenuState(Globals.hMainMenu, CMD_WEBACTION3, MF_BYCOMMAND) == MF_ENABLED
        && GetMenuState(context, CMD_WEBACTION3, MF_BYCOMMAND) == MF_ENABLED);
    HACCEL accelerators = LoadAcceleratorsW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MAINWND));
    const int acceleratorCount = CopyAcceleratorTableW(accelerators, nullptr, 0);
    std::vector<ACCEL> keys(acceleratorCount);
    CopyAcceleratorTableW(accelerators, keys.data(), acceleratorCount);
    int previewShortcuts = 0;
    for (const auto& key : keys) {
        if (key.key == L'3' && (key.fVirt & (FVIRTKEY | FCONTROL | FSHIFT | FALT)) == (FVIRTKEY | FCONTROL | FSHIFT)) {
            ++previewShortcuts;
            RunAction(key.cmd);
        }
    }
    check("production Ctrl+Shift+3 accelerator dispatches preview without a conflicting binding",
        previewShortcuts == 1 && launches.size() == 1 && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].className == defaultBrowserClass);
    iniValues[L"WebTmpl3MenuName"] = L"My Markdown preview";
    LoadWebTemplateSettings();
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("third-slot configured name and shortcut reach both production menus",
        MenuText(Globals.hMainMenu, CMD_WEBACTION3) == L"My Markdown preview\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == L"My Markdown preview\tCtrl+Shift+3");
    DestroyMenu(context);
    DestroyMenu(Globals.hMainMenu);
    Globals.hMainMenu = originalMain;
    DestroyMenu(Globals.hMainMenu);
    std::cout << checks << " WebTemplate checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
