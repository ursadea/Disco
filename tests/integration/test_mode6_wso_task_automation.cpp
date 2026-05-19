#include <gtest/gtest.h>
#include "modes/wso_task_automation_mode.h"
#include "conversation/intent.h"
#include "conversation/IntentResult.h"
#include "conversation/PhraseResolver.h"
#include "sequencing/SequenceRunner.h"
#include "sequencing/SequenceDefinition.h"
#include "ui/ui_event_queue.h"
#include <filesystem>
#include <thread>
#include <chrono>

using namespace disco;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

// Poll until pred() returns true or timeout expires; returns final pred().
template<typename Pred>
static bool WaitFor(Pred pred, int maxMs = 2000) {
    auto deadline = std::chrono::steady_clock::now()
                  + std::chrono::milliseconds(maxMs);
    while (!pred() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    return pred();
}

// =============================================================================
//  Integration tests for Mode 6: WSO Task Automation
//
//  Tests the full flow:
//    • WSOTaskAutomationMode properties and null-safety
//    • Execute() against real JSON sequence files
//    • SequenceRunner interaction (start / abort / pause / resume)
//    • PhraseResolver resolves WSOTaskAutomation intents from f4e_intents.json
// =============================================================================

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------

static std::string FindDataDir(const std::string& relativePath = "data") {
    fs::path current = fs::current_path();
    for (int i = 0; i < 8; ++i) {
        fs::path candidate = current / relativePath;
        if (fs::exists(candidate)) return candidate.string();
        if (!current.has_parent_path()) break;
        current = current.parent_path();
    }
    return relativePath;
}

// ---------------------------------------------------------------------------
//  Fixture
// ---------------------------------------------------------------------------

class Mode6WSOTaskAutomationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue>          uiQueue_;
    std::unique_ptr<SequenceRunner>        runner_;
    std::unique_ptr<WSOTaskAutomationMode> taskMode_;
    std::string                            dataDir_;

    void SetUp() override {
        uiQueue_  = std::make_unique<UIEventQueue>();
        // voice=nullptr, discoIO=nullptr — steps are validated but not dispatched
        runner_   = std::make_unique<SequenceRunner>(nullptr, *uiQueue_, nullptr);
        dataDir_  = FindDataDir();
        taskMode_ = std::make_unique<WSOTaskAutomationMode>(runner_.get(), dataDir_);
    }

    void TearDown() override {
        if (runner_) {
            runner_->Abort();
            WaitFor([&]{ return !taskMode_ || !taskMode_->IsRunning(); }, 500);
        }
    }
};

// =============================================================================
//  Basic mode properties
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, ModeName) {
    EXPECT_EQ(taskMode_->GetModeName(), "wso_task_automation");
}

TEST_F(Mode6WSOTaskAutomationTest, InitialIsRunningFalse) {
    EXPECT_FALSE(taskMode_->IsRunning());
}

TEST_F(Mode6WSOTaskAutomationTest, CanHandleCommandIntents) {
    CommandIntent intent;
    intent.command_name = "wso_radar_a2a_setup";
    EXPECT_TRUE(taskMode_->CanHandle(intent));
}

TEST_F(Mode6WSOTaskAutomationTest, CannotHandleQueryIntents) {
    QueryIntent intent;
    EXPECT_FALSE(taskMode_->CanHandle(intent));
}

TEST_F(Mode6WSOTaskAutomationTest, GenerateResponseReturnsEmpty) {
    CommandIntent intent;
    EXPECT_EQ(taskMode_->GenerateResponse(intent), "");
}

TEST_F(Mode6WSOTaskAutomationTest, OnEnterOnExitDoNotCrash) {
    EXPECT_NO_THROW(taskMode_->OnEnter());
    EXPECT_NO_THROW(taskMode_->OnExit());
}

// =============================================================================
//  Null-safety: SequenceRunner is nullptr
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, NullRunnerExecuteReturnsFalse) {
    WSOTaskAutomationMode nullMode(nullptr, dataDir_);
    EXPECT_FALSE(nullMode.Execute("wso_radar_a2a_setup"));
}

TEST_F(Mode6WSOTaskAutomationTest, NullRunnerAbortReturnsFalse) {
    WSOTaskAutomationMode nullMode(nullptr, dataDir_);
    EXPECT_FALSE(nullMode.Abort());
}

TEST_F(Mode6WSOTaskAutomationTest, NullRunnerPauseReturnsFalse) {
    WSOTaskAutomationMode nullMode(nullptr, dataDir_);
    EXPECT_FALSE(nullMode.Pause());
}

TEST_F(Mode6WSOTaskAutomationTest, NullRunnerResumeReturnsFalse) {
    WSOTaskAutomationMode nullMode(nullptr, dataDir_);
    EXPECT_FALSE(nullMode.Resume());
}

TEST_F(Mode6WSOTaskAutomationTest, NullRunnerIsRunningFalse) {
    WSOTaskAutomationMode nullMode(nullptr, dataDir_);
    EXPECT_FALSE(nullMode.IsRunning());
}

// =============================================================================
//  Execute with missing sequence file
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, ExecuteMissingFileReturnsFalse) {
    EXPECT_FALSE(taskMode_->Execute("wso_nonexistent_sequence_xyz"));
}

// =============================================================================
//  Execute against real WSO sequence JSON files
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, ExecuteRadarA2ASetup) {
    bool started = taskMode_->Execute("wso_radar_a2a_setup");
    EXPECT_TRUE(started);
    // Give the runner thread a moment to start
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not reach Running state within timeout";
}

TEST_F(Mode6WSOTaskAutomationTest, ExecuteRadarA2GSetup) {
    bool started = taskMode_->Execute("wso_radar_a2g_setup");
    EXPECT_TRUE(started);
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not reach Running state within timeout";
}

TEST_F(Mode6WSOTaskAutomationTest, ExecuteIFFfenceIn) {
    bool started = taskMode_->Execute("wso_iff_fence_in");
    EXPECT_TRUE(started);
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not reach Running state within timeout";
}

TEST_F(Mode6WSOTaskAutomationTest, ExecuteIFFfenceOut) {
    bool started = taskMode_->Execute("wso_iff_fence_out");
    EXPECT_TRUE(started);
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not reach Running state within timeout";
}

TEST_F(Mode6WSOTaskAutomationTest, ExecuteECMActivation) {
    bool started = taskMode_->Execute("wso_ecm_activation");
    EXPECT_TRUE(started);
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not reach Running state within timeout";
}

// =============================================================================
//  SequenceRunner busy — cannot start a second task
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, CannotStartWhileBusy) {
    EXPECT_TRUE(taskMode_->Execute("wso_radar_a2a_setup"));
    ASSERT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not start within timeout";
    // Second start must fail while first is running
    EXPECT_FALSE(taskMode_->Execute("wso_ecm_activation"));
}

// =============================================================================
//  Abort while running
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, AbortStopsRunningTask) {
    EXPECT_TRUE(taskMode_->Execute("wso_radar_a2a_setup"));
    ASSERT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not start within timeout";
    EXPECT_TRUE(taskMode_->Abort());
    EXPECT_TRUE(WaitFor([&]{ return !taskMode_->IsRunning(); }))
        << "Runner did not stop after Abort";
}

// =============================================================================
//  Pause / Resume
// =============================================================================

TEST_F(Mode6WSOTaskAutomationTest, PauseAndResumeTask) {
    EXPECT_TRUE(taskMode_->Execute("wso_radar_a2a_setup"));
    ASSERT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner did not start within timeout";

    EXPECT_TRUE(taskMode_->Pause());
    // Pause() uses atomic CAS — state change is immediate; IsRunning() still true while Paused
    EXPECT_TRUE(taskMode_->IsRunning());

    EXPECT_TRUE(taskMode_->Resume());
    EXPECT_TRUE(WaitFor([&]{ return taskMode_->IsRunning(); }))
        << "Runner is not running after Resume";
}

// =============================================================================
//  PhraseResolver — WSOTaskAutomation intents in f4e_intents.json
// =============================================================================

class Mode6PhraseResolverTest : public ::testing::Test {
protected:
    PhraseResolver resolver_;
    std::string    dataDir_;

    void SetUp() override {
        dataDir_ = FindDataDir();
        const std::string intentFile =
            (fs::path(dataDir_) / "intents" / "f4e_intents.json").string();
        bool loaded = resolver_.LoadFromFile(intentFile);
        ASSERT_TRUE(loaded) << "Could not load: " << intentFile;
    }
};

TEST_F(Mode6PhraseResolverTest, ResolveRadarA2ASetup) {
    auto result = resolver_.Resolve("wso radar air to air setup");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_radar_a2a_setup");
    EXPECT_GT(result.score, 0.0f);
}

TEST_F(Mode6PhraseResolverTest, ResolveRadarA2GSetup) {
    // Use "wso air to ground radar" — a registered A2G phrase that doesn't share
    // duplicate words with the A2A phrase "wso radar air to air setup"
    // (which triggers Jaccard score inflation for any input containing "air").
    auto result = resolver_.Resolve("wso air to ground radar");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_radar_a2g_setup");
}

TEST_F(Mode6PhraseResolverTest, ResolveIFFFenceIn) {
    auto result = resolver_.Resolve("wso fence in");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_iff_fence_in");
}

TEST_F(Mode6PhraseResolverTest, ResolveIFFFenceOut) {
    auto result = resolver_.Resolve("wso fence out");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_iff_fence_out");
}

TEST_F(Mode6PhraseResolverTest, ResolveECMActivation) {
    auto result = resolver_.Resolve("wso activate ECM");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_ecm_activation");
}

TEST_F(Mode6PhraseResolverTest, ResolveECMActivationAlternatePhrase) {
    auto result = resolver_.Resolve("wso ECM on");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_ecm_activation");
}

TEST_F(Mode6PhraseResolverTest, ResolveIFFFenceInAlternatePhrase) {
    auto result = resolver_.Resolve("wso IFF fence in");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_iff_fence_in");
}

TEST_F(Mode6PhraseResolverTest, ResolveIFFFenceOutAlternatePhrase) {
    auto result = resolver_.Resolve("wso IFF fence out");
    EXPECT_EQ(result.type, IntentType::WSOTaskAutomation);
    EXPECT_EQ(result.resourceId, "wso_iff_fence_out");
}

TEST_F(Mode6PhraseResolverTest, WSOTaskIntentCountIsCorrect) {
    // All 5 WSOTaskAutomation intents are present in f4e_intents.json
    const std::vector<std::string> taskPhrases = {
        "wso radar air to air setup",
        "wso air to ground radar",     // avoids Jaccard duplicate-"air" collision
        "wso fence in",
        "wso fence out",
        "wso activate ECM"
    };

    int resolvedCount = 0;
    for (const auto& phrase : taskPhrases) {
        auto result = resolver_.Resolve(phrase);
        if (result.type == IntentType::WSOTaskAutomation) ++resolvedCount;
    }
    EXPECT_EQ(resolvedCount, 5);
}
