#include "sequencing/SequenceDefinition.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco {

bool SequenceDefinition::LoadFromFile(const std::string& path, SequenceDefinition& out) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "[SequenceDefinition] Cannot open: " << path << "\n";
        return false;
    }

    try {
        json j = json::parse(f);

        out.id       = j.at("id").get<std::string>();
        out.name     = j.at("name").get<std::string>();
        out.aircraft = j.value("aircraft", "");
        out.steps.clear();

        for (auto& s : j.at("steps")) {
            SequenceStep step;
            step.id          = s.at("id").get<std::string>();
            step.description = s.value("description", "");
            step.controlId   = s.at("control").get<std::string>();
            step.value       = s.at("value").get<std::string>();
            step.preDelayMs  = s.value("pre_delay_ms", 0);
            step.postDelayMs = s.value("post_delay_ms", 200);

            // "speak": null and "speak": "" both mean silent
            if (s.contains("speak") && !s["speak"].is_null()) {
                step.speak = s["speak"].get<std::string>();
            }

            if (s.contains("condition") && !s["condition"].is_null()) {
                SequenceCondition cond;
                std::string addrStr = s["condition"].value("address", "0");
                cond.address  = static_cast<uint16_t>(std::stoul(addrStr, nullptr, 16));
                std::string maskStr = s["condition"].value("mask", "0xFFFF");
                cond.mask     = static_cast<uint16_t>(std::stoul(maskStr, nullptr, 16));
                std::string expStr  = s["condition"].value("expected", "0");
                cond.expected = static_cast<uint16_t>(std::stoul(expStr, nullptr, 16));
                cond.onFail   = s["condition"].value("on_fail", "skip");
                step.condition = cond;
            }

            out.steps.push_back(std::move(step));
        }
    }
    catch (const std::exception& e) {
        std::cerr << "[SequenceDefinition] Parse error in " << path
                  << ": " << e.what() << "\n";
        return false;
    }

    return true;
}

} // namespace disco
