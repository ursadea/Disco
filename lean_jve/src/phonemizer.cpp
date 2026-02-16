#include "lean_jve/phonemizer.h"
#include <algorithm>
#include <cctype>
#include <sstream>

namespace LeanJVE {

Phonemizer::Phonemizer() 
    : bosId_(0),
      eosId_(1),
      padId_(2)
{
    InitializePhonemeMap();
    InitializeLetterMap();
}

void Phonemizer::InitializePhonemeMap() {
    // Basic English phoneme set (IPA-like)
    // This is a simplified mapping for Piper models
    
    // Vowels
    phonemeToId_["_"] = 0;    // silence/pause
    phonemeToId_["^"] = 1;    // BOS/EOS
    phonemeToId_["a"] = 3;    // "ah" as in "father"
    phonemeToId_["e"] = 4;    // "eh" as in "bed"
    phonemeToId_["i"] = 5;    // "ee" as in "see"
    phonemeToId_["o"] = 6;    // "oh" as in "go"
    phonemeToId_["u"] = 7;    // "oo" as in "boot"
    
    // Consonants
    phonemeToId_["b"] = 8;
    phonemeToId_["d"] = 9;
    phonemeToId_["f"] = 10;
    phonemeToId_["g"] = 11;
    phonemeToId_["h"] = 12;
    phonemeToId_["j"] = 13;
    phonemeToId_["k"] = 14;
    phonemeToId_["l"] = 15;
    phonemeToId_["m"] = 16;
    phonemeToId_["n"] = 17;
    phonemeToId_["p"] = 18;
    phonemeToId_["r"] = 19;
    phonemeToId_["s"] = 20;
    phonemeToId_["t"] = 21;
    phonemeToId_["v"] = 22;
    phonemeToId_["w"] = 23;
    phonemeToId_["y"] = 24;
    phonemeToId_["z"] = 25;
    
    // Digraphs and special sounds
    phonemeToId_["ch"] = 26;   // "ch" in "chair"
    phonemeToId_["sh"] = 27;   // "sh" in "ship"
    phonemeToId_["th"] = 28;   // "th" in "think"
    phonemeToId_["ng"] = 29;   // "ng" in "sing"
}

void Phonemizer::InitializeLetterMap() {
    // Basic letter-to-phoneme mapping (English)
    // This is simplified - real G2P (grapheme-to-phoneme) is complex
    
    letterToPhoneme_['a'] = "a";
    letterToPhoneme_['b'] = "b";
    letterToPhoneme_['c'] = "k";  // simplified
    letterToPhoneme_['d'] = "d";
    letterToPhoneme_['e'] = "e";
    letterToPhoneme_['f'] = "f";
    letterToPhoneme_['g'] = "g";
    letterToPhoneme_['h'] = "h";
    letterToPhoneme_['i'] = "i";
    letterToPhoneme_['j'] = "j";
    letterToPhoneme_['k'] = "k";
    letterToPhoneme_['l'] = "l";
    letterToPhoneme_['m'] = "m";
    letterToPhoneme_['n'] = "n";
    letterToPhoneme_['o'] = "o";
    letterToPhoneme_['p'] = "p";
    letterToPhoneme_['q'] = "k";
    letterToPhoneme_['r'] = "r";
    letterToPhoneme_['s'] = "s";
    letterToPhoneme_['t'] = "t";
    letterToPhoneme_['u'] = "u";
    letterToPhoneme_['v'] = "v";
    letterToPhoneme_['w'] = "w";
    letterToPhoneme_['x'] = "k";  // "ks" simplified
    letterToPhoneme_['y'] = "y";
    letterToPhoneme_['z'] = "z";
}

std::string Phonemizer::PreprocessText(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    
    for (char c : text) {
        if (std::isalpha(c)) {
            result += std::tolower(c);
        } else if (std::isspace(c)) {
            result += ' ';
        }
        // Skip punctuation
    }
    
    return result;
}

std::vector<std::string> Phonemizer::WordToPhonemes(const std::string& word) {
    std::vector<std::string> phonemes;
    
    if (word.empty()) {
        return phonemes;
    }
    
    // Very simplified phoneme conversion
    // Real implementation would use dictionary + rules
    
    for (size_t i = 0; i < word.length(); ++i) {
        char c = word[i];
        
        // Check for digraphs first
        if (i + 1 < word.length()) {
            std::string digraph = std::string(1, c) + word[i+1];
            
            if (digraph == "ch") {
                phonemes.push_back("ch");
                i++;
                continue;
            } else if (digraph == "sh") {
                phonemes.push_back("sh");
                i++;
                continue;
            } else if (digraph == "th") {
                phonemes.push_back("th");
                i++;
                continue;
            } else if (digraph == "ng") {
                phonemes.push_back("ng");
                i++;
                continue;
            }
        }
        
        // Single letter mapping
        if (letterToPhoneme_.count(c)) {
            phonemes.push_back(letterToPhoneme_[c]);
        }
    }
    
    return phonemes;
}

std::vector<int64_t> Phonemizer::TextToPhonemeIds(const std::string& text) {
    std::vector<int64_t> ids;
    
    // Add BOS token
    ids.push_back(bosId_);
    
    // Preprocess text
    std::string processed = PreprocessText(text);
    
    // Split into words
    std::istringstream iss(processed);
    std::string word;
    
    while (iss >> word) {
        // Convert word to phonemes
        auto phonemes = WordToPhonemes(word);
        
        // Convert phonemes to IDs
        for (const auto& phoneme : phonemes) {
            if (phonemeToId_.count(phoneme)) {
                ids.push_back(phonemeToId_[phoneme]);
            }
        }
        
        // Add pause between words
        ids.push_back(phonemeToId_["_"]);
    }
    
    // Add EOS token
    ids.push_back(eosId_);
    
    return ids;
}

} // namespace LeanJVE
