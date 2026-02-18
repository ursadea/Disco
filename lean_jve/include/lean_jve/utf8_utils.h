#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

namespace LeanJVE {

// Convert UTF-8 string to sequence of Unicode codepoints
std::u32string UTF8ToU32(const std::string& utf8);

// Convert Unicode codepoints back to UTF-8
std::string U32ToUTF8(const std::u32string& u32);

// Match phoneme tokens using Unicode-aware longest-match
// map: keys are u32string phoneme tokens, values are model IDs
std::vector<int64_t> MatchPhonemes(
    const std::u32string& input,
    const std::unordered_map<std::u32string, int64_t>& map,
    int maxTokenLen = 4
);

} // namespace LeanJVE
