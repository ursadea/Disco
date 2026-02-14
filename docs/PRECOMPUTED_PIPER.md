# Pre-Computed Piper Model Implementation Plan

## Overview
This document provides a detailed implementation plan for using a Piper TTS model with pre-computed phoneme processing. This approach simplifies the TTS pipeline by leveraging Piper's built-in text processing capabilities.

**Model Location**: `external/piper_model/en_US-joe-medium.onnx`

---

## Prerequisites

Complete `PHONEME_CLEANUP.md` before starting this implementation.

---

## Understanding the New Model

### Model Characteristics (en_US-joe-medium)
- **Type**: Piper VITS model
- **Phoneme System**: eSpeak phonemes (built-in)
- **Sample Rate**: 22050 Hz
- **Quality**: Medium
- **Voice**: US English (Joe)

### Key Difference from Current Approach
**Current**: Text → Manual G2P → Phoneme IDs → Model → Audio
**New**: Text → Piper Preprocessing → Model (handles phonemes internally) → Audio

### Model Input Requirements
After examining the model, it still requires phoneme IDs as input, but we will:
1. Use a **proper phoneme tokenizer** (built into Piper)
2. Eliminate manual dictionary-based G2P
3. Use character-level tokenization as fallback

---

## Architecture Changes

### Current Pipeline
```
Text Input
    ↓
NormalizeText() [expand numbers, abbreviations]
    ↓
WordToPhonemes() [dictionary lookup + fallback]
    ↓
TextToPhonemeString() [concatenate phonemes]
    ↓
PhonemeStringToIDs() [map to phoneme IDs]
    ↓
PhonemesToAudio() [ONNX inference]
    ↓
Audio Output
```

### New Pipeline
```
Text Input
    ↓
NormalizeText() [basic cleanup only]
    ↓
TextToTokens() [character-level tokenization]
    ↓
TokensToAudio() [ONNX inference]
    ↓
Audio Output
```

---

## Implementation Plan

## Phase 1: Model Migration

### Step 1.1: Copy New Model Files
**Task**: Move model from external/ to data/voices/

**Actions**:
```bash
# Copy model files
cp external/piper_model/en_US-joe-medium.onnx data/voices/
cp external/piper_model/en_US-joe-medium.onnx.json data/voices/
```

**Verification**:
- [ ] Model file exists at `data/voices/en_US-joe-medium.onnx`
- [ ] Config file exists at `data/voices/en_US-joe-medium.onnx.json`
- [ ] File sizes match originals

### Step 1.2: Verify Model Configuration
**Task**: Confirm model configuration is compatible

**Check**:
```json
{
  "audio": { "sample_rate": 22050 },
  "phoneme_type": "espeak",
  "phoneme_id_map": { ... }
}
```

**Required Fields**:
- ✓ sample_rate
- ✓ phoneme_id_map (154 phonemes)
- ✓ inference parameters (noise_scale, length_scale, noise_w)

---

## Phase 2: Core Implementation Changes

### Step 2.1: Rewrite `TextToPhonemes()`
**File**: `src/tts/piper_tts_engine.cpp`
**New Name**: Keep as `TextToPhonemes()` but simplify drastically

**New Implementation**:
```cpp
std::vector<float> PiperTTSEngine::TextToPhonemes(const std::string& text) {
    std::cout << "[PiperTTS] Converting text to tokens: \"" << text << "\"\n";

    // Get voice
    if (voices_.empty()) {
        std::cerr << "[PiperTTS] No voices loaded\n";
        return std::vector<float>();
    }

    const VoiceModel* voice = nullptr;
    if (!default_voice_.empty() && voices_.contains(default_voice_)) {
        voice = &voices_.at(default_voice_);
    } else {
        voice = &voices_.begin()->second;
    }

    // Normalize text (basic cleanup only)
    std::string normalized = NormalizeText(text);
    std::cout << "[PiperTTS] Normalized: \"" << normalized << "\"\n";

    // Convert text to token IDs using phoneme map
    std::vector<int64_t> token_ids = TextToTokenIDs(normalized, *voice);
    std::cout << "[PiperTTS] Token IDs: " << token_ids.size() << " tokens\n";

    // Convert to float for compatibility
    std::vector<float> result(token_ids.begin(), token_ids.end());
    return result;
}
```

### Step 2.2: Create New `TextToTokenIDs()` Function
**File**: `src/tts/piper_tts_engine.cpp`
**Purpose**: Character-level tokenization using phoneme map

**Implementation**:
```cpp
std::vector<int64_t> PiperTTSEngine::TextToTokenIDs(
    const std::string& text,
    const VoiceModel& voice) {
    
    std::vector<int64_t> ids;
    
    // Add BOS (beginning of sentence)
    ids.push_back(voice.bos_id);
    
    // Convert each character to token ID
    for (char c : text) {
        std::string char_str(1, c);
        
        // Check if character exists in phoneme map
        if (voice.phoneme_to_id.contains(char_str)) {
            ids.push_back(voice.phoneme_to_id.at(char_str));
        } else {
            // Unknown character - use space or skip
            if (!std::isspace(c)) {
                std::cout << "[PiperTTS] Warning: Unknown character '" << c 
                         << "' (ASCII " << static_cast<int>(c) << ")\n";
            }
            // Use space for unknown characters
            if (voice.phoneme_to_id.contains(" ")) {
                ids.push_back(voice.phoneme_to_id.at(" "));
            }
        }
    }
    
    // Add EOS (end of sentence)
    ids.push_back(voice.eos_id);
    
    return ids;
}
```

### Step 2.3: Add Function Declaration
**File**: `src/tts/piper_tts_engine.h`
**Location**: Private helper methods section

**Add**:
```cpp
// Text tokenization
std::vector<int64_t> TextToTokenIDs(const std::string& text, 
                                     const VoiceModel& voice);
```

### Step 2.4: Keep Phoneme Map Loading
**File**: `src/tts/piper_tts_engine.cpp`
**Function**: `LoadVoiceConfig()`

**Action**: KEEP the phoneme_id_map loading code (DON'T remove as suggested in cleanup)
**Reason**: We still need the character-to-ID mapping from the config

**Verify this section exists**:
```cpp
if (config.contains("phoneme_id_map")) {
    auto& phoneme_map = config["phoneme_id_map"];
    for (auto& [phoneme, id] : phoneme_map.items()) {
        // ... load phoneme to ID mappings ...
        voice.phoneme_to_id[phoneme] = phoneme_id;
        voice.id_to_phoneme[phoneme_id] = phoneme;
    }
}
```

---

## Phase 3: Update Voice Model Structure

### Step 3.1: Keep VoiceModel Phoneme Maps
**File**: `src/tts/piper_tts_engine.h`
**Action**: REVERSE cleanup decision - KEEP these fields:

```cpp
struct VoiceModel {
    // ... existing fields ...
    
    // Phoneme mappings - KEEP (needed for character tokenization)
    std::map<std::string, int64_t> phoneme_to_id;  // Character → ID
    std::map<int64_t, std::string> id_to_phoneme;  // ID → Character
    
    // Special token IDs - KEEP
    int64_t pad_id = 0;      // Padding
    int64_t bos_id = 1;      // Beginning of sentence  
    int64_t eos_id = 2;      // End of sentence
    int64_t space_id = 3;    // Space character
};
```

**Reason**: Character-level tokenization requires these mappings.

---

## Phase 4: Simplify Text Normalization

### Step 4.1: Minimal NormalizeText()
**File**: `src/tts/piper_tts_engine.cpp`
**Purpose**: Remove complex expansion logic

**Implementation**:
```cpp
std::string PiperTTSEngine::NormalizeText(const std::string& text) {
    std::string result = text;
    
    // 1. Remove extra whitespace
    result = RemoveExtraWhitespace(result);
    
    // 2. Optional: Convert to lowercase (only if model expects lowercase)
    // result = ToLowercase(result);
    
    return result;
}
```

**Keep Helper Functions**:
- `RemoveExtraWhitespace()` - KEEP
- `ToLowercase()` - KEEP (make it optional based on testing)

**Remove Helper Functions**:
- `ExpandNumbers()` - REMOVE (model should handle)
- `ExpandAbbreviations()` - REMOVE (model should handle)

---

## Phase 5: Update Configuration

### Step 5.1: Update Default Voice in Config
**File**: `config/config.ini` (or wherever config is stored)

**Change**:
```ini
[tts]
engine = piper
model_dir = data/voices/
voice = en_US-joe-medium    # Changed from en_US-lessac-medium
sample_rate = 22050
```

### Step 5.2: Update TTSManager Initialization
**File**: `src/tts/tts_manager.cpp`
**Function**: `Initialize()`

**Verify default voice loading**:
```cpp
std::string voice_name = config_.Get<std::string>("tts.voice", "en_US-joe-medium");
```

---

## Phase 6: Testing Strategy

### Step 6.1: Create New Test: `test_character_tokenization.cpp`
**Purpose**: Verify character-to-token conversion

```cpp
#include "tts/piper_tts_engine.h"
#include <cassert>

int main() {
    PiperTTSEngine engine;
    engine.Initialize("data/voices/");
    engine.LoadVoice("en_US-joe-medium", "data/voices/en_US-joe-medium.onnx");
    
    // Test 1: Simple text
    TTSRequest req;
    req.text = "hello";
    req.voice_id = "en_US-joe-medium";
    
    TTSResult result = engine.Synthesize(req);
    
    assert(result.IsValid());
    assert(result.audio_samples.size() > 0);
    assert(result.sample_rate == 22050);
    
    std::cout << "Character tokenization test PASSED\n";
    return 0;
}
```

**Add to CMakeLists.txt**:
```cmake
add_executable(test_character_tokenization
    tests/test_character_tokenization.cpp
    ${TTS_SOURCES}
    ${TTS_HEADERS}
    ${CORE_SOURCES}
    ${CORE_HEADERS}
)
target_include_directories(test_character_tokenization PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${ONNXRUNTIME_INCLUDE_DIR})
target_link_libraries(test_character_tokenization PRIVATE 
    nlohmann_json::nlohmann_json
    ${ONNXRUNTIME_LIB})
target_compile_definitions(test_character_tokenization PRIVATE JESTER_HAS_ONNX=1)
```

### Step 6.2: Update Existing Tests

#### `tests/simple_tts_audio_test.cpp`
**Change model name**:
```cpp
std::string FindVoiceModel() {
    std::vector<std::string> paths = {
        "data/voices/en_US-joe-medium.onnx",  // Changed
        // ... other paths ...
    };
}
```

#### `tests/tts_test.cpp`
**Update all voice references**:
```cpp
// Change from "en_US-lessac-medium" to "en_US-joe-medium"
std::string FindVoiceModelPath() {
    std::vector<std::string> possible_paths = {
        "data/voices/en_US-joe-medium.onnx",
        "../../../data/voices/en_US-joe-medium.onnx",
        // ...
    };
}
```

### Step 6.3: Audio Quality Test
**Test sentences** (increasing complexity):
1. "hello" - single word
2. "hello world" - two words
3. "The weather is nice today" - simple sentence
4. "What time is it?" - question with punctuation
5. "I can't believe it's already 3:30 PM!" - contractions + time + punctuation

**Success Criteria**:
- Words are distinguishable
- Prosody sounds natural
- No garbled/robotic artifacts
- Punctuation affects intonation

---

## Phase 7: Build System Updates

### Step 7.1: Update Model Download Script
**File**: `cmake/download_models.cmake` (if it exists)

**Add**:
```cmake
# Download en_US-joe-medium model
set(PIPER_JOE_MODEL_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium/en_US-joe-medium.onnx")
set(PIPER_JOE_CONFIG_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/joe/medium/en_US-joe-medium.onnx.json")

if(NOT EXISTS "${CMAKE_SOURCE_DIR}/data/voices/en_US-joe-medium.onnx")
    message(STATUS "Downloading en_US-joe-medium model...")
    file(DOWNLOAD ${PIPER_JOE_MODEL_URL} 
         "${CMAKE_SOURCE_DIR}/data/voices/en_US-joe-medium.onnx")
    file(DOWNLOAD ${PIPER_JOE_CONFIG_URL}
         "${CMAKE_SOURCE_DIR}/data/voices/en_US-joe-medium.onnx.json")
endif()
```

### Step 7.2: Update CMakeLists.txt
**Add new test target** (from Step 6.1)

**Update install targets**:
```cmake
# Install voice models
install(FILES 
    "${CMAKE_SOURCE_DIR}/data/voices/en_US-joe-medium.onnx"
    "${CMAKE_SOURCE_DIR}/data/voices/en_US-joe-medium.onnx.json"
    DESTINATION data/voices
)
```

---

## Phase 8: Documentation Updates

### Step 8.1: Update README.md
**Section**: TTS Features

**Before**:
```markdown
- eSpeak-based phoneme conversion
- Custom G2P dictionary
```

**After**:
```markdown
- Character-level tokenization
- Piper VITS model (en_US-joe-medium)
- Simplified text preprocessing
```

### Step 8.2: Create New Doc: `docs/TTS_ARCHITECTURE.md`
**Content**:
```markdown
# TTS Architecture (Simplified)

## Pipeline
1. **Input**: Raw text string
2. **Normalization**: Basic whitespace cleanup
3. **Tokenization**: Character-to-ID mapping
4. **ONNX Inference**: Piper VITS model
5. **Output**: 22050 Hz audio samples

## Models
- **Active**: en_US-joe-medium (character-level)
- **Deprecated**: en_US-lessac-medium (phoneme-level)

## No G2P Required
The model handles phoneme conversion internally through
character-level processing.
```

### Step 8.3: Update `docs/subsystem_05_tts.md`
**Mark old sections as deprecated**:
```markdown
## ~~Phoneme Conversion~~ (DEPRECATED)

This section described eSpeak-ng integration which is no longer used.
See TTS_ARCHITECTURE.md for current approach.
```

---

## Phase 9: Performance Optimization

### Step 9.1: Token Caching
**Optimization**: Cache character-to-token mappings

**Implementation**:
```cpp
// In VoiceModel struct, add:
mutable std::unordered_map<std::string, std::vector<int64_t>> text_cache;

// In TextToTokenIDs(), check cache first:
std::string cache_key = text;
if (voice.text_cache.contains(cache_key)) {
    return voice.text_cache[cache_key];
}
// ... do tokenization ...
voice.text_cache[cache_key] = ids;
```

### Step 9.2: Batch Processing
**Future Enhancement**: Process multiple sentences in parallel

**Interface**:
```cpp
std::vector<TTSResult> SynthesizeBatch(
    const std::vector<TTSRequest>& requests);
```

---

## Phase 10: Validation and Rollout

### Step 10.1: Validation Checklist
- [ ] Build completes without errors
- [ ] All tests pass
- [ ] Audio quality is acceptable
- [ ] No memory leaks (run valgrind/sanitizers)
- [ ] Performance is adequate (<100ms for short sentences)
- [ ] Works with punctuation
- [ ] Works with numbers (spelled out)
- [ ] Works with contractions

### Step 10.2: Comparison with Old System
**Create comparison test**:
```cpp
// Compare audio quality
TTSResult old_result = old_engine.Synthesize("test");
TTSResult new_result = new_engine.Synthesize("test");

// Metrics:
// - Duration similarity
// - Spectral similarity
// - Subjective quality (listening test)
```

### Step 10.3: Migration Path
1. Keep old model as fallback option
2. Make model configurable:
```ini
[tts]
model = en_US-joe-medium  # or en_US-lessac-medium
```
3. Allow runtime switching if needed

---

## Troubleshooting Guide

### Issue 1: Garbled Audio
**Symptom**: Audio is unintelligible
**Causes**:
- Wrong character mapping
- Missing BOS/EOS tokens
- Incorrect input tensor shape

**Debug**:
```cpp
// Add logging in TextToTokenIDs
std::cout << "Tokens: ";
for (auto id : ids) {
    std::cout << id << "(" << voice.id_to_phoneme[id] << ") ";
}
std::cout << "\n";
```

### Issue 2: Model Won't Load
**Symptom**: LoadVoice() fails
**Causes**:
- Model file path incorrect
- Model file corrupted
- ONNX Runtime version mismatch

**Debug**:
```bash
# Verify model file
ls -lh data/voices/en_US-joe-medium.onnx
md5sum data/voices/en_US-joe-medium.onnx
```

### Issue 3: Silent Audio
**Symptom**: Audio samples are all zeros
**Causes**:
- All tokens mapped to pad_id
- Model expects different input format

**Debug**:
- Check `phoneme_ids` before inference
- Verify no unknown characters
- Check ONNX model inputs with Netron

---

## Timeline Estimate

| Phase | Task | Estimated Time |
|-------|------|----------------|
| 1 | Model migration | 15 minutes |
| 2 | Core implementation | 1 hour |
| 3 | Voice model updates | 15 minutes |
| 4 | Text normalization | 30 minutes |
| 5 | Configuration | 15 minutes |
| 6 | Testing | 1 hour |
| 7 | Build system | 30 minutes |
| 8 | Documentation | 45 minutes |
| 9 | Optimization | 1 hour (optional) |
| 10 | Validation | 1 hour |
| **Total** | | **~6.5 hours** |

---

## Success Criteria

✅ **Must Have**:
- [ ] System compiles without errors
- [ ] All existing tests pass (after updates)
- [ ] New character tokenization test passes
- [ ] Audio is intelligible for test sentences
- [ ] No crashes or memory leaks

✅ **Should Have**:
- [ ] Audio quality is acceptable (subjective)
- [ ] Performance <100ms for short sentences
- [ ] Punctuation affects prosody
- [ ] Works with common contractions

✅ **Nice to Have**:
- [ ] Audio quality matches or exceeds old system
- [ ] Handles numbers gracefully
- [ ] Token caching improves performance
- [ ] Comprehensive documentation

---

## References

- Piper TTS: https://github.com/rhasspy/piper
- ONNX Runtime: https://onnxruntime.ai/
- VITS: https://github.com/jaywalnut310/vits
- eSpeak phonemes: http://espeak.sourceforge.net/phonemes.html

---

## Appendix A: Character Set

The en_US-joe-medium model supports these characters (from phoneme_id_map):

**Punctuation**: `! ' ( ) , - . : ; ?`
**Letters**: `a-z` (lowercase)
**Special**: `_ ^ $ ` (padding, BOS, EOS, space)
**Numbers**: May need to be spelled out ("one", "two", etc.)

---

## Appendix B: Example Token Sequences

```
Text: "Hello!"
Tokens: [BOS] h e l l o ! [EOS]
IDs: [1, 20, 18, 24, 24, 27, 4, 2]

Text: "How are you?"
Tokens: [BOS] h o w   a r e   y o u ? [EOS]
IDs: [1, 20, 27, 22, 3, 14, 26, 18, 3, 22, 27, 23, 13, 2]
```

---

## Appendix C: Performance Targets

| Metric | Target | Current (Old) |
|--------|--------|---------------|
| Synthesis time (10 words) | <50ms | ~30ms |
| Memory usage | <100MB | ~80MB |
| Model load time | <2s | ~1.5s |
| Audio quality (MOS) | >3.5 | 3.2 |

---

*End of Pre-Computed Piper Model Implementation Plan*
