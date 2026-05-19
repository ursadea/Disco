#include <gtest/gtest.h>
#include "sequencing/ChecklistManager.h"

#include <chrono>
#include <thread>

using namespace disco;

TEST(ChecklistManagerTest, StartAndAbort) {
    UIEventQueue q;
    ChecklistManager mgr(nullptr, q);

    ChecklistDefinition def;
    def.id = "test";
    def.name = "Test";
    def.items.push_back({"i1", "Battery", "ON"});

    ASSERT_TRUE(mgr.Start(def));
    EXPECT_EQ(mgr.GetState(), ChecklistManager::State::WaitingResponse);

    mgr.Abort();
    EXPECT_EQ(mgr.GetState(), ChecklistManager::State::Aborted);
}

TEST(ChecklistManagerTest, NarrativeItemAutoAdvances) {
    UIEventQueue q;
    ChecklistManager mgr(nullptr, q);

    ChecklistDefinition def;
    def.id = "narrative";
    def.name = "Narrative";
    def.items.push_back({"i1", "Section Header", ""});
    def.items.push_back({"i2", "Battery", "ON"});

    ASSERT_TRUE(mgr.Start(def));

    // Narrative item fires after the 800ms start-thread delay + any CI scheduling
    // overhead.  Use an 8s deadline to keep this stable on heavily loaded machines.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    while (std::chrono::steady_clock::now() < deadline && mgr.GetCurrentItemIndex() < 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    EXPECT_GE(mgr.GetCurrentItemIndex(), 1);
    EXPECT_EQ(mgr.GetState(), ChecklistManager::State::WaitingResponse);

    EXPECT_TRUE(mgr.HandleInput("check"));

    // Allow 5s for the Completed transition on a loaded CI box.
    const auto doneDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < doneDeadline &&
           mgr.GetState() != ChecklistManager::State::Completed) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    EXPECT_EQ(mgr.GetState(), ChecklistManager::State::Completed);
}
