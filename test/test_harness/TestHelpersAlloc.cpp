#include <cstdlib>
#include <string>

#include "Helpers.h"
#include "PathLib.h"
DWORD InfoBoxLastError(LPCWSTR message, DWORD error);
PATHS_T Paths{};
bool TestSetCurrentFile(LPCWSTR text)
{
    Paths.CurrentFile = text ? text : L"";
    return true;
}
bool TestSetWorkingDirectory(LPCWSTR text)
{
    Paths.WorkingDirectory = text;
    return true;
}

DWORD GetWindowsBuildNumber(LPDWORD, LPDWORD) { std::abort(); }

#include "ResolveSelectionForOpen.inc"

// Fixture copies abort on truncation: a short buffer is a harness error, not a production result.
static void CopyOut(WCHAR* output, size_t capacity, const std::wstring& text)
{
    if (FAILED(StringCchCopyW(output, capacity, text.c_str()))) {
        std::abort();
    }
}

bool TestHyperlinkPathPreparation(LPCWSTR szUnEscW, bool* prepared)
{
    *prepared = false;
#include "HyperlinkPathPreparation.inc"
    *prepared = true;
    return true;
}

bool TestResolveSelectionForOpen(WCHAR* output, size_t capacity, int* line, bool* isDir)
{
    std::wstring path;
    if (!_ResolveSelectionForOpen(path, line, isDir)) {
        return false;
    }
    CopyOut(output, capacity, path);
    return true;
}

bool TestResolveSelectionToPath(LPCWSTR token, WCHAR* output, size_t capacity, bool* isDir)
{
    // A stale value shows that production clears its output on every path.
    std::wstring path(L"stale-output");
    SelectionPathKind const kind = ResolveSelectionToPath(token, path);
    if (isDir) {
        *isDir = (kind == SelectionPathKind::Directory);
    }
    CopyOut(output, capacity, path);
    return kind != SelectionPathKind::None;
}

bool TestExtractSelection(WCHAR* output, size_t capacity)
{
    std::wstring token;
    bool const ok = ExtractSelectionOrTokenAtCaret(token);
    return SUCCEEDED(StringCchCopyW(output, capacity, token.c_str())) && ok;
}

bool TestDirectoryView(LPCWSTR path, LPCWSTR expected)
{
    return Path_DirectoryViewText(path) == std::wstring_view(expected);
}

bool TestRemoveFileSpec(WCHAR* path, size_t capacity)
{
    std::wstring const directory(Path_DirectoryViewText(path));
    CopyOut(path, capacity, directory);
    return !directory.empty();
}

bool TestCanonicalizeEx(WCHAR* path, size_t capacity, LPCWSTR base)
{
    std::wstring text(path);
    if (Path_CanonicalizeText(text, base) != ERROR_SUCCESS) {
        return false;
    }
    CopyOut(path, capacity, text);
    return true;
}

int TestComparePaths(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    return Path_StrgComparePathText(first, second, base, normalize, false);
}

bool TestCanonicalizeWithDocAnchor(WCHAR* path, size_t capacity)
{
    std::wstring text(path);
    if (!Path_CanonicalizeWithDocAnchorText(text)) {
        return false;
    }
    CopyOut(path, capacity, text);
    return true;
}
