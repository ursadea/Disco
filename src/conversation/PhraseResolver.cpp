#include "conversation/PhraseResolver.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace disco {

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
    return out;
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
