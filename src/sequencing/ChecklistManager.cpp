#include "sequencing/ChecklistManager.h"
#include "ui/disco_ui_state.h"

#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>

namespace disco {

ChecklistManager::ChecklistManager(VoiceManager* voice, UIEventQueue& queue)
    : voice_(voice), uiQueue_(queue)
{}

ChecklistManager::~ChecklistManager() {
    // Signal all in-flight threads to exit without accessing this any further.
    stopping_ = true;
    // Spin-wait (max 2 s) until all detached threads have finished.
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (activeThreads_.load() > 0) {
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

void ChecklistManager::Speak(const std::string& text) {
#ifdef DISCO_HAS_AUDIO
    if (voice_) voice_->Speak(text);
#else
    (void)text;
#endif
}

// ─────────────────────────────────────────────────────────────────────────────
//  Start
// ─────────────────────────────────────────────────────────────────────────────

bool ChecklistManager::Start(const ChecklistDefinition& def) {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (state_.load() == State::WaitingResponse) return false;

        current_   = def;
        itemIndex_ = 0;
        state_     = State::WaitingResponse;
        PushUIUpdate();
    }

    // Speak preamble, then first item (outside lock so Speak() can block)
    if (!def.preamble.empty()) {
        Speak(def.preamble);
    }

    std::thread([this] {
        activeThreads_++;
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        if (!stopping_) ReadCurrentItem();
        activeThreads_--;
    }).detach();

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Abort
// ─────────────────────────────────────────────────────────────────────────────

void ChecklistManager::Abort() {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (state_.load() == State::Idle) return;
        state_ = State::Aborted;
        PushUIUpdate();
    }
    Speak("Checklist aborted.");
}

// ─────────────────────────────────────────────────────────────────────────────
//  HandleInput — called on the ASR thread for every transcript
// ─────────────────────────────────────────────────────────────────────────────

bool ChecklistManager::HandleInput(const std::string& text) {
    // Determine action under lock; speak/advance outside lock
    enum class Action { None, Abort, Accept, Retry };
    Action action = Action::None;

    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (state_.load() != State::WaitingResponse) return false;

        int idx = itemIndex_.load();
        if (idx >= static_cast<int>(current_.items.size())) return false;

        if (current_.items[idx].response.empty()) {
            // Narrative/informational step auto-advances in ReadCurrentItem().
            // Consume incidental speech while it is being spoken.
            return true;
        }

        std::string lower = text;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c){ return static_cast<char>(std::tolower(c)); });

        if (lower.find("abort") != std::string::npos ||
            lower.find("stop checklist") != std::string::npos) {
            action = Action::Abort;
        } else if (MatchesAcknowledgment(lower, current_.items[idx].response)) {
            itemIndex_ = idx + 1;
            PushUIUpdate();
            action = Action::Accept;
        } else {
            action = Action::Retry;
        }
    }

    switch (action) {
    case Action::Abort:
        Abort();
        return true;

    case Action::Accept:
        AdvanceOrComplete();
        return true;

    case Action::Retry:
        Speak("Say again?");
        std::thread([this] {
            activeThreads_++;
            std::this_thread::sleep_for(std::chrono::milliseconds(600));
            if (!stopping_) ReadCurrentItem();
            activeThreads_--;
        }).detach();
        return true;

    default:
        return false;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Acknowledgment matching
// ─────────────────────────────────────────────────────────────────────────────

bool ChecklistManager::MatchesAcknowledgment(const std::string& input,
                                              const std::string& expected) const
{
    std::string lExpected = expected;
    std::transform(lExpected.begin(), lExpected.end(), lExpected.begin(),
                   [](unsigned char c){ return static_cast<char>(std::tolower(c)); });

    // Exact sub-string match for the expected response
    if (input.find(lExpected) != std::string::npos) return true;

    // Generic aviation acknowledgment words
    static const std::vector<std::string> kAck = {
        "check", "checked", "set", "done", "confirmed", "roger",
        "affirmative", "good", "on", "up", "down", "armed", "safe",
        "starting", "idle", "open", "closed", "normal", "wilco"
    };
    for (const auto& w : kAck) {
        if (input.find(w) != std::string::npos) return true;
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Internal helpers
// ─────────────────────────────────────────────────────────────────────────────

void ChecklistManager::ReadCurrentItem() {
    // Capture locals atomically so the detached thread doesn't race on current_
    int idx = itemIndex_.load();
    std::string challenge;
    std::string expected;
    bool allDone = false;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (idx >= static_cast<int>(current_.items.size())) {
            // All items consumed (covers empty checklists and any edge-case
            // where ReadCurrentItem is called after the last item was accepted).
            allDone = true;
        } else {
            challenge = current_.items[idx].challenge;
            expected  = current_.items[idx].response;
        }
    }

    // Nothing left to read — complete the checklist.
    if (allDone) {
        AdvanceOrComplete();
        return;
    }

    if (expected.empty()) {
        // Narrative step — speak and auto-advance without requiring pilot ack.
        Speak(challenge);
        std::thread([this, idx] {
            activeThreads_++;
            std::this_thread::sleep_for(std::chrono::milliseconds(1200));

            if (!stopping_) {
                {
                    std::lock_guard<std::mutex> lk(mutex_);
                    if (state_.load() != State::WaitingResponse) { activeThreads_--; return; }
                    if (itemIndex_.load() != idx) { activeThreads_--; return; }
                    itemIndex_ = idx + 1;
                    PushUIUpdate();
                }

                AdvanceOrComplete();
            }
            activeThreads_--;
        }).detach();
    } else {
        Speak(challenge + "?");
    }
}

void ChecklistManager::AdvanceOrComplete() {
    bool done = (itemIndex_.load() >= static_cast<int>(current_.items.size()));

    if (done) {
        {
            std::lock_guard<std::mutex> lk(mutex_);
            state_ = State::Completed;
            PushUIUpdate();
        }
        Speak("Checklist complete.");
        return;
    }

    std::thread([this] {
        activeThreads_++;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        if (!stopping_) ReadCurrentItem();
        activeThreads_--;
    }).detach();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Push UI state to the checklist panel
// ─────────────────────────────────────────────────────────────────────────────

void ChecklistManager::PushUIUpdate() {
    // Called while mutex_ is held; build state snapshot and push to queue.
    auto cs = std::make_shared<ChecklistUIState>();
    cs->name         = current_.name;
    cs->currentIndex = itemIndex_.load();
    cs->managerState = static_cast<int>(state_.load());

    for (int i = 0; i < static_cast<int>(current_.items.size()); ++i) {
        ChecklistItemUI ui;
        ui.challenge = current_.items[i].challenge;
        ui.response  = current_.items[i].response;
        ui.completed = (i < itemIndex_.load());
        cs->items.push_back(std::move(ui));
    }

    uiQueue_.Push(UIEvent::ChecklistStateChange(std::move(cs)));
}

} // namespace disco
