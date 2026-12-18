#ifndef _STYLE_LEXERS_H_
#define _STYLE_LEXERS_H_

// ----------------------------------------------------------------------------

#include "../TargetVersion.h"
#include <assert.h>

#include "resource.h"
#include "Scintilla.h"
#include "lexers_x/SciXLexer.h"
#include "EditLexer.h"

// ----------------------------------------------------------------------------

// A macro for the same reason as _STYLE_GETSTYLEID.
#define MULTI_STYLE(a,b,c,d) ((a)|((b)<<8)|((c)<<16)|((d)<<24))

#define EMPTY_KEYWORDLIST { nullptr, }

#define EDITLEXER_SENTINEL { {(-1)}, (00000), L"", L"", L"" }

// ----------------------------------------------------------------------------

#endif // _STYLE_LEXERS_H_
