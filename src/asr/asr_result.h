#pragma once

#include <string>
#include <chrono>
#include <vector>

namespace jester {

// ASR recognition result
struct ASRResult {
    std::string text;
    float confidence;  // 0.0 - 1.0
    std::chrono::milliseconds processing_time;
    std::vector<std::pair<std::string, float>> alternatives;  // Alternative transcriptions
    
    ASRResult() 
        : confidence(0.0f)
        , processing_time(0) {
    }
    
    bool IsValid() const { 
        return confidence > 0.0f && !text.empty(); 
    }
    
    bool IsHighConfidence(float threshold = 0.7f) const {
        return confidence >= threshold;
    }
};

} // namespace jester
