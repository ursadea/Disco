#include "tts/tts_manager.h"
#include "audio/audio_manager.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <thread>
#include <chrono>

using namespace jester;

int main() {
    std::cout << "==============================================\n";
    std::cout << "Jester TTS Subsystem Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create core components
    ConfigManager config;
    EventBus event_bus;
    
    // Configure TTS
    config.Set("tts.engine", "mock");
    config.Set("tts.default_voice", "jester");
    
    // Configure Audio (optional)
    config.Set("audio.sample_rate", 22050);
    config.Set("audio.channels", 1);
    config.Set("audio.output_volume", 0.8f);
    
    // Create TTS manager
    TTSManager tts_manager(config, event_bus);
    
    if (!tts_manager.Initialize()) {
        std::cerr << "Failed to initialize TTS manager\n";
        return 1;
    }
    
    // Optionally create audio manager for actual playback
    // AudioManager audio_manager(config);
    // if (audio_manager.Initialize()) {
    //     tts_manager.SetAudioManager(&audio_manager);
    // }
    
    // Subscribe to TTS events
    int speech_count = 0;
    
    event_bus.Subscribe(EventType::TTS_STARTED, [&](const Event& e) {
        if (e.data.has_value()) {
            try {
                const auto& text = std::any_cast<std::string>(e.data);
                std::cout << "\n🎤 TTS Started: \"" << text << "\"\n";
            }
            catch (...) {}
        }
    });
    
    event_bus.Subscribe(EventType::TTS_COMPLETE, [&](const Event& /* e */) {
        speech_count++;
        std::cout << "✓ TTS Complete (#" << speech_count << ")\n\n";
    });
    
    std::cout << "\n=== TTS Demo Menu ===\n";
    std::cout << "1. Speak simple phrase\n";
    std::cout << "2. Speak with different voices\n";
    std::cout << "3. Test priority queue\n";
    std::cout << "4. Test common phrases (cached)\n";
    std::cout << "5. Test crew voices\n";
    std::cout << "6. Stop current speech\n";
    std::cout << "7. View TTS status\n";
    std::cout << "0. Quit\n\n";
    
    bool running = true;
    while (running) {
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
                // Simple phrase
                std::cout << "\n=== Speak Simple Phrase ===\n";
                std::cout << "Enter text to speak: ";
                std::string text;
                std::getline(std::cin, text);
                
                if (!text.empty()) {
                    tts_manager.Speak(text);
                    std::cout << "Speech queued...\n";
                }
                break;
            }
            
            case 2: {
                // Different voices
                std::cout << "\n=== Different Voices ===\n";
                
                auto voices = tts_manager.GetAvailableVoices();
                std::cout << "Available voices:\n";
                for (size_t i = 0; i < voices.size(); ++i) {
                    std::cout << "  " << (i + 1) << ". " << voices[i] << "\n";
                }
                
                std::cout << "\nSelect voice (1-" << voices.size() << "): ";
                std::string voice_input;
                std::getline(std::cin, voice_input);
                
                try {
                    int voice_idx = std::stoi(voice_input) - 1;
                    if (voice_idx >= 0 && voice_idx < static_cast<int>(voices.size())) {
                        std::string voice_id = voices[voice_idx];
                        
                        TTSRequest req;
                        req.text = "This is voice " + voice_id;
                        req.voice_id = voice_id;
                        tts_manager.SpeakWithPriority(req);
                        
                        std::cout << "Speaking with voice: " << voice_id << "\n";
                    }
                }
                catch (...) {
                    std::cerr << "Invalid voice selection\n";
                }
                
                std::cout << "\n";
                break;
            }
            
            case 3: {
                // Priority queue
                std::cout << "\n=== Testing Priority Queue ===\n";
                std::cout << "Queuing 5 messages with different priorities...\n\n";
                
                // Low priority
                TTSRequest req1;
                req1.text = "Low priority message";
                req1.priority = 3;
                tts_manager.SpeakWithPriority(req1);
                
                // Normal priority
                TTSRequest req2;
                req2.text = "Normal priority message";
                req2.priority = 5;
                tts_manager.SpeakWithPriority(req2);
                
                // High priority
                TTSRequest req3;
                req3.text = "High priority message";
                req3.priority = 8;
                tts_manager.SpeakWithPriority(req3);
                
                // Very high priority (emergency)
                TTSRequest req4;
                req4.text = "Emergency priority message";
                req4.priority = 10;
                tts_manager.SpeakWithPriority(req4);
                
                // Another normal
                TTSRequest req5;
                req5.text = "Another normal priority message";
                req5.priority = 5;
                tts_manager.SpeakWithPriority(req5);
                
                std::cout << "Expected order (by priority):\n";
                std::cout << "  1. Emergency priority (10)\n";
                std::cout << "  2. High priority (8)\n";
                std::cout << "  3. Normal priority (5)\n";
                std::cout << "  4. Another normal priority (5)\n";
                std::cout << "  5. Low priority (3)\n\n";
                
                break;
            }
            
            case 4: {
                // Common phrases (cached)
                std::cout << "\n=== Testing Common Phrases (Cached) ===\n";
                std::cout << "These should be instant (no synthesis delay)\n\n";
                
                std::vector<std::string> phrases = {
                    "Roger", "Check", "Wilco", "Negative", "Affirmative"
                };
                
                for (const auto& phrase : phrases) {
                    tts_manager.Speak(phrase);
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                
                std::cout << "Queued " << phrases.size() << " cached phrases\n\n";
                break;
            }
            
            case 5: {
                // Crew voices
                std::cout << "\n=== Testing Crew Voices ===\n";
                
                // Jester (WSO/RIO)
                std::string jester_voice = tts_manager.GetCrewVoice("jester");
                TTSRequest req1;
                req1.text = "Roger, setting up the radar for air to air";
                req1.voice_id = jester_voice;
                tts_manager.SpeakWithPriority(req1);
                
                std::this_thread::sleep_for(std::chrono::seconds(2));
                
                // Pilot
                std::string pilot_voice = tts_manager.GetCrewVoice("pilot");
                TTSRequest req2;
                req2.text = "Copy that, gear down";
                req2.voice_id = pilot_voice;
                tts_manager.SpeakWithPriority(req2);
                
                std::cout << "Crew responses queued\n\n";
                break;
            }
            
            case 6: {
                // Stop speech
                std::cout << "\n=== Stopping Current Speech ===\n";
                tts_manager.Stop();
                std::cout << "Speech stopped and queue cleared\n\n";
                break;
            }
            
            case 7: {
                // Status
                std::cout << "\n=== TTS Status ===\n";
                std::cout << "Engine:         " << "Mock TTS" << "\n";
                std::cout << "Speaking:       " << (tts_manager.IsSpeaking() ? "Yes" : "No") << "\n";
                std::cout << "Paused:         " << (tts_manager.IsPaused() ? "Yes" : "No") << "\n";
                std::cout << "Queue Size:     " << tts_manager.GetQueueSize() << "\n";
                std::cout << "Available Voices: ";
                
                auto voices = tts_manager.GetAvailableVoices();
                for (size_t i = 0; i < voices.size(); ++i) {
                    std::cout << voices[i];
                    if (i < voices.size() - 1) std::cout << ", ";
                }
                std::cout << "\n";
                
                std::cout << "Crew Voices:\n";
                std::cout << "  Jester: " << tts_manager.GetCrewVoice("jester") << "\n";
                std::cout << "  Pilot:  " << tts_manager.GetCrewVoice("pilot") << "\n";
                std::cout << "  RIO:    " << tts_manager.GetCrewVoice("rio") << "\n";
                std::cout << "  WSO:    " << tts_manager.GetCrewVoice("wso") << "\n";
                
                std::cout << "Speeches Generated: " << speech_count << "\n";
                std::cout << "\n";
                break;
            }
            
            default:
                std::cout << "Invalid option\n\n";
                break;
        }
    }
    
    std::cout << "\nShutting down...\n";
    tts_manager.Shutdown();
    
    std::cout << "\nDemo Statistics:\n";
    std::cout << "  Total Speeches: " << speech_count << "\n";
    std::cout << "\nDemo complete!\n";
    
    return 0;
}
