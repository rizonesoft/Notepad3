#include "Helpers.h"
#include "Fakes.h"

FLAGS_T Flags{};

int LoadLngStringW(UINT, LPWSTR buffer, int count)
{
    if (count > 0) { buffer[0] = L'\0'; }
    return 0;
}

extern "C" int Scintilla_InputCodePage(void) { Unexpected(__func__); }
void Style_SetMultiEdgeLine(const int[], const size_t) { Unexpected(__func__); }

// The fatal handler of Helpers.cpp; helpers\TestFatal.cpp is not linked.
int WINAPI TestMessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT) { Unexpected(__func__); }
VOID WINAPI TestRaiseFailFastException(PEXCEPTION_RECORD, PCONTEXT, DWORD) { Unexpected(__func__); }
