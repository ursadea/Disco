#pragma once

#include <string>
#include <vector>
#include <unordered_map>

namespace LeanJVE {

/**
 * @brief Custom phonemizer for Piper TTS
 * 
 * Converts text to phoneme IDs compatible with Piper VITS model.
 * Uses simplified English phoneme mapping.
 */
class Phonemizer {
public:
    Phonemizer();
    ~Phonemizer() = default;

    /**
     * @brief Convert text to phoneme ID sequence
     * @param text Input text (e.g., "gear down")
     * @return Vector of phoneme IDs for TTS model
     */
    std::vector<int64_t> TextToPhonemeIds(const std::string& text);

    /**
     * @brief Get BOS (Begin of Sequence) token ID
     */
    int64_t GetBosId() const { return bosId_; }

    /**
     * @brief Get EOS (End of Sequence) token ID
     */
    int64_t GetEosId() const { return eosId_; }

private:
    // Phoneme mapping tables
    std::unordered_map<std::string, int64_t> phonemeToId_;
    std::unordered_map<char, std::string> letterToPhoneme_;
    
    // Special tokens
    int64_t bosId_;  // Begin of sequence
    int64_t eosId_;  // End of sequence
    int64_t padId_;  // Padding
    
    /**
     * @brief Initialize phoneme mapping table
     */
    void InitializePhonemeMap();
    
    /**
     * @brief Initialize letter-to-phoneme mapping (basic version)
     */
    void InitializeLetterMap();
    
    /**
     * @brief Convert word to phonemes (simplified)
     */
    std::vector<std::string> WordToPhonemes(const std::string& word);
    
    /**
     * @brief Preprocess text (lowercase, remove punctuation)
     */
    std::string PreprocessText(const std::string& text);
};

} // namespace LeanJVE
