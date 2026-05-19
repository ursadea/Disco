#pragma once
#include "conversation/IntentResult.h"
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace disco {

struct PhraseEntry {
    std::string              name;
    IntentType               type;
    std::string              controlId;
    std::string              controlValue;
    std::string              resourceId;
    std::string              responseText;
    std::vector<std::string> phrases;  // pre-normalized phrase table

    enum class SafetyLevel { NONE, CONFIRM, BLOCK_IN_FLIGHT };
    SafetyLevel safety_level = SafetyLevel::NONE;
};

// =============================================================================
//  PhraseResolver
//
//  Loads a JSON phrase table (data/intents/*.json) and resolves a normalized
//  transcript to the best-matching IntentResult using word-level Jaccard
//  similarity with exact/substring bonuses.
//
//  Thread-safe: Resolve() and LoadFromFile()/Clear() are protected by mutex.
// =============================================================================
class PhraseResolver {
public:
    // Load intent phrase definitions from a JSON file.
    // Returns false on missing file or parse error.
    bool LoadFromFile(const std::string& path);

    // Load ASR word-substitution corrections from a JSON file.
    // The file should be a flat object mapping misheard words to correct words,
    // e.g. { "foresight": "boresight", "fuse": "fuze" }.
    // Clears any previously loaded corrections before loading the new file.
    // Non-fatal if missing — corrections simply won't be applied.
    static bool LoadCorrections(const std::string& path);

    // Clear all loaded entries.
    void Clear();

    // Resolve a raw transcript to the best matching intent.
    // Returns IntentType::Unknown if no phrase scores >= 0.6.
    IntentResult Resolve(const std::string& text) const;

    // Return the top-N candidates sorted by descending score (no minimum gate).
    // Useful for disambiguation when confidence is moderate.
    std::vector<IntentResult> ResolveTopN(const std::string& text, int n) const;

private:
    // Lowercase + strip non-alphanumeric + collapse spaces.
    static std::string Normalize(const std::string& text);

    // Canonicalize a normalized string:
    //   - number words → digits  ("seven" → "7", "sixty five" → "65", …)
    //   - consecutive single-letter tokens merged  ("a g m" → "agm")
    //   - known split compounds fused  ("take off" → "takeoff", …)
    //   - ASR word corrections applied  ("foresight" → "boresight", …)
    // Applied after Normalize() so both stored phrases and live transcripts
    // go through the same transform before scoring.
    static std::string Canonicalize(const std::string& normalized);

    // Word-level Jaccard similarity with exact/substring bonuses.
    static float MatchScore(const std::string& input, const std::string& phrase);

    mutable std::mutex       mutex_;
    std::vector<PhraseEntry> entries_;

    // Shared ASR corrections map, populated by LoadCorrections().
    // Applied in Canonicalize() as a word-level substitution pass.
    static std::unordered_map<std::string, std::string> s_corrections_;
};

} // namespace disco
