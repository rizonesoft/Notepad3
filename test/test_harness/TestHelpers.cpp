#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <shlwapi.h>
#include <wininet.h>
#include <process.h>
#include <new>
#include <stdexcept>
#include "Helpers.h"
#include "PathLib.h"

GLOBALS_T Globals;
bool TestSetCurrentFile(LPCWSTR text);
bool TestSetWorkingDirectory(LPCWSTR text);
HANDLE g_hndlScintilla = nullptr;
#if defined(BACKGROUND_WORKER)
int TestBackgroundWorker(void);
#endif
bool TestExtractSelection(WCHAR* output, size_t capacity);
bool TestResolveSelectionForOpen(WCHAR* output, size_t capacity, int* line, bool* isDir);
bool TestResolveSelectionToPath(LPCWSTR token, WCHAR* output, size_t capacity, bool* isDir);
#define ResolveSelectionToPath(token, output, isDir) TestResolveSelectionToPath((token), (output), ARRAYSIZE(output), (isDir))
bool TestDirectoryView(LPCWSTR path, LPCWSTR expected);
bool TestRemoveFileSpec(WCHAR* path, size_t capacity);
bool TestCanonicalizeEx(WCHAR* path, size_t capacity, LPCWSTR base);
int TestComparePaths(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize);
bool TestHyperlinkPathPreparation(LPCWSTR path, bool* prepared);
bool TestCanonicalizeWithDocAnchor(WCHAR* path, size_t capacity);
#define Path_CanonicalizeWithDocAnchor(path) TestCanonicalizeWithDocAnchor((path), ARRAYSIZE(path))

#define UNEXPECTED() do { fprintf(stderr, "Unexpected application stub: %s\n", __func__); abort(); } while (0)
void WINAPI TestOutputDebugStringW(LPCWSTR message) { (void)message; UNEXPECTED(); }
static int reportedErrors;
static DWORD reportedError;
static DWORD queryError;
DWORD TestQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (queryError) { *data = {}; return queryError; }
    return Path_QueryAttributesPath(path, data);
}
DWORD InfoBoxLastError(LPCWSTR message, DWORD error)
{
    if (!message || (wcscmp(message, L"ResolveSelectionToPath") != 0 &&
                     wcscmp(message, L"Path_CanonicalizeWithDocAnchor") != 0 &&
                     wcscmp(message, L"Hyperlink") != 0 &&
                     wcscmp(message, L"ExtractSelectionOrTokenAtCaret") != 0)) UNEXPECTED();
    ++reportedErrors;
    reportedError = error;
    return error;
}
static const char* document;
static DocPos documentLength;
static DocPos selectionStart;
static DocPos selectionEnd;
static DocPos caret;
static bool failRange;
static int failConversionCall;
static int conversionCalls;
int WINAPI TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength,
                                   LPWSTR output, int outputLength)
{
    if (++conversionCalls == failConversionCall) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return 0;
    }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}
extern "C" LRESULT WINAPI Scintilla_DirectFunction(HANDLE handle, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)handle;
    switch (message) {
    case SCI_GETSELECTIONEMPTY: return selectionStart == selectionEnd;
    case SCI_GETSELECTIONSTART: return selectionStart;
    case SCI_GETSELECTIONEND: return selectionEnd;
    case SCI_GETCURRENTPOS: return caret;
    case SCI_LINEFROMPOSITION: return 0;
    case SCI_POSITIONFROMLINE: return 0;
    case SCI_GETLINEENDPOSITION: return documentLength;
    case SCI_GETCHARAT:
        if ((DocPos)wparam >= 0 && (DocPos)wparam < documentLength) return (unsigned char)document[wparam];
        UNEXPECTED();
    case SCI_GETRANGEPOINTER:
        if (failRange) return 0;
        if ((DocPos)wparam >= 0 && lparam >= 0 && (DocPos)wparam + lparam <= documentLength)
            return (LRESULT)(document + wparam);
        UNEXPECTED();
    default: UNEXPECTED();
    }
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

// FatalTerminateHandler runs in a child process; its last message selects the exit code.
static LPCWSTR fatalText;
static bool recoveryOffered;
int WINAPI TestMessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, UINT type)
{
    fatalText = (wcscmp(caption, L"Notepad3") == 0 && (type & MB_ICONERROR)) ? text : nullptr;
    if ((type & MB_TYPEMASK) == MB_YESNO) {
        recoveryOffered = fatalText && wcsstr(fatalText, L"Write a recovery copy");
        return IDYES;
    }
    return IDOK;
}
VOID WINAPI TestRaiseFailFastException(PEXCEPTION_RECORD, PCONTEXT, DWORD)
{
    UINT code = 1;
    if (fatalText && recoveryOffered && wcsstr(fatalText, L"The recovery copy is:\nC:\\Recovery\\file.txt")) { code = 44; }
    else if (fatalText && recoveryOffered && wcsstr(fatalText, L"recovery copy failed (error 5)")) { code = 45; }
    else if (fatalText && !recoveryOffered && wcsstr(fatalText, L"out of memory") && wcsstr(fatalText, L"autosave")) { code = 42; }
    else if (fatalText && !recoveryOffered && wcsstr(fatalText, L"internal error")) { code = 43; }
    ExitProcess(code);
}
// Answers like Notepad3's main window: whether changes are unsaved, and the write result.
static bool recoveryUnsaved;
static DWORD recoveryWriteError;
static LRESULT CALLBACK RecoveryWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message != WM_APP) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (wParam == FATAL_RECOVERY_WRITE) {
        StringCchCopyW(reinterpret_cast<LPWSTR>(lParam), FATAL_RECOVERY_PATH_CCH, L"C:\\Recovery\\file.txt");
        return recoveryWriteError;
    }
    return recoveryUnsaved;
}
static void CreateRecoveryWindow(bool unsaved, DWORD writeError)
{
    recoveryUnsaved = unsaved;
    recoveryWriteError = writeError;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = RecoveryWndProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"TestFatalRecovery";
    RegisterClassW(&wc);
    FatalRecovery_SetWindow(CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL), WM_APP);
}
// Conditional, so the optimizer cannot treat the code after a call as unreachable.
static void ThrowOutOfMemory() { if (GetCurrentProcessId()) { throw std::bad_alloc(); } }
static void ThrowLengthError() { if (GetCurrentProcessId()) { throw std::length_error("fatal"); } }
static void CallNoexcept(void (*call)()) noexcept { call(); }
static unsigned int WINAPI FatalWorker(LPVOID) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    CallNoexcept(ThrowOutOfMemory);
    return 0;
}
static int RunFatalMode(LPCWSTR mode)
{
    if (wcscmp(mode, L"recovered") == 0) { CreateRecoveryWindow(true, ERROR_SUCCESS); mode = L"oom"; }
    if (wcscmp(mode, L"recovery-failed") == 0) { CreateRecoveryWindow(true, ERROR_ACCESS_DENIED); mode = L"oom"; }
    if (wcscmp(mode, L"saved") == 0) { CreateRecoveryWindow(false, ERROR_SUCCESS); mode = L"oom"; }
    if (wcscmp(mode, L"recovered-thread") == 0) {
        // The worker's handler sends to this thread's window, so this thread keeps pumping.
        CreateRecoveryWindow(true, ERROR_SUCCESS);
        HANDLE const thread = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, FatalWorker, NULL, 0, NULL));
        MSG msg;
        while (thread && GetMessageW(&msg, NULL, 0, 0)) { DispatchMessageW(&msg); }
        return 2;
    }
    if (wcscmp(mode, L"thread") == 0) {
        HANDLE const thread = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, FatalWorker, NULL, 0, NULL));
        if (thread) { WaitForSingleObject(thread, INFINITE); }
        return 2;
    }
    std::set_terminate(FatalTerminateHandler);
    if (wcscmp(mode, L"oom") == 0) { CallNoexcept(ThrowOutOfMemory); }
    if (wcscmp(mode, L"length") == 0) { CallNoexcept(ThrowLengthError); }
    if (wcscmp(mode, L"direct") == 0) { std::terminate(); }
    return 3;
}
static DWORD RunFatalChild(LPCWSTR mode)
{
    WCHAR module[MAX_PATH];
    WCHAR command[MAX_PATH + 32];
    if (!GetModuleFileNameW(NULL, module, ARRAYSIZE(module)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" --fatal %s", module, mode))) {
        return 0;
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(module, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) { return 0; }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}
#define SET_PATH(buffer, text) CHECK(SUCCEEDED(StringCchCopyW((buffer), ARRAYSIZE(buffer), (text))))
static WCHAR resolved[PATHLONG_MAX_CCH];
static WCHAR fallback[PATHLONG_MAX_CCH];

#if defined(BACKGROUND_WORKER)
static volatile LONG failThreadWait;
struct TestFastFailure { unsigned int code; };

DWORD WINAPI TestWaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
    if (InterlockedExchange(&failThreadWait, 0)) {
        SetLastError(ERROR_INVALID_HANDLE);
        return WAIT_FAILED;
    }
    return WaitForSingleObject(handle, milliseconds);
}

extern "C" __declspec(noreturn) void TestFastFail(unsigned int code)
{
    throw TestFastFailure{ code };
}

bool TestWaitFailure(void (*cancel)(void*), void* worker)
{
    InterlockedExchange(&failThreadWait, 1);
    try {
        cancel(worker);
        return false;
    }
    catch (const TestFastFailure& failure) {
        return failure.code == FAST_FAIL_FATAL_APP_EXIT;
    }
}
#endif

static void CheckExtraction(const char* input, DocPos length, DocPos start, DocPos end,
                            DocPos pos, LPCWSTR expected)
{
    document = input;
    documentLength = length;
    selectionStart = start;
    selectionEnd = end;
    caret = pos;
    WCHAR token[256];
    CHECK(TestExtractSelection(token, ARRAYSIZE(token)));
    CHECK(wcscmp(token, expected) == 0);
}

// AddressSanitizer serves HeapAlloc itself, so HeapWalk sees no block; it reports a double free on its own.
#ifdef __SANITIZE_ADDRESS__
static constexpr int walkedBlock = 0;
#else
static constexpr int walkedBlock = 1;
#endif

static int LiveHeapBlocks(HANDLE heap)
{
    int count = 0;
    PROCESS_HEAP_ENTRY entry = {};
    while (HeapWalk(heap, &entry)) {
        if (entry.wFlags & PROCESS_HEAP_ENTRY_BUSY) { ++count; }
    }
    return count;
}

static bool UseHeapMemPtr(bool leaveEarly)
{
    HeapMemPtr<char[]> const buffer(static_cast<char*>(AllocMem(16, HEAP_ZERO_MEMORY)));
    if (!buffer || leaveEarly) { return false; }
    buffer[0] = 'x';
    return true;
}

static void TestHeapMemPtr(void)
{
    HANDLE const processHeap = Globals.hndlProcessHeap;
    HANDLE const heap = HeapCreate(0, 0, 0);
    CHECK(heap != NULL);
    if (!heap) { return; }
    Globals.hndlProcessHeap = heap;
    int const before = LiveHeapBlocks(heap);
    CHECK(UseHeapMemPtr(false) && LiveHeapBlocks(heap) == before);
    CHECK(!UseHeapMemPtr(true) && LiveHeapBlocks(heap) == before);
    HeapMemPtr<char[]> buffer(static_cast<char*>(AllocMem(16, HEAP_ZERO_MEMORY)));
    char* const released = buffer.release();
    CHECK(released && !buffer && LiveHeapBlocks(heap) == before + walkedBlock);
    CHECK(FreeMem(released) && LiveHeapBlocks(heap) == before);
    Globals.hndlProcessHeap = processHeap;
    HeapDestroy(heap);
}

// Copies value as GetWindowTextW does: truncated to the capacity, returning the copied length.
static int CopyTruncated(LPCWSTR value, LPWSTR buffer, int capacity)
{
    int const length = std::min<int>(static_cast<int>(wcslen(value)), capacity - 1);
    wmemcpy(buffer, value, static_cast<size_t>(length));
    buffer[length] = L'\0';
    return length;
}

// Copies value as GetFullPathNameW does: the length, or the required capacity when the buffer is too small.
static DWORD CopyRequiredSize(LPCWSTR value, LPWSTR buffer, DWORD capacity)
{
    auto const length = static_cast<DWORD>(wcslen(value));
    if (capacity <= length) { return length + 1; }
    wmemcpy(buffer, value, length + 1);
    return length;
}

static void TestWin32Buffer(void)
{
    std::wstring text = L"unchanged";
    int calls = 0;
    std::wstring value = L"C:\\dir";
    auto const requiredSize = [&](LPWSTR buffer, DWORD capacity) {
        ++calls;
        return CopyRequiredSize(value.c_str(), buffer, capacity);
    };
    CHECK(ReadRequiredSizeText(text, 0, requiredSize) == ERROR_SUCCESS && text == L"C:\\dir" && calls == 2);
    calls = 0;
    CHECK(ReadRequiredSizeText(text, 7, requiredSize) == ERROR_SUCCESS && text == L"C:\\dir" && calls == 1);
    calls = 0;
    auto const growing = [&](LPWSTR buffer, DWORD capacity) {
        if (++calls == 2) { value = L"C:\\dir\\grown"; }
        return CopyRequiredSize(value.c_str(), buffer, capacity);
    };
    CHECK(ReadRequiredSizeText(text, 0, growing) == ERROR_SUCCESS && text == L"C:\\dir\\grown" && calls == 3);
    text = L"unchanged";
    CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR, DWORD) -> DWORD { SetLastError(ERROR_FILE_NOT_FOUND); return 0; })
        == ERROR_FILE_NOT_FOUND && text == L"unchanged");
    CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR, DWORD) -> DWORD { return 0; }) == ERROR_INVALID_DATA && text == L"unchanged");
    calls = 0;
    CHECK(ReadRequiredSizeText(text, MAX_PATH, [&calls](LPWSTR, DWORD capacity) { ++calls; return capacity + 1; })
        == ERROR_INSUFFICIENT_BUFFER && calls == 3 && text == L"unchanged");
    CHECK(ReadRequiredSizeText(text, MAX_PATH, [](LPWSTR buffer, DWORD) -> DWORD { wmemcpy(buffer, L"a\0b", 4); return 3; })
        == ERROR_INVALID_DATA && text == L"unchanged");

    value = L"window text";
    calls = 0;
    auto const truncating = [&](LPWSTR buffer, int capacity) {
        ++calls;
        return CopyTruncated(value.c_str(), buffer, capacity);
    };
    CHECK(ReadTruncatingText(text, value.size(), truncating) == ERROR_SUCCESS && text == value && calls == 1);
    calls = 0;
    CHECK(ReadTruncatingText(text, value.size() + 5, truncating) == ERROR_SUCCESS && text == value && calls == 1);
    calls = 0;
    CHECK(ReadTruncatingText(text, value.size() - 3, truncating) == ERROR_SUCCESS && text == value && calls == 2);
    text = L"unchanged";
    CHECK(ReadTruncatingText(text, 4, [](LPWSTR, int) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return 0; })
        == ERROR_INVALID_WINDOW_HANDLE && text == L"unchanged");
    CHECK(ReadTruncatingText(text, 1000, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"0123456789", buffer, capacity); })
        == ERROR_SUCCESS && text == L"0123456789");
    CHECK(ReadTruncatingText(text, 0, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"", buffer, capacity); })
        == ERROR_SUCCESS && text.empty());
    text = L"unchanged";
    CHECK(ReadTruncatingText(text, 0, [](LPWSTR buffer, int capacity) { return CopyTruncated(L"text that keeps growing", buffer, capacity); })
        == ERROR_INSUFFICIENT_BUFFER && text == L"unchanged");

    std::string_view const utf8 = "a\xc3\xa4";
    auto const convert = [&](DWORD flags, std::string_view input) {
        return [&calls, flags, input](LPWSTR buffer, int capacity) {
            ++calls;
            return MultiByteToWideChar(CP_UTF8, flags, input.data(), static_cast<int>(input.size()), buffer, capacity);
        };
    };
    calls = 0;
    CHECK(ReadConvertedText(text, utf8.size(), convert(0, utf8)) == ERROR_SUCCESS && text == L"a\u00e4" && calls == 2);
    text = L"unchanged";
    CHECK(ReadConvertedText(text, 1, convert(MB_ERR_INVALID_CHARS, "\xff")) == ERROR_NO_UNICODE_TRANSLATION && text == L"unchanged");
    CHECK(ReadConvertedText(text, 3, [](LPWSTR buffer, int) { return buffer ? 2 : 3; }) == ERROR_INVALID_DATA && text == L"unchanged");
    calls = 0;
    CHECK(ReadConvertedText(text, 0, convert(0, "")) == ERROR_SUCCESS && text.empty() && calls == 0);
}

static void TestConversionRange(void)
{
    char narrow[8] = "unused";
    WCHAR wide[8] = L"unused";
    CHECK(WideCharToMultiByteEx(CP_UTF8, 0, L"aä", -1, narrow, ARRAYSIZE(narrow), NULL, NULL) == 4 && strcmp(narrow, "a\xc3\xa4") == 0);
    CHECK(MultiByteToWideCharEx(CP_UTF8, 0, "a\xc3\xa4", -1, wide, ARRAYSIZE(wide)) == 3 && wcscmp(wide, L"aä") == 0);
#if defined(_WIN64)
    ptrdiff_t const aboveInt = static_cast<ptrdiff_t>(INT_MAX) + 1;
    // 2^32 + 1 would truncate to a 1-unit prefix that converts successfully
    ptrdiff_t const wrapsToOne = (static_cast<ptrdiff_t>(1) << 32) + 1;
    strcpy_s(narrow, "unused");
    wcscpy_s(wide, L"unused");
    for (ptrdiff_t const length : { aboveInt, wrapsToOne }) {
        SetLastError(ERROR_SUCCESS);
        CHECK(WideCharToMultiByteEx(CP_UTF8, 0, L"a", length, narrow, ARRAYSIZE(narrow), NULL, NULL) == 0
            && GetLastError() == ERROR_INVALID_PARAMETER && strcmp(narrow, "unused") == 0);
        SetLastError(ERROR_SUCCESS);
        CHECK(MultiByteToWideCharEx(CP_UTF8, 0, "a", length, wide, ARRAYSIZE(wide)) == 0
            && GetLastError() == ERROR_INVALID_PARAMETER && wcscmp(wide, L"unused") == 0);
    }
    // a capacity above INT_MAX is clamped; the call writes only its result
    CHECK(WideCharToMultiByteEx(CP_UTF8, 0, L"aä", -1, narrow, aboveInt, NULL, NULL) == 4 && strcmp(narrow, "a\xc3\xa4") == 0);
    CHECK(MultiByteToWideCharEx(CP_UTF8, 0, "a\xc3\xa4", -1, wide, aboveInt) == 3 && wcscmp(wide, L"aä") == 0);
#endif
}

int main(void)
{
    int argc = 0;
    LPWSTR* const argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc == 3 && wcscmp(argv[1], L"--fatal") == 0) {
        return RunFatalMode(argv[2]);
    }
    LocalFree(argv);
    Globals.hndlProcessHeap = GetProcessHeap();
    TestHeapMemPtr();
    TestWin32Buffer();
    TestConversionRange();
    CheckExtraction("  '<some path.txt>'  \nignored", 29, 0, 29, 0, L"some path.txt");
    CheckExtraction("abc\tdef", 7, 0, 7, 0, L"abc");
    CheckExtraction("a\0b", 3, 0, 3, 0, L"a");
    CheckExtraction("a\xc3\xa4.txt", 7, 0, 7, 0, L"a\u00e4.txt");
    CheckExtraction("before file.c:42, after", 23, 0, 0, 10, L"file.c:42");
    CheckExtraction("[x](path with (x).txt)", 22, 0, 0, 6, L"path with (x).txt");
    CheckExtraction(" , ", 3, 0, 0, 1, L"");
    document = "long selection for allocation failure";
    documentLength = selectionEnd = (DocPos)strlen(document);
    selectionStart = 0;
    WCHAR extracted[256];
    failRange = true;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 1 && reportedError == ERROR_INVALID_DATA);
    failRange = false;
    conversionCalls = 0;
    failConversionCall = 1;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 2 && reportedError == ERROR_NO_UNICODE_TRANSLATION);
    conversionCalls = 0;
    failConversionCall = 2;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 3 && reportedError == ERROR_NO_UNICODE_TRANSLATION);
    failConversionCall = 0;
    reportedErrors = 0;
    WCHAR path[128] = L"C:\\folder\\name.c:42:7";
    int line = 0;
    int column = 0;
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c") == 0 && line == 42 && column == 7);
    CHECK(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c(25)")));
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c") == 0 && line == 25 && column == -1);
    CHECK(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c:42+1")));
    CHECK(!SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c:42+1") == 0);

    WCHAR first[128];
    WCHAR rest[128];
    CHECK(ExtractFirstArgument(L" \"quoted file.txt\"  --next value", first, rest, ARRAYSIZE(first)));
    CHECK(wcscmp(first, L"quoted file.txt") == 0 && wcscmp(rest, L"--next value") == 0);
    CHECK(!ExtractFirstArgument(L"", first, rest, ARRAYSIZE(first)));
    WCHAR inPlace[128] = L"\\\"\" --next";
    CHECK(ExtractFirstArgument(inPlace + 1, inPlace + 1, rest, ARRAYSIZE(inPlace) - 1));
    CHECK(inPlace[0] == L'\\' && inPlace[1] == L'\0' && wcscmp(rest, L"--next") == 0);

    WCHAR escaped[128];
    CHECK(SlashCtrlW(escaped, ARRAYSIZE(escaped), L"a\nb\tc") == 7);
    CHECK(wcscmp(escaped, L"a\\nb\\tc") == 0);
    CHECK(UnSlashCtrlW(escaped) == 5 && wcscmp(escaped, L"a\nb\tc") == 0);
    WCHAR shortEscaped[4];
    CHECK(SlashCtrlW(shortEscaped, ARRAYSIZE(shortEscaped), L"ab\n") == 2 && wcscmp(shortEscaped, L"ab") == 0); // a pair that does not fit is cut whole
    CHECK(SlashCtrlW(shortEscaped, ARRAYSIZE(shortEscaped), L"a\nb") == 3 && wcscmp(shortEscaped, L"a\\n") == 0);

    WCHAR longVector[SMALL_BUFFER + 8];
    for (size_t i = 0; i < ARRAYSIZE(longVector) - 1; ++i) {
        longVector[i] = (i % 2) ? L' ' : L'7';
    }
    longVector[ARRAYSIZE(longVector) - 1] = L'\0';
    int vector[4] = { 0 };
    CHECK(ReadVectorFromString(longVector, vector, ARRAYSIZE(vector), 0, 100, -1, false) == 4 && vector[3] == 7); // input cut at SMALL_BUFFER - 1 characters

    CHECK(ContrastColor(RGB(0x20, 0x80, 0xE0), 2.0f) == RGB(0x00, 0x80, 0xFF)); // dark channels clamp to 0, not wrap to 0xFF
    char hex[64] = "a\xc3\xa4\\x41\\u00E4\\q";
    CHECK(Hex2Char(hex, ARRAYSIZE(hex)) == 7 && strcmp(hex, "a\xc3\xa4" "A\xc3\xa4q") == 0); // UTF-8 text passes through
    CHECK(SUCCEEDED(StringCchCopyA(hex, ARRAYSIZE(hex), "x\\")));
    CHECK(Hex2Char(hex, ARRAYSIZE(hex)) == 1 && strcmp(hex, "x") == 0);
    WCHAR text[32] = L"oneXXtwoXX";
    CHECK(StrCutIW(text, L"xx") == text && wcscmp(text, L"onetwo") == 0);
    WCHAR cutTail[] = { L'a', L'X', L'X', L'b', L'\0', L'S', L'T' };
    CHECK(wcscmp(StrCutIW(cutTail, L"xx"), L"ab") == 0);
    CHECK(cutTail[3] != L'S'); // nothing is read past the original terminator

    CHECK(StrEqualsOrdinalI(L"Utf-8", L"UTF-8") && StrEqualsOrdinalI(L"\u00E4.TXT", L"\u00C4.txt"));
    CHECK(!StrEqualsOrdinalI(L"ab", L"a\u00ADb") && !StrEqualsOrdinalI(L"\u00E4", L"a\u0308")); // no linguistic equivalence
    CHECK(StrStartsWithOrdinalI(L"FILE:///c:/x", L"file://") && StrStartsWithOrdinalI(L"file://", L"file://"));
    CHECK(!StrStartsWithOrdinalI(L"file:/", L"file://") && !StrStartsWithOrdinalI(L"fi\u00ADle://", L"file://"));
    CHECK(StrEqualsOrdinalI(std::wstring_view(L"\u00E4.TXT tail", 5), std::wstring(L"\u00C4.txt")));
    CHECK(StrEqualsOrdinalI(std::wstring_view(), std::wstring_view(L"x", 0)));
    CHECK(!StrEqualsOrdinalI(std::wstring_view(L"ab"), std::wstring_view(L"abc")));
    CHECK(StrEqualsAsciiI("TabStop", "tabstop") && StrEqualsAsciiI(std::string_view("SET x", 4), "set "));
    CHECK(!StrEqualsAsciiI("ts", "tsx") && !StrEqualsAsciiI("\xC3\x84", "\xC3\xA4")); // only ASCII letters fold

    WCHAR exePath[MAX_PATH];
    CHECK(GetModuleFileNameW(NULL, exePath, ARRAYSIZE(exePath)) > 0);
    LPCWSTR const currentFile = exePath;
    CHECK(TestSetCurrentFile(exePath));
    WCHAR workingDirectory[MAX_PATH];
    SET_PATH(workingDirectory, currentFile);
    CHECK(TestRemoveFileSpec(workingDirectory, ARRAYSIZE(workingDirectory)));
    CHECK(TestSetWorkingDirectory(workingDirectory));
    char selectedPath[MAX_PATH * 4 + 8];
    CHECK(WideCharToMultiByte(CP_UTF8, 0, exePath, -1, selectedPath, ARRAYSIZE(selectedPath), NULL, NULL) > 0);
    CHECK(SUCCEEDED(StringCchCatA(selectedPath, ARRAYSIZE(selectedPath), ":42")));
    document = selectedPath;
    documentLength = selectionEnd = (DocPos)strlen(selectedPath);
    selectionStart = 0;
    int selectedLine = -1;
    bool selectedIsDir = true;
    WCHAR selected[MAX_PATH];
    CHECK(TestResolveSelectionForOpen(selected, ARRAYSIZE(selected), &selectedLine, &selectedIsDir));
    CHECK(selectedLine == 42 && !selectedIsDir);
    CHECK(TestComparePaths(selected, currentFile, workingDirectory, true) == 0);
    failRange = true;
    CHECK(!TestResolveSelectionForOpen(selected, ARRAYSIZE(selected), &selectedLine, &selectedIsDir));
    CHECK(selectedLine == -1 && reportedErrors == 1 && reportedError == ERROR_INVALID_DATA);
    failRange = false;
    reportedErrors = 0;
    bool isDir = true;
    CHECK(ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    isDir = true;
    CHECK(ResolveSelectionToPath(PathFindFileNameW(currentFile), resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR wrapped[MAX_PATH + 16];
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L" \t\"%s\"\t ", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L"\v'<%s>'\f", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR url[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlLength = ARRAYSIZE(url);
    CHECK(SUCCEEDED(UrlCreateFromPathW(exePath, url, &urlLength, 0)));
    isDir = true;
    CHECK(ResolveSelectionToPath(url, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR longUrl[INTERNET_MAX_URL_LENGTH + 32];
    CHECK(SUCCEEDED(StringCchCopyW(longUrl, ARRAYSIZE(longUrl), L"file:///")));
    for (size_t i = 8; i < ARRAYSIZE(longUrl) - 1; ++i) longUrl[i] = L'a';
    longUrl[ARRAYSIZE(longUrl) - 1] = L'\0';
    WCHAR urlPath[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlPathLength = ARRAYSIZE(urlPath);
    CHECK(FAILED(PathCreateFromUrlW(longUrl, urlPath, &urlPathLength, 0)));
    CHECK(!ResolveSelectionToPath(longUrl + 8, fallback, NULL));
    CHECK(!ResolveSelectionToPath(longUrl, resolved, NULL));
    CHECK(TestComparePaths(resolved, fallback, workingDirectory, true) == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", exePath));
    CHECK(ResolveSelectionToPath(L"%NP3_HELPERS_TEST_EXE_PATH%", resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", NULL));
    CHECK(TestSetWorkingDirectory(L"C:\\different-working-directory"));
    WCHAR documentAnchor[MAX_PATH];
    SET_PATH(documentAnchor, currentFile);
    CHECK(TestRemoveFileSpec(documentAnchor, ARRAYSIZE(documentAnchor)));
    CHECK(SUCCEEDED(StringCchCatW(documentAnchor, ARRAYSIZE(documentAnchor), L"\\relative.txt")));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(TestComparePaths(resolved, documentAnchor, NULL, false) == 0);
    CHECK(TestSetCurrentFile(NULL));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(resolved, L"C:\\different-working-directory\\relative.txt") == 0);
    CHECK(TestSetCurrentFile(currentFile));
    CHECK(TestSetWorkingDirectory(workingDirectory));
    struct DirectoryViewCase { LPCWSTR input; LPCWSTR expected; } const directoryCases[] = {
        { L"", L"" },
        { L"filename.txt", L"filename.txt" },
        { L"C:\\", L"C:\\" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\file.txt", L"\\\\?\\C:\\" },
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\folder\\", L"C:\\folder" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"folder \\file.txt", L"folder" },
        { L"\\\\server\\share\\folder\\file.txt", L"\\\\server\\share\\folder" }
    };
    for (size_t i = 0; i < ARRAYSIZE(directoryCases); ++i) {
        CHECK(TestDirectoryView(directoryCases[i].input, directoryCases[i].expected));
    }
    WCHAR alias[MAX_PATH] = L"C:\\a-long-document-directory\\file.txt";
    CHECK(TestSetCurrentFile(alias));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(alias, L"C:\\a-long-document-directory\\file.txt") == 0);
    SET_PATH(alias, L"folder\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    WCHAR legacyAlias[MAX_PATH];
    WCHAR legacyAnchor[MAX_PATH];
    SET_PATH(legacyAlias, alias);
    SET_PATH(legacyAnchor, alias);
    CHECK(TestRemoveFileSpec(legacyAnchor, ARRAYSIZE(legacyAnchor)));
    CHECK(TestCanonicalizeEx(legacyAlias, ARRAYSIZE(legacyAlias), legacyAnchor));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(alias, legacyAlias) == 0);
    SET_PATH(alias, L"\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    CHECK(TestSetWorkingDirectory(L"C:\\fallback"));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(resolved, L"C:\\fallback\\relative.txt") == 0);
    CHECK(TestSetWorkingDirectory(workingDirectory));
    bool prepared = false;
    reportedErrors = 0;
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && prepared && reportedErrors == 0);
    CHECK(TestSetCurrentFile(NULL));
    CHECK(ResolveSelectionToPath(PathFindFileNameW(currentFile), resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(TestSetCurrentFile(currentFile));
    isDir = false;
    CHECK(ResolveSelectionToPath(workingDirectory, resolved, &isDir) && isDir);
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"np3-test-file-that-does-not-exist", resolved, &isDir));
    CHECK(!isDir && resolved[0] != L'\0');
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"", resolved, &isDir) && !isDir && resolved[0] == L'\0');
    isDir = true;
    CHECK(!ResolveSelectionToPath(L" \"<>\" ", resolved, &isDir) && !isDir && resolved[0] == L'\0');
    // A failed query reports its error instead of reading as a missing path.
    queryError = ERROR_ACCESS_DENIED;
    CHECK(!ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(reportedErrors == 1 && reportedError == ERROR_ACCESS_DENIED);
    queryError = 0;
    CHECK(TestSetCurrentFile(NULL));

#if defined(BACKGROUND_WORKER)
    CHECK(TestBackgroundWorker() == 0);
#endif

    // A bad_alloc reports out of memory; anything else, also no exception, an internal error.
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::bad_alloc())), L"out of memory"));
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::length_error("x"))), L"internal error"));
    CHECK(wcsstr(FatalExceptionMessage(nullptr), L"internal error"));
    // An exception leaving a noexcept function reaches the handler, also on a thread that installed it.
    CHECK(RunFatalChild(L"oom") == 42);
    CHECK(RunFatalChild(L"length") == 43);
    CHECK(RunFatalChild(L"direct") == 43);
    CHECK(RunFatalChild(L"thread") == 42);
    // With unsaved changes the handler offers a recovery copy and names it or its failure; the window's
    // thread answers, also for a crash on another thread.
    CHECK(RunFatalChild(L"recovered") == 44);
    CHECK(RunFatalChild(L"recovery-failed") == 45);
    CHECK(RunFatalChild(L"recovered-thread") == 44);
    CHECK(RunFatalChild(L"saved") == 42);

    if (failures) return 1;
    puts("Helpers C-caller tests passed.");
    return 0;
}
