#pragma once

#include <string>
#include <vector>
#include <functional>
#include "core/emotion_level.h"

// Forward-declare the opaque Sherpa handle so we don't need to
// expose the full c-api.h in every translation unit.
struct SherpaOnnxOfflineTts;

namespace disco {

/**
 * @brief TTS engine wrapping Sherpa-ONNX / Piper VITS.
 *
 * Usage:
 *   DiscoTTS tts;
 *   tts.Initialize("models/tts/vits-piper-en_US-joe-medium");
 *   auto audio = tts.Synthesize("gear down");
 *   // audio.samples is float32 in [-1, 1], audio.sampleRate is 22050
 */
class DiscoTTS {
public:
    struct AudioResult {
        std::vector<float> samples;   // float32, range [-1.0, 1.0]
        int sampleRate = 0;
        bool ok = false;
    };

    DiscoTTS();
    ~DiscoTTS();

    // Non-copyable
    DiscoTTS(const DiscoTTS&)            = delete;
    DiscoTTS& operator=(const DiscoTTS&) = delete;

    /**
     * @brief Initialize TTS engine.
     *
     * @param modelDir  Path to the extracted model folder, e.g.
     *                  "models/tts/vits-piper-en_US-joe-medium"
     *                  Must contain: *.onnx, tokens.txt, espeak-ng-data/
     * @param speakerId Speaker index (0 for single-speaker models like joe)
     * @param speedScale 1.0 = normal, 0.8 = slightly slower (clearer for comms)
     */
    bool Initialize(const std::string& modelDir,
                    int  speakerId  = 0,
                    float speedScale = 1.0f);

    /**
     * @brief Synthesize text to audio.
     *
     * Thread-safe after Initialize(). Each call is independent.
     */
    AudioResult Synthesize(const std::string& text);

    /**
     * @brief Quick wrapper: synthesize and write a WAV file.
     *
     * Useful for testing / pre-caching response audio.
     */
    bool SynthesizeToFile(const std::string& text,
                          const std::string& wavPath);

    bool IsInitialized() const { return tts_ != nullptr; }
    int  SampleRate()    const { return sampleRate_; }

    /**
     * @brief Set emotional register for subsequent Synthesize() calls.
     * Thread-safe; takes effect on the next call to Synthesize().
     *
     * CALM   → 0.85× speed  (measured, deliberate — emergencies / callouts)
     * NORMAL → 1.00× speed  (default)
     * URGENT → 1.20× speed  (rapid, high-energy — combat / time-critical)
     */
    void SetEmotion(EmotionLevel level);
    EmotionLevel GetEmotion() const { return emotion_; }

private:
    SherpaOnnxOfflineTts* tts_       = nullptr;
    int                   sampleRate_ = 0;
    int                   speakerId_  = 0;
    float                 speedScale_ = 1.0f;
    EmotionLevel          emotion_    = EmotionLevel::NORMAL;

    // Speed multipliers indexed by EmotionLevel
    static constexpr float kEmotionSpeeds[] = { 0.85f, 1.00f, 1.20f };

    // Helper: locate the .onnx file inside modelDir
    static std::string FindOnnxFile(const std::string& dir);

    // Helper: write PCM float32 as 16-bit WAV
    static bool WriteWAV(const std::string& path,
                         const float*       samples,
                         int                n,
                         int                sampleRate);
};

} // namespace disco