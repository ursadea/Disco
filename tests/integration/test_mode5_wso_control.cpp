#include <gtest/gtest.h>
#include "modes/wso_control_mode.h"
#include "conversation/intent.h"
#include "conversation/IntentResult.h"
#include "conversation/PhraseResolver.h"
#include "ui/ui_event_queue.h"
#include "disco_io.h"
#include <filesystem>

using namespace disco;
namespace fs = std::filesystem;

/**
 * @brief Integration test for Mode 5: Direct WSO/RIO Control
 *
 * Tests the full flow: Intent → WSOControlMode validation → DiscoIO dispatch.
 * DiscoIO is initialised in send-only mode (no DCS connection required).
 * PhraseResolver tests verify the WSO intent entries in f4e_intents.json.
 */
class Mode5WSOControlTest : public ::testing::Test {
protected:
    std::unique_ptr<UIEventQueue>      uiQueue_;
    std::unique_ptr<disco_io::DiscoIO> discoIO_;
    std::unique_ptr<WSOControlMode>    wsoMode_;

    void SetUp() override {
        uiQueue_ = std::make_unique<UIEventQueue>();

        discoIO_ = std::make_unique<disco_io::DiscoIO>();
        disco_io::DiscoIO::Config cfg;
        cfg.data_dir        = FindDataDir("data");
        cfg.aircraft        = "F-4E";
        cfg.receive_enabled = false;

        if (!discoIO_->init(cfg)) {
            discoIO_.reset();  // null-safe; mode validates without dispatching
        }

        wsoMode_ = std::make_unique<WSOControlMode>(discoIO_.get());
    }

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

    // Build a CommandIntent for a WSO control
    CommandIntent MakeIntent(const std::string& controlName,
                             const std::string& value) {
        CommandIntent intent;
        intent.command_name = controlName;
        intent.parameters["position"] = value;
        intent.confidence = 1.0f;
        return intent;
    }
};

// =============================================================================
//  Basic mode properties
// =============================================================================

TEST_F(Mode5WSOControlTest, ModeName) {
    EXPECT_EQ(wsoMode_->GetModeName(), "wso_control");
}

TEST_F(Mode5WSOControlTest, CanHandleCommandIntents) {
    CommandIntent intent;
    intent.command_name = "wso_radar_power";
    EXPECT_TRUE(wsoMode_->CanHandle(intent));
}

TEST_F(Mode5WSOControlTest, CannotHandleQueryIntents) {
    QueryIntent intent;
    EXPECT_FALSE(wsoMode_->CanHandle(intent));
}

// =============================================================================
//  Control table completeness
// =============================================================================

TEST_F(Mode5WSOControlTest, ControlTableContainsAllRequiredSystems) {
    const auto& controls = wsoMode_->GetControls();

    const std::vector<std::string> required = {
        "wso_radar_power",
        "wso_radar_mode",
        "wso_radar_range",
        "wso_tacan_mode",
        "wso_ecm_power",
        "wso_chaff",
        "wso_flare",
        "wso_countermeasures",
        "wso_iff_master",
        "wso_ins_mode"
    };

    for (const auto& name : required) {
        EXPECT_NE(controls.find(name), controls.end())
            << "Control table missing: " << name;
    }
}

// =============================================================================
//  Radar power control
// =============================================================================

TEST_F(Mode5WSOControlTest, RadarOperate) {
    auto intent = MakeIntent("wso_radar_power", "OPR");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_FALSE(resp.empty());
    EXPECT_NE(resp.find("operating"), std::string::npos)
        << "Expected 'operating' in response: " << resp;
}

TEST_F(Mode5WSOControlTest, RadarStandby) {
    auto intent = MakeIntent("wso_radar_power", "STANDBY");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("standby"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, RadarOff) {
    auto intent = MakeIntent("wso_radar_power", "OFF");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, RadarTest) {
    auto intent = MakeIntent("wso_radar_power", "TEST");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, RadarEmergency) {
    auto intent = MakeIntent("wso_radar_power", "EMERGENCY");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, RadarPowerRejectsInvalidValue) {
    auto intent = MakeIntent("wso_radar_power", "INVALID");
    EXPECT_FALSE(wsoMode_->HandleIntent(intent));
}

// =============================================================================
//  Radar mode control
// =============================================================================

TEST_F(Mode5WSOControlTest, RadarModePD) {
    auto intent = MakeIntent("wso_radar_mode", "PD_SEARCH");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("Doppler"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, RadarModeTrack) {
    auto intent = MakeIntent("wso_radar_mode", "TRACK");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, RadarModeMap) {
    auto intent = MakeIntent("wso_radar_mode", "MAP");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

// =============================================================================
//  TACAN control
// =============================================================================

TEST_F(Mode5WSOControlTest, TacanReceive) {
    auto intent = MakeIntent("wso_tacan_mode", "REC");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("receive"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, TacanTransmitReceive) {
    auto intent = MakeIntent("wso_tacan_mode", "TR");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, TacanAirToAir) {
    auto intent = MakeIntent("wso_tacan_mode", "AA");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("air"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, TacanOff) {
    auto intent = MakeIntent("wso_tacan_mode", "OFF");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

// =============================================================================
//  ECM control
// =============================================================================

TEST_F(Mode5WSOControlTest, EcmOn) {
    auto intent = MakeIntent("wso_ecm_power", "OPR");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("active"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, EcmOff) {
    auto intent = MakeIntent("wso_ecm_power", "OFF");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
}

// =============================================================================
//  Countermeasures
// =============================================================================

TEST_F(Mode5WSOControlTest, ChaffDispense) {
    auto intent = MakeIntent("wso_chaff", "DISPENSE");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("Chaff"), std::string::npos)
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, FlareDispense) {
    auto intent = MakeIntent("wso_flare", "DISPENSE");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("lare"), std::string::npos)  // "Flares"
        << "Response: " << resp;
}

TEST_F(Mode5WSOControlTest, CountermeasuresGo) {
    auto intent = MakeIntent("wso_countermeasures", "GO");
    EXPECT_TRUE(wsoMode_->HandleIntent(intent));
    std::string resp = wsoMode_->GenerateResponse(intent);
    EXPECT_NE(resp.find("go"), std::string::npos)
        << "Response: " << resp;
}

// =============================================================================
//  Edge cases
// =============================================================================

TEST_F(Mode5WSOControlTest, RejectsUnknownControl) {
    auto intent = MakeIntent("wso_nonexistent_system", "ON");
    EXPECT_FALSE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, RejectsMissingValue) {
    CommandIntent intent;
    intent.command_name = "wso_radar_power";
    // No parameters set
    EXPECT_FALSE(wsoMode_->HandleIntent(intent));
}

TEST_F(Mode5WSOControlTest, HandlesPilotControlNameGracefully) {
    // Pilot-side control names must not match the WSO table
    auto intent = MakeIntent("gear", "DOWN");
    EXPECT_FALSE(wsoMode_->HandleIntent(intent));
}

// =============================================================================
//  Response generation
// =============================================================================

TEST_F(Mode5WSOControlTest, AllControlsProduceNonEmptyResponses) {
    const std::vector<std::pair<std::string, std::string>> tests = {
        {"wso_radar_power",   "OPR"},
        {"wso_radar_power",   "STANDBY"},
        {"wso_radar_power",   "OFF"},
        {"wso_radar_mode",    "PD_SEARCH"},
        {"wso_radar_mode",    "TRACK"},
        {"wso_tacan_mode",    "REC"},
        {"wso_tacan_mode",    "TR"},
        {"wso_ecm_power",     "OPR"},
        {"wso_ecm_power",     "OFF"},
        {"wso_chaff",         "DISPENSE"},
        {"wso_flare",         "DISPENSE"},
        {"wso_countermeasures", "GO"},
        {"wso_iff_master",    "NORMAL"},
        {"wso_ins_mode",      "NAV"}
    };

    for (const auto& [ctrl, val] : tests) {
        auto intent = MakeIntent(ctrl, val);
        std::string resp = wsoMode_->GenerateResponse(intent);
        EXPECT_FALSE(resp.empty())
            << "Empty response for " << ctrl << " = " << val;
    }
}

// =============================================================================
//  PhraseResolver integration — WSO intents load from f4e_intents.json
// =============================================================================

class Mode5PhraseResolverTest : public ::testing::Test {
protected:
    PhraseResolver resolver_;

    void SetUp() override {
        std::string dataDir = FindDataDir("data");
        std::string path = (fs::path(dataDir) / "intents" / "f4e_intents.json").string();
        if (!resolver_.LoadFromFile(path)) {
            GTEST_SKIP() << "f4e_intents.json not found — skipping phrase tests";
        }
    }

    std::string FindDataDir(const std::string& rel) {
        fs::path current = fs::current_path();
        for (int i = 0; i < 8; ++i) {
            auto c = current / rel;
            if (fs::exists(c)) return c.string();
            if (!current.has_parent_path()) break;
            current = current.parent_path();
        }
        return rel;
    }
};

TEST_F(Mode5PhraseResolverTest, RadarOperateResolvesToWSOControl) {
    auto result = resolver_.Resolve("wso radar operate");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_radar_power");
    EXPECT_EQ(result.controlValue, "OPR");
}

TEST_F(Mode5PhraseResolverTest, RadarStandbyResolves) {
    auto result = resolver_.Resolve("wso radar standby");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_radar_power");
    EXPECT_EQ(result.controlValue, "STANDBY");
}

TEST_F(Mode5PhraseResolverTest, PulseDopplerResolves) {
    auto result = resolver_.Resolve("pulse doppler");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_radar_mode");
}

TEST_F(Mode5PhraseResolverTest, TacanReceiveResolves) {
    auto result = resolver_.Resolve("TACAN receive");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_tacan_mode");
    EXPECT_EQ(result.controlValue, "REC");
}

TEST_F(Mode5PhraseResolverTest, ECMOnResolves) {
    auto result = resolver_.Resolve("ECM on");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_ecm_power");
    EXPECT_EQ(result.controlValue, "OPR");
}

TEST_F(Mode5PhraseResolverTest, DispenseChaffResolves) {
    auto result = resolver_.Resolve("dispense chaff");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_chaff");
}

TEST_F(Mode5PhraseResolverTest, FlareNowResolves) {
    auto result = resolver_.Resolve("flare now");
    EXPECT_EQ(result.type, IntentType::WSOControl);
    EXPECT_EQ(result.controlId, "wso_flare");
}
