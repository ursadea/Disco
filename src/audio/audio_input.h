#pragma once

#include "miniaudio.h"
#include <functional>
#include <atomic>
#include <vector>

namespace jester {

class AudioInput {
public:
    using AudioCallback = std::function<void(const float* samples, size_t sample_count)>;

    AudioInput(int device_id, int sample_rate = 16000, int channels = 1);
    ~AudioInput();

    // Prevent copying
    AudioInput(const AudioInput&) = delete;
    AudioInput& operator=(const AudioInput&) = delete;

    // Recording control
    bool Start(AudioCallback callback);
    void Stop();
    bool IsRecording() const { return is_recording_; }

    // Audio level monitoring
    float GetCurrentLevel() const { return current_level_; }

    // Device control
    bool SetDevice(int device_id);
    int GetCurrentDevice() const { return device_id_; }

    // Audio properties
    int GetSampleRate() const { return sample_rate_; }
    int GetChannels() const { return channels_; }

private:
    static void DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count);

    void ProcessAudioFrame(const float* samples, size_t sample_count);
    float CalculateLevel(const float* samples, size_t sample_count);

    int device_id_;
    int sample_rate_;
    int channels_;

    ma_device device_;  // Value type, not pointer!
    AudioCallback callback_;

    std::atomic<bool> is_recording_;
    std::atomic<float> current_level_;
};

} // namespace jester
