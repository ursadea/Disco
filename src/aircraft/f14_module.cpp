#include "aircraft/f14_module.h"
#include <algorithm>
#include <iostream>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────

F14Module::F14Module() {
    InitializeControls();
    InitializeWeapons();
    InitializeSequences();
    InitializeChecklists();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Controls
// ─────────────────────────────────────────────────────────────────────────────

void F14Module::InitializeControls() {
    controls_ = {
        // Flight controls
        { "GEAR_HANDLE",        "LDG_GEAR_HANDLE",    {"0","1"},          "", "Landing gear handle" },
        { "FLAP_HANDLE",        "FLAPS_HANDLE",        {"0","1","2"},      "", "Flaps handle (0=UP, 1=HALF, 2=FULL)" },
        { "SPEED_BRAKE",        "SPEED_BRAKE_SWITCH",  {"0","1"},          "", "Speed brakes (0=IN, 1=OUT)" },
        { "HOOK_HANDLE",        "HOOK_HANDLE",         {"0","1"},          "", "Arresting hook (0=UP, 1=DOWN)" },
        { "WING_SWEEP_HANDLE",  "WING_SWEEP_HANDLE",   {"0","1","2","3"},  "", "Wing sweep (0=AUTO, 1=FWD, 2=MID, 3=AFT)" },
        { "WING_FOLD",          "WING_FOLD_HANDLE",    {"0","1"},          "", "Wing fold (0=SPREAD, 1=FOLD)" },
        // Carrier / deck ops
        { "LAUNCH_BAR",         "LAUNCH_BAR_SWITCH",   {"0","1"},          "", "Launch bar (0=RETRACT, 1=EXTEND)" },
        { "PARKING_BRAKE",      "PARKING_BRAKE_HANDLE",{"0","1"},          "", "Parking brake (0=OFF, 1=ON)" },
        // Lights
        { "EXT_LIGHT_MASTER",   "EXT_LIGHTS_MASTER",   {"0","1"},          "", "External lights master" },
        { "FORMATION_LIGHTS",   "FORM_LIGHTS",          {"0","1","2","3"},  "", "Formation lights (0-3)" },
        // Canopy
        { "CANOPY",             "CANOPY_HANDLE",        {"0","1"},          "", "Canopy (0=CLOSED, 1=OPEN)" },
        // Weapons
        { "MASTER_ARM",         "MASTER_ARM_SWITCH",    {"0","1"},          "", "Master arm (0=SAFE, 1=ARM)" },
        { "RIO_WEAPON_SELECT",  "RIO_WPN_SELECT",       {"0","1","2","3"},  "", "RIO weapon select (0=AIM-54, 1=AIM-7, 2=AIM-9, 3=GUN)" },
        // Refueling
        { "REFUEL_PROBE",       "REFUEL_PROBE_HANDLE",  {"0","1"},          "", "Refueling probe (0=RETRACT, 1=EXTEND)" },
    };
}

// ─────────────────────────────────────────────────────────────────────────────
//  Weapons
// ─────────────────────────────────────────────────────────────────────────────

void F14Module::InitializeWeapons() {
    weapons_ = {
        { "AIM-54C Phoenix",    "AAM", {"0","1","2"},   0, 6  },
        { "AIM-7 Sparrow",      "AAM", {"0","1"},       0, 4  },
        { "AIM-9 Sidewinder",   "AAM", {"0","1"},       0, 4  },
        { "M61A1 Vulcan",       "GUN", {"0","1"},       0, 675 },
    };
}

// ─────────────────────────────────────────────────────────────────────────────
//  Sequences / Checklists
// ─────────────────────────────────────────────────────────────────────────────

void F14Module::InitializeSequences() {
    sequences_ = {
        { "Rig for Landing",   "data/sequences/f14_rig_for_landing.json",  "config"   },
    };
}

void F14Module::InitializeChecklists() {
    checklists_ = {
        { "Carrier Landing",   "data/checklists/f14_carrier_landing.json", "approach" },
    };
}

// ─────────────────────────────────────────────────────────────────────────────
//  Lookups
// ─────────────────────────────────────────────────────────────────────────────

ControlDefinition* F14Module::FindControl(const std::string& name) {
    for (auto& c : controls_)
        if (c.name == name) return &c;
    return nullptr;
}

const ControlDefinition* F14Module::FindControl(const std::string& name) const {
    for (const auto& c : controls_)
        if (c.name == name) return &c;
    return nullptr;
}

bool F14Module::HasControl(const std::string& name) const {
    return FindControl(name) != nullptr;
}

std::string F14Module::GetDcsBiosId(const std::string& name) const {
    const auto* c = FindControl(name);
    return c ? c->dcsbiosId : "";
}

bool F14Module::ValidateControl(const std::string& name,
                                 const std::string& position) {
    auto* c = FindControl(name);
    if (!c) return false;

    const auto& valid = c->validPositions;
    bool ok = std::find(valid.begin(), valid.end(), position) != valid.end();
    if (ok) c->currentPosition = position;
    return ok;
}

bool F14Module::HasWeapon(const std::string& weapon) const {
    for (const auto& w : weapons_)
        if (w.name == weapon) return true;
    return false;
}

bool F14Module::SelectWeapon(const std::string& weapon) {
    for (auto& w : weapons_) {
        if (w.name == weapon && w.quantity > 0) return true;
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
//  State
// ─────────────────────────────────────────────────────────────────────────────

void F14Module::UpdateState(const DCSState& /*state*/) {
    // Placeholder — future: read gear/hook/wing state from DCS-BIOS addresses
}

std::string F14Module::GetStateInfo(const std::string& query) const {
    if (query == "aircraft") return "F-14B Tomcat";
    if (query == "variant")  return "F-14B";
    return "Unknown query: " + query;
}

bool F14Module::SupportsFeature(const std::string& feature) const {
    static const std::vector<std::string> supported = {
        "variable_wing_sweep", "carrier_ops", "rio_systems",
        "aim54_phoenix", "tcs", "acm_mode"
    };
    return std::find(supported.begin(), supported.end(), feature) != supported.end();
}

} // namespace disco
