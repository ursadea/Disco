# Deep Analysis — Short, Garbled Bursts Persist

Date: 2026-02-16

Summary
-------
After integrating eSpeak-ng and regenerating the model phoneme map from `en_US-joe-medium.onnx.json` the system improved: more phoneme IDs match and audio durations increased. However generated WAVs still contain short, partially unintelligible bursts (0.5–0.9s) rather than natural speech lengths (1.5–4s) and intelligibility is incomplete.

This document is a focused, technical analysis of why short, garbled output remains and a prioritized remediation plan you can apply immediately.

Root causes identified (detailed)
--------------------------------
1) UTF-8 / multi-byte character handling mismatch (highest probability)
   - Symptom: many phoneme tokens are non-ASCII (IPA and extended symbols). Our C++ code iterates `std::string` by `char` and uses `ipa.length()` and `substr(i,len)` where `len` is counted in bytes. UTF-8 multibyte code units will be split in the middle by such byte-based indexing.
   - Consequence: candidate substrings will not equal the UTF-8 tokens in `PHONEME_TO_ID`, causing tokenization misses; IPAToPhonemeIds will skip many tokens and produce short sequences.
   - Evidence: Generated `phoneme_map.h` contains many multi-byte entries (e.g. "É»","Êž","ËŒ" etc.). eSpeak output shows characters that printed as multibyte glyphs in console. Duration increased after adding map, but many tokens still unmatched.

2) Inconsistent phoneme format between eSpeak output and model's expected tokens
   - Symptom: model JSON `"phoneme_type": "text"` suggests the model may expect a specific espeak/text phoneme format (not IPA), or a different phoneme orthography than eSpeak's IPA string.
   - Consequence: Even if we handle UTF-8 correctly, token strings produced by eSpeak using IPA might not match the exact token strings the model expects (ASCII tokens, SAMPA, or espeak internal tokens). Mapping mismatch produces invalid encoder inputs and short/noisy output.
   - Evidence: `phoneme_map.h` contains many ASCII tokens and numerous extended glyphs, but the model config says phoneme_type="text" (not "ipa"). Our code currently uses `espeakPHONEMES_IPA` when calling `espeak_TextToPhonemes()`.

3) Phoneme map generation and encoding issues (mojibake / normalization)
   - Symptom: PowerShell-based JSON parsing and header generation wrote multibyte tokens, some of which appear as mojibake in the header (e.g. sequences like "É»"), indicating possible code page conversions during script execution or when writing the file.
   - Consequence: Strings in `phoneme_map.h` may not be byte-for-byte identical to eSpeak's UTF-8 output or to the model's expected tokens (different normalization form, byte sequences). Matches will fail.
   - Evidence: The header shows sequences with accented characters that look like UTF-8 interpreted under a different code page. The PowerShell script used `Out-File -Encoding UTF8` but the runtime/editor/code page interactions can still cause issues.

4) Tokenization strategy too naive
   - Symptom: IPAToPhonemeIds attempts to match 3,2,1 character candidates by `std::string` length; it assumes tokens are represented as 1–3 characters in the `std::string` sense.
   - Consequence: Multi-codepoint phonemes (e.g. "dʒ", long vowels with diacritics, combining marks) won't be matched reliably. Also greedy scanning by byte-length may split characters incorrectly.

5) Model expects separators/word boundaries or different length handling
   - Symptom: Some models expect explicit pause tokens, or expect BOS/EOS handling in a particular way (e.g., not counting BOS in input length); `input_lengths` semantics matter.
   - Consequence: If we mis-handle BOS/EOS placement relative to `input_lengths`, model may produce truncated output.
   - Evidence: We added BOS/EOS, but model may expect different placement or additional tokens (break tokens, stress markers).

6) Runtime normalization and locale issues
   - Symptom: The environment (PowerShell, editor) may alter encoding; C++ runtime may interpret source string literal encodings depending on compiler flags.
   - Consequence: Even correctly generated header content may not match runtime-produced strings unless we ensure consistent UTF-8 handling at compile and runtime.

Concrete reproduction notes
--------------------------
- eSpeak produced phoneme strings (console examples) that include non-ASCII glyphs. The generated map now matches many of them and we see more phoneme IDs per phrase.
- However output durations are still shorter than expected and many tokens appear skipped in the printed phoneme ID lists.
- The C++ `IPAToPhonemeIds` implementation traverses `std::string` by `char` and tries substrings of up to `len==3` bytes — this is insufficient for UTF-8 and will break on many IPA symbols.

Precise technical fixes (priority order)
---------------------------------------
1) Make token matching Unicode-aware (HIGH priority)
   - Decode the UTF-8 phoneme string returned by eSpeak into a sequence of Unicode code points (UTF-32) or grapheme clusters.
   - Store `PHONEME_TO_ID` keys in the exact UTF-8 byte sequences produced by eSpeak, but perform matching by Unicode code point sequences.
   - Implement IPAToPhonemeIds to iterate over Unicode code points (not bytes) and perform longest-match token lookup by codepoint sequence. Use a trie-based longest-match algorithm to efficiently match multi-codepoint tokens (e.g., "dʒ", "ɑː", combining marks).
   - In C++ implement a small utility to convert UTF-8 -> std::u32string (code points) using <codecvt> (deprecated) or a small UTF-8 decode loop; prefer a tiny UTF-8 decoder function to keep zero-deps.
   - Example: decode to std::u32string `u32ipa`, and for each index i, try to match substrings of codepoints (max token length measured in codepoints) against a map keyed by std::u32string.

2) Ensure header encoding and string normalization (HIGH priority)
   - Generate `phoneme_map.h` with explicit escaped Unicode sequences (e.g., use \uXXXX escapes) or generate a runtime-loaded JSON mapping to avoid C++ source encoding issues.
   - Simpler: write `phoneme_map.h` as UTF-8 without BOM and add compiler flag `/utf-8` via CMake: `add_compile_options(/utf-8)` so MSVC treats source files as UTF-8.
   - Better: generate a runtime resource `phoneme_map.json` (UTF-8) and load it at runtime using a small parser; this bypasses C++ source encoding issues entirely.

3) Verify eSpeak phoneme format matches model's expected token set (HIGH priority)
   - Check `phoneme_type` in model JSON. If it is "text", the model likely expects the espeak *text* phoneme orthography used during training, not IPA. If so:
     - Use the eSpeak option that outputs the same phoneme orthography as the model. eSpeak has alternatives for phoneme outputs (IPA vs espeak phonemes). Try `espeakPHONEMES_AUTO`/`espeakPHONEMES_X` (consult espeak-ng API); test both outputs and compare to keys in `phoneme_id_map`.
     - Or build a small mapping from eSpeak IPA tokens to model tokens if the training pipeline used a deterministic mapping.
   - Practical approach: print a few sample outputs from `espeak_TextToPhonemes()` for test phrases and compare the token set to keys from `phoneme_id_map`; pick the eSpeak phoneme mode that matches.

4) Improve logging to find unmapped tokens (MEDIUM priority)
   - When IPAToPhonemeIds skips characters, log the skipped unicode codepoints (as `\uXXXX`) so you can see what tokens are missing in the map.
   - Also print the longest-match attempts and failures for a given phrase to pinpoint which tokens are not present.

5) Consider runtime-loaded phoneme map (MEDIUM priority)
   - Instead of embedding the map as a header, store `phoneme_id_map` JSON in `external/...` and load at runtime. This avoids compiler/source encoding issues and makes testing faster.
   - Use a tiny JSON loader (we can implement minimal parsing for a dict of string->int arrays) or add `nlohmann/json` if allowed.

6) Handle model-specific tokenization details (LOWER priority)
   - Confirm `input_lengths` semantics: ensure it equals the number of token IDs provided (check whether to count BOS/EOS or not).
   - Ensure any expected separator tokens (pause/punct) are inserted as the model expects.

Concrete developer actions (step-by-step)
----------------------------------------
1. Add UTF-8 compile flag (MSVC): edit `lean_jve/CMakeLists.txt` and add `add_compile_options(/utf-8)` so source is interpreted as UTF-8.
2. Replace header-map approach with runtime-loaded JSON (recommended):
   - Use `lean_jve/scripts/generate_phoneme_map.ps1` to write `lean_jve/data/phoneme_map.json` with exact key strings and integer IDs encoded in UTF-8.
   - Implement a small loader in `pure_onnx_tts.cpp` that reads the file (std::ifstream, std::string) and parses key->id pairs using the same regex we used in PowerShell or a tiny JSON extractor.
3. Implement Unicode-aware matching:
   - Add a UTF-8 -> codepoint converter utility (a few lines) returning `std::u32string`.
   - Convert both the phoneme token keys and the eSpeak output into `std::u32string` sequences.
   - Build a map keyed by `std::u32string` and a trie for longest-match.
   - Update `IPAToPhonemeIds()` to operate on codepoint sequences.
4. Switch eSpeak phoneme output mode if model expects "text" tokens:
   - Experiment: change `espeak_TextToPhonemes(..., espeakPHONEMES_IPA)` to `espeakPHONEMES_X` or other available modes, re-run and compare tokens. Implement logging to compare produced tokens with map keys.
5. Add debug logging of unmatched tokens and counts; run tests and iterate.

Why these changes will fix it
----------------------------
- Multi-byte IPA tokens will be correctly tokenized and matched once code uses Unicode-aware operations. No more accidental byte splits.
- Runtime-loaded JSON with exact UTF-8 content avoids source encoding and editor-induced mojibake issues.
- Using the phoneme orthography that the model was trained with ensures 1:1 mapping and correct encoder input, producing full spectrograms and long, intelligible audio.

Fallbacks
---------
- If mapping issues persist, use Windows SAPI to produce clean WAVs for production while continuing to refine the ONNX pipeline.
- As an intermediate test, write a small program that reads `phoneme_map.json` and eSpeak output and produces a printable list of matched and unmatched tokens—this accelerates debugging.

Short checklist to perform now
-----------------------------
- [ ] Add `/utf-8` compile flag in CMake
- [ ] Generate `phoneme_map.json` (runtime file) from model JSON
- [ ] Implement runtime loader for phoneme map and switch from header to runtime map
- [ ] Implement UTF-8 → std::u32string converter and trie-based matching
- [ ] Add logging for unmatched tokens
- [ ] Try eSpeak phoneme modes to match `phoneme_type` in model JSON

Appendix: quick code pointers
----------------------------
- UTF-8 to codepoint simple decoder example (C++):
  - Read bytes, decode to code points per UTF-8 rules into `uint32_t`, append to `std::u32string`.
- Trie matching: insert `std::u32string` tokens as sequences of codepoints; longest-match scan per position.

Closing notes
-------------
The remaining problem is not a runtime crash or ONNX configuration bug — it is a data/encoding/tokenization mismatch between the phoneme strings eSpeak generates and the exact token strings the model expects. Once we make the phoneme matching Unicode-aware and ensure the phoneme orthography matches the model (or load the model's exact token map at runtime), you will get full-length, intelligible audio from the Piper ONNX model.

I can implement these fixes now: add UTF-8 compile option, switch to runtime phoneme map, implement Unicode-aware matching and debugging. Which action should I start with? (I recommend the runtime phoneme map + Unicode tokenization first.)
