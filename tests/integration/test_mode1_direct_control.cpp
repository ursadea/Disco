#include <gtest/gtest.h>
#include "modes/direct_control_mode.h"
#include "aircraft/f4e_module.h"
#include "dcs/DiscoExportInterface.h"
#include "dcs/DiscoCommandTable.h"
#include "conversation/intent.h"
#include "ui/ui_event_queue.h"
#include <filesystem>

using namespace disco;
namespace fs = std::filesystem;

/**
 * @brief Integration test for Mode 1: Direct Pilot Control
 * 
 * Tests the complete flow: Intent → Aircraft Validation → Command Table Lookup → DCS Send
 */
class Mode1IntegrationTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue> uiQueue_;
    std::unique_ptr<DiscoExportInterface> exportInterface_;
    std::unique_ptr<DiscoCommandTable> commandTable_;
    std::unique_ptr<F4EModule> aircraft_;
    std::unique_ptr<DirectControlMode> directMode_;
    
    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();
        
        // Create export interface (won't actually connect to DCS in tests)
        exportInterface_ = std::make_unique<DiscoExportInterface>(uiQueue_.get());
        
        // Load command table
        fs::path tablePath = FindDataFile("data/F4E_CommandTable.json");
        commandTable_ = std::make_unique<DiscoCommandTable>();
        bool loaded = commandTable_->LoadFromFile(tablePath.string());
        ASSERT_TRUE(loaded) << "Failed to load command table from: " << tablePath;
        
        // Create aircraft module
        aircraft_ = std::make_unique<F4EModule>();
        
        // Create DirectControlMode
        directMode_ = std::make_unique<DirectControlMode>(
            exportInterface_.get(), aircraft_.get(), commandTable_.get());
    }
    
    // Walk up from current directory to find data/ directory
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
    
    bool handled = directMode_->HandleIntent(intent);
    
    EXPECT_TRUE(handled);
}

TEST_F(Mode1IntegrationTest, ValidatesFlapsControl) {
    auto intent = CreateControlIntent("flaps", "FULL");
    
    bool handled = directMode_->HandleIntent(intent);
    
    EXPECT_TRUE(handled);
}

TEST_F(Mode1IntegrationTest, RejectsInvalidControl) {
    auto intent = CreateControlIntent("nonexistent_control", "INVALID");
    
    bool handled = directMode_->HandleIntent(intent);
    
    EXPECT_FALSE(handled);
}

TEST_F(Mode1IntegrationTest, RejectsInvalidPosition) {
    auto intent = CreateControlIntent("gear", "INVALID_POSITION");
    
    bool handled = directMode_->HandleIntent(intent);
    
    EXPECT_FALSE(handled);
}

// ============================================================================
// Command Table Integration Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, CommandTableHasRequiredActions) {
    // These actions MUST exist for Mode 1 to function
    std::vector<std::string> requiredActions = {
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
        auto action = commandTable_->FindAction(actionName);
        EXPECT_TRUE(action.has_value()) 
            << "Command table missing required action: " << actionName;

        if (action.has_value()) {
            EXPECT_GT(action->size(), 0) 
                << "Action " << actionName << " has no click commands";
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
    // Response should mention "gear" and "down"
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
    // Should mention "hot" or "armed"
    EXPECT_TRUE(response.find("hot") != std::string::npos || 
                response.find("arm") != std::string::npos);
}

// ============================================================================
// Response Generation Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, GeneratesNaturalResponses) {
    std::vector<std::pair<std::string, std::string>> controls = {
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
        
        // Response should contain one of the confirmation prefixes
        bool hasPrefix = (response.find("Roger") != std::string::npos ||
                         response.find("Wilco") != std::string::npos ||
                         response.find("Copy") != std::string::npos ||
                         response.find("Check") != std::string::npos);
        EXPECT_TRUE(hasPrefix) 
            << "Response lacks confirmation prefix: " << response;
    }
}

// ============================================================================
// Aircraft Module Coverage Tests
// ============================================================================

TEST_F(Mode1IntegrationTest, AllAircraftControlsHaveCommandTableEntries) {
    auto controls = aircraft_->GetControls();
    
    int missingActions = 0;
    for (const auto& ctrl : controls) {
        for (const auto& position : ctrl.validPositions) {
            // Try both naming patterns:
            // 1. {dcsbiosId}_{position} (e.g., GEAR_LEVER_DOWN)
            // 2. {simplified}_{position} (e.g., GEAR_DOWN)
            
            std::string action1 = ctrl.dcsbiosId + "_" + position;
            std::string action2;
            
            // Try to simplify dcsbiosId (GEAR_LEVER → GEAR)
            if (ctrl.dcsbiosId.find("_LEVER") != std::string::npos) {
                action2 = ctrl.dcsbiosId.substr(0, ctrl.dcsbiosId.find("_LEVER")) + "_" + position;
            } else if (ctrl.dcsbiosId.find("_SWITCH") != std::string::npos) {
                action2 = ctrl.dcsbiosId.substr(0, ctrl.dcsbiosId.find("_SWITCH")) + "_" + position;
            } else if (ctrl.dcsbiosId.find("_SW") != std::string::npos) {
                action2 = ctrl.dcsbiosId.substr(0, ctrl.dcsbiosId.find("_SW")) + "_" + position;
            } else if (ctrl.dcsbiosId.find("_HANDLE") != std::string::npos) {
                action2 = ctrl.dcsbiosId.substr(0, ctrl.dcsbiosId.find("_HANDLE")) + "_" + position;
            }
            
            auto actionFound1 = commandTable_->FindAction(action1);
            std::optional<CockpitAction> actionFound2;
            if (!action2.empty()) {
                actionFound2 = commandTable_->FindAction(action2);
            }

            if (!actionFound1.has_value() && !actionFound2.has_value()) {
                std::cerr << "[WARNING] No command table entry for control: " 
                         << ctrl.dcsbiosId << " position: " << position 
                         << " (tried: " << action1;
                if (!action2.empty()) {
                    std::cerr << ", " << action2;
                }
                std::cerr << ")\n";
                missingActions++;
            }
        }
    }
    
    // This is a WARNING test - some controls may not have DCS commands yet
    // Phase 4 work: Expand command table to cover all aircraft controls
    EXPECT_LT(missingActions, 15) 
        << "Too many controls missing command table entries. "
        << "Expected <15, got " << missingActions 
        << ". This is expected during Phase 4 - expand command table to fix.";
}
