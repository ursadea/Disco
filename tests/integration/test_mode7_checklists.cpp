#include <gtest/gtest.h>
#include "sequencing/ChecklistManager.h"
#include "sequencing/ChecklistDefinition.h"
#include "ui/ui_event_queue.h"
#include <chrono>
#include <thread>

using namespace disco;

/**
 * @brief Integration test for Mode 7: Interactive Checklists
 * 
 * Tests checklist execution: start, acknowledgment flow, abort, completion
 */
class Mode7IntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue> uiQueue_;
    std::unique_ptr<ChecklistManager> checklistManager_;
    
    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();
        
        // Create ChecklistManager (voice=nullptr for tests)
        checklistManager_ = std::make_unique<ChecklistManager>(
            nullptr, *uiQueue_);
    }

    // Poll until pred() is true or maxMs milliseconds have elapsed.
    // Returns true if pred() became true before the deadline.
    template<typename Pred>
    static bool WaitFor(Pred pred, int maxMs = 3000) {
        auto deadline = std::chrono::steady_clock::now()
                      + std::chrono::milliseconds(maxMs);
        while (!pred() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return pred();
    }
    
    // Helper to create a simple test checklist
    ChecklistDefinition CreateTestChecklist() {
        ChecklistDefinition checklist;
        checklist.id = "test_checklist";
        checklist.name = "Test Checklist";
        checklist.preamble = "Beginning test checklist";
        
        ChecklistItem item1;
        item1.challenge = "Battery switch";
        item1.response = "on";
        checklist.items.push_back(item1);
        
        ChecklistItem item2;
        item2.challenge = "Fuel pumps";
        item2.response = "on";
        checklist.items.push_back(item2);
        
        ChecklistItem item3;
        item3.challenge = "Landing gear";
        item3.response = "down";
        checklist.items.push_back(item3);
        
        return checklist;
    }
    
    ChecklistDefinition CreateNarrativeChecklist() {
        ChecklistDefinition checklist;
        checklist.id = "narrative_test";
        checklist.name = "Narrative Test";
        checklist.preamble = "";
        
        // Narrative items have empty response (auto-advance)
        ChecklistItem item1;
        item1.challenge = "This is a narrative instruction";
        item1.response = "";
        checklist.items.push_back(item1);
        
        ChecklistItem item2;
        item2.challenge = "Another narrative instruction";
        item2.response = "";
        checklist.items.push_back(item2);
        
        return checklist;
    }
};

// ============================================================================
// Basic Functionality Tests
// ============================================================================

TEST_F(Mode7IntegrationTest, InitialStateIsIdle) {
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Idle);
}

TEST_F(Mode7IntegrationTest, CanStartChecklist) {
    auto checklist = CreateTestChecklist();
    
    bool started = checklistManager_->Start(checklist);
    
    EXPECT_TRUE(started);
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::WaitingResponse);
}

TEST_F(Mode7IntegrationTest, CannotStartWhileRunning) {
    auto checklist1 = CreateTestChecklist();
    auto checklist2 = CreateTestChecklist();
    
    checklistManager_->Start(checklist1);
    bool secondStart = checklistManager_->Start(checklist2);
    
    EXPECT_FALSE(secondStart);
}

TEST_F(Mode7IntegrationTest, CanAbortChecklist) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);
    
    checklistManager_->Abort();
    
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Aborted);
}

// ============================================================================
// Acknowledgment Flow Tests
// ============================================================================

TEST_F(Mode7IntegrationTest, AcceptsCorrectResponse) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);
    
    // State is WaitingResponse immediately after Start(); no sleep required.
    // First item expects "on" for battery switch
    bool consumed = checklistManager_->HandleInput("on");
    
    EXPECT_TRUE(consumed);
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 1);
}

TEST_F(Mode7IntegrationTest, AcceptsGenericAcknowledgment) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);
    
    // State is WaitingResponse immediately after Start(); no sleep required.
    // Generic acknowledgments should work
    bool consumed = checklistManager_->HandleInput("check");
    
    EXPECT_TRUE(consumed);
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 1);
}

TEST_F(Mode7IntegrationTest, HandlesIncorrectResponse) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);

    int initialIndex = checklistManager_->GetCurrentItemIndex();

    // "negative" contains no acknowledgment word and does not sub-string match
    // item[0].response ("on"), so it triggers Action::Retry — index must not advance.
    bool consumed = checklistManager_->HandleInput("negative");

    EXPECT_TRUE(consumed);  // Input is consumed even if incorrect
    // Index must NOT advance on a wrong response.
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), initialIndex);
}

TEST_F(Mode7IntegrationTest, RecognizesAbortCommand) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);
    
    bool consumed = checklistManager_->HandleInput("abort checklist");
    
    EXPECT_TRUE(consumed);
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Aborted);
}

TEST_F(Mode7IntegrationTest, AdvancesThroughMultipleItems) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);

    // itemIndex_ and state are updated atomically inside HandleInput, so no
    // inter-call sleep is required for correctness.
    checklistManager_->HandleInput("check");  // Item 0 → 1
    checklistManager_->HandleInput("check");  // Item 1 → 2
    checklistManager_->HandleInput("check");  // Item 2 → complete (synchronous)

    // AdvanceOrComplete sets state=Completed synchronously when itemIndex_
    // reaches the end; poll briefly to confirm rather than using a fixed sleep.
    WaitFor([this] {
        return checklistManager_->GetState() == ChecklistManager::State::Completed;
    }, 1000);

    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 3);
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Completed);
}

// ============================================================================
// Narrative Item Tests
// ============================================================================

TEST_F(Mode7IntegrationTest, NarrativeItemsAutoAdvance) {
    auto checklist = CreateNarrativeChecklist();
    checklistManager_->Start(checklist);

    // While on a narrative item the manager immediately consumes any speech
    // (narrative items don't wait for a response — they speak and auto-advance).
    bool consumed = checklistManager_->HandleInput("anything");
    EXPECT_TRUE(consumed);

    // Both narrative items auto-advance through detached threads:
    //   800ms (Start thread) + 1200ms (item-0 auto-advance) +
    //   ~500ms (AdvanceOrComplete) + 1200ms (item-1 auto-advance) ≈ 3700ms.
    // Allow 5 s before declaring timeout.
    bool completed = WaitFor([this] {
        return checklistManager_->GetState() == ChecklistManager::State::Completed;
    }, 5000);

    EXPECT_TRUE(completed) << "Timed out waiting for narrative checklist to complete";
    EXPECT_GE(checklistManager_->GetCurrentItemIndex(), 2)
        << "Both narrative items should have been auto-advanced";
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Completed);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_F(Mode7IntegrationTest, HandlesEmptyChecklist) {
    ChecklistDefinition emptyChecklist;
    emptyChecklist.id = "empty";
    emptyChecklist.name = "Empty";
    emptyChecklist.preamble = "";
    // No items

    checklistManager_->Start(emptyChecklist);

    // ReadCurrentItem() sees idx==0 >= items.size()==0 → calls AdvanceOrComplete()
    // → state=Completed after the 800ms start-thread fires.
    bool completed = WaitFor([this] {
        return checklistManager_->GetState() == ChecklistManager::State::Completed;
    }, 2000);

    EXPECT_TRUE(completed) << "Empty checklist should complete after start thread fires";
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Completed);
}

TEST_F(Mode7IntegrationTest, IgnoresInputWhenIdle) {
    EXPECT_EQ(checklistManager_->GetState(), ChecklistManager::State::Idle);
    
    bool consumed = checklistManager_->HandleInput("check");
    
    EXPECT_FALSE(consumed);
}

TEST_F(Mode7IntegrationTest, TracksCurrentItemIndex) {
    auto checklist = CreateTestChecklist();
    checklistManager_->Start(checklist);

    // itemIndex_ is initialised to 0 synchronously in Start().
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 0);
    
    checklistManager_->HandleInput("check");
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 1);
    
    checklistManager_->HandleInput("check");
    EXPECT_EQ(checklistManager_->GetCurrentItemIndex(), 2);
}
