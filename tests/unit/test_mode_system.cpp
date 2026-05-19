#include <gtest/gtest.h>
#include "modes/mode_handler.h"
#include "modes/direct_control_mode.h"
#include "aircraft/f4e_module.h"
#include "disco_io.h"

using namespace disco;

// Test fixture that provides a real DiscoIO in send-only mode (no receive thread).
// This allows DirectControlMode to actually dispatch commands without DCS running.
class DirectControlModeTest : public ::testing::Test {
protected:
    std::unique_ptr<F4EModule> f4e_;
    std::unique_ptr<disco_io::DiscoIO> discoIO_;
    std::unique_ptr<DirectControlMode> mode_;

    void SetUp() override {
        f4e_ = std::make_unique<F4EModule>();

        // Create DiscoIO in send-only mode (receive_enabled = false)
        // This allows command() to work without needing a DCS connection
        discoIO_ = std::make_unique<disco_io::DiscoIO>();
        disco_io::DiscoIO::Config cfg;
        cfg.data_dir = "data";
        cfg.aircraft = "F-4E";
        cfg.receive_enabled = false;  // Send-only mode

        if (!discoIO_->init(cfg)) {
            GTEST_SKIP() << "Cannot init DiscoIO (F-4E.json not found)";
        }

        mode_ = std::make_unique<DirectControlMode>(discoIO_.get(), f4e_.get());
    }
};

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
    disco_io::DiscoIO discoIO;
    disco_io::DiscoIO::Config cfg;
    cfg.data_dir = "data";
    cfg.aircraft = "F-4E";
    cfg.receive_enabled = false;

    if (!discoIO.init(cfg)) {
        GTEST_SKIP() << "Cannot init DiscoIO (F-4E.json not found)";
    }

    ModeController controller;
    auto mode = std::make_unique<DirectControlMode>(&discoIO, &f4e);
    controller.RegisterMode("direct_control", std::move(mode));
    auto intent = std::make_unique<CommandIntent>();
    intent->command_name = "gear";
    intent->parameters = {{"position", "DOWN"}};
    EXPECT_TRUE(controller.HandleIntent(*intent));
}
