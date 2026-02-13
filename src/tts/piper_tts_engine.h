#pragma once

// NOTE: This file requires ONNX Runtime to compile
// For now, we'll use conditional compilation until ONNX Runtime is available
#ifdef JESTER_HAS_ONNX

#include "tts/tts_engine.h"
#include <onnxruntime_cxx_api.h>
#include <memory>
#include <map>

namespace jester {

class PiperTTSEngine : public ITTSEngine {
public:
    PiperTTSEngine();
    ~PiperTTSEngine() override;

    // Interface implementation
    bool Initialize(const std::string& model_dir) override;
    void Shutdown() override;
    TTSResult Synthesize(const TTSRequest& request) override;
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path) override;
    bool SetDefaultVoice(const std::string& voice_id) override;
    std::vector<std::string> GetAvailableVoices() const override;
    std::string GetEngineName() const override { return "Piper"; }
    bool IsReady() const override { return env_ != nullptr; }
    
private:
    struct VoiceModel {
        std::unique_ptr<Ort::Session> session;
        std::string name;
        int sample_rate = 22050;
        bool loaded = false;
    };
    
    // ONNX Runtime environment
    std::unique_ptr<Ort::Env> env_;
    
    // Loaded voice models
    std::map<std::string, VoiceModel> voices_;
    std::string default_voice_;
    
    // Helper methods
    std::vector<float> TextToPhonemes(const std::string& text);
    std::vector<float> PhonemesToAudio(const std::vector<float>& phonemes,
                                       const VoiceModel& voice);
};

} // namespace jester

#endif // JESTER_HAS_ONNX
