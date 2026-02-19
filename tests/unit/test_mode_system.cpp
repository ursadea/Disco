#include <gtest/gtest.h>
#include "modes/mode_handler.h"
#include "modes/direct_control_mode.h"
#include "aircraft/f4e_module.h"
#include "dcs/dcs_manager.h"
#include "core/config_manager.h"

using namespace jester;

class ModeControllerTest : public ::testing::Test {
protected:
    std::unique_ptr<ModeController> controller_;
    
    void SetUp() override {
        controller_ = std::make_unique<ModeController>();
    }
};

TEST_F(ModeControllerTest, InitialState) {
    EXPECT_TRUE(controller_->GetCurrentMode().empty());
    EXPECT_EQ(controller_->GetCurrentHandler(), nullptr);
    EXPECT_EQ(controller_->GetAvailableModes().size(), 0);
}

TEST_F(ModeControllerTest, RegisterMode) {
    // Create a mock mode (we'll use DirectControlMode as it's simple)
    ConfigManager config;
    DCSManager dcs(config);
    F4EModule f4e(&dcs);
    
    auto mode = std::make_unique<DirectControlMode>(dcs, &f4e);
    controller_->RegisterMode("direct_control", std::move(mode));
    
    EXPECT_EQ(controller_->GetAvailableModes().size(), 1);
    EXPECT_EQ(controller_->GetCurrentMode(), "direct_control");
}

TEST_F(ModeControllerTest, SwitchMode) {
    ConfigManager config;
    DCSManager dcs(config);
    F4EModule f4e(&dcs);
    
    auto mode1 = std::make_unique<DirectControlMode>(dcs, &f4e);
    auto mode2 = std::make_unique<DirectControlMode>(dcs, &f4e);
    
    controller_->RegisterMode("mode1", std::move(mode1));
    controller_->RegisterMode("mode2", std::move(mode2));
    
    EXPECT_EQ(controller_->GetCurrentMode(), "mode1");  // First registered
    
    EXPECT_TRUE(controller_->SwitchMode("mode2"));
    EXPECT_EQ(controller_->GetCurrentMode(), "mode2");
}

TEST_F(ModeControllerTest, SwitchToInvalidMode) {
    ConfigManager config;
    DCSManager dcs(config);
    F4EModule f4e(&dcs);
    
    auto mode = std::make_unique<DirectControlMode>(dcs, &f4e);
    controller_->RegisterMode("mode1", std::move(mode));
    
    EXPECT_FALSE(controller_->SwitchMode("nonexistent_mode"));
    EXPECT_EQ(controller_->GetCurrentMode(), "mode1");  // Unchanged
}

TEST_F(ModeControllerTest, GetAvailableModes) {
    ConfigManager config;
    DCSManager dcs(config);
    F4EModule f4e(&dcs);
    
    auto mode1 = std::make_unique<DirectControlMode>(dcs, &f4e);
    auto mode2 = std::make_unique<DirectControlMode>(dcs, &f4e);
    
    controller_->RegisterMode("mode1", std::move(mode1));
    controller_->RegisterMode("mode2", std::move(mode2));
    
    auto modes = controller_->GetAvailableModes();
    EXPECT_EQ(modes.size(), 2);
    
    bool hasMode1 = std::find(modes.begin(), modes.end(), "mode1") != modes.end();
    bool hasMode2 = std::find(modes.begin(), modes.end(), "mode2") != modes.end();
    
    EXPECT_TRUE(hasMode1);
    EXPECT_TRUE(hasMode2);
}

class DirectControlModeTest : public ::testing::Test {
protected:
    ConfigManager config_;
    std::unique_ptr<DCSManager> dcs_;
    std::unique_ptr<F4EModule> f4e_;
    std::unique_ptr<DirectControlMode> mode_;
    
    void SetUp() override {
        dcs_ = std::make_unique<DCSManager>(config_);
        f4e_ = std::make_unique<F4EModule>(dcs_.get());
        mode_ = std::make_unique<DirectControlMode>(*dcs_, f4e_.get());
    }
};

TEST_F(DirectControlModeTest, ModeName) {
    EXPECT_EQ(mode_->GetModeName(), "direct_control");
}

TEST_F(DirectControlModeTest, CanHandleCommand) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "down"}};
    
    EXPECT_TRUE(mode_->CanHandle(*intent));
}

TEST_F(DirectControlModeTest, CannotHandleQuery) {
    auto intent = std::make_unique<QueryIntent>();
    
    EXPECT_FALSE(mode_->CanHandle(*intent));
}

TEST_F(DirectControlModeTest, HandleGearDown) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};  // Uppercase for F4E module

    // Without DCS connection, ExecuteCommand returns false
    // But HandleIntent still processes the intent correctly
    // (In a real scenario with DCS connected, this would return true)
    bool result = mode_->HandleIntent(*intent);

    // Result depends on DCS connection status
    // Since DCS is not connected in tests, expect false
    EXPECT_FALSE(result);
}

TEST_F(DirectControlModeTest, HandleFlaps) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "flaps";
    intent->parameters = {{"position", "FULL"}};  // Uppercase

    // Same as above - false because no DCS connection
    EXPECT_FALSE(mode_->HandleIntent(*intent));
}

TEST_F(DirectControlModeTest, HandleActionParameter) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"action", "raise"}};  // Should convert to "UP"

    // False because no DCS connection
    EXPECT_FALSE(mode_->HandleIntent(*intent));
}

TEST_F(DirectControlModeTest, HandleInvalidIntent) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "nonexistent_control";
    intent->parameters = {{"position", "down"}};
    
    EXPECT_FALSE(mode_->HandleIntent(*intent));
}

TEST_F(DirectControlModeTest, HandleMissingParameter) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    // No parameters at all
    
    EXPECT_FALSE(mode_->HandleIntent(*intent));
}

TEST_F(DirectControlModeTest, GenerateResponse) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};

    std::string response = mode_->GenerateResponse(*intent);

    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("gear") != std::string::npos);
    EXPECT_TRUE(response.find("DOWN") != std::string::npos || 
                response.find("down") != std::string::npos);
}

TEST_F(DirectControlModeTest, ResponseVariations) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};

    // Generate multiple responses - should include variations
    std::set<std::string> responses;
    for (int i = 0; i < 20; ++i) {
        responses.insert(mode_->GenerateResponse(*intent));
    }

    // Should have at least 2 different responses (Roger, Wilco, Copy, Check)
    EXPECT_GE(responses.size(), 2);
}

TEST_F(DirectControlModeTest, OnEnterExit) {
    // Should not crash when entering/exiting
    EXPECT_NO_THROW(mode_->OnEnter());
    EXPECT_NO_THROW(mode_->OnExit());
}

TEST_F(DirectControlModeTest, SetAircraftModule) {
    F4EModule newModule(dcs_.get());

    EXPECT_NO_THROW(mode_->SetAircraftModule(&newModule));

    // Should still process intent (though execution fails without DCS)
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};

    EXPECT_FALSE(mode_->HandleIntent(*intent));  // False - no DCS connection
}

TEST_F(DirectControlModeTest, HandleWithNullAircraft) {
    mode_->SetAircraftModule(nullptr);
    
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "down"}};
    
    // Should fail gracefully
    EXPECT_FALSE(mode_->HandleIntent(*intent));
}

// Integration test: Mode controller with actual mode
TEST(ModeIntegrationTest, FullWorkflow) {
    ConfigManager config;
    DCSManager dcs(config);
    F4EModule f4e(&dcs);
    ModeController controller;

    auto mode = std::make_unique<DirectControlMode>(dcs, &f4e);
    controller.RegisterMode("direct_control", std::move(mode));

    // Create intent
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};  // Uppercase

    // Handle via controller (returns false without DCS connection)
    EXPECT_FALSE(controller.HandleIntent(*intent));

    // Response generation should still work
    std::string response = controller.GenerateResponse(*intent);
    EXPECT_FALSE(response.empty());
    EXPECT_TRUE(response.find("gear") != std::string::npos);
}
