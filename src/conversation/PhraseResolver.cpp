#include "conversation/PhraseResolver.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <utility>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco {

// Static definition — shared across all PhraseResolver instances.
std::unordered_map<std::string, std::string> PhraseResolver::s_corrections_;

bool PhraseResolver::LoadFromFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "[PhraseResolver] Cannot open: " << path << "\n";
        return false;
    }

    std::vector<PhraseEntry> loaded;

    try {
        json j = json::parse(f);
        for (auto& entry : j.at("intents")) {
            PhraseEntry e;
            e.name         = entry.at("name").get<std::string>();
            std::string t  = entry.at("type").get<std::string>();

            if      (t == "DirectControl")  e.type = IntentType::DirectControl;
            else if (t == "RunSequence")    e.type = IntentType::RunSequence;
            else if (t == "AbortSequence")  e.type = IntentType::AbortSequence;
            else if (t == "PauseSequence")  e.type = IntentType::PauseSequence;
            else if (t == "ResumeSequence") e.type = IntentType::ResumeSequence;
            else if (t == "StartChecklist") e.type = IntentType::StartChecklist;
            else if (t == "AbortChecklist") e.type = IntentType::AbortChecklist;
            else if (t == "QueryState")     e.type = IntentType::QueryState;
            else if (t == "WSOControl")        e.type = IntentType::WSOControl;
            else if (t == "WSOTaskAutomation") e.type = IntentType::WSOTaskAutomation;
            else if (t == "Educational")       e.type = IntentType::Educational;
            else if (t == "Continue")          e.type = IntentType::Continue;
            else                               e.type = IntentType::Unknown;

            e.controlId    = entry.value("control",     "");
            e.controlValue = entry.value("value",        "");
            e.resourceId   = entry.value("resource_id", "");

            // For QueryState, resourceId holds the subject (e.g., "fuel", "speed")
            if (e.type == IntentType::QueryState && entry.contains("subject")) {
                e.resourceId = entry["subject"].get<std::string>();
            }

            if (entry.contains("response") && !entry["response"].is_null()) {
                e.responseText = entry["response"].get<std::string>();
            }

            // Parse safety_level (C-1/C-2 confirmation flow)
            if (entry.contains("safety_level") && !entry["safety_level"].is_null()) {
                std::string sl = entry["safety_level"].get<std::string>();
                if (sl == "confirm") {
                    e.safety_level = PhraseEntry::SafetyLevel::CONFIRM;
                } else if (sl == "block_in_flight") {
                    e.safety_level = PhraseEntry::SafetyLevel::BLOCK_IN_FLIGHT;
                }
            }

            for (auto& p : entry.at("phrases")) {
                e.phrases.push_back(Normalize(p.get<std::string>()));
            }

            loaded.push_back(std::move(e));
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "[PhraseResolver] Parse error in " << path
                  << ": " << ex.what() << "\n";
        return false;
    }

    std::lock_guard<std::mutex> lk(mutex_);
    // Append rather than replace so multiple LoadFromFile calls accumulate
    // entries (e.g. f4e_intents.json + f4e_queries.json).  Callers that want a
    // clean reload must call Clear() before the first LoadFromFile call.
    entries_.insert(entries_.end(),
                    std::make_move_iterator(loaded.begin()),
                    std::make_move_iterator(loaded.end()));
    std::cout << "[PhraseResolver] Loaded " << loaded.size()
              << " intents from " << path
              << " (total: " << entries_.size() << ")\n";
    return true;
}

void PhraseResolver::Clear() {
    std::lock_guard<std::mutex> lk(mutex_);
    entries_.clear();
}

bool PhraseResolver::LoadCorrections(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "[PhraseResolver] ASR corrections file not found: " << path
                  << " (corrections disabled)\n";
        return false;
    }

    std::unordered_map<std::string, std::string> loaded;
    try {
        json j = json::parse(f);
        for (auto& [wrong, right] : j.items()) {
            // Both key and value go through the same Normalize() pass so they
            // are in the same token space as live transcript words.
            std::string normWrong = Normalize(wrong);
            std::string normRight = Normalize(right.get<std::string>());
            if (!normWrong.empty() && !normRight.empty())
                loaded[normWrong] = normRight;
        }
    }
    catch (const std::exception& ex) {
        std::cerr << "[PhraseResolver] Parse error in " << path
                  << ": " << ex.what() << "\n";
        return false;
    }

    s_corrections_ = std::move(loaded);
    std::cout << "[PhraseResolver] Loaded " << s_corrections_.size()
              << " ASR corrections from " << path << "\n";
    return true;
}

IntentResult PhraseResolver::Resolve(const std::string& text) const {
    std::string normalized = Normalize(text);

    IntentResult best;
    best.score = 0.0f;

    std::lock_guard<std::mutex> lk(mutex_);

    if (entries_.empty()) {
        std::cerr << "[PhraseResolver] Resolve called but no intents are loaded."
                     " Did LoadFromFile succeed?\n";
        return best;
    }

    for (const auto& entry : entries_) {
        for (const auto& phrase : entry.phrases) {
            float score = MatchScore(normalized, phrase);
            if (score > best.score) {
                best.score        = score;
                best.intentName   = entry.name;
                best.type         = entry.type;
                best.controlId    = entry.controlId;
                best.controlValue = entry.controlValue;
                best.resourceId   = entry.resourceId;
                best.responseText = entry.responseText;
                // C-1/C-2: pass through safety level
                switch (entry.safety_level) {
                    case PhraseEntry::SafetyLevel::CONFIRM:
                        best.safety_level = IntentResult::SafetyLevel::CONFIRM;
                        break;
                    case PhraseEntry::SafetyLevel::BLOCK_IN_FLIGHT:
                        best.safety_level = IntentResult::SafetyLevel::BLOCK_IN_FLIGHT;
                        break;
                    default:
                        best.safety_level = IntentResult::SafetyLevel::NONE;
                }
            }
        }
    }

    // Require a minimum match quality to fire
    if (best.score < 0.6f) {
        std::cerr << "[PhraseResolver] No match for \"" << normalized
                  << "\" (best score=" << best.score
                  << " intent=" << best.intentName << ")\n";
        best.type = IntentType::Unknown;
    }

    return best;
}

std::vector<IntentResult> PhraseResolver::ResolveTopN(const std::string& text, int n) const {
    const std::string normalized = Normalize(text);
    std::vector<IntentResult> candidates;

    std::lock_guard<std::mutex> lk(mutex_);
    for (const auto& entry : entries_) {
        float bestEntryScore = 0.0f;
        for (const auto& phrase : entry.phrases) {
            float s = MatchScore(normalized, phrase);
            bestEntryScore = std::max(bestEntryScore, s);
        }
        if (bestEntryScore > 0.0f) {
            IntentResult r;
            r.score        = bestEntryScore;
            r.intentName   = entry.name;
            r.type         = entry.type;
            r.controlId    = entry.controlId;
            r.controlValue = entry.controlValue;
            r.resourceId   = entry.resourceId;
            r.responseText = entry.responseText;
            candidates.push_back(r);
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const IntentResult& a, const IntentResult& b) {
                  return a.score > b.score;
              });

    if (static_cast<int>(candidates.size()) > n) {
        candidates.resize(static_cast<size_t>(n));
    }
    return candidates;
}

// ─────────────────────────────────────────────────────────────────────────────

std::string PhraseResolver::Normalize(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool lastWasSpace = false;

    for (char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            out += static_cast<char>(
                std::tolower(static_cast<unsigned char>(c)));
            lastWasSpace = false;
        } else if (!lastWasSpace && !out.empty()) {
            out += ' ';
            lastWasSpace = true;
        }
    }

    // Trim trailing space
    while (!out.empty() && out.back() == ' ') out.pop_back();

    return Canonicalize(out);
}

// ─────────────────────────────────────────────────────────────────────────────
// Canonicalize: applied after Normalize() so both stored phrases and live
// transcripts are reduced to the same canonical form before Jaccard scoring.
//
// Transforms (in order):
//   1. Multi-word number expressions → digit string  ("sixty five" → "65")
//   2. Single number words → digits  ("seven" → "7")
//   3. Consecutive single-letter tokens merged  ("a g m" → "agm")
//   4. Known split compounds fused  ("take off" → "takeoff", …)
//   5. ASR word corrections  ("foresight" → "boresight", "fuse" → "fuze", …)
// ─────────────────────────────────────────────────────────────────────────────
std::string PhraseResolver::Canonicalize(const std::string& normalized) {
    // Pad with spaces so every token is surrounded by spaces; simplifies
    // boundary-safe substring replacements.
    std::string s = " " + normalized + " ";

    // Helper: replace all non-overlapping occurrences of `from` with `to`.
    auto replaceAll = [](std::string& str,
                         const std::string& from,
                         const std::string& to) {
        if (from.empty()) return;
        size_t pos = 0;
        while ((pos = str.find(from, pos)) != std::string::npos) {
            str.replace(pos, from.size(), to);
            pos += to.size();
        }
    };

    // ── 1. Multi-word number expressions (process before single-word entries) ──
    static const std::pair<const char*, const char*> kMultiNumbers[] = {
        {" sixty five ",  " 65 "},
        {" sixty four ",  " 64 "},
        {" sixty three ", " 63 "},
        {" sixty two ",   " 62 "},
        {" sixty one ",   " 61 "},
        {" sixty ",       " 60 "},
        {" fifty five ",  " 55 "},
        {" fifty four ",  " 54 "},
        {" fifty three ", " 53 "},
        {" fifty two ",   " 52 "},
        {" fifty one ",   " 51 "},
        {" fifty ",       " 50 "},
        {" forty five ",  " 45 "},
        {" forty four ",  " 44 "},
        {" forty three ", " 43 "},
        {" forty two ",   " 42 "},
        {" forty one ",   " 41 "},
        {" forty ",       " 40 "},
        {" thirty five ", " 35 "},
        {" thirty four ", " 34 "},
        {" thirty three "," 33 "},
        {" thirty two ",  " 32 "},
        {" thirty one ",  " 31 "},
        {" thirty ",      " 30 "},
        {" twenty five ", " 25 "},
        {" twenty four ", " 24 "},
        {" twenty three "," 23 "},
        {" twenty two ",  " 22 "},
        {" twenty one ",  " 21 "},
        {" twenty ",      " 20 "},
        {" nineteen ",    " 19 "},
        {" eighteen ",    " 18 "},
        {" seventeen ",   " 17 "},
        {" sixteen ",     " 16 "},
        {" fifteen ",     " 15 "},
        {" fourteen ",    " 14 "},
        {" thirteen ",    " 13 "},
        {" twelve ",      " 12 "},
        {" eleven ",      " 11 "},
    };
    for (auto& [from, to] : kMultiNumbers)
        replaceAll(s, from, to);

    // ── 2. Single number words → digits ──────────────────────────────────────
    static const std::pair<const char*, const char*> kSingleNumbers[] = {
        {" zero ",  " 0 "}, {" one ",   " 1 "}, {" two ",   " 2 "},
        {" three ", " 3 "}, {" four ",  " 4 "}, {" five ",  " 5 "},
        {" six ",   " 6 "}, {" seven ", " 7 "}, {" eight ", " 8 "},
        {" nine ",  " 9 "}, {" ten ",   " 10 "},
    };
    for (auto& [from, to] : kSingleNumbers)
        replaceAll(s, from, to);

    // ── 3. Merge consecutive single-letter alphabetic tokens ("a g m" → "agm") ─
    // Rebuild the string word-by-word, accumulating single-char runs.
    {
        std::string result;
        result.reserve(s.size());
        std::istringstream iss(s);
        std::string word;
        std::string accum;

        auto flushAccum = [&]() {
            if (!accum.empty()) {
                result += accum;
                accum.clear();
                result += ' ';
            }
        };

        while (iss >> word) {
            if (word.size() == 1 && std::isalpha(static_cast<unsigned char>(word[0]))) {
                accum += word[0];
            } else {
                flushAccum();
                result += word + ' ';
            }
        }
        flushAccum();

        // Trim trailing space
        while (!result.empty() && result.back() == ' ') result.pop_back();

        s = " " + result + " ";   // Re-pad for compound step
    }

    // ── 4. Fuse known split compounds ────────────────────────────────────────
    static const std::pair<const char*, const char*> kCompounds[] = {
        {" take off ",    " takeoff "   },
        {" shut down ",   " shutdown "  },
        {" inter lock ",  " interlock " },
        {" bull pup ",    " bullpup "   },
        {" side winder ", " sidewinder "},
        {" air craft ",   " aircraft "  },
        {" check list ",  " checklist " },
        {" land ing ",    " landing "   },
        {" after burn ",  " afterburn " },
        {" bore sight ",  " boresight " },  // ASR often splits this compound
        {" tail hook ",   " tailhook "  },
    };
    for (auto& [from, to] : kCompounds)
        replaceAll(s, from, to);

    // ── 5. ASR word-level corrections ────────────────────────────────────────
    // Substitute known ASR misrecognitions (e.g. "foresight" → "boresight",
    // "fuse" → "fuze") loaded from data/config/asr_corrections.json.
    // Operates token-by-token so a mis-recognized word is corrected before
    // Jaccard scoring, without disturbing surrounding words.
    if (!s_corrections_.empty()) {
        std::string corrected;
        corrected.reserve(s.size());
        std::istringstream iss(s);
        std::string word;
        while (iss >> word) {
            auto it = s_corrections_.find(word);
            corrected += (it != s_corrections_.end() ? it->second : word);
            corrected += ' ';
        }
        while (!corrected.empty() && corrected.back() == ' ') corrected.pop_back();
        s = " " + corrected + " ";
    }

    // Strip the padding spaces added at steps above
    if (s.size() >= 2 && s.front() == ' ' && s.back() == ' ')
        s = s.substr(1, s.size() - 2);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

float PhraseResolver::MatchScore(const std::string& input,
                                  const std::string& phrase) {
    if (input == phrase)                              return 1.0f;
    if (input.find(phrase) != std::string::npos)     return 0.95f;
    if (phrase.find(input) != std::string::npos)     return 0.90f;

    // Word-level Jaccard similarity
    auto split = [](const std::string& s) {
        std::vector<std::string> words;
        std::istringstream iss(s);
        std::string w;
        while (iss >> w) words.push_back(w);
        return words;
    };

    auto inputWords  = split(input);
    auto phraseWords = split(phrase);
    if (inputWords.empty() || phraseWords.empty()) return 0.0f;

    // Build a frequency map for input words so that duplicate words in a
    // phrase (e.g. "air to air") cannot each independently match a single
    // occurrence of the word in the input — multiset Jaccard intersection.
    std::unordered_map<std::string, int> inputFreq;
    for (const auto& w : inputWords) ++inputFreq[w];

    int matches = 0;
    std::unordered_map<std::string, int> usedFreq;
    for (const auto& pw : phraseWords) {
        auto it = inputFreq.find(pw);
        if (it != inputFreq.end() && ++usedFreq[pw] <= it->second) {
            ++matches;
        }
    }

    int total = static_cast<int>(
        inputWords.size() + phraseWords.size() - matches);
    if (total <= 0) return 0.0f;

    return static_cast<float>(matches) / static_cast<float>(total);
}

} // namespace disco
