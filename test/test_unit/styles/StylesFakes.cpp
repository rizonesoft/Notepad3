#include "StylesFakes.h"
#include "Fakes.h"
#include "Scintilla.h"
#include "SciLexer.h"
#include <algorithm>
#include <cstring>
#include <cwchar>

StylesFakes styles;
std::vector<StyleCall> styleCalls;

namespace {

bool EndsWithThemes(LPCWSTR path)
{
    size_t const length = wcslen(path);
    return length >= 7 && _wcsicmp(path + length - 7, L"\\themes") == 0;
}

int pendingSizeStyle = -1;
int pendingSize = 0;

LRESULT DocumentScintilla(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case SCI_GETTEXT: {
        auto const text = reinterpret_cast<char*>(lParam);
        size_t const count = std::min<size_t>(wParam, styles.text.size());
        std::memcpy(text, styles.text.data(), count);
        text[count] = '\0';
        return static_cast<LRESULT>(count);
    }
    case SCI_GETLEXER:
        return styles.lexerID;
    case SCI_STYLESETSIZEFRACTIONAL:
        pendingSizeStyle = static_cast<int>(wParam);
        pendingSize = static_cast<int>(lParam);
        return 0;
    case SCI_STYLESETFORE: {
        int const style = static_cast<int>(wParam);
        styleCalls.push_back({ style, static_cast<COLORREF>(lParam), pendingSizeStyle == style ? pendingSize : -1 });
        pendingSizeStyle = -1;
        return 0;
    }
    default:
        return 0;
    }
}

}

void ResetStylesFakes()
{
    styles = {};
    styleCalls.clear();
    pendingSizeStyle = -1;
    Globals.hInstance = GetModuleHandleW(nullptr);
    Globals.hLngResContainer = Globals.hInstance;
    scintilla.Install(DocumentScintilla);
}

DWORD StylesQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (styles.failQuery == path) { return ERROR_ACCESS_DENIED; }
    if (EndsWithThemes(path)) {
        data->dwFileAttributes = styles.directoryExists ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
    } else {
        data->dwFileAttributes = styles.fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
    }
    return ERROR_SUCCESS;
}

DWORD StylesListFiles(LPCWSTR directory, std::vector<std::wstring>& names)
{
    styles.listedDirectory = directory;
    for (size_t i = 0; i < styles.themeFiles.size(); ++i) {
        if (styles.failListing && i == 2) { return ERROR_ACCESS_DENIED; }
        names.push_back(styles.themeFiles[i]);
    }
    return ERROR_SUCCESS;
}

int StylesComparePaths(LPCWSTR first, LPCWSTR second, LPCWSTR, bool, bool) { return _wcsicmp(first, second); }

void StylesNormalizePath(std::wstring&, LPCWSTR, bool, bool, bool) {}

HANDLE StylesCreateFile(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE)
{
    styles.creationDisposition = disposition;
    SetLastError(ERROR_ACCESS_DENIED);
    return INVALID_HANDLE_VALUE;
}

HRESULT StylesCreateDirectory(LPCWSTR)
{
    ++styles.createdDirectories;
    return S_OK;
}

bool StylesLoadIniFileCache(LPCWSTR path)
{
    ++styles.loads;
    styles.loaded = path;
    return styles.loadResult;
}

bool StylesSaveIniFileCache(LPCWSTR path)
{
    ++styles.saves;
    styles.saved = path;
    return styles.saveResult;
}

bool StylesResetIniFileCache()
{
    ++styles.resets;
    return true;
}

bool StylesOpenSettingsFile(LPCSTR)
{
    ++styles.settingsOpened;
    return true;
}

// Saving the settings file is an export of the standard theme: saveResult answers it.
bool StylesCloseSettingsFile(LPCSTR, bool save)
{
    if (!save) { return false; }
    ++styles.settingsSaved;
    return styles.saveResult;
}

bool StylesCreateIniFile(LPCWSTR, DWORD*)
{
    ++styles.settingsCreated;
    return true;
}

LONG StylesInfoBoxLng(UINT, LPCWSTR, UINT message, ...)
{
    ++styles.infoBoxes;
    styles.infoBoxMessage = message;
    return 0;
}

void StylesDiagLog(const wchar_t*, ...) { ++styles.diagnostics; }

bool FileOpenDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, DWORD flags)
{
    ++styles.openDialogs;
    return styles.fileDialog(path, initial, filter, extension, flags);
}

bool FileSaveDlg(HWND, std::wstring& path, LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, DWORD flags)
{
    ++styles.saveDialogs;
    return styles.fileDialog(path, initial, filter, extension, flags);
}
