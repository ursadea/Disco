#pragma once
#include "sequencing/ChecklistDefinition.h"
#include "ui/ui_event_queue.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace disco {

// Forward-declaration keeps audio headers out of this header
class VoiceManager;

// =============================================================================
//  ChecklistManager
//
//  Runs an interactive challenge-response checklist:
//    1. Speaks each challenge item.
//    2. Waits for a verbal acknowledgment via HandleInput().
//    3. Advances to the next item, or completes / aborts.
//
//  Thread-safety: all public methods are safe to call from any thread.
// =============================================================================
class ChecklistManager {
public:
    enum class State { Idle, WaitingResponse, Completed, Aborted };

    // voice may be nullptr (speech calls are silently skipped).
    ChecklistManager(VoiceManager* voice, UIEventQueue& queue);
    ~ChecklistManager();

    // Non-copyable, non-movable
    ChecklistManager(const ChecklistManager&)            = delete;
    ChecklistManager& operator=(const ChecklistManager&) = delete;

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    /// Start a checklist.  Returns false if one is already in progress.
    bool Start(const ChecklistDefinition& def);

    void Abort();

    // ── Input routing ─────────────────────────────────────────────────────────

    /// Called by ConversationManager with every incoming transcript.
    /// Returns true if the input was consumed and should not be routed further.
    bool HandleInput(const std::string& text);

    // ── State queries ─────────────────────────────────────────────────────────

    State GetState()            const { return state_.load(); }
    int   GetCurrentItemIndex() const { return itemIndex_.load(); }

private:
    void Speak(const std::string& text);  // null-safe voice call
    void ReadCurrentItem();
    void AdvanceOrComplete();
    void PushUIUpdate();

    // Returns true if `input` counts as acknowledging `expected`
    bool MatchesAcknowledgment(const std::string& input,
                               const std::string& expected) const;

    VoiceManager* voice_;
    UIEventQueue& uiQueue_;

    ChecklistDefinition     current_;
    std::atomic<int>        itemIndex_{ 0 };
    std::atomic<State>      state_{ State::Idle };
    mutable std::mutex      mutex_;

    // Thread-lifetime safety: detached threads check stopping_ before accessing
    // this and decrement activeThreads_ on exit.  The destructor waits for
    // activeThreads_ to reach zero before tearing down members.
    std::atomic<bool>       stopping_{ false };
    std::atomic<int>        activeThreads_{ 0 };
};

} // namespace disco
