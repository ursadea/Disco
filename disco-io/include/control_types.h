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
// FlightState — snapshot of flight parameters from the "flight" JSON section.
// Populated from LoGet* calls in DiscoExport.lua every frame (20 Hz).
// ---------------------------------------------------------------------------

struct FlightState {
    // Core airspeed / altitude
    float ias       = 0.0f;  // indicated airspeed (m/s, Lua converts via Lo*)
    float tas       = 0.0f;  // true airspeed (m/s)
    float mach      = 0.0f;  // Mach number
    float alt       = 0.0f;  // altitude MSL (metres)
    float agl       = 0.0f;  // altitude AGL (metres)
    float vs        = 0.0f;  // vertical speed (m/s)
    float hdg       = 0.0f;  // magnetic heading (radians)
    float aoa       = 0.0f;  // angle of attack (radians)

    // Attitude (from LoGetADIPitchBankYaw)
    float pitch     = 0.0f;  // pitch angle (radians, nose-up positive)
    float bank      = 0.0f;  // bank angle (radians, right-wing-down positive)
    float yaw       = 0.0f;  // yaw angle (radians)

    // Sideslip / slip ball
    float sideslip  = 0.0f;  // sideslip angle (radians)
    float slip_ball = 0.0f;  // slip/skid ball position (-1..+1)

    // G forces (from LoGetAccelerationUnits)
    float gx        = 0.0f;  // lateral G
    float gy        = 0.0f;  // vertical G (normal load factor)
    float gz        = 0.0f;  // longitudinal G

    // Body-axis velocity vector (from LoGetVectorVelocity, m/s)
    float vx        = 0.0f;
    float vy        = 0.0f;
    float vz        = 0.0f;

    // Wind vector (from LoGetVectorWindVelocity, m/s)
    float wx        = 0.0f;
    float wy        = 0.0f;
    float wz        = 0.0f;
};

// ---------------------------------------------------------------------------
// NavState — navigation / HSI data from the "nav" JSON section.
// Populated from LoGetControlPanel_HSI, LoGetNavigationInfo, etc.
// ---------------------------------------------------------------------------

struct NavState {
    float hsi_hdg     = 0.0f;  // HSI heading pointer (radians)
    float hsi_course  = 0.0f;  // selected course (radians)
    float hsi_bearing = 0.0f;  // bearing pointer (radians)
    float hsi_dev     = 0.0f;  // course deviation (radians)
    float glide_dev   = 0.0f;  // ILS glide slope deviation
    float side_dev    = 0.0f;  // ILS localizer deviation
    float radar_alt   = 0.0f;  // radar altimeter reading (metres)
    float baro_mmhg   = 0.0f;  // barometric pressure (mmHg)

    std::string mode;           // nav master mode string
    std::string submode;        // nav submode string
    std::string acs;            // ACS mode string

    int         wp_num    = 0;  // current waypoint number
    float       wp_speed  = 0.0f; // required waypoint speed (m/s)
    std::string wp_action;      // waypoint action string
};

// ---------------------------------------------------------------------------
// EngineState — engine parameters from the "engine" JSON section.
// Populated from LoGetEngineInfo in DiscoExport.lua.
// ---------------------------------------------------------------------------

struct EngineState {
    float rpm_l       = 0.0f;  // left engine RPM (%)
    float rpm_r       = 0.0f;  // right engine RPM (%)
    float temp_l      = 0.0f;  // left EGT (°C)
    float temp_r      = 0.0f;  // right EGT (°C)
    float fuel_flow_l = 0.0f;  // left fuel flow (kg/s)
    float fuel_flow_r = 0.0f;  // right fuel flow (kg/s)
    float hyd_l       = 0.0f;  // left hydraulic pressure (kg/cm²)
    float hyd_r       = 0.0f;  // right hydraulic pressure (kg/cm²)
    float fuel_int    = 0.0f;  // internal fuel (kg)
    float fuel_ext    = 0.0f;  // external fuel (kg)
};

// ---------------------------------------------------------------------------
// MechState — aircraft mechanization from the "mech" JSON section.
// Populated from LoGetMechInfo in DiscoExport.lua.
// All positions are normalized 0.0–1.0 unless noted.
// ---------------------------------------------------------------------------

struct MechState {
    float gear       = 0.0f;  // landing gear position (0=up, 1=down)
    float flaps      = 0.0f;  // flap position (0=retracted, 1=fully deployed)
    float speedbrake = 0.0f;  // speed brake position (0=closed, 1=fully open)
    float hook       = 0.0f;  // arresting hook (0=up, 1=down)
    float canopy     = 0.0f;  // canopy position (0=closed, 1=open)
    float elev_l     = 0.0f;  // left elevator deflection (-1..+1)
    float elev_r     = 0.0f;  // right elevator deflection (-1..+1)
    float ail_l      = 0.0f;  // left aileron deflection (-1..+1)
    float ail_r      = 0.0f;  // right aileron deflection (-1..+1)
    float rudder     = 0.0f;  // rudder deflection (-1..+1)
};

// ---------------------------------------------------------------------------
// WeaponsState — weapons and countermeasures from the "weapons" JSON section.
// Populated from LoGetPayloadInfo + LoGetSnares in DiscoExport.lua.
// ---------------------------------------------------------------------------

struct WeaponsState {
    int station = 0;  // currently selected weapon station
    int cannon  = 0;  // 20mm cannon rounds remaining
    int chaff   = 0;  // chaff cartridges remaining
    int flare   = 0;  // flare cartridges remaining
};

// ---------------------------------------------------------------------------
// WarningsState — master caution panel from the "warnings" JSON section.
// Populated from LoGetMCPState in DiscoExport.lua.
// ---------------------------------------------------------------------------

struct WarningsState {
    bool master_warn = false;  // master warning light
    bool ap_on       = false;  // autopilot engaged
    bool canopy_open = false;  // canopy not locked
    bool stall       = false;  // stall warning
    bool gear_fail   = false;  // landing gear system failure
    bool radar_fail  = false;  // radar system failure
    bool eng_l_fail  = false;  // left engine failure
    bool eng_r_fail  = false;  // right engine failure
};

// ---------------------------------------------------------------------------
// PositionState — aircraft identification / geo position from "position".
// Populated from LoGetSelfData in DiscoExport.lua.
// ---------------------------------------------------------------------------

struct PositionState {
    float lat        = 0.0f;  // geodetic latitude (degrees)
    float lon        = 0.0f;  // geodetic longitude (degrees)
    std::string unit;          // DCS unit name
    std::string group;         // DCS group name
    int   coalition  = 0;      // coalition ID (0=neutral, 1=red, 2=blue)
    bool  radar_on   = false;  // radar emitting
};

// ---------------------------------------------------------------------------
// ContactEntry — a single nearby aircraft contact from the "contacts" array.
// Populated from LoGetWorldObjects("units") in DiscoExport.lua (1 Hz, 20nm).
// ---------------------------------------------------------------------------

struct ContactEntry {
    int         id        = 0;    // DCS world object ID
    std::string name;             // unit name
    int         coalition = 0;    // coalition ID
    float       hdg       = 0.0f; // heading (radians)
    float       alt       = 0.0f; // altitude MSL (metres)
    float       lat       = 0.0f; // geodetic latitude (degrees)
    float       lon       = 0.0f; // geodetic longitude (degrees)
    float       dist      = 0.0f; // slant range (metres)
};

// ---------------------------------------------------------------------------
// ContactsState — snapshot of all contacts from the last "contacts" update.
// ---------------------------------------------------------------------------

struct ContactsState {
    std::vector<ContactEntry> contacts;
};

} // namespace disco_io
