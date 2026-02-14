# Phoneme Processing Cleanup Plan

## Overview
This document outlines the step-by-step process to remove unnecessary grapheme-to-phoneme (G2P) conversion code from the Jester Voice Control System. The goal is to simplify the TTS pipeline by relying on Piper models that handle phoneme conversion internally or use pre-computed phoneme mappings more efficiently.

## Assumptions
- Piper model handles text normalization internally
- eSpeak phoneme conversion will NOT be used
- Simple character-to-phoneme mapping is insufficient for quality speech
- New model at `external/piper_model/en_US-joe-medium.onnx` will be used

---

## Phase 1: Identify Removable Code

### 1.1 Files That Can Be Completely Removed
None - all existing files contain other functionality we need.

### 1.2 Functions to Remove from `piper_tts_engine.cpp`

#### Text Normalization Functions (Keep for now - may be useful)
These might still be needed for basic cleanup:
- `ToLowercase()` - KEEP (minimal preprocessing)
- `RemoveExtraWhitespace()` - KEEP (cleanup)
- `ExpandNumbers()` - REMOVE (model should handle)
- `ExpandAbbreviations()` - REMOVE (model should handle)
- `NormalizeText()` - MODIFY (simplify to just lowercase + whitespace)

#### G2P Conversion Functions (Remove completely)
- `WordToPhonemes()` - REMOVE (entire function with dictionary)
- `TextToPhonemeString()` - REMOVE (no longer needed)
- `PhonemeStringToIDs()` - REMOVE (model handles this)
- `SplitWords()` - REMOVE (no longer needed)

#### Functions to Keep/Modify
- `TextToPhonemes()` - REPLACE with simpler text-to-token conversion
- `PhonemesToAudio()` - RENAME to `TextToAudio()` and modify input type

### 1.3 Code Sections to Remove from `piper_tts_engine.h`

```cpp
// REMOVE these helper method declarations:
std::string ToLowercase(const std::string& text);          // KEEP (basic)
std::string RemoveExtraWhitespace(const std::string& text); // KEEP (basic)
std::string ExpandNumbers(const std::string& text);         // REMOVE
std::string ExpandAbbreviations(const std::string& text);   // REMOVE

// G2P helpers - REMOVE ALL
std::string TextToPhonemeString(const std::string& text, const VoiceModel& voice);
std::vector<int64_t> PhonemeStringToIDs(const std::string& phoneme_str, 
                                         const VoiceModel& voice);
std::string WordToPhonemes(const std::string& word);
std::vector<std::string> SplitWords(const std::string& text);
```

### 1.4 Data Structures to Modify in `piper_tts_engine.h`

```cpp
struct VoiceModel {
    // ... existing fields ...
    
    // REMOVE - no longer needed for phoneme mapping:
    std::map<std::string, int64_t> phoneme_to_id;    // REMOVE
    std::map<int64_t, std::string> id_to_phoneme;    // REMOVE
    int64_t pad_id = 0;      // KEEP (may still be used)
    int64_t bos_id = 1;      // KEEP (may still be used)
    int64_t eos_id = 2;      // KEEP (may still be used)
    int64_t space_id = 3;    // REMOVE (not needed)
};
```

### 1.5 Tests to Remove/Modify

#### `tests/test_text_to_phonemes.cpp`
- **Action**: REMOVE entire file (no longer testing phoneme conversion)
- **Replacement**: Create `tests/test_text_to_audio.cpp` for end-to-end testing

#### `tests/test_loadvoice.cpp`
- **Action**: MODIFY - remove phoneme map verification
- **Changes**: 
  - Remove checks for `phoneme_to_id.size()`
  - Remove checks for special phoneme IDs

#### `tests/tts_test.cpp`
- **Action**: KEEP but update expectations
- **Changes**: Update console output checks (no more phoneme conversion logs)

---

## Phase 2: Build System Cleanup

### 2.1 CMakeLists.txt Changes

```cmake
# REMOVE test_text_to_phonemes target (around line 610-650)
# Remove this entire block:
add_executable(test_text_to_phonemes
    tests/test_text_to_phonemes.cpp
    ...
)
# ... all related target_* commands ...

# UPDATE message
# OLD: message(STATUS "  • test_text_to_phonemes: ✓ Enabled")
# NEW: (remove this line)
```

### 2.2 Documentation Updates

Files to update:
- `docs/synthesis_implementation_plan.md` - Mark Phase 2 as "DEPRECATED"
- `README.md` - Update TTS architecture description
- `docs/subsystem_05_tts.md` - Simplify pipeline description

---

## Phase 3: Step-by-Step Cleanup Procedure

### Step 3.1: Backup Current Code
```bash
git checkout -b cleanup/remove-g2p-conversion
git commit -m "Checkpoint before G2P removal"
```

### Step 3.2: Remove Test File
```bash
# Remove phoneme conversion test
rm tests/test_text_to_phonemes.cpp
```

### Step 3.3: Update CMakeLists.txt
1. Open `CMakeLists.txt`
2. Search for `test_text_to_phonemes`
3. Remove entire target definition (approximately lines 610-650)
4. Remove associated message(STATUS ...)
5. Save file

### Step 3.4: Modify `piper_tts_engine.h`
1. Open `src/tts/piper_tts_engine.h`
2. Remove helper method declarations:
   - `ExpandNumbers()`
   - `ExpandAbbreviations()`
   - `TextToPhonemeString()`
   - `PhonemeStringToIDs()`
   - `WordToPhonemes()`
   - `SplitWords()`
3. Modify `VoiceModel` struct:
   - Remove `phoneme_to_id` map
   - Remove `id_to_phoneme` map
   - Remove `space_id` field
4. Save file

### Step 3.5: Modify `piper_tts_engine.cpp`
1. Open `src/tts/piper_tts_engine.cpp`
2. Remove function implementations:
   - `ExpandNumbers()` - delete entire function
   - `ExpandAbbreviations()` - delete entire function
   - `WordToPhonemes()` - delete entire function + dictionary
   - `TextToPhonemeString()` - delete entire function
   - `PhonemeStringToIDs()` - delete entire function
   - `SplitWords()` - delete entire function
3. Simplify `NormalizeText()`:
```cpp
std::string PiperTTSEngine::NormalizeText(const std::string& text) {
    std::string result = text;
    
    // 1. Convert to lowercase
    result = ToLowercase(result);
    
    // 2. Remove extra whitespace
    result = RemoveExtraWhitespace(result);
    
    return result;
}
```
4. Save file

### Step 3.6: Update `LoadVoiceConfig()`
1. In `piper_tts_engine.cpp`, find `LoadVoiceConfig()` function
2. Comment out or remove phoneme_id_map extraction:
```cpp
// COMMENT OUT THIS SECTION:
/*
if (config.contains("phoneme_id_map")) {
    auto& phoneme_map = config["phoneme_id_map"];
    // ... entire phoneme map loading code ...
}
*/
```
3. Save file

### Step 3.7: Build and Verify Cleanup
```bash
# Build the project
cmake --build out/build/x64-debug

# Verify compilation (expect some warnings about unused code)
# Errors are expected at this point - Phase 4 will fix them
```

### Step 3.8: Update Remaining Tests
1. Open `tests/test_loadvoice.cpp`
2. Remove or comment out phoneme map checks
3. Save and commit:
```bash
git add -A
git commit -m "Phase 3: Cleanup G2P conversion code"
```

---

## Phase 4: Expected Compilation Errors

After cleanup, these compilation errors are expected:

### 4.1 `TextToPhonemes()` Issues
**Error**: Function returns phoneme IDs but calls removed functions
**Location**: `piper_tts_engine.cpp` line ~280
**Fix**: Will be addressed in PRECOMPUTED_PIPER.md implementation

### 4.2 `Synthesize()` Issues  
**Error**: Calls `TextToPhonemes()` which needs rewrite
**Location**: `piper_tts_engine.cpp` line ~75
**Fix**: Will be addressed in PRECOMPUTED_PIPER.md implementation

### 4.3 Test Failures
**Error**: Tests expect phoneme conversion logs
**Location**: Various test files
**Fix**: Update test expectations in PRECOMPUTED_PIPER.md

---

## Phase 5: Verification Checklist

After cleanup, verify:

- [ ] `test_text_to_phonemes.cpp` removed
- [ ] CMakeLists.txt no longer references removed test
- [ ] All G2P helper functions removed from `.cpp`
- [ ] All G2P helper declarations removed from `.h`
- [ ] `VoiceModel` struct simplified
- [ ] `LoadVoiceConfig()` no longer loads phoneme maps
- [ ] `NormalizeText()` simplified
- [ ] Git commit created for cleanup phase
- [ ] Documentation updated (marked as Phase 6)

---

## Phase 6: Documentation Updates

### 6.1 Update `README.md`
**Section**: TTS Architecture
**Change**: Remove "Grapheme-to-Phoneme Conversion" step

### 6.2 Update `docs/subsystem_05_tts.md`
**Section**: Pipeline Description
**Change**: Simplify to:
```
Text → Normalize → Tokenize → ONNX Inference → Audio
```

### 6.3 Mark Deprecated Docs
Add notice to these files:
- `docs/synthesis_implementation_plan.md`
  ```markdown
  > **DEPRECATED**: This plan was for eSpeak-based G2P conversion.
  > See PRECOMPUTED_PIPER.md for current approach.
  ```

---

## Timeline Estimate

| Phase | Task | Estimated Time |
|-------|------|----------------|
| 1 | Identify code to remove | 15 minutes |
| 2 | Plan build system changes | 10 minutes |
| 3 | Execute cleanup | 30 minutes |
| 4 | Verify compilation errors | 10 minutes |
| 5 | Run verification checklist | 15 minutes |
| 6 | Update documentation | 20 minutes |
| **Total** | | **~1.5 hours** |

---

## Rollback Plan

If cleanup causes unexpected issues:

```bash
# Rollback to checkpoint
git checkout main
git branch -D cleanup/remove-g2p-conversion

# Or undo specific commits
git revert HEAD~3..HEAD  # Undo last 3 commits
```

---

## Notes

- This cleanup is **prerequisite** for PRECOMPUTED_PIPER.md implementation
- After cleanup, system will NOT compile until new implementation is added
- Consider doing cleanup and new implementation in same PR
- Keep backup of current working code before starting

---

## References

- Original implementation: `src/tts/piper_tts_engine.cpp`
- Piper documentation: https://github.com/rhasspy/piper
- Synthesis plan (deprecated): `docs/synthesis_implementation_plan.md`
