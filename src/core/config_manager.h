#pragma once

#include <string>
#include <mutex>
#include <shared_mutex>
#include <nlohmann/json.hpp>

namespace disco {

class ConfigManager {
public:
    ConfigManager() = default;
    ~ConfigManager() = default;

    // Prevent copying
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    bool Load(const std::string& filepath);
    bool Save(const std::string& filepath);
    bool Reload();
    bool Validate() const;

    template<typename T>
    T Get(const std::string& key, const T& default_value) const;

    template<typename T>
    bool Set(const std::string& key, const T& value);

    std::string GetFilePath() const { return filepath_; }
    bool IsLoaded() const { return loaded_; }

private:
    nlohmann::json GetNestedValue(const std::string& key) const;
    void SetNestedValue(const std::string& key, const nlohmann::json& value);
    std::vector<std::string> SplitKey(const std::string& key) const;

    nlohmann::json config_;
    std::string filepath_;
    mutable std::shared_mutex mutex_;
    bool loaded_ = false;
};

// Template implementations
template<typename T>
T ConfigManager::Get(const std::string& key, const T& default_value) const {
    std::shared_lock lock(mutex_);
    
    try {
        nlohmann::json value = GetNestedValue(key);
        if (value.is_null()) {
            return default_value;
        }
        return value.get<T>();
    }
    catch (...) {
        return default_value;
    }
}

template<typename T>
bool ConfigManager::Set(const std::string& key, const T& value) {
    std::unique_lock lock(mutex_);
    
    try {
        nlohmann::json json_value = value;
        SetNestedValue(key, json_value);
        return true;
    }
    catch (...) {
        return false;
    }
}

} // namespace disco
