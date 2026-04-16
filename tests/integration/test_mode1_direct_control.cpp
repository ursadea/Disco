#include <gtest/gtest.h>
#include "modes/direct_control_mode.h"
#include "aircraft/f4e_module.h"
#include "conversation/intent.h"
#include "ui/ui_event_queue.h"
#include "disco_io.h"
#include <filesystem>

using namespace disco;
namespace fs = std::filesystem;

/**
 * @brief Integration test for Mode 1: Direct Pilot Control
 *
 * Tests the complete flow: Intent → Aircraft Validation → DiscoIO dispatch.
 * DiscoIO is initialised in send-only mode (no DCS connection required for tests).
 */
class Mode1IntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue>             uiQueue_;
    std::unique_ptr<disco_io::DiscoIO>        discoIO_;
    std::unique_ptr<F4EModule>                aircraft_;
    std::unique_ptr<DirectControlMode>        directMode_;

    void SetUp() override {
        uiQueue_  = std::make_unique<UIEventQueue>();
        aircraft_ = std::make_unique<F4EModule>();

        // Initialise disco-io in send-only mode so we can query the registry
        // without binding port 7779 (no DCS running during tests).
        discoIO_ = std::make_unique<disco_io::DiscoIO>();
        disco_io::DiscoIO::Config cfg;
        cfg.data_dir        = FindDataDir("data");
        cfg.aircraft        = "F-4E";
        cfg.receive_enabled = false;

        if (!discoIO_->init(cfg)) {
            // If the JSON isn't found (unusual test environment), fall back to
            // nullptr so all non-registry tests still pass.
            discoIO_.reset();
        }

        directMode_ = std::make_unique<DirectControlMode>(
            discoIO_.get(), aircraft_.get());
    }

    // Walk up from cwd to find the data directory.
    std::string FindDataDir(const std::string& relativePath) {
        fs::path current = fs::current_path();
        for (int i = 0; i < 8; ++i) {
            fs::path candidate = current / relativePath;
            if (fs::exists(candidate)) return candidate.string();
            if (!current.has_parent_path()) break;
            current = current.parent_path();
        }
        return relativePath;
    }

    // Helper to create a CommandIntent
    CommandIntent CreateControlIntent(const std::string& controlName,
                                     const std::string& position) {
        CommandIntent intent;
        intent.command_name = controlName;
        intent.parameters["position"] = position;
        intent.confidence = 1.0f;
        return intent;
    }
};

// ============================================================================
// Basic Functionality Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, ModeName) {
    EXPECT_EQ(directMode_->GetModeName(), "direct_control");
}

TEST_F(Mode1IntegrationTest, CanHandleCommandIntents) {
    CommandIntent intent;
    intent.command_name = "gear";
    EXPECT_TRUE(directMode_->CanHandle(intent));
}

TEST_F(Mode1IntegrationTest, CannotHandleQueryIntents) {
    QueryIntent intent;
    EXPECT_FALSE(directMode_->CanHandle(intent));
}

// ============================================================================
// Aircraft Control Validation Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, ValidatesGearControl) {
    auto intent = CreateControlIntent("gear", "DOWN");
    EXPECT_TRUE(directMode_->HandleIntent(intent));
}

TEST_F(Mode1IntegrationTest, ValidatesFlapsControl) {
    auto intent = CreateControlIntent("flaps", "FULL");
    EXPECT_TRUE(directMode_->HandleIntent(intent));
}

TEST_F(Mode1IntegrationTest, RejectsInvalidControl) {
    auto intent = CreateControlIntent("nonexistent_control", "INVALID");
    EXPECT_FALSE(directMode_->HandleIntent(intent));
}

TEST_F(Mode1IntegrationTest, RejectsInvalidPosition) {
    auto intent = CreateControlIntent("gear", "INVALID_POSITION");
    EXPECT_FALSE(directMode_->HandleIntent(intent));
}

// ============================================================================
// Control Registry Integration Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, RegistryHasRequiredActions) {
    if (!discoIO_) {
        GTEST_SKIP() << "DiscoIO registry not available (JSON not found)";
    }

    // These actions MUST exist in F-4E.json for Mode 1 to function
    const std::vector<std::string> requiredActions = {
        "GEAR_DOWN",
        "GEAR_UP",
        "FLAPS_UP",
        "FLAPS_HALF",
        "FLAPS_FULL",
        "SPEED_BRAKE_OUT",
        "SPEED_BRAKE_IN",
        "MASTER_ARM_ARM",
        "MASTER_ARM_SAFE",
        "HOOK_DOWN",
        "HOOK_UP"
    };

    for (const auto& actionName : requiredActions) {
        const auto* action = discoIO_->registry().findAction(actionName);
        EXPECT_NE(action, nullptr)
            << "Registry missing required action: " << actionName;
        if (action) {
            EXPECT_FALSE(action->steps.empty())
                << "Action " << actionName << " has no steps";
        }
    }
}

// ============================================================================
// End-to-End Control Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, GearDownEndToEnd) {
    auto intent = CreateControlIntent("gear", "DOWN");
    bool handled = directMode_->HandleIntent(intent);
    std::string response = directMode_->GenerateResponse(intent);

    EXPECT_TRUE(handled);
    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("gear"), std::string::npos);
}

TEST_F(Mode1IntegrationTest, FlapsFullEndToEnd) {
    auto intent = CreateControlIntent("flaps", "FULL");
    bool handled = directMode_->HandleIntent(intent);
    std::string response = directMode_->GenerateResponse(intent);

    EXPECT_TRUE(handled);
    EXPECT_FALSE(response.empty());
    EXPECT_NE(response.find("flaps"), std::string::npos);
}

TEST_F(Mode1IntegrationTest, MasterArmOnEndToEnd) {
    auto intent = CreateControlIntent("master_arm", "ARM");
    bool handled = directMode_->HandleIntent(intent);
    std::string response = directMode_->GenerateResponse(intent);

    EXPECT_TRUE(handled);
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("hot") != std::string::npos ||
                response.find("arm") != std::string::npos);
}

// ============================================================================
// Response Generation Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, GeneratesNaturalResponses) {
    const std::vector<std::pair<std::string, std::string>> controls = {
        {"gear", "DOWN"},
        {"gear", "UP"},
        {"flaps", "FULL"},
        {"hook", "DOWN"},
        {"speed_brake", "OUT"}
    };

    for (const auto& [control, position] : controls) {
        auto intent = CreateControlIntent(control, position);
        std::string response = directMode_->GenerateResponse(intent);

        EXPECT_FALSE(response.empty())
            << "No response for " << control << " " << position;

        bool hasPrefix = (response.find("Roger") != std::string::npos ||
                         response.find("Wilco") != std::string::npos ||
                         response.find("Copy")  != std::string::npos ||
                         response.find("Check") != std::string::npos);
        EXPECT_TRUE(hasPrefix)
            << "Response lacks confirmation prefix: " << response;
    }
}

// ============================================================================
// Aircraft Module Coverage Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, AllAircraftControlsHaveRegistryEntries) {
    if (!discoIO_) {
        GTEST_SKIP() << "DiscoIO registry not available (JSON not found)";
    }

    auto controls = aircraft_->GetControls();

    int missingActions = 0;
    for (const auto& ctrl : controls) {
        for (const auto& position : ctrl.validPositions) {
            // Try: {dcsbiosId}_{position} (e.g., GEAR_LEVER_DOWN)
            std::string action1 = ctrl.dcsbiosId + "_" + position;

            // Try simplified variant (strip _LEVER / _SWITCH / _SW / _HANDLE)
            std::string action2;
            for (const char* suffix : {"_LEVER", "_SWITCH", "_SW", "_HANDLE"}) {
                auto pos = ctrl.dcsbiosId.find(suffix);
                if (pos != std::string::npos) {
                    action2 = ctrl.dcsbiosId.substr(0, pos) + "_" + position;
                    break;
                }
            }

            bool found = (discoIO_->registry().findAction(action1) != nullptr) ||
                         (!action2.empty() && discoIO_->registry().findAction(action2) != nullptr);

            if (!found) {
                std::cerr << "[WARNING] No registry action for control: "
                          << ctrl.dcsbiosId << " position: " << position
                          << " (tried: " << action1;
                if (!action2.empty()) std::cerr << ", " << action2;
                std::cerr << ")\n";
                ++missingActions;
            }
        }
    }

    // Some controls may not yet have F-4E.json actions — threshold matches original
    EXPECT_LT(missingActions, 15)
        << "Too many controls missing registry entries: " << missingActions;
}
