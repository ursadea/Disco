# Analysis Report — Short Garbled Output & Incorrect Voice Gender

Date: 2026-02-16
Author: Automated analysis (JVE code changes)

Summary
-------
The recent Pure ONNX TTS run produced only short bursts of audio (garbled, clipped-sounding syllables) and the perceived voice was female rather than the required authoritative male voice.

This document analyzes the observable behavior, lists probable root causes, and provides concrete next steps to fix both the garbled output and the voice selection.

Observations (from the test run)
--------------------------------
- Test executable: `lean_jve/build/Release/test_tts.exe` was run.
- Model used: `lean_jve/models/tts/en_US-lessac-medium.onnx` ("lessac/medium").
- Config used: `lean_jve/models/tts/en_US-lessac-medium.onnx.json` (sample_rate = 22050).
- Generated WAV outputs: `pure_onnx_1.wav` .. `pure_onnx_4.wav`.
- Example metrics printed during test:
  - Test 1: 8,192 samples, audio range [-0.343569, 0.467439]
  - Test 2: 9,472 samples, audio range [-0.386460, 0.491923]
  - Test 3: 11,008 samples, audio range [-0.277243, 0.306249]
  - Test 4: 15,360 samples, audio range [-0.416843, 0.535170]
- Early run (before fix) reported ONNX error: Missing Input: `input_lengths`. This was fixed by adding a proper `input_lengths` tensor.

User symptom: "short burst of garbled sound"
-------------------------------------------
- The model produced short audio segments (hundreds to a few thousand samples) rather than a full, natural-length utterance. Those short outputs are audibly garbled.
- The outputs are *valid* float32 audio and are within expected numeric range (-1..1), but they do not map to intelligible speech.

Likely root causes (ranked)
---------------------------
1. Incorrect phoneme tokenization / mapping (highest likelihood)
   - The code currently uses a simplified character→phoneme mapping (single letters to phoneme IDs) rather than a proper grapheme-to-phoneme (G2P) conversion.
   - Piper VITS expects phoneme sequences formed from the same token set used during training (espeak phonemes, IPA tokens or the exact phoneme IDs in the model config). Mismatched tokens produce invalid input to the encoder, producing short/noisy output.
   - Evidence: The implementation intentionally used a simplified map for testing and the documentation states the phoneme mapping is the common failure point.

2. Wrong phoneme ID set / token index mismatch
   - If PHONEME_TO_ID values do not match the model's `phoneme_id_map` (IDs and token strings), the model receives token indices that do not correspond to the training vocabulary, producing nonsense output or short audio.
   - We generated a small, ad-hoc `phoneme_map.h` instead of programmatically generating it from the model's `.json` config. That risks mismatched IDs.

3. Missing or incorrect special token handling (BOS/EOS/PAD)
   - If BOS/EOS/PAD IDs are wrong or missing, the model may interpret the sequence as empty/too short and return short outputs.
   - We added BOS/EOS and PAD constants, but they must match the config exactly (including numeric IDs, not just placeholders).

4. Model choice (voice characteristics)
   - The chosen model `en_US-lessac-medium` appears to produce a female-sounding voice. Voice gender is a property of the trained voice model, not something the inference code controls.
   - There is an available alternative model `en_US-joe-medium.onnx` in the repository's external model folder which typically yields a male voice; switching model files will change voice timbre and gender.

5. Input preprocessing differences (spacing, silence tokens)
   - Piper models may expect specific whitespace/pause tokens or phoneme separators used during training. A naive conversion of letters/words may omit required separators and collapse prosody.

6. Inference parameters (scales) and length/temperature
   - Noise/length-related parameters (`noise_scale`, `length_scale`, `noise_w`) affect prosody and output length. Using default values may yield unexpectedly short/staccato output for malformed phoneme sequences.

7. Output post-processing / WAV conversion (lower likelihood)
   - WAV conversion code clamps and scales samples to int16. Numeric checks show samples are within -1..1 before scaling, so the writing step is not the cause of garbling.

Evidence summary
----------------
- Numeric audio ranges show no clipping — that rules out amplification-clipping as the source of distortion.
- ONNX errors earlier pointed to missing `input_lengths` which would have caused failures; that was fixed and inference now completes.
- Short sample counts and garbled content are consistent with an encoder producing poor spectrograms due to invalid phoneme tokens.

Why the voice is female
-----------------------
- Voice gender is determined by the model checkpoint. The current model `en_US-lessac-medium` is a female-style voice.
- To obtain an authoritative male voice, a model trained to produce a male voice must be used (for example, `en_US-joe-medium.onnx` or another male-trained Piper voice). The code does not control gender at runtime — you must choose a male model at selection time or acquire a male Piper checkpoint.

Concrete recommendations and next steps
--------------------------------------
1. Immediate short-term tests (non-invasive)
   - Replace the model file used in the test with the male candidate already present in repo:
     - `lean_jve/models/tts/en_US-joe-medium.onnx` (or `external/piper_model/en_US-joe-medium.onnx`) — update `test_tts` model path to use this file and re-run the test to confirm gender.
   - Run the test and inspect metrics and WAV files. If the output remains garbled and still short, the problem is phoneme mapping, not voice model.

2. Primary fix (recommended)
   - Integrate proper G2P phoneme generation using eSpeak-ng (as documented): call `espeak_TextToPhonemes()` to get phoneme strings in the same token set used during model creation.
   - Programmatically generate `PHONEME_TO_ID` from the model JSON `phoneme_id_map` (the download script attempted this but had JSON duplicate keys issues). Use the model's `phoneme_id_map` exactly.
   - Replace the simplified `TextToPhonemeIds()` with logic that:
     - Calls eSpeak-ng to obtain phoneme tokens (IPA or model phoneme symbols as needed),
     - Splits phonemes into tokens, maps them to IDs via the `PHONEME_TO_ID` map,
     - Preserves and inserts BOS/EOS/PAD using the exact IDs from the model config.

3. Verification checklist after G2P integration
   - Validate phoneme tokenization for a few phrases by printing the phoneme string produced by eSpeak-ng and the IDs produced by mapping.
   - Ensure `input_lengths` equals the number of tokens passed to the model (not counting optional BOS/EOS if model expects otherwise). Confirm with model config.
   - Re-run `test_tts` and verify:
     - Generated audio duration is reasonable for phrase length (not just a short burst)
     - Audio intelligibility (words recognizable)
     - Audio range still within [-1,1]

4. If eSpeak-ng integration is impossible or delayed, fallback approach
   - Use Windows SAPI to generate final WAV files for production (guaranteed intelligible voices) while continuing to complete the ONNX pipeline.
   - To get authoritative male voice with SAPI, select a male system voice (for example, `Microsoft David` or OS-provided male voice). Note: SAPI bypasses ONNX synthesis.

5. Model selection guidance (voice gender)
   - Use an explicitly male Piper model for authoritative timbre. Options:
     - `en_US-joe-medium.onnx` (if available in repo)
     - Search piper voices repo for male variants and match sample rate/config.
   - Confirm model config `sample_rate` and adjust WAV writer and playback accordingly.

6. Low-level checks to run now (one-off commands)
   - Open `lean_jve/models/tts/en_US-lessac-medium.onnx.json` and inspect `phoneme_id_map` keys and special token values (`^`, `$`, `_`). Confirm numeric IDs used and replace `phoneme_map.h` with exact values.
   - Print `TextToPhonemeIds()` output for several phrases to stderr/stdout and compare to expected phoneme sequences.
   - If possible, load the model in Netron or similar to confirm input names and shapes; ensure code uses exact input names `input`, `input_lengths`, `scales`.

Suggested code changes (summary)
--------------------------------
- Stop using simplified character mapping in `TextToPhonemeIds()`.
- Add an eSpeak-ng wrapper: call `espeak_TextToPhonemes()` to obtain phoneme tokens (or use a lightweight G2P library that matches the model training set).
- Create `include/lean_jve/phoneme_map.h` programmatically from the model `.json` to ensure ID correctness.
- Allow switching model path via configuration to try male voices quickly.

Minimal immediate change to test gender
-------------------------------------
- Edit `lean_jve/tests/test_tts.cpp` to point at `en_US-joe-medium.onnx` and re-run the test to confirm the voice gender difference.

Why these actions will work
---------------------------
- Piper VITS was trained on phonemes — giving it the same token set produces coherent encoder outputs and thus intelligible audio.
- Using the same phoneme IDs that the model expects removes the primary source of mismatch.
- Switching to a male-trained model changes only the decoder's trained parameters (voice timbre) and is the correct method to change gender.

Appendix: Quick commands
------------------------
- Re-run test with male model (PowerShell):

  ```powershell
  # edit lean_jve/tests/test_tts.cpp and set modelPath to en_US-joe-medium.onnx
  cmake --build lean_jve/build --config Release
  .\lean_jve\build\Release\test_tts.exe
  start pure_onnx_1.wav
  ```

- Inspect model JSON phoneme map (PowerShell):

  ```powershell
  Get-Content lean_jve/models/tts/en_US-lessac-medium.onnx.json | Select-String -Pattern 'phoneme_id_map' -Context 0,20
  ```

- Use Netron to inspect model I/O names and shapes: open `lean_jve/models/tts/en_US-lessac-medium.onnx` in Netron.

Closing notes
-------------
- The most probable single cause of garbled, short audio is incorrect phoneme tokenization / ID mapping. Fixing G2P and ensuring the exact `phoneme_id_map` from the model config will very likely resolve intelligibility.
- The female voice is an artifact of the chosen model checkpoint — to obtain a male authoritative voice, use a male-trained Piper model such as `en_US-joe-medium.onnx` or another male voice checkpoint.

Please review and I will implement the recommended fixes in order: (1) generate phoneme map from model JSON and integrate eSpeak-ng G2P, (2) switch to male model for authoritative voice, (3) re-run and validate audio quality.
