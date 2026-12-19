// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* Encoding.h                                                                  *
*   General helper functions                                                  *
*   Based on code from Notepad2, (c) Florian Balmer 1996-2011                 *
*	Parts taken from SciTE, (c) Neil Hodgson                                  *
*	MinimizeToTray, (c) 2000 Matthew Ellis                                    *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

#pragma once
#ifndef _NP3_ENCODING_H_
#define _NP3_ENCODING_H_

#include "TypeDefs.h"


inline constexpr int NCP_DEFAULT            = 1;
inline constexpr int NCP_UTF8               = 2;
inline constexpr int NCP_UTF8_SIGN          = 4;
inline constexpr int NCP_UNICODE            = 8;
inline constexpr int NCP_UNICODE_REVERSE   = 16;
inline constexpr int NCP_UNICODE_BOM       = 32;
inline constexpr int NCP_ANSI              = 64;
inline constexpr int NCP_OEM              = 128;
inline constexpr int NCP_MBCS             = 256;
inline constexpr int NCP_ASCII_7BIT       = 512;
inline constexpr int NCP_INTERNAL         = NCP_DEFAULT|NCP_UTF8|NCP_UTF8_SIGN|NCP_UNICODE|NCP_UNICODE_REVERSE|NCP_UNICODE_BOM|NCP_ANSI|NCP_OEM|NCP_MBCS|NCP_ASCII_7BIT;
inline constexpr int NCP_EXTERNAL_8BIT   = 1024;
inline constexpr int NCP_RECODE          = 2048;

inline constexpr cpi_enc_t CPI_ASCII_7BIT       = -7;
inline constexpr cpi_enc_t CPI_GET              = -2;
inline constexpr cpi_enc_t CPI_NONE             = -1;
// following IDs must match with : NP2ENCODING g_Encodings[]
inline constexpr cpi_enc_t CPI_ANSI_DEFAULT       = 0;
inline constexpr cpi_enc_t CPI_OEM                = 1;
inline constexpr cpi_enc_t CPI_UNICODEBOM         = 2;
inline constexpr cpi_enc_t CPI_UNICODEBEBOM       = 3;
inline constexpr cpi_enc_t CPI_UNICODE            = 4;
inline constexpr cpi_enc_t CPI_UNICODEBE          = 5;
inline constexpr cpi_enc_t CPI_UTF8               = 6;
inline constexpr cpi_enc_t CPI_UTF8SIGN           = 7;
inline constexpr cpi_enc_t CPI_UTF7               = 8;

inline constexpr cpi_enc_t CPI_UTF32       = CPI_NONE; // invalid
inline constexpr cpi_enc_t CPI_UTF32BE     = CPI_NONE; // invalid
inline constexpr cpi_enc_t CPI_UCS4       = CPI_UTF32; // invalid
inline constexpr cpi_enc_t CPI_UCS4BE   = CPI_UTF32BE; // invalid

constexpr bool Encoding_IsNONE(cpi_enc_t enc) noexcept { return enc == CPI_NONE; }

struct NP2ENCODING {
    UINT        uFlags;
    UINT        uCodePage;
    const char* pszParseNames;
    int         idsName;
    WCHAR       wchLabel[64];

};

DWORD Encoding_GetWCMBFlagsByCodePage(const UINT codePage);

cpi_enc_t  Encoding_Current(cpi_enc_t iEncoding);         // getter/setter
cpi_enc_t  Encoding_Forced(cpi_enc_t iEncoding);          // getter/setter
cpi_enc_t  Encoding_SrcWeak(cpi_enc_t iSrcWeakEnc);       // getter/setter
inline cpi_enc_t Encoding_GetCurrent() { return Encoding_Current(CPI_GET); }

void       Encoding_InitDefaults();
int        Encoding_MapIniSetting(bool, int iSetting);

void       Encoding_SetLabel(cpi_enc_t iEncoding);
cpi_enc_t  Encoding_MatchW(LPCWSTR pwszTest);
cpi_enc_t  Encoding_MatchA(const char* pchTest);
bool       Encoding_IsValid(cpi_enc_t iTestEncoding);
cpi_enc_t  Encoding_GetByCodePage(const UINT codepage);
cpi_enc_t  Encoding_MapSignature(cpi_enc_t iUni);
void       Encoding_AddToListView(HWND hwnd, cpi_enc_t idSel, bool);
[[nodiscard]] bool       Encoding_GetFromListView(HWND hwnd, cpi_enc_t* pidEncoding);
void       Encoding_AddToComboboxEx(HWND hwnd, cpi_enc_t idSel, bool);
bool       Encoding_GetFromComboboxEx(HWND hwnd, cpi_enc_t* pidEncoding);

UINT       Encoding_GetCodePage(const cpi_enc_t iEncoding);

bool       Encoding_IsDefault(const cpi_enc_t iEncoding);
bool       Encoding_HasASCII7Bit(const cpi_enc_t iEncoding);
bool       Encoding_IsSystemANSI_CP(const cpi_enc_t iEncoding);
bool       Encoding_IsSystemOEM(const cpi_enc_t iEncoding);
bool       Encoding_MaybeUTF8(const cpi_enc_t iEncoding);
bool       Encoding_IsUTF8_SIGN(const cpi_enc_t iEncoding);
bool       Encoding_MaybeUTF8_NO_SIGN(const cpi_enc_t iEncoding);
bool       Encoding_IsMBCS(const cpi_enc_t iEncoding);
bool       Encoding_IsUNICODE(const cpi_enc_t iEncoding);
bool       Encoding_IsUNICODE_BOM(const cpi_enc_t iEncoding);
bool       Encoding_IsUNICODE_REVERSE(const cpi_enc_t iEncoding);
bool       Encoding_IsINTERNAL(const cpi_enc_t iEncoding);
bool       Encoding_IsEXTERNAL_8BIT(const cpi_enc_t iEncoding);
bool       Encoding_IsRECODE(const cpi_enc_t iEncoding);
bool       Encoding_IsCJK(const cpi_enc_t iEncoding);

// Scintilla related
#define Encoding_SciCP   CP_UTF8
#define Enc_SciCPI       CPI_UTF8

void Encoding_SetDefaultFlag(const cpi_enc_t iEncoding);
const WCHAR* Encoding_GetLabel(const cpi_enc_t iEncoding);
const char* Encoding_GetParseNames(const cpi_enc_t iEncoding);
int Encoding_GetNameA(const cpi_enc_t iEncoding, char* buffer, size_t cch);
int Encoding_GetNameW(const cpi_enc_t iEncoding, LPWSTR buffer, size_t cwch);

bool Has_UTF32_LE_BOM(const char* pBuf, size_t cnt);
bool Has_UTF32_BE_BOM(const char* pBuf, size_t cnt);
bool Has_UTF32_BOM(const char* pBuf, size_t cnt);

bool Has_UTF16_LE_BOM(const char* pBuf, size_t cnt);
bool Has_UTF16_BE_BOM(const char* pBuf, size_t cnt);
bool Has_UTF16_BOM(const char *pBuf, size_t cnt);

inline bool IsUTF8Signature(const char* p)
{
    return ((p[0] == '\xEF') && (p[1] == '\xBB') && (p[2] == '\xBF'));
}
inline const char* UTF8StringStart(const char* p) { return IsUTF8Signature(p) ? (p + 3) : p; }

bool IsValidUTF8(const char* pTest, size_t nLength, bool* pbIsASCII, bool* pbHasNullBytes, bool* pbWithNulls);


//////////////////////////////////////////////////////
// Google's   CED       "Compact Encoding Detection"
// Mozilla's  UCHARDET  "Universal Charset Detection"
//////////////////////////////////////////////////////

extern NP2ENCODING g_Encodings[];

cpi_enc_t Encoding_CountOf();

void ChangeEncodingCodePage(const cpi_enc_t cpi, UINT newCP);

inline bool Encoding_IsValidIdx(const cpi_enc_t cpi)
{
    return ((cpi > CPI_NONE) && (cpi < Encoding_CountOf()));
}

// 932 Shift-JIS, 936 GBK, 949 UHC, 950 Big5, 951 Big5-hkscs, 1361 Johab
inline bool IsDBCSCodePage(UINT cp)
{
    return ((cp == 932) || (cp == 936) || (cp == 949) || (cp == 950) || (cp == 951) || (cp == 1361));
}

// ----------------------------------------------------------------------------

inline constexpr int FV_TABWIDTH        = 1;
inline constexpr int FV_INDENTWIDTH     = 2;
inline constexpr int FV_TABSASSPACES    = 4;
inline constexpr int FV_TABINDENTS      = 8;
inline constexpr int FV_WORDWRAP       = 16;
inline constexpr int FV_LONGLINESLIMIT = 32;
inline constexpr int FV_ENCODING       = 64;
inline constexpr int FV_MODE          = 128;

bool       FileVars_GetFromData(const char* lpData, size_t cbData, LPFILEVARS lpfv);
bool       FileVars_Apply(LPFILEVARS lpfv);
bool       FileVars_ParseInt(const char* pszData, const char* pszName, int* piValue);
bool       FileVars_ParseStr(const char* pszData, const char* pszName, char* pszValue, int cchValue);
bool       FileVars_IsUTF8(LPFILEVARS lpfv);
bool       FileVars_IsValidEncoding(LPFILEVARS lpfv);
cpi_enc_t  FileVars_GetEncoding(LPFILEVARS lpfv);

// ----------------------------------------------------------------------------

struct ENC_DET_T {
    cpi_enc_t Encoding; // final detection result
    // statistic:
    cpi_enc_t forcedEncoding;
    cpi_enc_t fileVarEncoding;
    cpi_enc_t analyzedEncoding;
    cpi_enc_t unicodeAnalysis;
    float     confidence;
    // flags:
    bool bIsAnalysisReliable;
    bool bHasBOM;
    bool bIsReverse;
    bool bIsUTF8Sig;
    bool bValidUTF8;
    bool bPureASCII7Bit;  // all bytes 0x01-0x7F (no nulls, no high-bit)
    bool bUTF8WithNulls;  // not valid UTF-8 only because of NUL bytes (otherwise strictly valid)
    bool bHasNullBytes;   // buffer contains 0x00 bytes (binary/UTF-16/UTF-32)
    bool bIsUTF32;
    bool bIsAnalyzed;     // Encoding_AnalyzeText() was actually called (not skipped)

    char encodingStrg[64];

    bool bUCDRan;
    const WCHAR* selectionReason;
    const WCHAR* unicodeReason;
    const WCHAR* analysisSkipReason;

};

#define INIT_ENC_DET_T  { CPI_NONE, CPI_NONE, CPI_NONE, CPI_NONE, CPI_NONE, 0.0f, false, false, false, false, false, false, false, false, false, false, "", false, L"fallback", L"", L"not requested" }


ENC_DET_T Encoding_DetectEncoding(LPCWSTR path, const char* lpData, const size_t cbData,
                                  cpi_enc_t iAnalyzeHint,
                                  bool bSkipUTFDetection, bool bSkipANSICPDetection, bool bForceEncDetection);

// Steps of Encoding_DetectEncoding, with external linkage for the unit tests.
void Encoding_AnalyzeText(const char* text, size_t len, ENC_DET_T* pEncDetInfo, cpi_enc_t iAnalyzeHint);
bool IsValidUTF16(const char* pBuffer, size_t len, bool bBigEndian);
cpi_enc_t DetectUTF16ByNullDistribution(const char* pBuffer, size_t len, bool* pbStrong);
cpi_enc_t DetectUTF16ByWindows(const char* pBuffer, size_t len);
char* _BuildAnalysisSample(const char* lpData, size_t cbData, size_t* pcbSample);
void _SetEncodingTitleInfo(const ENC_DET_T* result);

// uchardet\UchardetAdapter.cpp: UCHARDET's charset as an encoding of g_Encodings.
cpi_enc_t _MapStdEncodingString2CPI(const char* encStrg, float* pConfidence);
cpi_enc_t AnalyzeText_UCHARDET(const char* text, size_t len, float* pConfidence, char* encodingStrg, int cch);

// ----------------------------------------------------------------------------

const WCHAR* Encoding_GetTitleInfo();
//const char*  Encoding_GetTitleInfoA();

// ----------------------------------------------------------------------------

unsigned char * Encoding_Base64Encode(const unsigned char *src, const size_t len, size_t *out_len);
unsigned char * Encoding_Base64Decode(const unsigned char *src, const size_t len, size_t *out_len);

// --------------------------------------------------------------------------------------------------------------------------------


#endif //_NP3_ENCODING_H_
