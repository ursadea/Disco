#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>

namespace LeanJVE {

class PhonemeMapLoader {
public:
    /**
     * Load phoneme_id_map from model's .onnx.json config file.
     * Handles UTF-8 correctly. Reads the file the model itself was built with.
     */
    static bool LoadFromModelConfig(
        const std::string& configPath,
        std::unordered_map<std::string, int64_t>& outMap,
        int64_t& outBosId,
        int64_t& outEosId,
        int64_t& outPadId
    );
};

} // namespace LeanJVE
