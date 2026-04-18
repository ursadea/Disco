#pragma once
// =============================================================================
// disco-io/include/control_types.h
// Data structures for the arg_number-based F-4E control definition schema.
// Matches the JSON produced by tools/DCS-Extractor/extract_dcsbios_f4e.lua.
// All types are in namespace disco_io.
// =============================================================================

#include <string>
#include <vector>

namespace disco_io {

// ---------------------------------------------------------------------------
// InputDef — one cockpit input (button/switch/knob) that Disco can command.
// Corresponds to one element of the "inputs" array in F-4E.json.
// ---------------------------------------------------------------------------

struct InputDef {
    std::string id;              // unique identifier, e.g. "PLT_KY_28_P_MODE_TEST"
    std::string type;            // "push_button", "toggle_switch", "potentiometer", etc.
    int         device_id    = 0;   // DCS device ID for the CLICK command
    int         command_id   = 0;   // DCS command ID for the CLICK command
    int         command_id_2 = -1;  // second command ID (e.g. spring-3pos release); -1 if absent
    int         arg_number   = -1;  // cockpit argument number for readback; -1 if unavailable
    std::string category;        // e.g. "PLT KY-28"
    std::string description;     // human-readable label
};

// ---------------------------------------------------------------------------
// OutputDef — one cockpit output (indicator/gauge/display) Disco can read.
// Corresponds to one element of the "outputs" array in F-4E.json.
// ---------------------------------------------------------------------------

struct OutputDef {
    std::string id;              // unique identifier, e.g. "PLT_KY_28_P_MODE"
    std::string type;            // "float", "integer", "string"
    int         arg_number   = -1;  // cockpit argument number; -1 if export-hook-based
    float       range_min    = 0.0f;
    float       range_max    = 1.0f;
    int         max_value    = 0;   // upper bound for integer-type outputs
    int         max_length   = 0;   // byte length for string-type outputs
    std::string category;
    std::string description;
};

// ---------------------------------------------------------------------------
// ActionStep — one DCS click within a named action sequence.
// References an InputDef by ID and carries the value to send.
// ---------------------------------------------------------------------------

struct ActionStep {
    std::string input_id;    // ID of the InputDef to click, e.g. "PLT_GEAR_LEVER"
    float       value = 0.0f; // value passed to CLICK (e.g. 1.0 for DOWN, 0.0 for UP)
};

// ---------------------------------------------------------------------------
// ActionDef — a named, high-level cockpit operation (e.g. "GEAR_DOWN").
// May consist of one or more ActionSteps (supports guarded/multi-click switches).
// Corresponds to one element of the "actions" array in F-4E.json.
// ---------------------------------------------------------------------------

struct ActionDef {
    std::string              id;          // e.g. "GEAR_DOWN"
    std::string              description; // e.g. "Landing gear handle DOWN"
    std::string              category;    // e.g. "Gear & Hook"
    std::vector<ActionStep>  steps;       // ordered list of clicks to execute
};

// ---------------------------------------------------------------------------
// RwrState — snapshot of the F-4E ALR-46 RWR display (from indicator 11).
// Populated by parsing the "rwr" JSON object emitted by DiscoExport.lua.
// ---------------------------------------------------------------------------

struct RwrState {
    int  bearing      = -1;    // bearing to priority contact (0-359), -1 = none
    bool launch       = false; // true when any "M" symbol is active
    bool priority     = false; // true when priority diamond is displayed
    int  contacts     = 0;     // total active contact symbols

    // Priority contact symbol: raw string from the set_file text element.
    // Examples: "2" (SA-2), "6" (SA-6), "H" (Hawk), "M" (missile), "" (none).
    std::string priority_sym;

    // Backward-compat numeric type: tonumber(priority_sym), or -1 if non-numeric.
    int threat_type = -1;

    // All active contact symbols from slots 2–20, in order of appearance.
    // Mirrors the allSyms array built by buildRwrJSON() in DiscoExport.lua.
    std::vector<std::string> all_syms;
};

// ---------------------------------------------------------------------------
// FlightState — snapshot of key flight parameters from the "flight" JSON
// section emitted by DiscoExport.lua every frame.
// ---------------------------------------------------------------------------

struct FlightState {
    float ias  = 0.0f;  // indicated airspeed (knots)
    float tas  = 0.0f;  // true airspeed (knots)
    float mach = 0.0f;  // Mach number
    float alt  = 0.0f;  // altitude MSL (feet)
    float agl  = 0.0f;  // altitude AGL (feet)
    float vs   = 0.0f;  // vertical speed (ft/min)
    float hdg  = 0.0f;  // magnetic heading (degrees)
    float aoa  = 0.0f;  // angle of attack (degrees)
};

} // namespace disco_io
