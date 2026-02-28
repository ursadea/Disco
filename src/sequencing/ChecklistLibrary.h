#pragma once

#include "sequencing/ChecklistDefinition.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace disco {

class ChecklistLibrary {
public:
    // Loads Format-A checklist files from a directory.
    // Invalid files are skipped; returns true if at least one checklist loads.
    bool LoadDirectory(const std::string& dir);

    const ChecklistDefinition* Find(const std::string& id) const;
    std::vector<std::string> GetIds() const;

private:
    std::unordered_map<std::string, ChecklistDefinition> library_;
};

} // namespace disco
