#pragma once

#include "conversation/intent.h"
#include <regex>
#include <vector>
#include <functional>
#include <memory>

namespace jester {

class PatternMatcher {
public:
    struct Pattern {
        std::regex regex;
        Intent::Type intent_type;
        std::function<std::unique_ptr<Intent>(const std::smatch&)> extractor;
        float priority;  // Higher priority patterns checked first
        std::string description;  // For debugging/logging
        
        Pattern() : priority(0.5f) {}
    };
    
    PatternMatcher() = default;
    ~PatternMatcher() = default;
    
    // Register a pattern
    void RegisterPattern(const Pattern& pattern);
    void RegisterPattern(Pattern&& pattern);
    
    // Match text against all patterns, return best match
    std::unique_ptr<Intent> Match(const std::string& text) const;
    
    // Get all matching patterns (for debugging)
    std::vector<std::unique_ptr<Intent>> MatchAll(const std::string& text) const;
    
    // Clear all patterns
    void Clear();
    
    // Get pattern count
    size_t GetPatternCount() const { return patterns_.size(); }
    
private:
    std::vector<Pattern> patterns_;
    
    // Helper to normalize text for matching
    std::string NormalizeText(const std::string& text) const;
};

// Pattern builder helpers
namespace patterns {
    
    // Create a simple command pattern
    PatternMatcher::Pattern CreateCommandPattern(
        const std::string& regex_str,
        const std::string& command_name,
        float confidence = 0.9f,
        float priority = 1.0f
    );
    
    // Create a command pattern with parameter extraction
    PatternMatcher::Pattern CreateCommandPatternWithParams(
        const std::string& regex_str,
        const std::string& command_name,
        const std::map<int, std::string>& param_mapping,  // capture group -> param name
        float confidence = 0.9f,
        float priority = 1.0f
    );
    
    // Create a confirmation pattern
    PatternMatcher::Pattern CreateConfirmationPattern(
        const std::string& regex_str,
        float confidence = 1.0f,
        float priority = 1.0f
    );
    
    // Create a negation pattern
    PatternMatcher::Pattern CreateNegationPattern(
        const std::string& regex_str,
        float confidence = 1.0f,
        float priority = 1.0f
    );
    
} // namespace patterns

} // namespace jester
