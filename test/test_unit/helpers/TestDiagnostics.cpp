#include "HelpersFakes.h"
#include <catch_amalgamated.hpp>

TEST_CASE("DiagLog prefixes the message and keeps the last error", "[helpers][diagnostics]")
{
    ResetFakes();
    SetLastError(ERROR_FILE_NOT_FOUND);
    DiagLog(L"warning %s %zu\n", L"\u00e4", size_t{ 42 });
    DWORD const lastError = GetLastError();
    CHECK(lastError == ERROR_FILE_NOT_FOUND);
    CHECK(debugMessages == 1);
    CHECK(debugMessage == L"Notepad3: warning \u00e4 42\n");
}

TEST_CASE("DiagLog truncates a long message to its buffer", "[helpers][diagnostics]")
{
    ResetFakes();
    std::wstring const longMessage(4095, L'x');
    DiagLog(L"%s", longMessage.c_str());
    CHECK(debugMessages == 1);
    CHECK(debugMessage.size() == 2047);
    CHECK(debugMessage.starts_with(L"Notepad3: "));
}

TEST_CASE("DiagLog can be called from inside its own output", "[helpers][diagnostics]")
{
    ResetFakes();
    debugMessageHook = [] { DiagLog(L"nested\n"); };
    DiagLog(L"outer\n");
    CHECK(debugMessages == 2);
    CHECK(debugMessage == L"Notepad3: outer\n");
}

TEST_CASE("DbgLog writes only in debug builds", "[helpers][diagnostics]")
{
    ResetFakes();
    int evaluated = 0;
    DbgLog(L"trace %d\n", ++evaluated);
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
    CHECK(evaluated == 1);
    CHECK(debugMessages == 1);
    CHECK(debugMessage == L"Notepad3: trace 1\n");
#else
    CHECK(evaluated == 0);
    CHECK(debugMessages == 0);
#endif
}
