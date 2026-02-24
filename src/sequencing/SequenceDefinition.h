#pragma once
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

namespace disco {

struct SequenceCondition {
    uint16_t    address  = 0;
    uint16_t    mask     = 0xFFFF;
    uint16_t    expected = 0;
    std::string onFail   = "skip";  // "skip" | "abort" | "retry"
};

struct SequenceStep {
    std::string  id;
    std::string  description;
    std::string  controlId;    // DCS-BIOS control identifier
    std::string  value;        // value to write
    int          preDelayMs  = 0;
    int          postDelayMs = 200;
    std::string  speak;        // optional TTS line; empty = silent
    std::optional<SequenceCondition> condition;
};

struct SequenceDefinition {
    std::string               id;
    std::string               name;
    std::string               aircraft;
    std::vector<SequenceStep> steps;

    // Loads from a JSON file.  Returns false on missing file or parse error.
    static bool LoadFromFile(const std::string& path, SequenceDefinition& out);
};

} // namespace disco
