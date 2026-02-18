#pragma once

#include <string>
#include <vector>
#include <functional>

// Forward-declare the opaque Sherpa handle so we don't need to
// expose the full c-api.h in every translation unit.
struct SherpaOnnxOfflineTts;

namespace LeanJVE {

/**
 * @brief TTS engine wrapping Sherpa-ONNX / Piper VITS.
 *
 * Usage:
 *   JesterTTS tts;
 *   tts.Initialize("models/tts/vits-piper-en_US-joe-medium");
 *   auto audio = tts.Synthesize("gear down");
 *   // audio.samples is float32 in [-1, 1], audio.sampleRate is 22050
 */
class JesterTTS {
public:
    struct AudioResult {
        std::vector<float> samples;   // float32, range [-1.0, 1.0]
        int sampleRate = 0;
        bool ok = false;
    };

    JesterTTS();
    ~JesterTTS();

    // Non-copyable
    JesterTTS(const JesterTTS&)            = delete;
    JesterTTS& operator=(const JesterTTS&) = delete;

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

private:
    SherpaOnnxOfflineTts* tts_       = nullptr;
    int                   sampleRate_ = 0;
    int                   speakerId_  = 0;
    float                 speedScale_ = 1.0f;

    // Helper: locate the .onnx file inside modelDir
    static std::string FindOnnxFile(const std::string& dir);

    // Helper: write PCM float32 as 16-bit WAV
    static bool WriteWAV(const std::string& path,
                         const float*       samples,
                         int                n,
                         int                sampleRate);
};

} // namespace LeanJVE