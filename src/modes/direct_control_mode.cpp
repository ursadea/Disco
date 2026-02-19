#include "modes/direct_control_mode.h"
#include <random>
#include <sstream>
#include <iostream>

namespace jester {

DirectControlMode::DirectControlMode(DCSManager& dcsManager)
    : dcs_(dcsManager) {
    InitializeControlMappings();
    InitializeResponses();
}

void DirectControlMode::InitializeControlMappings() {
    // Map command names to DCS-BIOS control identifiers
    controlMappings_ = {
        {"gear", "GEAR_LEVER"},
        {"flaps", "FLAPS_SWITCH"},
        {"master_arm", "MASTER_ARM_SW"},
        {"hook", "ARRESTING_HOOK_LEVER"},
        {"speed_brake", "SPEED_BRAKE_SWITCH"},
        {"canopy", "CANOPY_HANDLE"},
        {"lights", "EXT_LIGHTS"},
        {"landing_lights", "LANDING_LIGHTS"},
        {"nav_lights", "NAV_LIGHTS"},
        {"position_lights", "POSITION_LIGHTS"},
        {"taxi_lights", "TAXI_LIGHTS"}
    };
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
            position = "up";
        } else if (action == "lower" || action == "extend") {
            position = "down";
        } else {
            position = action;
        }
    } else if (cmd.parameters.count("state")) {
        position = cmd.parameters.at("state");
    }

    if (position.empty()) {
        std::cout << "[DirectControlMode] WARNING: No position/state found for command: " 
                  << cmd.command_name << "\n";
        return false;
    }

    // Execute the control
    return ExecuteControl(cmd.command_name, position);
}

bool DirectControlMode::ExecuteControl(const std::string& control, 
                                       const std::string& position) {
    // Look up DCS-BIOS control name
    auto it = controlMappings_.find(control);
    if (it == controlMappings_.end()) {
        std::cout << "[DirectControlMode] WARNING: Unknown control: " << control << "\n";
        return false;
    }

    const std::string& dcsbiosControl = it->second;

    // Send to DCS
    bool success = dcs_.ExecuteCommand(dcsbiosControl, position);

    if (success) {
        std::cout << "[DirectControlMode] Sent control: " << dcsbiosControl 
                  << " = " << position << "\n";
    } else {
        std::cout << "[DirectControlMode] ERROR: Failed to send control: " 
                  << dcsbiosControl << "\n";
    }

    return success;
}

std::string DirectControlMode::GenerateResponse(const Intent& intent) {
    if (intent.type != Intent::Type::COMMAND) {
        return "Cannot handle that in direct control mode";
    }
    
    const auto& cmd = static_cast<const CommandIntent&>(intent);
    
    // Extract position/state
    std::string position;
    if (cmd.parameters.count("position")) {
        position = cmd.parameters.at("position");
    } else if (cmd.parameters.count("state")) {
        position = cmd.parameters.at("state");
    } else if (cmd.parameters.count("action")) {
        std::string action = cmd.parameters.at("action");
        if (action == "raise" || action == "retract") {
            position = "up";
        } else if (action == "lower" || action == "extend") {
            position = "down";
        } else {
            position = action;
        }
    }
    
    return GenerateConfirmation(cmd.command_name, position);
}

std::string DirectControlMode::GenerateConfirmation(const std::string& control,
                                                    const std::string& position) const {
    // Random confirmation prefix
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, confirmationPrefixes_.size() - 1);
    
    std::string prefix = confirmationPrefixes_[dis(gen)];
    
    // Build confirmation message
    std::ostringstream ss;
    ss << prefix << ", ";
    
    // Handle specific controls
    if (control == "gear") {
        ss << "gear " << position;
        if (position == "down") {
            ss << ", three green";
        } else {
            ss << " and locked";
        }
    } else if (control == "flaps") {
        ss << "flaps " << position;
    } else if (control == "master_arm") {
        if (position == "on" || position == "armed") {
            ss << "master arm on, weapons hot";
        } else {
            ss << "master arm safe";
        }
    } else if (control == "hook") {
        ss << "hook " << position;
    } else if (control == "speed_brake") {
        ss << "speed brake " << position;
    } else if (control == "canopy") {
        ss << "canopy " << position;
    } else if (control.find("lights") != std::string::npos) {
        ss << control << " " << position;
    } else {
        // Generic response
        ss << control << " " << position;
    }
    
    return ss.str();
}

void DirectControlMode::OnEnter() {
    std::cout << "[DirectControlMode] Entered direct control mode\n";
}

void DirectControlMode::OnExit() {
    std::cout << "[DirectControlMode] Exited direct control mode\n";
}

} // namespace jester
