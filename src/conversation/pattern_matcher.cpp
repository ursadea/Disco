#include "conversation/pattern_matcher.h"
#include <algorithm>
#include <cctype>

namespace jester {

void PatternMatcher::RegisterPattern(const Pattern& pattern) {
    patterns_.push_back(pattern);
    
    // Sort by priority (highest first)
    std::sort(patterns_.begin(), patterns_.end(),
        [](const Pattern& a, const Pattern& b) {
            return a.priority > b.priority;
        });
}

void PatternMatcher::RegisterPattern(Pattern&& pattern) {
    patterns_.push_back(std::move(pattern));
    
    // Sort by priority (highest first)
    std::sort(patterns_.begin(), patterns_.end(),
        [](const Pattern& a, const Pattern& b) {
            return a.priority > b.priority;
        });
}

std::unique_ptr<Intent> PatternMatcher::Match(const std::string& text) const {
    std::string normalized = NormalizeText(text);
    
    // Try each pattern in priority order
    for (const auto& pattern : patterns_) {
        std::smatch match;
        if (std::regex_search(normalized, match, pattern.regex)) {
            // Pattern matched, extract intent
            try {
                auto intent = pattern.extractor(match);
                if (intent) {
                    intent->raw_text = text;
                    return intent;
                }
            }
            catch (...) {
                // Extractor failed, continue to next pattern
                continue;
            }
        }
    }
    
    // No match found
    auto unknown = std::make_unique<Intent>();
    unknown->type = Intent::Type::UNKNOWN;
    unknown->raw_text = text;
    unknown->confidence = 0.0f;
    return unknown;
}

std::vector<std::unique_ptr<Intent>> PatternMatcher::MatchAll(const std::string& text) const {
    std::vector<std::unique_ptr<Intent>> results;
    std::string normalized = NormalizeText(text);
    
    for (const auto& pattern : patterns_) {
        std::smatch match;
        if (std::regex_search(normalized, match, pattern.regex)) {
            try {
                auto intent = pattern.extractor(match);
                if (intent) {
                    intent->raw_text = text;
                    results.push_back(std::move(intent));
                }
            }
            catch (...) {
                // Extractor failed, skip
                continue;
            }
        }
    }
    
    return results;
}

void PatternMatcher::Clear() {
    patterns_.clear();
}

std::string PatternMatcher::NormalizeText(const std::string& text) const {
    std::string normalized = text;

    // Convert to lowercase
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    // Trim leading/trailing whitespace
    size_t start = normalized.find_first_not_of(" \t\n\r");
    size_t end = normalized.find_last_not_of(" \t\n\r");

    if (start == std::string::npos) {
        return "";
    }

    return normalized.substr(start, end - start + 1);
}

// Pattern builder helpers
namespace patterns {

PatternMatcher::Pattern CreateCommandPattern(
    const std::string& regex_str,
    const std::string& command_name,
    float confidence,
    float priority)
{
    PatternMatcher::Pattern pattern;
    pattern.regex = std::regex(regex_str, std::regex::icase);
    pattern.intent_type = Intent::Type::COMMAND;
    pattern.priority = priority;
    pattern.description = "Command: " + command_name;
    
    pattern.extractor = [command_name, confidence](const std::smatch&) {
        auto intent = std::make_unique<CommandIntent>();
        intent->command_name = command_name;
        intent->confidence = confidence;
        return intent;
    };
    
    return pattern;
}

PatternMatcher::Pattern CreateCommandPatternWithParams(
    const std::string& regex_str,
    const std::string& command_name,
    const std::map<int, std::string>& param_mapping,
    float confidence,
    float priority)
{
    PatternMatcher::Pattern pattern;
    pattern.regex = std::regex(regex_str, std::regex::icase);
    pattern.intent_type = Intent::Type::COMMAND;
    pattern.priority = priority;
    pattern.description = "Command with params: " + command_name;
    
    pattern.extractor = [command_name, param_mapping, confidence](const std::smatch& match) {
        auto intent = std::make_unique<CommandIntent>();
        intent->command_name = command_name;
        intent->confidence = confidence;
        
        // Extract parameters from capture groups
        for (const auto& [group_idx, param_name] : param_mapping) {
            if (group_idx < static_cast<int>(match.size()) && match[group_idx].matched) {
                intent->parameters[param_name] = match[group_idx].str();
            }
        }
        
        return intent;
    };
    
    return pattern;
}

PatternMatcher::Pattern CreateConfirmationPattern(
    const std::string& regex_str,
    float confidence,
    float priority)
{
    PatternMatcher::Pattern pattern;
    pattern.regex = std::regex(regex_str, std::regex::icase);
    pattern.intent_type = Intent::Type::CONFIRMATION;
    pattern.priority = priority;
    pattern.description = "Confirmation";
    
    pattern.extractor = [confidence](const std::smatch&) {
        auto intent = std::make_unique<Intent>();
        intent->type = Intent::Type::CONFIRMATION;
        intent->confidence = confidence;
        return intent;
    };
    
    return pattern;
}

PatternMatcher::Pattern CreateNegationPattern(
    const std::string& regex_str,
    float confidence,
    float priority)
{
    PatternMatcher::Pattern pattern;
    pattern.regex = std::regex(regex_str, std::regex::icase);
    pattern.intent_type = Intent::Type::NEGATION;
    pattern.priority = priority;
    pattern.description = "Negation";
    
    pattern.extractor = [confidence](const std::smatch&) {
        auto intent = std::make_unique<Intent>();
        intent->type = Intent::Type::NEGATION;
        intent->confidence = confidence;
        return intent;
    };
    
    return pattern;
}

} // namespace patterns

} // namespace jester
