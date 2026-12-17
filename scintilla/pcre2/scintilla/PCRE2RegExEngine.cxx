// encoding: UTF-8
/**
 * @file  PCRE2RegExEngine.cxx
 * @brief integrate PCRE2 regex engine for Scintilla library
 *        (Scintilla Lib is copyright 1998-2017 by Neil Hodgson <neilh@scintilla.org>)
 *
 *        uses PCRE2 - Perl Compatible Regular Expressions (version: ../version.txt)
 *        https://github.com/PCRE2Project/pcre2
 *
 *        Replaces Oniguruma (archived April 2025)
 *
 * @autor Rainer Kottenhoff (RaiKoHoff)
 *
 */

#ifdef SCI_OWNREGEX

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#define VC_EXTRALEAN 1
#define NOMINMAX 1
#include <windows.h>

#include "Geometry.h"
#include "Platform.h"
#include "Scintilla.h"
#include "ScintillaTypes.h"
#include "ILexer.h"
#include "SplitVector.h"
#include "Partitioning.h"
#include "CellBuffer.h"
#include "CaseFolder.h"
#include "RunStyles.h"
#include "Decoration.h"
#include "CharClassify.h"
#include "CharacterCategoryMap.h"
#include "Document.h"

// ---------------------------------------------------------------
#ifndef PCRE2_CODE_UNIT_WIDTH
#define PCRE2_CODE_UNIT_WIDTH 8
#endif
#ifndef PCRE2_STATIC
#define PCRE2_STATIC
#endif
#include "../src/pcre2.h"
// ---------------------------------------------------------------

using namespace Scintilla;
using namespace Scintilla::Internal;

#define SciPos(pos)     static_cast<Sci::Position>(pos)

// ============================================================================
// ***   PCRE2 configuration   ***
// ============================================================================



// ============================================================================
// ============================================================================

class PCRE2RegExEngine : public RegexSearchBase
{
public:

  explicit PCRE2RegExEngine(CharClassify* /*charClassTable*/)
    : m_CompileOptions(PCRE2_UTF | PCRE2_UCP | PCRE2_MULTILINE | PCRE2_USE_OFFSET_LIMIT)
    , m_CompiledPattern(nullptr)
    , m_MatchData(nullptr)
    , m_CompileContext(nullptr)
    , m_MatchContext(nullptr)
    , m_ContextInitializationFailed(false)
    , m_ErrorInfo()
    , m_MatchPos(-1)
    , m_MatchLen(0)
  {
    m_CompileContext = pcre2_compile_context_create(nullptr);
    if (!m_CompileContext || pcre2_set_newline(m_CompileContext, PCRE2_NEWLINE_ANYCRLF) != 0) {
      m_ContextInitializationFailed = true;
    }

    m_MatchContext = pcre2_match_context_create(nullptr);
    if (!m_MatchContext
        || pcre2_set_match_limit(m_MatchContext, 10000000) != 0
        || pcre2_set_depth_limit(m_MatchContext, 10000000) != 0) {
      m_ContextInitializationFailed = true;
    }
  }

  ~PCRE2RegExEngine() override
  {
    clear();
    if (m_MatchContext) {
      pcre2_match_context_free(m_MatchContext);
      m_MatchContext = nullptr;
    }
    if (m_CompileContext) {
      pcre2_compile_context_free(m_CompileContext);
      m_CompileContext = nullptr;
    }
  }

  Sci::Position FindText(Document* doc, Sci::Position minPos, Sci::Position maxPos, const char* pattern,
      bool caseSensitive, bool word, bool wordStart, Scintilla::FindOption searchFlags, Sci::Position *length) override;

  const char* SubstituteByPosition(Document* doc, const char* text, Sci::Position* length) override;

private:

  void clear();

  std::string translateRegExpr(const std::string & regExprStr, bool wholeWord, bool wordStart);

  std::string convertReplExpr(const std::string & replStr);

  void appendCapture(Document* doc, int groupNumber);

private:

  std::string m_RegExprStrg;

  uint32_t               m_CompileOptions;
  pcre2_code*            m_CompiledPattern;
  pcre2_match_data*      m_MatchData;
  pcre2_compile_context* m_CompileContext;
  pcre2_match_context*   m_MatchContext;
  bool                   m_ContextInitializationFailed;

  char                   m_ErrorInfo[256];

  Sci::Position          m_MatchPos;
  Sci::Position          m_MatchLen;
  std::string m_SubstBuffer;

};

// ============================================================================

RegexSearchBase *Scintilla::Internal::CreateRegexSearch(CharClassify *charClassTable)
{
  return new PCRE2RegExEngine(charClassTable);
}

// ============================================================================



// ============================================================================
//   Some Helpers
// ============================================================================


/******************************************************************************
*
*  UnSlash functions
*  Mostly taken from SciTE, (c) Neil Hodgson, http://www.scintilla.org
*
* Is the character an octal digit?
*/
constexpr bool IsOctalDigit(char ch)
{
  return ((ch >= '0') && (ch <= '7'));
}
// ----------------------------------------------------------------------------

/**
* If the character is an hex digit, get its value.
*/
constexpr int GetHexDigit(char ch)
{
  if ((ch >= '0') && (ch <= '9')) {
    return (ch - '0');
  }
  if ((ch >= 'A') && (ch <= 'F')) {
    return (ch - 'A' + 10);
  }
  if ((ch >= 'a') && (ch <= 'f')) {
    return (ch - 'a' + 10);
  }
  return -1;
}
// ----------------------------------------------------------------------------


// Whole-word search: an unescaped '.' outside a character class matches a word character only.
static std::string DotToWordChar(const std::string& pattern)
{
  std::string result;
  result.reserve(pattern.length() + 16);
  bool inClass = false;
  for (size_t i = 0; i < pattern.length(); ++i) {
    char const ch = pattern[i];
    if (ch == '\\' && (i + 1) < pattern.length()) {
      result.push_back(ch);
      result.push_back(pattern[++i]);
      continue;
    }
    if (inClass) {
      inClass = (ch != ']');
    }
    else if (ch == '[') {
      inClass = true;
      result.push_back(ch);
      // a leading ']' (after an optional '^') is a literal class member
      if ((i + 1) < pattern.length() && pattern[i + 1] == '^') {
        result.push_back(pattern[++i]);
      }
      if ((i + 1) < pattern.length() && pattern[i + 1] == ']') {
        result.push_back(pattern[++i]);
      }
      continue;
    }
    else if (ch == '.') {
      result.append(R"(\w)");
      continue;
    }
    result.push_back(ch);
  }
  return result;
}
// ----------------------------------------------------------------------------



// ============================================================================
//   private methods
// ============================================================================


void PCRE2RegExEngine::clear()
{
  m_RegExprStrg.clear();
  if (m_MatchData) {
    pcre2_match_data_free(m_MatchData);
    m_MatchData = nullptr;
  }
  if (m_CompiledPattern) {
    pcre2_code_free(m_CompiledPattern);
    m_CompiledPattern = nullptr;
  }
  m_MatchPos = -1;
  m_MatchLen = 0;
}

void PCRE2RegExEngine::appendCapture(Document* doc, int groupNumber)
{
  if (groupNumber < 0 || static_cast<uint32_t>(groupNumber) >= pcre2_get_ovector_count(m_MatchData)) {
    return;
  }
  PCRE2_SIZE const* const ovector = pcre2_get_ovector_pointer(m_MatchData);
  PCRE2_SIZE const beg = ovector[2 * groupNumber];
  if (beg == PCRE2_UNSET) {
    return;  // group did not participate in the match
  }
  auto const len = SciPos(ovector[2 * groupNumber + 1]) - SciPos(beg);
  m_SubstBuffer.append(doc->RangePointer(SciPos(beg), len), static_cast<size_t>(len));
}
// ============================================================================


/**
 * Find text in document, supporting both forward and backward
 * searches (just pass minPos > maxPos to do a backward search)
 * Has not been tested with backwards DBCS searches yet.
 */
Sci::Position PCRE2RegExEngine::FindText(Document* doc, Sci::Position minPos, Sci::Position maxPos, const char *pattern,
                                         bool caseSensitive, bool word, bool wordStart, Scintilla::FindOption searchFlags, Sci::Position *length)
{
  m_MatchPos = SciPos(-1);
  m_MatchLen = 0;

  if (!pattern || !*pattern) {
    *length = 0;
    return SciPos(-1);
  }

  if (m_ContextInitializationFailed) throw RegexError();

  bool const findForward = (minPos <= maxPos);
  int const increment = findForward ? 1 : -1;
  // Range endpoints should not be inside DBCS characters, but just in case, move them.
  minPos = doc->MovePositionOutsideChar(minPos, increment, true);
  maxPos = doc->MovePositionOutsideChar(maxPos, -increment, true);

  Sci::Position const rangeBeg = (findForward) ? minPos : maxPos;
  Sci::Position const rangeEnd = (findForward) ? maxPos : minPos;
  //Sci::Position const rangeLen = (rangeEnd - rangeBeg);

  // --- Build compile options ---
  // PCRE2_MULTILINE: ^/$ match at line boundaries
  // PCRE2_USE_OFFSET_LIMIT: enables pcre2_set_offset_limit() on the match context;
  //   set unconditionally so the bit is part of the recompile cache key and
  //   forward/backward share one compiled pattern.
  // Newline convention (ANYCRLF) is set on m_CompileContext, not here
  uint32_t compileOptions = PCRE2_UTF | PCRE2_UCP | PCRE2_MULTILINE | PCRE2_USE_OFFSET_LIMIT;

  if (!caseSensitive) {
    compileOptions |= PCRE2_CASELESS;
  }
  if (FlagSet(searchFlags, FindOption::DotMatchAll)) {
    compileOptions |= PCRE2_DOTALL;  // Note: Oniguruma called this MULTILINE
  }

  std::string const sRegExprStrg = translateRegExpr(pattern, word, wordStart);

  bool const recompileRequired = (m_CompiledPattern == nullptr) || (m_CompileOptions != compileOptions)
                                || (m_RegExprStrg != sRegExprStrg);

  if (recompileRequired) {
    clear();
    m_RegExprStrg = sRegExprStrg;
    m_CompileOptions = compileOptions;
    m_ErrorInfo[0] = '\0';

    try {
      int errorcode = 0;
      PCRE2_SIZE erroroffset = 0;
      m_CompiledPattern = pcre2_compile(
        reinterpret_cast<PCRE2_SPTR>(m_RegExprStrg.c_str()),
        m_RegExprStrg.length(),
        m_CompileOptions,
        &errorcode,
        &erroroffset,
        m_CompileContext  // newline convention set to ANYCRLF
      );

      if (!m_CompiledPattern) {
        pcre2_get_error_message(errorcode, reinterpret_cast<PCRE2_UCHAR*>(m_ErrorInfo), sizeof(m_ErrorInfo));
        OutputDebugStringA("PCRE2 compile error: ");
        OutputDebugStringA(m_ErrorInfo);
        OutputDebugStringA("\n");
        clear();
        throw RegexError();   // signals SC_STATUS_WARN_REGEX via Editor::FindText catch
      }

      m_MatchData = pcre2_match_data_create_from_pattern(m_CompiledPattern, nullptr);

      // JIT compile for performance (silently ignored if JIT not available)
      pcre2_jit_compile(m_CompiledPattern, PCRE2_JIT_COMPLETE);
    }
    catch (RegexError &) {
      throw;   // already a regex warning — re-raise unchanged
    }
    catch (...) {
      clear();
      throw RegexError();
    }
  }

  // ---  search document range for pattern match   ---
  // !!! Performance issue: Scintilla: moving Gap needs memcopy - high costs for find/replace in large document
  auto const docBegPtr = reinterpret_cast<PCRE2_SPTR>(doc->BufferPointer());
  auto const docLen = static_cast<PCRE2_SIZE>(doc->Length());

  try {
    // Match options
    // Note: Oniguruma's ONIG_OPTION_NOT_BEGIN_STRING/NOT_END_STRING controlled
    // \A/\z anchors. PCRE2 has no equivalent, but since the subject IS the full
    // document buffer, \A and \z naturally match at doc start/end — no flags needed.
    // Do NOT use PCRE2_NOTBOL/PCRE2_NOTEOL — those control ^/$ which is handled
    // correctly by PCRE2_MULTILINE.
    uint32_t matchOptions = PCRE2_NO_UTF_CHECK;

    // A match must lie inside [rangeBeg, rangeEnd]: callers such as Replace All in Selection
    // use the returned end unclamped. The offset limit stops the scan at the last allowed start.
    pcre2_set_offset_limit(m_MatchContext, static_cast<PCRE2_SIZE>(rangeEnd));

    if (findForward) {
      // --- Forward search ---
      Sci::Position searchStart = rangeBeg;
      while (searchStart <= rangeEnd) {
        int const rc = pcre2_match(
          m_CompiledPattern,
          docBegPtr,
          docLen,
          static_cast<PCRE2_SIZE>(searchStart),
          matchOptions,
          m_MatchData,
          m_MatchContext
        );

        if (rc == PCRE2_ERROR_NOMATCH) {
          break;
        }
        if (rc < 0) {
          pcre2_get_error_message(rc, reinterpret_cast<PCRE2_UCHAR*>(m_ErrorInfo), sizeof(m_ErrorInfo));
          OutputDebugStringA("PCRE2 match error: ");
          OutputDebugStringA(m_ErrorInfo);
          OutputDebugStringA("\n");
          throw RegexError();   // e.g. match/depth limit: report, don't show "not found"
        }

        PCRE2_SIZE const* const ovector = pcre2_get_ovector_pointer(m_MatchData);
        Sci::Position const pos = SciPos(ovector[0]);
        Sci::Position const matchEnd = SciPos(ovector[1]);
        if (matchEnd <= rangeEnd) {
          m_MatchPos = pos;
          m_MatchLen = matchEnd - pos;
          break;
        }

        // The match runs past the range end: look for one starting at a later character.
        Sci::Position const nextSearchStart = doc->MovePositionOutsideChar(pos + 1, 1, true);
        if (nextSearchStart <= pos) break;
        searchStart = nextSearchStart;
      }
    }
    else {
      // PCRE2 has no native backward search. Try each start position downward
      // from the range end, so overlapping matches and constructs such as \K
      // respect the range. PCRE2_ANCHORED at match time rules out the JIT path:
      // stopping at the first match keeps the cost at the distance to it.
      Sci::Position searchStart = rangeEnd;
      while (searchStart >= rangeBeg) {
        int const rc = pcre2_match(
          m_CompiledPattern,
          docBegPtr,
          docLen,
          static_cast<PCRE2_SIZE>(searchStart),
          matchOptions | PCRE2_ANCHORED,
          m_MatchData,
          m_MatchContext
        );

        if (rc < 0 && rc != PCRE2_ERROR_NOMATCH) throw RegexError();  // e.g. match/depth limit
        if (rc > 0) {
          // m_MatchData keeps this match's captures for SubstituteByPosition.
          PCRE2_SIZE const* const ovector = pcre2_get_ovector_pointer(m_MatchData);
          Sci::Position const pos = SciPos(ovector[0]);
          Sci::Position const matchEnd = SciPos(ovector[1]);
          if ((pos >= rangeBeg) && (pos <= rangeEnd) && (matchEnd <= rangeEnd)) {
            m_MatchPos = pos;
            m_MatchLen = matchEnd - pos;
            break;
          }
        }

        // the document start maps to itself, which ends the loop
        Sci::Position const prevSearchStart = doc->MovePositionOutsideChar(searchStart - 1, -1, true);
        if (prevSearchStart >= searchStart) break;
        searchStart = prevSearchStart;
      }
    }
  }
  catch (...) {
    m_MatchPos = SciPos(-1);
    m_MatchLen = 0;
    throw RegexError();   // signals SC_STATUS_WARN_REGEX via Editor::FindText catch
  }

  //NOTE: potential 64-bit-size issue at interface here:
  *length = m_MatchLen;
  return m_MatchPos;
}
// ============================================================================



// ============================================================================


const char* PCRE2RegExEngine::SubstituteByPosition(Document* doc, const char* text, Sci::Position* length)
{
  if (m_MatchPos < 0) {
    *length = SciPos(-1);
    return nullptr;
  }
  std::string sText(text, *length);
  std::string const & rawReplStrg = convertReplExpr(sText);

  m_SubstBuffer.clear();

  uint32_t const ovecCount = pcre2_get_ovector_count(m_MatchData);

  for (size_t j = 0; j < rawReplStrg.length(); ++j)
  {
    bool bReplaced = false;
    if ((rawReplStrg[j] == '$') || (rawReplStrg[j] == '\\'))
    {
      if ((rawReplStrg[j + 1] >= '0') && (rawReplStrg[j + 1] <= '9'))
      {
        // group # limit = 99 / TODO: allow for arbitrary number of groups/regions

        bool const digit2nd = ((rawReplStrg[j + 2] >= '0') && (rawReplStrg[j + 2] <= '9')) && (ovecCount > 10);
        int const grpNum = digit2nd ? (rawReplStrg[j + 1] - '0') * 10 + (rawReplStrg[j + 2] - '0') : (rawReplStrg[j + 1] - '0');
        appendCapture(doc, grpNum);
        bReplaced = true;
        j += digit2nd ? 2 : 1;
      }
      else if (rawReplStrg[j] == '$')
      {
        size_t k = ((rawReplStrg[j + 1] == '+') && (rawReplStrg[j + 2] == '{')) ? (j + 3) : ((rawReplStrg[j + 1] == '{') ? (j + 2) : 0);
        if (k > 0) {
          // named group replacement
          size_t const nameStart = k;
          while (k < rawReplStrg.length() && rawReplStrg[k] != '}') { ++k; }
          if (k < rawReplStrg.length() && k > nameStart)
          {
            // PCRE2 decides which names are valid (letters, digits, '_')
            std::string const name(rawReplStrg, nameStart, k - nameStart);
            int const grpNum = pcre2_substring_number_from_name(
              m_CompiledPattern, reinterpret_cast<PCRE2_SPTR>(name.c_str()));
            appendCapture(doc, grpNum);
            bReplaced = true;
            j = k;
          }
        }
      }
      else if ((rawReplStrg[j + 1] == '$') || (rawReplStrg[j + 1] == '\\')) {
        ++j; //  '\$' -> '$' or '\\' -> '\'
      }
    }
    if (!bReplaced) { m_SubstBuffer.push_back(rawReplStrg[j]); }
  }

  //NOTE: potential 64-bit-size issue at interface here:
  *length = SciPos(m_SubstBuffer.length());
  return m_SubstBuffer.c_str();
}
// ============================================================================



// ============================================================================
//
// private methods

std::string PCRE2RegExEngine::translateRegExpr(const std::string & regExprStr, bool wholeWord, bool wordStart)
{
  std::string	transRegExpr;

  if (wholeWord || wordStart) {      // push '\b' at the begin of regexpr
    transRegExpr.push_back('\\');
    transRegExpr.push_back('b');
    transRegExpr.append(regExprStr);
    if (wholeWord) {               // push '\b' at the end of regexpr
      transRegExpr.push_back('\\');
      transRegExpr.push_back('b');
    }
    transRegExpr = DotToWordChar(transRegExpr);
  }
  else {
    transRegExpr.append(regExprStr);
  }

  // Single-pass translation of PCRE2-incompatible escape sequences:
  // - \< \> word boundaries → lookaround equivalents
  // - \uHHHH → \x{HHHH} Unicode escapes
  // PCRE2 \h and \H are native (horizontal whitespace) — no translation needed.
  {
    std::string result;
    result.reserve(transRegExpr.length() + 32);
    for (size_t i = 0; i < transRegExpr.length(); ++i) {
      if (transRegExpr[i] == '\\' && (i + 1) < transRegExpr.length()) {
        if (transRegExpr[i + 1] == '\\') {
          // escaped backslash — copy both and skip
          result.push_back('\\');
          result.push_back('\\');
          ++i;
        }
        else if (transRegExpr[i + 1] == '<') {
          result.append(R"((?<!\w)(?=\w))");  // word begin
          ++i;
        }
        else if (transRegExpr[i + 1] == '>') {
          result.append(R"((?<=\w)(?!\w))");  // word end
          ++i;
        }
        else if (transRegExpr[i + 1] == 'u' &&
                 (i + 5) < transRegExpr.length() &&
                 GetHexDigit(transRegExpr[i + 2]) >= 0 &&
                 GetHexDigit(transRegExpr[i + 3]) >= 0 &&
                 GetHexDigit(transRegExpr[i + 4]) >= 0 &&
                 GetHexDigit(transRegExpr[i + 5]) >= 0)
        {
          result.append("\\x{");
          result.push_back(transRegExpr[i + 2]);
          result.push_back(transRegExpr[i + 3]);
          result.push_back(transRegExpr[i + 4]);
          result.push_back(transRegExpr[i + 5]);
          result.push_back('}');
          i += 5;
        }
        else {
          result.push_back(transRegExpr[i]);
        }
      }
      else {
        result.push_back(transRegExpr[i]);
      }
    }
    transRegExpr = result;
  }

  return transRegExpr;
}
// ----------------------------------------------------------------------------


std::string PCRE2RegExEngine::convertReplExpr(const std::string& replStr)
{
  std::string	convReplExpr;

  for (size_t i = 0; i < replStr.length(); ++i) {
    char ch = replStr[i];
    if (ch == '\\') {
      if (i + 1 >= replStr.length()) {
        convReplExpr.push_back('\\');
        break;
      }
      ch = replStr[++i]; // next char
      if (ch >= '1' && ch <= '9') {
        // former behavior convenience:
        // change "\\<n>" to deelx's group reference ($<n>)
        convReplExpr.push_back('$');
        convReplExpr.push_back(ch);
        continue;
      }
      switch (ch) {
        // check for escape seq:
      case 'a':
        convReplExpr.push_back('\a');
        break;
      case 'b':
        convReplExpr.push_back('\b');
        break;
      case 'f':
        convReplExpr.push_back('\f');
        break;
      case 'n':
        convReplExpr.push_back('\n');
        break;
      case 'r':
        convReplExpr.push_back('\r');
        break;
      case 't':
        convReplExpr.push_back('\t');
        break;
      case 'v':
        convReplExpr.push_back('\v');
        break;
      case '\\':
        convReplExpr.push_back('\\'); // preserve escd "\"
        convReplExpr.push_back('\\');
        break;
      case 'x':
      case 'u':
        {
          // exactly 2 (\x) or 4 (\u) hex digits; i stays on the last consumed character
          size_t const hexLength = (ch == 'x') ? 2 : 4;
          WCHAR val = 0;
          bool valid = (i + hexLength) < replStr.length();
          for (size_t k = 0; valid && k < hexLength; ++k) {
            int const hex = GetHexDigit(replStr[i + 1 + k]);
            valid = (hex >= 0);
            val = static_cast<WCHAR>((val * 16) + hex);
          }
          char buf[8] = {};
          int const convertedLength = (valid && val != 0)
            ? WideCharToMultiByte(CP_UTF8, 0, &val, 1, buf, static_cast<int>(sizeof(buf)), nullptr, nullptr)
            : 0;
          if (convertedLength > 0) {
            convReplExpr.append(buf, static_cast<size_t>(convertedLength));
            i += hexLength;
          }
          else {
            convReplExpr.push_back(ch); // unknown hex seq
          }
        }
        break;

      default: // unknown ctrl seq
          convReplExpr.push_back('\\'); // revert
          convReplExpr.push_back(ch);
        break;
      }
    }
    else {
      convReplExpr.push_back(ch);
    }
  } //for

  return convReplExpr;
}
// ============================================================================




// ============================================================================
// ============================================================================


class SimplePCRE2Engine
{
public:

  SimplePCRE2Engine()
    : m_CompileOptions(0)
    , m_CompiledPattern(nullptr)
    , m_MatchData(nullptr)
    , m_CompileContext(nullptr)
    , m_ContextInitializationFailed(false)
    , m_ErrorInfo()
  {
    m_CompileContext = pcre2_compile_context_create(nullptr);
    if (!m_CompileContext || pcre2_set_newline(m_CompileContext, PCRE2_NEWLINE_ANYCRLF) != 0) {
      m_ContextInitializationFailed = true;
    }
  }

  ~SimplePCRE2Engine() noexcept
  {
    if (m_MatchData) {
      pcre2_match_data_free(m_MatchData);
    }
    if (m_CompiledPattern) {
      pcre2_code_free(m_CompiledPattern);
    }
    if (m_CompileContext) {
      pcre2_compile_context_free(m_CompileContext);
    }
  }

  // non-copyable
  SimplePCRE2Engine(const SimplePCRE2Engine&) = delete;
  SimplePCRE2Engine& operator=(const SimplePCRE2Engine&) = delete;

  ptrdiff_t Find(const char *pattern, const char *document, const bool caseSensitive, int *matchLen_out = nullptr);

private:

  std::string         m_CachedPattern;
  uint32_t            m_CompileOptions;
  pcre2_code*         m_CompiledPattern;
  pcre2_match_data*   m_MatchData;
  pcre2_compile_context* m_CompileContext;
  bool                   m_ContextInitializationFailed;

  char                m_ErrorInfo[256];

};
// ============================================================================


// Translate \< \> word boundaries to PCRE2 lookaround equivalents
static std::string TranslateSimplePattern(const char* pattern, size_t patternLen)
{
  std::string result;
  result.reserve(patternLen + 32);
  for (size_t i = 0; i < patternLen; ++i) {
    if (pattern[i] == '\\' && (i + 1) < patternLen) {
      if (pattern[i + 1] == '\\') {
        result.push_back('\\');
        result.push_back('\\');
        ++i;
      }
      else if (pattern[i + 1] == '<') {
        result.append(R"((?<!\w)(?=\w))");
        ++i;
      }
      else if (pattern[i + 1] == '>') {
        result.append(R"((?<=\w)(?!\w))");
        ++i;
      }
      else {
        result.push_back(pattern[i]);
      }
    }
    else {
      result.push_back(pattern[i]);
    }
  }
  return result;
}


ptrdiff_t SimplePCRE2Engine::Find(const char* pattern, const char* document, const bool caseSensitive, int* matchLen_out /*=nullptr*/)
{
  if (!pattern || !*pattern) {
    return ptrdiff_t(-1);
  }
  if (!document || !*document) {
    return ptrdiff_t(-1);
  }
  if (m_ContextInitializationFailed) {
    return ptrdiff_t(-666);
  }

  auto const patternLen = strlen(pattern);
  auto const stringLen = strlen(document);

  // Build compile options (newline convention set on m_CompileContext)
  uint32_t compileOptions = PCRE2_UTF | PCRE2_UCP | PCRE2_MULTILINE;
  if (!caseSensitive) {
    compileOptions |= PCRE2_CASELESS;
  }

  try {
    // Recompile only if pattern or options changed
    std::string translatedPattern = TranslateSimplePattern(pattern, patternLen);

    bool const bReCompile = (m_CompiledPattern == nullptr)
                            || (m_CompileOptions != compileOptions)
                            || (m_CachedPattern != translatedPattern);

    if (bReCompile) {
      if (m_MatchData) {
        pcre2_match_data_free(m_MatchData);
        m_MatchData = nullptr;
      }
      if (m_CompiledPattern) {
        pcre2_code_free(m_CompiledPattern);
        m_CompiledPattern = nullptr;
      }

      m_CachedPattern = translatedPattern;
      m_CompileOptions = compileOptions;
      m_ErrorInfo[0] = '\0';

      int errorcode = 0;
      PCRE2_SIZE erroroffset = 0;
      m_CompiledPattern = pcre2_compile(
        reinterpret_cast<PCRE2_SPTR>(m_CachedPattern.c_str()),
        m_CachedPattern.length(),
        m_CompileOptions,
        &errorcode,
        &erroroffset,
        m_CompileContext
      );

      if (!m_CompiledPattern) {
        pcre2_get_error_message(errorcode, reinterpret_cast<PCRE2_UCHAR*>(m_ErrorInfo), sizeof(m_ErrorInfo));
        OutputDebugStringA("PCRE2 compile error (Simple): ");
        OutputDebugStringA(m_ErrorInfo);
        OutputDebugStringA("\n");
        m_CachedPattern.clear();
        return ptrdiff_t(-111);
      }

      m_MatchData = pcre2_match_data_create_from_pattern(m_CompiledPattern, nullptr);

      // JIT compile for performance
      pcre2_jit_compile(m_CompiledPattern, PCRE2_JIT_COMPLETE);
    }

    // Execute match
    int rc = pcre2_match(
      m_CompiledPattern,
      reinterpret_cast<PCRE2_SPTR>(document),
      stringLen,
      0,              // start at beginning
      PCRE2_NO_UTF_CHECK,
      m_MatchData,
      nullptr         // default match context
    );

    ptrdiff_t matchPos = ptrdiff_t(-1);
    ptrdiff_t matchLen = ptrdiff_t(0);

    if (rc > 0) // found
    {
      PCRE2_SIZE* ovector = pcre2_get_ovector_pointer(m_MatchData);
      matchPos = static_cast<ptrdiff_t>(ovector[0]);
      matchLen = static_cast<ptrdiff_t>(ovector[1]) - matchPos;
    }
    else if (rc < 0 && rc != PCRE2_ERROR_NOMATCH)
    {
      pcre2_get_error_message(rc, reinterpret_cast<PCRE2_UCHAR*>(m_ErrorInfo), sizeof(m_ErrorInfo));
      OutputDebugStringA("PCRE2 match error (Simple): ");
      OutputDebugStringA(m_ErrorInfo);
      OutputDebugStringA("\n");
      matchPos = ptrdiff_t(-3);
    }

    if (matchLen_out) {
      *matchLen_out = static_cast<int>(matchLen);
    }
    return matchPos;
  }
  catch (...) {
    return ptrdiff_t(-666);
  }
}
// ============================================================================

extern "C"
#ifdef SCINTILLA_DLL
__declspec(dllexport)
#endif
ptrdiff_t WINAPI RegExFind(const char *pchPattern, const char *pchText, const bool caseSensitive, int *matchLen_out) {

  // Static cached engine: pattern is compiled once, reused across calls.
  // Only recompiles when pattern or options change.
  static SimplePCRE2Engine s_Engine;

  return s_Engine.Find(pchPattern, pchText, caseSensitive, matchLen_out);
}
// ============================================================================

#endif //SCI_OWNREGEX
