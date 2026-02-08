#include "dcs/dcs_manager.h"
#include <iostream>
#include <chrono>

namespace jester {

DCSManager::DCSManager(ConfigManager& config)
    : config_(config)
    , running_(false)
    , current_aircraft_("unknown") {
}

DCSManager::~DCSManager() {
    Shutdown();
}

bool DCSManager::Initialize() {
    std::cout << "[DCSManager] Initializing DCS integration...\n";
    
    std::string host = config_.Get<std::string>("dcs.host", "127.0.0.1");
    int send_port = config_.Get<int>("dcs.send_port", 7778);
    int receive_port = config_.Get<int>("dcs.receive_port", 5010);
    
    connection_ = std::make_unique<DCSConnection>(host, send_port, receive_port);
    
    // Register data callback
    connection_->SetDataCallback([this](const uint8_t* data, size_t length) {
        OnDataReceived(data, length);
    });
    
    std::cout << "[DCSManager] DCS integration initialized\n";
    return true;
}

void DCSManager::Shutdown() {
    std::cout << "[DCSManager] Shutting down DCS integration...\n";
    
    StopConnectionMonitor();
    Disconnect();
    
    std::cout << "[DCSManager] DCS integration shutdown complete\n";
}

bool DCSManager::Connect() {
    if (!connection_) {
        std::cerr << "[DCSManager] Cannot connect: not initialized\n";
        return false;
    }
    
    if (connection_->Connect()) {
        running_ = true;
        StartConnectionMonitor();
        return true;
    }
    
    return false;
}

void DCSManager::Disconnect() {
    if (!connection_) {
        return;
    }
    
    running_ = false;
    StopConnectionMonitor();
    connection_->Disconnect();
    state_.Clear();
}

bool DCSManager::IsConnected() const {
    return connection_ && connection_->IsConnected();
}

bool DCSManager::ExecuteCommand(const std::string& control, const std::string& value) {
    if (!IsConnected()) {
        std::cerr << "[DCSManager] Cannot execute command: not connected to DCS\n";
        return false;
    }
    
    std::cout << "[DCSManager] Executing command: " << control << " = " << value << "\n";
    return connection_->SendCommand(control, value);
}

bool DCSManager::ExecuteCommandWithDelay(const std::string& control, const std::string& value, 
                                        int delay_ms) {
    // Execute command
    if (!ExecuteCommand(control, value)) {
        return false;
    }
    
    // Wait specified delay
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
    
    return true;
}

uint16_t DCSManager::GetStateValue(uint16_t address) const {
    return state_.GetValue(address);
}

bool DCSManager::GetStateValue(uint16_t address, uint16_t& value) const {
    return state_.GetValue(address, value);
}

void DCSManager::SubscribeToState(uint16_t address, DCSState::StateChangeCallback callback) {
    state_.Subscribe(address, callback);
}

void DCSManager::SubscribeToStateRange(uint16_t start_addr, uint16_t end_addr,
                                      DCSState::StateChangeCallback callback) {
    state_.SubscribeRange(start_addr, end_addr, callback);
}

std::string DCSManager::GetCurrentAircraft() const {
    // Basic aircraft detection based on presence of specific addresses
    // This is a simplified version - real implementation would use DCS-BIOS module metadata
    
    // Check for F-4E specific address (example)
    if (state_.HasAddress(0x1000)) {
        return "f4e";
    }
    
    // Check for F-14 specific address (example)
    if (state_.HasAddress(0x2000)) {
        return "f14";
    }
    
    return "unknown";
}

void DCSManager::OnDataReceived(const uint8_t* data, size_t length) {
    // Parse the export data
    ParseExportData(data, length);
}

void DCSManager::ParseExportData(const uint8_t* data, size_t length) {
    // DCS-BIOS export format: [address:2 bytes][value:2 bytes][address:2][value:2]...
    // Data is sent in little-endian format
    
    size_t offset = 0;
    int pairs_processed = 0;
    
    while (offset + 4 <= length) {
        // Read address and value (both uint16_t, little-endian)
        uint16_t address = *reinterpret_cast<const uint16_t*>(data + offset);
        uint16_t value = *reinterpret_cast<const uint16_t*>(data + offset + 2);
        
        // Update state
        state_.UpdateFromExport(address, value);
        
        offset += 4;
        pairs_processed++;
    }
    
    if (pairs_processed > 0) {
        // Only log periodically to avoid spam
        static int update_count = 0;
        update_count++;
        
        if (update_count % 100 == 0) {
            std::cout << "[DCSManager] Processed " << pairs_processed << " state updates"
                      << " (total addresses: " << state_.GetAddressCount() << ")\n";
        }
    }
}

void DCSManager::StartConnectionMonitor() {
    if (monitor_thread_.joinable()) {
        return;  // Already running
    }
    
    running_ = true;
    monitor_thread_ = std::thread(&DCSManager::MonitorConnection, this);
}

void DCSManager::StopConnectionMonitor() {
    running_ = false;
    
    if (monitor_thread_.joinable()) {
        monitor_thread_.join();
    }
}

void DCSManager::MonitorConnection() {
    std::cout << "[DCSManager] Connection monitor started\n";
    
    const int CHECK_INTERVAL_MS = 5000;  // Check every 5 seconds
    const int MAX_RETRIES = 5;
    
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(CHECK_INTERVAL_MS));
        
        if (!IsConnected() && running_) {
            std::cout << "[DCSManager] Connection lost, attempting to reconnect...\n";
            
            int retry_count = 0;
            while (retry_count < MAX_RETRIES && running_) {
                std::this_thread::sleep_for(std::chrono::seconds(2));
                
                if (connection_->Connect()) {
                    std::cout << "[DCSManager] Reconnected to DCS-BIOS\n";
                    break;
                }
                
                retry_count++;
                std::cout << "[DCSManager] Reconnect attempt " << retry_count 
                          << "/" << MAX_RETRIES << " failed\n";
            }
            
            if (retry_count >= MAX_RETRIES) {
                std::cerr << "[DCSManager] Failed to reconnect after " 
                          << MAX_RETRIES << " attempts\n";
            }
        }
    }
    
    std::cout << "[DCSManager] Connection monitor stopped\n";
}

} // namespace jester
