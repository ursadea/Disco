#include "audio/audio_device_manager.h"
#include <iostream>
#include <cstring>

namespace jester {

AudioDeviceManager::AudioDeviceManager()
    : initialized_(false) {
    std::memset(&context_, 0, sizeof(context_));
}

AudioDeviceManager::~AudioDeviceManager() {
    Shutdown();
}

bool AudioDeviceManager::Initialize() {
    if (initialized_) {
        return true;
    }

    std::cout << "[AudioDeviceManager] Initializing miniaudio...\n";

    // Initialize miniaudio context
    if (ma_context_init(NULL, 0, NULL, &context_) != MA_SUCCESS) {
        std::cerr << "[AudioDeviceManager] Failed to initialize miniaudio context\n";
        return false;
    }

    EnumerateDevices();

    initialized_ = true;
    std::cout << "[AudioDeviceManager] Initialized (" 
              << input_devices_.size() << " input, "
              << output_devices_.size() << " output devices)\n";

    return true;
}

void AudioDeviceManager::Shutdown() {
    if (!initialized_) {
        return;
    }

    std::cout << "[AudioDeviceManager] Shutting down audio device manager...\n";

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
        std::cerr << "[AudioDeviceManager] Failed to enumerate audio devices\n";
        return;
    }

    // Process capture devices (input)
    for (ma_uint32 i = 0; i < capture_count; ++i) {
        AudioDevice device;
        device.id = static_cast<int>(i);
        device.name = std::string(capture_infos[i].name);
        device.max_input_channels = 2;  // Default to stereo - miniaudio handles this internally
        device.max_output_channels = 0;
        device.default_sample_rate = 16000;  // We'll use fixed 16kHz for input
        device.is_default_input = capture_infos[i].isDefault;
        device.is_default_output = false;

        input_devices_.push_back(device);

        std::cout << "  [IN]  " << i << ": " << device.name 
                  << " (" << device.max_input_channels << " channels)"
                  << (device.is_default_input ? " [DEFAULT]" : "") << "\n";
    }

    // Process playback devices (output)
    for (ma_uint32 i = 0; i < playback_count; ++i) {
        AudioDevice device;
        device.id = static_cast<int>(i);
        device.name = std::string(playback_infos[i].name);
        device.max_input_channels = 0;
        device.max_output_channels = 2;  // Default to stereo - miniaudio handles this internally
        device.default_sample_rate = 22050;  // We'll use 22050 for output (TTS)
        device.is_default_input = false;
        device.is_default_output = playback_infos[i].isDefault;

        output_devices_.push_back(device);

        std::cout << "  [OUT] " << i << ": " << device.name
                  << " (" << device.max_output_channels << " channels)"
                  << (device.is_default_output ? " [DEFAULT]" : "") << "\n";
    }
}

std::vector<AudioDevice> AudioDeviceManager::GetInputDevices() const {
    return input_devices_;
}

std::vector<AudioDevice> AudioDeviceManager::GetOutputDevices() const {
    return output_devices_;
}

AudioDevice AudioDeviceManager::GetDefaultInputDevice() const {
    for (const auto& device : input_devices_) {
        if (device.is_default_input) {
            return device;
        }
    }

    // Return first available if no default
    if (!input_devices_.empty()) {
        return input_devices_[0];
    }

    return AudioDevice{};
}

AudioDevice AudioDeviceManager::GetDefaultOutputDevice() const {
    for (const auto& device : output_devices_) {
        if (device.is_default_output) {
            return device;
        }
    }

    // Return first available if no default
    if (!output_devices_.empty()) {
        return output_devices_[0];
    }

    return AudioDevice{};
}

bool AudioDeviceManager::IsDeviceAvailable(int device_id) const {
    // Check if device exists in either input or output lists
    for (const auto& device : input_devices_) {
        if (device.id == device_id) {
            return true;
        }
    }
    for (const auto& device : output_devices_) {
        if (device.id == device_id) {
            return true;
        }
    }
    return false;
}

} // namespace jester
