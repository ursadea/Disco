#include "modes/direct_control_mode.h"
#include "disco_io.h"
#include "audio/voice_manager.h"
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
    , logger_(logger)
    , voice_manager_(nullptr) {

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

    // Handle confirmation response if waiting
    if (safety_gate_.IsActive()) {
        if (intent.type == Intent::Type::CONFIRMATION) {
            HandleConfirmationResponse(true);
            return true;
        } else if (intent.type == Intent::Type::NEGATION) {
            HandleConfirmationResponse(false);
            return true;
        }
        // Other commands while waiting - ignore or could cancel
        log("[DirectControlMode] Awaiting confirmation, command ignored");
        return false;
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    log("[DirectControlMode] Handling command: " + cmd.command_name);

    // C-1: Check safety level and request confirmation if needed
    std::string confirmation_prompt;
    if (CheckSafetyAndConfirm(cmd, confirmation_prompt)) {
        // Need confirmation - prompt user
        log("[DirectControlMode] Safety confirmation required for: " + cmd.command_name);
        if (voice_manager_) {
            voice_manager_->Speak(confirmation_prompt);
        } else {
            std::cout << "[TTS] " << confirmation_prompt << "\n";
        }
        return true; // Command will execute after confirmation
    }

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
        logWarn("[DirectControlMode] No DiscoIO — cannot dispatch cockpit command: "
                + actionName);
        return false;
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

bool DirectControlMode::CheckSafetyAndConfirm(const CommandIntent& cmd, std::string& confirmation_prompt) {
    // Check if this command requires confirmation
    if (cmd.safety_level != CommandIntent::SafetyLevel::CONFIRM &&
        cmd.safety_level != CommandIntent::SafetyLevel::BLOCK_IN_FLIGHT) {
        return false; // No confirmation needed
    }

    // Build the confirmation prompt
    std::string control = cmd.command_name;
    std::string position;

    if (cmd.parameters.count("position")) {
        position = cmd.parameters.at("position");
    } else if (cmd.parameters.count("state")) {
        position = cmd.parameters.at("state");
    } else if (cmd.parameters.count("action")) {
        position = cmd.parameters.at("action");
    }

    // Generate the question
    std::ostringstream ss;
    ss << "Confirm " << control;
    if (!position.empty()) {
        ss << " " << position;
    }
    ss << "?";

    confirmation_prompt = ss.str();

    // Store pending command info
    pending_command_ = control;
    pending_action_ = position;

    // Open the confirmation gate
    safety_gate_.Prompt(confirmation_prompt);

    return true;
}

bool DirectControlMode::ExecutePendingCommand() {
    if (pending_command_.empty()) {
        return false;
    }

    // Execute the pending command
    auto log = [&](const std::string& msg) {
        std::cout << msg << "\n";
        if (logger_) logger_->Info(msg);
    };

    // Normalize position
    std::string position = pending_action_;
    if (!position.empty()) {
        std::transform(position.begin(), position.end(), position.begin(), ::toupper);
    }

    // Validate and dispatch
    std::string controlLower = pending_command_;
    std::transform(controlLower.begin(), controlLower.end(), controlLower.begin(), ::tolower);

    if (!aircraft_->ValidateControl(controlLower, position)) {
        log("[DirectControlMode] Invalid control: " + pending_command_);
        return false;
    }

    std::string controlUpper = pending_command_;
    std::transform(controlUpper.begin(), controlUpper.end(), controlUpper.begin(), ::toupper);
    const std::string actionName = controlUpper + "_" + position;

    if (discoIO_) {
        log("[DirectControlMode] Sending action: " + actionName);
        discoIO_->command(actionName, 0.0f);
    } else {
        log("[DirectControlMode] No DiscoIO — cannot dispatch: " + actionName);
        return false;
    }

    // Clear pending command
    pending_command_.clear();
    pending_action_.clear();

    return true;
}

void DirectControlMode::HandleConfirmationResponse(bool confirmed) {
    auto log = [&](const std::string& msg) {
        std::cout << msg << "\n";
        if (logger_) logger_->Info(msg);
    };

    if (confirmed) {
        log("[DirectControlMode] Confirmation received, executing command");

        if (ExecutePendingCommand()) {
            // Generate response
            CommandIntent cmd;
            cmd.command_name = pending_command_;
            cmd.parameters["position"] = pending_action_;

            std::string response = GenerateConfirmation(cmd.command_name, pending_action_);
            if (voice_manager_) {
                voice_manager_->Speak(response);
            } else {
                std::cout << "[TTS] " << response << "\n";
            }
        }
    } else {
        log("[DirectControlMode] Confirmation denied, command cancelled");
        if (voice_manager_) {
            voice_manager_->Speak("Command cancelled");
        } else {
            std::cout << "[TTS] Command cancelled\n";
        }
    }

    // Clear pending command
    pending_command_.clear();
    pending_action_.clear();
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
