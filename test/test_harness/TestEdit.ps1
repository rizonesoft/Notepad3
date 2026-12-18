param(
    [string]$EditSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$EditSource) { $EditSource = Join-Path $root 'src\Edit.cpp' }
$EditSource = (Resolve-Path -LiteralPath $EditSource).Path
$options = '/std:c++20 /EHs'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-edit-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $EditSource -Raw
    $sortLine = [regex]::Match($source, '(?ms)^struct SORTLINE \{.*?^\};')
    if (!$sortLine.Success) { throw 'Missing SORTLINE' }
    $sortOrder = [regex]::Match($source, '(?ms)^enum SortOrderMask \{.*?^\};')
    if (!$sortOrder.Success) { throw 'Missing SortOrderMask' }
    $autoCWordLen = [regex]::Match($source, '(?m)^constexpr int _MAX_AUTOC_WORD_LEN .*$')
    if (!$autoCWordLen.Success) { throw 'Missing _MAX_AUTOC_WORD_LEN' }
    $strCmp = [regex]::Match($source, '(?m)^using FNSTRCMP = .*$')
    if (!$strCmp.Success) { throw 'Missing FNSTRCMP' }
    $functions = foreach ($name in @('EditGetBookmarkList', 'EditReplaceSelection', 'EditDetectEOLMode', '_BumpUInt', '_ParseUInt32', '_ModifyDec', '_ModifyHex', '_ModifyBin', 'CmpStd', 'CmpStdI', 'CmpLexicographical', 'CmpStdLogical', '_SortLines', '_wcscmp_s', '_CmpLinguistic', '_CmpOrdinalI', '_CmpLinguisticI', '_JoinSortedLines', '_IsBlankSortLine', '_InsertAutoCWord', '_ReplaceCCharsInUndo', '_EditCChars', 'EditEscapeCChars', 'EditUnescapeCChars', 'EditUpdateTimestamps')) {
        $start = [regex]::Match($source, "(?m)^(?:static\s+)?(?:unsigned int|void|bool|int|char\*|std::wstring)\s+$name\(")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $selection = Join-Path $temp ('EditSelection' + [IO.Path]::GetExtension($EditSource))
    $selectionSource = @(
        '#include "TestEditSupport.h"', '#include <algorithm>', '#include <random>',
        $sortLine.Value,
        $sortOrder.Value,
        $autoCWordLen.Value,
        $strCmp.Value,
        'static constexpr UINT Encoding_SciCP = CP_UTF8;',
        'static size_t StringCchLenA(LPCSTR s, size_t n) { return s ? strnlen_s(s, n ? n : STRSAFE_MAX_CCH) : 0; }',
        'static LPVOID AllocMem(size_t size, DWORD flags) { return HeapAlloc(GetProcessHeap(), flags, size); }',
        'static void StrTrimUTF8(LPSTR text, LPCSTR chars) { size_t length = strlen(text); while (length && strchr(chars, text[length - 1])) { text[--length] = 0; } }',
        'GLOBALS_T Globals = {}; SETTINGS2_T Settings2{};',
        'void TestInitTimestamp(void) { Globals.hwndEdit = (HWND)1; StringCchCopyW(Settings2.TimeStampRegEx, COUNTOF(Settings2.TimeStampRegEx), L"timestamp-regular-expression"); }',
        'static void _GetCurrentTimeStamp(LPWSTR text, size_t size, bool) { StringCchCopyW(text, size, L"timestamp-replacement-value"); }',
        'bool EditReplaceAllInSelection(HWND hwnd, LPEDITFINDREPLACE data, bool show) { return data->fuFlags ? TestTimestampReplacement(hwnd, data->chFindPattern.c_str(), data->chReplaceTemplate.c_str(), data->fuFlags, true, show) : TestCReplacement(data->chFindPattern.c_str(), data->chReplaceTemplate.c_str()); }',
        'bool EditReplaceAll(HWND hwnd, LPEDITFINDREPLACE data, bool show) { return TestTimestampReplacement(hwnd, data->chFindPattern.c_str(), data->chReplaceTemplate.c_str(), data->fuFlags, false, show); }',
        ($functions -join "`n"),
        'bool TestModifyDec(const char* s, bool inc, char* out, size_t size) { return _ModifyDec(s, inc, out, size); }',
        'bool TestModifyHex(const char* s, bool inc, char* out, size_t size) { return _ModifyHex(s, inc, out, size); }',
        'bool TestModifyBin(const char* s, bool inc, char* out, size_t size) { return _ModifyBin(s, inc, out, size); }',
        'int TestLogicalCompare(wchar_t* a, wchar_t* ka, wchar_t* b, wchar_t* kb, bool reverse) { SORTLINE x = { a, ka }, y = { b, kb }; return reverse ? CmpStdLogical(&y, &x) : CmpStdLogical(&x, &y); }',
        'std::string TestJoinSortedLines(const char* const* lines, int count, int mode) { static const int modes[] = { 0, SORT_REMZEROLEN, SORT_REMDUP, SORT_UNIQUNIQ, SORT_UNITEDUP }; std::vector<SORTLINE> sorted(static_cast<size_t>(count)); std::vector<std::wstring> keys(static_cast<size_t>(count)); int zeroLen = 0; for (int i = 0; i < count; ++i) { if (lines[i]) { keys[i].resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, lines[i], -1, nullptr, 0))); MultiByteToWideChar(CP_UTF8, 0, lines[i], -1, keys[i].data(), static_cast<int>(keys[i].size())); sorted[i].pwszLine = sorted[i].pwszSortEntry = keys[i].data(); sorted[i].pszLine = const_cast<char*>(lines[i]); } zeroLen += lines[i] ? 0 : 1; } char* const result = _JoinSortedLines(sorted.data(), count, SORT_ASCENDING | modes[mode], zeroLen, "\r\n"); if (!result) { abort(); } std::string text(result); HeapFree(GetProcessHeap(), 0, result); return text; }',
        'bool TestIsBlankSortLine(const char* s) { return _IsBlankSortLine(s); }',
        'bool TestInsertAutoCWord(std::vector<std::string>& words, const char* word, size_t length) { return _InsertAutoCWord(words, word, length); }',
        'void TestSortLines(wchar_t** lines, const int* keyOffsets, int count, int mode, bool descending) { static const int modes[] = { 0, SORT_NOCASE, SORT_LOGICAL, SORT_LEXICOGRAPH }; int const flags = (mode == TEST_SORT_SHUFFLE) ? SORT_SHUFFLE : (modes[mode] | (descending ? SORT_DESCENDING : SORT_ASCENDING)); SORTLINE sorted[16] = {}; if (count > (int)COUNTOF(sorted)) abort(); for (int i = 0; i < count; ++i) { sorted[i].pwszLine = lines[i]; sorted[i].pwszSortEntry = (lines[i] && keyOffsets) ? lines[i] + keyOffsets[i] : lines[i]; } _SortLines(sorted, count, flags); for (int i = 0; i < count; ++i) { lines[i] = sorted[i].pwszLine; } }'
    )
    Set-Content -LiteralPath $selection -Value $selectionSource -Encoding utf8
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $flags = "/nologo /utf-8 /O2 /MT /W4 /WX /DNDEBUG /DUNICODE /D_UNICODE /I`"$PSScriptRoot`" /I`"$root\src`" /I`"$root\scintilla\include`""
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options `"$selection`" /Fo:Edit.obj && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestEdit.cpp`" Edit.obj shlwapi.lib /Fe:TestEdit.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Edit test build failed' }
    & (Join-Path $temp 'TestEdit.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Edit tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
