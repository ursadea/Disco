#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace disco {

/**
 * @brief Current state of checklist execution
 */
enum class ChecklistState {
    IDLE,
    CHALLENGE_PLAYED,      // TTS spoke the challenge, waiting for response
    LISTENING_FOR_ANSWER,  // ASR is hot, watching for keywords
    ITEM_COMPLETE,         // Correct response heard, advancing
    COMPLETE,              // All items done
    ABORTED                // User said 'stop checklist'
};

/**
 * @brief A single challenge-response item in a checklist
 */
struct ChecklistItem {
    std::string challenge;                    // What TTS speaks: "Gear?"
    std::vector<std::string> valid_responses; // Accepted answers: ["Down", "Check", "Three green"]
    std::string confirmation;                 // What TTS speaks after success: "Gear, down."
    int timeout_sec = 10;                     // How long to wait before repeating
    
    // Parse from JSON
    static ChecklistItem FromJson(const nlohmann::json& j);
};

/**
 * @brief A voice checklist with challenge-response items
 */
struct Checklist {
    std::string id;
    std::string display_name;
    std::string trigger_phrase;
    std::vector<ChecklistItem> items;
    
    // Parse from JSON file
    static Checklist FromJson(const nlohmann::json& j);
    static std::vector<Checklist> LoadFromFile(const std::string& filepath);
};

} // namespace disco
