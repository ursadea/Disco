#include "dcs/control_definitions.h"
#include <fstream>
#include <iostream>

namespace jester {

bool ControlDefinitions::LoadFromFile(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        last_error_ = "Failed to open file: " + filepath;
        return false;
    }
    
    try {
        nlohmann::json json;
        file >> json;
        return LoadFromJSON(json);
    }
    catch (const nlohmann::json::exception& e) {
        last_error_ = std::string("JSON parse error: ") + e.what();
        return false;
    }
}

bool ControlDefinitions::LoadFromJSON(const nlohmann::json& json) {
    if (!json.contains("controls") || !json["controls"].is_object()) {
        last_error_ = "JSON must contain 'controls' object";
        return false;
    }
    
    const auto& controls_json = json["controls"];
    int loaded_count = 0;
    
    for (auto it = controls_json.begin(); it != controls_json.end(); ++it) {
        try {
            std::string name = it.key();
            auto control_def = ParseControlDefinition(name, it.value());
            controls_[name] = control_def;
            loaded_count++;
        }
        catch (const std::exception& e) {
            std::cerr << "[ControlDefinitions] Warning: Failed to load control " 
                      << it.key() << ": " << e.what() << "\n";
        }
    }
    
    std::cout << "[ControlDefinitions] Loaded " << loaded_count << " control definitions\n";
    return loaded_count > 0;
}

ControlDefinition ControlDefinitions::ParseControlDefinition(const std::string& name,
                                                             const nlohmann::json& json) {
    ControlDefinition def;
    def.name = name;
    
    // Required: address
    if (!json.contains("address")) {
        throw std::runtime_error("Missing 'address' field");
    }
    
    // Parse address (can be hex string or integer)
    if (json["address"].is_string()) {
        std::string addr_str = json["address"].get<std::string>();
        def.address = static_cast<uint16_t>(std::stoi(addr_str, nullptr, 16));
    } else {
        def.address = json["address"].get<uint16_t>();
    }
    
    // Optional: mask
    if (json.contains("mask")) {
        if (json["mask"].is_string()) {
            std::string mask_str = json["mask"].get<std::string>();
            def.mask = static_cast<uint16_t>(std::stoi(mask_str, nullptr, 16));
        } else {
            def.mask = json["mask"].get<uint16_t>();
        }
    }
    
    // Optional: type
    def.type = json.value("type", "set_state");
    
    // Optional: values (for set_state type)
    if (json.contains("values") && json["values"].is_object()) {
        for (auto it = json["values"].begin(); it != json["values"].end(); ++it) {
            def.values[it.key()] = it.value().get<std::string>();
        }
    }
    
    // Optional: min/max (for variable type)
    def.min_value = json.value("min", 0);
    def.max_value = json.value("max", 65535);
    
    // Optional: description
    def.description = json.value("description", "");
    
    return def;
}

const ControlDefinition* ControlDefinitions::GetControl(const std::string& name) const {
    auto it = controls_.find(name);
    return (it != controls_.end()) ? &it->second : nullptr;
}

bool ControlDefinitions::HasControl(const std::string& name) const {
    return controls_.find(name) != controls_.end();
}

std::vector<std::string> ControlDefinitions::GetControlNames() const {
    std::vector<std::string> names;
    names.reserve(controls_.size());
    
    for (const auto& [name, _] : controls_) {
        names.push_back(name);
    }
    
    return names;
}

bool ControlDefinitions::ValidateCommand(const std::string& control, const std::string& value,
                                        std::string& error_message) const {
    const auto* def = GetControl(control);
    if (!def) {
        error_message = "Unknown control: " + control;
        return false;
    }
    
    if (def->type == "set_state") {
        // Check if value is in the allowed values
        if (!def->values.empty() && def->values.find(value) == def->values.end()) {
            error_message = "Invalid value '" + value + "' for control " + control;
            error_message += ". Valid values: ";
            for (const auto& [val_name, _] : def->values) {
                error_message += val_name + " ";
            }
            return false;
        }
    }
    else if (def->type == "variable") {
        try {
            int val = std::stoi(value);
            if (val < def->min_value || val > def->max_value) {
                error_message = "Value " + value + " out of range [" + 
                              std::to_string(def->min_value) + ", " + 
                              std::to_string(def->max_value) + "]";
                return false;
            }
        }
        catch (...) {
            error_message = "Invalid numeric value: " + value;
            return false;
        }
    }
    
    return true;
}

void ControlDefinitions::Clear() {
    controls_.clear();
}

} // namespace jester
