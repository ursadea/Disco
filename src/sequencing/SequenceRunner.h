#pragma once
#include "sequencing/SequenceDefinition.h"
#include "ui/ui_event_queue.h"
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <string>

namespace disco {

// Forward-declarations keep DCS/audio headers out of this header
// DiscoExportInterface is defined in Phase 3 (src/dcs/DiscoExportInterface.h)
class DiscoExportInterface;
class DiscoCommandTable;
class VoiceManager;

// =============================================================================
//  SequenceRunner
//
//  Executes an ordered list of timed DCS-BIOS control writes on a background
//  thread.  Each step can have pre/post delays, optional TTS speech, and an
//  optional live-state condition guard.
//
//  Thread-safety: Start/Pause/Resume/Abort are safe to call from any thread.
// =============================================================================
class SequenceRunner {
public:
    enum class State { Idle, Running, Paused, Completed, Aborted };

    // dcs / voice / commandTable may be nullptr (steps requiring them are silently skipped).
    SequenceRunner(VoiceManager* voice, UIEventQueue& queue, 
                   DiscoExportInterface* dcs = nullptr,
                   DiscoCommandTable* commandTable = nullptr);
    ~SequenceRunner();

    // Non-copyable, non-movable
    SequenceRunner(const SequenceRunner&)            = delete;
    SequenceRunner& operator=(const SequenceRunner&) = delete;

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    /// Start a sequence.  Returns false if one is already in progress.
    bool Start(const SequenceDefinition& def);

    void Pause();
    void Resume();
    void Abort();

    // ── State queries ─────────────────────────────────────────────────────────

    State       GetState()              const { return state_.load(); }
    int         GetCurrentStepIndex()   const { return stepIndex_.load(); }
    std::string GetCurrentStepDescription() const;

    // ── Optional per-step callback ────────────────────────────────────────────

    void SetStepCallback(std::function<void(int stepIdx, const std::string& desc)> cb);

private:
    void RunThread();
    bool ExecuteStep(const SequenceStep& step);
    void PushUIUpdate();

    DiscoExportInterface* dcs_;       // Phase 5: wired for click commands
    DiscoCommandTable*    commandTable_;  // Command table for action lookup
    VoiceManager*         voice_;
    UIEventQueue&         uiQueue_;

    SequenceDefinition current_;
    std::atomic<int>   stepIndex_{ 0 };
    std::atomic<State> state_{ State::Idle };

    std::thread             thread_;
    std::mutex              pauseMutex_;
    std::condition_variable pauseCV_;
    std::atomic<bool>       abortFlag_{ false };

    std::function<void(int, const std::string&)> stepCb_;
};

} // namespace disco
