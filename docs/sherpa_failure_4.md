# Analysis Report — Still Unintelligible Output (longer) — Next Investigation Steps

Date: 2026-02-16
Author: Automated analysis (follow-up)

Summary
-------
A follow-up test using the adjusted `test_tts` (switched to `en_US-joe-medium.onnx` and a single test sentence) produced audio that is still unintelligible noise, although outputs are slightly longer than before. Inference completes and WAVs are produced, so failures are likely at the input-token layer or model inputs, not at the WAV write stage.

Observed behavior
-----------------
- Inference runs to completion and produces float32 audio written to WAV.
- Output is slightly longer than the previous run but remains noisy and non-speech.
- Numeric audio range still within expected bounds (no clipping reported earlier).

Most likely causes (ranked)
--------------------------
1. Phoneme tokenization / token set mismatch (highest likelihood)
   - eSpeak-ng phoneme strings may not match the token set the model expects (different symbol set, separators, or representation). If tokens are wrong the encoder produces invalid latent representations -> noisy output.
   - The current code path likely maps phonemes incorrectly (ad-hoc mapping or single-letter mapping). Confirm exact tokens produced by eSpeak and compare against the model `phoneme_id_map`.

2. Phoneme ID index mismatch (IDs not from model JSON)
   - `PHONEME_TO_ID` header may have stale/hardcoded numbers. If the numeric IDs sent to the model are not the same as the model's `phoneme_id_map`, tokens will be interpreted incorrectly.

3. Special token (BOS/EOS/PAD) handling
   - Wrong values or absent BOS/EOS/PAD tokens can make the model treat sequences as empty or too short.

4. eSpeak-ng output mode / preprocessing differences
   - eSpeak can output different phoneme representations (ASCII, IPA, with markers). If phonemizer options are wrong, tokens will not map.

5. Input_lengths / input shapes or input names mismatch
   - Ensure `input_lengths` (and other shape inputs) are correctly computed and that input names used in the ONNX call match the model (verify names in model JSON or Netron).

6. Inference-time parameters
   - `noise_scale`, `length_scale`, or other decoder scales might be producing short/noisy output when given malformed or short token sequences.

7. Sample rate / model config mismatch (lower likelihood)
   - If sample rate mismatches occur between config and WAV writer, that impacts playback speed but not intelligibility. Still verify `sample_rate` in model JSON.

Immediate diagnostic steps to run (quick, non-invasive)
-----------------------------------------------------
1. Print phoneme strings and mapped IDs
   - Instrument `TextToPhonemeIds()` / `espeak_phonemizer` to print:
     - Raw eSpeak phoneme string for the test sentence.
     - Tokenization (split tokens) that the code uses.
     - The final numeric ID vector sent to ONNX (list BOS/EOS/PAD and token IDs).
   - If the printed tokens don't match the model JSON `phoneme_id_map` keys, that confirms a token mismatch.

2. Inspect the model JSON phoneme map
   - Open `lean_jve/models/tts/en_US-joe-medium.onnx.json` and locate `phoneme_id_map`, `bos_id` / `eos_id` / `pad_id`, and `sample_rate`.
   - Command (PowerShell):
     Get-Content lean_jve/models/tts/en_US-joe-medium.onnx.json | Select-String -Pattern 'phoneme_id_map' -Context 0,40

3. Verify ONNX input names and shapes
   - Open the ONNX in Netron or inspect the JSON/metadata for input names (`input`, `input_lengths`, etc.). Confirm code uses the exact names.

4. Try a known-good ID sequence
   - Construct a short, known-good numerical token sequence using IDs directly from the model JSON (for example a few vowel/consonant IDs and BOS/EOS) and feed it to the model bypassing G2P. If output becomes intelligible, the issue is G2P/token mapping.

5. Dump ONNX input tensors before Run
   - Log the input tensors (IDs, lengths, scales) to disk or console in `pure_onnx_tts.cpp` immediately before the Run call.

6. Confirm `input_lengths` semantics
   - Some Piper models expect length in tokens excluding BOS/EOS or in frames. Confirm by examining training config or model README.

Suggested code fixes (next steps)
---------------------------------
1. Replace ad-hoc map with programmatic phoneme map loader
   - Populate `PHONEME_TO_ID` at runtime from the model JSON `phoneme_id_map` so token→ID mapping exactly matches the model.
   - `phoneme_map_loader.cpp` appears present — ensure it's used at Initialize and verified.

2. Use eSpeak-ng consistently and configure output mode
   - Call eSpeak with phoneme output mode that matches training tokenization (the code already has `espeak_phonemizer` — verify the flags/options used). Print the raw phoneme string for inspection.

3. Emit debug logs for tokens/IDs and ONNX inputs
   - Add a verbose mode that prints tokens, IDs, `input_lengths`, and all input tensor shapes/values before model.Run.

4. Add a small test harness to feed model JSON IDs directly
   - Provide a function to synthesize from raw IDs (bypass G2P) to confirm the model decodes correct numeric sequences to speech.

5. Confirm special token numeric IDs
   - Read `bos_id`, `eos_id`, and `pad_id` from JSON and use them when constructing the ID vector.

6. Tune inference scales after tokens are verified
   - Only after token mapping is correct, experiment with `noise_scale`, `length_scale`, and `noise_w` to adjust prosody and duration.

Fallback options
----------------
- If G2P alignment is not completed quickly, use Windows SAPI as a short-term fallback to produce intelligible male speech for testing.

Quick one-off commands
----------------------
- Print phoneme map from JSON (PowerShell):
  Get-Content lean_jve/models/tts/en_US-joe-medium.onnx.json | Select-String -Pattern 'phoneme_id_map' -Context 0,80

- Run test in PowerShell (after rebuilding):
  cd C:\Users\conbe\DevProjects\repos\JesterVoiceControlSystem
  cd lean_jve\build
  .\Release\test_tts.exe

What success looks like
----------------------
- Printed phoneme string from eSpeak that uses token names present in `phoneme_id_map`.
- Numeric ID vector exactly matches keys/IDs from the model JSON.
- After correcting mapping, generated audio is intelligible and duration matches sentence length.

Next action I can take for you
-----------------------------
- Add debug logging to print phoneme string, token list, and numeric ID vector just before ONNX inference.
- Implement a small runtime loader to populate `PHONEME_TO_ID` from the model JSON and use those IDs.
- Add a CLI path in `test_tts` to feed raw ID arrays to the model for quick verification.

If you want, I will implement the first two (print debug logs + load phoneme map from model JSON) and run a local build to verify the printed data.
