#include "Fakes.h"
#include <catch_amalgamated.hpp>
#include <clocale>
#include <cstdio>
#include <cstdlib>

GLOBALS_T Globals;
PATHS_T Paths;
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
FLAGS_T Flags{};
HANDLE g_hndlScintilla = nullptr;

static const bool heapInitialized = [] {
    Globals.hndlProcessHeap = GetProcessHeap();
    return true;
}();

void Unexpected(const char* function)
{
    std::fprintf(stderr, "Unexpected application stub: %s\n", function);
    std::abort();
}

Fake<LRESULT(UINT, WPARAM, LPARAM)> scintilla("Scintilla_DirectFunction");
Fake<DWORD(LPCWSTR, DWORD)> infoBoxLastError("InfoBoxLastError");

extern "C" LRESULT WINAPI Scintilla_DirectFunction(HANDLE, UINT message, WPARAM wParam, LPARAM lParam)
{
    return scintilla(message, wParam, lParam);
}

DWORD InfoBoxLastError(LPCWSTR message, DWORD error) { return infoBoxLastError(message, error); }

namespace {

class ClearFakes final : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;
    void testCaseStarting(const Catch::TestCaseInfo&) override
    {
        scintilla.Clear();
        infoBoxLastError.Clear();
        // SetMuiLanguage sets the locale of the language, and SimpleIni's numbers depend on it.
        _wsetlocale(LC_ALL, L"C");
    }
};

}

CATCH_REGISTER_LISTENER(ClearFakes)
