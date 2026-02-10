#include "audio/audio_manager.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <cmath>
#include <thread>
#include <chrono>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int main() {
    std::cout << "========================================\n";
    std::cout << "miniaudio Integration Test\n";
    std::cout << "========================================\n\n";
    
    // Create config and event bus
    jester::ConfigManager config;
    jester::EventBus event_bus;
    
    // Try to load config (may not exist, that's OK for testing)
    try {
        config.Load("data/config/config.json");
        std::cout << "[OK] Configuration loaded\n";
    } catch (...) {
        std::cout << "[INFO] Config file not found, using defaults\n";
    }
    
    // Create audio manager
    jester::AudioManager audio(config);
    
    // Initialize audio subsystem
    std::cout << "\n[1/4] Initializing audio subsystem...\n";
    if (!audio.Initialize()) {
        std::cerr << "[FAIL] Failed to initialize audio subsystem\n";
        return 1;
    }
    std::cout << "[OK] Audio subsystem initialized with miniaudio!\n";
    
    // List output devices
    std::cout << "\n[2/4] Enumerating output devices...\n";
    auto output_devices = audio.GetOutputDevices();
    
    if (output_devices.empty()) {
        std::cerr << "[WARN] No output devices found\n";
    } else {
        std::cout << "[OK] Found " << output_devices.size() << " output device(s):\n";
        for (const auto& dev : output_devices) {
            std::cout << "  [" << dev.id << "] " << dev.name;
            if (dev.is_default_output) {
                std::cout << " [DEFAULT]";
            }
            std::cout << " (" << dev.max_output_channels << " channels)\n";
        }
    }
    
    // List input devices
    std::cout << "\n[3/4] Enumerating input devices...\n";
    auto input_devices = audio.GetInputDevices();
    
    if (input_devices.empty()) {
        std::cerr << "[WARN] No input devices found\n";
    } else {
        std::cout << "[OK] Found " << input_devices.size() << " input device(s):\n";
        for (const auto& dev : input_devices) {
            std::cout << "  [" << dev.id << "] " << dev.name;
            if (dev.is_default_input) {
                std::cout << " [DEFAULT]";
            }
            std::cout << " (" << dev.max_input_channels << " channels)\n";
        }
    }
    
    // Generate and play test tone
    std::cout << "\n[4/4] Playing test tone (440Hz sine wave)...\n";
    
    const int sample_rate = 22050;
    const int duration_samples = sample_rate;  // 1 second
    std::vector<float> test_tone(duration_samples);
    
    // Generate 440Hz sine wave (musical note A4)
    for (int i = 0; i < duration_samples; ++i) {
        float t = static_cast<float>(i) / sample_rate;
        test_tone[i] = 0.3f * static_cast<float>(std::sin(2.0f * M_PI * 440.0f * t));
    }
    
    std::cout << "[INFO] Queueing " << duration_samples << " samples...\n";
    if (!audio.PlayAudio(test_tone)) {
        std::cerr << "[FAIL] Failed to queue audio\n";
        return 1;
    }
    
    std::cout << "[INFO] Playback started...\n";
    std::cout << "[INFO] You should hear a 440Hz tone for 1 second...\n";
    
    // Wait for playback to complete
    int wait_count = 0;
    while (audio.IsPlaying() && wait_count < 20) {  // Max 2 seconds
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        wait_count++;
    }
    
    if (audio.IsPlaying()) {
        std::cout << "[WARN] Playback still running, stopping...\n";
        audio.StopPlayback();
    } else {
        std::cout << "[OK] Playback completed\n";
    }
    
    // Summary
    std::cout << "\n========================================\n";
    std::cout << "Test Results:\n";
    std::cout << "  Audio Initialization: PASS\n";
    std::cout << "  Device Enumeration:   PASS\n";
    std::cout << "  Tone Generation:      PASS\n";
    std::cout << "  Playback:             " << (wait_count < 20 ? "PASS" : "WARN") << "\n";
    std::cout << "========================================\n";
    std::cout << "\nminiaudio integration test COMPLETE!\n";
    std::cout << "If you heard the tone, audio is working correctly.\n\n";
    
    return 0;
}
