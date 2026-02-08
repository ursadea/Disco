#pragma once

#include <string>
#include <unordered_map>
#include <map>
#include <vector>
#include <cstdint>
#include <nlohmann/json.hpp>

namespace jester {

struct ControlDefinition {
    std::string name;
    uint16_t address;
    uint16_t mask;
    std::string type;  // "set_state", "variable", "action", "fixed_step"
    std::map<std::string, std::string> values;  // Named values (e.g., "UP": "0", "DOWN": "1")
    int min_value;
    int max_value;
    std::string description;
    
    ControlDefinition()
        : address(0)
        , mask(0xFFFF)
        , min_value(0)
        , max_value(65535) {}
};

class ControlDefinitions {
public:
    ControlDefinitions() = default;
    ~ControlDefinitions() = default;
    
    // Load from JSON file
    bool LoadFromFile(const std::string& filepath);
    
    // Load from JSON object
    bool LoadFromJSON(const nlohmann::json& json);
    
    // Query controls
    const ControlDefinition* GetControl(const std::string& name) const;
    bool HasControl(const std::string& name) const;
    std::vector<std::string> GetControlNames() const;
    
    // Validate control command
    bool ValidateCommand(const std::string& control, const std::string& value, 
                        std::string& error_message) const;
    
    // Get error message
    std::string GetLastError() const { return last_error_; }
    
    // Clear all definitions
    void Clear();
    
    // Statistics
    size_t GetControlCount() const { return controls_.size(); }
    
private:
    ControlDefinition ParseControlDefinition(const std::string& name, 
                                            const nlohmann::json& json);
    
    std::unordered_map<std::string, ControlDefinition> controls_;
    std::string last_error_;
};

} // namespace jester
