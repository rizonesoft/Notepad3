#pragma once
// What several suites of notepad3_tests fake: the product globals they share and the shared fakes.
#include "TypeDefs.h"
#include <functional>

// A product function no test case expects aborts the run.
[[noreturn]] void Unexpected(const char* function);

// A suite installs its handler per test case; a call without one aborts.
// Every handler is cleared, and the C locale set, before each test case.
template <typename Signature> class Fake;
template <typename R, typename... Args>
class Fake<R(Args...)> {
public:
    explicit Fake(const char* function) : function(function) {}
    void Install(std::function<R(Args...)> fake) { handler = std::move(fake); }
    void Clear() { handler = nullptr; }
    R operator()(Args... args) const
    {
        if (!handler) { Unexpected(function); }
        return handler(args...);
    }

private:
    const char* function;
    std::function<R(Args...)> handler;
};

// Scintilla_DirectFunction without its handle.
extern Fake<LRESULT(UINT, WPARAM, LPARAM)> scintilla;
extern Fake<DWORD(LPCWSTR, DWORD)> infoBoxLastError;
