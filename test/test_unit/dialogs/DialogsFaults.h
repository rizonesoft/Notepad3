// Forced include of src\Dialogs.cpp. Its message boxes, file dialogs and UpdateUI are renamed, so the other suites
// keep their fakes of them; its modal dialogs, dialog ends, file system, MRU and directory-list calls go to
// DialogsFakes.cpp, its image lists are counted there and its shell file information and window texts are
// recorded. Its beeps, launches, path searches, Explorer, clipboard and file dialog calls are recorded or faked; its inline beeps are renamed with them, so the other
// translation units' copies of those inline functions stay as they are.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "TargetVersion.h"
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

INT_PTR WINAPI DialogsDialogBoxIndirectParam(HINSTANCE instance, LPCDLGTEMPLATEW dialog, HWND parent, DLGPROC proc, LPARAM param);
BOOL WINAPI DialogsEndDialog(HWND hwnd, INT_PTR result);
HIMAGELIST WINAPI DialogsImageListCreate(int cx, int cy, UINT flags, int initial, int grow);
BOOL WINAPI DialogsImageListDestroy(HIMAGELIST himl);
DWORD_PTR WINAPI DialogsGetFileInfo(LPCWSTR path, DWORD attributes, SHFILEINFOW* info, UINT size, UINT flags);
BOOL WINAPI DialogsMessageBeep(UINT type);
BOOL WINAPI DialogsSetWindowText(HWND hwnd, LPCWSTR text);
HRESULT WINAPI DialogsParseDisplayName(PCWSTR name, IBindCtx* context, PIDLIST_ABSOLUTE* pidl, SFGAOF query, SFGAOF* attributes);
HRESULT WINAPI DialogsOpenFolderAndSelectItems(PCIDLIST_ABSOLUTE folder, UINT count, PCUITEMID_CHILD_ARRAY items, DWORD flags);
void WINAPI DialogsILFree(PIDLIST_RELATIVE pidl);
BOOL WINAPI DialogsShellExecuteEx(SHELLEXECUTEINFOW* info);
DWORD WINAPI DialogsSearchPath(LPCWSTR path, LPCWSTR file, LPCWSTR extension, DWORD capacity, LPWSTR buffer, LPWSTR* part);
HINSTANCE WINAPI DialogsShellExecute(HWND hwnd, LPCWSTR operation, LPCWSTR file, LPCWSTR parameters, LPCWSTR directory, INT show);
HRESULT WINAPI DialogsCoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID* object);
HRESULT WINAPI DialogsCreateItemFromParsingName(PCWSTR path, IBindCtx* context, REFIID iid, void** item);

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
#define MessageBeep DialogsMessageBeep
#define SetWindowTextW DialogsSetWindowText
#define SimpleBeep DialogsSimpleBeep
#define AttentionBeep DialogsAttentionBeep
#define SelectionModeBeep DialogsSelectionModeBeep
#define SHParseDisplayName DialogsParseDisplayName
#define SHOpenFolderAndSelectItems DialogsOpenFolderAndSelectItems
#define ILFree DialogsILFree
#define ShellExecuteW DialogsShellExecute
#define ShellExecuteExW DialogsShellExecuteEx
#define SearchPathW DialogsSearchPath
#define CoCreateInstance DialogsCoCreateInstance
#define SHCreateItemFromParsingName DialogsCreateItemFromParsingName
#define SetClipboardText DialogsSetClipboardText
#define DiagLog DialogsDiagLog
#define Path_QueryAttributesPath DialogsQueryAttributes
#define Path_IsDirectoryWritablePath DialogsIsDirectoryWritable
#define Path_GetKnownFolderText DialogsGetKnownFolder
#define Path_BrowseDirectoryText DialogsBrowseDirectory
#define Path_GetModuleFilePathText DialogsModuleFilePath
#define MRU_Count DialogsMRUCount
#define MRU_Enum DialogsMRUEnum
#define DirList_Init DialogsDirListInit
#define DirList_Fill DialogsDirListFill
#define DirList_StartIconThread DialogsDirListStartIconThread
#define DirList_GetItem DialogsDirListGetItem
