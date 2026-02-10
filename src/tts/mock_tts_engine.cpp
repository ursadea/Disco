#include "tts/mock_tts_engine.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <cmath>

namespace jester {

MockTTSEngine::MockTTSEngine()
    : initialized_(false)
    , default_voice_("default")
    , simulated_latency_ms_(100) {
    
    // Default voices
    voices_["default"] = "Default voice";
    voices_["jester"] = "Professional male (WSO/RIO)";
    voices_["pilot"] = "Calm male (Pilot)";
}

MockTTSEngine::~MockTTSEngine() {
    Shutdown();
}

bool MockTTSEngine::Initialize(const std::string& model_path) {
    std::cout << "[MockTTS] Initializing with model: " << model_path << "\n";
    std::cout << "[MockTTS] " << voices_.size() << " voices available\n";
    
    initialized_ = true;
    return true;
}

void MockTTSEngine::Shutdown() {
    if (!initialized_) {
        return;
    }
    
    std::cout << "[MockTTS] Shutting down\n";
    initialized_ = false;
}

TTSResult MockTTSEngine::Synthesize(const TTSRequest& request) {
    if (!initialized_) {
        std::cerr << "[MockTTS] Not initialized\n";
        return TTSResult();
    }
    
    auto start_time = std::chrono::steady_clock::now();
    
    // Simulate processing time
    std::this_thread::sleep_for(std::chrono::milliseconds(simulated_latency_ms_));
    
    std::cout << "[MockTTS] Synthesizing: \"" << request.text << "\"";
    if (!request.voice_id.empty()) {
        std::cout << " (voice: " << request.voice_id << ")";
    }
    std::cout << "\n";
    
    // Create result
    TTSResult result;
    result.sample_rate = 22050;
    
    // Generate tone-based audio (simple representation of speech)
    // Length based on text (rough estimate: 15 chars per second)
    float estimated_duration = request.text.length() / 15.0f;
    
    // Apply rate modifier
    estimated_duration /= request.rate;
    
    // Ensure minimum duration
    estimated_duration = std::max(0.5f, estimated_duration);
    
    // Generate audio samples
    result.audio_samples = GenerateToneAudio(request.text, result.sample_rate);
    
    // Apply volume
    for (float& sample : result.audio_samples) {
        sample *= request.volume;
    }
    
    auto end_time = std::chrono::steady_clock::now();
    result.generation_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_time - start_time);
    
    std::cout << "[MockTTS] Generated " << result.GetDuration() << "s of audio in "
              << result.generation_time.count() << "ms\n";
    
    return result;
}

bool MockTTSEngine::LoadVoice(const std::string& voice_id, const std::string& voice_path) {
    std::cout << "[MockTTS] Loading voice: " << voice_id 
              << " from " << voice_path << "\n";
    
    voices_[voice_id] = "Loaded from: " + voice_path;
    
    if (default_voice_.empty()) {
        default_voice_ = voice_id;
    }
    
    return true;
}

std::vector<std::string> MockTTSEngine::GetAvailableVoices() const {
    std::vector<std::string> voice_ids;
    for (const auto& [id, desc] : voices_) {
        voice_ids.push_back(id);
    }
    return voice_ids;
}

bool MockTTSEngine::SetDefaultVoice(const std::string& voice_id) {
    if (voices_.find(voice_id) == voices_.end()) {
        std::cerr << "[MockTTS] Voice not found: " << voice_id << "\n";
        return false;
    }
    
    default_voice_ = voice_id;
    std::cout << "[MockTTS] Default voice set to: " << voice_id << "\n";
    return true;
}

void MockTTSEngine::SetSimulatedLatency(int milliseconds) {
    simulated_latency_ms_ = milliseconds;
    std::cout << "[MockTTS] Simulated latency set to " << milliseconds << "ms\n";
}

std::vector<float> MockTTSEngine::GenerateToneAudio(const std::string& text, int sample_rate) {
    // Generate simple tone audio as placeholder for speech
    // Duration based on text length (rough estimate: 15 characters per second)
    float duration_seconds = text.length() / 15.0f;
    duration_seconds = std::max(0.5f, duration_seconds);  // Minimum 0.5 seconds
    
    size_t sample_count = static_cast<size_t>(duration_seconds * sample_rate);
    std::vector<float> samples(sample_count);
    
    // Generate a modulated tone (simulating speech prosody)
    for (size_t i = 0; i < sample_count; ++i) {
        float t = static_cast<float>(i) / sample_rate;
        
        // Base frequency (around speech fundamental)
        float base_freq = 150.0f;
        
        // Add some variation (simulating speech intonation)
        float freq = base_freq + 50.0f * std::sin(2.0f * 3.14159f * 3.0f * t);
        
        // Generate tone
        float tone = 0.15f * std::sin(2.0f * 3.14159f * freq * t);
        
        // Add some harmonics
        tone += 0.08f * std::sin(2.0f * 3.14159f * freq * 2.0f * t);
        tone += 0.04f * std::sin(2.0f * 3.14159f * freq * 3.0f * t);
        
        // Envelope (attack and release)
        float envelope = 1.0f;
        float attack_time = 0.05f;
        float release_time = 0.1f;
        
        if (t < attack_time) {
            envelope = t / attack_time;
        }
        else if (t > duration_seconds - release_time) {
            envelope = (duration_seconds - t) / release_time;
        }
        
        samples[i] = tone * envelope;
    }
    
    return samples;
}

} // namespace jester
