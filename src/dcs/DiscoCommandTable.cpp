#include "dcs/DiscoCommandTable.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <iostream>

namespace disco {

bool DiscoCommandTable::LoadFromFile(const std::string& jsonPath) {
    m_loaded = false;
    m_actions.clear();

    std::ifstream f(jsonPath);
    if (!f.is_open()) {
        std::cerr << "[DiscoCommandTable] Cannot open: " << jsonPath << "\n";
        return false;
    }

    auto j = nlohmann::json::parse(f, nullptr, /*exceptions=*/false);
    if (!j.is_object() || !j.contains("actions")) {
        std::cerr << "[DiscoCommandTable] Invalid JSON structure in: " << jsonPath << "\n";
        return false;
    }

    m_aircraft = j.value("aircraft", std::string{});

    for (auto& [actionName, clickArray] : j["actions"].items()) {
        if (!clickArray.is_array()) continue;

        CockpitAction action;
        for (auto& clickObj : clickArray) {
            CockpitClick click;
            click.deviceId    = clickObj.value("deviceId",    0);
            click.cmdId       = clickObj.value("cmdId",       0);
            click.value       = clickObj.value("value",       0.0f);
            click.description = clickObj.value("description", std::string{});
            action.push_back(std::move(click));
        }
        m_actions[actionName] = std::move(action);
    }

    m_loaded = true;
    std::cout << "[DiscoCommandTable] Loaded " << m_actions.size()
              << " actions for " << m_aircraft << " from " << jsonPath << "\n";
    return true;
}

std::optional<CockpitAction> DiscoCommandTable::FindAction(
    const std::string& actionName) const {

    auto it = m_actions.find(actionName);
    if (it == m_actions.end()) return std::nullopt;
    return it->second;
}

std::vector<std::string> DiscoCommandTable::GetAllActionNames() const {
    std::vector<std::string> names;
    names.reserve(m_actions.size());
    for (auto& [name, _] : m_actions)
        names.push_back(name);
    return names;
}

} // namespace disco
