#pragma once

#include <string>
#include <functional>
#include <chrono>

namespace jester {

// AI crew activity levels (priority-based)
enum class AIActivityLevel {
    IDLE,              // AI not doing anything critical
    ROUTINE,           // Normal background tasks (can be interrupted)
    TACTICAL,          // Actively managing threats/weapons (be careful)
    EMERGENCY          // Handling emergency situation (DO NOT INTERRUPT)
};

// AI crew activity details
struct AIActivityState {
    AIActivityLevel level;
    std::string description;
    std::chrono::steady_clock::time_point timestamp;
    
    bool is_speaking;
    bool is_executing_task;
    bool has_tracked_threats;
    int threat_count;
    
    AIActivityState()
        : level(AIActivityLevel::IDLE)
        , description("Idle")
        , timestamp(std::chrono::steady_clock::now())
        , is_speaking(false)
        , is_executing_task(false)
        , has_tracked_threats(false)
        , threat_count(0) {
    }
    
    bool IsEmergency() const {
        return level == AIActivityLevel::EMERGENCY;
    }
    
    bool IsTactical() const {
        return level == AIActivityLevel::TACTICAL;
    }
    
    bool CanInterrupt() const {
        return level == AIActivityLevel::IDLE || level == AIActivityLevel::ROUTINE;
    }
};

// Convert activity level to string
inline const char* ActivityLevelToString(AIActivityLevel level) {
    switch (level) {
        case AIActivityLevel::IDLE: return "IDLE";
        case AIActivityLevel::ROUTINE: return "ROUTINE";
        case AIActivityLevel::TACTICAL: return "TACTICAL";
        case AIActivityLevel::EMERGENCY: return "EMERGENCY";
        default: return "UNKNOWN";
    }
}

} // namespace jester
