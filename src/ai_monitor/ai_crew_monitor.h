#pragma once

#include "ai_monitor/ai_activity_state.h"
#include "dcs/dcs_manager.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <memory>
#include <vector>
#include <string>
#include <atomic>
#include <mutex>
#include <thread>

namespace jester {

// Monitors AI crew activity to prevent conflicts
class AICrewMonitor {
public:
    using ActivityCallback = std::function<void(const AIActivityState&)>;
    
    AICrewMonitor(DCSManager& dcs_manager, ConfigManager& config, EventBus& event_bus);
    ~AICrewMonitor();
    
    // Prevent copying
    AICrewMonitor(const AICrewMonitor&) = delete;
    AICrewMonitor& operator=(const AICrewMonitor&) = delete;
    
    // Initialization
    bool Initialize();
    void Shutdown();
    
    // Query current state
    AIActivityState GetCurrentActivity() const;
    AIActivityLevel GetActivityLevel() const;
    
    // Check if it's safe to execute commands
    bool CanExecuteCommand(const std::string& command_type) const;
    bool IsEmergencyActive() const;
    bool IsTacticallyEngaged() const;
    
    // Activity monitoring
    void RegisterActivityCallback(ActivityCallback callback);
    
private:
    void MonitoringWorker();
    void UpdateActivityState();
    
    // Detection methods
    bool DetectEmergency() const;
    bool DetectTacticalActivity() const;
    bool DetectRoutineActivity() const;
    
    // State change notification
    void OnActivityChanged(const AIActivityState& old_state, const AIActivityState& new_state);
    
    DCSManager& dcs_manager_;
    ConfigManager& config_;
    EventBus& event_bus_;
    
    // Current state
    mutable std::mutex state_mutex_;
    AIActivityState current_state_;
    
    // Configuration
    std::vector<std::string> emergency_keywords_;
    std::vector<std::string> tactical_keywords_;
    int check_interval_ms_;
    bool respect_ai_priority_;
    bool defer_on_emergency_;
    bool defer_on_combat_;
    
    // Monitoring
    std::atomic<bool> running_;
    std::unique_ptr<std::thread> monitor_thread_;
    
    // Callbacks
    std::vector<ActivityCallback> callbacks_;
};

} // namespace jester
