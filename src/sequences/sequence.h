#pragma once

#include <string>
#include <vector>
#include <memory>
#include <nlohmann/json.hpp>

namespace disco {

/**
 * @brief Type of action in a sequence step
 */
enum class SequenceStepType {
    TTS,        // Speak text via TTS
    BIOS,       // Send DCS-BIOS command
    DELAY       // Wait for specified time
};

/**
 * @brief A single step in an automated sequence
 */
struct SequenceStep {
    SequenceStepType type;
    
    // For TTS steps
    std::string text;
    
    // For BIOS steps
    std::string bios_id;
    int bios_value;
    
    // Delay after this step completes (milliseconds)
    int delay_after_ms;
    
    // Human-readable description for UI/logging
    std::string description() const;
    
    // Parse from JSON
    static SequenceStep FromJson(const nlohmann::json& j);
};

/**
 * @brief An automated sequence of commands
 */
struct Sequence {
    std::string id;
    std::string display_name;
    std::string trigger_phrase;
    std::vector<SequenceStep> steps;
    
    // Parse from JSON file
    static Sequence FromJson(const nlohmann::json& j);
    static std::vector<Sequence> LoadFromFile(const std::string& filepath);
};

} // namespace disco
