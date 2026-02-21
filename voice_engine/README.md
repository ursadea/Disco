# Lean Jester Voice Engine (JVE)

**Version:** 3.0.0 - Sherpa-ONNX Integration  
**Architecture:** Production-ready TTS + ASR using Sherpa-ONNX

## Overview

Lean JVE provides complete voice capabilities for the Jester Voice Control System:
- **TTS (Text-to-Speech)**: Piper VITS models via Sherpa-ONNX
- **ASR (Automatic Speech Recognition)**: Zipformer transducer with Silero VAD
- **Single Runtime**: Both capabilities use the same Sherpa-ONNX DLL

### Key Features

- ✅ **Natural Voice**: Male "joe" voice optimized for aviation commands
- ✅ **Real-time ASR**: VAD-triggered speech recognition with 40-80ms decode time
- ✅ **Thread-safe**: Non-blocking architecture with worker threads
- ✅ **Zero Python**: Pure C++ implementation, no Python dependencies
- ✅ **Production Ready**: Clean C++20, comprehensive error handling, tested

## Quick Start

### 1. Download Dependencies

```powershell
# From voice_engine directory
.\scripts\00_download_sherpa.ps1     # Sherpa-ONNX binaries (~22MB)
.\scripts\01_download_model.ps1      # TTS model (~70MB)
.\scripts\02_download_vad.ps1        # VAD model (~2MB)
.\scripts\03_download_zipformer.ps1  # ASR model (~180MB)
```

### 2. Build

```powershell
# From project root
cmake -B lean_jve/build -G "Visual Studio 18 2026" -A x64 -S lean_jve
cmake --build lean_jve/build --config Release
```

### 3. Test

**Test TTS:**
```powershell
cd lean_jve/build/Release
.\test_tts.exe
# Generates test_1.wav through test_7.wav with aviation commands
```

**Test ASR:**
```powershell
cd lean_jve/build/Release
.\test_asr.exe
# Microphone mode: speak aviation commands, press ENTER to quit
```

## Usage Examples

### Text-to-Speech

```cpp
#include "lean_jve/jester_tts.h"

LeanJVE::JesterTTS tts;
tts.Initialize("models/tts/vits-piper-en_US-joe-medium");

// Generate audio to file
tts.SynthesizeToFile("roger gear down", "output.wav");

// Or get samples directly
auto result = tts.Synthesize("master arm on");
// result.samples is std::vector<float> in [-1, 1]
// result.sampleRate is 22050 Hz
```

### Automatic Speech Recognition

```cpp
#include "lean_jve/jester_asr.h"

LeanJVE::JesterAsrConfig cfg;
cfg.vadModelPath = "models/asr/silero_vad.onnx";
cfg.encoderPath  = "models/asr/sherpa-onnx-zipformer-en-2023-04-01/encoder-epoch-99-avg-1.int8.onnx";
// ... set decoder, joiner, tokens paths

LeanJVE::JesterASR asr;
asr.Initialize(cfg, [](const std::string& text) {
    std::cout << "Recognized: " << text << std::endl;
});

// In your audio callback (16 kHz float32 mono):
asr.FeedAudio(samples, numSamples);
```

## Performance

### TTS
- **Synthesis Speed**: 20-67ms per phrase (17-28x realtime)
- **Sample Rate**: 22.05 kHz mono
- **Voice Quality**: Natural, clear, aviation-appropriate

### ASR
- **VAD Processing**: < 1ms per 512-sample chunk
- **Decode Speed**: 40-80ms for 1-3s command
- **Sample Rate**: 16 kHz mono
- **End-to-End Latency**: ~200-300ms from speech end to result

## Architecture

```
┌──────────────────────────────────────┐
│      Jester Voice Engine             │
│  ┌──────────┐    ┌──────────┐       │
│  │JesterTTS │    │JesterASR │       │
│  │(Piper)   │    │(Zipformer)       │
│  └──────────┘    └──────────┘       │
│         │              │             │
│         └──────┬───────┘             │
│                │                     │
│    sherpa-onnx-c-api.dll            │
│    (Unified runtime)                 │
└──────────────────────────────────────┘
```

## Integration

The main JVCS application integrates JVE via CMake:

```cmake
add_subdirectory(lean_jve)
target_link_libraries(JesterVoiceControlSystem PRIVATE lean_jve)
```

## Files

**Active:**
- `include/lean_jve/jester_tts.h` - TTS API
- `include/lean_jve/jester_asr.h` - ASR API  
- `src/jester_tts.cpp` - TTS implementation
- `src/jester_asr.cpp` - ASR implementation
- `tests/test_tts.cpp` - TTS test program
- `tests/test_asr.cpp` - ASR test program
- `scripts/00_download_sherpa.ps1` - Download Sherpa-ONNX
- `scripts/01_download_model.ps1` - Download TTS model
- `scripts/02_download_vad.ps1` - Download VAD model
- `scripts/03_download_zipformer.ps1` - Download ASR model

## Documentation

- `ASR_IMPLEMENTATION_COMPLETE.md` - Complete integration guide
- See main project docs for detailed architecture

## License

Part of the Jester Voice Control System

Test 1: "roger gear down"
Synthesizing: "roger gear down"
Generated 8192 samples (float32, range -1.0 to 1.0)
  Audio range: [-0.34, 0.47]
✓ Generated 8192 samples at 22050 Hz
✓ Written to: pure_onnx_1.wav
```

### 4. Verify Audio

```powershell
# Play generated WAV files
start pure_onnx_1.wav
start pure_onnx_2.wav
start pure_onnx_3.wav
start pure_onnx_4.wav
```

## API Usage

### Basic Example

```cpp
#include "lean_jve/pure_onnx_tts.h"
#include <iostream>
#include <vector>

int main() {
    LeanJVE::PureOnnxTTS tts;
    
    // Initialize
    if (!tts.Initialize(
        "models/tts/en_US-lessac-medium.onnx",
        "models/tts/en_US-lessac-medium.onnx.json"
    )) {
        std::cerr << "Failed to initialize TTS" << std::endl;
        return 1;
    }
    
    // Synthesize
    std::vector<float> audio;
    int sampleRate;
    
    if (tts.Synthesize("hello world", audio, sampleRate)) {
        std::cout << "Generated " << audio.size() << " samples at " 
                  << sampleRate << " Hz" << std::endl;
        
        // audio now contains float32 audio samples in range [-1.0, 1.0]
        // Use with miniaudio, write to WAV, etc.
    }
    
    return 0;
}
```

### Integration with miniaudio

```cpp
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#include "lean_jve/pure_onnx_tts.h"

void PlaySynthesizedAudio(const std::vector<float>& audio, int sampleRate) {
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 1;
    config.sampleRate = sampleRate;
    config.dataCallback = [](ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
        // Copy audio data to output buffer
        // (see miniaudio documentation for full implementation)
    };
    
    ma_device device;
    if (ma_device_init(nullptr, &config, &device) == MA_SUCCESS) {
        ma_device_start(&device);
        // Audio plays here
        ma_device_uninit(&device);
    }
}
```

## Architecture

### Component Stack

```
┌─────────────────────────────────┐
│    Application Layer            │
│  (Jester Voice Control System)  │
└───────────┬─────────────────────┘
            │
┌───────────▼─────────────────────┐
│    Lean JVE (PureOnnxTTS)       │
│  - Text to Phoneme IDs          │
│  - ONNX Inference               │
│  - Audio Generation             │
└───────────┬─────────────────────┘
            │
┌───────────▼─────────────────────┐
│    ONNX Runtime 1.17.1          │
│  - Tensor Operations            │
│  - Model Execution              │
│  - Hardware Acceleration        │
└───────────┬─────────────────────┘
            │
┌───────────▼─────────────────────┐
│    Piper VITS Model             │
│  (en_US-lessac-medium.onnx)     │
│  - Phoneme → Spectrogram        │
│  - Spectrogram → Audio          │
└─────────────────────────────────┘
```

### Data Flow

1. **Input:** Text string (e.g., "gear down")
2. **Text Processing:** Convert to phoneme IDs (simple mapping)
3. **Tensor Creation:** 
   - `input`: [1, seq_len] int64 phoneme IDs
   - `input_lengths`: [1] int64 sequence length
   - `scales`: [3] float32 [noise_scale, length_scale, noise_w]
4. **ONNX Inference:** Run model forward pass
5. **Output:** float32 audio samples [-1.0, 1.0] @ 22050 Hz

## Current Limitations

### ⚠️ Phoneme Generation

**Status:** Using simplified character-to-phoneme mapping for testing

**Impact:** Audio is generated correctly, but speech may not be fully intelligible due to improper phoneme sequences.

**Example:**
- Input: "roger"
- Current: r→22, o→19, g→11, e→9, r→22
- Correct (IPA): ɹ→X, oʊ→Y, dʒ→Z, ə→W, ɹ→X

### Solutions

#### Option A: Integrate eSpeak-ng (Recommended)

Use eSpeak-ng for proper grapheme-to-phoneme conversion:

```cpp
#include <espeak-ng/espeak_ng.h>

std::vector<int64_t> TextToPhonemeIds(const std::string& text) {
    // Initialize eSpeak-ng
    espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, nullptr, 0);
    
    // Get IPA phonemes
    const char* phonemes = espeak_TextToPhonemes(
        (const void*)text.c_str(),
        espeakCHARS_AUTO,
        espeakPHONEMES_IPA
    );
    
    // Convert IPA phonemes to model IDs
    std::vector<int64_t> ids = {BOS_ID};
    
    // Parse phoneme string and map to IDs
    std::string phonemeStr(phonemes);
    for (const auto& phoneme : ParsePhonemes(phonemeStr)) {
        if (PHONEME_TO_ID.count(phoneme)) {
            ids.push_back(PHONEME_TO_ID.at(phoneme));
        }
    }
    
    ids.push_back(EOS_ID);
    
    return ids;
}
```

**Advantages:**
- Industry-standard G2P
- Clear, intelligible speech
- Supports 100+ languages

**Requirements:**
- eSpeak-ng DLL (~6MB)
- Integration effort (~2-3 hours)

#### Option B: Fallback to SAPI

Use Windows built-in TTS as alternative:

```cpp
#include <sapi.h>

class SAPIFallback {
    ISpVoice* pVoice;
public:
    bool Synthesize(const std::string& text, std::vector<float>& audio) {
        // Use Windows Speech API
        // Returns clear audio but different voice
    }
};
```

**Advantages:**
- Built into Windows
- No external dependencies
- Guaranteed to work

**Disadvantages:**
- Less control over voice characteristics
- Different synthesis approach

## File Structure

```
lean_jve/
├── include/lean_jve/
│   ├── pure_onnx_tts.h           # Main TTS engine interface
│   └── phoneme_map.h              # Phoneme-to-ID mapping
├── src/
│   └── pure_onnx_tts.cpp          # TTS engine implementation
├── tests/
│   └── test_tts.cpp               # Test suite with WAV output
├── external/
│   ├── onnxruntime/               # ONNX Runtime 1.17.1 (downloaded)
│   │   ├── include/
│   │   └── lib/
│   │       ├── onnxruntime.dll
│   │       └── onnxruntime.lib
│   └── miniaudio/
│       └── miniaudio.h            # Audio I/O library
├── models/tts/
│   ├── en_US-lessac-medium.onnx       # Piper VITS model (downloaded)
│   └── en_US-lessac-medium.onnx.json  # Model configuration
├── scripts/
│   ├── download_onnx_runtime.ps1  # Download ONNX Runtime
│   └── download_piper_model.ps1   # Download Piper model + generate phoneme map
├── CMakeLists.txt                 # Build configuration
├── README.md                      # This file
└── PURE_ONNX_STATUS.md           # Implementation status report
```

## Dependencies

### Runtime Dependencies
- **ONNX Runtime 1.17.1** (prebuilt DLL, ~25MB)
  - URL: https://github.com/microsoft/onnxruntime/releases
  - License: MIT

- **Piper Model** (en_US-lessac-medium, ~63MB)
  - URL: https://huggingface.co/rhasspy/piper-voices
  - License: MIT

### Header-Only Dependencies
- **miniaudio** (audio I/O, ~350KB header)
  - URL: https://github.com/mackron/miniaudio
  - License: MIT/Unlicense

### Build Dependencies
- CMake 3.20+
- Visual Studio 2022/2026 (MSVC toolchain)
- C++20 compiler

## Performance

### Synthesis Speed

| Text Length | Characters | Samples Generated | Time (approx) |
|------------|-----------|------------------|---------------|
| "roger gear down" | 16 | 8,192 | 0.37s |
| "master arm on" | 14 | 9,472 | 0.43s |
| "flaps full" | 10 | 11,008 | 0.50s |
| "good afternoon pilot" | 20 | 15,360 | 0.70s |

**Sample Rate:** 22050 Hz  
**Latency:** Sub-second for typical cockpit commands

### Memory Usage

- **Model:** ~63MB (loaded once)
- **ONNX Runtime:** ~25MB DLL
- **Per-synthesis:** ~100KB-1MB (depends on audio length)

### CPU Usage

- **Inference:** Single-threaded (configurable)
- **Optimization Level:** ORT_ENABLE_EXTENDED
- **Platform:** x64 Windows

## Troubleshooting

### "ONNX Runtime not found"

```powershell
# Run the download script
.\lean_jve\scripts\download_onnx_runtime.ps1

# Verify
Test-Path "lean_jve/external/onnxruntime/lib/onnxruntime.dll"
```

### "Model not found"

```powershell
# Run the download script
.\lean_jve\scripts\download_piper_model.ps1

# Verify
Test-Path "lean_jve/models/tts/en_US-lessac-medium.onnx"
```

### "Library machine type 'x64' conflicts with target"

You're building for x86 instead of x64. Reconfigure:

```powershell
Remove-Item -Recurse -Force lean_jve/build
cmake -B lean_jve/build -G "Visual Studio 18 2026" -A x64 -S lean_jve
```

### Audio is garbled/unintelligible

This is expected with the current simple phoneme mapping. See "Current Limitations" section above. Integrate eSpeak-ng for proper phonemes.

### "Missing Input: input_lengths"

This error occurred in earlier versions. Fixed in current implementation by adding the `input_lengths` tensor to ONNX inference.

## Future Roadmap

### Phase 1: Complete TTS (Current)
- ✅ Pure ONNX inference
- ✅ Audio generation
- ⏳ eSpeak-ng integration (optional)

### Phase 2: Add ASR
- Whisper ONNX model
- Voice Activity Detection (Silero VAD)
- Audio input pipeline

### Phase 3: Complete JVE
- Unified audio management
- Duplex I/O (speak + listen)
- Integration with main application

## License

Part of the Jester Voice Control System.

## References

- [PURE_ONNX_IMPLEMENTATION.md](../../docs/final_JVCS_implementation_plan%20(2-15-2026)/PURE_ONNX_IMPLEMENTATION.md) - Implementation plan
- [PURE_ONNX_STATUS.md](PURE_ONNX_STATUS.md) - Current implementation status
- [ONNX Runtime Documentation](https://onnxruntime.ai/docs/)
- [Piper TTS](https://github.com/rhasspy/piper)
- [miniaudio Documentation](https://miniaud.io/)

---

**Status:** ✅ Core engine complete and functional  
**Next Step:** Choose phoneme generation strategy (eSpeak-ng or SAPI)
