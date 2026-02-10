#include "audio/audio_output.h"
#include <iostream>
#include <cstring>
#include <algorithm>

namespace jester {

AudioOutput::AudioOutput(int device_id, int sample_rate, int channels)
    : device_id_(device_id)
    , sample_rate_(sample_rate)
    , channels_(channels)
    , is_playing_(false)
    , volume_(1.0f)
    , initialized_(false) {
    
    std::memset(&device_, 0, sizeof(device_));
}

AudioOutput::~AudioOutput() {
    Shutdown();
}

void AudioOutput::DataCallback(ma_device* device, void* output, const void* input, ma_uint32 frame_count) {
    (void)input;  // Unused for playback
    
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
    if (initialized_) {
        return true;
    }
    
    // Configure device for playback
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = channels_;
    config.sampleRate = sample_rate_;
    config.dataCallback = &AudioOutput::DataCallback;
    config.pUserData = this;
    
    // Initialize device
    if (ma_device_init(NULL, &config, &device_) != MA_SUCCESS) {
        std::cerr << "[AudioOutput] Failed to initialize audio output device\n";
        return false;
    }
    
    initialized_ = true;
    std::cout << "[AudioOutput] Initialized (sample rate: " 
              << sample_rate_ << " Hz)\n";
    
    return true;
}

void AudioOutput::Shutdown() {
    if (!initialized_) {
        return;
    }
    
    Stop();
    initialized_ = false;
}

bool AudioOutput::QueueAudio(const std::vector<float>& samples) {
    return QueueAudio(samples.data(), samples.size());
}

bool AudioOutput::QueueAudio(const float* samples, size_t sample_count) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    for (size_t i = 0; i < sample_count; ++i) {
        audio_queue_.push(samples[i]);
    }
    
    return true;
}

void AudioOutput::Play() {
    if (is_playing_ || !initialized_) {
        return;
    }
    
    if (ma_device_start(&device_) != MA_SUCCESS) {
        std::cerr << "[AudioOutput] Failed to start audio output device\n";
        return;
    }
    
    is_playing_ = true;
    std::cout << "[AudioOutput] Playback started\n";
}

void AudioOutput::Pause() {
    if (!is_playing_ || !initialized_) {
        return;
    }
    
    ma_device_stop(&device_);
    is_playing_ = false;
    std::cout << "[AudioOutput] Playback paused\n";
}

void AudioOutput::Stop() {
    if (!initialized_) {
        return;
    }
    
    if (is_playing_) {
        ma_device_uninit(&device_);
        is_playing_ = false;
    }
    
    ClearQueue();
    
    std::cout << "[AudioOutput] Playback stopped\n";
}

void AudioOutput::ClearQueue() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    while (!audio_queue_.empty()) {
        audio_queue_.pop();
    }
}

size_t AudioOutput::GetQueuedSampleCount() const {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    return audio_queue_.size();
}

void AudioOutput::SetVolume(float volume) {
    volume_ = std::clamp(volume, 0.0f, 1.0f);
}

bool AudioOutput::SetDevice(int device_id) {
    device_id_ = device_id;
    return false;
}

size_t AudioOutput::FillOutputBuffer(float* output, size_t frame_count) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    
    size_t frames_filled = 0;
    float volume = volume_.load();
    
    for (size_t i = 0; i < frame_count; ++i) {
        if (!audio_queue_.empty()) {
            float sample = audio_queue_.front();
            audio_queue_.pop();
            output[i] = sample * volume;
            frames_filled++;
        } else {
            break;
        }
    }
    
    return frames_filled;
}

} // namespace jester
