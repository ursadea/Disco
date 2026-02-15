# Subsystem 03: Audio Subsystem

## Overview

The Audio Subsystem handles raw audio input and output—microphone capture and speaker playback. It knows nothing about speech recognition or synthesis; it just moves PCM audio data reliably and efficiently.

## Responsibilities

1. **Audio Input**
   - Enumerate available microphone devices
   - Capture raw PCM audio from selected device
   - Buffer audio frames for ASR processing
   - Handle device hotplug/disconnect

2. **Audio Output**
   - Enumerate available speaker/headphone devices
   - Play synthesized speech audio
   - Queue multiple audio clips
   - Support interruption (stop current playback)

3. **Audio Format Management**
   - Consistent sample rate (16kHz for ASR compatibility)
   - Mono/stereo conversion as needed
   - Buffer size optimization for latency

## Key Components

### 1. Audio Device Enumeration

**Purpose:** Let users choose their input/output devices

**Interface:**
```cpp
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
    bool Initialize();
    
    std::vector<AudioDevice> GetInputDevices() const;
    std::vector<AudioDevice> GetOutputDevices() const;
    
    AudioDevice GetDefaultInputDevice() const;
    AudioDevice GetDefaultOutputDevice() const;
    
    bool IsDeviceAvailable(int device_id) const;
    
private:
    std::vector<AudioDevice> input_devices_;
    std::vector<AudioDevice> output_devices_;
};
```

**Implementation (PortAudio):**
```cpp
bool AudioDeviceManager::Initialize() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        LOG_ERROR("PortAudio initialization failed: " + std::string(Pa_GetErrorText(err)));
        return false;
    }
    
    // Enumerate devices
    int num_devices = Pa_GetDeviceCount();
    if (num_devices < 0) {
        LOG_ERROR("Failed to get device count");
        return false;
    }
    
    for (int i = 0; i < num_devices; ++i) {
        const PaDeviceInfo* device_info = Pa_GetDeviceInfo(i);
        if (!device_info) continue;
        
        AudioDevice device;
        device.id = i;
        device.name = device_info->name;
        device.max_input_channels = device_info->maxInputChannels;
        device.max_output_channels = device_info->maxOutputChannels;
        device.default_sample_rate = device_info->defaultSampleRate;
        device.is_default_input = (i == Pa_GetDefaultInputDevice());
        device.is_default_output = (i == Pa_GetDefaultOutputDevice());
        
        if (device.max_input_channels > 0) {
            input_devices_.push_back(device);
        }
        if (device.max_output_channels > 0) {
            output_devices_.push_back(device);
        }
    }
    
    LOG_INFO("Found " + std::to_string(input_devices_.size()) + " input devices, " +
             std::to_string(output_devices_.size()) + " output devices");
    
    return true;
}
```

### 2. Audio Input (Capture)

**Purpose:** Capture microphone audio continuously

**Interface:**
```cpp
class AudioInput {
public:
    using AudioCallback = std::function<void(const float* samples, size_t sample_count)>;
    
    AudioInput(int device_id, int sample_rate = 16000, int channels = 1);
    ~AudioInput();
    
    bool Start(AudioCallback callback);
    void Stop();
    bool IsRecording() const;
    
    // Get current audio level (for UI visualization)
    float GetCurrentLevel() const;
    
    // Device control
    bool SetDevice(int device_id);
    int GetCurrentDevice() const;
    
private:
    static int PortAudioCallback(const void* input_buffer,
                                void* output_buffer,
                                unsigned long frames_per_buffer,
                                const PaStreamCallbackTimeInfo* time_info,
                                PaStreamCallbackFlags status_flags,
                                void* user_data);
    
    void ProcessAudioFrame(const float* samples, size_t sample_count);
    float CalculateLevel(const float* samples, size_t sample_count);
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    PaStream* stream_;
    AudioCallback callback_;
    
    std::atomic<bool> is_recording_;
    std::atomic<float> current_level_;
};
```

**Implementation:**
```cpp
bool AudioInput::Start(AudioCallback callback) {
    if (is_recording_) {
        LOG_WARNING("Already recording");
        return false;
    }
    
    callback_ = callback;
    
    // Configure input parameters
    PaStreamParameters input_params;
    input_params.device = device_id_;
    input_params.channelCount = channels_;
    input_params.sampleFormat = paFloat32;
    input_params.suggestedLatency = Pa_GetDeviceInfo(device_id_)->defaultLowInputLatency;
    input_params.hostApiSpecificStreamInfo = nullptr;
    
    // Open stream
    PaError err = Pa_OpenStream(
        &stream_,
        &input_params,
        nullptr,  // No output
        sample_rate_,
        256,  // Frames per buffer (16ms at 16kHz)
        paClipOff,
        &AudioInput::PortAudioCallback,
        this
    );
    
    if (err != paNoError) {
        LOG_ERROR("Failed to open audio input stream: " + std::string(Pa_GetErrorText(err)));
        return false;
    }
    
    // Start stream
    err = Pa_StartStream(stream_);
    if (err != paNoError) {
        LOG_ERROR("Failed to start audio input stream: " + std::string(Pa_GetErrorText(err)));
        Pa_CloseStream(stream_);
        return false;
    }
    
    is_recording_ = true;
    LOG_INFO("Audio input started (device: " + std::to_string(device_id_) + 
             ", sample rate: " + std::to_string(sample_rate_) + " Hz)");
    
    return true;
}

int AudioInput::PortAudioCallback(const void* input_buffer,
                                 void* output_buffer,
                                 unsigned long frames_per_buffer,
                                 const PaStreamCallbackTimeInfo* time_info,
                                 PaStreamCallbackFlags status_flags,
                                 void* user_data) {
    auto* audio_input = static_cast<AudioInput*>(user_data);
    const float* samples = static_cast<const float*>(input_buffer);
    
    if (samples && audio_input->callback_) {
        audio_input->ProcessAudioFrame(samples, frames_per_buffer);
    }
    
    return paContinue;
}

void AudioInput::ProcessAudioFrame(const float* samples, size_t sample_count) {
    // Calculate audio level for visualization
    current_level_ = CalculateLevel(samples, sample_count);
    
    // Pass to callback (ASR processing)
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
    
    // Convert to dB (for UI display)
    float db = 20.0f * std::log10(std::max(rms, 0.00001f));
    
    // Normalize to 0-1 range (assuming -60dB to 0dB range)
    return std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
}

void AudioInput::Stop() {
    if (!is_recording_) return;
    
    Pa_StopStream(stream_);
    Pa_CloseStream(stream_);
    stream_ = nullptr;
    
    is_recording_ = false;
    LOG_INFO("Audio input stopped");
}
```

### 3. Audio Output (Playback)

**Purpose:** Play synthesized speech and sound effects

**Interface:**
```cpp
class AudioOutput {
public:
    AudioOutput(int device_id, int sample_rate = 16000, int channels = 1);
    ~AudioOutput();
    
    bool Initialize();
    void Shutdown();
    
    // Queue audio for playback
    bool QueueAudio(const std::vector<float>& samples);
    bool QueueAudio(const float* samples, size_t sample_count);
    
    // Playback control
    void Play();
    void Pause();
    void Stop();  // Clear queue and stop
    void ClearQueue();
    
    bool IsPlaying() const;
    size_t GetQueuedSampleCount() const;
    
    // Volume control
    void SetVolume(float volume);  // 0.0 - 1.0
    float GetVolume() const;
    
private:
    static int PortAudioCallback(const void* input_buffer,
                                void* output_buffer,
                                unsigned long frames_per_buffer,
                                const PaStreamCallbackTimeInfo* time_info,
                                PaStreamCallbackFlags status_flags,
                                void* user_data);
    
    size_t FillOutputBuffer(float* output, size_t frame_count);
    
    int device_id_;
    int sample_rate_;
    int channels_;
    
    PaStream* stream_;
    
    // Ring buffer for audio samples
    moodycamel::ReaderWriterQueue<float> audio_queue_;
    
    std::atomic<bool> is_playing_;
    std::atomic<float> volume_;
};
```

**Implementation:**
```cpp
bool AudioOutput::Initialize() {
    // Configure output parameters
    PaStreamParameters output_params;
    output_params.device = device_id_;
    output_params.channelCount = channels_;
    output_params.sampleFormat = paFloat32;
    output_params.suggestedLatency = Pa_GetDeviceInfo(device_id_)->defaultLowOutputLatency;
    output_params.hostApiSpecificStreamInfo = nullptr;
    
    // Open stream
    PaError err = Pa_OpenStream(
        &stream_,
        nullptr,  // No input
        &output_params,
        sample_rate_,
        256,  // Frames per buffer
        paClipOff,
        &AudioOutput::PortAudioCallback,
        this
    );
    
    if (err != paNoError) {
        LOG_ERROR("Failed to open audio output stream: " + std::string(Pa_GetErrorText(err)));
        return false;
    }
    
    LOG_INFO("Audio output initialized (device: " + std::to_string(device_id_) + ")");
    return true;
}

bool AudioOutput::QueueAudio(const float* samples, size_t sample_count) {
    // Enqueue samples to ring buffer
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
    
    PaError err = Pa_StartStream(stream_);
    if (err == paNoError) {
        is_playing_ = true;
        LOG_DEBUG("Audio output started");
    } else {
        LOG_ERROR("Failed to start output stream: " + std::string(Pa_GetErrorText(err)));
    }
}

void AudioOutput::Stop() {
    if (!is_playing_) return;
    
    Pa_StopStream(stream_);
    ClearQueue();
    is_playing_ = false;
    LOG_DEBUG("Audio output stopped");
}

int AudioOutput::PortAudioCallback(const void* input_buffer,
                                  void* output_buffer,
                                  unsigned long frames_per_buffer,
                                  const PaStreamCallbackTimeInfo* time_info,
                                  PaStreamCallbackFlags status_flags,
                                  void* user_data) {
    auto* audio_output = static_cast<AudioOutput*>(user_data);
    float* output = static_cast<float*>(output_buffer);
    
    size_t frames_filled = audio_output->FillOutputBuffer(output, frames_per_buffer);
    
    // If we didn't fill the buffer, pad with silence
    if (frames_filled < frames_per_buffer) {
        std::memset(output + frames_filled, 0, 
                   (frames_per_buffer - frames_filled) * sizeof(float));
    }
    
    return paContinue;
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
            // Queue empty, no more samples
            break;
        }
    }
    
    return frames_filled;
}

void AudioOutput::SetVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}
```

### 4. Push-to-Talk (PTT) Support

**Purpose:** Only capture audio when button is pressed

**Interface:**
```cpp
class PushToTalkController {
public:
    PushToTalkController(AudioInput& audio_input);
    
    void SetPTTKey(int virtual_key_code);  // Windows VK_* codes
    void Enable();
    void Disable();
    bool IsEnabled() const;
    
    bool IsPTTActive() const;
    
private:
    void MonitorKeyState();
    
    AudioInput& audio_input_;
    int ptt_key_;
    std::atomic<bool> enabled_;
    std::atomic<bool> ptt_active_;
    std::thread monitor_thread_;
    std::atomic<bool> running_;
};
```

**Implementation (Windows):**
```cpp
void PushToTalkController::MonitorKeyState() {
    while (running_) {
        if (enabled_) {
            // Check if PTT key is pressed
            bool key_down = (GetAsyncKeyState(ptt_key_) & 0x8000) != 0;
            
            if (key_down && !ptt_active_) {
                // Key pressed - start recording
                ptt_active_ = true;
                LOG_DEBUG("PTT activated");
                
                // Publish event
                Event evt;
                evt.type = EventType::PTT_ACTIVATED;
                event_bus_.Publish(evt);
            }
            else if (!key_down && ptt_active_) {
                // Key released - stop recording
                ptt_active_ = false;
                LOG_DEBUG("PTT deactivated");
                
                Event evt;
                evt.type = EventType::PTT_DEACTIVATED;
                event_bus_.Publish(evt);
            }
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}
```

### 5. Audio Manager (High-Level Coordinator)

**Purpose:** Coordinate input/output, handle configuration

**Interface:**
```cpp
class AudioManager {
public:
    AudioManager(ConfigManager& config, EventBus& event_bus);
    ~AudioManager();
    
    bool Initialize();
    void Shutdown();
    
    // Device management
    std::vector<AudioDevice> GetInputDevices() const;
    std::vector<AudioDevice> GetOutputDevices() const;
    bool SetInputDevice(int device_id);
    bool SetOutputDevice(int device_id);
    
    // Input control
    bool StartCapture(AudioInput::AudioCallback callback);
    void StopCapture();
    bool IsCapturing() const;
    float GetInputLevel() const;
    
    // Output control
    bool PlayAudio(const std::vector<float>& samples);
    void StopPlayback();
    bool IsPlaying() const;
    void SetOutputVolume(float volume);
    
    // PTT
    void EnablePTT(int key_code);
    void DisablePTT();
    
private:
    ConfigManager& config_;
    EventBus& event_bus_;
    
    std::unique_ptr<AudioDeviceManager> device_manager_;
    std::unique_ptr<AudioInput> audio_input_;
    std::unique_ptr<AudioOutput> audio_output_;
    std::unique_ptr<PushToTalkController> ptt_controller_;
};
```

**Initialization:**
```cpp
bool AudioManager::Initialize() {
    LOG_INFO("Initializing audio subsystem...");
    
    // Initialize PortAudio
    device_manager_ = std::make_unique<AudioDeviceManager>();
    if (!device_manager_->Initialize()) {
        LOG_ERROR("Failed to initialize audio device manager");
        return false;
    }
    
    // Get device IDs from config
    int input_device = config_.Get<int>("audio.input_device", -1);  // -1 = default
    int output_device = config_.Get<int>("audio.output_device", -1);
    int sample_rate = config_.Get<int>("audio.sample_rate", 16000);
    
    if (input_device == -1) {
        input_device = device_manager_->GetDefaultInputDevice().id;
    }
    if (output_device == -1) {
        output_device = device_manager_->GetDefaultOutputDevice().id;
    }
    
    // Create input/output
    audio_input_ = std::make_unique<AudioInput>(input_device, sample_rate, 1);
    audio_output_ = std::make_unique<AudioOutput>(output_device, sample_rate, 1);
    
    if (!audio_output_->Initialize()) {
        LOG_ERROR("Failed to initialize audio output");
        return false;
    }
    
    // Set output volume from config
    float volume = config_.Get<float>("audio.output_volume", 1.0f);
    audio_output_->SetVolume(volume);
    
    // PTT setup
    std::string activation_mode = config_.Get<std::string>("asr.activation_mode", "ptt");
    if (activation_mode == "ptt") {
        int ptt_key = config_.Get<int>("audio.ptt_key", VK_SPACE);  // Default: spacebar
        ptt_controller_ = std::make_unique<PushToTalkController>(*audio_input_);
        ptt_controller_->SetPTTKey(ptt_key);
        ptt_controller_->Enable();
    }
    
    LOG_INFO("Audio subsystem initialized successfully");
    return true;
}
```

## Audio Buffering Strategy

### For ASR Input

ASR engines typically need ~1-3 seconds of audio to process. Buffer audio until:
1. PTT is released
2. Silence is detected (VAD - Voice Activity Detection)
3. Maximum buffer size reached

**Audio Buffer:**
```cpp
class AudioBuffer {
public:
    void PushSamples(const float* samples, size_t count);
    std::vector<float> GetAndClear();
    void Clear();
    size_t GetSampleCount() const;
    float GetDuration() const;  // In seconds
    
private:
    std::vector<float> buffer_;
    int sample_rate_;
    std::mutex mutex_;
};
```

### For TTS Output

TTS generates audio in chunks. Queue them for seamless playback:

```cpp
// TTS generates audio chunk
std::vector<float> tts_chunk = tts_engine_.Synthesize("Roger, gear down");

// Queue for playback
audio_manager_.PlayAudio(tts_chunk);

// AudioOutput will stream it out
```

## Voice Activity Detection (VAD)

For continuous listening mode (alternative to PTT):

**Simple Energy-Based VAD:**
```cpp
class SimpleVAD {
public:
    SimpleVAD(float threshold = 0.02f, int sample_rate = 16000);
    
    bool ProcessFrame(const float* samples, size_t count);
    bool IsSpeechActive() const;
    
private:
    float CalculateEnergy(const float* samples, size_t count);
    
    float threshold_;
    int sample_rate_;
    
    // State
    bool is_active_;
    int frames_above_threshold_;
    int frames_below_threshold_;
};

bool SimpleVAD::ProcessFrame(const float* samples, size_t count) {
    float energy = CalculateEnergy(samples, count);
    
    if (energy > threshold_) {
        frames_above_threshold_++;
        frames_below_threshold_ = 0;
        
        // 5 consecutive frames above = speech started
        if (frames_above_threshold_ >= 5 && !is_active_) {
            is_active_ = true;
            LOG_DEBUG("Speech detected");
        }
    } else {
        frames_below_threshold_++;
        frames_above_threshold_ = 0;
        
        // 20 consecutive frames below = speech ended
        if (frames_below_threshold_ >= 20 && is_active_) {
            is_active_ = false;
            LOG_DEBUG("Speech ended");
        }
    }
    
    return is_active_;
}
```

## Testing Without Hardware

**Mock Audio Input:**
```cpp
class MockAudioInput : public AudioInput {
public:
    bool Start(AudioCallback callback) override {
        // Simulate audio from file
        std::vector<float> test_audio = LoadWavFile("test_audio/test_command.wav");
        
        // Feed to callback in chunks
        const size_t chunk_size = 256;
        for (size_t i = 0; i < test_audio.size(); i += chunk_size) {
            size_t remaining = std::min(chunk_size, test_audio.size() - i);
            callback(test_audio.data() + i, remaining);
            std::this_thread::sleep_for(std::chrono::milliseconds(16));  // Simulate real-time
        }
        
        return true;
    }
};
```

## Implementation Steps

### Step 1: PortAudio Integration (1 day)
- Add PortAudio dependency to CMake
- Create AudioDeviceManager
- Test device enumeration

### Step 2: Audio Input (2 days)
- Implement AudioInput class
- Audio capture callback
- Level calculation
- Test with microphone, visualize levels

### Step 3: Audio Output (2 days)
- Implement AudioOutput class
- Ring buffer for samples
- Playback callback
- Test with WAV file playback

### Step 4: Audio Manager (1 day)
- High-level coordinator
- Configuration integration
- Device switching

### Step 5: PTT Support (1 day)
- Keyboard monitoring
- Event publishing
- Integration with audio input

### Step 6: VAD (Optional, 1 day)
- Simple energy-based VAD
- Integration for continuous listening

### Step 7: Testing (1 day)
- Unit tests with mocks
- Integration test: record → playback
- Real hardware testing

## Dependencies

### Required Libraries
- **PortAudio** - Cross-platform audio I/O
- **moodycamel::ReaderWriterQueue** - Lock-free ring buffer (header-only)

### Platform-Specific
- **Windows:** `windows.h` for PTT key monitoring
- **Linux:** X11 or Wayland for key monitoring (future)

## Testing Strategy

### Unit Tests
```cpp
TEST(AudioInput, DeviceEnumeration) {
    AudioDeviceManager mgr;
    ASSERT_TRUE(mgr.Initialize());
    
    auto input_devices = mgr.GetInputDevices();
    EXPECT_GT(input_devices.size(), 0);
}

TEST(AudioOutput, QueueAndPlay) {
    AudioOutput output(/* default device */, 16000, 1);
    ASSERT_TRUE(output.Initialize());
    
    std::vector<float> test_samples(16000, 0.5f);  // 1 second of audio
    EXPECT_TRUE(output.QueueAudio(test_samples));
    
    output.Play();
    EXPECT_TRUE(output.IsPlaying());
}
```

### Integration Tests
```cpp
TEST(AudioManager, CaptureAndPlayback) {
    AudioManager mgr(config, event_bus);
    ASSERT_TRUE(mgr.Initialize());
    
    std::vector<float> captured_audio;
    
    // Capture 1 second
    mgr.StartCapture([&](const float* samples, size_t count) {
        captured_audio.insert(captured_audio.end(), samples, samples + count);
    });
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    mgr.StopCapture();
    
    EXPECT_GT(captured_audio.size(), 0);
    
    // Play back
    mgr.PlayAudio(captured_audio);
    
    // Wait for playback
    while (mgr.IsPlaying()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}
```

## Deliverables

1. ✅ AudioDeviceManager - Device enumeration
2. ✅ AudioInput - Microphone capture
3. ✅ AudioOutput - Speaker playback
4. ✅ AudioManager - High-level coordinator
5. ✅ PushToTalkController - PTT support
6. ✅ SimpleVAD - Voice activity detection
7. ✅ Audio buffer management
8. ✅ Unit and integration tests
9. ✅ Mock implementations for testing

## Success Criteria

- Can enumerate audio devices
- Can capture microphone audio reliably
- Can play audio through speakers
- PTT activation/deactivation works
- Audio level visualization works
- <50ms audio latency
- No audio glitches or dropouts
- All tests pass

## Known Issues & Mitigations

### Issue: Audio Buffer Underruns
**Symptom:** Clicking/popping during playback  
**Mitigation:** Increase buffer size, use lock-free queues

### Issue: Device Hotplug
**Symptom:** Crash when device disconnected  
**Mitigation:** Monitor device availability, graceful fallback to default

### Issue: PTT Key Conflicts
**Symptom:** PTT key triggers other actions in DCS  
**Mitigation:** Allow user to configure key, suggest unused keys

## Next Steps

After Audio subsystem is complete:
1. Integrate with ASR subsystem (audio → ASR)
2. Integrate with TTS subsystem (TTS → audio)
3. Add audio visualization to UI
4. Performance testing and optimization

---

**Estimated Time:** 7-9 days  
**Priority:** Critical (enables voice pipeline)
