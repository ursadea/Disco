#include "audio/audio_manager.h"
#include "core/config_manager.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <cmath>
#include "demo_cli.h"

using namespace disco;

// Generate a test tone (440 Hz sine wave)
std::vector<float> GenerateTestTone(int sample_rate, float duration_seconds, float frequency = 440.0f) {
    size_t sample_count = static_cast<size_t>(sample_rate * duration_seconds);
    std::vector<float> samples(sample_count);
    
    for (size_t i = 0; i < sample_count; ++i) {
        float t = static_cast<float>(i) / sample_rate;
        samples[i] = 0.3f * std::sin(2.0f * 3.14159f * frequency * t);
    }
    
    return samples;
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "Audio subsystem functional demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "Jester Audio Subsystem Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create config
    ConfigManager config;
    config.Set("audio.sample_rate", 16000);
    config.Set("audio.channels", 1);
    config.Set("audio.output_volume", 0.5f);
    
    // Create audio manager
    AudioManager audio_manager(config);
    
    if (!audio_manager.Initialize()) {
        std::cerr << "Failed to initialize audio manager\n";
        return 1;
    }

    if (opts.nonInteractive) {
        std::cout << "Running non-interactive smoke path (test tone)...\n";
        auto test_tone = GenerateTestTone(audio_manager.GetSampleRate(), 0.5f, 440.0f);
        audio_manager.PlayAudio(test_tone);
        while (audio_manager.IsPlaying()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        audio_manager.Shutdown();
        std::cout << "Non-interactive run complete.\n";
        return 0;
    }
    
    std::cout << "\n=== Audio Demo Menu ===\n";
    std::cout << "1. List devices\n";
    std::cout << "2. Record and playback test\n";
    std::cout << "3. Play test tone\n";
    std::cout << "4. Monitor input level\n";
    std::cout << "5. Change volume\n";
    std::cout << "0. Quit\n\n";
    
    bool running = true;
    const auto loopStart = std::chrono::steady_clock::now();
    while (running) {
        if (TimedOut(opts, loopStart)) {
            std::cout << "\nTimeout reached, exiting.\n";
            break;
        }
        std::cout << "Select option: ";
        std::string input;
        std::getline(std::cin, input);
        
        if (input.empty()) continue;
        
        int choice = std::stoi(input);
        
        switch (choice) {
            case 0:
                running = false;
                break;
                
            case 1: {
                // List devices
                std::cout << "\n=== Input Devices ===\n";
                auto input_devices = audio_manager.GetInputDevices();
                for (const auto& device : input_devices) {
                    std::cout << "  [" << device.id << "] " << device.name
                              << (device.is_default_input ? " [DEFAULT]" : "") << "\n";
                }
                
                std::cout << "\n=== Output Devices ===\n";
                auto output_devices = audio_manager.GetOutputDevices();
                for (const auto& device : output_devices) {
                    std::cout << "  [" << device.id << "] " << device.name
                              << (device.is_default_output ? " [DEFAULT]" : "") << "\n";
                }
                std::cout << "\n";
                break;
            }
            
            case 2: {
                // Record and playback
                std::cout << "\n=== Record and Playback Test ===\n";
                std::cout << "Recording 3 seconds... Speak now!\n";
                
                std::vector<float> recorded_audio;
                
                audio_manager.StartCapture([&](const float* samples, size_t count) {
                    recorded_audio.insert(recorded_audio.end(), samples, samples + count);
                });
                
                std::this_thread::sleep_for(std::chrono::seconds(3));
                audio_manager.StopCapture();
                
                std::cout << "Recording complete (" << recorded_audio.size() << " samples)\n";
                std::cout << "Playing back...\n";
                
                audio_manager.PlayAudio(recorded_audio);
                
                // Wait for playback to finish
                while (audio_manager.IsPlaying()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                
                std::cout << "Playback complete!\n\n";
                break;
            }
            
            case 3: {
                // Play test tone
                std::cout << "\n=== Playing Test Tone (440 Hz, 1 second) ===\n";
                
                auto test_tone = GenerateTestTone(audio_manager.GetSampleRate(), 1.0f, 440.0f);
                audio_manager.PlayAudio(test_tone);
                
                while (audio_manager.IsPlaying()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                
                std::cout << "Playback complete!\n\n";
                break;
            }
            
            case 4: {
                // Monitor input level
                std::cout << "\n=== Monitoring Input Level (Press Enter to stop) ===\n";
                
                audio_manager.StartCapture([](const float*, size_t) {
                    // Just capture, no processing
                });
                
                while (true) {
                    float level = audio_manager.GetInputLevel();
                    
                    // Print level bar
                    int bar_length = static_cast<int>(level * 50);
                    std::cout << "\rLevel: [";
                    for (int i = 0; i < 50; ++i) {
                        std::cout << (i < bar_length ? '=' : ' ');
                    }
                    std::cout << "] " << static_cast<int>(level * 100) << "%   " << std::flush;
                    
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    
                    // Check for Enter key (non-blocking check)
                    if (std::cin.peek() != EOF && std::cin.peek() == '\n') {
                        std::cin.get();
                        break;
                    }
                }
                
                audio_manager.StopCapture();
                std::cout << "\n\n";
                break;
            }
            
            case 5: {
                // Change volume
                float current_volume = audio_manager.GetOutputVolume();
                std::cout << "\nCurrent volume: " << (current_volume * 100.0f) << "%\n";
                std::cout << "Enter new volume (0-100): ";
                
                std::string volume_str;
                std::getline(std::cin, volume_str);
                
                try {
                    float new_volume = std::stof(volume_str) / 100.0f;
                    audio_manager.SetOutputVolume(new_volume);
                    std::cout << "Volume set to " << (audio_manager.GetOutputVolume() * 100.0f) << "%\n\n";
                }
                catch (...) {
                    std::cerr << "Invalid volume value\n\n";
                }
                break;
            }
            
            default:
                std::cout << "Invalid option\n\n";
                break;
        }
    }
    
    std::cout << "\nShutting down...\n";
    audio_manager.Shutdown();
    
    std::cout << "Demo complete!\n";
    return 0;
}
