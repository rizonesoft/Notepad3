// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* UchardetAdapter.cpp                                                         *
*   UCHARDET's detection as an encoding of g_Encodings                        *
*                                                                             *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#include "../TargetVersion.h"

#define NOMINMAX 1
#include <windows.h>
#include <shlwapi.h>

#define STRSAFE_NO_CB_FUNCTIONS
#define STRSAFE_NO_DEPRECATE      // don't allow deprecated functions
#include <strsafe.h>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "Encoding.h"

// UCHARDET - Universal Character Detection (by Mozilla)
#include "uchardet/uchardet/src/nscore.h"
#include "uchardet/uchardet/src/nsUniversalDetector.h"

//=============================================================================

constexpr float clampf(float x, float lower, float upper)
{
    return (x < lower) ? lower : ((x > upper) ? upper : x);
}

//=============================================================================

cpi_enc_t _MapStdEncodingString2CPI(const char* encStrg, float* pConfidence)
{
    float const confidence = *pConfidence;

    cpi_enc_t cpiEncoding = CPI_NONE;

    if (encStrg && (encStrg[0] != '\0')) {
        // preprocessing: special cases
        if (StrCmpICA(encStrg, "ascii") == 0) {
            cpiEncoding = CPI_ASCII_7BIT;
        } else if (StrCmpICA(encStrg, "utf-8") == 0) {
            cpiEncoding = CPI_UTF8;
        } else {
            cpiEncoding = Encoding_MatchA(encStrg);
        }
        // check for default ANSI
        if (cpiEncoding > CPI_ANSI_DEFAULT) {
            if (g_Encodings[cpiEncoding].uCodePage == g_Encodings[CPI_ANSI_DEFAULT].uCodePage) {
                cpiEncoding = CPI_ANSI_DEFAULT;
            }
        }
    }
    *pConfidence = Encoding_IsNONE(cpiEncoding) ? 0.0f : confidence;
    return cpiEncoding;
}
// ============================================================================

// ============================================================================
//   UCHARDET (Universal CharacterSet Detector)
// ============================================================================

class AppCharsetDetector final : public nsUniversalDetector {
public:
    explicit AppCharsetDetector(PRUint32 languageFilter)
        : nsUniversalDetector(NS_FILTER_ALL)
    {
        SetLanguageFilter(languageFilter);
    }

    const char* Charset() const noexcept { return charset_ ? charset_.get() : ""; }
    float Confidence() const noexcept { return confidence_; }

private:
    void Report(const char* charset, float confidence) override
    {
        charset_.reset();
        charset_.reset(_strdup(charset));
        confidence_ = confidence;
    }

    std::unique_ptr<char, decltype(&std::free)> charset_{nullptr, &std::free};
    float confidence_ = 0.0f;
};

cpi_enc_t AnalyzeText_UCHARDET(
    const char* const text, const size_t len,
    float* pConfidence, char* encodingStrg, int cch)
{
    cpi_enc_t cpiEncoding = CPI_NONE;
    float confidence = 0.0f;

    AppCharsetDetector detector(static_cast<PRUint32>(Settings2.UchardetLanguageFilter));
    nsresult const result = detector.HandleData(text, static_cast<PRUint32>(len));
    detector.DataEnd();

    if (result != NS_ERROR_OUT_OF_MEMORY) {
        const char* charset = detector.Charset();
        StringCchCopyA(encodingStrg, cch, charset);  // UCHARDET

        confidence = detector.Confidence();
        cpiEncoding = _MapStdEncodingString2CPI(charset, &confidence);
    }

    *pConfidence = clampf(confidence, 0.0f, 1.0f);
    return cpiEncoding;
}

