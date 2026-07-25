#include "modes/direct_control_mode.h"
#include "disco_io.h"
#include <random>
#include <sstream>
#include <iostream>
#include <algorithm>

namespace disco {

DirectControlMode::DirectControlMode(disco_io::DiscoIO* discoIO,
                                     AircraftModule*    aircraftModule,
                                     LogManager*        logger)
    : discoIO_(discoIO)
    , aircraft_(aircraftModule)
    , logger_(logger) {

    if (!discoIO_) {
        const std::string msg =
            "[DirectControlMode] WARNING: Initialized with null DiscoIO — "
            "cockpit commands will not be sent.";
        std::cerr << msg << "\n";
        if (logger_) logger_->Warning(msg);
    }
    if (!aircraft_) {
        const std::string msg1 =
            "[DirectControlMode] WARNING: Initialized with null aircraft module!";
        const std::string msg2 =
            "[DirectControlMode] Mode will not function until SetAircraftModule() is called.";
        std::cerr << msg1 << "\n" << msg2 << "\n";
        if (logger_) { logger_->Warning(msg1); logger_->Warning(msg2); }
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

    auto log = [&](const std::string& msg) {
        std::cout << msg << "\n";
        if (logger_) logger_->Info(msg);
    };
    auto logWarn = [&](const std::string& msg) {
        std::cout << msg << "\n";
        if (logger_) logger_->Warning(msg);
    };

    if (!aircraft_) {
        logWarn("[DirectControlMode] ERROR: No aircraft module set. "
                "Call SetAircraftModule() before handling intents.");
        return false;
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    log("[DirectControlMode] Handling command: " + cmd.command_name);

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
        logWarn("[DirectControlMode] WARNING: No position/state found for command: "
                + cmd.command_name);
        std::string paramDump = "[DirectControlMode] Intent parameters: ";
        for (const auto& [key, value] : cmd.parameters) {
            paramDump += key + "=" + value + " ";
        }
        logWarn(paramDump);
        return false;
    }

    // Step 1: Validate through aircraft module (updates internal state).
    // Normalize to lowercase — intent JSON uses uppercase control names (e.g. "GEAR",
    // "FLAPS") but F4EModule registers controls with lowercase names ("gear", "flaps").
    std::string controlLower = cmd.command_name;
    std::transform(controlLower.begin(), controlLower.end(),
                   controlLower.begin(), ::tolower);
    if (!aircraft_->ValidateControl(controlLower, position)) {
        logWarn("[DirectControlMode] Invalid control: " + cmd.command_name);
        return false;
    }

    // Step 2: Send to DCS via disco-io command dispatch.
    // Action name: "{CONTROL}_{POSITION}" e.g. "GEAR_DOWN", "FLAPS_FULL"
    std::string controlUpper = cmd.command_name;
    std::transform(controlUpper.begin(), controlUpper.end(),
                   controlUpper.begin(), ::toupper);
    const std::string actionName = controlUpper + "_" + position;

    if (discoIO_) {
        log("[DirectControlMode] Sending action: " + actionName);
        discoIO_->command(actionName, 0.0f);
    } else {
        // Null DiscoIO is allowed in tests/headless setups; the intent is still
        // considered handled, but no cockpit command is actually sent.
        logWarn("[DirectControlMode] No DiscoIO — cannot dispatch cockpit command: "
                + actionName);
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
        if (position == "on" || position == "ON" || position == "armed" || position == "ARM") {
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
    const std::string msg = "[DirectControlMode] Entered direct control mode";
    std::cout << msg << "\n";
    if (logger_) logger_->Info(msg);
}

void DirectControlMode::OnExit() {
    const std::string msg = "[DirectControlMode] Exited direct control mode";
    std::cout << msg << "\n";
    if (logger_) logger_->Info(msg);
}

} // namespace disco
