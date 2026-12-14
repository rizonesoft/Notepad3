# Encoding Structural Checks

When to read: UTF-8 with NUL bytes, BOM-less UTF-16/32 detection, UTF-32 conversion, or UCHARDET sampling

Companion to [Encoding detection](encoding-detection.md), which describes the detection flow, final-selection precedence and implementation constraints.

## UTF-8 validation and NUL bytes

The UTF-8 scan records strict validity, pure ASCII, NUL presence, and whether the bytes are valid UTF-8 except for NUL bytes. This lets a file containing otherwise-valid UTF-8 with a stray NUL avoid being decoded as UTF-16. Developer title diagnostics distinguish `U8=valid+NUL` from `U8=invalid`.

The distinction matters because an ordinary NUL-rejecting UTF-8 check would send such a file down an incorrect Unicode fallback path, potentially producing a large amount of garbage text and slow loading.

The structural UTF-8 fallback accepts `bUTF8WithNulls` even when UCHARDET confidence is below the reliability threshold, including when the configured default is UTF-8 and `UseDefaultForFileEncoding` is enabled. Strong validated UTF-16 evidence still takes precedence; NUL presence alone does not decide the encoding.

## UTF-16 structural detection

BOM-less UTF-16 is inferred from null bytes concentrated at one byte position within 16-bit units: odd positions suggest little-endian; even positions suggest big-endian. `DetectUTF16ByNullDistribution()` samples up to the first 4096 bytes and tolerates opposite-position NULs up to one thirty-second of the dominant count. Strong evidence requires dominant-position NULs in at least 10% of sampled units, not zero opposite-position NULs.

`IsValidUTF16()` checks surrogate pairing across the entire candidate input without mutating it. The distribution path ignores a trailing incomplete byte; incomplete surrogate pairs are rejected.

When distribution evidence is not strong, `DetectUTF16ByWindows()` uses `IsTextUnicode()` on at most 4096 bytes. It rejects illegal-character flags and ambiguous byte-order evidence, then validates the proposed order across the whole input. This fallback requires even length and NUL-containing data that is not otherwise-valid UTF-8 with NULs. It may confirm a weak distribution candidate but cannot reverse it. Successful fallback evidence is treated as strong in final selection.

These are heuristics: binary data or text without recognizable byte-order evidence can remain ambiguous. A BOM remains the explicit signal.

## UTF-32 handling

UTF-32 LE and BE BOMs are recognized before ordinary automatic encoding detection, but never override an enforced encoding. BOM-less UTF-32 also respects enforced encodings, including during forced auto-detection. It is considered only when Unicode detection is enabled, there is no BOM or UTF-8 signature, NUL bytes are present, and the inspected data has a length divisible by four. The range check examines up to 4096 bytes and rejects all-zero or endian-ambiguous samples.

UTF-32 is not retained as an editor encoding. `EditLoadFile()` converts complete 32-bit units to UTF-8, replacing invalid scalar values with U+FFFD and setting the Unicode-error status. Trailing bytes that do not form a complete unit are ignored and also set that status. Allocation or conversion failures fail the load instead of reporting a successful empty document. Converted NUL characters propagate the UTF-8/NUL and potentially-binary status flags. A BOM-bearing UTF-32 file becomes UTF-8 with signature; BOM-less input becomes UTF-8. The user is warned about the conversion, and saving writes UTF-8.

## UCHARDET sampling

For files up to 400,000 bytes, the detector passes at most the first 200,000 bytes to UCHARDET (the whole file when it is smaller). Larger files are sampled from the head (up to 100,000 bytes), middle (up to 50,000 bytes), and tail (up to 50,000 bytes). Sample boundaries are adjusted toward nearby line breaks without exceeding the 200,000-byte budget. If sample allocation fails, analysis uses the bounded prefix instead.

This improves detection when informative non-ASCII text appears later in a large file; it remains sampling, not a scan of every byte by UCHARDET. Pure ASCII can bypass UCHARDET, as described in the [detection flow](encoding-detection.md#detection-flow).

Boundaries without nearby line breaks can still split multibyte characters or stateful escape sequences. UTF-32 range evidence likewise validates only a prefix, not the entire file; its range check does not exclude surrogate scalars, which the loader replaces. Neither sample is a whole-file validity guarantee.
