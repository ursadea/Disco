#pragma once
#include <string>
#include <vector>

namespace disco {

struct ChecklistItem {
    std::string id;
    std::string challenge;  // What Disco reads aloud: "Battery"
    std::string response;   // Expected pilot answer shown in UI: "ON"
};

struct ChecklistDefinition {
    std::string               id;
    std::string               name;
    std::string               aircraft;
    std::string               preamble;   // intro speech; empty = skip
    std::vector<ChecklistItem> items;

    // Loads from a JSON file.  Returns false on missing file or parse error.
    static bool LoadFromFile(const std::string& path, ChecklistDefinition& out);
};

} // namespace disco
