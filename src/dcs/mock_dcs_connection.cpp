#include "dcs/mock_dcs_connection.h"
#include <iostream>
#include <thread>

namespace jester {

MockDCSConnection::MockDCSConnection(const std::string& host, int send_port, int receive_port,
                                     DCSState* state)
    : DCSConnection(host, send_port, receive_port)
    , state_(state)
    , simulate_updates_(false)
    , rng_(std::random_device{}()) {
}

bool MockDCSConnection::Connect() {
    std::cout << "[MockDCSConnection] Simulating connection to DCS-BIOS...\n";
    
    // Simulate initial aircraft state
    SimulateInitialState();
    
    // Mark as connected (don't call base class Connect - we don't want real sockets)
    // Instead, we'll just simulate being connected
    std::cout << "[MockDCSConnection] Mock connection established\n";
    std::cout << "[MockDCSConnection] Simulated aircraft: F-4E Phantom II\n";
    
    return true;
}

bool MockDCSConnection::SendCommand(const std::string& control, const std::string& value) {
    std::cout << "[MockDCSConnection] MOCK COMMAND: " << control << " = " << value << "\n";
    
    // Simulate common F-4E controls
    if (!state_) {
        return true;  // No state to update
    }
    
    // Gear lever
    if (control == "GEAR_LEVER" || control == "gear") {
        uint16_t val = (value == "1" || value == "down") ? 1 : 0;
        SimulateStateUpdate(0x1000, val);
        std::cout << "[MockDCSConnection] Simulated: Gear " << (val ? "DOWN" : "UP") << "\n";
    }
    // Flaps
    else if (control == "FLAPS_LEVER" || control == "flaps") {
        uint16_t val = 0;
        if (value == "up") val = 0;
        else if (value == "down") val = 1;
        else if (value == "auto") val = 2;
        else if (value == "maneuvering") val = 3;
        SimulateStateUpdate(0x1010, val);
        std::cout << "[MockDCSConnection] Simulated: Flaps = " << value << "\n";
    }
    // Landing lights
    else if (control == "LANDING_LIGHT_SW" || control == "landing_lights") {
        uint16_t val = (value == "1" || value == "on") ? 1 : 0;
        SimulateStateUpdate(0x1020, val);
        std::cout << "[MockDCSConnection] Simulated: Landing lights " << (val ? "ON" : "OFF") << "\n";
    }
    // Canopy
    else if (control == "CANOPY_HANDLE" || control == "canopy") {
        uint16_t val = (value == "1" || value == "open") ? 1 : 0;
        SimulateStateUpdate(0x1030, val);
        std::cout << "[MockDCSConnection] Simulated: Canopy " << (val ? "OPEN" : "CLOSED") << "\n";
    }
    // Master arm
    else if (control == "MASTER_ARM_SW" || control == "master_arm") {
        uint16_t val = (value == "1" || value == "on" || value == "armed") ? 1 : 0;
        SimulateStateUpdate(0x1040, val);
        std::cout << "[MockDCSConnection] Simulated: Master arm " << (val ? "ARMED" : "SAFE") << "\n";
    }
    else {
        std::cout << "[MockDCSConnection] Unknown control (no simulation): " << control << "\n";
    }
    
    return true;
}

void MockDCSConnection::SimulateStateUpdate(uint16_t address, uint16_t value) {
    if (state_) {
        state_->UpdateFromExport(address, value);
    }
}

void MockDCSConnection::SimulateInitialState() {
    if (!state_) {
        return;
    }
    
    std::cout << "[MockDCSConnection] Simulating initial aircraft state...\n";
    
    // F-4E initial state (on ground, engines off)
    SimulateStateUpdate(0x1000, 1);  // Gear DOWN
    SimulateStateUpdate(0x1010, 0);  // Flaps UP
    SimulateStateUpdate(0x1020, 0);  // Landing lights OFF
    SimulateStateUpdate(0x1030, 0);  // Canopy CLOSED
    SimulateStateUpdate(0x1040, 0);  // Master arm SAFE
    
    // Simulated instruments
    SimulateStateUpdate(0x2000, 0);     // Altitude: 0 ft
    SimulateStateUpdate(0x2010, 0);     // Airspeed: 0 kts
    SimulateStateUpdate(0x2020, 10000); // Fuel: 10000 lbs
    SimulateStateUpdate(0x2030, 0);     // Heading: 0°
    
    std::cout << "[MockDCSConnection] Initial state simulated\n";
}

void MockDCSConnection::SimulatePeriodicUpdates(bool enable) {
    simulate_updates_ = enable;
    
    if (enable && !simulation_thread_.joinable()) {
        simulation_thread_ = std::thread(&MockDCSConnection::SimulateRandomUpdates, this);
    }
    else if (!enable && simulation_thread_.joinable()) {
        simulation_thread_.join();
    }
}

void MockDCSConnection::SimulateRandomUpdates() {
    std::uniform_int_distribution<int> value_dist(0, 100);
    
    while (simulate_updates_) {
        // Simulate random small changes to altitude, airspeed, etc.
        if (state_) {
            uint16_t current_alt = state_->GetValue(0x2000);
            uint16_t new_alt = current_alt + (value_dist(rng_) % 10 - 5);
            SimulateStateUpdate(0x2000, new_alt);
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

std::unique_ptr<DCSConnection> CreateDCSConnection(
    const std::string& host,
    int send_port,
    int receive_port,
    bool use_mock,
    DCSState* state)
{
    if (use_mock) {
        return std::make_unique<MockDCSConnection>(host, send_port, receive_port, state);
    }
    else {
        return std::make_unique<DCSConnection>(host, send_port, receive_port);
    }
}

} // namespace jester
