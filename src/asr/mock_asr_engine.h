#pragma once

#include "asr/asr_engine.h"

namespace jester {

// Mock ASR engine for testing without real models
class MockASREngine : public IASREngine {
public:
    MockASREngine();
    ~MockASREngine() override;
    
    bool Initialize(const std::string& model_path) override;
    void Shutdown() override;
    
    ASRResult Recognize(const float* audio_samples, size_t sample_count) override;
    
    bool IsReady() const override { return initialized_; }
    std::string GetEngineName() const override { return "Mock ASR"; }
    std::string GetModelInfo() const override { return "Mock (Test Phrases)"; }
    
    bool SetLanguage(const std::string& language_code) override;
    std::vector<std::string> GetSupportedLanguages() const override;
    
    // Mock-specific: Set test phrases
    void SetTestPhrases(const std::vector<std::string>& phrases);
    void SetSimulatedLatency(int milliseconds);
    
private:
    bool initialized_;
    std::string language_code_;
    std::vector<std::string> test_phrases_;
    int current_phrase_index_;
    int simulated_latency_ms_;
};

} // namespace jester
