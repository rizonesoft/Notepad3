#pragma once
#include "Fakes.h"
#include "Dlapi.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

struct DialogsFakes {
    // Path_QueryAttributesPath finds these directories and files and no other path; failQueryPath fails with failQueryError.
    std::vector<std::wstring> directories;
    std::vector<std::wstring> files;
    std::wstring failQueryPath;
    DWORD failQueryError = ERROR_SUCCESS;
    std::wstring documents = L"C:\\Documents";
    // The roaming AppData folder, unless finding it fails with appDataError.
    std::wstring appData;
    DWORD appDataError = ERROR_FILE_NOT_FOUND;
    // Whether Path_GetModuleFilePathText fails, and whether CreateIniFile creates the file.
    bool moduleMissing = false;
    bool createIni = true;
    // FileSave's calls and result, and whether the INI file is load-only.
    int saves = 0;
    bool saveResult = true;
    bool loadOnlyIni = false;
    // Every ShellExecuteExW launch, and whether launching succeeds.
    struct Launch { std::wstring file, parameters; std::optional<std::wstring> directory; ULONG mask; int show; };
    std::vector<Launch> launches;
    bool launchSucceeds = true;
    // What SearchPathW finds (none: nothing), or whether every result outgrows its buffer.
    std::optional<std::wstring> searchPathResult;
    bool searchPathGrows = false;
    // The file MRU list, the current file's entry (-1: none) and the entries MRU_Delete removed.
    std::vector<std::wstring> mru;
    int currentEntry = -1;
    std::vector<int> deletedEntries;
    // The directory list of the Open With and Favorites dialogs; a failed DirList_Init sets initError.
    bool initResult = true;
    DWORD initError = ERROR_ACCESS_DENIED;
    int fillResult = 0;
    std::vector<std::wstring> filled;
    int iconThreads = 0;
    // The selected item of the directory list: its path and type (DLE_NONE: none selected).
    std::wstring dirListItem;
    int dirListItemType = DLE_NONE;
    // Path_BrowseDirectoryText starts at the directories in browseStarts and selects browsed unless it fails with browseError.
    std::vector<std::wstring> browseStarts;
    DWORD browseError = ERROR_SUCCESS;
    std::wstring browsed = L"C:\\Selected";
    std::vector<INT_PTR> ended;
    // The next modal dialog runs hidden and modeless while this script drives it; the script ends it.
    std::function<void(HWND)> dialogScript;
    // The text of every message box Dialogs.cpp opened, what its dialog returns, and what runs while it is open.
    std::vector<std::wstring> messages;
    INT_PTR messageResult = IDOK;
    std::function<void()> onMessage;
    int beeps = 0;
    // Every window text Dialogs.cpp set.
    std::vector<std::wstring> windowTexts;
    int diagnostics = 0;
    // Explorer: the paths SHParseDisplayName parsed, whether parsing and selecting succeed, and the folders explored.
    std::vector<std::wstring> parsed;
    bool parseSucceeds = true;
    HRESULT selectResult = S_OK;
    int selections = 0;
    int pidlsFreed = 0;
    std::vector<std::wstring> explored;
    bool exploreSucceeds = true;
    std::vector<std::wstring> clipboard;
    // The shell file dialog: how often it was shown, the file it returns (none: cancelled), how getting that file
    // fails, and what runs while it is open; the folder and file name it was given; the dialogs and shell items alive.
    int fileDialogs = 0;
    std::optional<std::wstring> fileDialogResult;
    enum class ResultFault { None, Result, NoItem, Name } resultFault = ResultFault::None;
    std::function<void()> onFileDialog;
    std::vector<std::wstring> fileDialogFolders;
    std::vector<std::wstring> fileDialogNames;
    int shellObjects = 0;
    // Image lists Dialogs.cpp created and has not destroyed.
    int imageLists = 0;
    // Every SHGetFileInfoW call; its shell attributes become shellAttributes when that is set.
    struct FileInfoCall { std::wstring path; UINT flags; };
    std::vector<FileInfoCall> fileInfoCalls;
    std::optional<DWORD> shellAttributes;
};
extern DialogsFakes dialogs;

// Waits until every thread Dlapi.cpp started has ended (DlapiFakes.cpp): a detached icon thread would outlive its test.
void WaitForIconThreads();

// Dialogs.cpp's own InfoBoxLastError, FileOpenDlg and FileSaveDlg, renamed by DialogsFaults.h.
DWORD DialogsInfoBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID);
bool DialogsFileOpenDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir, LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions);
bool DialogsFileSaveDlg(HWND hwnd, std::wstring& filePath, LPCWSTR lpInitialDir, LPCWSTR lpFilter, LPCWSTR lpDefExt, DWORD dwFosOptions);

// Resets the fakes and loads language strings from the test executable.
void ResetDialogsFakes();
