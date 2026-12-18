
#include "../TargetVersion.h"
#include <cassert>
#include "Helpers.h"
#include "lexers_x/SciXLexer.h"

#include "SciCall.h"
#include "EditLexer.h"


void Lexer_GetStreamCommentStrgs(LPWSTR beg_out, LPWSTR end_out, size_t maxlen)
{
    auto const setStreamComment = [beg_out, end_out, maxlen](LPCWSTR beg, LPCWSTR end) {
        StringCchCopy(beg_out, maxlen, beg);
        StringCchCopy(end_out, maxlen, end);
    };

    if (beg_out && end_out && maxlen) {

        switch (SciCall_GetLexer()) {
        case SCLEX_AU3:
            setStreamComment(L"#cs", L"#ce");
            break;
        case SCLEX_AHK:
        case SCLEX_AHK2:
        case SCLEX_AVS:
        case SCLEX_CPP:
        case SCLEX_CSS:
        case SCLEX_D: // L"/+", L"+/" could also be used instead
        case SCLEX_DART:
        case SCLEX_JSON:
        case SCLEX_KOTLIN:
        case SCLEX_NSIS:
        case SCLEX_PHPSCRIPT:
        case SCLEX_RUST:
        case SCLEX_SQL:
        case SCLEX_VHDL:
            setStreamComment(L"/*", L"*/");
            break;
        case SCLEX_HTML: {
            int const cStyleBeg = SciCall_GetStyleIndexAt(Sci_GetLineStartPosition(SciCall_GetSelectionStart()));
            int const cStyleEnd = SciCall_GetStyleIndexAt(SciCall_GetSelectionEnd());
            if (((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HPHP_DEFAULT) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HPHP_OPERATOR)) ||
                ((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HJ_START) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HJA_REGEX))) {
                setStreamComment(L"/*", L"*/");
                break;
            }
        }
        [[fallthrough]]; // -> XML
        case SCLEX_XML:
            setStreamComment(L"<!--", L"-->");
            break;
        case SCLEX_INNOSETUP:
        case SCLEX_PASCAL:
            setStreamComment(L"{", L"}");
            break;
        case SCLEX_LUA:
            setStreamComment(L"--[[", L"]]");
            break;
        case SCLEX_COFFEESCRIPT:
            setStreamComment(L"###", L"###");
            break;
        case SCLEX_MATLAB:
            setStreamComment(L"%{", L"%}");
            break;
        case SCLEX_PYTHON:
            setStreamComment(L"_=\"\"\"", L"\"\"\"");
            break;
        // ------------------
        case SCLEX_CONTAINER:
            assert("SciCall_GetLexer() UNDEFINED!" && 0);
            [[fallthrough]];
        // ------------------
        case SCLEX_NULL:
        case SCLEX_APDL:
        case SCLEX_ASM:
        case SCLEX_BASH:
        case SCLEX_BATCH:
        case SCLEX_CMAKE:
        case SCLEX_CONF:
        case SCLEX_DIFF:
        case SCLEX_LATEX:
        case SCLEX_MAKEFILE:
        case SCLEX_MARKDOWN:
        case SCLEX_NIM:
        case SCLEX_PERL:
        case SCLEX_POWERSHELL:
        case SCLEX_PROPERTIES:
        case SCLEX_R:
        case SCLEX_REGISTRY:
        case SCLEX_RUBY:
        case SCLEX_TCL:
        case SCLEX_TOML:
        case SCLEX_VB:
        case SCLEX_VBSCRIPT:
        case SCLEX_YAML:
        default:
            setStreamComment(L"", L"");
            break;
        }
    }
}


bool Lexer_GetLineCommentStrg(LPWSTR pre_out, size_t maxlen)
{
    auto const setLineComment = [pre_out, maxlen](LPCWSTR pre, bool atStart) {
        StringCchCopy(pre_out, maxlen, pre);
        return atStart;
    };

    if (pre_out && maxlen) {

        switch (SciCall_GetLexer()) {
        case SCLEX_CPP:
        case SCLEX_D:
        case SCLEX_DART:
        case SCLEX_JSON:
        case SCLEX_KOTLIN:
        case SCLEX_PASCAL:
        case SCLEX_RUST:
            return setLineComment(L"//", false);
        case SCLEX_VB:
        case SCLEX_VBSCRIPT:
            return setLineComment(L"'", false);
        case SCLEX_AVS:
        case SCLEX_COFFEESCRIPT:
        case SCLEX_CONF:
        case SCLEX_NIM:
        case SCLEX_PHPSCRIPT:
        case SCLEX_R:
        case SCLEX_TCL:
        case SCLEX_TOML:
        case SCLEX_YAML:
            return setLineComment(L"#", true);
        case SCLEX_BASH:
        case SCLEX_CMAKE:
        case SCLEX_MAKEFILE:
        case SCLEX_PERL:
        case SCLEX_PYTHON:
        case SCLEX_POWERSHELL:
        case SCLEX_RUBY:
            return setLineComment(L"#", false);
        case SCLEX_ASM:
        case SCLEX_INNOSETUP:
        case SCLEX_NSIS: // "#" could also be used instead
        case SCLEX_PROPERTIES:
            return setLineComment(L";", true);
        case SCLEX_AHK:
        case SCLEX_AHK2:
        case SCLEX_AU3:
        case SCLEX_REGISTRY:
            return setLineComment(L";", false);
        case SCLEX_LUA:
        case SCLEX_SQL:
        case SCLEX_VHDL:
            return setLineComment(L"--", true);
        case SCLEX_BATCH:
            //return setLineComment(L":: ", true);
            return setLineComment(L"rem ", false);
        case SCLEX_LATEX:
        case SCLEX_MATLAB:
            return setLineComment(L"%", true);
        case SCLEX_APDL:
        case SCLEX_FORTRAN:
        case SCLEX_F77:
            return setLineComment(L"!", true);
        // ------------------
        case SCLEX_CONTAINER:
            assert("SciCall_GetLexer() UNDEFINED!" && 0);
            [[fallthrough]];
        // ------------------
        case SCLEX_NULL:
        case SCLEX_CSS:
        case SCLEX_DIFF:
        case SCLEX_MARKDOWN:
        case SCLEX_HTML: {
            int const cStyleBeg = SciCall_GetStyleIndexAt(Sci_GetLineStartPosition(SciCall_GetSelectionStart()));
            int const cStyleEnd = SciCall_GetStyleIndexAt(SciCall_GetSelectionEnd());
            if (((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HPHP_DEFAULT) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HPHP_OPERATOR)) || (std::min<int>(cStyleBeg, cStyleEnd) == SCE_HPHP_COMPLEX_VARIABLE) ||
                ((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HJ_START) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HJA_REGEX)))
                return setLineComment(L"//", false);
            if (((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HP_START) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HP_IDENTIFIER)) ||
                ((std::min<int>(cStyleBeg, cStyleEnd) >= SCE_HPA_START) && (std::max<int>(cStyleBeg, cStyleEnd) <= SCE_HPA_IDENTIFIER))) {
                return setLineComment(L"#", false);
            }
        }
        [[fallthrough]];
        case SCLEX_XML:
        default:
            return setLineComment(L"", false);
        }
    }
    return false;
}


//=============================================================================
//
//  Lexer_SetFoldingAvailability()
//
void Lexer_SetFoldingAvailability(PEDITLEXER pLexer) {
    switch (pLexer->lexerID) {
    case SCLEX_NULL:
    case SCLEX_CONTAINER:
    case SCLEX_BATCH:
    case SCLEX_CONF:
    case SCLEX_MAKEFILE:
    case SCLEX_MARKDOWN:
        FocusedView.CodeFoldingAvailable = false;
        break;
    default:
        FocusedView.CodeFoldingAvailable = true;
        break;
    }
}

//=============================================================================
//
//  Lexer_SetFoldingProperties()
//
void Lexer_SetFoldingProperties(bool active) {
    if (active) {
        SciCall_SetProperty("fold", "1");
        SciCall_SetProperty("fold.comment", "1");
        SciCall_SetProperty("fold.compact", "0");
        SciCall_SetProperty("fold.foldsyntaxbased", "1");

        SciCall_SetProperty("fold.html", "1");
        SciCall_SetProperty("fold.preprocessor", "1");
        SciCall_SetProperty("fold.cpp.comment.explicit", "0");
    } else {
        SciCall_SetProperty("fold", "0");
    }
}

//=============================================================================
//
//  Lexer_SetFoldingFocusedView()
//
void Lexer_SetFoldingFocusedView() {
    SciCall_SetProperty("fold", "0"); // disable folding by lexers
    SciCall_SetProperty("fold.comment", "1");
    SciCall_SetProperty("fold.compact", "0");
}

//=============================================================================
//
//  void Lexer_SetLexerSpecificProperties()
//
void Lexer_SetLexerSpecificProperties(const int lexerId) {
    switch (lexerId) {
    case SCLEX_CPP:
        SciCall_SetProperty("styling.within.preprocessor", "1");
        SciCall_SetProperty("lexer.cpp.track.preprocessor", "0");
        SciCall_SetProperty("lexer.cpp.update.preprocessor", "0");
        break;

    case SCLEX_PASCAL:
        SciCall_SetProperty("lexer.pascal.smart.highlighting", "1");
        break;

    case SCLEX_SQL:
        SciCall_SetProperty("fold.sql.at.else", "1");
        //SciCall_SetProperty("fold.sql.only.begin", "1");
        SciCall_SetProperty("sql.backslash.escapes", "1");
        SciCall_SetProperty("lexer.sql.backticks.identifier", "1");
        SciCall_SetProperty("lexer.sql.numbersign.comment", Settings2.LexerSQLNumberSignAsComment ? "1" : "0");
        //SciCall_SetProperty("lexer.sql.allow.dotted.word", "0");
        break;

    case SCLEX_MARKDOWN:
        SciCall_SetProperty("lexer.markdown.header.eolfill", "1");
        break;

    case SCLEX_NSIS:
        SciCall_SetProperty("nsis.ignorecase", "1");
        break;

    case SCLEX_CSS:
        SciCall_SetProperty("lexer.css.scss.language", "1");
        SciCall_SetProperty("lexer.css.less.language", "1");
        break;

    case SCLEX_JSON:
        //~SciCall_SetProperty("lexer.json.allow.comments", "1");
        SciCall_SetProperty("lexer.json.escape.sequence", "1");
        break;

    case SCLEX_JSON5:
        SciCall_SetProperty("lexer.json5.allow.comments", "1");
        SciCall_SetProperty("lexer.json5.escape.sequence", "1");
        break;

    case SCLEX_PYTHON:
        SciCall_SetProperty("tab.timmy.whinge.level", "1");
        SciCall_SetProperty("lexer.python.strings.f", "1");
        SciCall_SetProperty("lexer.python.literals.binary", "1");
        SciCall_SetProperty("lexer.python.strings.u", "1");
        SciCall_SetProperty("lexer.python.strings.b", "1");
        SciCall_SetProperty("lexer.python.strings.over.newline", "0");
        SciCall_SetProperty("lexer.python.unicode.identifiers", "1");
        SciCall_SetProperty("lexer.python.identifier.attributes", "0");
        break;

    case SCLEX_ASM:
        SciCall_SetProperty("lexer.asm.comment.delimiter", ";");
        SciCall_SetProperty("fold.asm.syntax.based", "1");
        SciCall_SetProperty("fold.asm.comment.multiline", "1");
        SciCall_SetProperty("fold.asm.comment.explicit", "0");
        SciCall_SetProperty("fold.asm.explicit.start", ";{");
        SciCall_SetProperty("fold.asm.explicit.end", ";}");
        SciCall_SetProperty("fold.asm.explicit.anywhere", "0");
        break;

    case SCLEX_BASH:
        SciCall_SetProperty("lexer.bash.styling.inside.string", "1");
        SciCall_SetProperty("lexer.bash.styling.inside.backticks", "1");
        SciCall_SetProperty("lexer.bash.styling.inside.parameter", "1");
        SciCall_SetProperty("lexer.bash.styling.inside.heredoc", "1");
        SciCall_SetProperty("lexer.bash.command.substitution", "1");
        SciCall_SetProperty("lexer.bash.nested.backticks", "1");
        SciCall_SetProperty("lexer.bash.special.parameter", "1");
        break;

    case SCLEX_D:
        SciCall_SetProperty("fold.d.syntax.based", "1");
        SciCall_SetProperty("fold.d.comment.multiline", "1");
        SciCall_SetProperty("fold.d.comment.explicit", "0");
        SciCall_SetProperty("fold.d.explicit.start", "//{");
        SciCall_SetProperty("fold.d.explicit.end", "//}");
        SciCall_SetProperty("fold.d.explicit.anywhere", "0");
        SciCall_SetProperty("lexer.d.fold.at.else", "1");
        break;

    case SCLEX_JULIA:
        SciCall_SetProperty("fold.julia.docstring", "1");
        SciCall_SetProperty("fold.julia.syntax.based", "1");
        SciCall_SetProperty("lexer.julia.highlight.typeannotation", "1");
        SciCall_SetProperty("lexer.julia.highlight.lexerror", "1");
        break;

    case SCLEX_KOTLIN:
        SciCall_SetProperty("fold", "1");
        SciCall_SetProperty("fold.comment", "1");
        break;

    case SCLEX_NIM:
        SciCall_SetProperty("lexer.nim.raw.strings.highlight.ident", "1");
        break;

    case SCLEX_VERILOG:
    case SCLEX_SYSVERILOG:
        SciCall_SetProperty("lexer.verilog.track.preprocessor", "1");
        SciCall_SetProperty("lexer.verilog.update.preprocessor", "1");
        SciCall_SetProperty("lexer.verilog.portstyling", "1");
        SciCall_SetProperty("lexer.verilog.allupperkeywords", "1");
        break;

    case SCLEX_XML:
        SciCall_SetProperty("lexer.xml.allow.scripts", "1");
        break;

    default:
        break;
    }
}
