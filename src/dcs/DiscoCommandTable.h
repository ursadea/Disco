#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace disco {

// =============================================================================
//  CockpitClick — one performClickableAction call in DCS
// =============================================================================
struct CockpitClick {
    int         deviceId;      // devices.lua numeric device ID
    int         cmdId;         // command_defs.lua numeric command ID
    float       value;         // value passed to performClickableAction
    std::string description;   // human-readable label for logging
};

// A named action is one or more clicks (e.g. guarded switch = 2 clicks)
using CockpitAction = std::vector<CockpitClick>;

// =============================================================================
//  DiscoCommandTable — loads F4E_CommandTable.json and maps action names to
//  ordered click sequences.
//
//  Action name convention: "{CONTROL}_{POSITION}" in UPPER_SNAKE_CASE.
//  Examples: "GEAR_DOWN", "MASTER_ARM_ARM", "FLAPS_FULL", "RWR_HANDOFF"
// =============================================================================
class DiscoCommandTable {
public:
    DiscoCommandTable() = default;

    /// Load from a JSON file.  Returns true on success.
    bool LoadFromFile(const std::string& jsonPath);

    /// Look up a named action (case-sensitive).
    std::optional<CockpitAction> FindAction(const std::string& actionName) const;

    /// True when the table was loaded successfully.
    bool IsLoaded() const { return m_loaded; }

    /// Aircraft type string from the JSON (e.g. "F-4E").
    const std::string& GetAircraft() const { return m_aircraft; }

    /// All action names (for logging / introspection).
    std::vector<std::string> GetAllActionNames() const;

private:
    std::unordered_map<std::string, CockpitAction> m_actions;
    std::string m_aircraft;
    bool        m_loaded{ false };
};

} // namespace disco
