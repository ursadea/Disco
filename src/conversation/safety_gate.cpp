#include "conversation/safety_gate.h"
#include <iostream>

namespace disco {

void ConfirmationGate::Prompt(const std::string& question) {
    std::lock_guard<std::mutex> lk(mutex_);
    last_prompt_ = question;
    state_.store(Result::PENDING);
    cv_.notify_all();
    std::cout << "[ConfirmationGate] " << question << "\n";
}

ConfirmationGate::Result ConfirmationGate::WaitForResponse(std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lk(mutex_);
    auto wait_result = cv_.wait_for(lk, timeout, [this] {
        return state_.load() != Result::PENDING;
    });

    if (!wait_result) {
        state_.store(Result::TIMEOUT);
        return Result::TIMEOUT;
    }

    return state_.load();
}

void ConfirmationGate::Confirm() {
    std::lock_guard<std::mutex> lk(mutex_);
    state_.store(Result::CONFIRMED);
    cv_.notify_all();
}

void ConfirmationGate::Cancel() {
    std::lock_guard<std::mutex> lk(mutex_);
    state_.store(Result::CANCELLED);
    cv_.notify_all();
}

void ConfirmationGate::Preempt() {
    std::lock_guard<std::mutex> lk(mutex_);
    state_.store(Result::PREEMPTED);
    cv_.notify_all();
}

} // namespace disco