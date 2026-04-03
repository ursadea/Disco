#include "sequencing/SequenceRunner.h"
#include "ui/ui_event_queue.h"
#include "dcs/DiscoExportInterface.h"
#include "dcs/DiscoCommandTable.h"

#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif

#include <chrono>
#include <iostream>
#include <thread>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────

SequenceRunner::SequenceRunner(VoiceManager*         voice,
                               UIEventQueue&         queue,
                               DiscoExportInterface* dcs,
                               DiscoCommandTable*    commandTable)
    : dcs_(dcs), commandTable_(commandTable), voice_(voice), uiQueue_(queue)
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

        // Retry loop: ExecuteStep returns false when a condition guard is not yet met.
        // Poll every 250 ms until the condition clears or the sequence is aborted.
        while (!abortFlag_.load()) {
            bool done = ExecuteStep(current_.steps[i]);
            if (done) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        if (abortFlag_.load()) break;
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
    // Condition check — arg-gated wait via DiscoExportInterface.
    // Checked first (before pre-delay) so the delay only fires once the
    // condition is satisfied. Returns false so RunThread retries this step.
    if (step.condition.has_value() && dcs_) {
        const auto& condition = step.condition.value();
        if (condition.argNum > 0) {
            float val = dcs_->GetArgumentValue(condition.argNum);
            if (val < condition.threshold) {
                return false;  // condition not met; caller retries this step
            }
        }
    }

    // Pre-delay (runs only after condition is satisfied)
    if (step.preDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.preDelayMs));
    }
    if (abortFlag_.load()) return true;  // let RunThread break cleanly

    // Send cockpit command
    if (!step.controlId.empty() && dcs_ && commandTable_) {
        // Look up the action in the command table
        // step.controlId should be an action name like "GEAR_DOWN"
        auto action = commandTable_->FindAction(step.controlId);

        if (action.has_value()) {
            std::cout << "[SequenceRunner] Executing " << step.controlId 
                      << " (" << action->size() << " click(s))\n";

            // Send each click in the action
            for (const auto& click : *action) {
                dcs_->SendClick(click.deviceId, click.cmdId, click.value, click.description);

                // Small delay between multi-step actions (e.g., guarded switches)
                if (&click != &action->back()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
            }
        } else {
            std::cerr << "[SequenceRunner] WARNING: Action not found in command table: " 
                      << step.controlId << "\n";
            // Non-fatal - continue sequence
        }
    } else if (!step.controlId.empty()) {
        // Log if DCS or command table not available
        if (!dcs_) {
            std::cout << "[SequenceRunner] No DCS interface - would send: " << step.controlId << "\n";
        } else if (!commandTable_) {
            std::cout << "[SequenceRunner] No command table - cannot execute: " << step.controlId << "\n";
        }
    }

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
