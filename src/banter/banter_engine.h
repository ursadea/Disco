#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <chrono>
#include <random>

namespace disco {

// =============================================================================
//  BanterTrigger — event categories that may fire a banter line
// =============================================================================
enum class BanterTrigger {
    DirectControl,   // pilot executed a cockpit switch / direct command
    ChecklistStart,  // a checklist was started
    SequenceStart,   // an automation sequence was started
    WSOCommand,      // a WSO control command was issued
    UnknownCommand,  // ASR produced a transcript that didn't resolve to a known intent
};

// =============================================================================
//  BanterEngine — Mode 8 banter subsystem
//
//  Loads a per-aircraft JSON pool of one-liners keyed by BanterTrigger.
//  MaybeFire() returns a randomly selected line subject to:
//    • global cooldown   — minimum seconds between any two banter lines
//    • per-trigger cooldown — minimum seconds between two lines for the same trigger
//    • anti-repeat ring  — avoids repeating the last N lines for a trigger
//    • intensity gate    — lines with intensity_min > current intensity are skipped
//    • enabled flag      — returns "" if banter is globally disabled
//
//  Pool JSON format (data/banter/f4e_banter.json):
//  {
//    "aircraft": "F-4E",
//    "global_cooldown_sec":      30,
//    "per_trigger_cooldown_sec": 120,
//    "anti_repeat_count":        3,
//    "triggers": {
//      "direct_control":   [ {"text": "...", "intensity_min": 0}, ... ],
//      "checklist_start":  [ ... ],
//      "sequence_start":   [ ... ],
//      "wso_command":      [ ... ],
//      "unknown_command":  [ ... ]
//    }
//  }
// =============================================================================
class BanterEngine {
public:
    BanterEngine();

    // Load the banter pool from a JSON file.
    // Returns true on success; false leaves the engine in an empty (safe) state.
    bool Load(const std::string& poolPath);

    // ── Runtime controls ─────────────────────────────────────────────────────
    void SetEnabled(bool enabled)  { enabled_ = enabled; }
    bool IsEnabled()  const        { return enabled_; }

    // intensity: 0–100.  Lines with intensity_min > intensity are excluded.
    void SetIntensity(int intensity) { intensity_ = std::clamp(intensity, 0, 100); }
    int  GetIntensity() const        { return intensity_; }

    // ── Core API ─────────────────────────────────────────────────────────────
    // Try to select and return a banter line for the given trigger.
    // Returns "" if: not enabled, no pool loaded, pool empty for trigger,
    //   global or per-trigger cooldown not expired, all lines recently used.
    std::string MaybeFire(BanterTrigger trigger);

private:
    struct BanterEntry {
        std::string text;
        int         intensityMin = 0;
    };

    // Trigger enum → JSON key string
    static std::string TriggerKey(BanterTrigger t);

    // Pool storage
    std::unordered_map<int, std::vector<BanterEntry>> pool_;

    // Anti-repeat: ring buffer of the last N indices used per trigger
    std::unordered_map<int, std::vector<size_t>> recentIdx_;

    // Cooldown timestamps
    using Clock     = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    TimePoint                     globalLastFired_;
    std::unordered_map<int, TimePoint> triggerLastFired_;

    // Config (overridden by JSON)
    int globalCooldownSec_     = 30;
    int perTriggerCooldownSec_ = 120;
    int antiRepeatCount_       = 3;

    // Runtime state
    int  intensity_ = 50;
    bool enabled_   = true;
    bool loaded_    = false;

    std::mt19937 rng_;
};

} // namespace disco
