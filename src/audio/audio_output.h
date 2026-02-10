#pragma once

#include "miniaudio.h"
#include <vector>
#include <atomic>
#include <mutex>
#include <queue>

namespace jester {

class AudioOutput {
public:
    AudioOutput(int device_id, int sample_rate = 16000, int channels = 1);
    ~AudioOutput();

    // Prevent copying
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Initialization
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

    bool IsPlaying() const { return is_playing_; }
    size_t GetQueuedSampleCount() const;

    // Volume control
    void SetVolume(float volume);  // 0.0 - 1.0
    float GetVolume() const { return volume_; }

    // Device control
    bool SetDevice(int device_id);
    int GetCurrentDevice() const { return device_id_; }

private:
    static void DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count);

    size_t FillOutputBuffer(float* output, size_t frame_count);

    int device_id_;
    int sample_rate_;
    int channels_;

    ma_device device_;  // Value type, not pointer!

    // Simple queue for audio samples
    std::queue<float> audio_queue_;
    mutable std::mutex queue_mutex_;

    std::atomic<bool> is_playing_;
    std::atomic<float> volume_;
    bool initialized_;
};

} // namespace jester
