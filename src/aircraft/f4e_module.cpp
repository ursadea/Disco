#include "aircraft/f4e_module.h"
#include <algorithm>
#include <sstream>
#include <iostream>

namespace disco {

F4EModule::F4EModule() {
    InitializeControls();
    InitializeWeapons();
    InitializeSequences();
    InitializeChecklists();
}

void F4EModule::InitializeControls() {
    // Landing gear
    controls_.push_back({
        "gear",
        "GEAR",
        {"UP", "DOWN"},
        "UP",
        "Landing gear lever"
    });
    
    // Flaps
    controls_.push_back({
        "flaps",
        "FLAPS",
        {"UP", "HALF", "FULL"},
        "UP",
        "Flap position switch"
    });
    
    // Master arm
    controls_.push_back({
        "master_arm",
        "MASTER_ARM",
        {"SAFE", "ARM"},
        "SAFE",
        "Master armament switch"
    });
    
    // Arresting hook
    controls_.push_back({
        "hook",
        "HOOK",
        {"UP", "DOWN"},
        "UP",
        "Arresting hook lever"
    });
    
    // Speed brake
    controls_.push_back({
        "speed_brake",
        "SPEED_BRAKE",
        {"IN", "OUT", "HOLD"},
        "IN",
        "Speed brake switch"
    });
    
    // Canopy
    controls_.push_back({
        "canopy",
        "CANOPY_HANDLE",
        {"OPEN", "CLOSE"},
        "CLOSE",
        "Canopy control handle"
    });
    
    // External lights
    controls_.push_back({
        "landing_lights",
        "LANDING_LIGHT_SW",
        {"OFF", "ON"},
        "OFF",
        "Landing lights switch"
    });
    
    controls_.push_back({
        "nav_lights",
        "NAV_LIGHTS",
        {"OFF", "DIM", "BRIGHT"},
        "OFF",
        "Navigation lights switch"
    });
    
    controls_.push_back({
        "position_lights",
        "POSITION_LIGHTS_SW",
        {"OFF", "ON"},
        "OFF",
        "Position lights switch"
    });
    
    controls_.push_back({
        "taxi_lights",
        "TAXI_LIGHT_SW",
        {"OFF", "ON"},
        "OFF",
        "Taxi light switch"
    });

    // Weapon selector knob (8-position)
    controls_.push_back({
        "weapon_select",
        "WEAPON_SELECT",
        {"ROCKETS", "ARM", "TV", "C", "B", "A", "AGM12", "BOMBS"},
        "ROCKETS",
        "Weapon selector knob"
    });

    // Fuze arming switch (4-position)
    controls_.push_back({
        "fuze_arm",
        "FUZE_ARM",
        {"SAFE", "NOSE", "TAIL", "BOTH"},
        "SAFE",
        "Fuze arming switch"
    });

    // Gun rate switch (toggle)
    controls_.push_back({
        "gun_rate",
        "GUN_RATE",
        {"LOW", "HIGH"},
        "LOW",
        "Gun rate switch"
    });

    // Weapon interlock switch (toggle)
    controls_.push_back({
        "interlock",
        "INTERLOCK",
        {"OUT", "IN"},
        "OUT",
        "Weapon interlock switch"
    });

    // WSO radar power knob (5-position)
    controls_.push_back({
        "radar_power",
        "RADAR_POWER",
        {"OFF", "TEST", "STANDBY", "OPERATE", "EMERGENCY"},
        "OFF",
        "WSO radar power knob"
    });

    // WSO radar mode knob (6-position)
    controls_.push_back({
        "radar_mode",
        "RADAR_MODE",
        {"BST", "RADAR", "MAP", "AIR_GROUND", "BEACON", "TV"},
        "BST",
        "WSO radar mode knob"
    });

    // Ripple quantity — number of bombs released per pass
    controls_.push_back({
        "ripple_qty",
        "RIPPLE_QTY",
        {"1", "2", "3", "4", "6", "8", "12", "18"},
        "1",
        "Ripple quantity selector"
    });

    // Ripple interval — time between releases in milliseconds
    controls_.push_back({
        "ripple_interval",
        "RIPPLE_INTERVAL",
        {"50", "100", "150", "200"},
        "50",
        "Ripple interval selector (milliseconds)"
    });
}

void F4EModule::InitializeWeapons() {
    // AIM-7 Sparrow (semi-active radar homing)
    weapons_.push_back({
        "AIM-7 Sparrow",
        "AAM",
        {"SPARROW", "RADAR"},
        0,  // Will be updated from DCS
        4   // Max capacity
    });
    
    // AIM-9 Sidewinder (infrared homing)
    weapons_.push_back({
        "AIM-9 Sidewinder",
        "AAM",
        {"SIDEWINDER", "HEAT"},
        0,
        4
    });
    
    // AGM-65 Maverick (air-to-ground missile)
    weapons_.push_back({
        "AGM-65 Maverick",
        "AGM",
        {"MAVERICK", "AG"},
        0,
        6
    });
    
    // Mk-82 500lb bomb
    weapons_.push_back({
        "Mk-82",
        "BOMB",
        {"BOMBS"},
        0,
        12
    });
    
    // CBU-52 cluster bomb
    weapons_.push_back({
        "CBU-52",
        "BOMB",
        {"BOMBS"},
        0,
        8
    });
    
    // M61 Vulcan 20mm cannon
    weapons_.push_back({
        "M61 Vulcan",
        "GUN",
        {"GUN"},
        640,
        640
    });
}

void F4EModule::InitializeSequences() {
    sequences_.push_back({
        "Cold Start",
        "data/sequences/f4e_cold_start.json",
        "startup"
    });
    
    sequences_.push_back({
        "Hot Start",
        "data/sequences/f4e_hot_start.json",
        "startup"
    });
    
    sequences_.push_back({
        "Rig for Landing",
        "data/sequences/f4e_landing.json",
        "approach"
    });
    
    sequences_.push_back({
        "Air-to-Air Setup",
        "data/sequences/f4e_a2a_setup.json",
        "config"
    });
    
    sequences_.push_back({
        "Air-to-Ground Setup",
        "data/sequences/f4e_a2g_setup.json",
        "config"
    });
    
    sequences_.push_back({
        "Engine Shutdown",
        "data/sequences/f4e_shutdown.json",
        "shutdown"
    });
}

void F4EModule::InitializeChecklists() {
    checklists_.push_back({
        "Pre-Flight",
        "data/checklists/f4e_preflight.json",
        "normal"
    });
    
    checklists_.push_back({
        "Before Engine Start",
        "data/checklists/f4e_before_start.json",
        "normal"
    });
    
    checklists_.push_back({
        "Engine Start",
        "data/checklists/f4e_engine_start.json",
        "normal"
    });
    
    checklists_.push_back({
        "After Engine Start",
        "data/checklists/f4e_after_start.json",
        "normal"
    });
    
    checklists_.push_back({
        "Before Takeoff",
        "data/checklists/f4e_before_takeoff.json",
        "normal"
    });
    
    checklists_.push_back({
        "Before Landing",
        "data/checklists/f4e_before_landing.json",
        "approach"
    });
    
    checklists_.push_back({
        "After Landing",
        "data/checklists/f4e_after_landing.json",
        "normal"
    });
    
    checklists_.push_back({
        "Engine Fire",
        "data/checklists/f4e_engine_fire.json",
        "emergency"
    });
}

bool F4EModule::ValidateControl(const std::string& name, const std::string& position) {
    ControlDefinition* control = FindControl(name);
    if (!control) {
        std::cout << "[F4EModule] Control not found: " << name << "\n";
        return false;
    }

    // Validate position
    auto it = std::find(control->validPositions.begin(),
                       control->validPositions.end(),
                       position);
    if (it == control->validPositions.end()) {
        std::cout << "[F4EModule] Invalid position '" << position
                  << "' for control '" << name << "'\n";
        return false;
    }

    // Update internal state
    control->currentPosition = position;
    return true;
}

std::string F4EModule::GetDcsBiosId(const std::string& name) const {
    const ControlDefinition* control = FindControl(name);
    return control ? control->dcsbiosId : std::string{};
}

bool F4EModule::HasControl(const std::string& name) const {
    return FindControl(name) != nullptr;
}

bool F4EModule::SelectWeapon(const std::string& weapon) {
    for (const auto& wpn : weapons_) {
        if (wpn.name == weapon) {
            std::cout << "[F4EModule] Weapon selected (catalog): " << weapon << "\n";
            return true;
        }
    }
    return false;
}

bool F4EModule::HasWeapon(const std::string& weapon) const {
    for (const auto& wpn : weapons_) {
        if (wpn.name == weapon && wpn.quantity > 0) {
            return true;
        }
    }
    return false;
}

void F4EModule::UpdateState(const DCSState& state) {
    // Note: DCSState is a key-value store, not a struct
    // We would read specific addresses to update currentState_
    // For now, just note that state was updated
    (void)state;  // Avoid unused parameter warning
}

std::string F4EModule::GetStateInfo(const std::string& query) const {
    std::ostringstream ss;

    // Note: In a real implementation, we'd query specific DCS-BIOS addresses
    // For now, return placeholder values

    if (query == "altitude") {
        ss << "altitude data unavailable";
    } else if (query == "speed") {
        ss << "speed data unavailable";
    } else if (query == "fuel") {
        ss << "fuel data unavailable";
    } else if (query == "heading") {
        ss << "heading data unavailable";
    } else if (query == "status") {
        ss << "Status: Connected to DCS, monitoring state";
    } else {
        return "Unknown query: " + query;
    }

    return ss.str();
}

bool F4EModule::SupportsFeature(const std::string& feature) const {
    // F-4E specific features
    if (feature == "radar") return true;
    if (feature == "rwr") return true;
    if (feature == "ecm") return true;
    if (feature == "maverick") return true;
    if (feature == "sparrow") return true;
    if (feature == "sidewinder") return true;
    
    return false;
}

ControlDefinition* F4EModule::FindControl(const std::string& name) {
    for (auto& control : controls_) {
        if (control.name == name) {
            return &control;
        }
    }
    return nullptr;
}

const ControlDefinition* F4EModule::FindControl(const std::string& name) const {
    for (const auto& control : controls_) {
        if (control.name == name) {
            return &control;
        }
    }
    return nullptr;
}

} // namespace disco
