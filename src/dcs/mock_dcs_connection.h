#pragma once

#include "dcs/dcs_connection.h"
#include "dcs/dcs_state.h"
#include <memory>
#include <random>

namespace jester {

// Mock DCS connection for testing without DCS World running
class MockDCSConnection : public DCSConnection {
public:
    MockDCSConnection(const std::string& host, int send_port, int receive_port, DCSState* state);
    ~MockDCSConnection() = default;
    
    // Override connection methods
    bool Connect();
    bool SendCommand(const std::string& control, const std::string& value) override;
    
    // Mock-specific methods
    void SimulateStateUpdate(uint16_t address, uint16_t value);
    void SimulatePeriodicUpdates(bool enable);
    
private:
    void SimulateInitialState();
    void SimulateRandomUpdates();
    
    DCSState* state_;
    std::atomic<bool> simulate_updates_;
    std::thread simulation_thread_;
    std::mt19937 rng_;
};

// Factory function to create either real or mock connection
std::unique_ptr<DCSConnection> CreateDCSConnection(
    const std::string& host,
    int send_port,
    int receive_port,
    bool use_mock = false,
    DCSState* state = nullptr
);

} // namespace jester
