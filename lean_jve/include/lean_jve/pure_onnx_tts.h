#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <onnxruntime_cxx_api.h>
#include "espeak_phonemizer.h"

namespace LeanJVE {

/**
 * @brief Pure ONNX TTS Engine
 * 
 * Direct ONNX Runtime inference with Piper VITS model.
 * No framework overhead, maximum control.
 */
class PureOnnxTTS {
public:
    PureOnnxTTS();
    ~PureOnnxTTS();

    /**
     * @brief Initialize TTS with model
     * @param modelPath Path to .onnx model
     * @param configPath Path to .onnx.json config
     * @param espeakDataPath Path to espeak-ng-data directory
     */
    bool Initialize(const std::string& modelPath, 
                   const std::string& configPath,
                   const std::string& espeakDataPath = "");

    /**
     * @brief Synthesize text to audio
     * @param text Input text
     * @param outAudio Output audio (float32, range -1.0 to 1.0)
     * @param sampleRate Output sample rate
     * @return true if successful
     */
    bool Synthesize(const std::string& text,
                   std::vector<float>& outAudio,
                   int& sampleRate);

    /**
     * @brief Test inference by providing raw phoneme ID sequence (bypass G2P)
     */
    bool TestRawIds(const std::vector<int64_t>& ids,
                    std::vector<float>& outAudio,
                    int& sampleRate);

    bool IsInitialized() const { return initialized_; }

private:
    // ONNX Runtime components
    std::unique_ptr<Ort::Env> env_;
    std::unique_ptr<Ort::Session> session_;
    Ort::SessionOptions sessionOptions_;
    Ort::AllocatorWithDefaultOptions allocator_;

    // eSpeak-ng phonemizer
    std::unique_ptr<ESpeakPhonemizer> phonemizer_;

    // Phoneme map (Unicode-aware)
    std::unordered_map<std::u32string, int64_t> phonemeMapU32_;
    int maxTokenLen_;
    int64_t bosId_;
    int64_t eosId_;
    int64_t padId_;

    // Model configuration
    int sampleRate_;
    float noiseScale_;
    float lengthScale_;
    float noiseW_;
    std::string phonemeType_;

    bool initialized_;

    // Text processing
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);
    std::vector<int64_t> GetPhonemeIds(const std::string& text);
    int64_t GetPadId() const { return padId_; }

    // Run inference with custom input length and length_scale (for experiments)
    bool RunInferenceWithParams(const std::vector<int64_t>& phonemeIds,
                                int64_t inputLengthOverride,
                                float lengthScaleOverride,
                                std::vector<float>& audio);
    bool RunInferenceWithAllParams(const std::vector<int64_t>& phonemeIds,
                                   int64_t inputLengthOverride,
                                   float lengthScaleOverride,
                                   float noiseScaleOverride,
                                   float noiseWOverride,
                                   std::vector<float>& audio);

    // ONNX inference
    bool RunInference(const std::vector<int64_t>& phonemeIds,
                     std::vector<float>& audio);

    // Config loading
    bool LoadConfig(const std::string& configPath);

    // Compare loaded phoneme map with model JSON and print differences
    void ComparePhonemeMapWithJson(const std::string& configPath);
};

} // namespace LeanJVE
