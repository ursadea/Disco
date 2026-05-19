#pragma once
#include "conversation/intent.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>

namespace disco {

// =============================================================================
//  ConfirmationGate
//
//  Handles the safety confirmation flow for C-1 (safety-critical commands).
//  When a command with safety_level == CONFIRM is received, the gate prompts
//  the user for confirmation and waits for a response.
//
//  Usage:
//    ConfirmationGate gate;
//    if (command.safety_level == CommandIntent::SafetyLevel::CONFIRM) {
//        gate.Prompt("Confirm gear up?");
//        auto result = gate.WaitForResponse(std::chrono::seconds(5));
//        if (result == ConfirmationGate::Result::CONFIRMED) {
//            // Execute command
//        }
//    }
// =============================================================================
class ConfirmationGate {
public:
    enum class Result {
        PENDING,    // Gate is open, waiting for response
        CONFIRMED,  // User confirmed ("yes", "affirm", "check", "confirm")
        CANCELLED,  // User cancelled ("no", "negative", "cancel")
        TIMEOUT,    // No response within timeout
        PREEMPTED   // Another safety command took priority
    };

    ConfirmationGate() = default;

    bool IsActive() const { return state_.load() != Result::PENDING; }

    void Prompt(const std::string& question);

    Result WaitForResponse(std::chrono::milliseconds timeout);

    void Confirm();

    void Cancel();

    void Preempt();

    const std::string& GetLastPrompt() const { return last_prompt_; }

private:
    std::atomic<Result> state_{Result::PENDING};
    std::string last_prompt_;
    std::mutex mutex_;
    std::condition_variable cv_;
};

} // namespace disco