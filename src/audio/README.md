# Audio Subsystem - Quick Start

## Overview

The Audio Subsystem handles raw audio input and output using PortAudio. It captures microphone audio and plays back synthesized speech, providing the foundation for the voice pipeline.

## Prerequisites

### Install PortAudio

**Windows (vcpkg):**
```bash
vcpkg install portaudio:x64-windows
```

**Windows (manual):**
- Download from: http://www.portaudio.com/
- Extract and add to CMake paths

**Linux:**
```bash
sudo apt-get install portaudio19-dev
```

**macOS:**
```bash
brew install portaudio
```

## Quick Start

### Running the Demo

```bash
# Build
cmake --build build

# Run audio demo (if PortAudio found)
./build/bin/audio_demo
```

### Basic Usage

```cpp
#include "audio/audio_manager.h"

// Create config and manager
ConfigManager config;
AudioManager audio_manager(config);

// Initialize
audio_manager.Initialize();

// Record audio
audio_manager.StartCapture([](const float* samples, size_t count) {
    // Process audio (e.g., send to ASR)
    ProcessAudioForASR(samples, count);
});

// Play audio
std::vector<float> tts_audio = GenerateSpeech("Roger, gear down");
audio_manager.PlayAudio(tts_audio);

// Get input level (for UI)
float level = audio_manager.GetInputLevel();  // 0.0 - 1.0
```

## Architecture

```
AudioManager (High-level API)
├── AudioDeviceManager (Device enumeration)
├── AudioInput (Microphone capture)
└── AudioOutput (Speaker playback)
```

## Components

### 1. AudioDeviceManager

Enumerates available audio devices:

```cpp
AudioDeviceManager device_mgr;
device_mgr.Initialize();

// Get devices
auto input_devices = device_mgr.GetInputDevices();
for (const auto& device : input_devices) {
    std::cout << device.name << (device.is_default_input ? " [DEFAULT]" : "") << "\n";
}

// Get default device
AudioDevice default_input = device_mgr.GetDefaultInputDevice();
```

### 2. AudioInput

Captures microphone audio with callback:

```cpp
AudioInput input(device_id, 16000, 1);  // 16kHz, mono

input.Start([](const float* samples, size_t count) {
    // Called continuously with audio data
    // samples: PCM float32 audio
    // count: number of samples (typically 256)
});

// Get current level for visualization
float level = input.GetCurrentLevel();  // 0.0 (silence) to 1.0 (loud)

input.Stop();
```

### 3. AudioOutput

Plays audio through speakers:

```cpp
AudioOutput output(device_id, 16000, 1);
output.Initialize();

// Queue audio for playback
std::vector<float> audio_data = LoadWavFile("response.wav");
output.QueueAudio(audio_data);

// Start playback
output.Play();

// Control volume
output.SetVolume(0.7f);  // 70%

// Stop playback
output.Stop();
```

### 4. AudioManager

High-level coordinator that simplifies audio operations:

```cpp
AudioManager audio_mgr(config);
audio_mgr.Initialize();

// Device management
auto devices = audio_mgr.GetInputDevices();
audio_mgr.SetInputDevice(device_id);

// Capture audio
audio_mgr.StartCapture([](const float* samples, size_t count) {
    // Process samples
});

// Play audio
audio_mgr.PlayAudio(samples);

// Volume control
audio_mgr.SetOutputVolume(0.8f);
```

## Audio Format

### Default Configuration

- **Sample Rate**: 16,000 Hz (16kHz) - optimal for ASR
- **Channels**: 1 (Mono)
- **Format**: Float32 PCM (-1.0 to +1.0)
- **Buffer Size**: 256 samples (~16ms latency at 16kHz)

### Why 16kHz?

- Most ASR engines optimize for 16kHz
- Good speech quality
- Lower bandwidth than 44.1kHz
- Balance between quality and performance

## Demo Menu Options

### 1. List Devices

Shows all available input/output devices:
```
=== Input Devices ===
  [0] Microphone (USB Audio) [DEFAULT]
  [1] Line In (Sound Card)

=== Output Devices ===
  [2] Speakers (USB Audio) [DEFAULT]
  [3] Headphones (Bluetooth)
```

### 2. Record and Playback Test

Records 3 seconds of audio then plays it back - tests full audio pipeline.

### 3. Play Test Tone

Generates and plays a 440 Hz sine wave (1 second) - tests output only.

### 4. Monitor Input Level

Shows real-time input level visualization:
```
Level: [====================                              ] 40%
```

### 5. Change Volume

Adjusts output volume (0-100%).

## Configuration

Set in `ConfigManager`:

```cpp
config.Set("audio.sample_rate", 16000);
config.Set("audio.channels", 1);
config.Set("audio.input_device", -1);  // -1 = default
config.Set("audio.output_device", -1);
config.Set("audio.output_volume", 1.0f);  // 0.0 - 1.0
```

## Integration with ASR

Audio capture feeds directly to ASR:

```cpp
// In ASR initialization
audio_manager.StartCapture([&asr_engine](const float* samples, size_t count) {
    // Send audio to ASR
    asr_engine.ProcessAudio(samples, count);
});
```

## Integration with TTS

TTS output feeds to audio playback:

```cpp
// After TTS synthesis
std::vector<float> tts_audio = tts_engine.Synthesize("Roger, gear down");

// Play through audio subsystem
audio_manager.PlayAudio(tts_audio);
```

## Audio Level Calculation

The input level is calculated as RMS (Root Mean Square) and converted to dB:

```cpp
// RMS calculation
float rms = sqrt(sum_of_squares / sample_count);

// Convert to dB
float db = 20.0f * log10(max(rms, 0.00001f));

// Normalize to 0-1 range (assuming -60dB to 0dB)
float level = clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
```

## Thread Safety

- **AudioInput callback**: Called from PortAudio thread
- **AudioOutput callback**: Called from PortAudio thread
- **AudioManager methods**: Thread-safe (can call from main thread)

⚠️ **Warning**: Don't do heavy processing in audio callbacks - just copy data and process elsewhere.

## Performance

- **Latency**: ~16ms (256 samples at 16kHz)
- **CPU Usage**: < 1% (capture + playback)
- **Memory**: ~100 KB per stream

## Troubleshooting

### "PortAudio not found"

**Solution**: Install PortAudio (see Prerequisites above)

### "Failed to open stream"

**Causes**:
- Device disconnected
- Sample rate not supported
- Device in use by another application

**Solution**: Try different device or sample rate

### Audio glitches/dropouts

**Causes**:
- Buffer size too small
- Heavy processing in callback
- System under load

**Solution**:
- Increase buffer size (trade-off with latency)
- Move processing out of callback
- Close unnecessary applications

### No audio captured

**Causes**:
- Wrong device selected
- Microphone muted
- Permissions issue (macOS/Linux)

**Solution**:
- Check device selection
- Unmute microphone in system settings
- Grant microphone permissions

## Files

- `src/audio/audio_device_manager.h/cpp` - Device enumeration
- `src/audio/audio_input.h/cpp` - Microphone capture
- `src/audio/audio_output.h/cpp` - Speaker playback
- `src/audio/audio_manager.h/cpp` - High-level coordinator
- `tests/audio_demo.cpp` - Interactive demonstration

## Next Steps

1. ✅ Audio subsystem working
2. ⏳ Integrate with ASR subsystem
3. ⏳ Integrate with TTS subsystem
4. ⏳ Add audio visualization to UI
5. ⏳ Add Voice Activity Detection (VAD)
6. ⏳ Add Push-to-Talk (PTT) controller

## See Also

- `AUDIO_SUBSYSTEM_SUMMARY.md` - Full implementation details
- PortAudio documentation: http://www.portaudio.com/docs/
- `docs/subsystem_03_audio.md` - Original design document
