# ASR Subsystem - Quick Start

## Overview

The ASR (Automatic Speech Recognition) subsystem converts audio to text using offline models. It provides a clean interface for speech-to-text with confidence scoring and event-based integration.

## Components

### 1. ASR Engine Interface (`IASREngine`)

Abstract interface for different ASR implementations:
- Whisper.cpp (future)
- Mock ASR (testing)
- Custom engines

### 2. Mock ASR Engine

For testing without real models:
```cpp
MockASREngine engine;
engine.Initialize("");
ASRResult result = engine.Recognize(audio, samples);
// Returns scripted test phrases
```

### 3. ASR Manager

High-level coordinator:
- Audio buffering
- PTT activation/deactivation
- Event publishing
- Confidence filtering

## Quick Start

### Basic Usage

```cpp
#include "asr/asr_manager.h"

// Create components
ConfigManager config;
EventBus event_bus;

// Configure ASR
config.Set("asr.engine", "mock");
config.Set("asr.min_confidence", 0.7f);

// Initialize
ASRManager asr_manager(config, event_bus);
asr_manager.Initialize();

// Subscribe to results
event_bus.Subscribe(EventType::ASR_RESULT, [](const Event& e) {
    const auto& result = std::any_cast<ASRResult>(e.data);
    std::cout << "Transcription: " << result.text << "\n";
    std::cout << "Confidence: " << result.confidence << "\n";
});

// Activate (PTT pressed)
asr_manager.Activate();

// Feed audio
asr_manager.ProcessAudio(samples, sample_count);

// Deactivate (PTT released - triggers recognition)
asr_manager.Deactivate();
```

## Running the Demo

```bash
# Build
cmake --build build

# Run ASR demo
./build/bin/asr_demo
```

### Demo Features

1. **Simulate PTT Command**
   - Activates ASR
   - Feeds test audio
   - Deactivates and gets result

2. **Multiple Commands**
   - Tests rapid command sequence
   - Validates buffering

3. **Confidence Testing**
   - Adjust threshold
   - See filtering in action

4. **Custom Phrases**
   - Set your own test phrases
   - Cycle through custom commands

5. **Status View**
   - Engine info
   - Active/processing state
   - Statistics

## ASR Result Structure

```cpp
struct ASRResult {
    std::string text;              // Transcription
    float confidence;               // 0.0 - 1.0
    std::chrono::milliseconds processing_time;
    std::vector<std::pair<std::string, float>> alternatives;
    
    bool IsValid() const;
    bool IsHighConfidence(float threshold = 0.7f) const;
};
```

## Event Flow

```
PTT Pressed
    ↓
ASR Activated (Clear Buffer)
    ↓
Audio Captured → ProcessAudio()
    ↓
PTT Released
    ↓
ASR Deactivated (Trigger Recognition)
    ↓
Processing Thread → Recognize()
    ↓
Check Confidence
    ↓
Publish Event:
  - ASR_RESULT (high confidence)
  - ASR_LOW_CONFIDENCE (low confidence)
  - ASR_FAILED (error)
```

## Integration with Audio

```cpp
// In main application
audio_manager.StartCapture([&](const float* samples, size_t count) {
    asr_manager.ProcessAudio(samples, count);
});

// PTT integration
event_bus.Subscribe(EventType::PTT_ACTIVATED, [&](const Event& e) {
    asr_manager.Activate();
});

event_bus.Subscribe(EventType::PTT_DEACTIVATED, [&](const Event& e) {
    asr_manager.Deactivate();
});
```

## Configuration

Set in `ConfigManager`:

```cpp
config.Set("asr.engine", "mock");           // Engine type
config.Set("asr.model_path", "");           // Model file path
config.Set("asr.min_confidence", 0.7f);     // Confidence threshold
```

## Mock Engine Test Phrases

Default phrases (F-4E commands):
- gear down
- gear up
- flaps down
- flaps up
- master arm on
- master arm off
- landing lights on
- canopy open
- canopy close
- speed brake out

Customize:
```cpp
auto* mock = dynamic_cast<MockASREngine*>(asr_manager.GetEngine());
mock->SetTestPhrases({"custom", "phrases", "here"});
```

## Confidence Thresholding

Results below the minimum confidence threshold are filtered:

```cpp
asr_manager.SetMinConfidence(0.8f);  // 80% minimum

// Low confidence results trigger ASR_LOW_CONFIDENCE event
// Application can ask user to repeat
```

## Audio Buffer Management

- Maximum buffer: 5 seconds (configurable)
- Minimum for processing: 0.5 seconds
- Automatic truncation if exceeded
- Cleared on activation

## Testing Without Audio Hardware

The Mock ASR engine allows full testing:

```cpp
// No audio needed!
MockASREngine engine;
engine.Initialize("");

// Generate fake audio (any data works)
std::vector<float> fake_audio(16000, 0.0f);  // 1 second
ASRResult result = engine.Recognize(fake_audio.data(), fake_audio.size());

// Returns scripted phrase
assert(result.IsValid());
```

## Performance

### Mock Engine
- Latency: ~100ms (configurable)
- Memory: < 1 MB
- CPU: Minimal

### Future Whisper.cpp Engine (Planned)
- Latency: 50-200ms (model dependent)
- Memory: 100MB - 2GB (model dependent)
- CPU: High (GPU recommended)

## Future: Whisper.cpp Integration

When implementing real ASR:

```cpp
class WhisperEngine : public IASREngine {
    bool Initialize(const std::string& model_path) override {
        ctx_ = whisper_init_from_file(model_path.c_str());
        return ctx_ != nullptr;
    }
    
    ASRResult Recognize(const float* audio, size_t count) override {
        whisper_full_params params = whisper_full_default_params(
            WHISPER_SAMPLING_GREEDY);
        params.language = "en";
        
        whisper_full(ctx_, params, audio, count);
        
        // Extract transcription...
        ASRResult result;
        result.text = whisper_full_get_segment_text(ctx_, 0);
        return result;
    }
    
private:
    whisper_context* ctx_;
};
```

## Error Handling

```cpp
event_bus.Subscribe(EventType::ASR_FAILED, [](const Event& e) {
    // Recognition failed
    ShowUserMessage("Could not understand command");
});

event_bus.Subscribe(EventType::ASR_LOW_CONFIDENCE, [](const Event& e) {
    const auto& result = std::any_cast<ASRResult>(e.data);
    // Maybe result.text is still useful?
    ShowUserMessage("Did you say: " + result.text + "?");
});
```

## Threading

ASR Manager uses a background thread for processing:
- Main thread: Audio buffering, activation control
- Worker thread: Recognition (blocking)
- Thread-safe queue for pending audio
- No blocking on main thread during recognition

## Files

- `src/asr/asr_result.h` - Result structure
- `src/asr/asr_engine.h` - Engine interface
- `src/asr/mock_asr_engine.h/cpp` - Mock implementation
- `src/asr/asr_manager.h/cpp` - High-level coordinator
- `tests/asr_demo.cpp` - Interactive demo

## Next Steps

1. ✅ Mock ASR working
2. ⏳ Integrate with Conversation Engine (ASR → Intent)
3. ⏳ Connect to Audio Manager (PTT → ASR)
4. ⏳ Add Whisper.cpp engine
5. ⏳ Test with real audio
6. ⏳ Performance optimization

## See Also

- Original design: `docs/subsystem_04_asr.md`
- Audio subsystem: `src/audio/README.md`
- Conversation engine: `src/conversation/README.md`

---

**Status**: ✅ Core Implementation Complete  
**Mode**: Mock Engine (Testing)  
**Next**: Whisper.cpp Integration
