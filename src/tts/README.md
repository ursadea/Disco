# TTS Subsystem - Quick Start

## Overview

The TTS (Text-to-Speech) subsystem converts text to synthesized speech audio for crew responses using **Piper TTS in text-mode**. It provides priority-based queuing, multiple voices for crew members, and phrase caching for common responses.

## Features

- **Model**: Piper en_US-joe-medium (text-mode)
- **Sample Rate**: 22050 Hz
- **Input**: Direct text (no preprocessing required)
- **Technology**: Character-level tokenization
- **Quality**: Natural-sounding speech
- **Zero Dependencies**: No eSpeak-ng or external tools required

## Components

### 1. TTS Engine Interface (`ITTSEngine`)

Abstract interface for different TTS implementations:
- **Piper TTS** (text-mode) - Primary engine
- Mock TTS (testing)
- Custom engines

### 2. Piper TTS Engine

Production-ready TTS using ONNX Runtime:
```cpp
#include "tts/piper_tts_engine.h"

PiperTTSEngine engine;
engine.Initialize("data/voices/");
engine.LoadVoice("en_US-joe-medium", "data/voices/en_US-joe-medium.onnx");

TTSRequest req;
req.text = "Hello, world!";
req.voice_id = "en_US-joe-medium";

TTSResult result = engine.Synthesize(req);
// Returns 22050 Hz audio samples
```

### 3. Mock TTS Engine

For testing without Piper:
```cpp
MockTTSEngine engine;
engine.Initialize("");
TTSResult result = engine.Synthesize(request);
// Returns tone-based audio simulating speech
```

### 4. TTS Manager

High-level coordinator:
- Priority queue for requests
- Phrase caching
- Audio playback integration
- Crew voice mapping

## Quick Start

### Basic Usage

```cpp
#include "tts/tts_manager.h"

// Create components
ConfigManager config;
EventBus event_bus;

// Configure TTS
config.Set("tts.engine", "piper");
config.Set("tts.voice", "en_US-joe-medium");
config.Set("tts.default_voice", "en_US-joe-medium");

// Initialize
TTSManager tts_manager(config, event_bus);
tts_manager.Initialize();

// Subscribe to events
event_bus.Subscribe(EventType::TTS_STARTED, [](const Event& e) {
    const auto& text = std::any_cast<std::string>(e.data);
    std::cout << "Speaking: " << text << "\n";
});

event_bus.Subscribe(EventType::TTS_COMPLETE, [](const Event& e) {
    std::cout << "Speech complete\n";
});

// Speak
tts_manager.Speak("Roger, gear down");
```

## Running the Demo

```bash
# Build
cmake --build build

# Run TTS demo
./build/bin/tts_demo
```

### Demo Features

1. **Speak Simple Phrase** - Basic text-to-speech
2. **Different Voices** - Try multiple voices
3. **Priority Queue** - Test priority-based ordering
4. **Common Phrases** - Instant cached responses
5. **Crew Voices** - Jester, Pilot, RIO/WSO voices
6. **Stop Speech** - Interrupt current speech
7. **View Status** - Engine info, queue size, voices

## TTS Request Structure

```cpp
struct TTSRequest {
    std::string text;       // Text to speak
    std::string voice_id;   // Voice to use
    float rate;             // Speaking rate (0.5 - 2.0)
    float pitch;            // Pitch adjustment (-12 to +12)
    float volume;           // Volume (0.0 - 1.0)
    int priority;           // Priority (0-10, higher first)
};
```

## Priority System

```cpp
// Emergency response (highest priority)
TTSRequest emergency;
emergency.text = "Emergency, left engine fire!";
emergency.priority = 10;
tts_manager.SpeakWithPriority(emergency);

// Normal response
TTSRequest normal;
normal.text = "Roger, gear down";
normal.priority = 5;
tts_manager.SpeakWithPriority(normal);

// Low priority acknowledgment
TTSRequest ack;
ack.text = "Check";
ack.priority = 3;
tts_manager.SpeakWithPriority(ack);

// Higher priority speaks first!
```

## Crew Voices

Map crew roles to specific voices:

```cpp
// Configure crew voices
tts_manager.SetCrewVoice("jester", "voice_professional_male");
tts_manager.SetCrewVoice("pilot", "voice_calm_male");

// Use crew voices
std::string jester_voice = tts_manager.GetCrewVoice("jester");

TTSRequest req;
req.text = "Roger, setting up the radar";
req.voice_id = jester_voice;
tts_manager.SpeakWithPriority(req);
```

### Default Crew Mapping

| Role | Voice | Description |
|------|-------|-------------|
| jester | jester | Professional male (WSO/RIO) |
| rio | jester | Same as jester |
| wso | jester | Same as jester |
| pilot | pilot | Calm male (Pilot) |

## Phrase Caching

Common phrases are pre-generated for instant playback:

```cpp
// These are instant (no synthesis delay)
tts_manager.Speak("Roger");      // Cached
tts_manager.Speak("Check");      // Cached
tts_manager.Speak("Wilco");      // Cached
tts_manager.Speak("Negative");   // Cached
tts_manager.Speak("Affirmative"); // Cached
```

**Cached Phrases:**
- Roger
- Check
- Wilco
- Negative
- Affirmative
- Say again
- Copy that
- Ready
- Standing by

## Integration with Audio Manager

```cpp
// Create audio manager
AudioManager audio_manager(config);
audio_manager.Initialize();

// Link to TTS
tts_manager.SetAudioManager(&audio_manager);

// Now TTS will play through speakers automatically!
tts_manager.Speak("Audio playback enabled");
```

## Control Functions

### Stop Current Speech

```cpp
tts_manager.Stop();  // Clears queue and stops playback
```

### Pause/Resume

```cpp
tts_manager.Pause();   // Pause current speech
tts_manager.Resume();  // Resume playback
```

### Check Status

```cpp
bool speaking = tts_manager.IsSpeaking();
bool paused = tts_manager.IsPaused();
int queue_size = tts_manager.GetQueueSize();
```

## Event Flow

```
User/System Request
    ↓
TTS_STARTED Event Published
    ↓
Synthesis (or cache lookup)
    ↓
Audio Generated
    ↓
AudioManager Playback
    ↓
Wait for Completion
    ↓
TTS_COMPLETE Event Published
```

## Configuration

Set in `ConfigManager`:

```cpp
config.Set("tts.engine", "mock");
config.Set("tts.default_voice", "jester");
```

## Voice Management

### Load New Voice

```cpp
bool success = tts_manager.LoadVoice(
    "custom_voice",
    "data/voices/custom_voice.onnx"
);
```

### List Available Voices

```cpp
auto voices = tts_manager.GetAvailableVoices();
for (const auto& voice : voices) {
    std::cout << "Voice: " << voice << "\n";
}
```

### Set Default Voice

```cpp
tts_manager.SetDefaultVoice("jester");
```

## Mock TTS Behavior

The mock engine generates tone-based audio:
- Duration based on text length (~15 chars/second)
- Modulated tone simulating speech prosody
- Harmonics for more natural sound
- Attack/release envelope

**Perfect for testing the full voice pipeline without real TTS!**

## Future: Piper TTS Integration

When implementing real TTS:

```cpp
class PiperTTSEngine : public ITTSEngine {
    bool Initialize(const std::string& model_path) override {
        // Load ONNX model
        // Load voice config
        return true;
    }
    
    TTSResult Synthesize(const TTSRequest& request) override {
        // Text → Phonemes
        // Phonemes → Audio (ONNX inference)
        // Apply prosody (rate, pitch)
        return result;
    }
};
```

## Performance

### Mock Engine
- **Latency**: ~100ms (simulated)
- **Memory**: < 5 MB
- **CPU**: Minimal
- **Quality**: Tone-based (testing only)

### Future Piper Engine (Estimated)
- **Latency**: 100-300ms (text dependent)
- **Memory**: 50-200 MB (model dependent)
- **CPU**: Medium (GPU recommended)
- **Quality**: High (neural TTS)

## Integration with Conversation Manager

```cpp
// In Conversation Manager
void OnCommandExecuted(const CommandResult& result) {
    if (result.success) {
        std::string jester_voice = tts_manager.GetCrewVoice("jester");
        
        TTSRequest req;
        req.text = result.response_text;  // "Roger, gear down"
        req.voice_id = jester_voice;
        req.priority = 7;  // High priority for confirmations
        
        tts_manager.SpeakWithPriority(req);
    }
}
```

## Error Handling

```cpp
// Check if synthesis failed
TTSResult result = engine.Synthesize(request);
if (!result.IsValid()) {
    std::cerr << "Synthesis failed\n";
    return;
}

// Check audio duration
float duration = result.GetDuration();
if (duration < 0.1f) {
    std::cerr << "Audio too short\n";
}
```

## Testing

### Manual Testing ✅
- [x] Basic synthesis
- [x] Priority queue ordering
- [x] Phrase caching
- [x] Multiple voices
- [x] Crew voice mapping
- [x] Stop/pause/resume
- [x] Event publishing

### Integration Testing ⏳
- [ ] TTS → AudioManager playback
- [ ] Conversation → TTS pipeline
- [ ] Full voice loop (ASR → Conv → TTS)

## Files

- `src/tts/tts_result.h` - Request/Result structures
- `src/tts/tts_engine.h` - Engine interface
- `src/tts/mock_tts_engine.h/cpp` - Mock implementation
- `src/tts/tts_manager.h/cpp` - High-level coordinator
- `tests/tts_demo.cpp` - Interactive demo
- `src/core/types.h` - Added TTS event types

## Next Steps

1. ✅ TTS Manager implemented (mock mode)
2. ⏳ Complete voice pipeline (Audio → ASR → Conv → TTS → Audio)
3. ⏳ Integrate Piper TTS engine
4. ⏳ Test with real voices
5. ⏳ Tune voice parameters for realism
6. ⏳ Add personality variations (urgent, calm)

## See Also

- Original design: Subsystem 05 specification
- Audio subsystem: `src/audio/README.md`
- ASR subsystem: `src/asr/README.md`
- Conversation engine: `src/conversation/README.md`

---

**Status**: ✅ Core Implementation Complete (Mock Mode)  
**Mode**: Mock Engine (Tone-based)  
**Next**: Piper TTS Integration & Voice Pipeline
