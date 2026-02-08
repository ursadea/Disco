#pragma once

#include "conversation/intent.h"
#include "conversation/pattern_matcher.h"
#include "conversation/conversation_context.h"
#include <memory>
#include <string>

namespace jester {

class IntentResolver {
public:
    IntentResolver(PatternMatcher& matcher, ConversationContext& context);
    ~IntentResolver() = default;
    
    // Resolve text to intent
    std::unique_ptr<Intent> Resolve(const std::string& text);
    
    // Resolve with explicit ASR confidence
    std::unique_ptr<Intent> Resolve(const std::string& text, float asr_confidence);
    
    // Add aircraft-specific patterns
    void LoadPatterns(const std::string& aircraft_module);
    
    // Add mode-specific patterns
    void SetActiveMode(const std::string& mode_name);
    
    // Configuration
    void SetMinimumConfidence(float confidence) { min_confidence_ = confidence; }
    float GetMinimumConfidence() const { return min_confidence_; }
    
private:
    PatternMatcher& pattern_matcher_;
    ConversationContext& context_;
    
    float min_confidence_;
    
    // Context-aware enhancement
    std::unique_ptr<Intent> ApplyContext(std::unique_ptr<Intent> intent);
    
    // Disambiguation (for future enhancement)
    std::unique_ptr<Intent> DisambiguateIfNeeded(std::unique_ptr<Intent> intent);
    
    // Adjust confidence based on context
    float AdjustConfidence(const Intent* intent, float base_confidence) const;
};

} // namespace jester
