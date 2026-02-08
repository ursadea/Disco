#pragma once

#include "dcs/dcs_connection.h"
#include "dcs/dcs_state.h"
#include "core/config_manager.h"
#include <memory>
#include <string>
#include <atomic>
#include <thread>

namespace jester {

class DCSManager {
public:
    explicit DCSManager(ConfigManager& config);
    ~DCSManager();
    
    // Prevent copying
    DCSManager(const DCSManager&) = delete;
    DCSManager& operator=(const DCSManager&) = delete;
    
    // Initialization
    bool Initialize();
    void Shutdown();
    
    // Connection management
    bool Connect();
    void Disconnect();
    bool IsConnected() const;
    
    // Command execution
    bool ExecuteCommand(const std::string& control, const std::string& value);
    bool ExecuteCommandWithDelay(const std::string& control, const std::string& value, int delay_ms);
    
    // State queries
    uint16_t GetStateValue(uint16_t address) const;
    bool GetStateValue(uint16_t address, uint16_t& value) const;
    void SubscribeToState(uint16_t address, DCSState::StateChangeCallback callback);
    void SubscribeToStateRange(uint16_t start_addr, uint16_t end_addr, 
                               DCSState::StateChangeCallback callback);
    
    // Aircraft identification (basic)
    std::string GetCurrentAircraft() const;
    
    // Access to state object
    DCSState& GetState() { return state_; }
    const DCSState& GetState() const { return state_; }
    
    // Statistics
    size_t GetStateAddressCount() const { return state_.GetAddressCount(); }
    
private:
    void OnDataReceived(const uint8_t* data, size_t length);
    void ParseExportData(const uint8_t* data, size_t length);
    
    void StartConnectionMonitor();
    void StopConnectionMonitor();
    void MonitorConnection();
    
    ConfigManager& config_;
    std::unique_ptr<DCSConnection> connection_;
    DCSState state_;
    
    std::atomic<bool> running_;
    std::thread monitor_thread_;
    
    std::string current_aircraft_;
};

} // namespace jester
