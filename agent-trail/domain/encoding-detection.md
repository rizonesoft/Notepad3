# Encoding Detection

When to read: Encoding selection precedence and UCHARDET confidence

Encoding detection is implemented in `src\uchardet\EncodingDetection.cpp` and is called from `EditLoadFile()` in `src\Edit.cpp`. It combines explicit declarations, byte signatures, structural checks, and UCHARDET analysis; no single heuristic is authoritative for every input.

## Detection flow

1. The detector examines file variables and forced-encoding settings before automatic selection. Without an enforced encoding, a UTF-32 BOM immediately selects the UTF-32 conversion path. Otherwise it records actual UTF-16/UTF-8 signatures and scans for strict UTF-8 validity, ASCII-only content, and NUL bytes.
2. When Unicode detection is enabled and encoding is not enforced, BOM-less UTF-32 is checked before BOM-less UTF-16. UTF-16 uses null-byte distribution and a guarded Windows fallback; both validate surrogate pairing throughout the proposed UTF-16 input. UTF-32 uses sampled code-point range checks.
3. When ANSI code-page detection is enabled, UCHARDET is normally skipped when a UTF-8/UTF-16 BOM or strong BOM-less UTF-16 evidence is present. Forced detection and developer diagnostics can still request analysis. It is also skipped for pure 7-bit ASCII unless ESC or the HZ `~{` marker suggests a stateful encoding, or developer diagnostics are enabled.
4. Unless an encoding is explicitly forced, final selection prefers a UTF-8 signature, UTF-16 BOM, or strong validated UTF-16 evidence over UCHARDET. Diagnostics and forced auto-detection may run UCHARDET without overriding these decisions. Otherwise a reliable UCHARDET result can win, except that valid UTF-8 is preferred when detector confidence is below `MIN_CONFIDENCE_ANSI_NOT_UTF8`. Weaker Unicode structural evidence is consulted when the detector result is not reliable. Remaining cases use valid UTF-8, configured defaults, weak hints, or ANSI fallback according to settings.

`Settings.AnalyzeReliableConfidenceLevel` determines whether UCHARDET's adjusted confidence is considered reliable (inclusive threshold, default 60%). `Encoding_AnalyzeText()` applies `Settings2.UchardetLanguageFilter`, the supplied encoding hint, and `Settings2.LocaleAnsiCodePageAnalysisBonus` when deriving the analysis confidence.

For a valid candidate matching either the encoding hint or locale ANSI, apply one preference boost: `adjusted = raw + (1 - raw) * weight`. Matching both does not stack bonuses. The existing `Settings2.LocaleAnsiCodePageAnalysisBonus` INI key controls this combined preference weight (0-100, default 20). A raw 50% becomes 60% with the default weight, meeting the inclusive default 60% reliability threshold. This is a preference adjustment, not a calibrated probability.

## Implementation constraints

- The application uses a concrete C++ `nsUniversalDetector` subclass instead of the bundled C facade. Its `Report` copies the charset and stores confidence; its getter returns an empty string when no charset is stored. Set the NP3 language filter before feeding data and preserve the subsequent encoding mapping ([application](../../src/uchardet/EncodingDetection.cpp), [abstract detector](../../src/uchardet/uchardet/src/nsUniversalDetector.h#L64-L76), [retained C facade](../../src/uchardet/uchardet/src/uchardet.cpp#L43-L95)). The [detector regression](encoding-diagnostics-and-tests.md#regression-coverage) stubs the low-level call; local real-model parity coverage is separate.
- `IsTextUnicode()` supplies fallback evidence, not validation. Preserve flag inspection, strict surrogate validation, UTF-8/NUL guards, and final-selection precedence when changing this path.
- `bHasBOM`/`bIsUTF8Sig` describe input bytes, not a requested save format. Never manufacture a signature flag from a forced BOM-bearing encoding: the loader uses these flags to skip bytes. For forced UTF-16, only a physical BOM matching the selected byte order is consumed.
- The detector returns an `ENC_DET_T` value rather than storing the result in a shared result global. The routine still reads application settings and updates current-file-variable state; this alone does not make the overall load path thread-safe.
- Changes to precedence or thresholds can change how ambiguous BOM-less files open. Cover meaningful edge cases and verify behavior at the `EditLoadFile()` boundary.

UTF-8/NUL validation, UTF-16 and UTF-32 structural detection, and UCHARDET sampling: [Encoding structural checks](encoding-structural-checks.md).

Title diagnostics, abbreviations, and regression-test coverage: [Encoding diagnostics and tests](encoding-diagnostics-and-tests.md).
