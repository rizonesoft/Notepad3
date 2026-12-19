#include "Notepad3.h"
#include "Notepad3Internal.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <utility>

namespace {

// Sets the output mode for one test case.
class ModeFixture {
public:
    ~ModeFixture() { s_iTinyExprOutMode = TE_OUT_DEC; }
};

void CheckFormat(TE_OUT_MODE_T mode, double value, bool logical, char const* expected)
{
    s_iTinyExprOutMode = mode;
    char text[128];
    WCHAR textW[128];
    TinyExprToStringA(text, ARRAYSIZE(text), value, logical);
    TinyExprToString(textW, ARRAYSIZE(textW), value, logical);
    CHECK(std::string(text) == expected);
    CHECK(std::wstring(textW) == std::wstring(expected, expected + strlen(expected)));
}

}

TEST_CASE("TinyExpr results format as decimal, logical, 32-bit hex or binary", "[notepad3][tinyexpr]")
{
    ModeFixture const fixture;
    auto const [mode, value, logical, expected] = GENERATE(table<TE_OUT_MODE_T, double, bool, char const*>({
        { TE_OUT_DEC, 123.0, false, "123" },
        { TE_OUT_DEC, 1.25, false, "1.25" },
        { TE_OUT_HEX, 0.0, true, "false" },
        { TE_OUT_BIN, 1.0, true, "true" },
        { TE_OUT_HEX, 2.0, true, "0x2" },
        { TE_OUT_HEX, -1.0, false, "0xFFFFFFFF" },
        { TE_OUT_BIN, 0.0, false, "0b0" },
        { TE_OUT_BIN, 5.0, false, "0b101" },
        { TE_OUT_BIN, 2.5, false, "0b11" },
        { TE_OUT_HEX, 2147483648.0, false, "2147483648" } }));
    CheckFormat(mode, value, logical, expected);
}

TEST_CASE("TinyExpr results are cut to a short buffer", "[notepad3][tinyexpr]")
{
    ModeFixture const fixture;
    s_iTinyExprOutMode = TE_OUT_BIN;
    char text[4] = "xxx";
    WCHAR textW[4] = L"xxx";
    TinyExprToStringA(text, ARRAYSIZE(text), 5.0, false);
    TinyExprToString(textW, ARRAYSIZE(textW), 5.0, false);
    CHECK(std::string(text) == "0b1");
    CHECK(std::wstring(textW) == L"0b1");
}
