// =============================================================================
// disco-io/src/control_registry.cpp
// Parses the arg_number-based F-4E.json schema into InputDef / OutputDef /
// ActionDef objects.
// =============================================================================

#include "control_registry.h"

#include <fstream>
#include <iostream>
#include <stdexcept>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco_io {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static InputDef parseInput(const json& j)
{
    InputDef in;
    // Use explicit null-safe guards: j.value() throws when the key exists with a JSON null value
    in.id          = (j.contains("id")          && j["id"].is_string())          ? j["id"].get<std::string>()          : std::string{};
    in.type        = (j.contains("type")        && j["type"].is_string())        ? j["type"].get<std::string>()        : std::string{};
    in.device_id   = (j.contains("device_id")  && j["device_id"].is_number())   ? j["device_id"].get<int>()           : 0;
    in.command_id  = (j.contains("command_id") && j["command_id"].is_number())  ? j["command_id"].get<int>()          : 0;
    in.arg_number  = (j.contains("arg_number") && j["arg_number"].is_number())  ? j["arg_number"].get<int>()          : -1;
    in.category    = (j.contains("category")   && j["category"].is_string())    ? j["category"].get<std::string>()    : std::string{};
    in.description = (j.contains("description")&& j["description"].is_string()) ? j["description"].get<std::string>() : std::string{};
    in.command_id_2= (j.contains("command_id_2")&& j["command_id_2"].is_number())? j["command_id_2"].get<int>()       : -1;

    return in;
}

static OutputDef parseOutput(const json& j)
{
    OutputDef out;
    // Use explicit null-safe guards throughout
    out.id          = (j.contains("id")          && j["id"].is_string())          ? j["id"].get<std::string>()          : std::string{};
    out.type        = (j.contains("type")        && j["type"].is_string())        ? j["type"].get<std::string>()        : std::string{};
    out.category    = (j.contains("category")   && j["category"].is_string())    ? j["category"].get<std::string>()    : std::string{};
    out.description = (j.contains("description")&& j["description"].is_string()) ? j["description"].get<std::string>() : std::string{};
    out.max_value   = (j.contains("max_value")  && j["max_value"].is_number())   ? j["max_value"].get<int>()           : 0;
    out.max_length  = (j.contains("max_length") && j["max_length"].is_number())  ? j["max_length"].get<int>()          : 0;

    // arg_number may be absent or null for export-hook-based outputs
    if (j.contains("arg_number") && j["arg_number"].is_number()) {
        out.arg_number = j["arg_number"].get<int>();
    } else {
        out.arg_number = -1;
    }

    // range is an optional [min, max] array — wrap in try/catch (MED-8 fix)
    try {
        if (j.contains("range") && j["range"].is_array() && j["range"].size() >= 2) {
            out.range_min = j["range"][0].get<float>();
            out.range_max = j["range"][1].get<float>();
        } else {
            out.range_min = 0.0f;
            out.range_max = 1.0f;
        }
    } catch (const std::exception& e) {
        std::cerr << "[disco-io] ControlRegistry: malformed 'range' on output '"
                  << out.id << "': " << e.what() << " — defaulting to [0, 1]\n";
        out.range_min = 0.0f;
        out.range_max = 1.0f;
    }

    return out;
}

// ---------------------------------------------------------------------------
// load()
// ---------------------------------------------------------------------------

bool ControlRegistry::load(const std::string& jsonPath)
{
    std::ifstream file(jsonPath);
    if (!file.is_open()) {
        std::cerr << "[disco-io] ControlRegistry: cannot open '" << jsonPath << "'\n";
        return false;
    }

    json root;
    try {
        file >> root;
    } catch (const json::parse_error& e) {
        std::cerr << "[disco-io] ControlRegistry: JSON parse error in '"
                  << jsonPath << "': " << e.what() << "\n";
        return false;
    }

    if (!root.is_object()) {
        std::cerr << "[disco-io] ControlRegistry: expected JSON object at root\n";
        return false;
    }

    // HIGH-7 fix: parse into temporary local maps.  The live members are only
    // updated (via swap) if the entire load succeeds.  A partially-parsed
    // registry is never committed, so callers always see either the previous
    // complete state or the new complete state — never a mixture.
    std::unordered_map<std::string, InputDef>  tmp_inputs;
    std::unordered_map<std::string, OutputDef> tmp_outputs;
    std::unordered_map<int, std::string>       tmp_arg_to_output;
    std::unordered_map<std::string, ActionDef> tmp_actions;
    std::vector<std::string>                   tmp_action_ids;

    bool load_ok = true;

    // Aircraft name
    std::string tmp_aircraft = root.value("aircraft", std::string{});

    // Parse inputs array
    if (root.contains("inputs") && root["inputs"].is_array()) {
        for (const auto& j : root["inputs"]) {
            InputDef def = parseInput(j);
            if (!def.id.empty()) {
                auto [it, inserted] = tmp_inputs.emplace(def.id, std::move(def));
                if (!inserted) {
                    std::cerr << "[disco-io] ControlRegistry: duplicate input id '"
                              << it->first << "' in '" << jsonPath << "'\n";
                    load_ok = false;
                }
            }
        }
    }

    // Parse outputs array
    if (root.contains("outputs") && root["outputs"].is_array()) {
        for (const auto& j : root["outputs"]) {
            OutputDef def = parseOutput(j);
            if (!def.id.empty()) {
                if (def.arg_number != -1) {
                    auto [arg_it, arg_inserted] = tmp_arg_to_output.emplace(def.arg_number, def.id);
                    if (!arg_inserted) {
                        std::cerr << "[disco-io] ControlRegistry: duplicate output arg_number '"
                                  << def.arg_number << "' maps to both '" << arg_it->second
                                  << "' and '" << def.id << "' in '" << jsonPath << "'\n";
                    }
                }
                auto [out_it, out_inserted] = tmp_outputs.emplace(def.id, std::move(def));
                if (!out_inserted) {
                    std::cerr << "[disco-io] ControlRegistry: duplicate output id '"
                              << out_it->first << "' in '" << jsonPath << "'\n";
                    load_ok = false;
                }
            }
        }
    }

    std::cout << "[disco-io] ControlRegistry: parsed " << tmp_inputs.size()
              << " inputs + " << tmp_outputs.size()
              << " outputs from '" << jsonPath << "'\n";

    // Parse actions array
    if (root.contains("actions") && root["actions"].is_array()) {
        for (const auto& j : root["actions"]) {
            if (!j.is_object()) continue;

            ActionDef act;
            act.id          = (j.contains("id")          && j["id"].is_string())          ? j["id"].get<std::string>()          : std::string{};
            act.description = (j.contains("description") && j["description"].is_string()) ? j["description"].get<std::string>() : std::string{};
            act.category    = (j.contains("category")    && j["category"].is_string())    ? j["category"].get<std::string>()    : std::string{};

            if (act.id.empty()) {
                std::cerr << "[disco-io] ControlRegistry: action with missing/empty id in '"
                          << jsonPath << "'\n";
                load_ok = false;
                continue;
            }

            if (j.contains("steps") && j["steps"].is_array()) {
                for (const auto& s : j["steps"]) {
                    if (!s.is_object()) continue;
                    ActionStep step;
                    step.input_id = (s.contains("input_id") && s["input_id"].is_string()) ? s["input_id"].get<std::string>() : std::string{};
                    step.value    = (s.contains("value")    && s["value"].is_number())    ? s["value"].get<float>()           : 0.0f;
                    if (!step.input_id.empty()) {
                        act.steps.push_back(std::move(step));
                    } else {
                        std::cerr << "[disco-io] ControlRegistry: action '" << act.id
                                  << "' contains step with missing/empty input_id in '"
                                  << jsonPath << "'\n";
                        load_ok = false;
                    }
                }
            }

            if (act.steps.empty()) {
                std::cerr << "[disco-io] ControlRegistry: action '" << act.id
                          << "' has no valid steps in '" << jsonPath << "'\n";
                load_ok = false;
            }

            auto [act_it, act_inserted] = tmp_actions.emplace(act.id, std::move(act));
            if (!act_inserted) {
                std::cerr << "[disco-io] ControlRegistry: duplicate action id '"
                          << act_it->first << "' in '" << jsonPath << "'\n";
                load_ok = false;
            } else {
                tmp_action_ids.push_back(act_it->first);
            }
        }
    }

    if (!load_ok) {
        std::cerr << "[disco-io] ControlRegistry: load failed due to schema validation errors in '"
                  << jsonPath << "' — registry unchanged\n";
        return false;
    }

    // All validation passed — atomically swap temp maps into live members.
    inputs_by_id_     = std::move(tmp_inputs);
    outputs_by_id_    = std::move(tmp_outputs);
    arg_to_output_id_ = std::move(tmp_arg_to_output);
    actions_by_id_    = std::move(tmp_actions);
    action_ids_       = std::move(tmp_action_ids);
    aircraft_name_    = std::move(tmp_aircraft);

    std::cout << "[disco-io] ControlRegistry: loaded " << inputs_by_id_.size()
              << " inputs + " << outputs_by_id_.size()
              << " outputs + " << actions_by_id_.size()
              << " actions from '" << jsonPath << "'\n";
    return true;
}

// ---------------------------------------------------------------------------
// Input queries
// ---------------------------------------------------------------------------

const InputDef* ControlRegistry::findInput(const std::string& id) const
{
    auto it = inputs_by_id_.find(id);
    return (it != inputs_by_id_.end()) ? &it->second : nullptr;
}

// ---------------------------------------------------------------------------
// Output queries
// ---------------------------------------------------------------------------

const OutputDef* ControlRegistry::findOutput(const std::string& id) const
{
    auto it = outputs_by_id_.find(id);
    return (it != outputs_by_id_.end()) ? &it->second : nullptr;
}

const OutputDef* ControlRegistry::findOutputByArg(int arg_number) const
{
    if (arg_number < 0) return nullptr;
    auto it = arg_to_output_id_.find(arg_number);
    if (it == arg_to_output_id_.end()) return nullptr;
    return findOutput(it->second);
}

// ---------------------------------------------------------------------------
// Action queries
// ---------------------------------------------------------------------------

const ActionDef* ControlRegistry::findAction(const std::string& id) const
{
    auto it = actions_by_id_.find(id);
    return (it != actions_by_id_.end()) ? &it->second : nullptr;
}

} // namespace disco_io
