# src/audio - Voice and Audio Management

## Purpose
Voice interface using ASR (speech recognition) and TTS (text-to-speech). PREFER voice_manager.* over legacy ASR/TTS manager paths.

## Key Files (PREFER THESE)
- `voice_manager.h/cpp` - Modern voice integration wrapping voice_engine
- Uses `voice_engine/` (DiscoASR, DiscoTTS) via Sherpa-ONNX

## Legacy Files (Avoid for New Code)
- `src/asr/ASRManager.*` - Older ASR architecture
- `src/tts/TTSManager.*` - Older TTS architecture (uses JESTER_* macros!)

## Dependencies
- **disco_voice_engine** - Must be linked when using voice_manager
- **miniaudio** - Header-only audio library
- **Sherpa-ONNX** - TTS/ASR backend
- **Piper models** - TTS voice models
- **Zipformer** - ASR models

## Patterns to Follow

### Initialization
```cpp
#include "audio/voice_manager.h"

class Application {
public:
    bool Initialize() {
        #ifdef DISCO_BUILD_AUDIO
        voiceManager_ = std::make_unique<VoiceManager>(
            "models/asr/zipformer.bin",
            "models/tts/piper_en_US.onnx"
        );
        
        if (!voiceManager_->Initialize()) {
            DISCO_LOG_ERROR("Failed to initialize voice manager");
            return false;
        }
        
        // Register callback for transcripts
        voiceManager_->SetTranscriptCallback([this](const std::string& text) {
            OnTranscriptReceived(text);
        });
        #endif
        
        return true;
    }
};

// CMakeLists.txt MUST include:
// target_link_libraries(your_target PRIVATE disco_voice_engine)
```

### Speech Recognition (ASR)
```cpp
class VoiceManager {
public:
    // Start listening for speech
    void StartListening();
    
    // Stop listening
    void StopListening();
    
    // Set callback for transcripts
    void SetTranscriptCallback(std::function<void(const std::string&)> callback);
    
    // Check if currently listening
    bool IsListening() const;
};

// Usage:
voiceManager_->SetTranscriptCallback([this](const std::string& transcript) {
    DISCO_LOG_INFO("Transcript: {}", transcript);
    intentPipeline_->ProcessText(transcript);
});

voiceManager_->StartListening();
```

### Text-to-Speech (TTS)
```cpp
class VoiceManager {
public:
    // Speak text
    void Speak(const std::string& text);
    
    // Stop current speech
    void StopSpeaking();
    
    // Check if currently speaking
    bool IsSpeaking() const;
};

// Usage:
voiceManager_->Speak("Landing gear down and locked");
```

### Audio Capture/Playback (miniaudio)
```cpp
// VoiceManager handles this internally, but pattern is:

// Capture callback
void data_callback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    // Process audio frames
    ProcessAudioFrames(static_cast<const float*>(pInput), frameCount);
}

// Device initialization
ma_device_config config = ma_device_config_init(ma_device_type_capture);
config.capture.format   = ma_format_f32;
config.capture.channels = 1;
config.sampleRate       = 16000;
config.dataCallback     = data_callback;

ma_device device;
ma_device_init(nullptr, &config, &device);
ma_device_start(&device);
```

## Integration Points

### With Intent Pipeline
```cpp
// Voice manager transcript → intent pipeline
voiceManager_->SetTranscriptCallback([this](const std::string& text) {
    DISCO_LOG_DEBUG("User said: {}", text);
    
    // Send to intent processing
    intentPipeline_->ProcessText(text);
});
```

### With UI
```cpp
// Voice manager emits UI events for transcript display
void VoiceManager::OnTranscriptReady(const std::string& text) {
    TranscriptEvent event{text, std::chrono::system_clock::now()};
    eventQueue_->push(EventType::TranscriptReceived, event);
}

// UI can also show TTS status
void VoiceManager::Speak(const std::string& text) {
    TTSEvent event{text, TTSState::Speaking};
    eventQueue_->push(EventType::TTSStateChanged, event);
    
    // Actually speak...
}
```

### With Mode Controller
```cpp
// Different modes can trigger different voice responses
void ModeController::ProcessIntent(const Intent& intent) {
    auto result = currentMode_->HandleIntent(intent);
    
    if (result.shouldSpeak) {
        voiceManager_->Speak(result.responseText);
    }
}
```

## Common Issues

### ❌ Don't: Forget to link disco_voice_engine
```cmake
# This causes unresolved DiscoASR/DiscoTTS symbols:
add_executable(voice_demo demo.cpp)
target_link_libraries(voice_demo PRIVATE disco_core)  # Missing disco_voice_engine!
```

### ✅ Do: Always link voice engine when using audio
```cmake
add_executable(voice_demo demo.cpp)
target_link_libraries(voice_demo 
    PRIVATE 
        disco_core
        disco_voice_engine  # Required!
        ws2_32
)
```

### ❌ Don't: Use legacy ASR/TTS managers
```cpp
#include "asr/ASRManager.h"   // Legacy
#include "tts/TTSManager.h"   // Legacy with JESTER_* macros
```

### ✅ Do: Use voice_manager
```cpp
#include "audio/voice_manager.h"  // Modern, integrated
```

### ❌ Don't: Use JESTER_BUILD_AUDIO guards
```cpp
#ifdef JESTER_BUILD_AUDIO  // WRONG macro name
    // ...
#endif
```

### ✅ Do: Use DISCO_BUILD_AUDIO guards
```cpp
#ifdef DISCO_BUILD_AUDIO  // Correct macro name
    // ...
#endif
```

### ❌ Don't: Block main thread during TTS
```cpp
voiceManager_->Speak("Long text...");
// Blocks here until speech completes!
DoSomethingElse();
```

### ✅ Do: TTS is async, use callbacks if needed
```cpp
voiceManager_->SetTTSCompleteCallback([this]() {
    DISCO_LOG_DEBUG("Speech complete");
    DoSomethingElse();
});
voiceManager_->Speak("Long text...");
// Returns immediately, continues in background
```

## Model Management

### ASR Models (Zipformer)
```
models/
└── asr/
    ├── zipformer.bin          # Model weights
    ├── tokens.txt             # Token vocabulary
    └── encoder.onnx           # ONNX encoder
```

### TTS Models (Piper)
```
models/
└── tts/
    ├── en_US-amy-medium.onnx  # Voice model
    └── en_US-amy-medium.json  # Voice config
```

### Loading Models
```cpp
VoiceManager::VoiceManager(
    const std::string& asrModelPath,
    const std::string& ttsModelPath
) {
    // Load ASR model
    if (!asrEngine_.LoadModel(asrModelPath)) {
        throw std::runtime_error("Failed to load ASR model");
    }
    
    // Load TTS model
    if (!ttsEngine_.LoadModel(ttsModelPath)) {
        throw std::runtime_error("Failed to load TTS model");
    }
}
```

## Configuration

### Audio Settings (config.json)
```json
{
    "audio": {
        "enabled": true,
        "asr_model": "models/asr/zipformer.bin",
        "tts_model": "models/tts/en_US-amy-medium.onnx",
        "sample_rate": 16000,
        "channels": 1,
        "vad_enabled": true,          // Voice activity detection
        "silence_threshold": 0.01,
        "speech_timeout_ms": 1500
    }
}
```

### Runtime Configuration
```cpp
struct AudioConfig {
    std::string asrModelPath;
    std::string ttsModelPath;
    int sampleRate = 16000;
    int channels = 1;
    bool vadEnabled = true;
    float silenceThreshold = 0.01f;
    int speechTimeoutMs = 1500;
};

voiceManager_->Configure(audioConfig);
```

## Error Handling

### Model Loading Errors
```cpp
try {
    voiceManager_->Initialize();
} catch (const std::runtime_error& e) {
    DISCO_LOG_ERROR("Voice initialization failed: {}", e.what());
    DISCO_LOG_ERROR("Check that model files exist and are valid");
    
    // Fall back to non-voice mode
    voiceEnabled_ = false;
}
```

### Audio Device Errors
```cpp
if (!voiceManager_->StartListening()) {
    DISCO_LOG_ERROR("Failed to start audio capture");
    DISCO_LOG_ERROR("Check microphone permissions and availability");
    
    // Show UI notification
    eventQueue_->push(EventType::AudioError, "Microphone not available");
}
```

## Current Issues in This Subsystem
- Multiple voice architecture paths (voice_manager vs ASR/TTS managers)
- TTSManager uses JESTER_* macro guards
- disco_voice_engine dependency not propagated through disco_core

## When Adding Code Here
1. Use voice_manager.*, not legacy ASR/TTS managers
2. Always guard with #ifdef DISCO_BUILD_AUDIO
3. Link disco_voice_engine in CMakeLists.txt
4. Handle model loading failures gracefully
5. Don't block main thread during TTS
6. Emit events for UI updates
7. Validate audio device availability
8. Use async patterns for long operations

## Testing
```cpp
#ifdef DISCO_BUILD_AUDIO
TEST(VoiceManagerTest, InitializeWithValidModels) {
    VoiceManager vm("models/asr/test.bin", "models/tts/test.onnx");
    EXPECT_TRUE(vm.Initialize());
}

TEST(VoiceManagerTest, TranscriptCallback) {
    VoiceManager vm("models/asr/test.bin", "models/tts/test.onnx");
    
    std::string receivedTranscript;
    vm.SetTranscriptCallback([&](const std::string& text) {
        receivedTranscript = text;
    });
    
    vm.SimulateTranscript("test input");
    EXPECT_EQ(receivedTranscript, "test input");
}
#endif // DISCO_BUILD_AUDIO
```
