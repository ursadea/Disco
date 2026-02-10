#pragma once

#include "audio/audio_device_manager.h"
#include "audio/audio_input.h"
#include "audio/audio_output.h"
#include "core/config_manager.h"
#include <memory>

namespace jester {

class AudioManager {
public:
    explicit AudioManager(ConfigManager& config);
    ~AudioManager();
    
    // Prevent copying
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;
    
    // Initialization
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
    bool PlayAudio(const float* samples, size_t sample_count);
    void StopPlayback();
    bool IsPlaying() const;
    void SetOutputVolume(float volume);
    float GetOutputVolume() const;
    
    // Audio properties
    int GetSampleRate() const { return sample_rate_; }
    int GetChannels() const { return channels_; }
    
private:
    ConfigManager& config_;
    
    std::unique_ptr<AudioDeviceManager> device_manager_;
    std::unique_ptr<AudioInput> audio_input_;
    std::unique_ptr<AudioOutput> audio_output_;
    
    int sample_rate_;
    int channels_;
};

} // namespace jester
