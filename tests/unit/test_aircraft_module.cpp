#include <gtest/gtest.h>
#include "aircraft/aircraft_module.h"
#include "aircraft/f4e_module.h"

using namespace disco;

class AircraftModuleTest : public ::testing::Test {
protected:
    std::unique_ptr<F4EModule> f4e_;
    
    void SetUp() override {
        f4e_ = std::make_unique<F4EModule>();  // No DCS dependency in unit tests
    }
};

TEST_F(AircraftModuleTest, Identification) {
    EXPECT_EQ(f4e_->GetAircraftName(), "F-4E Phantom II");
    EXPECT_EQ(f4e_->GetVariant(), "F-4E");
    EXPECT_EQ(f4e_->GetModuleId(), "f4e");
}

TEST_F(AircraftModuleTest, ControlsInitialized) {
    auto controls = f4e_->GetControls();
    
    EXPECT_GT(controls.size(), 0);
    
    // Check for essential controls
    bool hasGear = false;
    bool hasFlaps = false;
    bool hasMasterArm = false;
    
    for (const auto& ctrl : controls) {
        if (ctrl.name == "gear") hasGear = true;
        if (ctrl.name == "flaps") hasFlaps = true;
        if (ctrl.name == "master_arm") hasMasterArm = true;
    }
    
    EXPECT_TRUE(hasGear) << "F-4E should have gear control";
    EXPECT_TRUE(hasFlaps) << "F-4E should have flaps control";
    EXPECT_TRUE(hasMasterArm) << "F-4E should have master arm control";
}

TEST_F(AircraftModuleTest, WeaponsInitialized) {
    auto weapons = f4e_->GetWeapons();
    
    EXPECT_GT(weapons.size(), 0);
    
    // Check for F-4E weapons
    bool hasSparrow = false;
    bool hasSidewinder = false;
    bool hasVulcan = false;
    
    for (const auto& wpn : weapons) {
        if (wpn.name.find("Sparrow") != std::string::npos) hasSparrow = true;
        if (wpn.name.find("Sidewinder") != std::string::npos) hasSidewinder = true;
        if (wpn.name.find("Vulcan") != std::string::npos) hasVulcan = true;
    }
    
    EXPECT_TRUE(hasSparrow) << "F-4E should have AIM-7 Sparrow";
    EXPECT_TRUE(hasSidewinder) << "F-4E should have AIM-9 Sidewinder";
    EXPECT_TRUE(hasVulcan) << "F-4E should have M61 Vulcan cannon";
}

TEST_F(AircraftModuleTest, SequencesDefined) {
    auto sequences = f4e_->GetSequences();
    
    EXPECT_GT(sequences.size(), 0);
    
    // Check for common sequences
    bool hasColdStart = false;
    bool hasLanding = false;
    
    for (const auto& seq : sequences) {
        if (seq.name.find("Cold Start") != std::string::npos) hasColdStart = true;
        if (seq.name.find("Landing") != std::string::npos) hasLanding = true;
    }
    
    EXPECT_TRUE(hasColdStart) << "F-4E should have cold start sequence";
    EXPECT_TRUE(hasLanding) << "F-4E should have landing sequence";
}

TEST_F(AircraftModuleTest, ChecklistsDefined) {
    auto checklists = f4e_->GetChecklists();
    
    EXPECT_GT(checklists.size(), 0);
    
    // Check for standard checklists
    bool hasPreFlight = false;
    bool hasEngineStart = false;
    
    for (const auto& cl : checklists) {
        if (cl.name.find("Pre-Flight") != std::string::npos) hasPreFlight = true;
        if (cl.name.find("Engine Start") != std::string::npos) hasEngineStart = true;
    }
    
    EXPECT_TRUE(hasPreFlight) << "F-4E should have pre-flight checklist";
    EXPECT_TRUE(hasEngineStart) << "F-4E should have engine start checklist";
}

TEST_F(AircraftModuleTest, HasControl) {
    EXPECT_TRUE(f4e_->HasControl("gear"));
    EXPECT_TRUE(f4e_->HasControl("flaps"));
    EXPECT_TRUE(f4e_->HasControl("master_arm"));
    
    EXPECT_FALSE(f4e_->HasControl("nonexistent_control"));
}

TEST_F(AircraftModuleTest, ValidateControl) {
    // Valid controls and positions should return true
    EXPECT_TRUE(f4e_->ValidateControl("gear", "DOWN"));
    EXPECT_TRUE(f4e_->ValidateControl("flaps", "FULL"));
}

TEST_F(AircraftModuleTest, ValidateInvalidControl) {
    EXPECT_FALSE(f4e_->ValidateControl("nonexistent", "DOWN"));
}

TEST_F(AircraftModuleTest, ValidateInvalidPosition) {
    // Invalid position for gear
    EXPECT_FALSE(f4e_->ValidateControl("gear", "INVALID_POSITION"));
}

TEST_F(AircraftModuleTest, GetDcsBiosId) {
    EXPECT_EQ(f4e_->GetDcsBiosId("gear"), "GEAR");
    EXPECT_EQ(f4e_->GetDcsBiosId("flaps"), "FLAPS");
    EXPECT_TRUE(f4e_->GetDcsBiosId("nonexistent").empty());
}

TEST_F(AircraftModuleTest, ValidPositions) {
    auto controls = f4e_->GetControls();
    
    // Find gear control and verify positions
    bool gearFound = false;
    for (const auto& ctrl : controls) {
        if (ctrl.name == "gear") {
            gearFound = true;
            EXPECT_EQ(ctrl.validPositions.size(), 2);
            EXPECT_TRUE(std::find(ctrl.validPositions.begin(), 
                                 ctrl.validPositions.end(), 
                                 "UP") != ctrl.validPositions.end());
            EXPECT_TRUE(std::find(ctrl.validPositions.begin(), 
                                 ctrl.validPositions.end(), 
                                 "DOWN") != ctrl.validPositions.end());
            break;
        }
    }
    ASSERT_TRUE(gearFound) << "gear control not found in F-4E controls";
}

TEST_F(AircraftModuleTest, ControlDescriptions) {
    auto controls = f4e_->GetControls();
    
    // All controls should have descriptions
    for (const auto& ctrl : controls) {
        EXPECT_FALSE(ctrl.description.empty()) 
            << "Control " << ctrl.name << " should have a description";
        EXPECT_FALSE(ctrl.dcsbiosId.empty())
            << "Control " << ctrl.name << " should have DCS-BIOS ID";
    }
}

TEST_F(AircraftModuleTest, WeaponQuantities) {
    auto weapons = f4e_->GetWeapons();
    
    for (const auto& wpn : weapons) {
        // All weapons should have valid quantities
        EXPECT_GE(wpn.quantity, 0);
        EXPECT_GE(wpn.maxQuantity, 0);
        EXPECT_LE(wpn.quantity, wpn.maxQuantity);
    }
}

TEST_F(AircraftModuleTest, PatternsPath) {
    std::string path = f4e_->GetPatternsPath();
    
    EXPECT_FALSE(path.empty());
    EXPECT_TRUE(path.find("f4e") != std::string::npos);
    EXPECT_TRUE(path.find(".json") != std::string::npos);
}

TEST_F(AircraftModuleTest, Features) {
    EXPECT_TRUE(f4e_->SupportsFeature("radar"));
    EXPECT_TRUE(f4e_->SupportsFeature("rwr"));
    EXPECT_TRUE(f4e_->SupportsFeature("sparrow"));
    EXPECT_TRUE(f4e_->SupportsFeature("sidewinder"));
    
    EXPECT_FALSE(f4e_->SupportsFeature("phoenix"));  // F-14 only
    EXPECT_FALSE(f4e_->SupportsFeature("ski_jump"));  // Harrier only
}

TEST_F(AircraftModuleTest, StateQuery) {
    // Without DCS connection, should return placeholder
    std::string status = f4e_->GetStateInfo("status");
    EXPECT_FALSE(status.empty());
}

// Test the aircraft factory
class AircraftFactoryTest : public ::testing::Test {
};

TEST_F(AircraftFactoryTest, CreateF4E) {
    auto aircraft = AircraftFactory::Create("F-4E");
    ASSERT_NE(aircraft, nullptr);
    EXPECT_EQ(aircraft->GetModuleId(), "f4e");
}

TEST_F(AircraftFactoryTest, CreateCaseInsensitive) {
    auto aircraft1 = AircraftFactory::Create("f4e");
    auto aircraft2 = AircraftFactory::Create("F-4E");
    auto aircraft3 = AircraftFactory::Create("F4E");
    
    ASSERT_NE(aircraft1, nullptr);
    ASSERT_NE(aircraft2, nullptr);
    ASSERT_NE(aircraft3, nullptr);
    
    EXPECT_EQ(aircraft1->GetModuleId(), "f4e");
    EXPECT_EQ(aircraft2->GetModuleId(), "f4e");
    EXPECT_EQ(aircraft3->GetModuleId(), "f4e");
}

TEST_F(AircraftFactoryTest, CreateUnsupported) {
    auto aircraft = AircraftFactory::Create("F-15C");  // Not implemented yet
    EXPECT_EQ(aircraft, nullptr);
}

TEST_F(AircraftFactoryTest, SupportedAircraft) {
    auto supported = AircraftFactory::GetSupportedAircraft();
    
    EXPECT_GT(supported.size(), 0);
    
    // Should include F-4E
    bool hasF4E = false;
    for (const auto& name : supported) {
        if (name.find("F-4E") != std::string::npos) {
            hasF4E = true;
            break;
        }
    }
    
    EXPECT_TRUE(hasF4E);
}

TEST_F(AircraftFactoryTest, IsSupported) {
    EXPECT_TRUE(AircraftFactory::IsSupported("F-4E"));
    EXPECT_TRUE(AircraftFactory::IsSupported("f4e"));
    
    EXPECT_FALSE(AircraftFactory::IsSupported("B-52"));
    EXPECT_FALSE(AircraftFactory::IsSupported(""));
}
