#include <gtest/gtest.h>
#include "modes/mode_handler.h"
#include "modes/direct_control_mode.h"
#include "aircraft/f4e_module.h"

using namespace disco;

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
}

TEST_F(ModeControllerTest, RegisterMode) {
    F4EModule f4e;
    auto mode = std::make_unique<DirectControlMode>(nullptr, &f4e);
    controller_->RegisterMode("direct_control", std::move(mode));
    EXPECT_EQ(controller_->GetAvailableModes().size(), 1);
}

class DirectControlModeTest : public ::testing::Test {
protected:
    std::unique_ptr<F4EModule> f4e_;
    std::unique_ptr<DirectControlMode> mode_;
    void SetUp() override {
        f4e_  = std::make_unique<F4EModule>();
        mode_ = std::make_unique<DirectControlMode>(nullptr, f4e_.get());
    }
};

TEST_F(DirectControlModeTest, ModeName) {
    EXPECT_EQ(mode_->GetModeName(), "direct_control");
}

TEST_F(DirectControlModeTest, HandleGearDown) {
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};
    EXPECT_TRUE(mode_->HandleIntent(*intent));
}

TEST(ModeIntegrationTest, FullWorkflow) {
    F4EModule f4e;
    ModeController controller;
    auto mode = std::make_unique<DirectControlMode>(nullptr, &f4e);
    controller.RegisterMode("direct_control", std::move(mode));
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};
    EXPECT_TRUE(controller.HandleIntent(*intent));
}
