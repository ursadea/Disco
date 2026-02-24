#include "sequencing/SequenceRunner.h"
#include "ui/ui_event_queue.h"

#ifdef DISCO_HAS_DCS
#  include "dcs/DCSBIOSInterface.h"
#endif
#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif

#include <chrono>
#include <iostream>
#include <thread>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────

SequenceRunner::SequenceRunner(DCSBIOSInterface* dcs,
                               VoiceManager*     voice,
                               UIEventQueue&     queue)
    : dcs_(dcs), voice_(voice), uiQueue_(queue)
{}

SequenceRunner::~SequenceRunner() {
    Abort();
    if (thread_.joinable()) thread_.join();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Public control methods
// ─────────────────────────────────────────────────────────────────────────────

bool SequenceRunner::Start(const SequenceDefinition& def) {
    State s = state_.load();
    if (s == State::Running || s == State::Paused) {
        return false;
    }

    if (thread_.joinable()) thread_.join();

    current_   = def;
    stepIndex_ = 0;
    abortFlag_ = false;
    state_     = State::Running;

    thread_ = std::thread(&SequenceRunner::RunThread, this);
    return true;
}

void SequenceRunner::Pause() {
    State expected = State::Running;
    state_.compare_exchange_strong(expected, State::Paused);
}

void SequenceRunner::Resume() {
    State expected = State::Paused;
    if (state_.compare_exchange_strong(expected, State::Running)) {
        pauseCV_.notify_one();
    }
}

void SequenceRunner::Abort() {
    abortFlag_.store(true);
    state_.store(State::Aborted);
    pauseCV_.notify_all();
}

std::string SequenceRunner::GetCurrentStepDescription() const {
    int idx = stepIndex_.load();
    if (idx < (int)current_.steps.size()) {
        return current_.steps[idx].description;
    }
    return {};
}

void SequenceRunner::SetStepCallback(
    std::function<void(int, const std::string&)> cb)
{
    stepCb_ = std::move(cb);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Background thread
// ─────────────────────────────────────────────────────────────────────────────

void SequenceRunner::RunThread() {
    PushUIUpdate();

#ifdef DISCO_HAS_AUDIO
    if (voice_) voice_->Speak("Beginning " + current_.name + ".");
#endif

    for (int i = 0; i < static_cast<int>(current_.steps.size()); ++i) {
        if (abortFlag_.load()) break;

        // Block while paused
        {
            std::unique_lock<std::mutex> lk(pauseMutex_);
            pauseCV_.wait(lk, [this] {
                return state_.load() != State::Paused || abortFlag_.load();
            });
        }
        if (abortFlag_.load()) break;

        stepIndex_ = i;
        PushUIUpdate();

        if (!ExecuteStep(current_.steps[i])) {
            state_ = State::Aborted;
#ifdef DISCO_HAS_AUDIO
            if (voice_) voice_->Speak("Sequence aborted.");
#endif
            PushUIUpdate();
            return;
        }
    }

    if (!abortFlag_.load()) {
        state_ = State::Completed;
#ifdef DISCO_HAS_AUDIO
        if (voice_) voice_->Speak(current_.name + " complete.");
#endif
    } else {
        state_ = State::Aborted;
    }

    PushUIUpdate();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Step execution
// ─────────────────────────────────────────────────────────────────────────────

bool SequenceRunner::ExecuteStep(const SequenceStep& step) {
    // Pre-delay
    if (step.preDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.preDelayMs));
    }
    if (abortFlag_.load()) return true;  // let RunThread break cleanly

    // Condition check against live DCS state
    if (step.condition.has_value()) {
        const auto& cond = step.condition.value();
#ifdef DISCO_HAS_DCS
        if (dcs_) {
            uint16_t live = dcs_->GetIntegerValue(cond.address) & cond.mask;
            if (live != cond.expected) {
                if (cond.onFail == "abort") return false;
                // "skip" — proceed without writing the control
                return true;
            }
        }
#else
        // Without DCS, skip conditional steps rather than aborting
        if (cond.onFail == "abort") return true;
#endif
    }

    // Write DCS-BIOS control
#ifdef DISCO_HAS_DCS
    if (dcs_) {
        dcs_->SendControl(step.controlId, step.value);
        std::cout << "[SequenceRunner] SendControl(" << step.controlId
                  << ", " << step.value << ")\n";
    }
#endif

    // Optional TTS line
    if (!step.speak.empty()) {
#ifdef DISCO_HAS_AUDIO
        if (voice_) voice_->Speak(step.speak);
#endif
    }

    // Per-step callback (for external observers)
    if (stepCb_) {
        stepCb_(stepIndex_.load(), step.description);
    }

    // Post-delay
    if (step.postDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.postDelayMs));
    }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  UI update
// ─────────────────────────────────────────────────────────────────────────────

void SequenceRunner::PushUIUpdate() {
    UIEvent ev;
    ev.type = UIEventType::SEQUENCE_UPDATE;

    State s = state_.load();
    int   i = stepIndex_.load();

    if (s == State::Running && i < (int)current_.steps.size()) {
        ev.text = "SEQ: " + current_.steps[i].description;
    } else if (s == State::Paused) {
        ev.text = "SEQ: paused";
    } else if (s == State::Completed) {
        ev.text = "SEQ: complete";
    } else if (s == State::Aborted) {
        ev.text = "SEQ: aborted";
    } else {
        ev.text = "SEQ: idle";
    }

    uiQueue_.Push(ev);
}

} // namespace disco
