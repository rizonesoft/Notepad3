#pragma once
// What the redirected calls of Styles.cpp record and answer; see StylesFaults.h.
#include "Helpers.h"
#include "SciLexer.h"
#include <functional>
#include <string>
#include <vector>

struct StylesFakes {
    // Paths ending in "\themes" are directories, others files; a path in failQuery fails to query.
    bool directoryExists = true;
    bool fileExists = true;
    std::wstring failQuery;
    // The listing returns these names; with failListing, only the names before the second fail with it.
    std::vector<std::wstring> themeFiles;
    bool failListing = false;
    std::wstring listedDirectory;

    int loads = 0;
    std::wstring loaded;
    bool loadResult = true;
    int saves = 0;
    std::wstring saved;
    bool saveResult = true;
    int resets = 0;
    int settingsOpened = 0;
    int settingsSaved = 0;
    int settingsCreated = 0;
    DWORD creationDisposition = 0;
    int createdDirectories = 0;
    int infoBoxes = 0;
    UINT infoBoxMessage = 0;
    int diagnostics = 0;
    // The file dialogs of Dialogs.cpp.
    std::function<bool(std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, DWORD flags)> fileDialog;
    int openDialogs = 0;
    int saveDialogs = 0;
    // The document's text for SCI_GETTEXT, and the lexer SCI_GETLEXER reports.
    std::string text;
    int lexerID = SCLEX_NULL;
};
extern StylesFakes styles;

// Sets the fakes back, Globals' string resources to this executable and Scintilla to answer 0, recording
// SCI_STYLESETFORE and SCI_STYLESETSIZEFRACTIONAL into styleCalls.
struct StyleCall {
    int style;
    COLORREF fore;
    int sizeFractional;
};
extern std::vector<StyleCall> styleCalls;
void ResetStylesFakes();
