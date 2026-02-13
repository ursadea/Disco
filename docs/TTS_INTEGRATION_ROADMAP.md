# TTS Integration Roadmap - Next Steps

**Document**: TTS Implementation Path  
**Target**: Integrate real text-to-speech engine  
**Current State**: Mock TTS fully functional, ready for upgrade  
**Estimated Effort**: 3-4 hours for Phase 5

---

## Quick Start: What Works Now

### Current TTS Capabilities
✅ **Mock Engine**:
- Instant synthesis (no delay)
- Phrase caching
- Priority queue management
- Crew voice mapping (Jester, Pilot, RIO, WSO)
- Event-driven architecture
- Integration ready

### Test It
```bash
./out/build/x64-debug/bin/Debug/tts_demo.exe
```

**Features to try**:
- Option 1: Speak simple phrases
- Option 3: Test priority queue
- Option 4: Test cached phrases
- Option 5: Test crew voices

---

## Phase 5: Real TTS Integration (Piper)

### Why Piper?

| Criteria | Piper | Google | Azure | Local |
|----------|-------|--------|-------|-------|
| **Cost** | Free ✅ | $$$$ | $$$ | Free ✅ |
| **Privacy** | Local ✅ | Cloud ❌ | Cloud ❌ | Local ✅ |
| **Speed** | Fast ✅ | Fast | Fast | Slow |
| **Quality** | Good ✅ | Excellent | Excellent | Good ✅ |
| **Setup** | Easy ✅ | Complex | Complex | Easy ✅ |
| **Model Size** | 50MB ✅ | N/A | N/A | 50MB ✅ |

**Decision**: Piper is the best balance of quality, ease, and cost

---

## Implementation Steps

### Step 1: Understand Current Architecture

**Current Class Hierarchy**:
```cpp
TTSEngine (abstract base)
  ├─ MockTTSEngine ✅ (working)
  └─ PiperTTSEngine ⊘ (to implement)

TTSManager
  ├─ Manages queue
  ├─ Handles priorities
  ├─ Calls engine_->Synthesize()
  └─ Passes audio to AudioManager
```

**Key Interface**:
```cpp
class TTSEngine {
public:
    virtual TTSResult Synthesize(const TTSRequest& req) = 0;
    virtual bool LoadVoice(const std::string& id, const std::string& path) = 0;
    virtual std::vector<std::string> GetAvailableVoices() const = 0;
};
```

### Step 2: Get ONNX Runtime

**Option A: Pre-built Binary (Recommended)**
```powershell
# Download ONNX Runtime from
# https://github.com/microsoft/onnxruntime/releases

# Download: onnxruntime-win-x64-X.XX.X.zip
# Extract to: external/onnxruntime/

# Structure:
# external/onnxruntime/
#   ├── include/
#   │   └── onnxruntime_cxx_api.h
#   ├── lib/
#   │   └── onnxruntime.lib
#   └── bin/
#       └── onnxruntime.dll
```

**Option B: vcpkg (Package Manager)**
```powershell
vcpkg install onnxruntime:x64-windows
```

### Step 3: Create PiperTTSEngine

**Create**: `src/tts/piper_tts_engine.h`

```cpp
#pragma once

#include "tts/tts_engine.h"
#include <onnxruntime_cxx_api.h>
#include <memory>

namespace jester {

class PiperTTSEngine : public TTSEngine {
public:
    PiperTTSEngine();
    ~PiperTTSEngine();
    
    // Interface implementation
    bool Initialize(const std::string& model_dir) override;
    void Shutdown() override;
    TTSResult Synthesize(const TTSRequest& request) override;
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path) override;
    std::vector<std::string> GetAvailableVoices() const override;
    std::string GetEngineName() const override { return "Piper"; }
    
private:
    struct VoiceModel {
        std::unique_ptr<Ort::Session> session;
        std::string name;
        int sample_rate = 22050;
        bool loaded = false;
    };
    
    // ONNX Runtime environment
    std::unique_ptr<Ort::Env> env_;
    
    // Loaded voice models
    std::map<std::string, VoiceModel> voices_;
    std::string default_voice_;
    
    // Helper methods
    std::vector<float> TextToPhonemes(const std::string& text);
    std::vector<float> PhonemesToAudio(const std::vector<float>& phonemes,
                                       const VoiceModel& voice);
};

} // namespace jester
```

**Create**: `src/tts/piper_tts_engine.cpp`

```cpp
#include "tts/piper_tts_engine.h"
#include <iostream>
#include <sstream>

namespace jester {

PiperTTSEngine::PiperTTSEngine() {}

PiperTTSEngine::~PiperTTSEngine() {
    Shutdown();
}

bool PiperTTSEngine::Initialize(const std::string& model_dir) {
    try {
        // Create ONNX Runtime environment
        env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "Piper");
        
        std::cout << "[PiperTTS] Initialized\n";
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Init failed: " << e.what() << "\n";
        return false;
    }
}

void PiperTTSEngine::Shutdown() {
    voices_.clear();
    env_.reset();
    std::cout << "[PiperTTS] Shutdown complete\n";
}

TTSResult PiperTTSEngine::Synthesize(const TTSRequest& request) {
    TTSResult result;
    result.generation_time = std::chrono::milliseconds(100);  // Simulate
    result.sample_rate = 22050;
    
    // TODO: Implement actual synthesis using ONNX Runtime
    // 1. Convert text to phonemes
    // 2. Run through ONNX model
    // 3. Return audio samples
    
    return result;
}

bool PiperTTSEngine::LoadVoice(const std::string& voice_id, 
                               const std::string& voice_path) {
    try {
        VoiceModel voice;
        voice.name = voice_id;
        
        // Load ONNX model from path
        // voice.session = std::make_unique<Ort::Session>(
        //     *env_, voice_path.c_str(), session_options);
        
        voice.loaded = true;
        voices_[voice_id] = std::move(voice);
        
        std::cout << "[PiperTTS] Loaded voice: " << voice_id << "\n";
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "[PiperTTS] Load voice failed: " << e.what() << "\n";
        return false;
    }
}

std::vector<std::string> PiperTTSEngine::GetAvailableVoices() const {
    std::vector<std::string> voices;
    for (const auto& [id, model] : voices_) {
        if (model.loaded) {
            voices.push_back(id);
        }
    }
    return voices;
}

} // namespace jester
```

### Step 4: Download Voice Models

**Create**: `cmake/download_piper_voices.cmake`

```cmake
# Download Piper voice models
function(download_piper_voice voice_name)
    set(MODEL_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/...")
    set(MODEL_FILE "${CMAKE_SOURCE_DIR}/data/voices/${voice_name}.onnx")
    
    if(NOT EXISTS "${MODEL_FILE}")
        message(STATUS "Downloading Piper voice: ${voice_name}...")
        file(DOWNLOAD "${MODEL_URL}" "${MODEL_FILE}")
    endif()
endfunction()

# Download default voices
download_piper_voice("en_US-male")
download_piper_voice("en_US-female")
```

### Step 5: Update CMakeLists.txt

**Add ONNX Runtime**:
```cmake
# Find ONNX Runtime
find_package(onnxruntime REQUIRED)

# Link to TTS components
target_link_libraries(JesterVoiceControlSystem PRIVATE 
    onnxruntime::onnxruntime)
```

**Add Piper sources**:
```cmake
set(TTS_SOURCES
    src/tts/mock_tts_engine.cpp
    src/tts/piper_tts_engine.cpp  # NEW
    src/tts/tts_manager.cpp
)
```

### Step 6: Update TTSManager

**Modify**: `src/tts/tts_manager.cpp`

```cpp
bool TTSManager::Initialize() {
    std::string engine_type = config_.Get<std::string>("tts.engine", "mock");
    
    if (engine_type == "mock") {
        engine_ = std::make_unique<MockTTSEngine>();
    }
    else if (engine_type == "piper") {  // NEW
        auto piper = std::make_unique<PiperTTSEngine>();
        std::string model_dir = config_.Get<std::string>("tts.model_dir", "data/voices/");
        
        if (!piper->Initialize(model_dir)) {
            std::cerr << "[TTSManager] Failed to initialize Piper\n";
            return false;
        }
        
        engine_ = std::move(piper);
    }
    else {
        std::cerr << "[TTSManager] Unknown engine: " << engine_type << "\n";
        return false;
    }
    
    // ... rest of initialization
    return true;
}
```

### Step 7: Update Configuration

**config/config.json**:
```json
{
    "tts": {
        "engine": "piper",
        "model_dir": "data/voices/",
        "default_voice": "en_US-male",
        "sample_rate": 22050
    }
}
```

---

## Testing Strategy

### Unit Tests (Local)

**Test 1: Voice Loading**
```cpp
PiperTTSEngine engine;
engine.Initialize("data/voices/");
assert(engine.LoadVoice("en_US-male", "data/voices/en_US-male.onnx"));
auto voices = engine.GetAvailableVoices();
assert(voices.size() > 0);
```

**Test 2: Synthesis**
```cpp
TTSRequest req;
req.text = "Hello, world";
req.voice_id = "en_US-male";

TTSResult result = engine.Synthesize(req);
assert(result.IsValid());
assert(result.audio_samples.size() > 0);
assert(result.sample_rate == 22050);
```

**Test 3: TTSManager Integration**
```cpp
ConfigManager config;
config.Set("tts.engine", "piper");

TTSManager manager(config, event_bus);
assert(manager.Initialize());

manager.Speak("Test phrase");
// Wait for processing
std::this_thread::sleep_for(std::chrono::seconds(1));
```

### Integration Test (User-Facing)

**Run tts_demo.exe**:
```bash
./out/build/x64-debug/bin/Debug/tts_demo.exe

# Select option 1: Speak simple phrase
# Type: "Hello, this is Piper text-to-speech"
# Expected: Should hear synthesized speech
```

### Performance Test

```cpp
auto start = std::chrono::high_resolution_clock::now();
TTSResult result = engine.Synthesize(request);
auto elapsed = std::chrono::high_resolution_clock::now() - start;

// Should be < 500ms for single sentence
assert(elapsed < std::chrono::milliseconds(500));
```

---

## Fallback Strategy

### Graceful Degradation

If Piper fails to load:
1. TTSManager detects initialization failure
2. Falls back to MockTTSEngine
3. Application continues with simulated audio
4. User sees warning in logs

**Implementation**:
```cpp
if (engine_type == "piper") {
    auto piper = std::make_unique<PiperTTSEngine>();
    if (!piper->Initialize(model_dir)) {
        LOG_WARNING("Piper TTS failed, falling back to Mock");
        engine_ = std::make_unique<MockTTSEngine>();
    } else {
        engine_ = std::move(piper);
    }
}
```

---

## Estimated Timeline

| Task | Duration | Difficulty |
|------|----------|-----------|
| Get ONNX Runtime | 30 min | Easy |
| Create PiperTTSEngine | 60 min | Medium |
| Download voice models | 30 min | Easy |
| Update CMake | 30 min | Easy |
| Integration & testing | 60 min | Medium |
| **Total** | **210 min** | **~3.5 hrs** |

---

## Common Issues & Solutions

### Issue 1: ONNX Runtime DLL Not Found
```
Error: onnxruntime.dll not found
```
**Solution**: Add to PATH or copy DLL to build directory
```cmake
file(COPY ${ONNXRUNTIME_DLL} DESTINATION ${CMAKE_BINARY_DIR}/bin)
```

### Issue 2: Model File Not Found
```
Error: en_US-male.onnx: No such file
```
**Solution**: Verify path in config.json matches actual location

### Issue 3: Slow Synthesis
```
Synthesis taking > 5 seconds
```
**Solution**: 
- Check CPU load
- Use GPU acceleration (CUDA/DirectML)
- Pre-load models on startup
- Batch multiple sentences

### Issue 4: Audio Quality Poor
```
Synthesized speech sounds robotic/low quality
```
**Solution**:
- Check ONNX Runtime version matches model
- Verify sample rate is 22050 or correct value
- Test with different voice models

---

## Performance Optimization

### Quick Wins

1. **Model Caching**
```cpp
// Load once, reuse for multiple syntheses
std::map<std::string, std::unique_ptr<Ort::Session>> session_cache_;
```

2. **Async Synthesis**
```cpp
// TTSManager already does this with worker thread
// Synthesis happens in background, audio queued for playback
```

3. **Phoneme Caching**
```cpp
// Cache frequently used phoneme sequences
std::map<std::string, std::vector<float>> phoneme_cache_;
```

### Advanced Optimizations (Phase 7)

1. **GPU Acceleration**
- Use ONNX Runtime with CUDA provider
- ~10x speedup on compatible GPUs
- Requires CUDA toolkit

2. **Quantization**
- Use INT8 quantized models
- 75% smaller model size
- Minimal quality loss
- Faster inference

3. **Streaming Audio**
- Generate audio chunks progressively
- Start playback while still synthesizing
- Reduces latency perception

---

## Success Criteria

### Functionality ✅
- [ ] Piper TTS engine initializes without errors
- [ ] Voice models load successfully
- [ ] Synthesize() produces valid audio
- [ ] Audio has correct sample rate (22050 Hz)
- [ ] TTSManager seamlessly switches between mock and piper

### Quality ✅
- [ ] Synthesized speech is clear and intelligible
- [ ] No audio artifacts or glitches
- [ ] Pronunciation is reasonable
- [ ] Synthesis time < 500ms per sentence

### Integration ✅
- [ ] tts_demo.exe works with real TTS
- [ ] Crew voices maintain character differentiation
- [ ] Priority queue still functional
- [ ] Phrase caching reduces latency

### Performance ✅
- [ ] Synthesis completes in < 500ms
- [ ] Memory usage < 200MB
- [ ] CPU usage reasonable (< 50% single core)
- [ ] Smooth audio playback without stuttering

---

## Next: Phase 6 (ASR Integration)

After Phase 5 completes, next steps are:
- Integrate Whisper.cpp (speech recognition)
- Real-time audio-to-text conversion
- Phoneme feedback loop for TTS

But first: **Complete Phase 5 with real TTS!**

---

## Quick Reference

### Key Files to Modify
1. `src/tts/piper_tts_engine.h` - Create (NEW)
2. `src/tts/piper_tts_engine.cpp` - Create (NEW)
3. `src/tts/tts_manager.cpp` - Modify (add piper branch)
4. `CMakeLists.txt` - Modify (add ONNX Runtime)
5. `cmake/download_piper_voices.cmake` - Create (NEW)
6. `config/config.json` - Modify (update TTS config)

### Commands to Try

**Run tts_demo with mock**:
```bash
./tts_demo.exe
# Select option 1, type text
```

**Run after Phase 5 (with real TTS)**:
```bash
./tts_demo.exe
# Should use Piper engine
# Speech will have human-like quality
```

---

## Support Resources

- **ONNX Runtime Docs**: https://onnxruntime.ai/docs/
- **Piper GitHub**: https://github.com/rhasspy/piper
- **Voice Models**: https://huggingface.co/rhasspy/piper-voices
- **C++ Examples**: https://github.com/microsoft/onnxruntime-examples

---

**This roadmap provides everything needed to implement real TTS.**  
**Estimated time: 3-4 hours**  
**Difficulty: Intermediate**  
**Payoff: Huge (human-quality speech!)**

Ready to start Phase 5? 🚀
