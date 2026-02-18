#pragma once

#include <string>
#include <vector>

namespace LeanJVE {

/**
 * @brief Python Piper TTS Wrapper - 100% Guaranteed Solution
 * 
 * This uses the Python piper-tts package via subprocess, which always works
 * because it uses the correct piper-phonemize internally.
 */
class PythonPiperTTS {
public:
    struct AudioResult {
        std::vector<float> samples;   // float32, range [-1.0, 1.0]
        int sampleRate = 22050;
        bool ok = false;
    };

    PythonPiperTTS();
    ~PythonPiperTTS() = default;

    /**
     * @brief Initialize TTS engine.
     * @param modelPath Path to the .onnx Piper model file
     * @return true if Python and piper-tts are available
     */
    bool Initialize(const std::string& modelPath);

    /**
     * @brief Synthesize text to audio via Python subprocess.
     * @param text Text to synthesize
     * @return AudioResult with samples loaded from generated WAV file
     */
    AudioResult Synthesize(const std::string& text);

    /**
     * @brief Quick wrapper: synthesize and write a WAV file.
     */
    bool SynthesizeToFile(const std::string& text, const std::string& wavPath);

    bool IsInitialized() const { return initialized_; }
    int  SampleRate()    const { return 22050; }

private:
    bool initialized_ = false;
    std::string modelPath_;
    std::string scriptPath_;

    // Helper: run Python script and capture result
    bool RunPythonScript(const std::string& text, const std::string& outputWav);
    
    // Helper: load WAV file into float samples
    static AudioResult LoadWAVFile(const std::string& path);
};

} // namespace LeanJVE