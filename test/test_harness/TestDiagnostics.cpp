#include <stdio.h>
#include <wchar.h>
#include "Helpers.h"

static int failures;
static int messages;
static bool reenter;
static WCHAR captured[2048];

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

void WINAPI TestOutputDebugStringW(LPCWSTR message)
{
    ++messages;
    if (reenter) {
        reenter = false;
        DiagLog(L"nested\n");
    }
    StringCchCopyW(captured, ARRAYSIZE(captured), message);
    SetLastError(ERROR_ACCESS_DENIED);
}

int main(void)
{
    SetLastError(ERROR_FILE_NOT_FOUND);
    DiagLog(L"warning %s %zu\n", L"\u00e4", (size_t)42);
    CHECK(messages == 1 && wcscmp(captured, L"Notepad3: warning \u00e4 42\n") == 0);
    CHECK(GetLastError() == ERROR_FILE_NOT_FOUND);

    WCHAR longMessage[4096];
    for (size_t i = 0; i < ARRAYSIZE(longMessage) - 1; ++i) { longMessage[i] = L'x'; }
    longMessage[ARRAYSIZE(longMessage) - 1] = L'\0';
    DiagLog(L"%s", longMessage);
    CHECK(messages == 2 && wcslen(captured) == ARRAYSIZE(captured) - 1);
    CHECK(wcsncmp(captured, L"Notepad3: ", 10) == 0);

    reenter = true;
    DiagLog(L"outer\n");
    CHECK(messages == 4 && wcscmp(captured, L"Notepad3: outer\n") == 0);

    int evaluated = 0;
    DbgLog(L"trace %d\n", ++evaluated);
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
    CHECK(evaluated == 1 && messages == 5 && wcscmp(captured, L"Notepad3: trace 1\n") == 0);
#else
    CHECK(evaluated == 0 && messages == 4);
#endif

    printf("Diagnostic checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
