#include "audio/audio_input.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace jester {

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
    (void)output;  // Unused for capture

    auto* audio_input = static_cast<AudioInput*>(device->pUserData);

    if (input && audio_input->callback_) {
        const float* samples = static_cast<const float*>(input);
        audio_input->ProcessAudioFrame(samples, frame_count);
    }
}

bool AudioInput::Start(AudioCallback callback) {
    if (is_recording_) {
        std::cerr << "[AudioInput] Already recording\n";
        return false;
    }

    callback_ = callback;

    // Configure device for capture
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    config.capture.format = ma_format_f32;
    config.capture.channels = channels_;
    config.sampleRate = sample_rate_;
    config.dataCallback = &AudioInput::DataCallback;
    config.pUserData = this;

    // Initialize device
    if (ma_device_init(NULL, &config, &device_) != MA_SUCCESS) {
        std::cerr << "[AudioInput] Failed to initialize audio input device\n";
        return false;
    }

    // Start device
    if (ma_device_start(&device_) != MA_SUCCESS) {
        std::cerr << "[AudioInput] Failed to start audio input device\n";
        ma_device_uninit(&device_);
        return false;
    }

    is_recording_ = true;
    std::cout << "[AudioInput] Recording started (sample rate: " 
              << sample_rate_ << " Hz)\n";

    return true;
}

void AudioInput::Stop() {
    if (!is_recording_) {
        return;
    }

    ma_device_uninit(&device_);
    is_recording_ = false;

    std::cout << "[AudioInput] Recording stopped\n";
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
    if (sample_count == 0) {
        return 0.0f;
    }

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
    device_id_ = device_id;
    return false;
}

} // namespace jester
