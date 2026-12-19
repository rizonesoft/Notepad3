// Forced include of src\Config\Config.cpp: its file creation and attribute queries reach the disk only inside the
// suite's temporary directory, and the shell's recent documents are recorded instead of changed.
#include "TargetVersion.h"
#include <windows.h>
#include <shlobj.h>

void WINAPI ConfigTestAddToRecentDocs(UINT flags, LPCVOID path);

#define SHAddToRecentDocs ConfigTestAddToRecentDocs
#define Path_QueryAttributesPath ConfigTestQueryAttributes
#define Path_CreateDirectoryExPath ConfigTestCreateDirectory
#define Path_CreateFilePath ConfigTestCreateFile
