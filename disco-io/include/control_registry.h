#pragma once
// =============================================================================
// disco-io/include/control_registry.h
// Loads and indexes the arg_number-based F-4E.json control definitions.
// Thread-safe for reads after load(); load() itself is not thread-safe.
// =============================================================================

#include "control_types.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace disco_io {

class ControlRegistry {
public:
    ControlRegistry() = default;

    /// Parse the JSON file at jsonPath and populate the internal indexes.
    /// Returns true on success, false on file-not-found or parse error.
    bool load(const std::string& jsonPath);

    // -------------------------------------------------------------------------
    // Input queries
    // -------------------------------------------------------------------------

    /// Look up an input by its string ID. Returns nullptr if not found.
    const InputDef* findInput(const std::string& id) const;

    /// Total number of loaded inputs.
    std::size_t inputCount() const { return inputs_by_id_.size(); }

    // -------------------------------------------------------------------------
    // Output queries
    // -------------------------------------------------------------------------

    /// Look up an output by its string ID. Returns nullptr if not found.
    const OutputDef* findOutput(const std::string& id) const;

    /// Look up an output by its arg_number. Returns nullptr if not found
    /// or if arg_number == -1 (export-hook-based outputs).
    const OutputDef* findOutputByArg(int arg_number) const;

    /// Total number of loaded outputs.
    std::size_t outputCount() const { return outputs_by_id_.size(); }

    // -------------------------------------------------------------------------
    // Action queries
    // -------------------------------------------------------------------------

    /// Look up a named action by its string ID (e.g. "GEAR_DOWN").
    /// Returns nullptr if not found.
    const ActionDef* findAction(const std::string& id) const;

    /// Total number of loaded actions.
    std::size_t actionCount() const { return actions_by_id_.size(); }

    /// All action IDs in load order.
    const std::vector<std::string>& allActionIds() const { return action_ids_; }

    // -------------------------------------------------------------------------
    // Metadata
    // -------------------------------------------------------------------------

    /// Aircraft identifier string from the JSON root (e.g. "F-4E-45MC").
    const std::string& aircraftName() const { return aircraft_name_; }

private:
    std::unordered_map<std::string, InputDef>  inputs_by_id_;
    std::unordered_map<std::string, OutputDef> outputs_by_id_;
    std::unordered_map<int, std::string>       arg_to_output_id_; // arg_number → id
    std::unordered_map<std::string, ActionDef> actions_by_id_;
    std::vector<std::string>                   action_ids_;        // preserves load order

    std::string aircraft_name_;
};

} // namespace disco_io
