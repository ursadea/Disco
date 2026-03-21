#include <gtest/gtest.h>
#include "sequencing/SequenceDefinition.h"

#include <filesystem>
#include <fstream>

using namespace disco;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static std::string WriteTempJson(const std::string& filename, const std::string& content) {
    namespace fs = std::filesystem;
    const fs::path p = fs::temp_directory_path() / filename;
    std::ofstream f(p.string(), std::ios::trunc);
    f << content;
    return p.string();
}

// ---------------------------------------------------------------------------
// Current schema ("control" / "value" string / "pre_delay_ms" / "post_delay_ms")
// ---------------------------------------------------------------------------

TEST(SequenceDefinitionTest, LoadsCurrentSchema) {
    const std::string path = WriteTempJson("seq_current.json", R"({
        "id": "rig_for_landing",
        "name": "Rig for Landing",
        "aircraft": "F-4E-45MC",
        "steps": [
            {
                "id": "step_flaps",
                "description": "Flaps down",
                "control": "FLAP_LEVER",
                "value": "1",
                "pre_delay_ms": 0,
                "post_delay_ms": 500,
                "speak": "Flaps coming down."
            },
            {
                "id": "step_hook",
                "description": "Hook down",
                "control": "HOOK_HANDLE",
                "value": "1",
                "pre_delay_ms": 0,
                "post_delay_ms": 300,
                "speak": null
            }
        ]
    })");

    SequenceDefinition def;
    ASSERT_TRUE(SequenceDefinition::LoadFromFile(path, def));
    EXPECT_EQ(def.id,       "rig_for_landing");
    EXPECT_EQ(def.name,     "Rig for Landing");
    EXPECT_EQ(def.aircraft, "F-4E-45MC");
    ASSERT_EQ(def.steps.size(), 2u);

    EXPECT_EQ(def.steps[0].controlId,   "FLAP_LEVER");
    EXPECT_EQ(def.steps[0].value,       "1");
    EXPECT_EQ(def.steps[0].postDelayMs, 500);
    EXPECT_EQ(def.steps[0].speak,       "Flaps coming down.");

    EXPECT_EQ(def.steps[1].controlId,   "HOOK_HANDLE");
    EXPECT_EQ(def.steps[1].speak,       "");  // null → empty

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

// ---------------------------------------------------------------------------
// Legacy schema ("type"/"id"/"text"/"delay_after_ms" / "display_name")
// ---------------------------------------------------------------------------

TEST(SequenceDefinitionTest, LoadsLegacySchema) {
    const std::string path = WriteTempJson("seq_legacy.json", R"({
        "id": "cold_start_f4e",
        "display_name": "F-4E Cold Start",
        "steps": [
            {
                "type": "tts",
                "text": "Starting cold start sequence. Stand by.",
                "delay_after_ms": 500
            },
            {
                "type": "bios",
                "id": "BATTERY_PWR",
                "value": 1,
                "delay_after_ms": 800
            },
            {
                "type": "bios",
                "id": "INVERTER_SWITCH",
                "value": 1,
                "delay_after_ms": 500
            },
            {
                "type": "tts",
                "text": "Battery and inverter online.",
                "delay_after_ms": 1500
            }
        ]
    })");

    SequenceDefinition def;
    ASSERT_TRUE(SequenceDefinition::LoadFromFile(path, def));
    EXPECT_EQ(def.id,   "cold_start_f4e");
    EXPECT_EQ(def.name, "F-4E Cold Start");  // display_name fallback
    ASSERT_EQ(def.steps.size(), 4u);

    // tts step: speak filled, controlId empty
    EXPECT_EQ(def.steps[0].speak,       "Starting cold start sequence. Stand by.");
    EXPECT_EQ(def.steps[0].controlId,   "");
    EXPECT_EQ(def.steps[0].postDelayMs, 500);

    // bios step: controlId filled, value coerced from int to string
    EXPECT_EQ(def.steps[1].controlId,   "BATTERY_PWR");
    EXPECT_EQ(def.steps[1].value,       "1");
    EXPECT_EQ(def.steps[1].postDelayMs, 800);
    EXPECT_EQ(def.steps[1].speak,       "");

    EXPECT_EQ(def.steps[2].controlId,   "INVERTER_SWITCH");

    // second tts step
    EXPECT_EQ(def.steps[3].speak,       "Battery and inverter online.");
    EXPECT_EQ(def.steps[3].postDelayMs, 1500);

    std::error_code ec;
    std::filesystem::remove(path, ec);
}

// ---------------------------------------------------------------------------
// Actual data files load without error
// ---------------------------------------------------------------------------

TEST(SequenceDefinitionTest, ActualColdStartFileLoads) {
    SequenceDefinition def;
    // Path is relative to the test binary's working directory (bin/)
    const bool ok = SequenceDefinition::LoadFromFile(
        "data/sequences/cold_start_f4e.json", def);
    ASSERT_TRUE(ok) << "cold_start_f4e.json failed to parse";
    EXPECT_EQ(def.id, "cold_start_f4e");
    EXPECT_FALSE(def.name.empty());
    EXPECT_GT(def.steps.size(), 0u);
    // Verify at least one bios step has a non-empty controlId
    bool hasBios = false;
    for (const auto& s : def.steps) {
        if (!s.controlId.empty()) { hasBios = true; break; }
    }
    EXPECT_TRUE(hasBios) << "No bios steps found — legacy schema not parsed";
}

TEST(SequenceDefinitionTest, ActualRigForLandingFileLoads) {
    SequenceDefinition def;
    const bool ok = SequenceDefinition::LoadFromFile(
        "data/sequences/f4e_rig_for_landing.json", def);
    ASSERT_TRUE(ok) << "f4e_rig_for_landing.json failed to parse";
    EXPECT_EQ(def.id, "f4e_rig_for_landing");
    EXPECT_FALSE(def.steps.empty());
    EXPECT_EQ(def.steps[0].controlId, "FLAP_LEVER");
}

// ---------------------------------------------------------------------------
// Missing file returns false cleanly
// ---------------------------------------------------------------------------

TEST(SequenceDefinitionTest, MissingFileReturnsFalse) {
    SequenceDefinition def;
    EXPECT_FALSE(SequenceDefinition::LoadFromFile(
        "data/sequences/does_not_exist.json", def));
}
