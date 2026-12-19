#include "tinyexprcpp/np3tinyexpr.h"
#include "Allocation.h"
#include <catch_amalgamated.hpp>
#include <windows.h>
#include <strsafe.h>
#include <clocale>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <utility>

namespace expr = np3::tinyexpr;

namespace {

void CheckValue(const char* expression, double expected, bool logical)
{
    CAPTURE(expression);
    const auto result = expr::evaluate(expression);
    CHECK(result.error == 0);
    CHECK_FALSE(std::isnan(result.value));
    CHECK(std::fabs(result.value - expected) <= 1e-10);
    CHECK(result.logical == logical);
    const auto unclassified = expr::evaluate(expression, false);
    CHECK(unclassified.error == result.error);
    CHECK(unclassified.value == result.value);
    CHECK_FALSE(unclassified.logical);
}

void CheckInvalid(const char* expression, std::intptr_t expectedError)
{
    CAPTURE(expression);
    const auto result = expr::evaluate(expression);
    CHECK(std::isnan(result.value));
    CHECK(result.error == expectedError);
    CHECK_FALSE(result.logical);
}

DWORD RunOutOfMemoryChild()
{
    WCHAR module[MAX_PATH];
    WCHAR command[MAX_PATH + 32];
    if (!GetModuleFileNameW(nullptr, module, ARRAYSIZE(module)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" \"tinyexpr out of memory child\"", module))) {
        return 0;
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(module, command, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        return 0;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

}

// Exits 42 when out of memory reaches std::terminate, 3 when it reads as a parse error.
TEST_CASE("tinyexpr out of memory child", "[.]")
{
    std::set_terminate([] {
        if (std::exception_ptr const current = std::current_exception()) {
            try {
                std::rethrow_exception(current);
            }
            catch (const std::bad_alloc&) {
                std::_Exit(42);
            }
            catch (...) {
            }
        }
        std::_Exit(41);
    });
    failAllocation = true;
    const auto result = expr::evaluate("1 + 2");
    failAllocation = false;
    std::_Exit(result.error ? 3 : 4);
}

TEST_CASE("Out of memory is fatal, not a parse error", "[tinyexpr]")
{
    CHECK(RunOutOfMemoryChild() == 42);
}

TEST_CASE("An expression starts at a digit, an operator, a blank or the end", "[tinyexpr]")
{
    REQUIRE(std::setlocale(LC_ALL, "C"));
    CHECK(expr::is_expression_start(nullptr));
    for (int c = 0; c <= 255; ++c) {
        for (char next : { '\0', '=', '&', '|' }) {
            CAPTURE(c, next);
            const char input[] = { static_cast<char>(c), next, '\0' };
            const bool expected = (c >= '0' && c <= '9') ||
                (c == 0 || (c < 128 && std::strchr("+-*/:^%!<>(),; \t\n\r", c))) ||
                c == 0xD7 || c == 0xF7 ||
                (c == '=' && next == '=') || (c == '&' && next == '&') || (c == '|' && next == '|');
            CHECK(expr::is_expression_start(input) == expected);
        }
    }
}

TEST_CASE("A chain segment starts after the last lone top-level '='", "[tinyexpr]")
{
    CHECK(expr::chain_segment_start(nullptr) == nullptr);
    const auto offset = [](const char* text) {
        CAPTURE(text);
        return expr::chain_segment_start(text) - text;
    };
    CHECK(offset("") == 0);
    CHECK(offset("1+2") == 0);
    CHECK(offset("1+2=3*2") == 4);
    CHECK(offset("1=2=3") == 4);
    CHECK(offset("1==1") == 0);
    CHECK(offset("1!=2") == 0);
    CHECK(offset("5<=5") == 0);
    CHECK(offset("5>=5") == 0);
    CHECK(offset("if(1=1,5,6)") == 0);
    CHECK(offset("(1+2)=3") == 6);
    CHECK(offset("\"a=b\"") == 0);
    CHECK(offset("=1") == 1);
    CHECK(offset(")1=2") == 3);
    CHECK(offset("(see 1+2=3*2") == 9);
    CHECK(offset("2\" x=3") == 5);
    CHECK(offset("1+2 /* a=b */ ") == 0);
    CHECK(offset("x=1 /* a=b */") == 2);
    CHECK(offset("x=1 /* 5\" */") == 2);
    CHECK(offset("/* a=b */ 1+2") == 0);
    CHECK(offset("/* x=1 /* c */ 2") == 0);
    CHECK(offset("/* a */ b=1 */") == 10);
    CHECK(offset("x=1 /*/") == 2);
    CHECK(offset("a=1*/2") == 2);
    CHECK(offset("note // 1+2=3") == 12);
}

TEST_CASE("Expressions evaluate to values or report the error position", "[tinyexpr]")
{
    REQUIRE(std::setlocale(LC_ALL, "C"));
    CheckValue("=1 + 2", 3.0, false);
    CheckValue("0b101 + 0B11", 8.0, false);
    CheckValue("0b00000001", 1.0, false);
    CheckValue("1/* comment */+2", 3.0, false);
    CheckValue("1// comment\n+2", 3.0, false);
    CheckValue("log(100)", 2.0, false);
    CheckValue("(1 < 2)", 1.0, true);
    CheckValue("if(1 < 2, 5, 6)", 5.0, false);
    CheckValue("1/* > */+2", 3.0, false);
    CheckValue("0b10 + 3", 5.0, false);
    CheckValue("3 <<< 4", 48.0, false);
    CheckValue("1 >>> 1", std::ldexp(1.0, 31), false);
    CheckValue("bitlrotate8(129, 1)", 3.0, false);
    CheckValue("1 & 1", 1.0, true);
    CheckValue("1 | 0", 1.0, true);
    CheckValue("0 & 1", 0.0, true);
    CheckInvalid(nullptr, 1);
    CheckInvalid("", 1);
    CheckInvalid("0b1111111111 + * 2", 16);
    CheckInvalid("1/**/2", 6);

    char binary[68] = "0b";
    std::memset(binary + 2, '1', 65);
    binary[67] = '\0';
    CheckValue(binary, std::ldexp(1.0, 64), false);

    CHECK(expr::is_logical("((1 < 2))"));
    CHECK_FALSE(expr::is_logical("if(1 < 2, 5, 6)"));
    CHECK_FALSE(expr::is_logical("if(1 & 1, 5, 6)"));
    CHECK_FALSE(expr::is_logical("1 << 2"));
    CHECK_FALSE(expr::is_logical("1/* > */+2"));
    CHECK_FALSE(expr::is_logical("truevalue"));
    CHECK_FALSE(expr::is_logical("\"a>b\""));
    CHECK_FALSE(expr::is_logical(nullptr));
}

TEST_CASE("A compiled expression reads its bound variables at each evaluation", "[tinyexpr]")
{
    REQUIRE(std::setlocale(LC_ALL, "C"));
    std::intptr_t error = -1;
    double L = 2.0, I = 3.0, N = 4.0;
    expr::Binding vars[] = { { "L", &L }, { "I", &I }, { "N", &N } };
    auto compiled = expr::Expression::compile("L+I+N+log(100)", vars, error);
    REQUIRE(compiled);
    CHECK(error == 0);
    CHECK(compiled.evaluate() == 11.0);
    L = 10.0; I = 1.0; N = 2.0;
    CHECK(compiled.evaluate() == 15.0);
    auto moved = std::move(compiled);
    CHECK_FALSE(compiled);
    CHECK(moved);
    CHECK(std::isnan(compiled.evaluate()));
    CHECK(moved.evaluate() == 15.0);

    double logValue = 7.0;
    expr::Binding logVar[] = { { "log", &logValue } };
    compiled = expr::Expression::compile("log + 1", logVar, error);
    REQUIRE(compiled);
    CHECK(error == 0);
    CHECK(compiled.evaluate() == 8.0);
    // the expression keeps its own copy of the name
    char variableName[] = "var0b1";
    expr::Binding binaryName[] = { { variableName, &L } };
    compiled = expr::Expression::compile("var0b1 + 1", binaryName, error);
    REQUIRE(compiled);
    CHECK(error == 0);
    variableName[0] = 'x';
    CHECK(compiled.evaluate() == 11.0);

    expr::Binding duplicate[] = { { "L", &L }, { "L", &I } };
    expr::Binding invalidName[] = { { nullptr, &L } };
    expr::Binding invalidAddress[] = { { "L", nullptr } };
    compiled = expr::Expression::compile("L", duplicate, error);
    CHECK_FALSE(compiled);
    CHECK(error == 1);
    compiled = expr::Expression::compile("L", invalidName, error);
    CHECK_FALSE(compiled);
    CHECK(error == 1);
    compiled = expr::Expression::compile("L", invalidAddress, error);
    CHECK_FALSE(compiled);
    CHECK(error == 1);
    compiled = expr::Expression::compile("0b1111111111 + * 2", {}, error);
    CHECK_FALSE(compiled);
    CHECK(error == 16);
    CHECK(std::isnan(compiled.evaluate()));
}

TEST_CASE("A comma-decimal locale reads a comma as the decimal point and ; as the separator", "[tinyexpr]")
{
    if (!std::setlocale(LC_ALL, "German_Germany.1252") || std::localeconv()->decimal_point[0] != ',') {
        std::setlocale(LC_ALL, "C");
        SKIP("comma-decimal locale unavailable");
    }
    CheckValue("sum(1,5;2,25)", 3.75, false);
    CheckValue("log(100)", 2.0, false);
    std::intptr_t error = -1;
    double L = 10.0;
    expr::Binding vars[] = { { "L", &L } };
    auto compiled = expr::Expression::compile("sum(L;1,5)", vars, error);
    CHECK(compiled);
    CHECK(error == 0);
    CHECK(compiled.evaluate() == 11.5);
    std::setlocale(LC_ALL, "C");
}
