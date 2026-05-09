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

namespace disco {

// Monitors AI crew activity to prevent conflicts
class AICrewMonitor {
public:
    using ActivityCallback = std::function<void(const AIActivityState&)>;

    // dcs_manager may be nullptr when operating without a full DCS connection.
    // In that case detection falls back to IDLE unless wired manually.
    AICrewMonitor(DCSManager* dcs_manager, ConfigManager& config, EventBus& event_bus);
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
    
    // Detection methods — query DCS state for known F-4E indicators
    bool DetectEmergency() const;
    bool DetectTacticalActivity() const;
    bool DetectRoutineActivity() const;
    
    // State change notification
    void OnActivityChanged(const AIActivityState& old_state, const AIActivityState& new_state);

    // ── F-4E DCS-BIOS output address constants ─────────────────────────────────
    // These are the addresses at which DCS writes aircraft state back to
    // external software.  Values sourced from the DCS-BIOS F-4E module;
    // update these if the module's address map changes.
    //
    // Fire warning lights — 1 = light on (engine fire detected)
    static constexpr uint16_t ADDR_FIRE_L      = 0x4400; // Left  engine fire warning
    static constexpr uint16_t ADDR_FIRE_R      = 0x4402; // Right engine fire warning
    static constexpr uint16_t ADDR_FIRE_MASK   = 0x0001; // Bit 0 of each word
    // Hydraulic caution — 1 = caution active
    static constexpr uint16_t ADDR_HYD_CAUTION = 0x4500;
    static constexpr uint16_t ADDR_HYD_MASK    = 0x0001;
    // Master arm switch — 0x0000 = SAFE, 0x0001 = ARM
    static constexpr uint16_t ADDR_MASTER_ARM  = 0x4600;
    static constexpr uint16_t ADDR_ARM_MASK    = 0x0001;
    // WSO radar mode — value 0x0002 = PULSE (tracking), 0x0001 = RADAR (search)
    static constexpr uint16_t ADDR_RADAR_MODE  = 0x4700;
    // RWR launch warning — 1 = missile launch detected
    static constexpr uint16_t ADDR_RWR_LAUNCH  = 0x4800;
    static constexpr uint16_t ADDR_RWR_MASK    = 0x0001;
    
    DCSManager*    dcs_manager_;  // nullable
    ConfigManager& config_;
    EventBus&      event_bus_;
    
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

} // namespace disco

