#pragma once

#include "conversation/pattern_matcher.h"
#include <string>
#include <nlohmann/json.hpp>

namespace jester {

class PatternLoader {
public:
    PatternLoader() = default;
    ~PatternLoader() = default;
    
    // Load patterns from JSON file
    bool LoadFromFile(PatternMatcher& matcher, const std::string& filepath);
    
    // Load patterns from JSON object
    bool LoadFromJSON(PatternMatcher& matcher, const nlohmann::json& json);
    
    // Get error message if load failed
    std::string GetLastError() const { return last_error_; }
    
private:
    std::string last_error_;
    
    // Convert JSON pattern definition to Pattern object
    PatternMatcher::Pattern JSONToPattern(const nlohmann::json& json);
    
    // Parse parameter mapping
    std::map<int, std::string> ParseParamMapping(const nlohmann::json& json);
    
    // Parse parameter transformations
    std::map<std::string, std::string> ParseParamTransform(const nlohmann::json& json);
};

} // namespace jester
