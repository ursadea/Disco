#include "sequencing/ChecklistLibrary.h"

#include <filesystem>
#include <iostream>

namespace disco {

bool ChecklistLibrary::LoadDirectory(const std::string& dir) {
    library_.clear();

    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
        std::cerr << "[ChecklistLibrary] Directory not found: " << dir << "\n";
        return false;
    }

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".json") continue;

        ChecklistDefinition def;
        const auto path = entry.path().string();
        if (!ChecklistDefinition::LoadFromFile(path, def)) {
            std::cerr << "[ChecklistLibrary] Skipping invalid checklist file: " << path << "\n";
            continue;
        }

        if (def.id.empty()) {
            std::cerr << "[ChecklistLibrary] Skipping checklist with empty id: " << path << "\n";
            continue;
        }

        library_[def.id] = std::move(def);
    }

    std::cout << "[ChecklistLibrary] Loaded " << library_.size() << " checklists from " << dir << "\n";
    return !library_.empty();
}

const ChecklistDefinition* ChecklistLibrary::Find(const std::string& id) const {
    auto it = library_.find(id);
    return it == library_.end() ? nullptr : &it->second;
}

std::vector<std::string> ChecklistLibrary::GetIds() const {
    std::vector<std::string> ids;
    ids.reserve(library_.size());
    for (const auto& [id, _] : library_) {
        (void) _;
        ids.push_back(id);
    }
    return ids;
}

} // namespace disco
