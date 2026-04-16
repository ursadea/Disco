#include "sequencing/SequenceRunner.h"
#include "ui/ui_event_queue.h"
#include "disco_io.h"

#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif

#include <chrono>
#include <iostream>
#include <thread>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────

SequenceRunner::SequenceRunner(VoiceManager*      voice,
                               UIEventQueue&      queue,
                               disco_io::DiscoIO* discoIO)
    : discoIO_(discoIO), voice_(voice), uiQueue_(queue)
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
    // Condition check — arg-gated wait via disco-io registry + readFloat.
    // If the arg_number is not found in the registry, the condition is skipped
    // (same behaviour as when discoIO_ is null).
    // Returns false so RunThread retries this step.
    if (step.condition.has_value() && discoIO_) {
        const auto& condition = step.condition.value();
        if (condition.argNum > 0) {
            const auto* outputDef =
                discoIO_->registry().findOutputByArg(condition.argNum);
            if (outputDef) {
                float val = discoIO_->readFloat(outputDef->id);
                if (val < condition.threshold) {
                    return false;  // condition not met; caller retries this step
                }
            }
            // Not in registry — skip condition, proceed
        }
    }

    // Pre-delay (runs only after condition is satisfied)
    if (step.preDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.preDelayMs));
    }
    if (abortFlag_.load()) return true;  // let RunThread break cleanly

    // Send cockpit command via disco-io (handles action lookup + multi-click internally)
    if (!step.controlId.empty()) {
        if (discoIO_) {
            std::cout << "[SequenceRunner] Executing: " << step.controlId << "\n";
            discoIO_->command(step.controlId, 0.0f);
        } else {
            std::cout << "[SequenceRunner] No DiscoIO — would send: "
                      << step.controlId << "\n";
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
