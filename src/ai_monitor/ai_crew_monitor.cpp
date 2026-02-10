#include "ai_monitor/ai_crew_monitor.h"
#include <iostream>
#include <algorithm>

namespace jester {

AICrewMonitor::AICrewMonitor(DCSManager& dcs_manager, ConfigManager& config, EventBus& event_bus)
    : dcs_manager_(dcs_manager)
    , config_(config)
    , event_bus_(event_bus)
    , check_interval_ms_(100)
    , respect_ai_priority_(true)
    , defer_on_emergency_(true)
    , defer_on_combat_(true)
    , running_(false) {
}

AICrewMonitor::~AICrewMonitor() {
    Shutdown();
}

bool AICrewMonitor::Initialize() {
    std::cout << "[AICrewMonitor] Initializing AI crew monitor...\n";
    
    // Load configuration
    respect_ai_priority_ = config_.Get<bool>("ai_integration.respect_ai_priority", true);
    defer_on_emergency_ = config_.Get<bool>("ai_integration.defer_to_ai_in_emergency", true);
    defer_on_combat_ = config_.Get<bool>("ai_integration.defer_to_ai_in_combat", true);
    check_interval_ms_ = config_.Get<int>("ai_integration.ai_activity_check_interval_ms", 100);
    
    // Load emergency keywords
    emergency_keywords_ = {
        "FIRE", "WARNING", "CAUTION", "HYDRAULIC", "EMERGENCY",
        "EJECT", "FAILURE", "MALFUNCTION", "CRITICAL"
    };
    
    // Load tactical keywords  
    tactical_keywords_ = {
        "BANDIT", "SPIKE", "SAM", "MISSILE", "JUDY", "FOX",
        "SPLASH", "THREAT", "LOCKED", "TRACKING"
    };
    
    std::cout << "[AICrewMonitor] Configuration:\n";
    std::cout << "  Respect AI priority: " << (respect_ai_priority_ ? "Yes" : "No") << "\n";
    std::cout << "  Defer on emergency: " << (defer_on_emergency_ ? "Yes" : "No") << "\n";
    std::cout << "  Defer on combat: " << (defer_on_combat_ ? "Yes" : "No") << "\n";
    std::cout << "  Check interval: " << check_interval_ms_ << " ms\n";
    
    // Start monitoring thread
    running_ = true;
    monitor_thread_ = std::make_unique<std::thread>([this]() {
        MonitoringWorker();
    });
    
    std::cout << "[AICrewMonitor] AI crew monitor initialized\n";
    return true;
}

void AICrewMonitor::Shutdown() {
    if (!running_) {
        return;
    }
    
    std::cout << "[AICrewMonitor] Shutting down AI crew monitor...\n";
    
    running_ = false;
    
    if (monitor_thread_ && monitor_thread_->joinable()) {
        monitor_thread_->join();
    }
    
    std::cout << "[AICrewMonitor] AI crew monitor shutdown complete\n";
}

AIActivityState AICrewMonitor::GetCurrentActivity() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return current_state_;
}

AIActivityLevel AICrewMonitor::GetActivityLevel() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return current_state_.level;
}

bool AICrewMonitor::CanExecuteCommand(const std::string& command_type) const {
    if (!respect_ai_priority_) {
        return true;  // User disabled AI priority
    }
    
    auto state = GetCurrentActivity();
    
    // Never interrupt emergencies
    if (defer_on_emergency_ && state.IsEmergency()) {
        return false;
    }
    
    // Be careful with tactical operations
    if (defer_on_combat_ && state.IsTactical()) {
        // Allow simple commands, block complex ones
        std::vector<std::string> safe_commands = {
            "gear", "flaps", "lights", "canopy"
        };
        
        for (const auto& safe : safe_commands) {
            if (command_type.find(safe) != std::string::npos) {
                return true;
            }
        }
        
        return false;  // Block complex commands during tactical ops
    }
    
    return true;  // Safe to execute
}

bool AICrewMonitor::IsEmergencyActive() const {
    return GetActivityLevel() == AIActivityLevel::EMERGENCY;
}

bool AICrewMonitor::IsTacticallyEngaged() const {
    return GetActivityLevel() == AIActivityLevel::TACTICAL;
}

void AICrewMonitor::RegisterActivityCallback(ActivityCallback callback) {
    callbacks_.push_back(callback);
}

void AICrewMonitor::MonitoringWorker() {
    std::cout << "[AICrewMonitor] Monitoring thread started\n";
    
    while (running_) {
        UpdateActivityState();
        std::this_thread::sleep_for(std::chrono::milliseconds(check_interval_ms_));
    }
    
    std::cout << "[AICrewMonitor] Monitoring thread stopped\n";
}

void AICrewMonitor::UpdateActivityState() {
    AIActivityState new_state;
    
    // Detect activity level (highest priority first)
    if (DetectEmergency()) {
        new_state.level = AIActivityLevel::EMERGENCY;
        new_state.description = "Emergency in progress";
    }
    else if (DetectTacticalActivity()) {
        new_state.level = AIActivityLevel::TACTICAL;
        new_state.description = "Tactical engagement";
    }
    else if (DetectRoutineActivity()) {
        new_state.level = AIActivityLevel::ROUTINE;
        new_state.description = "Routine operations";
    }
    else {
        new_state.level = AIActivityLevel::IDLE;
        new_state.description = "Idle";
    }
    
    new_state.timestamp = std::chrono::steady_clock::now();
    
    // Check for state change
    AIActivityState old_state;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        old_state = current_state_;
        
        if (old_state.level != new_state.level) {
            current_state_ = new_state;
        }
    }
    
    // Notify on change
    if (old_state.level != new_state.level) {
        OnActivityChanged(old_state, new_state);
    }
}

bool AICrewMonitor::DetectEmergency() const {
    // Check DCS state for emergency conditions
    // Note: This would require specific DCS-BIOS addresses
    // For now, we'll return false (no emergency detection yet)
    
    // Future implementation:
    // - Check fire warning lights
    // - Check hydraulic failure
    // - Check engine failures
    // - Check electrical failures
    // - Check ejection seat armed
    
    return false;
}

bool AICrewMonitor::DetectTacticalActivity() const {
    // Check DCS state for tactical engagement
    // Note: This would require specific DCS-BIOS addresses
    
    // Future implementation:
    // - Check radar mode (STT = locked on target)
    // - Check tracked targets > 0
    // - Check weapons armed and ready
    // - Check missile launch
    // - Check RWR threats
    
    return false;
}

bool AICrewMonitor::DetectRoutineActivity() const {
    // Check for routine AI activity
    // This is the default state when connected but not emergency/tactical
    
    return dcs_manager_.IsConnected();
}

void AICrewMonitor::OnActivityChanged(const AIActivityState& old_state, const AIActivityState& new_state) {
    std::cout << "[AICrewMonitor] Activity changed: "
              << ActivityLevelToString(old_state.level) << " -> "
              << ActivityLevelToString(new_state.level)
              << " (" << new_state.description << ")\n";
    
    // Notify callbacks
    for (const auto& callback : callbacks_) {
        try {
            callback(new_state);
        }
        catch (...) {
            // Catch exceptions to prevent callback from crashing monitor
        }
    }
    
    // Publish event
    Event evt;
    evt.type = EventType::AI_ACTIVITY_CHANGED;
    evt.data = std::make_any<AIActivityState>(new_state);
    event_bus_.Publish(evt);
}

} // namespace jester
