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
        // Accept both "name" (current schema) and "display_name" (legacy schema)
        if (j.contains("name") && !j["name"].is_null()) {
            out.name = j["name"].get<std::string>();
        } else {
            out.name = j.value("display_name", "");
        }
        out.aircraft = j.value("aircraft", "");
        out.steps.clear();

        int autoIndex = 0;
        for (auto& s : j.at("steps")) {
            SequenceStep step;

            // ── Current schema ────────────────────────────────────────────────
            // { "id": "...", "control": "...", "value": "...",
            //   "pre_delay_ms": N, "post_delay_ms": N, "speak": "..." }
            //
            // ── Legacy schema ─────────────────────────────────────────────────
            // { "type": "bios"|"tts", "id": "...", "value": N,
            //   "text": "...", "delay_after_ms": N }

            const bool isLegacy = s.contains("type");

            if (isLegacy) {
                const std::string type = s.value("type", "");

                // Legacy steps have no per-step "id" on tts steps — synthesise one
                step.id          = s.value("id", "step_" + std::to_string(autoIndex));
                step.description = s.value("description", type);

                if (type == "bios") {
                    step.controlId = s.value("id", "");
                    // "value" may be int or string in legacy files
                    if (s.contains("value")) {
                        if (s["value"].is_string()) {
                            step.value = s["value"].get<std::string>();
                        } else {
                            step.value = std::to_string(s["value"].get<int>());
                        }
                    }
                } else if (type == "tts") {
                    step.speak = s.value("text", "");
                }

                step.preDelayMs  = 0;
                step.postDelayMs = s.value("delay_after_ms", 0);

            } else {
                // Current schema — use at() for required fields, value() for optional
                step.id          = s.value("id", "step_" + std::to_string(autoIndex));
                step.description = s.value("description", "");
                step.controlId   = s.value("control", "");
                // "value" is always a string in the current schema, but guard anyway
                if (s.contains("value")) {
                    if (s["value"].is_string()) {
                        step.value = s["value"].get<std::string>();
                    } else {
                        step.value = std::to_string(s["value"].get<int>());
                    }
                }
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
            }

            ++autoIndex;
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
