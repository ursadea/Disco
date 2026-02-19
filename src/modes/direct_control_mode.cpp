#include "modes/direct_control_mode.h"
#include <random>
#include <sstream>
#include <iostream>

namespace jester {

DirectControlMode::DirectControlMode(DCSManager& dcsManager, AircraftModule* aircraftModule)
    : dcs_(dcsManager)
    , aircraft_(aircraftModule) {
    InitializeResponses();
}

void DirectControlMode::InitializeResponses() {
    confirmationPrefixes_ = {
        "Roger",
        "Wilco",
        "Copy",
        "Check"
    };
}

bool DirectControlMode::CanHandle(const Intent& intent) const {
    return intent.type == Intent::Type::COMMAND;
}

bool DirectControlMode::HandleIntent(const Intent& intent) {
    if (intent.type != Intent::Type::COMMAND) {
        return false;
    }

    if (!aircraft_) {
        std::cout << "[DirectControlMode] ERROR: No aircraft module set\n";
        return false;
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    std::cout << "[DirectControlMode] Handling command: " << cmd.command_name << "\n";

    // Extract parameters
    std::string position;
    if (cmd.parameters.count("position")) {
        position = cmd.parameters.at("position");
    } else if (cmd.parameters.count("action")) {
        // Handle "action" parameter (e.g., "raise" → "up")
        std::string action = cmd.parameters.at("action");
        if (action == "raise" || action == "retract") {
            position = "UP";
        } else if (action == "lower" || action == "extend") {
            position = "DOWN";
        } else {
            position = action;
        }
        std::transform(position.begin(), position.end(), position.begin(), ::toupper);
    } else if (cmd.parameters.count("state")) {
        position = cmd.parameters.at("state");
        std::transform(position.begin(), position.end(), position.begin(), ::toupper);
    }

    if (position.empty()) {
        std::cout << "[DirectControlMode] WARNING: No position/state found for command: " 
                  << cmd.command_name << "\n";
        return false;
    }

    // Execute via aircraft module
    return aircraft_->ExecuteControl(cmd.command_name, position);
}

void DirectControlMode::OnExit() {
    std::cout << "[DirectControlMode] Exited direct control mode\n";
}

} // namespace jester
