#pragma once
// =============================================================================
// disco-io/include/control_registry.h
// Loads and indexes DCS-BIOS format control definitions from F-4E.json.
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

    /// Parse the JSON file at jsonPath and populate the internal index.
    /// Returns true on success, false on file-not-found or parse error.
    bool load(const std::string& jsonPath);

    /// Look up a control by identifier.
    /// Returns nullptr if not found.
    const ControlDef* find(const std::string& id) const;

    /// Return all registered identifier strings.
    std::vector<std::string> allIdentifiers() const;

    /// Return the set of unique category strings.
    std::vector<std::string> categories() const;

    /// Return all controls in a given category.
    std::vector<const ControlDef*> byCategory(const std::string& cat) const;

    /// Return the total number of registered controls.
    std::size_t size() const { return controls_.size(); }

private:
    std::unordered_map<std::string, ControlDef> controls_;
};

} // namespace disco_io
