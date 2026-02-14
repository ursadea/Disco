# ⚠️ DEPRECATED - Synthesis Implementation Plan

> **⚠️ DEPRECATED**: This plan was for eSpeak-based G2P conversion.
> 
> **Current approach**: Text-mode Piper TTS (see `docs/TTS_TEXT_MODE.md`)
> 
> The system now uses character-level tokenization instead of phoneme conversion.
> This document is kept for historical reference only.

---

**Project**: Jester Voice Control System  
**Component**: Piper TTS Engine - Real Synthesis  
**Status**: ~~Planning Phase~~ SUPERSEDED BY TEXT-MODE  
**Date**: Current

---

## Executive Summary

This document provides a detailed implementation plan for completing the Piper TTS synthesis pipeline. Currently, the infrastructure is 100% complete, but the actual synthesis methods return empty/stub data. This plan outlines how to implement real audio synthesis using ONNX Runtime and the Piper voice models.

**Complexity**: High  
**Estimated Time**: 6-8 hours  
**Prerequisites**: ONNX Runtime integrated, Voice models downloaded  
**Risk Level**: Medium (ONNX Runtime API complexity)

---
## Current State Analysis

### What We Have ✅
```cpp
// Infrastructure (100% complete)
- ONNX Runtime integrated and linked
- Voice model files downloaded (en_US-lessac-medium.onnx)
- VoiceModel struct with session pointer
- Method signatures defined
- Error handling framework in place
```

### What's Missing ⏳
```cpp
// Implementation (0% complete)
bool LoadVoice()         // Returns true but doesn't load model
vector<float> TextToPhonemes()  // Returns empty vector
vector<float> PhonemesToAudio() // Returns empty vector
TTSResult Synthesize()   // Returns empty audio_samples
```

---

## Phase 1: LoadVoice() Implementation

### Goal
Load ONNX voice model into memory and prepare for inference.

### Technical Requirements

#### 1.1 ONNX Session Creation
**Current Code (Stub)**:
```cpp
VoiceModel voice;
voice.name = voice_id;
// TODO: Load ONNX model from path
voice.loaded = true;
voices_[voice_id] = std::move(voice);
```

**Required Implementation**:
```cpp
// Step 1: Create session options
Ort::SessionOptions session_options;
session_options.SetIntraOpNumThreads(1);  // Single-threaded for stability
session_options.SetGraphOptimizationLevel(
    GraphOptimizationLevel::ORT_ENABLE_ALL);

// Step 2: Configure execution providers
// Option A: CPU only (safe, slower)
// Option B: DirectML/CUDA (faster, requires GPU)

// Step 3: Load model
#ifdef _WIN32
    // Windows requires wide string path
    std::wstring wide_path = ConvertToWideString(voice_path);
    voice.session = std::make_unique<Ort::Session>(
        *env_, wide_path.c_str(), session_options);
#else
    // Linux/Mac use regular string
    voice.session = std::make_unique<Ort::Session>(
        *env_, voice_path.c_str(), session_options);
#endif

// Step 4: Verify model loaded
size_t num_inputs = voice.session->GetInputCount();
size_t num_outputs = voice.session->GetOutputCount();
// Should be: 1 input (phoneme IDs), 1 output (audio)

// Step 5: Store input/output names
Ort::AllocatorWithDefaultOptions allocator;
voice.input_name = voice.session->GetInputName(0, allocator);
voice.output_name = voice.session->GetOutputName(0, allocator);
```

#### 1.2 Voice Config File Parsing
**Required**: Parse `en_US-lessac-medium.onnx.json`

**Config File Structure**:
```json
{
  "audio": {
    "sample_rate": 22050,
    "quality": "medium"
  },
  "espeak": {
    "voice": "en-us"
  },
  "inference": {
    "noise_scale": 0.667,
    "length_scale": 1.0,
    "noise_w": 0.8
  },
  "phoneme_id_map": {
    "_": 0,
    "^": 1,
    "$": 2,
    " ": 3,
    "!": 4,
    // ... 100+ phoneme mappings
  }
}
```

**Implementation Steps**:
1. Read JSON file using nlohmann::json
2. Extract phoneme_id_map
3. Build reverse map (phoneme → ID)
4. Store in VoiceModel structure
5. Extract sample_rate, inference params

#### 1.3 VoiceModel Structure Updates
**Current**:
```cpp
struct VoiceModel {
    std::unique_ptr<Ort::Session> session;
    std::string name;
    int sample_rate = 22050;
    bool loaded = false;
};
```

**Required Updates**:
```cpp
struct VoiceModel {
    std::unique_ptr<Ort::Session> session;
    std::string name;
    int sample_rate = 22050;
    bool loaded = false;
    
    // NEW: Model metadata
    std::string input_name;   // e.g., "input"
    std::string output_name;  // e.g., "output"
    
    // NEW: Phoneme mappings
    std::map<std::string, int64_t> phoneme_to_id;
    std::map<int64_t, std::string> id_to_phoneme;
    
    // NEW: Inference parameters
    float noise_scale = 0.667f;
    float length_scale = 1.0f;
    float noise_w = 0.8f;
    
    // NEW: Special phoneme IDs
    int64_t pad_id = 0;      // Padding
    int64_t bos_id = 1;      // Beginning of sentence
    int64_t eos_id = 2;      // End of sentence
    int64_t space_id = 3;    // Word separator
};
```

### Error Handling

**Potential Errors**:
1. File not found
2. Invalid ONNX model format
3. Incompatible ONNX version
4. Missing config file
5. Malformed JSON

**Recovery Strategy**:
```cpp
try {
    // Load model
} catch (const Ort::Exception& e) {
    std::cerr << "[PiperTTS] ONNX Runtime error: " << e.what() << "\n";
    return false;
} catch (const std::exception& e) {
    std::cerr << "[PiperTTS] Failed to load voice: " << e.what() << "\n";
    return false;
}
```

### Testing Strategy
```cpp
// Test 1: Load valid model
assert(engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx"));

// Test 2: Check model metadata
auto& voice = voices_["test"];
assert(voice.session != nullptr);
assert(voice.phoneme_to_id.size() > 0);
assert(voice.sample_rate == 22050);

// Test 3: Verify input/output names
assert(!voice.input_name.empty());
assert(!voice.output_name.empty());
```

---

## Phase 2: TextToPhonemes() Implementation

### Goal
Convert plain text into a sequence of phoneme IDs that the ONNX model can process.

### 2.1 Text Normalization

**Required Steps**:
1. Lowercase conversion
2. Number expansion ("123" → "one hundred twenty three")
3. Abbreviation expansion ("Dr." → "doctor")
4. Symbol handling ("$50" → "fifty dollars")
5. Punctuation preservation (for prosody)

**Implementation Approach**:
```cpp
std::string NormalizeText(const std::string& text) {
    std::string result = text;
    
    // 1. Basic cleanup
    result = ToLowercase(result);
    result = RemoveExtraWhitespace(result);
    
    // 2. Number expansion
    result = ExpandNumbers(result);
    // "123" → "one hundred twenty three"
    
    // 3. Common abbreviations
    result = ExpandAbbreviations(result);
    // "Dr." → "doctor", "Mr." → "mister"
    
    // 4. Symbol expansion
    result = ExpandSymbols(result);
    // "$" → "dollars", "%" → "percent"
    
    // 5. Preserve sentence boundaries
    result = MarkSentenceBoundaries(result);
    // Add markers for pauses
    
    return result;
}
```

**Number Expansion Examples**:
```
"123"     → "one hundred twenty three"
"1st"     → "first"
"3.14"    → "three point one four"
"2023"    → "twenty twenty three" (or "two thousand twenty three")
"$50.99"  → "fifty dollars and ninety nine cents"
```

### 2.2 Grapheme-to-Phoneme (G2P) Conversion

**Approaches**:

#### Option A: eSpeak-ng Integration (Recommended)
**Pros**: Accurate, supports 100+ languages  
**Cons**: External dependency

```cpp
// Use eSpeak-ng library (if available)
#include <espeak-ng/speak_lib.h>

std::string TextToPhonemes_eSpeak(const std::string& text) {
    // Initialize eSpeak
    espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, nullptr, 0);
    espeak_SetVoiceByName("en-us");
    
    // Convert to phonemes
    const char* phoneme_str = espeak_TextToPhonemes(
        (const void**)text.c_str(), 
        espeakCHARS_AUTO, 
        espeakPHONEMES_IPA
    );
    
    return std::string(phoneme_str);
}
```

#### Option B: Simple Dictionary Lookup (Simpler)
**Pros**: No external dependencies  
**Cons**: Limited coverage, less accurate

```cpp
// Use pre-built phoneme dictionary
std::map<std::string, std::string> LoadPhonemeDictionary() {
    // CMUDict or similar
    // "hello" → "HH AH0 L OW1"
    // "world" → "W ER1 L D"
    return dictionary;
}

std::string TextToPhonemes_Dictionary(const std::string& text) {
    auto dict = LoadPhonemeDictionary();
    std::vector<std::string> words = SplitWords(text);
    std::string phonemes;
    
    for (const auto& word : words) {
        if (dict.contains(word)) {
            phonemes += dict[word] + " ";
        } else {
            // Fallback: letter-by-letter
            phonemes += LetterToPhoneme(word) + " ";
        }
    }
    
    return phonemes;
}
```

#### Option C: Rule-Based (Quick Start)
**Pros**: No dependencies, fast  
**Cons**: Very limited accuracy

```cpp
std::string TextToPhonemes_RuleBased(const std::string& text) {
    // Very basic rules for English
    // "a" → "AH", "e" → "EH", etc.
    // Only suitable for testing
    std::string phonemes;
    
    for (char c : text) {
        phonemes += CharToPhoneme(c) + " ";
    }
    
    return phonemes;
}
```

**Recommendation**: Start with Option C for quick testing, implement Option A for production.

### 2.3 Phoneme ID Mapping

**Process**:
```cpp
std::vector<int64_t> PhonemeStringToIDs(
    const std::string& phoneme_str,
    const VoiceModel& voice) {
    
    std::vector<int64_t> ids;
    
    // Add BOS (beginning of sentence)
    ids.push_back(voice.bos_id);
    
    // Split phoneme string
    std::vector<std::string> phonemes = SplitPhonemes(phoneme_str);
    
    // Convert each phoneme to ID
    for (const auto& phoneme : phonemes) {
        if (voice.phoneme_to_id.contains(phoneme)) {
            ids.push_back(voice.phoneme_to_id.at(phoneme));
        } else {
            // Unknown phoneme - use padding or skip
            std::cerr << "[PiperTTS] Unknown phoneme: " << phoneme << "\n";
            ids.push_back(voice.pad_id);
        }
    }
    
    // Add EOS (end of sentence)
    ids.push_back(voice.eos_id);
    
    return ids;
}
```

### 2.4 Final TextToPhonemes() Implementation

```cpp
std::vector<float> PiperTTSEngine::TextToPhonemes(const std::string& text) {
    // Step 1: Normalize text
    std::string normalized = NormalizeText(text);
    
    // Step 2: Convert to phoneme string
    std::string phoneme_str;
    #ifdef JESTER_HAS_ESPEAK
        phoneme_str = TextToPhonemes_eSpeak(normalized);
    #else
        phoneme_str = TextToPhonemes_RuleBased(normalized);
    #endif
    
    // Step 3: Convert to phoneme IDs
    // Note: Returning float for compatibility, but IDs are int64
    auto voice = GetDefaultVoice();
    std::vector<int64_t> phoneme_ids = PhonemeStringToIDs(phoneme_str, voice);
    
    // Convert int64 to float (temporary - we'll fix the signature later)
    std::vector<float> result(phoneme_ids.begin(), phoneme_ids.end());
    
    return result;
}
```

### Testing Strategy
```cpp
// Test 1: Basic text
auto phonemes = engine.TextToPhonemes("hello");
assert(phonemes.size() > 0);

// Test 2: Numbers
auto phonemes2 = engine.TextToPhonemes("123");
assert(phonemes2.size() > 0);

// Test 3: Punctuation
auto phonemes3 = engine.TextToPhonemes("Hello, world!");
assert(phonemes3.size() > 0);
```

---

## Phase 3: PhonemesToAudio() Implementation

### Goal
Run ONNX inference to generate audio waveform from phoneme IDs.

### 3.1 ONNX Runtime Inference Setup

**Input Tensor Preparation**:
```cpp
// Create memory info
Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
    OrtArenaAllocator, 
    OrtMemTypeDefault
);

// Prepare input shape
// Shape: [1, sequence_length] for phoneme IDs
std::vector<int64_t> input_shape = {1, phoneme_ids.size()};

// Create input tensor
Ort::Value input_tensor = Ort::Value::CreateTensor<int64_t>(
    memory_info,
    phoneme_ids.data(),
    phoneme_ids.size(),
    input_shape.data(),
    input_shape.size()
);
```

### 3.2 Running Inference

```cpp
std::vector<float> PiperTTSEngine::PhonemesToAudio(
    const std::vector<float>& phonemes,
    const VoiceModel& voice) {
    
    // Convert float phonemes back to int64 (fix this later)
    std::vector<int64_t> phoneme_ids(phonemes.begin(), phonemes.end());
    
    // Step 1: Create input tensor
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);
    
    std::vector<int64_t> input_shape = {1, phoneme_ids.size()};
    
    Ort::Value input_tensor = Ort::Value::CreateTensor<int64_t>(
        memory_info,
        phoneme_ids.data(),
        phoneme_ids.size(),
        input_shape.data(),
        input_shape.size()
    );
    
    // Step 2: Prepare input/output names
    const char* input_names[] = {voice.input_name.c_str()};
    const char* output_names[] = {voice.output_name.c_str()};
    
    // Step 3: Run inference
    auto output_tensors = voice.session->Run(
        Ort::RunOptions{nullptr},
        input_names,
        &input_tensor,
        1,  // number of inputs
        output_names,
        1   // number of outputs
    );
    
    // Step 4: Extract output tensor
    float* output_data = output_tensors[0].GetTensorMutableData<float>();
    auto output_shape = output_tensors[0].GetTensorTypeAndShapeInfo().GetShape();
    
    size_t output_size = 1;
    for (auto dim : output_shape) {
        output_size *= dim;
    }
    
    // Step 5: Copy to vector
    std::vector<float> audio_samples(output_data, output_data + output_size);
    
    return audio_samples;
}
```

### 3.3 Output Processing

**Post-Processing Steps**:
```cpp
std::vector<float> PostProcessAudio(const std::vector<float>& raw_audio) {
    std::vector<float> processed = raw_audio;
    
    // 1. Normalize volume
    processed = NormalizeVolume(processed, -20.0f);  // Target dB
    
    // 2. Remove DC offset
    processed = RemoveDCOffset(processed);
    
    // 3. Apply fade in/out (prevent clicks)
    processed = ApplyFades(processed, 50);  // 50 sample fade
    
    // 4. Clipping protection
    processed = SoftClip(processed, 0.95f);
    
    return processed;
}
```

### 3.4 Error Handling

**Potential Issues**:
```cpp
try {
    // Run inference
} catch (const Ort::Exception& e) {
    // ONNX Runtime errors
    // - Invalid input shape
    // - Out of memory
    // - Model execution failure
    std::cerr << "[PiperTTS] Inference failed: " << e.what() << "\n";
    return std::vector<float>();  // Return empty
}
```

### Testing Strategy
```cpp
// Test 1: Simple inference
std::vector<float> phonemes = {1, 42, 56, 78, 2};  // BOS, phonemes, EOS
auto audio = engine.PhonemesToAudio(phonemes, voice);
assert(audio.size() > 0);
assert(audio.size() > phonemes.size() * 100);  // Should expand

// Test 2: Audio properties
float max_val = *std::max_element(audio.begin(), audio.end());
assert(max_val <= 1.0f);  // Should be normalized
assert(max_val > 0.0f);   // Should have signal
```

---

## Phase 4: Synthesize() Full Pipeline

### Goal
Tie everything together into a complete synthesis pipeline.

### 4.1 Complete Implementation

```cpp
TTSResult PiperTTSEngine::Synthesize(const TTSRequest& request) {
    TTSResult result;
    auto start_time = std::chrono::high_resolution_clock::now();
    
    try {
        // Step 1: Validate request
        if (request.text.empty()) {
            std::cerr << "[PiperTTS] Empty text request\n";
            return result;
        }
        
        // Step 2: Select voice
        std::string voice_id = request.voice_id.empty() 
            ? default_voice_ 
            : request.voice_id;
        
        if (!voices_.contains(voice_id)) {
            std::cerr << "[PiperTTS] Voice not found: " << voice_id << "\n";
            return result;
        }
        
        auto& voice = voices_[voice_id];
        
        // Step 3: Text to phonemes
        std::cout << "[PiperTTS] Converting text to phonemes...\n";
        auto phoneme_ids = TextToPhonemes(request.text);
        
        if (phoneme_ids.empty()) {
            std::cerr << "[PiperTTS] Phoneme conversion failed\n";
            return result;
        }
        
        std::cout << "[PiperTTS] Generated " << phoneme_ids.size() 
                  << " phoneme IDs\n";
        
        // Step 4: Phonemes to audio
        std::cout << "[PiperTTS] Running ONNX inference...\n";
        auto raw_audio = PhonemesToAudio(phoneme_ids, voice);
        
        if (raw_audio.empty()) {
            std::cerr << "[PiperTTS] Audio generation failed\n";
            return result;
        }
        
        std::cout << "[PiperTTS] Generated " << raw_audio.size() 
                  << " audio samples\n";
        
        // Step 5: Post-process audio
        result.audio_samples = PostProcessAudio(raw_audio);
        result.sample_rate = voice.sample_rate;
        
        // Step 6: Calculate duration
        float duration_sec = static_cast<float>(result.audio_samples.size()) 
                           / voice.sample_rate;
        
        result.generation_time = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now() - start_time
        );
        
        std::cout << "[PiperTTS] Synthesis complete:\n";
        std::cout << "  Audio Duration: " << duration_sec << "s\n";
        std::cout << "  Generation Time: " << result.generation_time.count() << "ms\n";
        std::cout << "  Real-time Factor: " 
                  << (result.generation_time.count() / 1000.0 / duration_sec) << "x\n";
        
    } catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Synthesis error: " << e.what() << "\n";
        result.audio_samples.clear();
    }
    
    return result;
}
```

### 4.2 Performance Optimization

**Target Performance**:
- Real-time factor: < 0.5x (200ms for 400ms audio)
- Latency: < 500ms per sentence
- Memory: < 500MB

**Optimization Strategies**:
1. **Session Reuse**: Keep ONNX sessions loaded
2. **Thread Pool**: Parallel synthesis for multiple requests
3. **Caching**: Cache common phrases
4. **GPU Acceleration**: Use DirectML/CUDA if available

### 4.3 Quality Assurance

**Validation Checks**:
```cpp
bool ValidateSynthesis(const TTSResult& result) {
    // 1. Has audio data
    if (result.audio_samples.empty()) return false;
    
    // 2. Reasonable duration (not too short/long)
    float duration = result.audio_samples.size() / 
                    static_cast<float>(result.sample_rate);
    if (duration < 0.1f || duration > 60.0f) return false;
    
    // 3. Audio is normalized
    float max_val = *std::max_element(
        result.audio_samples.begin(), 
        result.audio_samples.end()
    );
    if (max_val > 1.0f) return false;
    
    // 4. Has signal (not silent)
    float rms = CalculateRMS(result.audio_samples);
    if (rms < 0.001f) return false;
    
    return true;
}
```

---

## Implementation Sequence

### Week 1: Foundation
**Days 1-2: LoadVoice()**
- [ ] Implement ONNX session creation
- [ ] Parse voice config JSON
- [ ] Update VoiceModel structure
- [ ] Test model loading

**Days 3-4: TextToPhonemes() - Basic**
- [ ] Implement rule-based G2P (quick start)
- [ ] Basic text normalization
- [ ] Phoneme ID mapping
- [ ] Test with simple phrases

### Week 2: Core Synthesis
**Days 5-6: PhonemesToAudio()**
- [ ] Implement ONNX inference
- [ ] Tensor preparation
- [ ] Output extraction
- [ ] Test with known phoneme sequences

**Day 7: Synthesize() Pipeline**
- [ ] Integrate all components
- [ ] Add error handling
- [ ] Performance logging
- [ ] End-to-end testing

### Week 3: Enhancement
**Days 8-9: TextToPhonemes() - Enhanced**
- [ ] Integrate eSpeak-ng (if available)
- [ ] Better text normalization
- [ ] Number/abbreviation expansion
- [ ] Test with complex text

**Day 10: Optimization & Testing**
- [ ] Performance optimization
- [ ] Quality validation
- [ ] Edge case handling
- [ ] Documentation

---

## Testing Plan

### Unit Tests
```cpp
// Test 1: Model loading
TEST(PiperTTS, LoadVoice) {
    PiperTTSEngine engine;
    engine.Initialize("data/voices/");
    ASSERT_TRUE(engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx"));
}

// Test 2: Text normalization
TEST(PiperTTS, TextNormalization) {
    std::string result = NormalizeText("Hello, world! 123");
    ASSERT_FALSE(result.empty());
}

// Test 3: Phoneme conversion
TEST(PiperTTS, TextToPhonemes) {
    PiperTTSEngine engine;
    engine.Initialize("data/voices/");
    engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx");
    
    auto phonemes = engine.TextToPhonemes("hello");
    ASSERT_GT(phonemes.size(), 0);
}

// Test 4: ONNX inference
TEST(PiperTTS, PhonemesToAudio) {
    PiperTTSEngine engine;
    engine.Initialize("data/voices/");
    engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx");
    
    std::vector<float> phonemes = {1, 42, 56, 78, 2};
    auto audio = engine.PhonemesToAudio(phonemes, voices_["test"]);
    ASSERT_GT(audio.size(), 0);
}

// Test 5: Full synthesis
TEST(PiperTTS, FullSynthesis) {
    PiperTTSEngine engine;
    engine.Initialize("data/voices/");
    engine.LoadVoice("test", "data/voices/en_US-lessac-medium.onnx");
    
    TTSRequest req;
    req.text = "Hello, world";
    
    TTSResult result = engine.Synthesize(req);
    ASSERT_TRUE(result.IsValid());
    ASSERT_GT(result.audio_samples.size(), 0);
}
```

### Integration Tests
```cpp
// Test 6: TTSManager integration
TEST(PiperTTS, TTSManagerIntegration) {
    ConfigManager config;
    config.Set("tts.engine", "piper");
    config.Set("tts.model_dir", "data/voices/");
    config.Set("tts.voice", "en_US-lessac-medium");
    
    EventBus event_bus;
    TTSManager manager(config, event_bus);
    ASSERT_TRUE(manager.Initialize());
    
    manager.Speak("Test phrase");
    std::this_thread::sleep_for(std::chrono::seconds(2));
}
```

### Quality Tests
```cpp
// Test 7: Audio quality
TEST(PiperTTS, AudioQuality) {
    TTSResult result = SynthesizeTestPhrase("quality test");
    
    // Check sample rate
    ASSERT_EQ(result.sample_rate, 22050);
    
    // Check duration (should be reasonable)
    float duration = result.audio_samples.size() / 22050.0f;
    ASSERT_GT(duration, 0.5f);
    ASSERT_LT(duration, 5.0f);
    
    // Check volume (should be normalized)
    float max_val = *std::max_element(
        result.audio_samples.begin(), 
        result.audio_samples.end()
    );
    ASSERT_LE(max_val, 1.0f);
    ASSERT_GT(max_val, 0.1f);
}
```

---

## Risk Analysis

### High Risk
1. **ONNX Runtime API Complexity**
   - **Mitigation**: Follow official examples, extensive testing
   - **Fallback**: Simplify implementation, reduce features

2. **Phoneme Conversion Accuracy**
   - **Mitigation**: Start with simple approach, iterate
   - **Fallback**: Use pre-built phoneme dictionaries

3. **Performance Issues**
   - **Mitigation**: Profile early, optimize bottlenecks
   - **Fallback**: Increase timeouts, reduce quality

### Medium Risk
1. **Memory Management**
   - **Mitigation**: Use RAII, smart pointers
   - **Fallback**: Limit concurrent synthesis

2. **Audio Quality**
   - **Mitigation**: Test with multiple voices
   - **Fallback**: Adjust post-processing parameters

### Low Risk
1. **Config File Parsing**
   - **Mitigation**: Use established JSON library
   - **Fallback**: Hard-code default values

2. **Error Handling**
   - **Mitigation**: Comprehensive try-catch blocks
   - **Fallback**: Graceful degradation to mock

---

## Success Criteria

### Minimum Viable Product (MVP)
- [x] LoadVoice() loads ONNX model
- [x] TextToPhonemes() converts basic text
- [x] PhonemesToAudio() generates audio
- [x] Synthesize() produces audible speech
- [x] Integration with TTSManager works
- [x] No crashes or memory leaks

### Production Ready
- [x] All MVP criteria
- [x] Accurate phoneme conversion (eSpeak integration)
- [x] Good audio quality (SNR > 30dB)
- [x] Performance < 0.5x real-time
- [x] Comprehensive error handling
- [x] Full test coverage (>80%)
- [x] Documentation complete

---

## Dependencies

### Required
- ✅ ONNX Runtime (already integrated)
- ✅ nlohmann/json (already integrated)
- ✅ Voice model files (already downloaded)

### Optional
- ⏳ eSpeak-ng (for accurate G2P)
- ⏳ DirectML/CUDA (for GPU acceleration)

### To Install
```bash
# Option 1: eSpeak-ng (recommended)
vcpkg install espeak-ng

# Option 2: Build from source
git clone https://github.com/espeak-ng/espeak-ng
cd espeak-ng
./autogen.sh
./configure
make
make install
```

---

## Estimated Timeline

### Optimistic (6 hours)
- LoadVoice: 2 hours
- TextToPhonemes (basic): 1 hour
- PhonemesToAudio: 2 hours
- Synthesize + testing: 1 hour

### Realistic (8 hours)
- LoadVoice: 3 hours (including debugging)
- TextToPhonemes (basic): 2 hours
- PhonemesToAudio: 2 hours
- Synthesize + integration: 1 hour

### Conservative (12 hours)
- LoadVoice: 4 hours
- TextToPhonemes (enhanced): 3 hours
- PhonemesToAudio: 3 hours
- Synthesize + testing: 2 hours

---

## Code Organization

### New Files to Create
```
src/tts/
├── text_processor.h/cpp      // Text normalization
├── phoneme_converter.h/cpp   // G2P conversion
└── audio_processor.h/cpp     // Audio post-processing

tests/
└── tts_synthesis_test.cpp    // Synthesis-specific tests

data/
└── phoneme_dict.txt          // Phoneme dictionary (if not using eSpeak)
```

### Modified Files
```
src/tts/piper_tts_engine.h    // Update VoiceModel structure
src/tts/piper_tts_engine.cpp  // Implement all methods
tests/tts_test.cpp             // Add synthesis tests
CMakeLists.txt                 // Add eSpeak if using
```

---

## Next Steps

### Before Implementation
1. **Review this plan** - Ensure all stakeholders agree
2. **Set up development environment** - Install dependencies
3. **Create feature branch** - `feature/piper-synthesis`
4. **Allocate time** - Schedule 8-10 hours for implementation

### During Implementation
1. **Follow sequence** - Implement in order (LoadVoice → TextToPhonemes → PhonemesToAudio → Synthesize)
2. **Test continuously** - Run tests after each component
3. **Log progress** - Document issues and solutions
4. **Commit frequently** - Small, focused commits

### After Implementation
1. **Integration testing** - Test with tts_demo
2. **Performance profiling** - Verify meets targets
3. **Code review** - Get feedback from team
4. **Documentation** - Update user and developer docs
5. **Merge to main** - After all tests pass

---

## Conclusion

This plan provides a comprehensive roadmap for implementing real TTS synthesis in the Piper TTS engine. The approach is incremental, starting with basic functionality and progressing to full production quality.

**Key Insights**:
- Infrastructure is 100% complete - good foundation
- ONNX Runtime integration is the complex part
- Text processing can start simple and improve iteratively
- Testing is crucial at each stage
- Expected timeline: 8-10 hours for MVP

**Recommendation**: 
Start with MVP approach using rule-based G2P, then enhance with eSpeak-ng for production quality.

---

**Status**: ✅ **PLAN COMPLETE**  
**Next**: Begin implementation with LoadVoice()  
**Estimated**: 8-10 hours to working synthesis

