// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* PathLib.h                                                                   *
*   Definition for dynamic wide char Long Path handling                       *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

// PathLib.h and PathLib.cpp include no Notepad3 header: MiniPath compiles them as well.
#include "TargetVersion.h"
#include <windows.h>
#include <shtypes.h>

#include <string>
#include <string_view>
#include <vector>
// Return Win32 errors and leave input unchanged on failure; string allocation can throw.
[[nodiscard]] DWORD Path_ExpandCommandLine(std::wstring& command);
[[nodiscard]] DWORD Path_ExpandToolSetting(std::wstring& command);
[[nodiscard]] DWORD Path_ExpandEnvironment(std::wstring& text);
// Resolves folder tokens, strips quotes and expands variables; false and path unchanged on failure.
[[nodiscard]] bool Path_ExpandEnvStringsText(std::wstring& path);
// Compares without normalizing, as the form below does with normalize false; allocation-free.
int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second);
// With normalize, compares the paths as Path_NormalizeText leaves them; 0 also when Path_IsSameFileText.
int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize, bool resolveUNC);
// Equal text, or two names of one existing file (hard link, short name, mapped drive and its UNC path).
bool Path_IsSameFileText(LPCWSTR first, LPCWSTR second);
// Path transforms return a Win32 error and leave their output unchanged on failure; base must remain valid
// during the call. Path_NormalizeText is best-effort: a failed step logs and continues. With realPath,
// resolveUNC also resolves drive-letter paths to their final (UNC) form.
[[nodiscard]] DWORD Path_CanonicalizeText(std::wstring& path, LPCWSTR base);
void Path_NormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative, bool resolveUNC);
[[nodiscard]] DWORD Path_AbsoluteFromAppText(std::wstring& path, bool expand);
[[nodiscard]] DWORD Path_RelativeToAppText(std::wstring& path, bool sourceIsFile, bool unexpandEnv, bool unexpandMyDocs);
// Steps of Path_RelativeToAppText, exported for tests.
bool Path_IsPrefixText(LPCWSTR prefix, LPCWSTR path);
struct RelativePathResult {
    DWORD error;
    bool relative;
};
// recv gets the relative path (relative true) or, for different roots, the target (relative false);
// on an error recv is unchanged and relative false.
[[nodiscard]] RelativePathResult Path_RelativePathToText(std::wstring& recv, LPCWSTR from, DWORD attr_from, LPCWSTR to, DWORD attr_to);
// For each known variable whose value starts path up to a separator (or equals it), replaces that value with %VAR%.
void Path_UnExpandEnvStringsText(std::wstring& path);
// An out-of-memory lookup reports ERROR_OUTOFMEMORY.
[[nodiscard]] DWORD Path_GetKnownFolderText(REFKNOWNFOLDERID folder, std::wstring& output);
bool Path_IsDirectoryWritablePath(LPCWSTR path);
// Shares the module cache; leaves output unchanged on initialization failure. Copying can throw.
[[nodiscard]] bool Path_GetModuleFilePathText(std::wstring& output);
// Shares the application-directory cache; leaves output unchanged on initialization failure. Copying can throw.
[[nodiscard]] bool Path_GetAppDirectoryText(std::wstring& output);
// Shares the current-directory cache; leaves output unchanged on initialization failure. Copying can throw.
[[nodiscard]] bool Path_GetCurrentDirectoryText(std::wstring& output);
// Empties the module, application-directory and current-directory caches; they refill on next use.
void Path_ReleaseCaches();
[[nodiscard]] bool Path_CreateFavLnkPath(LPCWSTR linkName, LPCWSTR target, LPCWSTR directory);
[[nodiscard]] DWORD Path_BrowseDirectoryText(HWND owner, LPCWSTR title, std::wstring& directory);
// Joins with a backslash where needed and canonicalizes, like std::filesystem's operator/: a fully qualified
// more (drive root, UNC, \\?\) replaces path, a root-relative more (\x) takes path's root, and a drive-relative
// more (D:x) replaces path unless path is on that drive.
void Path_AppendText(std::wstring& path, std::wstring_view more);
// Replaces the extension with ext, adding the dot when missing; an empty ext removes it. Assignment can throw.
void Path_RenameExtensionText(std::wstring& path, std::wstring_view ext);
// Appends the names of the files (not directories) in directory; ERROR_SUCCESS after the last entry,
// otherwise the error that ended the listing, keeping the names listed before it.
[[nodiscard]] DWORD Path_ListFilesText(LPCWSTR directory, std::vector<std::wstring>& names);
// S_OK: created; HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS): directory already exists (FAILED() is true - compare explicitly);
// any other value: failure (a conflicting file yields HRESULT_FROM_WIN32(ERROR_FILE_EXISTS))
[[nodiscard]] HRESULT Path_CreateDirectoryExPath(LPCWSTR path);
[[nodiscard]] bool Path_DeleteFilePath(LPCWSTR path);
// Prefix only the replaced (destination) path for long-path support.
[[nodiscard]] bool Path_ReplaceFilePath(LPCWSTR replaced, LPCWSTR replacement);
[[nodiscard]] bool Path_MoveFileExPath(LPCWSTR source, LPCWSTR destination, DWORD flags);
// Prefixes both paths for long-path support; GetLastError reports a failure.
[[nodiscard]] bool Path_CopyFilePath(LPCWSTR source, LPCWSTR destination, bool failIfExists);
[[nodiscard]] bool Path_GetFileAttributesExPath(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID info);
[[nodiscard]] DWORD Path_GetFileAttributesPath(LPCWSTR path);
// ERROR_SUCCESS also for a missing path (ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND), which sets
// dwFileAttributes to INVALID_FILE_ATTRIBUTES; any other Win32 error means the query failed.
[[nodiscard]] DWORD Path_QueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);
[[nodiscard]] bool Path_SetFileAttributesPath(LPCWSTR path, DWORD attributes);
[[nodiscard]] HANDLE Path_CreateFilePath(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                           DWORD creation, DWORD flagsAndAttributes, HANDLE templateFile);
bool Path_IsValidUNCPath(std::wstring_view path);
// True unless fully qualified: drive-relative (C:x) and root-relative (\x) paths are relative.
bool Path_IsRelativePath(LPCWSTR path);
// Uses the legacy startup drive-root predicate, not general Windows path validation.
bool Path_IsRootRelativePath(LPCWSTR path);
LPCWSTR Path_FindFileNamePath(LPCWSTR path);
LPCWSTR Path_FindExtensionPath(LPCWSTR path);
// Views are invalidated by mutation or release of their source and may not be NUL-terminated.
std::wstring_view Path_DirectoryViewText(LPCWSTR path);
// The path's root; empty when the path has none.
std::wstring_view Path_RootViewText(std::wstring_view path);
// Quotes source when it contains a space or force is set, unless it starts with a quote; not command-line
// escaping. A quoted source loses its trailing backslashes, which would escape the closing quote
// (a root becomes "X:\." or "\."). Source must not refer to output; allocation can throw.
void Path_AppendQuotedSpaces(std::wstring& output, std::wstring_view source, bool force);
// Path without its leading and trailing spaces and quotes.
std::wstring_view Path_UnQuoteSpacesView(std::wstring_view path);
// Abbreviates in the middle to fit, keeping surrogate pairs whole; replacement stands for an empty path.
void Path_GetDisplayNamePath(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR replacement, bool stripPath);
// Unvalidated links are left unchanged.
[[nodiscard]] bool Path_ResolveShortcutText(std::wstring& path);
// Replaces path with its long form; on failure, path may have gained the long-path prefix.
[[nodiscard]] DWORD Path_GetLongPathNameText(std::wstring& path);
// Writes the canonicalized target of link (unchanged on failure); a null target only validates the link.
[[nodiscard]] bool Path_GetLnkPathText(LPCWSTR link, std::wstring* target);

#define PTHAPI __stdcall

// PATHCCH_MAX_CCH: (0x7FFF + 1 for NULL terminator)
inline constexpr int PATHLONG_MAX_CCH = 0x8000;

// ----------------------------------------------------------------------------
inline size_t max_sz(const size_t x, const size_t y) { return (x < y) ? y : x; }
// ----------------------------------------------------------------------------

inline bool IsReadOnly(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && (dwFileAttr & FILE_ATTRIBUTE_READONLY));
}

inline bool IsExistingFile(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && !(dwFileAttr & FILE_ATTRIBUTE_DIRECTORY));
}

inline bool IsExistingDirectory(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && (dwFileAttr & FILE_ATTRIBUTE_DIRECTORY));
}

// ----------------------------------------------------------------------------

[[nodiscard]] bool PTHAPI Path_CreateDeskLnk(LPCWSTR pszDocumentPath, LPCWSTR pszDescription);


// ============================================================================
// ============================================================================

