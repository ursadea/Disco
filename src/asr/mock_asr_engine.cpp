#include "asr/mock_asr_engine.h"
#include <iostream>
#include <thread>
#include <chrono>

namespace jester {

MockASREngine::MockASREngine()
    : initialized_(false)
    , language_code_("en")
    , current_phrase_index_(0)
    , simulated_latency_ms_(100) {
    
    // Default test phrases for F-4E commands
    test_phrases_ = {
        "gear down",
        "gear up",
        "flaps down",
        "flaps up",
        "master arm on",
        "master arm off",
        "landing lights on",
        "canopy open",
        "canopy close",
        "speed brake out"
    };
}

MockASREngine::~MockASREngine() {
    Shutdown();
}

bool MockASREngine::Initialize(const std::string& model_path) {
    std::cout << "[MockASR] Initializing with model: " << model_path << "\n";
    std::cout << "[MockASR] Using " << test_phrases_.size() << " test phrases\n";
    
    initialized_ = true;
    return true;
}

void MockASREngine::Shutdown() {
    if (!initialized_) {
        return;
    }
    
    std::cout << "[MockASR] Shutting down\n";
    initialized_ = false;
}

ASRResult MockASREngine::Recognize(const float* /* audio_samples */, size_t /* sample_count */) {
    if (!initialized_) {
        std::cerr << "[MockASR] Not initialized\n";
        return ASRResult();
    }

    auto start_time = std::chrono::steady_clock::now();

    // Simulate processing time
    std::this_thread::sleep_for(std::chrono::milliseconds(simulated_latency_ms_));
    
    // Create result with test phrase
    ASRResult result;
    result.text = test_phrases_[current_phrase_index_];
    result.confidence = 0.92f + (std::rand() % 8) / 100.0f;  // 0.92-0.99
    
    // Add some alternatives
    if (current_phrase_index_ + 1 < test_phrases_.size()) {
        result.alternatives.push_back({
            test_phrases_[current_phrase_index_ + 1],
            result.confidence - 0.15f
        });
    }
    
    auto end_time = std::chrono::steady_clock::now();
    result.processing_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        end_time - start_time);
    
    std::cout << "[MockASR] Recognized: \"" << result.text << "\" "
              << "(confidence: " << result.confidence << ", "
              << "time: " << result.processing_time.count() << "ms)\n";
    
    // Cycle through phrases
    current_phrase_index_ = (current_phrase_index_ + 1) % test_phrases_.size();
    
    return result;
}

bool MockASREngine::SetLanguage(const std::string& language_code) {
    std::cout << "[MockASR] Setting language: " << language_code << "\n";
    language_code_ = language_code;
    return true;
}

std::vector<std::string> MockASREngine::GetSupportedLanguages() const {
    return {"en", "en-US", "en-GB"};
}

void MockASREngine::SetTestPhrases(const std::vector<std::string>& phrases) {
    test_phrases_ = phrases;
    current_phrase_index_ = 0;
    std::cout << "[MockASR] Test phrases updated (" << phrases.size() << " phrases)\n";
}

void MockASREngine::SetSimulatedLatency(int milliseconds) {
    simulated_latency_ms_ = milliseconds;
    std::cout << "[MockASR] Simulated latency set to " << milliseconds << "ms\n";
}

} // namespace jester
