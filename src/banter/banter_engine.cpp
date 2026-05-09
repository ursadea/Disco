#include "banter/banter_engine.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <algorithm>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────
//  Trigger ↔ JSON key mapping
// ─────────────────────────────────────────────────────────────────────────────
std::string BanterEngine::TriggerKey(BanterTrigger t) {
    switch (t) {
    case BanterTrigger::DirectControl:  return "direct_control";
    case BanterTrigger::ChecklistStart: return "checklist_start";
    case BanterTrigger::SequenceStart:  return "sequence_start";
    case BanterTrigger::WSOCommand:     return "wso_command";
    case BanterTrigger::UnknownCommand: return "unknown_command";
    default:                            return "";
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Constructor
// ─────────────────────────────────────────────────────────────────────────────
BanterEngine::BanterEngine()
    : globalLastFired_(Clock::now() - std::chrono::hours(24))   // cold start — no cooldown
    , rng_(std::random_device{}())
{}

// ─────────────────────────────────────────────────────────────────────────────
//  Load pool from JSON
// ─────────────────────────────────────────────────────────────────────────────
bool BanterEngine::Load(const std::string& poolPath) {
    std::ifstream f(poolPath);
    if (!f.is_open()) {
        std::cerr << "[BanterEngine] Pool file not found: " << poolPath << "\n";
        return false;
    }

    nlohmann::json j;
    try {
        f >> j;
    } catch (const std::exception& e) {
        std::cerr << "[BanterEngine] JSON parse error in " << poolPath
                  << ": " << e.what() << "\n";
        return false;
    }

    // Read cooldown / anti-repeat config (optional overrides)
    globalCooldownSec_     = j.value("global_cooldown_sec",      globalCooldownSec_);
    perTriggerCooldownSec_ = j.value("per_trigger_cooldown_sec", perTriggerCooldownSec_);
    antiRepeatCount_       = j.value("anti_repeat_count",        antiRepeatCount_);

    // Parse trigger pools
    pool_.clear();
    recentIdx_.clear();

    const BanterTrigger allTriggers[] = {
        BanterTrigger::DirectControl,
        BanterTrigger::ChecklistStart,
        BanterTrigger::SequenceStart,
        BanterTrigger::WSOCommand,
        BanterTrigger::UnknownCommand,
    };

    const auto& triggers = j.value("triggers", nlohmann::json::object());
    for (auto t : allTriggers) {
        const std::string key = TriggerKey(t);
        if (!triggers.contains(key)) continue;

        std::vector<BanterEntry> entries;
        for (const auto& item : triggers[key]) {
            BanterEntry e;
            e.text         = item.value("text", "");
            e.intensityMin = item.value("intensity_min", 0);
            if (!e.text.empty()) entries.push_back(std::move(e));
        }
        if (!entries.empty()) {
            pool_[static_cast<int>(t)] = std::move(entries);
        }
    }

    loaded_ = !pool_.empty();
    std::cout << "[BanterEngine] Loaded " << pool_.size()
              << " trigger categories from: " << poolPath << "\n";
    return loaded_;
}

// ─────────────────────────────────────────────────────────────────────────────
//  MaybeFire — main entry point
// ─────────────────────────────────────────────────────────────────────────────
std::string BanterEngine::MaybeFire(BanterTrigger trigger) {
    if (!enabled_ || !loaded_) return "";

    const int key = static_cast<int>(trigger);

    // Pool must exist for this trigger
    auto poolIt = pool_.find(key);
    if (poolIt == pool_.end() || poolIt->second.empty()) return "";

    // Global cooldown check
    auto now = Clock::now();
    auto globalElapsed = std::chrono::duration_cast<std::chrono::seconds>(
        now - globalLastFired_).count();
    if (globalElapsed < globalCooldownSec_) return "";

    // Per-trigger cooldown check
    auto trigIt = triggerLastFired_.find(key);
    if (trigIt != triggerLastFired_.end()) {
        auto trigElapsed = std::chrono::duration_cast<std::chrono::seconds>(
            now - trigIt->second).count();
        if (trigElapsed < perTriggerCooldownSec_) return "";
    }

    // Build candidate list: entries that pass the intensity gate and
    // are not in the recent-use ring for this trigger
    const auto& recent = recentIdx_[key];
    const auto& entries = poolIt->second;

    std::vector<size_t> candidates;
    candidates.reserve(entries.size());
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].intensityMin > intensity_) continue;
        bool isRecent = (std::find(recent.begin(), recent.end(), i) != recent.end());
        if (!isRecent) candidates.push_back(i);
    }

    // If anti-repeat filtered everything out, relax the constraint and try again
    if (candidates.empty()) {
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].intensityMin <= intensity_) candidates.push_back(i);
        }
    }
    if (candidates.empty()) return "";

    // Pick a random candidate
    std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
    size_t chosen = candidates[dist(rng_)];

    // Update anti-repeat ring
    auto& ring = recentIdx_[key];
    ring.push_back(chosen);
    if (static_cast<int>(ring.size()) > antiRepeatCount_) ring.erase(ring.begin());

    // Update cooldown timestamps
    globalLastFired_      = now;
    triggerLastFired_[key] = now;

    return entries[chosen].text;
}

} // namespace disco
