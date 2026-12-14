// encoding: UTF-8
// Scintilla source code edit control
/** @file LexCSV.cxx
** Rainbow clouring for CSV files
** Written by RaiKoHoff
**/

#include <string>
#include <assert.h>
#include <map>
//
#include "ILexer.h"
#include "Scintilla.h"
#include "StringCopy.h"
#include "PropSetSimple.h"
#include "LexAccessor.h"
#include "Accessor.h"
#include "StyleContext.h"
#include "LexerModule.h"
#include "DefaultLexer.h"
#include "OptionSet.h"
#include "WordList.h"
//
#include "CharSetX.h"
#include "SciXLexer.h"


using namespace Lexilla;
using namespace Scintilla;

namespace
{
// Use an unnamed namespace to protect the functions and classes from name conflicts

enum delim : unsigned int { eComma = 0, eSemic, eTab, ePipe, eMax };
static int const DelimList[eMax] = { ',',  ';',  '\t',  '|' };

// =================================================================================

struct OptionsCSV
{
    bool fold;
    bool foldCompact;
    OptionsCSV() 
        : fold(true)
        , foldCompact(true)
    { }
};

static const char* const csvWordLists[] =
{
    nullptr
};

struct OptionSetCSV : public OptionSet<OptionsCSV>
{
    OptionSetCSV()
    {
        DefineProperty("fold", &OptionsCSV::fold);
        DefineProperty("fold.compact", &OptionsCSV::foldCompact);

        DefineWordListSets(csvWordLists);
    }
};

LexicalClass lexicalClasses[] =
{
    // Lexer CSV SCLEX_CSV SCE_CSV_:
    0,  "SCE_CSV_DEFAULT",        "default",       "Default",
    1,  "SCE_CSV_COLUMN_0",       "col_0",         "Column 0",
    2,  "SCE_CSV_COLUMN_1",       "col_1",         "Column 1",
    3,  "SCE_CSV_COLUMN_2",       "col_2",         "Column 2",
    4,  "SCE_CSV_COLUMN_3",       "col_3",         "Column 3",
    5,  "SCE_CSV_COLUMN_4",       "col_4",         "Column 4",
    6,  "SCE_CSV_COLUMN_5",       "col_5",         "Column 5",
    7,  "SCE_CSV_COLUMN_6",       "col_6",         "Column 6",
    8,  "SCE_CSV_COLUMN_7",       "col_7",         "Column 7",
    9,  "SCE_CSV_COLUMN_8",       "col_8",         "Column 8",
    10, "SCE_CSV_COLUMN_9",       "col_9",         "Column 9",
};


} // end of namespace

class LexerCSV : public DefaultLexer
{

    WordList keywords;

    OptionsCSV options;
    OptionSetCSV osCSV;

    int lastDelimiter = 0;

public:
    LexerCSV()
        : DefaultLexer("CSV", SCLEX_CSV, lexicalClasses, ELEMENTS(lexicalClasses))
    { }

    virtual ~LexerCSV() { }

    void SCI_METHOD Release() override
    {
        delete this;
    }

    int SCI_METHOD Version() const override
    {
        return lvRelease5;
    }

    const char* SCI_METHOD PropertyNames() override
    {
        return osCSV.PropertyNames();
    }

    int SCI_METHOD PropertyType(const char* name) override
    {
        return osCSV.PropertyType(name);
    }

    const char* SCI_METHOD PropertyGet(const char* name) override
    {
        return osCSV.PropertyGet(name);
    }

    const char* SCI_METHOD DescribeProperty(const char* name) override
    {
        return osCSV.DescribeProperty(name);
    }


    const char* SCI_METHOD DescribeWordListSets() override
    {
        return osCSV.DescribeWordListSets();
    }

    void* SCI_METHOD PrivateCall(int, void*) override
    {
        return nullptr;
    }

    int SCI_METHOD LineEndTypesSupported() override
    {
        return SC_LINE_END_TYPE_DEFAULT;
    }

    int SCI_METHOD PrimaryStyleFromStyle(int style) override
    {
        return style;
    }

    static ILexer5* LexerFactoryCSV()
    {
        return new LexerCSV();
    }

    // --------------------------------------------------------------------------

    Sci_Position SCI_METHOD PropertySet(const char* key, const char* val) override;
    Sci_Position SCI_METHOD WordListSet(int n, const char* wl) override;
    void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position length, int initStyle, IDocument* pAccess) override;
    void SCI_METHOD Fold(Sci_PositionU startPos, Sci_Position length, int initStyle, IDocument* pAccess) override;

};


Sci_Position SCI_METHOD LexerCSV::PropertySet(const char* key, const char* val)
{
    if (osCSV.PropertySet(&options, key, val))
    {
        return 0;
    }
    return -1;
}


Sci_Position SCI_METHOD LexerCSV::WordListSet(int n, const char* wl)
{
    WordList* wordListN = nullptr;

    switch (n)
    {
    case 0:
        wordListN = &keywords;
        break;
    }

    Sci_Position firstModification = -1;

    if (wordListN) {
        if (wordListN->Set(wl)) {
            firstModification = 0;
        }
    }
    return firstModification;
}
// ----------------------------------------------------------------------------

constexpr bool IsSingleQuoteChar(const int ch) noexcept
{
    return (ch == '\'');
}
// ----------------------------------------------------------------------------

constexpr bool IsDoubleQuoteChar(const int ch) noexcept
{
    return (ch == '"');
}
// ----------------------------------------------------------------------------

constexpr unsigned int IsDelimiter(const int ch) noexcept
{
    for (unsigned int i = 0; i < eMax; ++i)
    {
        if (DelimList[i] == ch)
        {
            return i;
        }
    }
    return eMax;
}
// ----------------------------------------------------------------------------


constexpr Sci_PositionU CountCharOccTillLineEnd(StyleContext& sc, const Sci_PositionU endPos)
{
	Sci_Position i = 0;
	Sci_PositionU count = 0;
	while (((sc.currentPos + i) < endPos) && !IsNewline(sc.GetRelative(i)))
	{
		if (sc.GetRelative(++i) == sc.ch) { ++count; };
	}
	return count;
}
// ----------------------------------------------------------------------------


// quote state of the current line
struct QuoteState
{
	bool isInSQString = false;
	bool isInDQString = false;
	bool isAtFieldStart = true;
	Sci_Position aheadSQ = -1; // single quotes till line end, -1: line not scanned
	Sci_Position aheadDQ = -1;
};
// ----------------------------------------------------------------------------


// quotes like sc.ch between the current one and the line end; must see every such quote, so a line is scanned once
static inline Sci_Position QuotesAhead(StyleContext& sc, Sci_Position& ahead, const Sci_PositionU endPos)
{
	if (ahead < 0)
	{
		ahead = static_cast<Sci_Position>(CountCharOccTillLineEnd(sc, endPos));
	}
	else if (ahead > 0)
	{
		--ahead;
	}
	return ahead;
}
// ----------------------------------------------------------------------------


static inline bool HandleQuoteContext(StyleContext& sc, QuoteState& quote, const Sci_PositionU endPos)
{
	// a quote opens a string only at the start of a field, so an apostrophe inside text is plain text
	bool const atFieldStart = quote.isAtFieldStart;
	quote.isAtFieldStart = (IsDelimiter(sc.ch) < eMax) || (atFieldStart && (sc.ch == ' '));

	if (IsSingleQuoteChar(sc.ch))
	{
		Sci_Position const ahead = QuotesAhead(sc, quote.aheadSQ, endPos);
		if (quote.isInSQString && IsSingleQuoteChar(sc.chNext))
		{
			sc.Forward(); // doubled quote is an escaped quote
			QuotesAhead(sc, quote.aheadSQ, endPos);
			return true;
		}
		// consistent count of possible end-quotes ?
		Sci_Position const focc = quote.isInSQString ? 1 : (atFieldStart ? ahead : 0);

		if (!quote.isInDQString && (focc % 2 == 1))
		{
			quote.isInSQString = !quote.isInSQString; // toggle
		}
		return true;
	}
	if (IsDoubleQuoteChar(sc.ch))
	{
		Sci_Position const ahead = QuotesAhead(sc, quote.aheadDQ, endPos);
		if (quote.isInDQString && IsDoubleQuoteChar(sc.chNext))
		{
			sc.Forward(); // doubled quote is an escaped quote
			QuotesAhead(sc, quote.aheadDQ, endPos);
			return true;
		}
		// consistent count of possible end-quotes ?
		Sci_Position const focc = quote.isInDQString ? 1 : (atFieldStart ? ahead : 0);

		if (!quote.isInSQString && (focc % 2 == 1))
		{
			quote.isInDQString = !quote.isInDQString; // toggle
		}
		return true;
	}
	return false;
}
// ----------------------------------------------------------------------------



// spreadsheet convention: a first document line "sep=<delimiter>" names the delimiter
static inline int GetDeclaredDelimiter(Accessor& styler)
{
	if (!styler.Match(0, "sep="))
	{
		return 0;
	}
	int const ch = styler.SafeGetCharAt(4, '\0');
	if ((IsDelimiter(ch) < eMax) && IsNewline(styler.SafeGetCharAt(5, '\0')))
	{
		return ch;
	}
	return 0;
}
// ----------------------------------------------------------------------------


constexpr int GetStateByColumn(const int col) noexcept
{
    switch (col % 10)
    {
    case 0:
        return SCE_CSV_COLUMN_0;
    case 1:
        return SCE_CSV_COLUMN_1;
    case 2:
        return SCE_CSV_COLUMN_2;
    case 3:
        return SCE_CSV_COLUMN_3;
    case 4:
        return SCE_CSV_COLUMN_4;
    case 5:
        return SCE_CSV_COLUMN_5;
    case 6:
        return SCE_CSV_COLUMN_6;
    case 7:
        return SCE_CSV_COLUMN_7;
    case 8:
        return SCE_CSV_COLUMN_8;
    case 9:
        return SCE_CSV_COLUMN_9;
    default:
        break;
    }
    return SCE_CSV_COLUMN_0;
}
// ----------------------------------------------------------------------------


// extent of the document start that delimiter detection reads
constexpr Sci_Position SampleLines = 1000;
constexpr Sci_PositionU SampleBytes = 1024 * 1024;
// ----------------------------------------------------------------------------


void SCI_METHOD LexerCSV::Lex(Sci_PositionU startPos, Sci_Position length, int initStyle, IDocument* pAccess)
{
    PropSetSimple props;
    Accessor styler(pAccess, &props);

    // 2 passes:  1st pass: smart delimiter detection,   2nd pass: do styling

	Sci_PositionU endPos = startPos + length;
    Sci_PositionU delimCount[eMax] = { 0 };
    std::map<Sci_PositionU, Sci_PositionU> linesPerCount[eMax]; // delimiters per line -> number of such lines

    auto tallyLine = [&delimCount, &linesPerCount]()
    {
        for (unsigned int i = 0; i < eMax; ++i)
        {
            if (delimCount[i] > 0)
            {
                ++linesPerCount[i][delimCount[i]];
            }
            delimCount[i] = 0;
        }
    };

    // 1st PASS:

    QuoteState quote;
    bool isCommentLine = false;

    // the leading lines of the document are the sample, so every lexed range gets the same delimiter
    Sci_PositionU sampleEnd = static_cast<Sci_PositionU>(styler.LineStart(SampleLines));
    if (sampleEnd > SampleBytes)
    {
        sampleEnd = SampleBytes;
    }

    // counts only: without Complete(), this pass writes no styles
    StyleContext sc(0, sampleEnd, initStyle, styler);
    for (; sc.More(); sc.Forward())
    {
        // reset column infos
        if (sc.atLineStart)
        {
            quote = QuoteState();
            tallyLine();
            isCommentLine = (sc.ch == '#');
        } // sc.atLineStart

        if (isCommentLine)
        {
            continue; // a comment line has no vote
        }

		if (!HandleQuoteContext(sc, quote, sampleEnd) && (!quote.isInSQString && !quote.isInDQString))
        {
            unsigned int i = IsDelimiter(sc.ch);
            if (i < eMax)
            {
                ++delimCount[i];
            }
        }
    }
    tallyLine(); // the last line has no following line start

    // --------------------------
    // smart delimiter selection
    // --------------------------
    // the delimiter is the candidate with the most lines sharing one count;
    // on a tie, the candidate least likely to occur inside field text wins
    static const delim priority[eMax] = { eTab, ePipe, eSemic, eComma };
    int delim = DelimList[eComma];
    Sci_PositionU maxLines = 0;
    for (unsigned int const d : priority)
    {
        for (auto const& entry : linesPerCount[d])
        {
            if (maxLines < entry.second)
            {
                delim = DelimList[d];
                maxLines = entry.second;
            }
        }
    }
    // --------------------------

    int const declared = GetDeclaredDelimiter(styler);
    int const delimiter = (declared != 0) ? declared : delim;

    // a changed delimiter also recolours the lines before the lexed range
    if ((delimiter != lastDelimiter) && (startPos > 0))
    {
        length += static_cast<Sci_Position>(startPos);
        startPos = 0;
    }
    lastDelimiter = delimiter;

    // ------------------------------------------------------------------------------
    // 2nd PASS
    // ------------------------------------------------------------------------------

    int csvColumn = 0;
    quote = QuoteState();

    StyleContext sc2(startPos, length, initStyle, styler);

    for (; sc2.More(); sc2.Forward())
    {
        // reset context infos
        if (sc2.atLineStart)
        {
            csvColumn = 0;
            quote = QuoteState();
            sc2.SetState(GetStateByColumn(csvColumn));
        }

		if (!HandleQuoteContext(sc2, quote, endPos) && (delimiter == sc2.ch))
        {
            if (!quote.isInSQString && !quote.isInDQString)
            {
                sc2.SetState(GetStateByColumn(++csvColumn));
            }
        }

    }
    sc2.Complete();
}
// ----------------------------------------------------------------------------



void SCI_METHOD LexerCSV::Fold(Sci_PositionU /*startPos*/, Sci_Position /*length*/, int, IDocument* /*pAccess*/)
{
    return;
}
// ----------------------------------------------------------------------------

extern const LexerModule lmCSV(SCLEX_CSV, LexerCSV::LexerFactoryCSV, "CSV", csvWordLists);

// ----------------------------------------------------------------------------

