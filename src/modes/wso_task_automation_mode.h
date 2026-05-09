#pragma once

#include "modes/mode_handler.h"
#include <string>

// Forward declarations — avoid pulling sequencing headers into callers
namespace disco {
class SequenceRunner;
} // namespace disco

namespace disco {

// =============================================================================
//  WSOTaskAutomationMode — Mode 6: WSO/RIO task automation
//
//  Orchestrates multi-step WSO/RIO task sequences (radar setup, fence in/out,
//  ECM activation, etc.) by delegating to the shared SequenceRunner.
//
//  Design decisions:
//    - Shares the application-wide SequenceRunner with Mode 2.  Only one
//      sequence runs at a time; starting a Mode 6 task while a Mode 2 sequence
//      is running (or vice versa) is refused until the current sequence ends.
//    - Sequences live in data/sequences/ with a "wso_" filename prefix to
//      distinguish WSO tasks from pilot-side sequences.
//    - The class has no internal execution state — SequenceRunner owns it.
//    - null SequenceRunner is safe: Execute() returns false and logs a warning.
// =============================================================================
class WSOTaskAutomationMode : public ModeHandler {
public:
    // seq:     application-wide SequenceRunner (may be nullptr — safe)
    // dataDir: absolute path to data/ directory (e.g. exe_dir/data)
    WSOTaskAutomationMode(SequenceRunner* seq, std::string dataDir);
    ~WSOTaskAutomationMode() override = default;

    std::string GetModeName() const override { return "wso_task_automation"; }

    // ModeHandler interface
    bool        HandleIntent(const Intent& intent)        override;
    std::string GenerateResponse(const Intent& intent)    override;
    bool        CanHandle(const Intent& intent)     const override;
    void        OnEnter()                                 override;
    void        OnExit()                                  override;

    // Execute a WSO task by resource ID (JSON file stem, e.g. "wso_radar_a2a_setup").
    // Loads data/sequences/{resourceId}.json and starts the SequenceRunner.
    // Returns false if the file is missing, the sequence runner is null/busy, or
    // the sequence definition is invalid.
    bool Execute(const std::string& resourceId);

    // Convenience wrappers — delegate to SequenceRunner if one is wired.
    // Safe to call when seq_ is null (returns false/no-op).
    bool Abort();
    bool Pause();
    bool Resume();

    // Sequence runner state passthrough
    bool IsRunning() const;

private:
    SequenceRunner* seq_;
    std::string     dataDir_;
};

} // namespace disco
