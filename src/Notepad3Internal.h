// encoding: UTF-8
// Notepad3.cpp's TinyExpr formatting, elevation state, startup arguments, instance lookup and file URL tooltips, with
// external linkage for the unit tests.
#pragma once

#include "TypeDefs.h"
#include "Notepad3.h"
#include <optional>
#include <string>

// TinyExpr++ output mode (process-local, cycled by double-click on STATUS_TINYEXPR)
enum TE_OUT_MODE_T {
    TE_OUT_DEC = 0,
    TE_OUT_HEX = 1,
    TE_OUT_BIN = 2,
    TE_OUT_MODE_COUNT = 3,
};

extern TE_OUT_MODE_T s_iTinyExprOutMode;
void TinyExprToStringA(LPSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical);
void TinyExprToString(LPWSTR pszDest, size_t cchDest, const double dExprEval, const bool bIsLogical);

extern bool s_bIsProcessElevated;

// The startup arguments: the file, the files of a multi-file command line and their offset in it, the snapshot of an
// elevated relaunch, and what a single-file instance hands over.
#define FILE_LIST_SIZE 32
extern std::wstring s_argFilePath;
extern std::wstring s_fileList[FILE_LIST_SIZE];
extern int s_cFileList;
extern int s_cchiFileList;
extern std::wstring s_relaunchElevatedFile;
extern bool s_IsThisAnElevatedRelaunch;
extern bool s_flagLexerSpecified;
extern std::optional<std::wstring> s_schemeArg;
extern WCHAR s_wchTitleExcerpt[MIDSZ_BUFFER];
extern FILE_WATCHING_MODE s_flagChangeNotify;
extern bool s_flagQuietCreate;
extern int s_iInitialLexer;

DWORD _PrepareStartupArgument(LPCWSTR text);
void _PrepareElevatedStartupPath(LPCWSTR text);
void ParseCmdLnOption(LPWSTR lp1, LPWSTR lp2, const size_t len);
bool _InitializeStartupDirectories();
void _ReportEarlyStartupError(DWORD error);
LPnp3params _AllocateStartupParams(size_t size, bool report);
void _SendStartupParams(HWND hwnd, LPCWSTR filePath, bool report);
LPnp3params _CopyStartupParams(PCOPYDATASTRUCT pcds);

// The main window class, and the other instance whose window holds a file.
extern WCHAR s_wchWndClass[64];
enum class InstanceLookupResult { NotFound, Found, Failed };
InstanceLookupResult FindOtherInstance(HWND* phwnd, LPCWSTR path);

bool _IsFileUrlForTooltip(const char* url, DocPos length);
DWORD _PrepareFileUrlTooltip(const char* url, DocPos length, std::wstring& output);
