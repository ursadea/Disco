#include "modes/direct_control_mode.h"
#include "disco_io.h"
#include <random>
#include <sstream>
#include <iostream>
#include <algorithm>

namespace disco {

DirectControlMode::DirectControlMode(disco_io::DiscoIO* discoIO,
                                     AircraftModule*    aircraftModule)
    : discoIO_(discoIO)
    , aircraft_(aircraftModule) {

    if (!discoIO_) {
        std::cerr << "[DirectControlMode] WARNING: Initialized with null DiscoIO — "
                     "cockpit commands will not be sent.\n";
    }
    if (!aircraft_) {
        std::cerr << "[DirectControlMode] WARNING: Initialized with null aircraft module!\n";
        std::cerr << "[DirectControlMode] Mode will not function until SetAircraftModule() is called.\n";
    }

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
        std::cout << "[DirectControlMode] ERROR: No aircraft module set. "
                  << "Call SetAircraftModule() before handling intents.\n";
        return false;
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    std::cout << "[DirectControlMode] Handling command: " << cmd.command_name << "\n";

    // Extract and normalise position
    std::string position;
    if (cmd.parameters.count("position")) {
        position = cmd.parameters.at("position");
    } else if (cmd.parameters.count("action")) {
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
        std::cout << "[DirectControlMode] Intent parameters: ";
        for (const auto& [key, value] : cmd.parameters) {
            std::cout << key << "=" << value << " ";
        }
        std::cout << "\n";
        return false;
    }

    // Step 1: Validate through aircraft module (updates internal state).
    // Normalize to lowercase — intent JSON uses uppercase control names (e.g. "GEAR",
    // "FLAPS") but F4EModule registers controls with lowercase names ("gear", "flaps").
    std::string controlLower = cmd.command_name;
    std::transform(controlLower.begin(), controlLower.end(),
                   controlLower.begin(), ::tolower);
    if (!aircraft_->ValidateControl(controlLower, position)) {
        std::cout << "[DirectControlMode] Invalid control: " << cmd.command_name << "\n";
        return false;
    }

    // Step 2: Send to DCS via disco-io command dispatch.
    // Action name: "{CONTROL}_{POSITION}" e.g. "GEAR_DOWN", "FLAPS_FULL"
    std::string controlUpper = cmd.command_name;
    std::transform(controlUpper.begin(), controlUpper.end(),
                   controlUpper.begin(), ::toupper);
    const std::string actionName = controlUpper + "_" + position;

    if (discoIO_) {
        std::cout << "[DirectControlMode] Sending action: " << actionName << "\n";
        discoIO_->command(actionName, 0.0f);
    } else {
        std::cout << "[DirectControlMode] No DiscoIO — validated only (would send: "
                  << actionName << ")\n";
    }

    return true;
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
    std::uniform_int_distribution<> dis(0, static_cast<int>(confirmationPrefixes_.size()) - 1);

    std::string prefix = confirmationPrefixes_[dis(gen)];

    // Build confirmation message
    std::ostringstream ss;
    ss << prefix << ", ";

    // Handle specific controls
    if (control == "gear") {
        ss << "gear " << position;
        if (position == "down" || position == "DOWN") {
            ss << ", three green";
        } else {
            ss << " and locked";
        }
    } else if (control == "flaps") {
        ss << "flaps " << position;
    } else if (control == "master_arm") {
        if (position == "on" || position == "ON" || position == "armed") {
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

} // namespace disco
