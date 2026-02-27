#include "asr/asr_manager.h"
#include "asr/mock_asr_engine.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <cmath>
#include "demo_cli.h"

using namespace disco;

// Generate test audio (sine wave representing speech)
std::vector<float> GenerateTestAudio(int duration_ms, int sample_rate = 16000) {
    size_t sample_count = (sample_rate * duration_ms) / 1000;
    std::vector<float> samples(sample_count);
    
    // Generate a complex waveform (simulating speech)
    for (size_t i = 0; i < sample_count; ++i) {
        float t = static_cast<float>(i) / sample_rate;
        // Mix multiple frequencies to simulate speech
        samples[i] = 0.3f * std::sin(2.0f * 3.14159f * 300.0f * t) +
                     0.2f * std::sin(2.0f * 3.14159f * 800.0f * t) +
                     0.1f * std::sin(2.0f * 3.14159f * 1200.0f * t);
    }
    
    return samples;
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "ASR subsystem functional demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "Jester ASR Subsystem Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create core components
    ConfigManager config;
    EventBus event_bus;
    
    // Configure ASR
    config.Set("asr.engine", "mock");
    config.Set("asr.model_path", "");
    config.Set("asr.min_confidence", 0.7f);
    
    // Create ASR manager
    ASRManager asr_manager(config, event_bus);
    
    if (!asr_manager.Initialize()) {
        std::cerr << "Failed to initialize ASR manager\n";
        return 1;
    }

    if (opts.nonInteractive) {
        std::cout << "Running non-interactive smoke path...\n";
        asr_manager.Activate();
        auto audio = GenerateTestAudio(1200);
        asr_manager.ProcessAudio(audio.data(), audio.size());
        asr_manager.Deactivate();
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        asr_manager.Shutdown();
        std::cout << "Non-interactive run complete.\n";
        return 0;
    }
    
    // Subscribe to ASR events
    int result_count = 0;
    
    event_bus.Subscribe(EventType::ASR_RESULT, [&](const Event& e) {
        if (e.data.has_value()) {
            try {
                const auto& result = std::any_cast<ASRResult>(e.data);
                result_count++;
                
                std::cout << "\n╔══════════════════════════════════════╗\n";
                std::cout << "║         ASR Result #" << result_count << "              ║\n";
                std::cout << "╚══════════════════════════════════════╝\n";
                std::cout << "  Text:       \"" << result.text << "\"\n";
                std::cout << "  Confidence: " << (result.confidence * 100.0f) << "%\n";
                std::cout << "  Time:       " << result.processing_time.count() << " ms\n";
                
                if (!result.alternatives.empty()) {
                    std::cout << "  Alternatives:\n";
                    for (const auto& [text, conf] : result.alternatives) {
                        std::cout << "    - \"" << text << "\" (" << (conf * 100.0f) << "%)\n";
                    }
                }
                std::cout << "\n";
            }
            catch (const std::bad_any_cast& e) {
                std::cerr << "Failed to cast ASR result: " << e.what() << "\n";
            }
        }
    });
    
    event_bus.Subscribe(EventType::ASR_LOW_CONFIDENCE, [](const Event& /* e */) {
        std::cout << "\n⚠️  Low confidence result - user should repeat\n\n";
    });

    event_bus.Subscribe(EventType::ASR_FAILED, [](const Event& /* e */) {
        std::cout << "\n❌ ASR recognition failed\n\n";
    });
    
    std::cout << "\n=== ASR Demo Menu ===\n";
    std::cout << "1. Simulate PTT command (with audio)\n";
    std::cout << "2. Test multiple commands in sequence\n";
    std::cout << "3. Test confidence threshold\n";
    std::cout << "4. Customize test phrases\n";
    std::cout << "5. View ASR status\n";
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
                // Simulate PTT command
                std::cout << "\n=== Simulating PTT Command ===\n";
                std::cout << "Press Enter to start speaking (PTT pressed)...\n";
                std::cin.get();
                
                // Activate ASR
                asr_manager.Activate();
                std::cout << "🎤 Recording... Speak now!\n";
                
                // Simulate audio capture (2 seconds)
                auto test_audio = GenerateTestAudio(2000);
                
                // Feed audio in chunks (simulating real-time capture)
                const size_t CHUNK_SIZE = 256;  // 16ms chunks at 16kHz
                for (size_t i = 0; i < test_audio.size(); i += CHUNK_SIZE) {
                    size_t remaining = std::min(CHUNK_SIZE, test_audio.size() - i);
                    asr_manager.ProcessAudio(test_audio.data() + i, remaining);
                    std::this_thread::sleep_for(std::chrono::milliseconds(16));
                }
                
                std::cout << "\nPress Enter to release PTT...\n";
                std::cin.get();
                
                // Deactivate ASR (triggers recognition)
                asr_manager.Deactivate();
                std::cout << "🛑 Recording stopped, processing...\n";
                
                // Wait for result
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                break;
            }
            
            case 2: {
                // Test multiple commands
                std::cout << "\n=== Testing Multiple Commands ===\n";
                std::cout << "Simulating 5 rapid commands...\n\n";
                
                for (int i = 0; i < 5; ++i) {
                    asr_manager.Activate();
                    
                    auto audio = GenerateTestAudio(1500);
                    asr_manager.ProcessAudio(audio.data(), audio.size());
                    
                    asr_manager.Deactivate();
                    
                    std::this_thread::sleep_for(std::chrono::milliseconds(300));
                }
                
                std::cout << "Complete!\n\n";
                break;
            }
            
            case 3: {
                // Test confidence threshold
                std::cout << "\n=== Testing Confidence Threshold ===\n";
                std::cout << "Current threshold: " << asr_manager.GetMinConfidence() << "\n";
                std::cout << "Enter new threshold (0.0-1.0): ";
                
                std::string thresh_str;
                std::getline(std::cin, thresh_str);
                
                try {
                    float threshold = std::stof(thresh_str);
                    asr_manager.SetMinConfidence(threshold);
                    
                    std::cout << "Threshold updated. Testing with a command...\n";
                    
                    asr_manager.Activate();
                    auto audio = GenerateTestAudio(1500);
                    asr_manager.ProcessAudio(audio.data(), audio.size());
                    asr_manager.Deactivate();
                    
                    std::this_thread::sleep_for(std::chrono::milliseconds(200));
                }
                catch (...) {
                    std::cerr << "Invalid threshold value\n";
                }
                
                std::cout << "\n";
                break;
            }
            
            case 4: {
                // Customize test phrases
                std::cout << "\n=== Customize Test Phrases ===\n";
                std::cout << "Enter number of phrases: ";
                
                std::string count_str;
                std::getline(std::cin, count_str);
                
                try {
                    int count = std::stoi(count_str);
                    std::vector<std::string> phrases;
                    
                    for (int i = 0; i < count; ++i) {
                        std::cout << "Phrase " << (i + 1) << ": ";
                        std::string phrase;
                        std::getline(std::cin, phrase);
                        phrases.push_back(phrase);
                    }
                    
                    auto* mock_engine = dynamic_cast<MockASREngine*>(asr_manager.GetEngine());
                    if (mock_engine) {
                        mock_engine->SetTestPhrases(phrases);
                        std::cout << "Test phrases updated!\n";
                    }
                }
                catch (...) {
                    std::cerr << "Invalid input\n";
                }
                
                std::cout << "\n";
                break;
            }
            
            case 5: {
                // View status
                std::cout << "\n=== ASR Status ===\n";
                std::cout << "Engine:         " << asr_manager.GetEngine()->GetEngineName() << "\n";
                std::cout << "Model:          " << asr_manager.GetEngine()->GetModelInfo() << "\n";
                std::cout << "Active:         " << (asr_manager.IsActive() ? "Yes" : "No") << "\n";
                std::cout << "Processing:     " << (asr_manager.IsProcessing() ? "Yes" : "No") << "\n";
                std::cout << "Min Confidence: " << asr_manager.GetMinConfidence() << "\n";
                std::cout << "Results:        " << result_count << " received\n";
                std::cout << "\n";
                break;
            }
            
            default:
                std::cout << "Invalid option\n\n";
                break;
        }
    }
    
    std::cout << "\nShutting down...\n";
    asr_manager.Shutdown();
    
    std::cout << "\nDemo Statistics:\n";
    std::cout << "  Total Results: " << result_count << "\n";
    std::cout << "\nDemo complete!\n";
    
    return 0;
}
