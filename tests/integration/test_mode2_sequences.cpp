#include <gtest/gtest.h>
#include "sequencing/SequenceRunner.h"
#include "sequencing/SequenceDefinition.h"
#include "ui/ui_event_queue.h"
#include <thread>
#include <chrono>

using namespace disco;
using namespace std::chrono_literals;

// Poll until pred() is true or maxMs have elapsed.
template<typename Pred>
static bool WaitFor(Pred pred, int maxMs = 1000) {
    auto deadline = std::chrono::steady_clock::now()
                  + std::chrono::milliseconds(maxMs);
    while (!pred() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return pred();
}

/**
 * @brief Integration test for Mode 2: Pilot Semi-Automation (Sequences)
 * 
 * Tests sequence execution: loading, start/pause/resume/abort, progress feedback.
 * DiscoIO is nullptr in tests (no DCS connection); steps are validated but not sent.
 */
class Mode2IntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue> uiQueue_;
    std::unique_ptr<SequenceRunner> sequenceRunner_;
    
    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();
        
        // Create SequenceRunner (voice=nullptr, discoIO=nullptr for tests)
        sequenceRunner_ = std::make_unique<SequenceRunner>(
            nullptr, *uiQueue_, nullptr);
    }
    
    // Helper to create a simple test sequence
    SequenceDefinition CreateTestSequence() {
        SequenceDefinition seq;
        seq.id = "test_sequence";
        seq.name = "Test Sequence";
        seq.aircraft = "F-4E";
        
        // Step 1: Gear down
        SequenceStep step1;
        step1.id = "step1";
        step1.description = "Lower landing gear";
        step1.controlId = "GEAR_DOWN";
        step1.preDelayMs = 0;
        step1.postDelayMs = 100;
        seq.steps.push_back(step1);
        
        // Step 2: Flaps full
        SequenceStep step2;
        step2.id = "step2";
        step2.description = "Flaps full";
        step2.controlId = "FLAPS_FULL";
        step2.preDelayMs = 0;
        step2.postDelayMs = 100;
        seq.steps.push_back(step2);
        
        // Step 3: Hook down
        SequenceStep step3;
        step3.id = "step3";
        step3.description = "Hook down";
        step3.controlId = "HOOK_DOWN";
        step3.preDelayMs = 0;
        step3.postDelayMs = 100;
        seq.steps.push_back(step3);
        
        return seq;
    }
};

// ============================================================================
// Basic Functionality Tests
// ============================================================================

TEST_F(Mode2IntegrationTest, InitialStateIsIdle) {
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Idle);
}

TEST_F(Mode2IntegrationTest, CanStartSequence) {
    auto seq = CreateTestSequence();
    
    bool started = sequenceRunner_->Start(seq);
    
    EXPECT_TRUE(started);
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Running);
}

TEST_F(Mode2IntegrationTest, CannotStartWhileRunning) {
    auto seq1 = CreateTestSequence();
    auto seq2 = CreateTestSequence();
    
    sequenceRunner_->Start(seq1);
    bool secondStart = sequenceRunner_->Start(seq2);
    
    EXPECT_FALSE(secondStart);
}

// ============================================================================
// Pause/Resume/Abort Tests
// ============================================================================

TEST_F(Mode2IntegrationTest, CanPauseSequence) {
    auto seq = CreateTestSequence();
    sequenceRunner_->Start(seq);
    
    // Give the runner thread time to start (state is set synchronously in
    // Start(), but we want the thread to be executing before we pause).
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Pause();
    
    // Pause() is an atomic CAS so state transitions to Paused synchronously.
    // Wait up to 300ms to cover any scheduling delay on loaded CI.
    WaitFor([this] {
        return sequenceRunner_->GetState() == SequenceRunner::State::Paused;
    }, 300);
    
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Paused);
}

TEST_F(Mode2IntegrationTest, CanResumeSequence) {
    auto seq = CreateTestSequence();
    sequenceRunner_->Start(seq);
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Pause();
    // Confirm paused before resuming to avoid a no-op Resume().
    WaitFor([this] {
        return sequenceRunner_->GetState() == SequenceRunner::State::Paused;
    }, 300);
    
    sequenceRunner_->Resume();
    
    // Resume() atomically sets state back to Running; allow a brief window for
    // the runner thread to process the notification.
    WaitFor([this] {
        auto s = sequenceRunner_->GetState();
        return s == SequenceRunner::State::Running ||
               s == SequenceRunner::State::Completed;
    }, 300);

    auto state = sequenceRunner_->GetState();
    EXPECT_TRUE(state == SequenceRunner::State::Running || 
                state == SequenceRunner::State::Completed);
}

TEST_F(Mode2IntegrationTest, CanAbortSequence) {
    auto seq = CreateTestSequence();
    sequenceRunner_->Start(seq);
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Abort();
    
    // Abort() stores abortFlag and sets state atomically; wait briefly for the
    // runner thread to observe the flag and confirm its final state.
    WaitFor([this] {
        return sequenceRunner_->GetState() == SequenceRunner::State::Aborted;
    }, 500);
    
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Aborted);
}

// ============================================================================
// Progress Tracking Tests
// ============================================================================

TEST_F(Mode2IntegrationTest, TracksCurrentStepIndex) {
    auto seq = CreateTestSequence();
    
    int lastStep = -1;
    sequenceRunner_->SetStepCallback([&](int step, const std::string& desc) {
        lastStep = step;
    });
    
    sequenceRunner_->Start(seq);
    
    // Wait for completion
    std::this_thread::sleep_for(500ms);
    
    // Should have executed all steps
    EXPECT_GE(lastStep, 0);
    EXPECT_LE(lastStep, 2);  // 3 steps (0, 1, 2)
}

TEST_F(Mode2IntegrationTest, CompletesSuccessfully) {
    auto seq = CreateTestSequence();
    
    sequenceRunner_->Start(seq);
    
    // Wait for completion (3 steps * 100ms + overhead)
    std::this_thread::sleep_for(500ms);
    
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Completed);
}

// ============================================================================
// Command Dispatch Tests
// ============================================================================

TEST_F(Mode2IntegrationTest, ExecutesAllStepsInOrder) {
    auto seq = CreateTestSequence();
    
    std::vector<int> stepsExecuted;
    sequenceRunner_->SetStepCallback([&](int step, const std::string& desc) {
        stepsExecuted.push_back(step);
    });
    
    sequenceRunner_->Start(seq);
    std::this_thread::sleep_for(500ms);
    
    // Should have executed steps in order: 0, 1, 2
    ASSERT_GE(stepsExecuted.size(), 3);
    EXPECT_EQ(stepsExecuted[0], 0);
    EXPECT_EQ(stepsExecuted[1], 1);
    EXPECT_EQ(stepsExecuted[2], 2);
}

TEST_F(Mode2IntegrationTest, HandlesEmptySequence) {
    SequenceDefinition emptySeq;
    emptySeq.id = "empty";
    emptySeq.name = "Empty Sequence";
    emptySeq.aircraft = "F-4E";
    // No steps
    
    sequenceRunner_->Start(emptySeq);
    std::this_thread::sleep_for(100ms);
    
    // Should complete immediately
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Completed);
}

// ============================================================================
// ============================================================================
// (Action lookup is now tested via disco_io_unit_tests; no commandTable here.)
// ============================================================================

TEST_F(Mode2IntegrationTest, StepsHaveNonEmptyControlIds) {
    auto seq = CreateTestSequence();
    for (const auto& step : seq.steps) {
        EXPECT_FALSE(step.controlId.empty())
            << "Step '" << step.description << "' has empty controlId";
    }
}

