#include "conversation/pattern_loader.h"
#include <fstream>
#include <iostream>

namespace jester {

bool PatternLoader::LoadFromFile(PatternMatcher& matcher, const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        last_error_ = "Failed to open file: " + filepath;
        return false;
    }
    
    try {
        nlohmann::json json;
        file >> json;
        return LoadFromJSON(matcher, json);
    }
    catch (const nlohmann::json::exception& e) {
        last_error_ = std::string("JSON parse error: ") + e.what();
        return false;
    }
}

bool PatternLoader::LoadFromJSON(PatternMatcher& matcher, const nlohmann::json& json) {
    if (!json.contains("patterns") || !json["patterns"].is_array()) {
        last_error_ = "JSON must contain 'patterns' array";
        return false;
    }
    
    int loaded_count = 0;
    const auto& patterns = json["patterns"];
    
    for (const auto& pattern_json : patterns) {
        try {
            auto pattern = JSONToPattern(pattern_json);
            matcher.RegisterPattern(std::move(pattern));
            loaded_count++;
        }
        catch (const std::exception& e) {
            std::cerr << "Warning: Failed to load pattern: " << e.what() << "\n";
            // Continue loading other patterns
        }
    }
    
    std::cout << "Loaded " << loaded_count << " patterns from JSON\n";
    return loaded_count > 0;
}

PatternMatcher::Pattern PatternLoader::JSONToPattern(const nlohmann::json& json) {
    PatternMatcher::Pattern pattern;
    
    // Required fields
    if (!json.contains("regex")) {
        throw std::runtime_error("Pattern missing 'regex' field");
    }
    if (!json.contains("intent_type")) {
        throw std::runtime_error("Pattern missing 'intent_type' field");
    }
    
    // Parse regex
    std::string regex_str = json["regex"].get<std::string>();
    pattern.regex = std::regex(regex_str, std::regex::icase);
    
    // Parse intent type
    std::string intent_type = json["intent_type"].get<std::string>();
    if (intent_type == "command") {
        pattern.intent_type = Intent::Type::COMMAND;
    } else if (intent_type == "query") {
        pattern.intent_type = Intent::Type::QUERY;
    } else if (intent_type == "confirmation") {
        pattern.intent_type = Intent::Type::CONFIRMATION;
    } else if (intent_type == "negation") {
        pattern.intent_type = Intent::Type::NEGATION;
    } else if (intent_type == "correction") {
        pattern.intent_type = Intent::Type::CORRECTION;
    } else if (intent_type == "training") {
        pattern.intent_type = Intent::Type::TRAINING;
    } else if (intent_type == "mode_switch") {
        pattern.intent_type = Intent::Type::MODE_SWITCH;
    } else {
        throw std::runtime_error("Unknown intent type: " + intent_type);
    }
    
    // Parse optional fields
    float confidence = json.value("confidence", 0.9f);
    float priority = json.value("priority", 1.0f);
    std::string description = json.value("description", "");
    
    pattern.priority = priority;
    pattern.description = description;
    
    // Create extractor based on intent type
    if (pattern.intent_type == Intent::Type::COMMAND) {
        std::string command_name = json.value("command", "unknown");
        auto param_mapping = ParseParamMapping(json);
        auto param_transform = ParseParamTransform(json);
        
        pattern.extractor = [command_name, confidence, param_mapping, param_transform]
                           (const std::smatch& match) {
            auto intent = std::make_unique<CommandIntent>();
            intent->command_name = command_name;
            intent->confidence = confidence;
            
            // Extract parameters
            for (const auto& [group_idx, param_name] : param_mapping) {
                if (group_idx < static_cast<int>(match.size()) && match[group_idx].matched) {
                    std::string value = match[group_idx].str();
                    
                    // Apply transformation if exists
                    auto transform_it = param_transform.find(value);
                    if (transform_it != param_transform.end()) {
                        value = transform_it->second;
                    }
                    
                    intent->parameters[param_name] = value;
                }
            }
            
            return intent;
        };
    }
    else if (pattern.intent_type == Intent::Type::QUERY) {
        std::string subject = json.value("subject", "unknown");
        std::string query_type_str = json.value("query_type", "state");
        
        QueryIntent::QueryType query_type = QueryIntent::QueryType::STATE;
        if (query_type_str == "procedure") query_type = QueryIntent::QueryType::PROCEDURE;
        else if (query_type_str == "capability") query_type = QueryIntent::QueryType::CAPABILITY;
        else if (query_type_str == "status") query_type = QueryIntent::QueryType::STATUS;
        
        pattern.extractor = [subject, query_type, confidence](const std::smatch&) {
            auto intent = std::make_unique<QueryIntent>();
            intent->subject = subject;
            intent->query_type = query_type;
            intent->confidence = confidence;
            return intent;
        };
    }
    else if (pattern.intent_type == Intent::Type::CONFIRMATION) {
        pattern.extractor = [confidence](const std::smatch&) {
            auto intent = std::make_unique<Intent>();
            intent->type = Intent::Type::CONFIRMATION;
            intent->confidence = confidence;
            return intent;
        };
    }
    else if (pattern.intent_type == Intent::Type::NEGATION) {
        pattern.extractor = [confidence](const std::smatch&) {
            auto intent = std::make_unique<Intent>();
            intent->type = Intent::Type::NEGATION;
            intent->confidence = confidence;
            return intent;
        };
    }
    else if (pattern.intent_type == Intent::Type::CORRECTION) {
        pattern.extractor = [confidence](const std::smatch&) {
            auto intent = std::make_unique<Intent>();
            intent->type = Intent::Type::CORRECTION;
            intent->confidence = confidence;
            return intent;
        };
    }
    else {
        // Default extractor
        pattern.extractor = [confidence, intent_type = pattern.intent_type](const std::smatch&) {
            auto intent = std::make_unique<Intent>();
            intent->type = intent_type;
            intent->confidence = confidence;
            return intent;
        };
    }
    
    return pattern;
}

std::map<int, std::string> PatternLoader::ParseParamMapping(const nlohmann::json& json) {
    std::map<int, std::string> mapping;
    
    if (!json.contains("param_mapping")) {
        return mapping;
    }
    
    const auto& param_json = json["param_mapping"];
    if (!param_json.is_object()) {
        return mapping;
    }
    
    for (auto it = param_json.begin(); it != param_json.end(); ++it) {
        try {
            int group_idx = std::stoi(it.key());
            std::string param_name = it.value().get<std::string>();
            mapping[group_idx] = param_name;
        }
        catch (...) {
            // Skip invalid entries
        }
    }
    
    return mapping;
}

std::map<std::string, std::string> PatternLoader::ParseParamTransform(const nlohmann::json& json) {
    std::map<std::string, std::string> transform;
    
    if (!json.contains("param_transform")) {
        return transform;
    }
    
    const auto& transform_json = json["param_transform"];
    if (!transform_json.is_object()) {
        return transform;
    }
    
    for (auto it = transform_json.begin(); it != transform_json.end(); ++it) {
        transform[it.key()] = it.value().get<std::string>();
    }
    
    return transform;
}

} // namespace jester
