#include "Helpers.h"
#include <catch_amalgamated.hpp>
#include <cstdlib>
#include <process.h>
#include <stdexcept>

// FatalTerminateHandler runs in a child process: this executable, running the hidden test case below.
// The mode is passed in NP3_TEST_FATAL_MODE; the handler's last message selects the exit code.
namespace {

LPCWSTR fatalText;
bool recoveryOffered;
bool recoveryUnsaved;
DWORD recoveryWriteError;

// Answers like Notepad3's main window: whether changes are unsaved, and the write result.
LRESULT CALLBACK RecoveryWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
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

void CreateRecoveryWindow(bool unsaved, DWORD writeError)
{
    recoveryUnsaved = unsaved;
    recoveryWriteError = writeError;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = RecoveryWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"TestFatalRecovery";
    RegisterClassW(&wc);
    FatalRecovery_SetWindow(CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr), WM_APP);
}

// Conditional, so the optimizer cannot treat the code after a call as unreachable.
void ThrowOutOfMemory() { if (GetCurrentProcessId()) { throw std::bad_alloc(); } }
void ThrowLengthError() { if (GetCurrentProcessId()) { throw std::length_error("fatal"); } }
// Not inlined: where the optimizer sees a throw inside a noexcept frame, it calls std::terminate
// without an exception, and the handler reports an internal error instead of out of memory.
[[msvc::noinline]] void CallNoexcept(void (*call)()) noexcept { call(); }

unsigned int WINAPI FatalWorker(LPVOID) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    CallNoexcept(ThrowOutOfMemory);
    return 0;
}

int RunFatalMode(std::wstring mode)
{
    if (mode == L"recovered") { CreateRecoveryWindow(true, ERROR_SUCCESS); mode = L"oom"; }
    if (mode == L"recovery-failed") { CreateRecoveryWindow(true, ERROR_ACCESS_DENIED); mode = L"oom"; }
    if (mode == L"saved") { CreateRecoveryWindow(false, ERROR_SUCCESS); mode = L"oom"; }
    if (mode == L"recovered-thread") {
        // The worker's handler sends to this thread's window, so this thread keeps pumping.
        CreateRecoveryWindow(true, ERROR_SUCCESS);
        auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, FatalWorker, nullptr, 0, nullptr));
        MSG msg;
        while (thread && GetMessageW(&msg, nullptr, 0, 0)) { DispatchMessageW(&msg); }
        return 2;
    }
    if (mode == L"thread") {
        auto const thread = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, FatalWorker, nullptr, 0, nullptr));
        if (thread) { WaitForSingleObject(thread, INFINITE); }
        return 2;
    }
    std::set_terminate(FatalTerminateHandler);
    if (mode == L"oom") { CallNoexcept(ThrowOutOfMemory); }
    if (mode == L"length") { CallNoexcept(ThrowLengthError); }
    if (mode == L"direct") { std::terminate(); }
    return 3;
}

DWORD RunFatalChild(LPCWSTR mode)
{
    WCHAR module[MAX_PATH];
    WCHAR command[MAX_PATH + 32];
    if (!GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" \"fatal handler child\"", module)) ||
        !SetEnvironmentVariableW(L"NP3_TEST_FATAL_MODE", mode)) {
        return 0;
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    BOOL const created = CreateProcessW(module, command, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process);
    SetEnvironmentVariableW(L"NP3_TEST_FATAL_MODE", nullptr);
    if (!created) { return 0; }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

}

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

TEST_CASE("fatal handler child", "[.]")
{
    WCHAR mode[32];
    REQUIRE(GetEnvironmentVariableW(L"NP3_TEST_FATAL_MODE", mode, ARRAYSIZE(mode)) > 0);
    ExitProcess(static_cast<UINT>(RunFatalMode(mode)));
}

TEST_CASE("FatalExceptionMessage reports out of memory for bad_alloc, otherwise an internal error", "[helpers][fatal]")
{
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::bad_alloc())), L"out of memory"));
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::length_error("x"))), L"internal error"));
    CHECK(wcsstr(FatalExceptionMessage(nullptr), L"internal error"));
}

TEST_CASE("An exception leaving a noexcept function reaches the handler, also on a thread that installed it", "[helpers][fatal]")
{
    CHECK(RunFatalChild(L"oom") == 42);
    CHECK(RunFatalChild(L"length") == 43);
    CHECK(RunFatalChild(L"direct") == 43);
    CHECK(RunFatalChild(L"thread") == 42);
}

TEST_CASE("With unsaved changes the handler offers a recovery copy and names it or its failure", "[helpers][fatal]")
{
    // The window's thread answers, also for a crash on another thread.
    CHECK(RunFatalChild(L"recovered") == 44);
    CHECK(RunFatalChild(L"recovery-failed") == 45);
    CHECK(RunFatalChild(L"recovered-thread") == 44);
    CHECK(RunFatalChild(L"saved") == 42);
}
