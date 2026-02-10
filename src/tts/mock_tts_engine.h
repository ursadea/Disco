#pragma once

#include "tts/tts_engine.h"
#include <map>
#include <cmath>

namespace jester {

// Mock TTS engine for testing without Piper
class MockTTSEngine : public ITTSEngine {
public:
    MockTTSEngine();
    ~MockTTSEngine() override;
    
    bool Initialize(const std::string& model_path) override;
    void Shutdown() override;
    
    TTSResult Synthesize(const TTSRequest& request) override;
    
    bool IsReady() const override { return initialized_; }
    std::string GetEngineName() const override { return "Mock TTS"; }
    
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path) override;
    std::vector<std::string> GetAvailableVoices() const override;
    bool SetDefaultVoice(const std::string& voice_id) override;
    
    // Mock-specific: Set simulated latency
    void SetSimulatedLatency(int milliseconds);
    
private:
    std::vector<float> GenerateToneAudio(const std::string& text, int sample_rate);
    
    bool initialized_;
    std::map<std::string, std::string> voices_;  // voice_id -> description
    std::string default_voice_;
    int simulated_latency_ms_;
};

} // namespace jester
