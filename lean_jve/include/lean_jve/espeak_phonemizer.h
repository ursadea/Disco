#pragma once

#include <string>
#include <vector>
#include <memory>

namespace LeanJVE {

/**
 * @brief eSpeak-ng phonemizer wrapper
 * 
 * Uses eSpeak-ng DLL to convert text to IPA phonemes.
 * No framework overhead, just the DLL.
 */
class ESpeakPhonemizer {
public:
    ESpeakPhonemizer();
    ~ESpeakPhonemizer();

    /**
     * @brief Initialize eSpeak-ng
     * @param dataPath Path to espeak-ng-data directory
     * @return true if successful
     */
    bool Initialize(const std::string& dataPath = "");

    /**
     * @brief Convert text to IPA phonemes
     * @param text Input text
     * @return IPA phoneme string
     */
    std::string TextToPhonemes(const std::string& text);

    /**
     * @brief Collect phonemes as individual UTF-8 strings (one codepoint each)
     * Uses an event-based espeak synth callback to gather phoneme events.
     */
    std::vector<std::string> GetPhonemeCodepoints(const std::string& text);

    /**
     * @brief Set voice (e.g., "en-us", "en-gb")
     */
    void SetVoice(const std::string& voice);

    bool IsInitialized() const { return initialized_; }

private:
    bool initialized_;
    std::string dataPath_;
};

} // namespace LeanJVE
