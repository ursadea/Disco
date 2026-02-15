impement this: # Complete Audio Library Cleanup & Migration to miniaudio

## Overview

**Goal:** Remove all PortAudio and RtAudio code/dependencies and replace with miniaudio (header-only, zero dependencies).

**Why miniaudio:**
- ✅ Single header file (stb-style)
- ✅ Zero external dependencies
- ✅ No CMake complexity
- ✅ Works out of the box
- ✅ Cross-platform (Windows, Linux, macOS)
- ✅ MIT licensed
- ✅ Actively maintained

**Estimated time:** 3-4 hours

## Phase 1: Complete Cleanup (30-45 minutes)

### Step 1.1: Remove from CMake Files

**File: `CMakeLists.txt` (root)**

**Remove these lines:**

```cmake
# DELETE ALL OF THESE:
target_link_libraries(jester PRIVATE portaudio_static)
target_link_libraries(jester PRIVATE portaudio)
target_link_libraries(jester PRIVATE rtaudio)

# Also delete any of these if present:
find_package(portaudio)
find_package(RtAudio)

```

**File: `cmake/dependencies.cmake`**

**Delete entire sections:**

```cmake
# DELETE THIS ENTIRE SECTION:
# ========================================
# PortAudio (Build from Source)
# ========================================
# FetchContent_Declare(
#     portaudio
#     GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
#     ...
# )
# ... everything related to PortAudio

# DELETE THIS ENTIRE SECTION:
# ========================================
# RtAudio (Modern Audio I/O)
# ========================================
# FetchContent_Declare(
#     rtaudio
#     GIT_REPOSITORY https://github.com/thestk/rtaudio.git
#     ...
# )
# ... everything related to RtAudio

```

**After cleanup, `cmake/dependencies.cmake` should look like:**

```cmake
include(FetchContent)

# ========================================
# Header-Only Libraries (Vendored)
# ========================================
# Nuklear, JSON, etc. are in external/ - no changes needed

# ========================================
# Whisper.cpp (Build from Source)
# ========================================
message(STATUS "Configuring Whisper.cpp...")
FetchContent_Declare(
    whisper
    GIT_REPOSITORY https://github.com/ggerganov/whisper.cpp.git
    GIT_TAG v1.5.4
    GIT_SHALLOW TRUE
)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(whisper)

# ========================================
# ONNX Runtime (Download Prebuilt)
# ========================================
message(STATUS "Configuring ONNX Runtime...")
# ... keep ONNX Runtime as-is

# ========================================
# miniaudio will be added here in Phase 2
# ========================================

message(STATUS "Dependencies configured successfully")

```

### Step 1.2: Remove Source Code References

**Files to modify:**

1. **`src/audio/audio_device_manager.h`**
2. **`src/audio/audio_device_manager.cpp`**
3. **`src/audio/audio_input.h`**
4. **`src/audio/audio_input.cpp`**
5. **`src/audio/audio_output.h`**
6. **`src/audio/audio_output.cpp`**
7. **`src/audio/audio_manager.h`**
8. **`src/audio/audio_manager.cpp`**

**Delete these includes from ALL audio files:**

```cpp
// DELETE:
#include "portaudio.h"
#include <portaudio.h>
#include "RtAudio.h"
#include <RtAudio.h>

// DELETE any typedef or using declarations:
using PaStream = ...;
using PaDeviceInfo = ...;

```

### Step 1.3: Remove Build Artifacts

**Commands to run:**

```sh
# Stop any running builds
# Delete entire build directory
rm -rf build/

# Delete CMake cache files
rm -rf cmake-build-*/
rm -rf out/

# Delete any downloaded PortAudio/RtAudio sources
rm -rf external/portaudio/
rm -rf external/rtaudio/

# Delete any cached FetchContent downloads
rm -rf ~/.cmake/packages/portaudio
rm -rf ~/.cmake/packages/rtaudio

# On Windows, also check:
# C:\Users\<YourUser>\.cmake\packages\

```

**Clean git submodules (if used):**

```sh
# Check if PortAudio/RtAudio were added as submodules
git submodule status

# If they appear, remove them:
git submodule deinit -f external/portaudio
git submodule deinit -f external/rtaudio
git rm external/portaudio
git rm external/rtaudio

# Clean .gitmodules
# Edit .gitmodules and remove any [submodule "portaudio"] or [submodule "rtaudio"] sections

```

### Step 1.4: Search and Destroy Remnants

**Search entire codebase for any remaining references:**


```sh
# Search for PortAudio references
grep -r "portaudio" --include="*.cpp" --include="*.h" --include="*.cmake" .
grep -r "PortAudio" --include="*.cpp" --include="*.h" --include="*.cmake" .
grep -r "Pa_" --include="*.cpp" --include="*.h" .

# Search for RtAudio references
grep -r "rtaudio" --include="*.cpp" --include="*.h" --include="*.cmake" .
grep -r "RtAudio" --include="*.cpp" --include="*.h" --include="*.cmake" .

# Should return ZERO results after cleanup

```

**If any results found, delete those lines!**

### Step 1.5: Clean Documentation

**Files to check:**
- `README.md`
- `subsystem_03_audio.md`
- `dependency_management_strategy.md`
- Any `INSTALL.md` or setup guides

**Remove references to:**
- PortAudio installation instructions
- RtAudio setup
- vcpkg installation for audio libraries

**Add note:**

```markdown
## Audio Library

This project uses **miniaudio** - a single-header, zero-dependency audio library.
No installation required, it's automatically included.

```

## Phase 2: Add miniaudio (15 minutes)

### Step 2.1: Download miniaudio Header

**Create directory:**

```sh
mkdir -p external/miniaudio

```

**Option A: Download with CMake (recommended)**

**Add to `cmake/dependencies.cmake`:**

```cmake
# ========================================
# miniaudio (Header-Only Audio Library)
# ========================================
message(STATUS "Downloading miniaudio...")

set(MINIAUDIO_HEADER "${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.h")

if(NOT EXISTS ${MINIAUDIO_HEADER})
    file(DOWNLOAD
        "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
        ${MINIAUDIO_HEADER}
        SHOW_PROGRESS
        STATUS DOWNLOAD_STATUS
        TIMEOUT 60
    )
    
    list(GET DOWNLOAD_STATUS 0 STATUS_CODE)
    if(NOT STATUS_CODE EQUAL 0)
        message(FATAL_ERROR "Failed to download miniaudio.h")
    else()
        message(STATUS "miniaudio.h downloaded successfully")
    endif()
else()
    message(STATUS "miniaudio.h already exists")
endif()

# Add to include path
target_include_directories(jester PRIVATE ${CMAKE_SOURCE_DIR}/external/miniaudio)

message(STATUS "miniaudio configured successfully")

```

**Option B: Download manually**


```sh
curl -L -o external/miniaudio/miniaudio.h \
  "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"

# Verify download (should be ~350KB)
ls -lh external/miniaudio/miniaudio.h

```

**Add to `CMakeLists.txt`:**

```cmake
target_include_directories(jester PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/external/nuklear
    ${CMAKE_SOURCE_DIR}/external/json
    ${CMAKE_SOURCE_DIR}/external/readerwriterqueue
    ${CMAKE_SOURCE_DIR}/external/miniaudio  # ← Add this
)

```

### Step 2.2: Create .gitignore Entry

**Add to `.gitignore`:**

```
# miniaudio is downloaded by CMake, don't commit
external/miniaudio/miniaudio.h

```

**Or commit it** (it's just one header, ~350KB):

```sh
git add external/miniaudio/miniaudio.h
git commit -m "Add miniaudio header"

```

## Phase 3: Rewrite Audio Subsystem (2-3 hours)

### Step 3.1: Update AudioDeviceManager

**File: `src/audio/audio_device_manager.h`**


```cpp
#ifndef AUDIO_DEVICE_MANAGER_H
#define AUDIO_DEVICE_MANAGER_H

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include <vector>
#include <string>
#include <memory>

struct AudioDevice {
    int id;
    std::string name;
    int max_input_channels;
    int max_output_channels;
    double default_sample_rate;
    bool is_default_input;
    bool is_default_output;
};

class AudioDeviceManager {
public:
    AudioDeviceManager();
    ~AudioDeviceManager();
    
    bool Initialize();
    void Shutdown();
    
    std::vector<AudioDevice> GetInputDevices() const;
    std::vector<AudioDevice> GetOutputDevices() const;
    
    AudioDevice GetDefaultInputDevice() const;
    AudioDevice GetDefaultOutputDevice() const;
    
    bool IsDeviceAvailable(int device_id) const;
    
private:
    void EnumerateDevices();
    
    ma_context context_;
    std::vector<AudioDevice> input_devices_;
    std::vector<AudioDevice> output_devices_;
    bool initialized_;
};

#endif // AUDIO_DEVICE_MANAGER_H

```

**File: `src/audio/audio_device_manager.cpp`**


```cpp
#include "audio_device_manager.h"
#include "core/log_manager.h"
#include <cstring>

AudioDeviceManager::AudioDeviceManager() 
    : initialized_(false) {
    std::memset(&context_, 0, sizeof(context_));
}

AudioDeviceManager::~AudioDeviceManager() {
    Shutdown();
}

bool AudioDeviceManager::Initialize() {
    if (initialized_) return true;
    
    // Initialize miniaudio context
    if (ma_context_init(NULL, 0, NULL, &context_) != MA_SUCCESS) {
        LOG_ERROR("Failed to initialize miniaudio context");
        return false;
    }
    
    EnumerateDevices();
    
    initialized_ = true;
    LOG_INFO("AudioDeviceManager initialized with " + 
             std::to_string(input_devices_.size()) + " input devices and " +
             std::to_string(output_devices_.size()) + " output devices");
    
    return true;
}

void AudioDeviceManager::Shutdown() {
    if (!initialized_) return;
    
    ma_context_uninit(&context_);
    input_devices_.clear();
    output_devices_.clear();
    initialized_ = false;
}

void AudioDeviceManager::EnumerateDevices() {
    ma_device_info* playback_infos;
    ma_uint32 playback_count;
    ma_device_info* capture_infos;
    ma_uint32 capture_count;
    
    // Get device lists
    if (ma_context_get_devices(&context_, &playback_infos, &playback_count,
                               &capture_infos, &capture_count) != MA_SUCCESS) {
        LOG_ERROR("Failed to enumerate audio devices");
        return;
    }
    
    // Process capture devices
    for (ma_uint32 i = 0; i < capture_count; ++i) {
        AudioDevice device;
        device.id = static_cast<int>(i);
        device.name = std::string(capture_infos[i].name);
        device.max_input_channels = capture_infos[i].maxChannels;
        device.max_output_channels = 0;
        device.default_sample_rate = 16000;  // We'll use fixed 16kHz
        device.is_default_input = (i == 0);  // First device is usually default
        device.is_default_output = false;
        
        input_devices_.push_back(device);
    }
    
    // Process playback devices
    for (ma_uint32 i = 0; i < playback_count; ++i) {
        AudioDevice device;
        device.id = static_cast<int>(i);
        device.name = std::string(playback_infos[i].name);
        device.max_input_channels = 0;
        device.max_output_channels = playback_infos[i].maxChannels;
        device.default_sample_rate = 16000;
        device.is_default_input = false;
        device.is_default_output = (i == 0);
        
        output_devices_.push_back(device);
    }
}

std::vector<AudioDevice> AudioDeviceManager::GetInputDevices() const {
    return input_devices_;
}

std::vector<AudioDevice> AudioDeviceManager::GetOutputDevices() const {
    return output_devices_;
}

AudioDevice AudioDeviceManager::GetDefaultInputDevice() const {
    for (const auto& dev : input_devices_) {
        if (dev.is_default_input) {
            return dev;
        }
    }
    
    // Return first device if no default marked
    if (!input_devices_.empty()) {
        return input_devices_[0];
    }
    
    // Return empty device
    return AudioDevice{};
}

AudioDevice AudioDeviceManager::GetDefaultOutputDevice() const {
    for (const auto& dev : output_devices_) {
        if (dev.is_default_output) {
            return dev;
        }
    }
    
    if (!output_devices_.empty()) {
        return output_devices_[0];
    }
    
    return AudioDevice{};
}

bool AudioDeviceManager::IsDeviceAvailable(int device_id) const {
    // Check input devices
    for (const auto& dev : input_devices_) {
        if (dev.id == device_id) return true;
    }
    
    // Check output devices
    for (const auto& dev : output_devices_) {
        if (dev.id == device_id) return true;
    }
    
    return false;
}

```

### Step 3.2: Update AudioInput

**File: `src/audio/audio_input.h`**


```cpp
#ifndef AUDIO_INPUT_H
#define AUDIO_INPUT_H

#include "miniaudio.h"
#include <functional>
#include <atomic>
#include <vector>

class AudioInput {
public:
    using AudioCallback = std::function<void(const float* samples, size_t sample_count)>;
    
    AudioInput(int device_id, int sample_rate = 16000, int channels = 1);
    ~AudioInput();
    
    bool Start(AudioCallback callback);
    void Stop();
    bool IsRecording() const;
    
    float GetCurrentLevel() const;
    
    bool SetDevice(int device_id);
    int GetCurrentDevice() const;
    
private:
    static void DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count);
    
    void ProcessAudioFrame(const float* samples, size_t sample_count);
    float CalculateLevel(const float* samples, size_t sample_count);
    
    ma_device device_;
    AudioCallback callback_;
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    std::atomic<bool> is_recording_;
    std::atomic<float> current_level_;
};

#endif // AUDIO_INPUT_H

```

**File: `src/audio/audio_input.cpp`**


```cpp
#include "audio_input.h"
#include "core/log_manager.h"
#include <cmath>
#include <algorithm>
#include <cstring>

AudioInput::AudioInput(int device_id, int sample_rate, int channels)
    : device_id_(device_id)
    , sample_rate_(sample_rate)
    , channels_(channels)
    , is_recording_(false)
    , current_level_(0.0f) {
    
    std::memset(&device_, 0, sizeof(device_));
}

AudioInput::~AudioInput() {
    Stop();
}

void AudioInput::DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count) {
    auto* audio_input = static_cast<AudioInput*>(device->pUserData);
    
    if (input && audio_input->callback_) {
        const float* samples = static_cast<const float*>(input);
        audio_input->ProcessAudioFrame(samples, frame_count);
    }
}

bool AudioInput::Start(AudioCallback callback) {
    if (is_recording_) {
        LOG_WARNING("Already recording");
        return false;
    }
    
    callback_ = callback;
    
    // Configure device
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format = ma_format_f32;
    config.capture.channels = channels_;
    config.sampleRate = sample_rate_;
    config.dataCallback = &AudioInput::DataCallback;
    config.pUserData = this;
    
    // Initialize device
    if (ma_device_init(NULL, &config, &device_) != MA_SUCCESS) {
        LOG_ERROR("Failed to initialize audio input device");
        return false;
    }
    
    // Start device
    if (ma_device_start(&device_) != MA_SUCCESS) {
        LOG_ERROR("Failed to start audio input device");
        ma_device_uninit(&device_);
        return false;
    }
    
    is_recording_ = true;
    LOG_INFO("Audio input started (sample rate: " + std::to_string(sample_rate_) + " Hz)");
    
    return true;
}

void AudioInput::Stop() {
    if (!is_recording_) return;
    
    ma_device_uninit(&device_);
    is_recording_ = false;
    
    LOG_INFO("Audio input stopped");
}

bool AudioInput::IsRecording() const {
    return is_recording_;
}

float AudioInput::GetCurrentLevel() const {
    return current_level_;
}

void AudioInput::ProcessAudioFrame(const float* samples, size_t sample_count) {
    // Calculate level for visualization
    current_level_ = CalculateLevel(samples, sample_count);
    
    // Pass to callback
    if (callback_) {
        callback_(samples, sample_count);
    }
}

float AudioInput::CalculateLevel(const float* samples, size_t sample_count) {
    float sum_squares = 0.0f;
    for (size_t i = 0; i < sample_count; ++i) {
        sum_squares += samples[i] * samples[i];
    }
    
    float rms = std::sqrt(sum_squares / sample_count);
    float db = 20.0f * std::log10(std::max(rms, 0.00001f));
    
    // Normalize to 0-1 range (assuming -60dB to 0dB range)
    return std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
}

bool AudioInput::SetDevice(int device_id) {
    // Would need to restart device with new ID
    // For now, return false (would need to implement device switching)
    return false;
}

int AudioInput::GetCurrentDevice() const {
    return device_id_;
}

```

### Step 3.3: Update AudioOutput

**File: `src/audio/audio_output.h`**


```cpp
#ifndef AUDIO_OUTPUT_H
#define AUDIO_OUTPUT_H

#include "miniaudio.h"
#include "../external/readerwriterqueue/readerwriterqueue.h"
#include <vector>
#include <atomic>

class AudioOutput {
public:
    AudioOutput(int device_id, int sample_rate = 22050, int channels = 1);
    ~AudioOutput();
    
    bool Initialize();
    void Shutdown();
    
    bool QueueAudio(const std::vector<float>& samples);
    bool QueueAudio(const float* samples, size_t sample_count);
    
    void Play();
    void Pause();
    void Stop();
    void ClearQueue();
    
    bool IsPlaying() const;
    size_t GetQueuedSampleCount() const;
    
    void SetVolume(float volume);
    float GetVolume() const;
    
private:
    static void DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count);
    
    size_t FillOutputBuffer(float* output, size_t frame_count);
    
    ma_device device_;
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    std::atomic<bool> is_playing_;
    std::atomic<float> volume_;
    
    moodycamel::ReaderWriterQueue<float> audio_queue_;
};

#endif // AUDIO_OUTPUT_H

```

**File: `src/audio/audio_output.cpp`**


```cpp
#include "audio_output.h"
#include "core/log_manager.h"
#include <cstring>
#include <algorithm>

AudioOutput::AudioOutput(int device_id, int sample_rate, int channels)
    : device_id_(device_id)
    , sample_rate_(sample_rate)
    , channels_(channels)
    , is_playing_(false)
    , volume_(1.0f)
    , audio_queue_(16384) {
    
    std::memset(&device_, 0, sizeof(device_));
}

AudioOutput::~AudioOutput() {
    Shutdown();
}

void AudioOutput::DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count) {
    auto* audio_output = static_cast<AudioOutput*>(device->pUserData);
    float* output_samples = static_cast<float*>(output);
    
    size_t frames_filled = audio_output->FillOutputBuffer(output_samples, frame_count);
    
    // Pad with silence if needed
    if (frames_filled < frame_count) {
        std::memset(output_samples + frames_filled, 0, 
                   (frame_count - frames_filled) * sizeof(float));
    }
}

bool AudioOutput::Initialize() {
    // Configure device
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = channels_;
    config.sampleRate = sample_rate_;
    config.dataCallback = &AudioOutput::DataCallback;
    config.pUserData = this;
    
    // Initialize device
    if (ma_device_init(NULL, &config, &device_) != MA_SUCCESS) {
        LOG_ERROR("Failed to initialize audio output device");
        return false;
    }
    
    LOG_INFO("Audio output initialized (sample rate: " + std::to_string(sample_rate_) + " Hz)");
    return true;
}

void AudioOutput::Shutdown() {
    Stop();
}

bool AudioOutput::QueueAudio(const std::vector<float>& samples) {
    return QueueAudio(samples.data(), samples.size());
}

bool AudioOutput::QueueAudio(const float* samples, size_t sample_count) {
    for (size_t i = 0; i < sample_count; ++i) {
        if (!audio_queue_.try_enqueue(samples[i])) {
            LOG_WARNING("Audio queue full, dropping samples");
            return false;
        }
    }
    return true;
}

void AudioOutput::Play() {
    if (is_playing_) return;
    
    if (ma_device_start(&device_) != MA_SUCCESS) {
        LOG_ERROR("Failed to start audio output device");
        return;
    }
    
    is_playing_ = true;
    LOG_DEBUG("Audio output started");
}

void AudioOutput::Pause() {
    if (!is_playing_) return;
    
    ma_device_stop(&device_);
    is_playing_ = false;
    LOG_DEBUG("Audio output paused");
}

void AudioOutput::Stop() {
    if (!is_playing_) return;
    
    ma_device_uninit(&device_);
    ClearQueue();
    is_playing_ = false;
    
    LOG_DEBUG("Audio output stopped");
}

void AudioOutput::ClearQueue() {
    float dummy;
    while (audio_queue_.try_dequeue(dummy)) {}
}

bool AudioOutput::IsPlaying() const {
    return is_playing_;
}

size_t AudioOutput::GetQueuedSampleCount() const {
    return audio_queue_.size_approx();
}

void AudioOutput::SetVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}

float AudioOutput::GetVolume() const {
    return volume_;
}

size_t AudioOutput::FillOutputBuffer(float* output, size_t frame_count) {
    size_t frames_filled = 0;
    float volume = volume_.load();
    
    for (size_t i = 0; i < frame_count; ++i) {
        float sample;
        if (audio_queue_.try_dequeue(sample)) {
            output[i] = sample * volume;
            frames_filled++;
        } else {
            break;
        }
    }
    
    return frames_filled;
}

```

### Step 3.4: Update AudioManager (Minimal Changes)

**File: `src/audio/audio_manager.cpp`**

Only needs minor updates - mostly the same logic, just remove any RtAudio/PortAudio specific error handling:


```cpp
#include "audio_manager.h"
#include "core/log_manager.h"

// Constructor/destructor unchanged

bool AudioManager::Initialize() {
    LOG_INFO("Initializing audio subsystem (miniaudio)...");
    
    device_manager_ = std::make_unique<AudioDeviceManager>();
    if (!device_manager_->Initialize()) {
        LOG_ERROR("Failed to initialize audio device manager");
        return false;
    }
    
    // Get device IDs from config
    int input_device = config_.Get<int>("audio.input_device", -1);
    int output_device = config_.Get<int>("audio.output_device", -1);
    int sample_rate = config_.Get<int>("audio.sample_rate", 16000);
    
    if (input_device == -1) {
        input_device = device_manager_->GetDefaultInputDevice().id;
    }
    if (output_device == -1) {
        output_device = device_manager_->GetDefaultOutputDevice().id;
    }
    
    // Create input/output (same as before)
    audio_input_ = std::make_unique<AudioInput>(input_device, sample_rate, 1);
    audio_output_ = std::make_unique<AudioOutput>(output_device, 22050, 1);  // TTS uses 22050
    
    if (!audio_output_->Initialize()) {
        LOG_ERROR("Failed to initialize audio output");
        return false;
    }
    
    // Set output volume
    float volume = config_.Get<float>("audio.output_volume", 1.0f);
    audio_output_->SetVolume(volume);
    
    LOG_INFO("Audio subsystem initialized successfully (miniaudio)");
    return true;
}

// Rest of the methods are unchanged

```

## Phase 4: Testing (30 minutes)

### Step 4.1: CMake Configuration Test


```sh
# Clean build
rm -rf build/

# Configure
cmake -B build

# Should see:
# -- Downloading miniaudio...
# -- miniaudio.h downloaded successfully
# -- miniaudio configured successfully

# Should NOT see any PortAudio or RtAudio messages

```

### Step 4.2: Compilation Test


```sh
# Build
cmake --build build --config Release

# Should compile without errors
# Should NOT see any PortAudio or RtAudio linking

```

### Step 4.3: Runtime Test

**Create test program:**


```cpp
// test/test_miniaudio.cpp
#include "audio/audio_manager.h"
#include <iostream>
#include <cmath>

int main() {
    ConfigManager config;
    config.Load("data/config/config.json");
    
    EventBus event_bus;
    AudioManager audio(config, event_bus);
    
    if (!audio.Initialize()) {
        std::cerr << "Failed to initialize audio" << std::endl;
        return 1;
    }
    
    std::cout << "Audio initialized with miniaudio!" << std::endl;
    
    // List devices
    auto output_devices = audio.GetOutputDevices();
    std::cout << "\nOutput devices:" << std::endl;
    for (const auto& dev : output_devices) {
        std::cout << "  " << dev.id << ": " << dev.name << std::endl;
    }
    
    // Generate test tone
    std::vector<float> test_tone(22050);  // 1 second
    for (int i = 0; i < test_tone.size(); ++i) {
        test_tone[i] = 0.3f * std::sin(2.0f * M_PI * 440.0f * i / 22050.0f);
    }
    
    std::cout << "\nPlaying 440Hz test tone..." << std::endl;
    audio.PlayAudio(test_tone);
    
    while (audio.IsPlaying()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    std::cout << "Test complete!" << std::endl;
    
    return 0;
}

```

**Run test:**

```sh
cmake --build build --target test_miniaudio
./build/test/test_miniaudio

```

**Expected output:**

```
Audio initialized with miniaudio!

Output devices:
  0: Speakers (Realtek High Definition Audio)
  1: Headphones (USB Audio Device)

Playing 440Hz test tone...
[You should hear a beep]
Test complete!

```

## Phase 5: Update Documentation (15 minutes)

### Update Files:

1. **README.md**

```markdown
## Audio Library

Jester uses [miniaudio](https://github.com/mackron/miniaudio) for audio I/O.

- Single-header library (no installation needed)
- Zero external dependencies
- Cross-platform (Windows, Linux, macOS)
- Automatically downloaded during build

```

2. **subsystem_03_audio.md**

Replace all PortAudio/RtAudio references with miniaudio examples.

3. **dependency_management_strategy.md**

Update audio section:

```markdown
### Audio I/O: miniaudio (Header-Only)

**Method:** Download single header during CMake configure

**Implementation:**

```
file(DOWNLOAD
    "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
    "${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.h"
)

```

```

## Complete Cleanup Checklist

### Phase 1: Cleanup ✓
- [ ] Remove PortAudio from CMakeLists.txt
- [ ] Remove RtAudio from CMakeLists.txt
- [ ] Delete PortAudio section from cmake/dependencies.cmake
- [ ] Delete RtAudio section from cmake/dependencies.cmake
- [ ] Remove `#include "portaudio.h"` from all files
- [ ] Remove `#include <RtAudio.h>` from all files
- [ ] Delete build/ directory
- [ ] Delete external/portaudio/ (if exists)
- [ ] Delete external/rtaudio/ (if exists)
- [ ] Remove git submodules (if used)
- [ ] Verify zero grep results for "portaudio" and "rtaudio"

### Phase 2: Add miniaudio ✓
- [ ] Create external/miniaudio/ directory
- [ ] Add download to cmake/dependencies.cmake
- [ ] Add to target_include_directories
- [ ] Test CMake configures without errors
- [ ] Verify miniaudio.h downloaded

### Phase 3: Rewrite Audio Subsystem ✓
- [ ] Update audio_device_manager.h
- [ ] Update audio_device_manager.cpp
- [ ] Update audio_input.h
- [ ] Update audio_input.cpp
- [ ] Update audio_output.h
- [ ] Update audio_output.cpp
- [ ] Update audio_manager.cpp (minimal)

### Phase 4: Testing ✓
- [ ] CMake configuration succeeds
- [ ] Project compiles without errors
- [ ] Test tone plays successfully
- [ ] Audio devices enumerate correctly

### Phase 5: Documentation ✓
- [ ] Update README.md
- [ ] Update subsystem_03_audio.md
- [ ] Update dependency_management_strategy.md
- [ ] Remove any PortAudio setup guides

## Time Estimates

- Phase 1 (Cleanup): 30-45 minutes
- Phase 2 (Add miniaudio): 15 minutes
- Phase 3 (Rewrite): 2-3 hours
- Phase 4 (Testing): 30 minutes
- Phase 5 (Docs): 15 minutes

**Total: 3.5-4.5 hours**

## Why This Will Work

1. **No CMake complexity** - miniaudio is header-only
2. **No dependency hell** - zero external dependencies
3. **Same functionality** - miniaudio does everything PortAudio/RtAudio do
4. **Better maintained** - Active development, modern C API
5. **Smaller API surface** - Simpler to use correctly
6. **One file** - Can't get simpler than that

## Post-Migration Verification

After everything is done, verify:


```sh
# Clean build
rm -rf build/
cmake -B build
cmake --build build

# Should see ZERO mentions of:
grep -r "portaudio" build/
grep -r "rtaudio" build/

# Run audio test
./build/test/test_miniaudio

# Should hear beep tone

```

## Fallback Plan

If miniaudio has issues, alternative header-only options:

1. **SoLoud** - Game audio engine (more features, ~30 headers)
2. **Oboe** (Android only, not applicable)
3. **SDL2** (not header-only, but widely available)

But miniaudio is the best choice for this use case.

---

**You're ~4 hours away from having audio working again with ZERO dependency headaches!**