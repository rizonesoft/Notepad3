// Forced include of src\Dialogs.cpp. Its message boxes, file dialogs and UpdateUI are renamed, so the other suites
// keep their fakes of them; its modal dialogs, dialog ends, file system, MRU and directory-list calls go to
// DialogsFakes.cpp, its image lists are counted there and its shell file information is recorded.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "TargetVersion.h"
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

INT_PTR WINAPI DialogsDialogBoxIndirectParam(HINSTANCE instance, LPCDLGTEMPLATEW dialog, HWND parent, DLGPROC proc, LPARAM param);
BOOL WINAPI DialogsEndDialog(HWND hwnd, INT_PTR result);
HIMAGELIST WINAPI DialogsImageListCreate(int cx, int cy, UINT flags, int initial, int grow);
BOOL WINAPI DialogsImageListDestroy(HIMAGELIST himl);
DWORD_PTR WINAPI DialogsGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);

#define InfoBoxLastError DialogsInfoBoxLastError
#define InfoBoxLng DialogsInfoBoxLng
#define FileOpenDlg DialogsFileOpenDlg
#define FileSaveDlg DialogsFileSaveDlg
#define UpdateUI DialogsUpdateUI
#define DialogBoxIndirectParamW DialogsDialogBoxIndirectParam
#define EndDialog DialogsEndDialog
#define ImageList_Create DialogsImageListCreate
#define ImageList_Destroy DialogsImageListDestroy
#define SHGetFileInfoW DialogsGetFileInfo
#define Path_QueryAttributesPath DialogsQueryAttributes
#define Path_IsDirectoryWritablePath DialogsIsDirectoryWritable
#define Path_GetKnownFolderText DialogsGetKnownFolder
#define Path_BrowseDirectoryText DialogsBrowseDirectory
#define MRU_Count DialogsMRUCount
#define MRU_Enum DialogsMRUEnum
#define DirList_Init DialogsDirListInit
#define DirList_Fill DialogsDirListFill
#define DirList_StartIconThread DialogsDirListStartIconThread
