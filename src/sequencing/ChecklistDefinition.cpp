#include "sequencing/ChecklistDefinition.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco {

bool ChecklistDefinition::LoadFromFile(const std::string& path, ChecklistDefinition& out) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "[ChecklistDefinition] Cannot open: " << path << "\n";
        return false;
    }

    try {
        json j = json::parse(f);

        out.id       = j.at("id").get<std::string>();
        out.name     = j.at("name").get<std::string>();
        out.aircraft = j.value("aircraft", "");
        out.preamble = j.value("preamble", "");
        out.items.clear();

        for (auto& it : j.at("items")) {
            ChecklistItem item;
            item.id        = it.value("id", "");
            item.challenge = it.at("challenge").get<std::string>();
            item.response  = it.at("response").get<std::string>();
            out.items.push_back(std::move(item));
        }
    }
    catch (const std::exception& e) {
        std::cerr << "[ChecklistDefinition] Parse error in " << path
                  << ": " << e.what() << "\n";
        return false;
    }

    return true;
}

} // namespace disco
