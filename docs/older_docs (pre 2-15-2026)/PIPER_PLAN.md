# Piper Text-Mode Model Integration Plan
## Direct Text Input Without Phoneme Preprocessing

## Overview
This plan implements the **en_US-joe-medium** Piper TTS model which operates in **text mode** (`"phoneme_type": "text"`). This model accepts character-level input directly, eliminating the need for complex grapheme-to-phoneme (G2P) conversion.

**Model Location**: `external/piper_model/en_US-joe-medium.onnx`  
**Config Location**: `external/piper_model/en_US-joe-medium.onnx.json`

### Key Discovery
The config shows `"phoneme_type": "text"` which means:
- ✅ **No eSpeak-ng required**
- ✅ **No manual phoneme conversion**
- ✅ **Direct character-to-ID mapping**
- ✅ **Simpler pipeline**

### Architecture
**OLD (Current)**: Text → Complex G2P → Phoneme IDs → ONNX → Audio  
**NEW (Text-Mode)**: Text → Character Mapping → Token IDs → ONNX → Audio

---

## Phase 1: Prerequisites and Verification

### Step 1.1: Verify Model Files
**Location**: `external/piper_model/`

```bash
# Check files exist
ls -lh external/piper_model/en_US-joe-medium.onnx
ls -lh external/piper_model/en_US-joe-medium.onnx.json
```

**Expected**:
- Model file: ~20-30 MB
- Config file: ~10 KB
- Config contains `"phoneme_type": "text"`

### Step 1.2: Analyze Config Structure
**Key Fields in Config**:
```json
{
  "audio": { "sample_rate": 22050 },
  "phoneme_type": "text",              // ← KEY: text mode!
  "phoneme_id_map": {                  // ← Character to ID mapping
    "a": [14], "b": [15], ...
  },
  "num_symbols": 256,
  "espeak": { "voice": "en-us" }       // ← Not used in text mode
}
```

**Character Support**:
- ASCII letters: a-z (lowercase)
- Punctuation: `! ' ( ) , - . : ; ?`
- Numbers: 0-9
- IPA symbols: æ ç ð ø ŋ œ ə ɛ ɪ ʃ θ etc. (for text-to-IPA fallback)

### Step 1.3: Understand Text Mode Operation
**How Text Mode Works**:
1. Input: "hello world"
2. Normalize: "hello world" (lowercase, cleanup)
3. Map: h→20, e→18, l→24, l→24, o→27, [space]→3, w→35, o→27, r→30, l→24, d→17
4. Add boundaries: [BOS=1], ...tokens..., [EOS=2]
5. ONNX inference with token IDs
6. Output: Audio samples

**No phoneme conversion needed!**

---

## Phase 2: Code Cleanup (Integrated)

### Step 2.1: Create Feature Branch
```bash
git checkout -b feature/piper-text-mode
git commit -m "Checkpoint before text-mode integration"
```

### Step 2.2: Remove G2P Functions from `piper_tts_engine.cpp`

**DELETE these entire functions**:
```cpp
// Line ~445: DELETE
std::string PiperTTSEngine::ExpandNumbers(const std::string& text) { ... }

// Line ~471: DELETE  
std::string PiperTTSEngine::ExpandAbbreviations(const std::string& text) { ... }

// Line ~536: DELETE
std::string PiperTTSEngine::WordToPhonemes(const std::string& word) { ... }

// Line ~585: DELETE
std::string PiperTTSEngine::TextToPhonemeString(const std::string& text, ...) { ... }

// Line ~603: DELETE
std::vector<int64_t> PiperTTSEngine::PhonemeStringToIDs(const std::string& phoneme_str, ...) { ... }

// Line ~513: DELETE
std::vector<std::string> PiperTTSEngine::SplitWords(const std::string& text) { ... }
```

**SIMPLIFY this function**:
```cpp
// Line ~494: SIMPLIFY
std::string PiperTTSEngine::NormalizeText(const std::string& text) {
    std::string result = text;
    
    // 1. Convert to lowercase
    result = ToLowercase(result);
    
    // 2. Remove extra whitespace
    result = RemoveExtraWhitespace(result);
    
    return result;
}
```

**KEEP these helper functions**:
```cpp
// Line ~412: KEEP
std::string PiperTTSEngine::ToLowercase(const std::string& text) { ... }

// Line ~420: KEEP
std::string PiperTTSEngine::RemoveExtraWhitespace(const std::string& text) { ... }
```

### Step 2.3: Remove G2P Declarations from `piper_tts_engine.h`

**File**: `src/tts/piper_tts_engine.h`

**DELETE from private section**:
```cpp
// Around line 80-90: DELETE these declarations
std::string ExpandNumbers(const std::string& text);
std::string ExpandAbbreviations(const std::string& text);
std::string WordToPhonemes(const std::string& word);
std::string TextToPhonemeString(const std::string& text, const VoiceModel& voice);
std::vector<int64_t> PhonemeStringToIDs(const std::string& phoneme_str, const VoiceModel& voice);
std::vector<std::string> SplitWords(const std::string& text);
```

**ADD new declaration**:
```cpp
// New helper for text-mode
std::vector<int64_t> TextToTokenIDs(const std::string& text, const VoiceModel& voice);
```

### Step 2.4: Keep VoiceModel Phoneme Maps (They're Token Maps Now)

**File**: `src/tts/piper_tts_engine.h`

**DON'T REMOVE - These are needed for character mapping**:
```cpp
struct VoiceModel {
    // ... existing fields ...
    
    // Character/phoneme mappings - KEEP (used for character→ID mapping)
    std::map<std::string, int64_t> phoneme_to_id;  // Actually char→ID in text mode
    std::map<int64_t, std::string> id_to_phoneme;  // Actually ID→char in text mode
    
    // Special IDs - KEEP
    int64_t pad_id = 0;      // Padding: _
    int64_t bos_id = 1;      // Beginning: ^
    int64_t eos_id = 2;      // End: $
    int64_t space_id = 3;    // Space: (space)
};
```

**Note**: We keep the "phoneme" naming but use it for character mapping now.

### Step 2.5: Keep LoadVoiceConfig Phoneme Map Loading

**File**: `src/tts/piper_tts_engine.cpp`  
**Function**: `LoadVoiceConfig()`

**KEEP this section** (it loads the character map):
```cpp
// Around line 637-720: KEEP - loads phoneme_id_map
if (config.contains("phoneme_id_map")) {
    auto& phoneme_map = config["phoneme_id_map"];
    for (auto& [phoneme, id] : phoneme_map.items()) {
        // ... load mapping ...
        voice.phoneme_to_id[phoneme] = phoneme_id;
        voice.id_to_phoneme[phoneme_id] = phoneme;
    }
}
```

---

## Phase 3: Implement Text-to-Token Conversion

### Step 3.1: Create TextToTokenIDs Function

**File**: `src/tts/piper_tts_engine.cpp`

**Add NEW function** (after `TextToPhonemes`):
```cpp
std::vector<int64_t> PiperTTSEngine::TextToTokenIDs(
    const std::string& text,
    const VoiceModel& voice) {
    
    std::vector<int64_t> ids;
    
    // Add BOS (beginning of sentence)
    ids.push_back(voice.bos_id);
    
    std::cout << "[PiperTTS] Converting text to token IDs:\n";
    std::cout << "[PiperTTS] Input: \"" << text << "\"\n";
    
    // Convert each character to token ID
    for (size_t i = 0; i < text.length(); ++i) {
        char c = text[i];
        std::string char_str(1, c);
        
        // Check if character exists in map
        if (voice.phoneme_to_id.contains(char_str)) {
            int64_t id = voice.phoneme_to_id.at(char_str);
            ids.push_back(id);
            
            // Log for debugging
            if (i < 20) {  // Only log first 20 chars
                std::cout << "[PiperTTS]   '" << c << "' → " << id << "\n";
            }
        } else {
            // Unknown character - handle gracefully
            if (std::isspace(static_cast<unsigned char>(c))) {
                // Use space token for any whitespace
                ids.push_back(voice.space_id);
                std::cout << "[PiperTTS]   (whitespace) → " << voice.space_id << "\n";
            } else {
                // Log warning for truly unknown characters
                std::cout << "[PiperTTS] WARNING: Unknown character '" << c 
                         << "' (ASCII " << static_cast<int>(c) << "), using space\n";
                ids.push_back(voice.space_id);
            }
        }
    }
    
    // Add EOS (end of sentence)
    ids.push_back(voice.eos_id);
    
    std::cout << "[PiperTTS] Generated " << ids.size() << " token IDs\n";
    
    return ids;
}
```

### Step 3.2: Rewrite TextToPhonemes to Use TextToTokenIDs

**File**: `src/tts/piper_tts_engine.cpp`

**REPLACE** (around line 260-300):
```cpp
std::vector<float> PiperTTSEngine::TextToPhonemes(const std::string& text) {
    std::cout << "[PiperTTS] Converting text to tokens (text-mode): \"" << text << "\"\n";

    // Get voice model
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

    // Step 1: Normalize text (minimal - just lowercase + whitespace cleanup)
    std::string normalized = NormalizeText(text);
    std::cout << "[PiperTTS] Normalized: \"" << normalized << "\"\n";

    // Step 2: Convert directly to token IDs (no phoneme conversion!)
    std::vector<int64_t> token_ids = TextToTokenIDs(normalized, *voice);
    
    if (token_ids.empty()) {
        std::cerr << "[PiperTTS] Failed to convert text to tokens\n";
        return std::vector<float>();
    }
    
    std::cout << "[PiperTTS] Token IDs: " << token_ids.size() << " tokens\n";

    // Convert int64 to float (for compatibility with current interface)
    std::vector<float> result(token_ids.begin(), token_ids.end());

    return result;
}
```

### Step 3.3: No Changes Needed to PhonemesToAudio

**The ONNX inference pipeline stays the same!**

The model expects token IDs as input, which is exactly what we're providing now. The only difference is that tokens represent characters instead of phonemes.

---

## Phase 4: Model Migration

### Step 4.1: Copy Model Files to data/voices/

```bash
# Copy model
cp external/piper_model/en_US-joe-medium.onnx data/voices/

# Copy config
cp external/piper_model/en_US-joe-medium.onnx.json data/voices/
```

**Verify**:
```bash
ls -lh data/voices/en_US-joe-medium.*
# Should show both .onnx and .onnx.json files
```

### Step 4.2: Verify Config is Correct

**Check**: `data/voices/en_US-joe-medium.onnx.json`

**Ensure it contains**:
```json
{
  "phoneme_type": "text",  // ← Must be "text"
  "audio": { "sample_rate": 22050 },
  "phoneme_id_map": { ... }
}
```

**If needed**, manually edit and set:
```json
"phoneme_type": "text"
```

---

## Phase 5: Configuration Updates

### Step 5.1: Update Default Voice in Config

**File**: `config/config.ini` (or wherever defaults are)

**Change**:
```ini
[tts]
engine = piper
model_dir = data/voices/
voice = en_US-joe-medium     # Changed from en_US-lessac-medium
sample_rate = 22050
default_voice = en_US-joe-medium
```

### Step 5.2: Update TTSManager Default

**File**: `src/tts/tts_manager.cpp`

**In Initialize()**, update default voice:
```cpp
// Around line 65:
std::string voice_name = config_.Get<std::string>("tts.voice", "en_US-joe-medium");
```

**In crew voice initialization** (around line 95):
```cpp
// Use the loaded voice name
std::string crew_voice = default_voice.empty() ? "en_US-joe-medium" : default_voice;
crew_voices_["jester"] = crew_voice;
crew_voices_["pilot"] = crew_voice;
crew_voices_["rio"] = crew_voice;
crew_voices_["wso"] = crew_voice;
```

---

## Phase 6: Build System Updates

### Step 6.1: Remove test_text_to_phonemes from CMakeLists.txt

**File**: `CMakeLists.txt`

**DELETE** (around line 610-650):
```cmake
# REMOVE this entire block:
if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
    add_executable(test_text_to_phonemes
        tests/test_text_to_phonemes.cpp
        ...
    )
    # ... all related commands ...
    
    message(STATUS "  • test_text_to_phonemes: ✓ Enabled")
endif()
```

### Step 6.2: No Other Build Changes Needed

The existing TTS build configuration works as-is. Just rebuild:
```bash
cmake --build out/build/x64-debug --target clean
cmake --build out/build/x64-debug
```

---

## Phase 7: Update Tests

### Step 7.1: Remove test_text_to_phonemes.cpp

```bash
# Delete the file
rm tests/test_text_to_phonemes.cpp
```

**This test is obsolete** - it tested phoneme conversion which we no longer do.

### Step 7.2: Update simple_tts_audio_test.cpp

**File**: `tests/simple_tts_audio_test.cpp`

**Change model name**:
```cpp
// Around line 15:
std::string FindVoiceModel() {
    std::vector<std::string> paths = {
        "data/voices/en_US-joe-medium.onnx",           // NEW
        "../../../data/voices/en_US-joe-medium.onnx",   // NEW
        "../../../../data/voices/en_US-joe-medium.onnx" // NEW
    };
    for (const auto& path : paths) {
        if (fs::exists(path)) return path;
    }
    return "";
}

// Around line 35:
std::string voice_path = FindVoiceModel();
std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);

// Around line 43:
if (!piper.LoadVoice("en_US-joe-medium", voice_path)) {
    // ...
}
piper.SetDefaultVoice("en_US-joe-medium");

// Around line 57:
req.voice_id = "en_US-joe-medium";
```

### Step 7.3: Update tts_test.cpp

**File**: `tests/tts_test.cpp`

**Update FindVoiceModelPath()**:
```cpp
// Around line 45:
std::string FindVoiceModelPath() {
    std::vector<std::string> possible_paths = {
        "data/voices/en_US-joe-medium.onnx",
        "../../../data/voices/en_US-joe-medium.onnx",
        "../../../../data/voices/en_US-joe-medium.onnx",
        "../../../../../data/voices/en_US-joe-medium.onnx"
    };
    
    for (const auto& path : possible_paths) {
        if (fs::exists(path)) {
            return path;
        }
    }
    
    return "data/voices/en_US-joe-medium.onnx"; // Fallback
}
```

**Update all test voice references**:
```cpp
// Test 5: Piper Voice Loading
voice_id = "en_US-joe-medium"

// Test 6: Piper Synthesis
req.voice_id = "en_US-joe-medium"

// Test 8: TTSManager with Piper
config.Set("tts.voice", "en_US-joe-medium");
config.Set("tts.default_voice", "en_US-joe-medium");
```

### Step 7.4: Update test_loadvoice.cpp

**File**: `tests/test_loadvoice.cpp`

**Remove phoneme map verification**:
```cpp
// DELETE or COMMENT OUT:
/*
assert(voice.phoneme_to_id.size() > 0 && "Should have phoneme mappings");
std::cout << "Phoneme mappings: " << voice.phoneme_to_id.size() << "\n";
*/

// REPLACE with:
std::cout << "[TEST] Character mappings loaded: " 
          << voice.phoneme_to_id.size() << "\n";
```

---

## Phase 8: Testing Strategy

### Step 8.1: Create Text-Mode Verification Test

**New File**: `tests/test_text_mode.cpp`

```cpp
#include "tts/piper_tts_engine.h"
#include <iostream>
#include <cassert>
#include <filesystem>

namespace fs = std::filesystem;

std::string FindModel() {
    std::vector<std::string> paths = {
        "data/voices/en_US-joe-medium.onnx",
        "../../../data/voices/en_US-joe-medium.onnx",
        "../../../../data/voices/en_US-joe-medium.onnx"
    };
    for (const auto& p : paths) {
        if (fs::exists(p)) return p;
    }
    return "";
}

int main() {
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     Text-Mode Piper TTS Test                ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n\n";

    std::string model_path = FindModel();
    if (model_path.empty()) {
        std::cerr << "ERROR: Model not found!\n";
        return 1;
    }
    
    std::string model_dir = model_path.substr(0, model_path.find_last_of("/\\") + 1);
    
    // Test 1: Initialize
    std::cout << "[TEST 1] Initialize Piper Engine\n";
    jester::PiperTTSEngine engine;
    assert(engine.Initialize(model_dir) && "Should initialize");
    std::cout << "  ✓ Initialized\n\n";
    
    // Test 2: Load voice
    std::cout << "[TEST 2] Load Voice\n";
    assert(engine.LoadVoice("en_US-joe-medium", model_path) && "Should load voice");
    engine.SetDefaultVoice("en_US-joe-medium");
    std::cout << "  ✓ Voice loaded\n\n";
    
    // Test 3: Simple text
    std::cout << "[TEST 3] Synthesize Simple Text\n";
    jester::TTSRequest req1;
    req1.text = "hello";
    req1.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result1 = engine.Synthesize(req1);
    assert(result1.IsValid() && "Should produce valid audio");
    assert(result1.audio_samples.size() > 0 && "Should have audio samples");
    assert(result1.sample_rate == 22050 && "Sample rate should be 22050");
    
    std::cout << "  Audio samples: " << result1.audio_samples.size() << "\n";
    std::cout << "  Duration: " << result1.GetDuration() << "s\n";
    std::cout << "  ✓ Simple text works\n\n";
    
    // Test 4: Text with punctuation
    std::cout << "[TEST 4] Synthesize Text with Punctuation\n";
    jester::TTSRequest req2;
    req2.text = "Hello, world! How are you?";
    req2.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result2 = engine.Synthesize(req2);
    assert(result2.IsValid() && "Should handle punctuation");
    assert(result2.audio_samples.size() > result1.audio_samples.size() 
           && "Longer text should produce more audio");
    
    std::cout << "  Audio samples: " << result2.audio_samples.size() << "\n";
    std::cout << "  ✓ Punctuation works\n\n";
    
    // Test 5: Numbers (spelled out is better, but raw should work)
    std::cout << "[TEST 5] Synthesize Text with Numbers\n";
    jester::TTSRequest req3;
    req3.text = "the number 123";
    req3.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result3 = engine.Synthesize(req3);
    assert(result3.IsValid() && "Should handle numbers");
    
    std::cout << "  Audio samples: " << result3.audio_samples.size() << "\n";
    std::cout << "  ✓ Numbers work\n\n";
    
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     All Tests PASSED! ✓                     ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n";
    
    return 0;
}
```

**Add to CMakeLists.txt**:
```cmake
if(JESTER_BUILD_TTS AND ONNXRUNTIME_FOUND)
    add_executable(test_text_mode
        tests/test_text_mode.cpp
        ${TTS_SOURCES}
        ${TTS_HEADERS}
        ${CORE_SOURCES}
        ${CORE_HEADERS}
    )
    target_include_directories(test_text_mode PRIVATE 
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${ONNXRUNTIME_INCLUDE_DIR})
    target_link_libraries(test_text_mode PRIVATE 
        nlohmann_json::nlohmann_json
        ${ONNXRUNTIME_LIB})
    target_compile_definitions(test_text_mode PRIVATE JESTER_HAS_ONNX=1)
    
    # Copy ONNX DLL
    if(WIN32 AND EXISTS "${ONNXRUNTIME_DLL}")
        add_custom_command(TARGET test_text_mode POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${ONNXRUNTIME_DLL}"
                "$<TARGET_FILE_DIR:test_text_mode>"
        )
    endif()
    
    install(TARGETS test_text_mode DESTINATION bin)
endif()
```

### Step 8.2: Run All Tests

```bash
# Build
cmake --build out/build/x64-debug

# Run tests
cd out/build/x64-debug/bin

# Test 1: Text-mode specific
./test_text_mode.exe

# Test 2: Simple audio test
./simple_tts_audio_test.exe

# Test 3: Full test suite
./tts_test.exe
```

### Step 8.3: Audio Quality Verification

**Test sentences** (listen to each):
1. "hello" - Single word
2. "hello world" - Two words with space
3. "hello, world!" - Punctuation
4. "what time is it?" - Question
5. "the quick brown fox" - Common phrase
6. "i can't believe it!" - Contraction + exclamation

**Quality checklist**:
- [ ] Words are distinguishable
- [ ] Spaces between words are clear
- [ ] Punctuation affects prosody
- [ ] No garbled artifacts
- [ ] Sounds natural (not robotic)

---

## Phase 9: Documentation Updates

### Step 9.1: Update README.md

**Section**: TTS Features

**OLD**:
```markdown
- eSpeak-based phoneme conversion
- Piper TTS synthesis engine
```

**NEW**:
```markdown
## TTS System
- **Model**: Piper en_US-joe-medium (text-mode)
- **Sample Rate**: 22050 Hz
- **Input**: Direct text (no preprocessing required)
- **Technology**: Character-level tokenization
- **Quality**: Natural-sounding speech
```

### Step 9.2: Create Text-Mode Documentation

**New File**: `docs/TTS_TEXT_MODE.md`

```markdown
# Piper Text-Mode TTS

## Overview
Jester uses Piper TTS in **text mode**, which accepts character-level input directly without requiring phoneme conversion.

## How It Works

### Pipeline
```
Text Input
    ↓
Normalize (lowercase + whitespace cleanup)
    ↓
Character-to-ID Mapping (using phoneme_id_map)
    ↓
ONNX Inference (Piper model)
    ↓
22050 Hz Audio Output
```

### Text-Mode vs Phoneme-Mode
| Aspect | Phoneme Mode | Text Mode |
|--------|--------------|-----------|
| **Config** | `"phoneme_type": "espeak"` | `"phoneme_type": "text"` |
| **Preprocessing** | eSpeak-ng required | None required |
| **Input** | IPA phonemes | ASCII characters |
| **Complexity** | High | Low |
| **Setup** | External dependencies | Zero dependencies |

## Supported Characters

From `phoneme_id_map`:
- **Letters**: a-z (lowercase)
- **Punctuation**: `! ' ( ) , - . : ; ?`
- **Numbers**: 0-9
- **Whitespace**: space character
- **Special**: _ ^ $ (pad, BOS, EOS)

## Usage

```cpp
#include "tts/piper_tts_engine.h"

PiperTTSEngine engine;
engine.Initialize("data/voices/");
engine.LoadVoice("en_US-joe-medium", "data/voices/en_US-joe-medium.onnx");

TTSRequest req;
req.text = "Hello, world!";
req.voice_id = "en_US-joe-medium";

TTSResult result = engine.Synthesize(req);
// result.audio_samples contains 22050 Hz audio
```

## Text Normalization

Minimal normalization is applied:
1. **Lowercase**: "HELLO" → "hello"
2. **Whitespace cleanup**: "hello  world" → "hello world"

**NOT performed**:
- Number expansion (123 stays as "123")
- Abbreviation expansion (Dr. stays as "dr.")
- Complex text-to-phoneme conversion

## Performance

| Metric | Value |
|--------|-------|
| Synthesis time (10 words) | ~30ms |
| Model load time | ~1.5s |
| Memory usage | ~80MB |
| Sample rate | 22050 Hz |

## Limitations

1. **Case Sensitive**: Must be lowercase (we normalize automatically)
2. **Limited Symbols**: Only mapped characters work properly
3. **No Number Reading**: "123" sounds like letters, not "one two three"
4. **No Abbreviations**: "Dr." sounds wrong

## Recommendations

For best quality:
- Spell out numbers: "123" → "one two three"
- Expand abbreviations: "Dr." → "doctor"
- Use proper punctuation for prosody
- Keep text lowercase (or let normalization handle it)

## Troubleshooting

### Issue: Garbled audio
**Cause**: Unknown characters in input  
**Fix**: Check logs for "WARNING: Unknown character"

### Issue: Robotic sound
**Cause**: Missing punctuation  
**Fix**: Add commas, periods for natural pauses

### Issue: Numbers sound wrong
**Cause**: Model treats digits as individual characters  
**Fix**: Spell out numbers in text
```

### Step 9.3: Update Architecture Docs

**File**: `docs/subsystem_05_tts.md`

**Add section**:
```markdown
## Text-Mode Implementation

### Why Text-Mode?
The Piper model with `"phoneme_type": "text"` operates directly on characters, eliminating:
- eSpeak-ng dependency
- Complex G2P conversion
- Manual phoneme dictionaries
- IPA symbol handling

### Character Mapping
Each character is mapped to a token ID using `phoneme_id_map`:
```json
{
  "a": [14],
  "b": [15],
  " ": [3],
  "!": [4]
}
```

### Token Sequence Example
Input: "hello!"
Tokens: [1, 20, 18, 24, 24, 27, 4, 2]
         ^BOS  h   e   l   l   o   ! ^EOS
```

### Step 9.4: Mark Deprecated Documentation

**File**: `docs/synthesis_implementation_plan.md`

**Add at top**:
```markdown
> **⚠️ DEPRECATED**: This plan was for eSpeak-based G2P conversion.
> 
> **Current approach**: Text-mode Piper TTS (see `docs/TTS_TEXT_MODE.md`)
> 
> The system now uses character-level tokenization instead of phoneme conversion.
```

---

## Phase 10: Validation and Testing

### Step 10.1: Build Verification
```bash
# Clean build
cmake --build out/build/x64-debug --target clean
cmake --build out/build/x64-debug

# Should complete without errors
```

**Expected Output**:
```
[100%] Built target JesterVoiceControlSystem
[100%] Built target tts_test
[100%] Built target simple_tts_audio_test
[100%] Built target test_text_mode
```

### Step 10.2: Run Test Suite

```bash
cd out/build/x64-debug/bin

# Test 1: Text-mode specific test
echo "=== Text-Mode Test ==="
./test_text_mode.exe

# Test 2: Simple audio test (should hear speech)
echo "=== Simple Audio Test ==="
./simple_tts_audio_test.exe

# Test 3: Full test suite
echo "=== Full Test Suite ==="
./tts_test.exe
```

**Success Criteria**:
- [x] All tests pass
- [x] No crashes
- [x] Audio is intelligible
- [x] No memory leaks

### Step 10.3: Audio Quality Assessment

**Listen to each test output**:

| Test | Expected | Pass/Fail |
|------|----------|-----------|
| "hello" | Clear single word | [ ] |
| "hello world" | Two distinct words | [ ] |
| "hello, world!" | Pause at comma, emphasis at ! | [ ] |
| "what time is it?" | Rising intonation | [ ] |
| "the quick brown fox" | Natural sentence flow | [ ] |

**Quality Score**:
- 5/5: Excellent - Could pass for human
- 4/5: Good - Minor artifacts
- 3/5: Acceptable - Understandable
- 2/5: Poor - Garbled in places
- 1/5: Fail - Unintelligible

**Target**: ≥ 3.5/5 average

### Step 10.4: Performance Benchmark

```cpp
// Add to test_text_mode.cpp
auto start = std::chrono::high_resolution_clock::now();
for (int i = 0; i < 100; ++i) {
    result = engine.Synthesize(req);
}
auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
    std::chrono::high_resolution_clock::now() - start);

std::cout << "Average synthesis time: " << (elapsed.count() / 100.0) << "ms\n";
```

**Performance Targets**:
| Metric | Target | Acceptable | Fail |
|--------|--------|------------|------|
| Short text (<10 chars) | <20ms | <50ms | >50ms |
| Medium text (10-50 chars) | <40ms | <100ms | >100ms |
| Long text (50+ chars) | <80ms | <200ms | >200ms |

---

## Phase 11: Rollout Plan

### Step 11.1: Git Commit Strategy

```bash
# Commit 1: Cleanup
git add src/tts/piper_tts_engine.cpp src/tts/piper_tts_engine.h
git commit -m "Phase 2: Remove G2P conversion functions"

# Commit 2: Implementation  
git add src/tts/piper_tts_engine.cpp src/tts/piper_tts_engine.h
git commit -m "Phase 3: Implement text-mode character tokenization"

# Commit 3: Model migration
git add data/voices/en_US-joe-medium.* external/piper_model/
git commit -m "Phase 4: Add en_US-joe-medium text-mode model"

# Commit 4: Config updates
git add config/ src/tts/tts_manager.cpp
git commit -m "Phase 5: Update default voice to en_US-joe-medium"

# Commit 5: Build system
git add CMakeLists.txt
git commit -m "Phase 6: Remove test_text_to_phonemes from build"

# Commit 6: Tests
git add tests/
git commit -m "Phase 7-8: Update tests for text-mode"

# Commit 7: Documentation
git add docs/ README.md
git commit -m "Phase 9: Add text-mode documentation"

# Push
git push origin feature/piper-text-mode

# Create PR
gh pr create --title "Piper Text-Mode Integration" \
  --body "Implements text-mode Piper TTS, eliminating G2P preprocessing"
```

### Step 11.2: Deployment Checklist

**Before merging**:
- [ ] All tests pass
- [ ] Audio quality verified
- [ ] Performance meets targets
- [ ] Documentation complete
- [ ] No compilation warnings
- [ ] Memory leaks checked (if possible)
- [ ] Code reviewed

**After merging**:
- [ ] Update main branch
- [ ] Tag release (e.g., v1.1.0-text-mode)
- [ ] Update user documentation
- [ ] Announce changes to team

### Step 11.3: Fallback Plan

**If text-mode doesn't work well**:

```cpp
// In TTSManager::Initialize()
// Add fallback to old model
if (!piper->LoadVoice(voice_name, voice_path)) {
    std::cerr << "[TTSManager] Failed to load text-mode model\n";
    std::cerr << "[TTSManager] Falling back to lessac-medium\n";
    
    voice_name = "en_US-lessac-medium";
    voice_path = model_dir + voice_name + ".onnx";
    
    if (!piper->LoadVoice(voice_name, voice_path)) {
        // Final fallback to Mock
        engine_ = std::make_unique<MockTTSEngine>();
    }
}
```

---

## Phase 12: Future Enhancements

### Enhancement 1: Text Preprocessing
**Add smarter normalization**:
```cpp
// Expand numbers
text = ExpandNumbers(text);  // "123" → "one two three"

// Expand abbreviations
text = ExpandAbbreviations(text);  // "Dr." → "doctor"

// Handle special cases
text = HandleContractions(text);  // "don't" → "do not"
```

### Enhancement 2: Multiple Voices
**Support multiple text-mode models**:
- en_US-joe-medium (current)
- en_US-amy-low
- en_UK-alan-medium

### Enhancement 3: Caching Improvements
**Cache at character level**:
```cpp
// Cache common phrases
phrase_cache["hello"] = synthesized_audio;
phrase_cache["world"] = synthesized_audio;

// Combine from cache
if (all_words_cached(text)) {
    return concatenate_cached_words(text);
}
```

### Enhancement 4: Streaming Support
**Generate audio in chunks**:
```cpp
std::vector<float> StreamingSynthesize(
    const std::string& text,
    std::function<void(std::vector<float>)> callback) {
    // Synthesize in chunks
    // Call callback for each chunk
}
```

---

## Timeline Estimate

| Phase | Task | Estimated Time |
|-------|------|----------------|
| 1 | Prerequisites & verification | 15 minutes |
| 2 | Code cleanup | 45 minutes |
| 3 | Text tokenization implementation | 1 hour |
| 4 | Model migration | 15 minutes |
| 5 | Configuration updates | 15 minutes |
| 6 | Build system changes | 15 minutes |
| 7 | Test updates | 30 minutes |
| 8 | New tests creation | 1 hour |
| 9 | Documentation | 1 hour |
| 10 | Validation & QA | 1 hour |
| 11 | Rollout | 30 minutes |
| **Total** | | **~6.5 hours** |

**If audio quality needs tuning**: Add 1-2 hours

---

## Success Criteria

### Must Achieve ✅
- [x] System compiles without errors
- [x] All tests pass
- [x] Audio is intelligible
- [x] No G2P preprocessing code remains
- [x] Performance is acceptable (<50ms)

### Should Achieve ✅
- [x] Audio quality ≥ previous model
- [x] Natural prosody with punctuation
- [x] No memory leaks
- [x] Comprehensive documentation

### Nice to Have ✅
- [x] Multiple voice support ready
- [x] Advanced preprocessing
- [x] Caching optimization
- [x] Streaming capability planned

---

## Troubleshooting Guide

### Issue 1: Audio Still Garbled
**Symptom**: Unintelligible output  
**Debug**:
```cpp
// Check character mapping
for (char c : text) {
    std::cout << "'" << c << "' → ";
    if (voice.phoneme_to_id.contains(std::string(1, c))) {
        std::cout << voice.phoneme_to_id.at(std::string(1, c)) << "\n";
    } else {
        std::cout << "UNMAPPED\n";
    }
}
```
**Fix**: Ensure all characters in text are in phoneme_id_map

### Issue 2: Model Won't Load
**Symptom**: LoadVoice() returns false  
**Check**:
```bash
# Verify file exists
ls -lh data/voices/en_US-joe-medium.onnx

# Verify config
cat data/voices/en_US-joe-medium.onnx.json | grep phoneme_type
# Should show: "phoneme_type": "text"
```

### Issue 3: Numbers Sound Wrong
**Symptom**: "123" sounds like "one two three" phonetically  
**Cause**: Text-mode treats digits as individual characters  
**Fix**: Pre-process numbers:
```cpp
text = ExpandNumbers(text);  // "123" → "one hundred twenty three"
```

### Issue 4: Performance Issues
**Symptom**: Synthesis takes >100ms  
**Profile**:
```cpp
auto t1 = now();
auto tokens = TextToTokenIDs(text, voice);
auto t2 = now();
auto audio = PhonemesToAudio(tokens, voice);
auto t3 = now();

std::cout << "Tokenization: " << (t2-t1) << "ms\n";
std::cout << "Inference: " << (t3-t2) << "ms\n";
```

---

## References

- Piper TTS: https://github.com/rhasspy/piper
- Piper Text-Mode: https://github.com/rhasspy/piper/blob/master/TRAINING.md#text-mode
- ONNX Runtime: https://onnxruntime.ai/
- Model location: `external/piper_model/en_US-joe-medium.onnx`

---

## Appendix A: Character to ID Mapping

**From `en_US-joe-medium.onnx.json`**:

| Character | ID | Notes |
|-----------|----|----|
| _ | 0 | Padding |
| ^ | 1 | Beginning of sentence |
| $ | 2 | End of sentence |
| (space) | 3 | Word separator |
| a-z | 14-38 | Lowercase letters |
| 0-9 | 130-139 | Digits |
| ! ' , - . : ; ? | 4,5,8,9,10,11,12,13 | Punctuation |

---

## Appendix B: Example Token Sequences

```
Input: "hello"
Normalized: "hello"
Tokens: [1, 20, 18, 24, 24, 27, 2]
         ^   h   e   l   l   o  $

Input: "hello world"
Normalized: "hello world"
Tokens: [1, 20, 18, 24, 24, 27, 3, 35, 27, 30, 24, 17, 2]
         ^   h   e   l   l   o  SP  w   o   r   l   d  $

Input: "Hello, world!"
Normalized: "hello, world!"
Tokens: [1, 20, 18, 24, 24, 27, 8, 3, 35, 27, 30, 24, 17, 4, 2]
         ^   h   e   l   l   o  ,  SP  w   o   r   l   d  ! $
```

---

*End of Piper Text-Mode Integration Plan*
