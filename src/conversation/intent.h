#pragma once

#include <string>
#include <map>
#include <memory>
#include <chrono>

namespace disco {

// Base Intent class
struct Intent {
    enum class Type {
        COMMAND,              // Direct aircraft control
        QUERY,                // Information request
        TRAINING,             // Educational question
        CHECKLIST_RESPONSE,   // Response to checklist item
        MODE_SWITCH,          // Change operational mode
        CONFIRMATION,         // "Yes", "Check", "Affirmative"
        NEGATION,             // "No", "Negative"
        CORRECTION,           // "Wait", "Cancel that"
        UNKNOWN               // Could not parse
    };
    
    Type type;
    float confidence;  // 0.0 - 1.0
    std::string raw_text;
    std::chrono::steady_clock::time_point timestamp;
    
    Intent() 
        : type(Type::UNKNOWN)
        , confidence(0.0f)
        , timestamp(std::chrono::steady_clock::now()) {}
    
    virtual ~Intent() = default;
    
    // Factory method
    static std::unique_ptr<Intent> Create(Type type);
};

// Specialized Intent: Direct Commands
struct CommandIntent : public Intent {
    std::string command_name;      // "gear_down", "throttle_increase"
    std::map<std::string, std::string> parameters;  // {"value": "50%"}

    enum class SafetyLevel {
        NONE,       // Default - no safety check needed
        CONFIRM,    // Requires user confirmation before execution
        BLOCK_IN_FLIGHT  // Blocked when aircraft is airborne
    };
    SafetyLevel safety_level = SafetyLevel::NONE;

    CommandIntent() { type = Type::COMMAND; }
};

// Specialized Intent: Information Queries
struct QueryIntent : public Intent {
    enum class QueryType {
        STATE,       // "What's my fuel state?"
        PROCEDURE,   // "How do I start the engines?"
        CAPABILITY,  // "Can I fire AIM-7 in this mode?"
        STATUS       // "Disco, status?"
    };
    
    QueryType query_type;
    std::string subject;  // "fuel", "engines", "aim-7", etc.
    
    QueryIntent() : query_type(QueryType::STATE) { type = Type::QUERY; }
};

// Specialized Intent: Training/Educational
struct TrainingIntent : public Intent {
    std::string topic;      // "radar", "weapon systems", "startup"
    std::string question;   // Full question text
    
    TrainingIntent() { type = Type::TRAINING; }
};

// Specialized Intent: Checklist Response
struct ChecklistResponseIntent : public Intent {
    std::string item_id;      // Which checklist item
    bool confirmed;           // True if "check", false if problem
    std::string details;      // Optional: "gear down and locked"
    
    ChecklistResponseIntent() : confirmed(false) { type = Type::CHECKLIST_RESPONSE; }
};

// Specialized Intent: Mode Switch
struct ModeSwitchIntent : public Intent {
    std::string target_mode;  // "direct_control", "checklist", etc.
    
    ModeSwitchIntent() { type = Type::MODE_SWITCH; }
};

// Helper functions
const char* IntentTypeToString(Intent::Type type);
const char* QueryTypeToString(QueryIntent::QueryType type);

} // namespace disco
