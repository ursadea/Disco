#include <gtest/gtest.h>
#include "sequencing/SequenceRunner.h"
#include "sequencing/SequenceDefinition.h"
#include "dcs/DiscoExportInterface.h"
#include "dcs/DiscoCommandTable.h"
#include "ui/ui_event_queue.h"
#include <filesystem>
#include <thread>
#include <chrono>

using namespace disco;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

/**
 * @brief Integration test for Mode 2: Pilot Semi-Automation (Sequences)
 * 
 * Tests sequence execution: loading, start/pause/resume/abort, DCS dispatch, progress feedback
 */
class Mode2IntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue> uiQueue_;
    std::unique_ptr<DiscoExportInterface> exportInterface_;
    std::unique_ptr<DiscoCommandTable> commandTable_;
    std::unique_ptr<SequenceRunner> sequenceRunner_;
    
    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();
        exportInterface_ = std::make_unique<DiscoExportInterface>(uiQueue_.get());
        
        // Load command table
        fs::path tablePath = FindDataFile("data/F4E_CommandTable.json");
        commandTable_ = std::make_unique<DiscoCommandTable>();
        bool loaded = commandTable_->LoadFromFile(tablePath.string());
        ASSERT_TRUE(loaded) << "Failed to load command table";
        
        // Create SequenceRunner (voice=nullptr for tests)
        sequenceRunner_ = std::make_unique<SequenceRunner>(
            nullptr, *uiQueue_, exportInterface_.get(), commandTable_.get());
    }
    
    fs::path FindDataFile(const std::string& relativePath) {
        fs::path current = fs::current_path();
        for (int i = 0; i < 8; ++i) {
            fs::path candidate = current / relativePath;
            if (fs::exists(candidate)) {
                return candidate;
            }
            if (!current.has_parent_path()) break;
            current = current.parent_path();
        }
        return relativePath;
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
    
    // Give it time to start
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Pause();
    
    // Give it time to pause
    std::this_thread::sleep_for(50ms);
    
    EXPECT_EQ(sequenceRunner_->GetState(), SequenceRunner::State::Paused);
}

TEST_F(Mode2IntegrationTest, CanResumeSequence) {
    auto seq = CreateTestSequence();
    sequenceRunner_->Start(seq);
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Pause();
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Resume();
    
    // After resume, should be running or completed
    auto state = sequenceRunner_->GetState();
    EXPECT_TRUE(state == SequenceRunner::State::Running || 
                state == SequenceRunner::State::Completed);
}

TEST_F(Mode2IntegrationTest, CanAbortSequence) {
    auto seq = CreateTestSequence();
    sequenceRunner_->Start(seq);
    std::this_thread::sleep_for(50ms);
    
    sequenceRunner_->Abort();
    
    std::this_thread::sleep_for(100ms);
    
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
// Integration with Command Table
// ============================================================================

TEST_F(Mode2IntegrationTest, LooksUpActionsInCommandTable) {
    auto seq = CreateTestSequence();
    
    bool allActionsFound = true;
    for (const auto& step : seq.steps) {
        auto action = commandTable_->FindAction(step.controlId);
        if (!action.has_value()) {
            allActionsFound = false;
            std::cerr << "Missing action in command table: " << step.controlId << "\n";
        }
    }
    
    EXPECT_TRUE(allActionsFound) 
        << "Sequence references actions not in command table";
}
