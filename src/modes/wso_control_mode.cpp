#include "modes/wso_control_mode.h"
#include "conversation/intent.h"
#include "disco_io.h"
#include <algorithm>
#include <iostream>
#include <sstream>

namespace disco {

// =============================================================================
//  Construction
// =============================================================================

WSOControlMode::WSOControlMode(disco_io::DiscoIO* discoIO)
    : discoIO_(discoIO) {

    if (!discoIO_) {
        std::cerr << "[WSOControlMode] WARNING: Initialized with null DiscoIO — "
                     "WSO commands will not be dispatched to DCS.\n";
    }

    InitializeControls();
}

// =============================================================================
//  Control table
// =============================================================================

void WSOControlMode::InitializeControls() {
    // ── Radar Power ───────────────────────────────────────────────────────────
    wsoControls_["wso_radar_power"] = {
        "wso_radar_power",
        "WSO_RADAR_POWER",
        {"OFF", "TEST", "STANDBY", "OPR", "EMERGENCY"},
        "WSO radar power switch"
    };

    // ── Radar Mode ────────────────────────────────────────────────────────────
    wsoControls_["wso_radar_mode"] = {
        "wso_radar_mode",
        "WSO_RADAR_MODE",
        {"PD_SEARCH", "AI_SEARCH", "RWS", "TWS", "TRACK", "MAP"},
        "WSO radar mode selector"
    };

    // ── Radar Range ───────────────────────────────────────────────────────────
    wsoControls_["wso_radar_range"] = {
        "wso_radar_range",
        "WSO_RADAR_RANGE",
        {"5", "10", "20", "50", "100", "200"},
        "WSO radar display range"
    };

    // ── TACAN Mode ────────────────────────────────────────────────────────────
    wsoControls_["wso_tacan_mode"] = {
        "wso_tacan_mode",
        "WSO_TACAN_MODE",
        {"OFF", "REC", "TR", "AA", "BCN"},
        "WSO TACAN mode selector"
    };

    // ── ECM ───────────────────────────────────────────────────────────────────
    wsoControls_["wso_ecm_power"] = {
        "wso_ecm_power",
        "WSO_ECM_POWER",
        {"OFF", "STANDBY", "OPR"},
        "WSO ECM power switch"
    };

    // ── Radar Scan ────────────────────────────────────────────────────────────
    wsoControls_["wso_radar_scan"] = {
        "wso_radar_scan",
        "WSO_RADAR_SCAN",
        {"WIDE", "NARROW", "MED"},
        "WSO radar scan width selector"
    };

    // ── Radar Pulse ───────────────────────────────────────────────────────────
    wsoControls_["wso_radar_pulse"] = {
        "wso_radar_pulse",
        "WSO_RADAR_PULSE",
        {"LONG", "SHORT", "MED"},
        "WSO radar pulse width selector"
    };

    // ── Radar Polarization ────────────────────────────────────────────────────
    wsoControls_["wso_radar_polarization"] = {
        "wso_radar_polarization",
        "WSO_RADAR_POLARIZATION",
        {"LINEAR", "CIRCULAR"},
        "WSO radar polarization selector"
    };

    // ── Chaff / Flare Dispense ────────────────────────────────────────────────
    // Modeled as single-action button: value is always "DISPENSE".
    wsoControls_["wso_chaff"] = {
        "wso_chaff",
        "WSO_CHAFF",
        {"DISPENSE"},
        "WSO chaff dispense button"
    };

    wsoControls_["wso_flare"] = {
        "wso_flare",
        "WSO_FLARE",
        {"DISPENSE"},
        "WSO flare dispense button"
    };

    wsoControls_["wso_countermeasures"] = {
        "wso_countermeasures",
        "WSO_COUNTERMEASURES",
        {"GO", "OFF"},
        "WSO countermeasures dispense switch"
    };

    // ── IFF ───────────────────────────────────────────────────────────────────
    wsoControls_["wso_iff_master"] = {
        "wso_iff_master",
        "WSO_IFF_MASTER",
        {"OFF", "STBY", "LOW", "NORMAL", "EMER"},
        "WSO IFF master mode selector"
    };

    // ── INS ───────────────────────────────────────────────────────────────────
    wsoControls_["wso_ins_mode"] = {
        "wso_ins_mode",
        "WSO_INS_MODE",
        {"OFF", "STBY", "ALIGN", "NAV", "ATT"},
        "WSO INS mode selector"
    };
}

// =============================================================================
//  ModeHandler interface
// =============================================================================

bool WSOControlMode::CanHandle(const Intent& intent) const {
    return intent.type == Intent::Type::COMMAND;
}

bool WSOControlMode::HandleIntent(const Intent& intent) {
    if (intent.type != Intent::Type::COMMAND) {
        return false;
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    // Normalize control name to lower-case
    std::string controlName = cmd.command_name;
    std::transform(controlName.begin(), controlName.end(),
                   controlName.begin(), ::tolower);

    auto it = wsoControls_.find(controlName);
    if (it == wsoControls_.end()) {
        std::cout << "[WSOControlMode] Unknown WSO control: " << cmd.command_name << "\n";
        return false;
    }

    const WSOControlDef& def = it->second;

    // Extract value/position — same parameter key priority as DirectControlMode
    std::string value;
    if (cmd.parameters.count("position")) {
        value = cmd.parameters.at("position");
    } else if (cmd.parameters.count("value")) {
        value = cmd.parameters.at("value");
    } else if (cmd.parameters.count("state")) {
        value = cmd.parameters.at("state");
    } else if (cmd.parameters.count("action")) {
        value = cmd.parameters.at("action");
    }

    // Upper-case for registry lookup
    std::transform(value.begin(), value.end(), value.begin(), ::toupper);

    if (value.empty()) {
        std::cout << "[WSOControlMode] No value/position for control: "
                  << cmd.command_name << "\n";
        return false;
    }

    // Validate value against the control's accepted set
    const auto& validVals = def.validValues;
    bool valid = std::find(validVals.begin(), validVals.end(), value) != validVals.end();
    if (!valid) {
        std::cout << "[WSOControlMode] Invalid value \"" << value
                  << "\" for control \"" << controlName << "\"\n";
        return false;
    }

    // Build the disco-io action name: {PREFIX}_{VALUE}
    const std::string actionName = def.actionPrefix + "_" + value;

    // Record for GenerateResponse
    lastControl_ = controlName;
    lastValue_   = value;

    if (discoIO_) {
        std::cout << "[WSOControlMode] Dispatching: " << actionName << "\n";
        discoIO_->command(actionName, 0.0f);
    } else {
        std::cout << "[WSOControlMode] No DiscoIO — cannot dispatch cockpit command: "
                  << actionName << "\n";
        return false;
    }

    return true;
}

std::string WSOControlMode::GenerateResponse(const Intent& intent) {
    if (intent.type != Intent::Type::COMMAND) {
        return "WSO: unable to process that command.";
    }

    const auto& cmd = static_cast<const CommandIntent&>(intent);

    std::string controlName = cmd.command_name;
    std::transform(controlName.begin(), controlName.end(),
                   controlName.begin(), ::tolower);

    std::string value;
    if (cmd.parameters.count("position")) {
        value = cmd.parameters.at("position");
    } else if (cmd.parameters.count("value")) {
        value = cmd.parameters.at("value");
    } else if (cmd.parameters.count("state")) {
        value = cmd.parameters.at("state");
    } else if (cmd.parameters.count("action")) {
        value = cmd.parameters.at("action");
    }
    std::transform(value.begin(), value.end(), value.begin(), ::tolower);

    return BuildResponse(controlName, value);
}

std::string WSOControlMode::BuildResponse(const std::string& control,
                                          const std::string& value) const {
    // Radar power
    if (control == "wso_radar_power") {
        if (value == "opr" || value == "OPR")    return "Radar operating.";
        if (value == "standby")                   return "Radar to standby.";
        if (value == "off")                       return "Radar offline.";
        if (value == "test")                      return "Radar in test.";
        if (value == "emergency")                 return "Radar emergency power.";
    }

    // Radar mode
    if (control == "wso_radar_mode") {
        if (value == "pd_search")  return "Pulse-Doppler search.";
        if (value == "ai_search")  return "AI search mode.";
        if (value == "rws")        return "Range while search.";
        if (value == "tws")        return "Track while scan.";
        if (value == "track")      return "Single target track.";
        if (value == "map")        return "Ground mapping mode.";
    }

    // Radar range
    if (control == "wso_radar_range") {
        return "Radar range " + value + " miles.";
    }

    // TACAN
    if (control == "wso_tacan_mode") {
        if (value == "off")  return "TACAN off.";
        if (value == "rec")  return "TACAN receive.";
        if (value == "tr")   return "TACAN transmit-receive.";
        if (value == "aa")   return "TACAN air-to-air.";
        if (value == "bcn")  return "TACAN beacon mode.";
    }

    // ECM
    if (control == "wso_ecm_power") {
        if (value == "off")     return "ECM off.";
        if (value == "standby") return "ECM standby.";
        if (value == "opr")     return "ECM active.";
    }

    // Chaff / Flare / Countermeasures
    if (control == "wso_chaff")            return "Chaff away.";
    if (control == "wso_flare")            return "Flares away.";
    if (control == "wso_countermeasures") {
        if (value == "go")  return "Countermeasures go.";
        if (value == "off") return "Countermeasures safe.";
    }

    // IFF
    if (control == "wso_iff_master") {
        if (value == "off")    return "IFF off.";
        if (value == "stby")   return "IFF standby.";
        if (value == "normal") return "IFF normal.";
        if (value == "emer")   return "IFF emergency.";
    }

    // INS
    if (control == "wso_ins_mode") {
        if (value == "off")   return "INS off.";
        if (value == "stby")  return "INS standby.";
        if (value == "align") return "INS aligning.";
        if (value == "nav")   return "INS navigation.";
        if (value == "att")   return "INS attitude mode.";
    }

    // Generic fallback
    std::ostringstream ss;
    ss << "WSO: " << control << " set to " << value << ".";
    return ss.str();
}

void WSOControlMode::OnEnter() {
    std::cout << "[WSOControlMode] Entered WSO control mode\n";
}

void WSOControlMode::OnExit() {
    std::cout << "[WSOControlMode] Exited WSO control mode\n";
}

} // namespace disco
