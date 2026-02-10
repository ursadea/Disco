#include "audio/audio_manager.h"
#include <iostream>

namespace jester {

AudioManager::AudioManager(ConfigManager& config)
    : config_(config)
    , sample_rate_(16000)
    , channels_(1) {
}

AudioManager::~AudioManager() {
    Shutdown();
}

bool AudioManager::Initialize() {
    std::cout << "[AudioManager] Initializing audio subsystem (miniaudio)...\n";

    // Get configuration
    sample_rate_ = config_.Get<int>("audio.sample_rate", 16000);
    channels_ = config_.Get<int>("audio.channels", 1);
    
    std::cout << "[AudioManager] Configuration: " << sample_rate_ << " Hz, "
              << channels_ << " channel(s)\n";
    
    // Initialize device manager
    device_manager_ = std::make_unique<AudioDeviceManager>();
    if (!device_manager_->Initialize()) {
        std::cerr << "[AudioManager] Failed to initialize device manager\n";
        return false;
    }
    
    // Get device IDs from config
    int input_device = config_.Get<int>("audio.input_device", -1);  // -1 = default
    int output_device = config_.Get<int>("audio.output_device", -1);
    
    if (input_device == -1) {
        input_device = device_manager_->GetDefaultInputDevice().id;
        std::cout << "[AudioManager] Using default input device: " << input_device << "\n";
    }
    if (output_device == -1) {
        output_device = device_manager_->GetDefaultOutputDevice().id;
        std::cout << "[AudioManager] Using default output device: " << output_device << "\n";
    }
    
    // Create input
    audio_input_ = std::make_unique<AudioInput>(input_device, sample_rate_, channels_);
    
    // Create and initialize output
    audio_output_ = std::make_unique<AudioOutput>(output_device, sample_rate_, channels_);
    if (!audio_output_->Initialize()) {
        std::cerr << "[AudioManager] Failed to initialize audio output\n";
        return false;
    }
    
    // Set output volume from config
    float volume = config_.Get<float>("audio.output_volume", 1.0f);
    audio_output_->SetVolume(volume);
    std::cout << "[AudioManager] Output volume: " << (volume * 100.0f) << "%\n";
    
    std::cout << "[AudioManager] Audio subsystem initialized successfully\n";
    return true;
}

void AudioManager::Shutdown() {
    std::cout << "[AudioManager] Shutting down audio subsystem...\n";
    
    StopCapture();
    StopPlayback();
    
    if (audio_output_) {
        audio_output_->Shutdown();
        audio_output_.reset();
    }
    
    audio_input_.reset();
    
    if (device_manager_) {
        device_manager_->Shutdown();
        device_manager_.reset();
    }
    
    std::cout << "[AudioManager] Audio subsystem shutdown complete\n";
}

std::vector<AudioDevice> AudioManager::GetInputDevices() const {
    if (device_manager_) {
        return device_manager_->GetInputDevices();
    }
    return {};
}

std::vector<AudioDevice> AudioManager::GetOutputDevices() const {
    if (device_manager_) {
        return device_manager_->GetOutputDevices();
    }
    return {};
}

bool AudioManager::SetInputDevice(int device_id) {
    if (!audio_input_) {
        return false;
    }
    
    std::cout << "[AudioManager] Switching input device to " << device_id << "\n";
    return audio_input_->SetDevice(device_id);
}

bool AudioManager::SetOutputDevice(int device_id) {
    if (!audio_output_) {
        return false;
    }
    
    std::cout << "[AudioManager] Switching output device to " << device_id << "\n";
    return audio_output_->SetDevice(device_id);
}

bool AudioManager::StartCapture(AudioInput::AudioCallback callback) {
    if (!audio_input_) {
        std::cerr << "[AudioManager] Audio input not initialized\n";
        return false;
    }
    
    std::cout << "[AudioManager] Starting audio capture...\n";
    return audio_input_->Start(callback);
}

void AudioManager::StopCapture() {
    if (audio_input_) {
        audio_input_->Stop();
    }
}

bool AudioManager::IsCapturing() const {
    return audio_input_ && audio_input_->IsRecording();
}

float AudioManager::GetInputLevel() const {
    if (audio_input_) {
        return audio_input_->GetCurrentLevel();
    }
    return 0.0f;
}

bool AudioManager::PlayAudio(const std::vector<float>& samples) {
    return PlayAudio(samples.data(), samples.size());
}

bool AudioManager::PlayAudio(const float* samples, size_t sample_count) {
    if (!audio_output_) {
        std::cerr << "[AudioManager] Audio output not initialized\n";
        return false;
    }
    
    if (!audio_output_->QueueAudio(samples, sample_count)) {
        return false;
    }
    
    // Auto-start playback if not already playing
    if (!audio_output_->IsPlaying()) {
        audio_output_->Play();
    }
    
    return true;
}

void AudioManager::StopPlayback() {
    if (audio_output_) {
        audio_output_->Stop();
    }
}

bool AudioManager::IsPlaying() const {
    return audio_output_ && audio_output_->IsPlaying();
}

void AudioManager::SetOutputVolume(float volume) {
    if (audio_output_) {
        audio_output_->SetVolume(volume);
        config_.Set("audio.output_volume", volume);  // Save to config
    }
}

float AudioManager::GetOutputVolume() const {
    if (audio_output_) {
        return audio_output_->GetVolume();
    }
    return 0.0f;
}

} // namespace jester
