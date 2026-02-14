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

        // Model metadata
        std::string input_name;   // ONNX input tensor name (first)
        std::string output_name;  // ONNX output tensor name (first)
        std::vector<std::string> all_input_names;  // All input names
        std::vector<std::string> all_output_names; // All output names

        // Phoneme mappings
        std::map<std::string, int64_t> phoneme_to_id;
        std::map<int64_t, std::string> id_to_phoneme;

        // Inference parameters
        float noise_scale = 0.667f;
        float length_scale = 1.0f;
        float noise_w = 0.8f;

        // Special phoneme IDs
        int64_t pad_id = 0;      // Padding
        int64_t bos_id = 1;      // Beginning of sentence
        int64_t eos_id = 2;      // End of sentence
        int64_t space_id = 3;    // Word separator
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
    bool LoadVoiceConfig(const std::string& config_path, VoiceModel& voice);
    std::wstring ConvertToWideString(const std::string& str);

    // Text processing helpers
    std::string NormalizeText(const std::string& text);
    std::string ToLowercase(const std::string& text);
    std::string RemoveExtraWhitespace(const std::string& text);
    std::string ExpandNumbers(const std::string& text);
    std::string ExpandAbbreviations(const std::string& text);

    // G2P helpers
    std::string TextToPhonemeString(const std::string& text, const VoiceModel& voice);
    std::vector<int64_t> PhonemeStringToIDs(const std::string& phoneme_str, 
                                             const VoiceModel& voice);
    std::string WordToPhonemes(const std::string& word);
    std::vector<std::string> SplitWords(const std::string& text);
};

} // namespace jester

#endif // JESTER_HAS_ONNX
