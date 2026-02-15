# Replacing PortAudio with RtAudio

## The Problem

PortAudio has CMake integration issues and is harder to build reliably across platforms. RtAudio is a modern, well-maintained alternative with excellent CMake support.

## Why RtAudio is Better

| Feature | PortAudio | RtAudio |
|---------|-----------|---------|
| CMake Support | Inconsistent | Native, excellent |
| Last Update | 2021 | Active (2024) |
| Build System | Autotools/CMake hybrid | Pure CMake |
| Header-Only Option | No | No, but simple build |
| C++ Native | No (C library) | Yes (C++ library) |
| Cross-Platform | Yes | Yes |
| Callback Model | Yes | Yes (identical concept) |
| License | MIT-like | MIT |

## Migration Path

### Option 1: Switch to RtAudio (Recommended)

**Advantages:**
- ✅ Modern C++ API
- ✅ Excellent CMake integration
- ✅ Actively maintained
- ✅ Simpler API (less boilerplate)
- ✅ Better error handling
- ✅ Similar performance

**Disadvantages:**
- ⚠️ Need to rewrite audio subsystem code (but minimal changes)

**Estimated Time:** 1-2 days to migrate

### Option 2: Fix PortAudio CMake Issues

**Advantages:**
- ✅ Keep existing code

**Disadvantages:**
- ⚠️ Fighting with old build system
- ⚠️ May break again on updates
- ⚠️ Less modern API

**Estimated Time:** Could take days of troubleshooting

### Option 3: miniaudio (Alternative - Header-Only)

**Advantages:**
- ✅ Single header file (stb-style)
- ✅ Zero dependencies
- ✅ Very simple integration
- ✅ Good performance

**Disadvantages:**
- ⚠️ Less mature than RtAudio/PortAudio
- ⚠️ Different API paradigm

## Recommended: RtAudio Migration

### Step 1: Update Dependencies (10 minutes)

**Remove PortAudio from cmake/dependencies.cmake:**

```cmake
# DELETE THIS SECTION:
# FetchContent_Declare(
#     portaudio
#     GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
#     GIT_TAG v19.7.0
#     GIT_SHALLOW TRUE
# )
# FetchContent_MakeAvailable(portaudio)
```

**Add RtAudio:**

```cmake
# ========================================
# RtAudio (Modern Audio I/O)
# ========================================
message(STATUS "Configuring RtAudio...")

FetchContent_Declare(
    rtaudio
    GIT_REPOSITORY https://github.com/thestk/rtaudio.git
    GIT_TAG 6.0.1
    GIT_SHALLOW TRUE
)

# RtAudio options
set(RTAUDIO_BUILD_TESTING OFF CACHE BOOL "" FORCE)

# Platform-specific API selection
if(WIN32)
    set(RTAUDIO_API_WASAPI ON CACHE BOOL "" FORCE)
    set(RTAUDIO_API_DS ON CACHE BOOL "" FORCE)  # DirectSound fallback
elseif(APPLE)
    set(RTAUDIO_API_CORE ON CACHE BOOL "" FORCE)
elseif(UNIX)
    set(RTAUDIO_API_ALSA ON CACHE BOOL "" FORCE)
    set(RTAUDIO_API_PULSE ON CACHE BOOL "" FORCE)  # PulseAudio
endif()

FetchContent_MakeAvailable(rtaudio)

message(STATUS "RtAudio configured successfully")
```

**Update main CMakeLists.txt linking:**

```cmake
# Change from:
# target_link_libraries(jester PRIVATE portaudio_static)

# To:
target_link_libraries(jester PRIVATE rtaudio)
```

### Step 2: Update AudioDeviceManager (30 minutes)

**Old PortAudio code:**

```cpp
#include "portaudio.h"

bool AudioDeviceManager::Initialize() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        return false;
    }
    
    int num_devices = Pa_GetDeviceCount();
    for (int i = 0; i < num_devices; ++i) {
        const PaDeviceInfo* info = Pa_GetDeviceInfo(i);
        // ...
    }
}
```

**New RtAudio code:**

```cpp
#include <RtAudio.h>

bool AudioDeviceManager::Initialize() {
    try {
        audio_ = std::make_unique<RtAudio>();
        
        unsigned int num_devices = audio_->getDeviceCount();
        for (unsigned int i = 0; i < num_devices; ++i) {
            RtAudio::DeviceInfo info = audio_->getDeviceInfo(i);
            
            AudioDevice device;
            device.id = i;
            device.name = info.name;
            device.max_input_channels = info.inputChannels;
            device.max_output_channels = info.outputChannels;
            device.default_sample_rate = info.preferredSampleRate;
            device.is_default_input = info.isDefaultInput;
            device.is_default_output = info.isDefaultOutput;
            
            if (device.max_input_channels > 0) {
                input_devices_.push_back(device);
            }
            if (device.max_output_channels > 0) {
                output_devices_.push_back(device);
            }
        }
        
        LOG_INFO("Found " + std::to_string(input_devices_.size()) + " input devices");
        return true;
    }
    catch (RtAudioError& e) {
        LOG_ERROR("RtAudio initialization failed: " + std::string(e.getMessage()));
        return false;
    }
}
```

### Step 3: Update AudioInput Class (45 minutes)

**Old PortAudio code:**

```cpp
class AudioInput {
    PaStream* stream_;
    
    static int PortAudioCallback(const void* input, void* output, 
                                unsigned long frames, ...);
};
```

**New RtAudio code:**

```cpp
class AudioInput {
public:
    using AudioCallback = std::function<void(const float* samples, size_t count)>;
    
    AudioInput(int device_id, int sample_rate = 16000, int channels = 1)
        : device_id_(device_id)
        , sample_rate_(sample_rate)
        , channels_(channels)
        , is_recording_(false)
        , current_level_(0.0f) {
        
        audio_ = std::make_unique<RtAudio>();
    }
    
    bool Start(AudioCallback callback) {
        if (is_recording_) return false;
        
        callback_ = callback;
        
        RtAudio::StreamParameters params;
        params.deviceId = device_id_;
        params.nChannels = channels_;
        params.firstChannel = 0;
        
        unsigned int buffer_frames = 256;  // 16ms at 16kHz
        
        try {
            audio_->openStream(
                nullptr,  // No output
                &params,  // Input parameters
                RTAUDIO_FLOAT32,
                sample_rate_,
                &buffer_frames,
                &AudioInput::RtAudioCallback,
                this
            );
            
            audio_->startStream();
            is_recording_ = true;
            
            LOG_INFO("Audio input started");
            return true;
        }
        catch (RtAudioError& e) {
            LOG_ERROR("Failed to start audio input: " + std::string(e.getMessage()));
            return false;
        }
    }
    
    void Stop() {
        if (!is_recording_) return;
        
        try {
            if (audio_->isStreamRunning()) {
                audio_->stopStream();
            }
            if (audio_->isStreamOpen()) {
                audio_->closeStream();
            }
            is_recording_ = false;
            LOG_INFO("Audio input stopped");
        }
        catch (RtAudioError& e) {
            LOG_ERROR("Error stopping audio input: " + std::string(e.getMessage()));
        }
    }
    
    bool IsRecording() const { return is_recording_; }
    float GetCurrentLevel() const { return current_level_; }
    
private:
    static int RtAudioCallback(void* output_buffer,
                              void* input_buffer,
                              unsigned int n_frames,
                              double stream_time,
                              RtAudioStreamStatus status,
                              void* user_data) {
        auto* audio_input = static_cast<AudioInput*>(user_data);
        const float* input = static_cast<const float*>(input_buffer);
        
        if (input && audio_input->callback_) {
            audio_input->ProcessAudioFrame(input, n_frames);
        }
        
        return 0;  // Continue streaming
    }
    
    void ProcessAudioFrame(const float* samples, size_t sample_count) {
        // Calculate level
        current_level_ = CalculateLevel(samples, sample_count);
        
        // Pass to callback
        if (callback_) {
            callback_(samples, sample_count);
        }
    }
    
    float CalculateLevel(const float* samples, size_t sample_count) {
        float sum_squares = 0.0f;
        for (size_t i = 0; i < sample_count; ++i) {
            sum_squares += samples[i] * samples[i];
        }
        
        float rms = std::sqrt(sum_squares / sample_count);
        float db = 20.0f * std::log10(std::max(rms, 0.00001f));
        
        return std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
    }
    
    std::unique_ptr<RtAudio> audio_;
    AudioCallback callback_;
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    std::atomic<bool> is_recording_;
    std::atomic<float> current_level_;
};
```

### Step 4: Update AudioOutput Class (45 minutes)

**New RtAudio implementation:**

```cpp
class AudioOutput {
public:
    AudioOutput(int device_id, int sample_rate = 16000, int channels = 1)
        : device_id_(device_id)
        , sample_rate_(sample_rate)
        , channels_(channels)
        , is_playing_(false)
        , volume_(1.0f)
        , audio_queue_(16384) {  // Ring buffer
        
        audio_ = std::make_unique<RtAudio>();
    }
    
    bool Initialize() {
        RtAudio::StreamParameters params;
        params.deviceId = device_id_;
        params.nChannels = channels_;
        params.firstChannel = 0;
        
        unsigned int buffer_frames = 256;
        
        try {
            audio_->openStream(
                &params,   // Output parameters
                nullptr,   // No input
                RTAUDIO_FLOAT32,
                sample_rate_,
                &buffer_frames,
                &AudioOutput::RtAudioCallback,
                this
            );
            
            LOG_INFO("Audio output initialized");
            return true;
        }
        catch (RtAudioError& e) {
            LOG_ERROR("Failed to initialize audio output: " + std::string(e.getMessage()));
            return false;
        }
    }
    
    void Shutdown() {
        Stop();
    }
    
    bool QueueAudio(const float* samples, size_t sample_count) {
        for (size_t i = 0; i < sample_count; ++i) {
            if (!audio_queue_.try_enqueue(samples[i])) {
                LOG_WARNING("Audio queue full, dropping samples");
                return false;
            }
        }
        return true;
    }
    
    bool QueueAudio(const std::vector<float>& samples) {
        return QueueAudio(samples.data(), samples.size());
    }
    
    void Play() {
        if (is_playing_) return;
        
        try {
            audio_->startStream();
            is_playing_ = true;
            LOG_DEBUG("Audio output started");
        }
        catch (RtAudioError& e) {
            LOG_ERROR("Failed to start audio output: " + std::string(e.getMessage()));
        }
    }
    
    void Stop() {
        if (!is_playing_) return;
        
        try {
            if (audio_->isStreamRunning()) {
                audio_->stopStream();
            }
            ClearQueue();
            is_playing_ = false;
            LOG_DEBUG("Audio output stopped");
        }
        catch (RtAudioError& e) {
            LOG_ERROR("Error stopping audio output: " + std::string(e.getMessage()));
        }
    }
    
    void ClearQueue() {
        float dummy;
        while (audio_queue_.try_dequeue(dummy)) {}
    }
    
    bool IsPlaying() const { return is_playing_; }
    
    void SetVolume(float volume) {
        volume_ = std::clamp(volume, 0.0f, 1.0f);
    }
    
    float GetVolume() const { return volume_; }
    
private:
    static int RtAudioCallback(void* output_buffer,
                              void* input_buffer,
                              unsigned int n_frames,
                              double stream_time,
                              RtAudioStreamStatus status,
                              void* user_data) {
        auto* audio_output = static_cast<AudioOutput*>(user_data);
        float* output = static_cast<float*>(output_buffer);
        
        size_t frames_filled = audio_output->FillOutputBuffer(output, n_frames);
        
        // Pad with silence if needed
        if (frames_filled < n_frames) {
            std::memset(output + frames_filled, 0, 
                       (n_frames - frames_filled) * sizeof(float));
        }
        
        return 0;
    }
    
    size_t FillOutputBuffer(float* output, size_t frame_count) {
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
    
    std::unique_ptr<RtAudio> audio_;
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    std::atomic<bool> is_playing_;
    std::atomic<float> volume_;
    
    moodycamel::ReaderWriterQueue<float> audio_queue_;
};
```

### Step 5: Update AudioManager (15 minutes)

**Only minor changes needed:**

```cpp
bool AudioManager::Initialize() {
    LOG_INFO("Initializing audio subsystem (RtAudio)...");
    
    // Device manager now uses RtAudio internally
    device_manager_ = std::make_unique<AudioDeviceManager>();
    if (!device_manager_->Initialize()) {
        LOG_ERROR("Failed to initialize audio device manager");
        return false;
    }
    
    // Rest is the same...
    int input_device = config_.Get<int>("audio.input_device", -1);
    int output_device = config_.Get<int>("audio.output_device", -1);
    
    if (input_device == -1) {
        input_device = device_manager_->GetDefaultInputDevice().id;
    }
    if (output_device == -1) {
        output_device = device_manager_->GetDefaultOutputDevice().id;
    }
    
    audio_input_ = std::make_unique<AudioInput>(input_device, 16000, 1);
    audio_output_ = std::make_unique<AudioOutput>(output_device, 16000, 1);
    
    if (!audio_output_->Initialize()) {
        LOG_ERROR("Failed to initialize audio output");
        return false;
    }
    
    LOG_INFO("Audio subsystem initialized successfully (RtAudio)");
    return true;
}
```

### Step 6: Error Handling Differences

**PortAudio used error codes:**
```cpp
PaError err = Pa_OpenStream(...);
if (err != paNoError) {
    LOG_ERROR(Pa_GetErrorText(err));
}
```

**RtAudio uses exceptions:**
```cpp
try {
    audio_->openStream(...);
}
catch (RtAudioError& e) {
    LOG_ERROR(e.getMessage());
}
```

**Wrap RtAudio in try-catch blocks throughout!**

### Step 7: Update Tests (30 minutes)

**Test device enumeration:**
```cpp
TEST(AudioInput, DeviceEnumeration) {
    AudioDeviceManager mgr;
    ASSERT_TRUE(mgr.Initialize());
    
    auto input_devices = mgr.GetInputDevices();
    EXPECT_GT(input_devices.size(), 0);
    
    auto default_device = mgr.GetDefaultInputDevice();
    EXPECT_FALSE(default_device.name.empty());
}
```

**Test recording:**
```cpp
TEST(AudioInput, BasicRecording) {
    AudioDeviceManager mgr;
    mgr.Initialize();
    
    auto default_device = mgr.GetDefaultInputDevice();
    AudioInput input(default_device.id, 16000, 1);
    
    std::vector<float> captured_audio;
    
    bool started = input.Start([&](const float* samples, size_t count) {
        captured_audio.insert(captured_audio.end(), samples, samples + count);
    });
    
    ASSERT_TRUE(started);
    EXPECT_TRUE(input.IsRecording());
    
    // Record for 1 second
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    input.Stop();
    
    // Should have captured approximately 16000 samples
    EXPECT_GT(captured_audio.size(), 10000);
    EXPECT_LT(captured_audio.size(), 20000);
}
```

## Complete Migration Checklist

### Phase 1: Dependency Setup (30 minutes)
- [ ] Update cmake/dependencies.cmake
- [ ] Remove PortAudio FetchContent
- [ ] Add RtAudio FetchContent
- [ ] Update target_link_libraries
- [ ] Test CMake configuration: `cmake -B build`

### Phase 2: Code Migration (2-3 hours)
- [ ] Update AudioDeviceManager.h
- [ ] Update AudioDeviceManager.cpp
- [ ] Update AudioInput.h
- [ ] Update AudioInput.cpp
- [ ] Update AudioOutput.h
- [ ] Update AudioOutput.cpp
- [ ] Update AudioManager.cpp
- [ ] Add try-catch blocks for RtAudioError

### Phase 3: Testing (1 hour)
- [ ] Build project: `cmake --build build`
- [ ] Run audio device enumeration test
- [ ] Run audio capture test
- [ ] Run audio playback test
- [ ] Test PTT integration
- [ ] Test in actual application

### Phase 4: Documentation (30 minutes)
- [ ] Update subsystem_03_audio.md
- [ ] Update dependency_management_strategy.md
- [ ] Update README with RtAudio info
- [ ] Remove PortAudio references

## Key Differences Summary

| Aspect | PortAudio | RtAudio |
|--------|-----------|---------|
| Include | `#include "portaudio.h"` | `#include <RtAudio.h>` |
| Initialization | `Pa_Initialize()` | `RtAudio audio` (constructor) |
| Device Info | `Pa_GetDeviceInfo(id)` | `audio.getDeviceInfo(id)` |
| Open Stream | `Pa_OpenStream(...)` | `audio.openStream(...)` |
| Start | `Pa_StartStream(stream)` | `audio.startStream()` |
| Stop | `Pa_StopStream(stream)` | `audio.stopStream()` |
| Error Handling | Return codes | Exceptions |
| Callback Signature | 6 parameters | 6 parameters (similar) |
| Sample Format | `paFloat32` | `RTAUDIO_FLOAT32` |

## Alternative: miniaudio (If You Want Header-Only)

**Even simpler option:**

```cmake
# Just download single header
file(DOWNLOAD 
    "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
    "${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.h"
)

target_include_directories(jester PRIVATE ${CMAKE_SOURCE_DIR}/external/miniaudio)
```

**Usage:**
```cpp
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

ma_device device;
ma_device_config config = ma_device_config_init(ma_device_type_capture);
config.capture.format = ma_format_f32;
config.capture.channels = 1;
config.sampleRate = 16000;
config.dataCallback = audio_callback;

ma_device_init(NULL, &config, &device);
ma_device_start(&device);
```

**Pros:** Zero dependencies, single header  
**Cons:** Different API (more C-like), less familiar

## Recommendation

**Go with RtAudio:**
1. Modern C++ API
2. Excellent CMake support (will "just work")
3. Similar enough to PortAudio that migration is straightforward
4. Better maintained
5. Cleaner error handling

**Total migration time: 4-6 hours including testing**

## If You Want to Stick with PortAudio

**Quick fix for CMake issues:**

```cmake
# Instead of building from source, use pre-built
if(WIN32)
    # Use vcpkg
    find_package(portaudio CONFIG REQUIRED)
    target_link_libraries(jester PRIVATE portaudio)
else()
    # Use system package
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)
    
    target_include_directories(jester PRIVATE ${PORTAUDIO_INCLUDE_DIRS})
    target_link_libraries(jester PRIVATE ${PORTAUDIO_LIBRARIES})
endif()
```

But honestly, **switching to RtAudio is cleaner and will save headaches long-term.**

