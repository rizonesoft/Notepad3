#include "StyleLexers\StyleLexers.h"
#include "Fakes.h"
#include <catch_amalgamated.hpp>
#include <string>
#include <utility>
#include <vector>

FOCUSEDVIEW_T FocusedView;

namespace {

using Properties = std::vector<std::pair<std::string, std::string>>;

// The fake document: a selection from 15 to 25 on line 2, which starts at 10.
int currentLexer;
int startStyle;
int endStyle;
int unexpectedCalls;
Properties properties;

LRESULT LexerScintilla(UINT message, WPARAM wParam, LPARAM lParam);

void Reset(int lexer)
{
    scintilla.Install(LexerScintilla);
    currentLexer = lexer;
    startStyle = SCE_H_DEFAULT;
    endStyle = SCE_H_DEFAULT;
    unexpectedCalls = 0;
    properties.clear();
}

struct Comments {
    std::wstring begin;
    std::wstring end;
    std::wstring line;
    bool atStart;
    bool operator==(const Comments&) const = default;
};

Comments ReadComments()
{
    WCHAR begin[32] = L"before";
    WCHAR end[32] = L"before";
    WCHAR line[32] = L"before";
    Lexer_GetStreamCommentStrgs(begin, end, ARRAYSIZE(begin));
    bool const atStart = Lexer_GetLineCommentStrg(line, ARRAYSIZE(line));
    return { begin, end, line, atStart };
}

}

namespace Catch {
template <>
struct StringMaker<Comments> {
    static std::string convert(const Comments& c)
    {
        return StringMaker<std::wstring>::convert(c.begin + L" " + c.end + L" " + c.line) + (c.atStart ? " at start" : "");
    }
};
}

namespace {

LRESULT LexerScintilla(UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case SCI_GETLEXER: return currentLexer;
    case SCI_GETSELECTIONSTART: return 15;
    case SCI_GETSELECTIONEND: return 25;
    case SCI_LINEFROMPOSITION:
        if (wParam != 15) { ++unexpectedCalls; }
        return 2;
    case SCI_POSITIONFROMLINE:
        if (wParam != 2) { ++unexpectedCalls; }
        return 10;
    case SCI_GETSTYLEINDEXAT:
        if (wParam == 10) { return startStyle; }
        if (wParam == 25) { return endStyle; }
        ++unexpectedCalls;
        return 0;
    case SCI_SETPROPERTY:
        properties.emplace_back(reinterpret_cast<const char*>(wParam), reinterpret_cast<const char*>(lParam));
        return 0;
    default:
        ++unexpectedCalls;
        return 0;
    }
}

}

TEST_CASE("Each lexer has its stream and line comment strings", "[editlexer][comments]")
{
    auto const [lexer, expected] = GENERATE(table<int, Comments>({
        { SCLEX_AU3, { L"#cs", L"#ce", L";", false } },
        { SCLEX_CPP, { L"/*", L"*/", L"//", false } },
        { SCLEX_D, { L"/*", L"*/", L"//", false } },
        { SCLEX_CSS, { L"/*", L"*/", L"", false } },
        { SCLEX_SQL, { L"/*", L"*/", L"--", true } },
        { SCLEX_PASCAL, { L"{", L"}", L"//", false } },
        { SCLEX_LUA, { L"--[[", L"]]", L"--", true } },
        { SCLEX_COFFEESCRIPT, { L"###", L"###", L"#", true } },
        { SCLEX_MATLAB, { L"%{", L"%}", L"%", true } },
        { SCLEX_PYTHON, { L"_=\"\"\"", L"\"\"\"", L"#", false } },
        { SCLEX_ASM, { L"", L"", L";", true } },
        { SCLEX_AHK, { L"/*", L"*/", L";", false } },
        { SCLEX_BATCH, { L"", L"", L"rem ", false } },
        { SCLEX_APDL, { L"", L"", L"!", true } },
        { SCLEX_VB, { L"", L"", L"'", false } },
        { SCLEX_NIM, { L"", L"", L"#", true } },
        { SCLEX_BASH, { L"", L"", L"#", false } },
        { SCLEX_XML, { L"<!--", L"-->", L"", false } },
        { SCLEX_NULL, { L"", L"", L"", false } } }));
    Reset(lexer);
    CHECK(ReadComments() == expected);
    CHECK(unexpectedCalls == 0);
}

TEST_CASE("Embedded languages take their comments from the styles at the selection", "[editlexer][comments]")
{
    auto const [lexer, first, last, expected] = GENERATE(table<int, int, int, Comments>({
        { SCLEX_HTML, SCE_HPHP_WORD, SCE_HPHP_OPERATOR, { L"/*", L"*/", L"//", false } },
        { SCLEX_HTML, SCE_HJA_REGEX, SCE_HJ_START, { L"/*", L"*/", L"//", false } },
        { SCLEX_HTML, SCE_HP_START, SCE_HP_IDENTIFIER, { L"<!--", L"-->", L"#", false } },
        { SCLEX_HTML, SCE_HPA_IDENTIFIER, SCE_HPA_START, { L"<!--", L"-->", L"#", false } },
        { SCLEX_HTML, SCE_HPHP_COMPLEX_VARIABLE, SCE_HPHP_COMPLEX_VARIABLE, { L"<!--", L"-->", L"//", false } },
        { SCLEX_HTML, SCE_H_DEFAULT, SCE_HPHP_WORD, { L"<!--", L"-->", L"", false } },
        { SCLEX_NULL, SCE_HP_START, SCE_HP_IDENTIFIER, { L"", L"", L"#", false } },
        { SCLEX_CSS, SCE_HPHP_WORD, SCE_HPHP_OPERATOR, { L"/*", L"*/", L"//", false } } }));
    Reset(lexer);
    startStyle = first;
    endStyle = last;
    CHECK(ReadComments() == expected);
    CHECK(unexpectedCalls == 0);
}

TEST_CASE("The comment getters leave a missing or empty buffer alone", "[editlexer][comments]")
{
    Reset(SCLEX_NULL);
    WCHAR text[4] = L"old";
    Lexer_GetStreamCommentStrgs(nullptr, text, ARRAYSIZE(text));
    Lexer_GetStreamCommentStrgs(text, nullptr, ARRAYSIZE(text));
    Lexer_GetStreamCommentStrgs(text, text, 0);
    CHECK(std::wstring(text) == L"old");
    CHECK_FALSE(Lexer_GetLineCommentStrg(nullptr, 4));
    CHECK_FALSE(Lexer_GetLineCommentStrg(text, 0));
    CHECK(std::wstring(text) == L"old");

    currentLexer = SCLEX_CPP;
    Lexer_GetStreamCommentStrgs(text, text, ARRAYSIZE(text));
    CHECK(std::wstring(text) == L"*/");
}

TEST_CASE("Folding is unavailable for lexers without folding", "[editlexer][folding]")
{
    EDITLEXER lexer = { 0 };
    lexer.lexerID = GENERATE(SCLEX_NULL, SCLEX_CONTAINER, SCLEX_BATCH, SCLEX_CONF, SCLEX_MAKEFILE, SCLEX_MARKDOWN);
    FocusedView.CodeFoldingAvailable = true;
    Lexer_SetFoldingAvailability(&lexer);
    CHECK_FALSE(FocusedView.CodeFoldingAvailable);

    lexer.lexerID = SCLEX_CPP;
    Lexer_SetFoldingAvailability(&lexer);
    CHECK(FocusedView.CodeFoldingAvailable);
}

TEST_CASE("Folding properties follow the folding state and the focused view", "[editlexer][folding]")
{
    Reset(SCLEX_NULL);
    Lexer_SetFoldingProperties(true);
    CHECK(properties == Properties{
        { "fold", "1" }, { "fold.comment", "1" }, { "fold.compact", "0" },
        { "fold.foldsyntaxbased", "1" }, { "fold.html", "1" },
        { "fold.preprocessor", "1" }, { "fold.cpp.comment.explicit", "0" } });
    properties.clear();
    Lexer_SetFoldingProperties(false);
    CHECK(properties == Properties{ { "fold", "0" } });
    properties.clear();
    Lexer_SetFoldingFocusedView();
    CHECK(properties == Properties{ { "fold", "0" }, { "fold.comment", "1" }, { "fold.compact", "0" } });
    CHECK(unexpectedCalls == 0);
}

TEST_CASE("Lexer-specific properties", "[editlexer][properties]")
{
    Properties const verilog = {
        { "lexer.verilog.track.preprocessor", "1" }, { "lexer.verilog.update.preprocessor", "1" },
        { "lexer.verilog.portstyling", "1" }, { "lexer.verilog.allupperkeywords", "1" } };
    auto const [lexer, expected] = GENERATE_COPY(table<int, Properties>({
        { SCLEX_CPP, { { "styling.within.preprocessor", "1" }, { "lexer.cpp.track.preprocessor", "0" }, { "lexer.cpp.update.preprocessor", "0" } } },
        { SCLEX_PASCAL, { { "lexer.pascal.smart.highlighting", "1" } } },
        { SCLEX_MARKDOWN, { { "lexer.markdown.header.eolfill", "1" } } },
        { SCLEX_NSIS, { { "nsis.ignorecase", "1" } } },
        { SCLEX_CSS, { { "lexer.css.scss.language", "1" }, { "lexer.css.less.language", "1" } } },
        { SCLEX_JSON, { { "lexer.json.escape.sequence", "1" } } },
        { SCLEX_JSON5, { { "lexer.json5.allow.comments", "1" }, { "lexer.json5.escape.sequence", "1" } } },
        { SCLEX_PYTHON, {
            { "tab.timmy.whinge.level", "1" }, { "lexer.python.strings.f", "1" },
            { "lexer.python.literals.binary", "1" }, { "lexer.python.strings.u", "1" },
            { "lexer.python.strings.b", "1" }, { "lexer.python.strings.over.newline", "0" },
            { "lexer.python.unicode.identifiers", "1" }, { "lexer.python.identifier.attributes", "0" } } },
        { SCLEX_ASM, {
            { "lexer.asm.comment.delimiter", ";" }, { "fold.asm.syntax.based", "1" },
            { "fold.asm.comment.multiline", "1" }, { "fold.asm.comment.explicit", "0" },
            { "fold.asm.explicit.start", ";{" }, { "fold.asm.explicit.end", ";}" }, { "fold.asm.explicit.anywhere", "0" } } },
        { SCLEX_BASH, {
            { "lexer.bash.styling.inside.string", "1" }, { "lexer.bash.styling.inside.backticks", "1" },
            { "lexer.bash.styling.inside.parameter", "1" }, { "lexer.bash.styling.inside.heredoc", "1" },
            { "lexer.bash.command.substitution", "1" }, { "lexer.bash.nested.backticks", "1" },
            { "lexer.bash.special.parameter", "1" } } },
        { SCLEX_D, {
            { "fold.d.syntax.based", "1" }, { "fold.d.comment.multiline", "1" }, { "fold.d.comment.explicit", "0" },
            { "fold.d.explicit.start", "//{" }, { "fold.d.explicit.end", "//}" }, { "fold.d.explicit.anywhere", "0" }, { "lexer.d.fold.at.else", "1" } } },
        { SCLEX_JULIA, {
            { "fold.julia.docstring", "1" }, { "fold.julia.syntax.based", "1" },
            { "lexer.julia.highlight.typeannotation", "1" }, { "lexer.julia.highlight.lexerror", "1" } } },
        { SCLEX_KOTLIN, { { "fold", "1" }, { "fold.comment", "1" } } },
        { SCLEX_NIM, { { "lexer.nim.raw.strings.highlight.ident", "1" } } },
        { SCLEX_VERILOG, verilog },
        { SCLEX_SYSVERILOG, verilog },
        { SCLEX_XML, { { "lexer.xml.allow.scripts", "1" } } },
        { SCLEX_NULL, {} } }));
    Reset(SCLEX_NULL);
    Lexer_SetLexerSpecificProperties(lexer);
    CHECK(properties == expected);
    CHECK(unexpectedCalls == 0);
}

TEST_CASE("SQL treats # as a comment only when the setting says so", "[editlexer][properties]")
{
    bool const numberSign = GENERATE(false, true);
    Settings2.LexerSQLNumberSignAsComment = numberSign;
    Reset(SCLEX_NULL);
    Lexer_SetLexerSpecificProperties(SCLEX_SQL);
    CHECK(properties == Properties{
        { "fold.sql.at.else", "1" }, { "sql.backslash.escapes", "1" }, { "lexer.sql.backticks.identifier", "1" },
        { "lexer.sql.numbersign.comment", numberSign ? "1" : "0" } });
    CHECK(unexpectedCalls == 0);
}
