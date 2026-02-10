#pragma once

#include "miniaudio.h"
#include <string>
#include <vector>

namespace jester {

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

    // Prevent copying
    AudioDeviceManager(const AudioDeviceManager&) = delete;
    AudioDeviceManager& operator=(const AudioDeviceManager&) = delete;

    // Initialization
    bool Initialize();
    void Shutdown();

    // Device enumeration
    std::vector<AudioDevice> GetInputDevices() const;
    std::vector<AudioDevice> GetOutputDevices() const;

    AudioDevice GetDefaultInputDevice() const;
    AudioDevice GetDefaultOutputDevice() const;

    bool IsDeviceAvailable(int device_id) const;

private:
    void EnumerateDevices();

    ma_context context_;  // Value type, not pointer!
    std::vector<AudioDevice> input_devices_;
    std::vector<AudioDevice> output_devices_;
    bool initialized_;
};

} // namespace jester
