#include "core/config_manager.h"
#include <fstream>
#include <sstream>

namespace jester {

bool ConfigManager::Load(const std::string& filepath) {
    std::unique_lock lock(mutex_);
    
    filepath_ = filepath;
    
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return false;
    }
    
    try {
        file >> config_;
        loaded_ = true;
        return Validate();
    }
    catch (const nlohmann::json::exception&) {
        loaded_ = false;
        return false;
    }
}

bool ConfigManager::Save(const std::string& filepath) {
    std::shared_lock lock(mutex_);
    
    std::ofstream file(filepath.empty() ? filepath_ : filepath);
    if (!file.is_open()) {
        return false;
    }
    
    try {
        file << config_.dump(2); // Pretty print with 2-space indent
        return true;
    }
    catch (const nlohmann::json::exception&) {
        return false;
    }
}

bool ConfigManager::Reload() {
    return Load(filepath_);
}

bool ConfigManager::Validate() const {
    // Check required top-level keys
    if (!config_.contains("application") ||
        !config_.contains("audio") ||
        !config_.contains("asr") ||
        !config_.contains("tts") ||
        !config_.contains("dcs") ||
        !config_.contains("aircraft") ||
        !config_.contains("modes")) {
        return false;
    }
    
    // Validate specific values
    auto sample_rate = Get<int>("audio.sample_rate", 0);
    if (sample_rate < 8000 || sample_rate > 48000) {
        return false;
    }
    
    return true;
}

nlohmann::json ConfigManager::GetNestedValue(const std::string& key) const {
    auto parts = SplitKey(key);
    nlohmann::json current = config_;
    
    for (const auto& part : parts) {
        if (!current.contains(part)) {
            return nlohmann::json(); // Return null
        }
        current = current[part];
    }
    
    return current;
}

void ConfigManager::SetNestedValue(const std::string& key, const nlohmann::json& value) {
    auto parts = SplitKey(key);
    nlohmann::json* current = &config_;
    
    for (size_t i = 0; i < parts.size() - 1; ++i) {
        if (!current->contains(parts[i])) {
            (*current)[parts[i]] = nlohmann::json::object();
        }
        current = &(*current)[parts[i]];
    }
    
    (*current)[parts.back()] = value;
}

std::vector<std::string> ConfigManager::SplitKey(const std::string& key) const {
    std::vector<std::string> parts;
    std::stringstream ss(key);
    std::string part;
    
    while (std::getline(ss, part, '.')) {
        parts.push_back(part);
    }
    
    return parts;
}

} // namespace jester
