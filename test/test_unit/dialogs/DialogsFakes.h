#pragma once
#include "Fakes.h"
#include <optional>
#include <string>
#include <vector>

struct DialogsFakes {
    // Path_QueryAttributesPath finds these directories and no other path; failQueryPath fails with failQueryError.
    std::vector<std::wstring> directories;
    std::wstring failQueryPath;
    DWORD failQueryError = ERROR_SUCCESS;
    std::wstring documents = L"C:\\Documents";
    // The file MRU list.
    std::vector<std::wstring> mru;
    // The directory list of the Open With and Favorites dialogs; a failed DirList_Init sets initError.
    bool initResult = true;
    DWORD initError = ERROR_ACCESS_DENIED;
    int fillResult = 0;
    std::vector<std::wstring> filled;
    int iconThreads = 0;
    // Path_BrowseDirectoryText selects browsed unless it fails with browseError.
    DWORD browseError = ERROR_SUCCESS;
    std::wstring browsed = L"C:\\Selected";
    std::vector<INT_PTR> ended;
    // The text of every message box Dialogs.cpp opened, and what its dialog returns.
    std::vector<std::wstring> messages;
    INT_PTR messageResult = IDOK;
    // Image lists Dialogs.cpp created and has not destroyed.
    int imageLists = 0;
    // Every SHGetFileInfoW call; its shell attributes become shellAttributes when that is set.
    struct FileInfoCall { std::wstring path; UINT flags; };
    std::vector<FileInfoCall> fileInfoCalls;
    std::optional<DWORD> shellAttributes;
};
extern DialogsFakes dialogs;

// Dialogs.cpp's own InfoBoxLastError, renamed by DialogsFaults.h.
DWORD DialogsInfoBoxLastError(LPCWSTR lpszMessage, DWORD dwErrID);

// Resets the fakes and loads language strings from the test executable.
void ResetDialogsFakes();
