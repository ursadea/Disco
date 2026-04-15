#pragma once
// =============================================================================
// disco-io/include/control_types.h
// Data structures for the arg_number-based F-4E control definition schema.
// Matches the JSON produced by tools/DCS-Extractor/extract_dcsbios_f4e.lua.
// All types are in namespace disco_io.
// =============================================================================

#include <string>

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

} // namespace disco_io
