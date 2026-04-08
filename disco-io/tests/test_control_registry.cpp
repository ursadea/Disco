// =============================================================================
// disco-io/tests/test_control_registry.cpp
// Unit tests for ControlRegistry — load F-4E.json, verify queries.
// =============================================================================

#include "control_registry.h"
#include "control_types.h"

#include <gtest/gtest.h>
#include <algorithm>
#include <string>
#include <vector>

using namespace disco_io;

// The data file is copied next to the binary by the CMake post-build command.
static const char* kJsonPath = "data/F-4E.json";

// =============================================================================
// Fixture — loads F-4E.json once per test suite
// =============================================================================
class ControlRegistryTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(reg_.load(kJsonPath))
            << "Failed to load " << kJsonPath
            << " — ensure the post-build copy ran correctly.";
    }

    ControlRegistry reg_;
};

// -----------------------------------------------------------------------------
// Basic load: known controls are present
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, LoadsExpectedControls)
{
    EXPECT_NE(reg_.find("MASTER_ARM_SW"), nullptr);
    EXPECT_NE(reg_.find("HUD_MODE"),      nullptr);
    EXPECT_NE(reg_.find("ALT_MSL_FT"),    nullptr);
    EXPECT_NE(reg_.find("IAS_KTS"),        nullptr);
    EXPECT_NE(reg_.find("_UPDATE_COUNTER"), nullptr);
    EXPECT_NE(reg_.find("_ACFT_NAME"),     nullptr);
}

// -----------------------------------------------------------------------------
// size() returns expected count
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, SizeMatchesJsonEntries)
{
    // F-4E.json has exactly 6 top-level entries
    EXPECT_EQ(reg_.size(), 6u);
}

// -----------------------------------------------------------------------------
// find() returns nullptr for unknown identifier
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, FindReturnsNullForUnknown)
{
    EXPECT_EQ(reg_.find("DOES_NOT_EXIST"), nullptr);
    EXPECT_EQ(reg_.find(""),               nullptr);
}

// -----------------------------------------------------------------------------
// MASTER_ARM_SW — field-level verification
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, MasterArmSwFields)
{
    const ControlDef* def = reg_.find("MASTER_ARM_SW");
    ASSERT_NE(def, nullptr);

    EXPECT_EQ(def->identifier,   "MASTER_ARM_SW");
    EXPECT_EQ(def->category,     "Weapons");
    EXPECT_EQ(def->control_type, "selector");

    // One input: set_state
    ASSERT_EQ(def->inputs.size(), 1u);
    EXPECT_EQ(def->inputs[0].interface_type, InputInterface::SetState);
    EXPECT_EQ(def->inputs[0].max_value, 1u);

    // One output: integer at 0x1000 (4096), mask 0x8000, shift 15
    ASSERT_EQ(def->outputs.size(), 1u);
    EXPECT_EQ(def->outputs[0].type,      OutputType::Integer);
    EXPECT_EQ(def->outputs[0].address,   static_cast<uint16_t>(4096));
    EXPECT_EQ(def->outputs[0].mask,      static_cast<uint16_t>(0x8000));
    EXPECT_EQ(def->outputs[0].shift_by,  static_cast<uint8_t>(15));
    EXPECT_EQ(def->outputs[0].max_value, static_cast<uint16_t>(1));
}

// -----------------------------------------------------------------------------
// HUD_MODE — field-level verification
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, HudModeFields)
{
    const ControlDef* def = reg_.find("HUD_MODE");
    ASSERT_NE(def, nullptr);

    EXPECT_EQ(def->category,     "HUD");
    EXPECT_EQ(def->control_type, "selector");

    // One input: fixed_step
    ASSERT_EQ(def->inputs.size(), 1u);
    EXPECT_EQ(def->inputs[0].interface_type, InputInterface::FixedStep);

    // One output: integer at 0x1002 (4098), mask 0x000F, shift 0, max 5
    ASSERT_EQ(def->outputs.size(), 1u);
    EXPECT_EQ(def->outputs[0].address,   static_cast<uint16_t>(4098));
    EXPECT_EQ(def->outputs[0].mask,      static_cast<uint16_t>(0x000F));
    EXPECT_EQ(def->outputs[0].shift_by,  static_cast<uint8_t>(0));
    EXPECT_EQ(def->outputs[0].max_value, static_cast<uint16_t>(5));
}

// -----------------------------------------------------------------------------
// _ACFT_NAME — string output
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, AcftNameIsStringOutput)
{
    const ControlDef* def = reg_.find("_ACFT_NAME");
    ASSERT_NE(def, nullptr);

    ASSERT_EQ(def->outputs.size(), 1u);
    EXPECT_EQ(def->outputs[0].type,       OutputType::String);
    EXPECT_EQ(def->outputs[0].address,    static_cast<uint16_t>(2));
    EXPECT_EQ(def->outputs[0].max_length, static_cast<uint16_t>(24));
}

// -----------------------------------------------------------------------------
// allIdentifiers() returns all 6 known IDs
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, AllIdentifiersContainsAllKeys)
{
    auto ids = reg_.allIdentifiers();
    EXPECT_EQ(ids.size(), 6u);

    auto contains = [&](const std::string& id) {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    };
    EXPECT_TRUE(contains("MASTER_ARM_SW"));
    EXPECT_TRUE(contains("HUD_MODE"));
    EXPECT_TRUE(contains("ALT_MSL_FT"));
    EXPECT_TRUE(contains("IAS_KTS"));
    EXPECT_TRUE(contains("_UPDATE_COUNTER"));
    EXPECT_TRUE(contains("_ACFT_NAME"));
}

// -----------------------------------------------------------------------------
// categories() returns the distinct category names
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, CategoriesAreDistinctAndCorrect)
{
    auto cats = reg_.categories();
    // Expected: CommonData, HUD, Metadata, Weapons
    EXPECT_EQ(cats.size(), 4u);

    auto contains = [&](const std::string& c) {
        return std::find(cats.begin(), cats.end(), c) != cats.end();
    };
    EXPECT_TRUE(contains("Metadata"));
    EXPECT_TRUE(contains("CommonData"));
    EXPECT_TRUE(contains("Weapons"));
    EXPECT_TRUE(contains("HUD"));
}

// -----------------------------------------------------------------------------
// byCategory() returns only the controls in that category
// -----------------------------------------------------------------------------
TEST_F(ControlRegistryTest, ByCategoryWeapons)
{
    auto weapons = reg_.byCategory("Weapons");
    ASSERT_EQ(weapons.size(), 1u);
    EXPECT_EQ(weapons[0]->identifier, "MASTER_ARM_SW");
}

TEST_F(ControlRegistryTest, ByCategoryCommonData)
{
    auto common = reg_.byCategory("CommonData");
    EXPECT_EQ(common.size(), 2u); // ALT_MSL_FT and IAS_KTS
}

TEST_F(ControlRegistryTest, ByCategoryEmpty)
{
    auto result = reg_.byCategory("NONEXISTENT_CAT");
    EXPECT_TRUE(result.empty());
}

// -----------------------------------------------------------------------------
// load() returns false for a non-existent file
// -----------------------------------------------------------------------------
TEST(ControlRegistryLoad, ReturnsFalseForMissingFile)
{
    ControlRegistry reg;
    EXPECT_FALSE(reg.load("no_such_file.json"));
    EXPECT_EQ(reg.size(), 0u);
}
