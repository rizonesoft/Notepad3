#include "DialogsFakes.h"
#include "DialogsInternal.h"
#include "Config/Config.h"
#include <knownfolders.h>
#include <shellapi.h>
#include <algorithm>

DialogsFakes dialogs;

void ResetDialogsFakes()
{
    dialogs = DialogsFakes{};
    Globals.hInstance = GetModuleHandleW(nullptr);
    Globals.hLngResContainer = Globals.hInstance;
}

INT_PTR WINAPI DialogsDialogBoxIndirectParam(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM param)
{
    dialogs.messages.emplace_back(reinterpret_cast<LPINFOBOXLNG>(param)->lpstrMessage);
    return dialogs.messageResult;
}

HIMAGELIST WINAPI DialogsImageListCreate(int cx, int cy, UINT flags, int initial, int grow)
{
    HIMAGELIST const himl = ImageList_Create(cx, cy, flags, initial, grow);
    if (himl) { ++dialogs.imageLists; }
    return himl;
}

BOOL WINAPI DialogsImageListDestroy(HIMAGELIST himl)
{
    BOOL const destroyed = ImageList_Destroy(himl);
    if (destroyed) { --dialogs.imageLists; }
    return destroyed;
}

DWORD_PTR WINAPI DialogsGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags)
{
    dialogs.fileInfoCalls.push_back({ path, flags });
    DWORD_PTR const result = SHGetFileInfoW(path, attributes, info, size, flags);
    if (dialogs.shellAttributes) { info->dwAttributes = *dialogs.shellAttributes; }
    return result;
}

BOOL WINAPI DialogsEndDialog(HWND, INT_PTR result)
{
    dialogs.ended.push_back(result);
    return TRUE;
}

DWORD DialogsQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (dialogs.failQueryPath == path) { return dialogs.failQueryError; }
    bool const found = std::find(dialogs.directories.begin(), dialogs.directories.end(), path) != dialogs.directories.end();
    data->dwFileAttributes = found ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
    return ERROR_SUCCESS;
}

bool DialogsIsDirectoryWritable(LPCWSTR path)
{
    return std::find(dialogs.directories.begin(), dialogs.directories.end(), path) != dialogs.directories.end();
}

DWORD DialogsGetKnownFolder(REFKNOWNFOLDERID folder, std::wstring& output)
{
    if (folder != FOLDERID_Documents) { Unexpected(__func__); }
    output = dialogs.documents;
    return ERROR_SUCCESS;
}

DWORD DialogsBrowseDirectory(HWND, LPCWSTR, std::wstring& directory)
{
    if (dialogs.browseError == ERROR_SUCCESS) { directory = dialogs.browsed; }
    return dialogs.browseError;
}

int DialogsMRUCount(LPMRULIST) { return static_cast<int>(dialogs.mru.size()); }

std::wstring DialogsMRUEnum(LPMRULIST, int index) { return dialogs.mru.at(index); }

bool DialogsDirListInit(HWND, LPCWSTR)
{
    if (!dialogs.initResult) { SetLastError(dialogs.initError); }
    return dialogs.initResult;
}

int DialogsDirListFill(HWND, LPCWSTR directory, DWORD, LPCWSTR, bool, bool, int, bool)
{
    dialogs.filled.emplace_back(directory);
    return dialogs.fillResult;
}

void DialogsDirListStartIconThread(HWND) { ++dialogs.iconThreads; }
