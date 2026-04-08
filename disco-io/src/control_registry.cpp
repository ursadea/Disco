// =============================================================================
// disco-io/src/control_registry.cpp
// Parses the DCS-BIOS JSON schema into in-memory ControlDef objects.
// =============================================================================

#include "control_registry.h"

#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

// nlohmann/json is fetched by the parent project's CMake (FetchContent).
// The include path is provided by target_link_libraries(… nlohmann_json::nlohmann_json).
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco_io {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static OutputType parseOutputType(const std::string& s)
{
    if (s == "string") return OutputType::String;
    return OutputType::Integer; // default / "integer"
}

static InputInterface parseInterface(const std::string& s)
{
    if (s == "fixed_step")    return InputInterface::FixedStep;
    if (s == "variable_step") return InputInterface::VariableStep;
    if (s == "action")        return InputInterface::Action;
    return InputInterface::SetState; // default / "set_state"
}

static OutputDef parseOutput(const json& j)
{
    OutputDef out;
    out.type        = parseOutputType(j.value("type", "integer"));
    out.description = j.value("description", "");
    out.suffix      = j.value("suffix", "");

    if (out.type == OutputType::Integer) {
        out.address   = j.value("address",   uint16_t{0});
        out.mask      = j.value("mask",      uint16_t{0xFFFF});
        out.shift_by  = j.value("shift_by",  uint8_t{0});
        out.max_value = j.value("max_value", uint16_t{0});
    } else {
        out.address    = j.value("address",    uint16_t{0});
        out.max_length = j.value("max_length", uint16_t{0});
    }

    return out;
}

static InputDef parseInput(const json& j)
{
    InputDef in;
    in.interface_type  = parseInterface(j.value("interface", "set_state"));
    in.max_value       = j.value("max_value",      uint16_t{0});
    in.suggested_step  = j.value("suggested_step", int{0});
    in.argument        = j.value("argument",       std::string{});
    in.description     = j.value("description",    std::string{});
    return in;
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

    controls_.clear();

    for (auto& [key, val] : root.items()) {
        ControlDef def;
        def.identifier   = val.value("identifier",   key);
        def.category     = val.value("category",     std::string{});
        def.description  = val.value("description",  std::string{});
        def.control_type = val.value("control_type", std::string{});

        if (val.contains("inputs") && val["inputs"].is_array()) {
            for (auto& inp : val["inputs"]) {
                def.inputs.push_back(parseInput(inp));
            }
        }

        if (val.contains("outputs") && val["outputs"].is_array()) {
            for (auto& out : val["outputs"]) {
                def.outputs.push_back(parseOutput(out));
            }
        }

        controls_.emplace(def.identifier, std::move(def));
    }

    std::cout << "[disco-io] ControlRegistry: loaded " << controls_.size()
              << " controls from '" << jsonPath << "'\n";
    return true;
}

// ---------------------------------------------------------------------------
// Query
// ---------------------------------------------------------------------------

const ControlDef* ControlRegistry::find(const std::string& id) const
{
    auto it = controls_.find(id);
    return (it != controls_.end()) ? &it->second : nullptr;
}

std::vector<std::string> ControlRegistry::allIdentifiers() const
{
    std::vector<std::string> ids;
    ids.reserve(controls_.size());
    for (auto& [id, _] : controls_) {
        ids.push_back(id);
    }
    return ids;
}

std::vector<std::string> ControlRegistry::categories() const
{
    std::set<std::string> cats;
    for (auto& [_, def] : controls_) {
        if (!def.category.empty()) cats.insert(def.category);
    }
    return std::vector<std::string>(cats.begin(), cats.end());
}

std::vector<const ControlDef*> ControlRegistry::byCategory(const std::string& cat) const
{
    std::vector<const ControlDef*> result;
    for (auto& [_, def] : controls_) {
        if (def.category == cat) result.push_back(&def);
    }
    return result;
}

} // namespace disco_io
