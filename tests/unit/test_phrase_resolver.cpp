// tests/unit/test_phrase_resolver.cpp
//
// Unit tests for PhraseResolver covering the ASR mismatch patterns that caused
// "I didn't catch that" in the field.
//
// Pattern A – compound words split by ASR:
//   "takeoff"    → "take off"
//   "shutdown"   → "shut down"
//   "interlock"  → "inter lock"
//   "bullpup"    → "bull pup"
//   "sidewinder" → "side winder"
//
// Pattern B – digit / number-word equivalence:
//   "aim seven" ↔ "aim 7",  "aim nine" ↔ "aim 9"
//   "agm twelve" ↔ "agm 12",  "agm sixty five" ↔ "agm 65"
//
// Pattern C – acronym spacing:
//   "agm twelve" ↔ "a g m twelve"  (consecutive single-char tokens merged)

#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <string>

#include "conversation/PhraseResolver.h"

using namespace disco;

// ─────────────────────────────────────────────────────────────────────────────
// Fixture
// ─────────────────────────────────────────────────────────────────────────────
class PhraseResolverTest : public ::testing::Test {
protected:
    PhraseResolver resolver_;

    // Build a minimal temporary JSON file so LoadFromFile() can be exercised
    // without the full production data set.
    static std::string TmpPath() {
        const char* tmp = std::getenv("TEMP");
        if (!tmp) tmp = std::getenv("TMP");
        if (!tmp) tmp = "/tmp";
        return std::string(tmp) + "\\disco_test_intents.json";
    }

    static std::string TmpCorrectionsPath() {
        const char* tmp = std::getenv("TEMP");
        if (!tmp) tmp = std::getenv("TMP");
        if (!tmp) tmp = "/tmp";
        return std::string(tmp) + "\\disco_test_corrections.json";
    }

    void SetUp() override {
        // Reset the static s_corrections_ map between tests by loading an
        // empty corrections object.  This prevents corrections loaded in one
        // test from leaking into — and silently passing — subsequent tests.
        const std::string corrPath = TmpCorrectionsPath();
        std::ofstream cf(corrPath);
        if (cf.is_open()) { cf << "{}"; cf.close(); }
        PhraseResolver::LoadCorrections(corrPath);
    }

    // Write an intents JSON array to a temp file and load it.
    bool LoadJSON(const std::string& intentsJson) {
        resolver_.Clear();
        const std::string path = TmpPath();
        std::ofstream f(path);
        if (!f.is_open()) return false;
        f << "{\"intents\":" << intentsJson << "}";
        f.close();
        return resolver_.LoadFromFile(path);
    }
};

// ─────────────────────────────────────────────────────────────────────────────
// 1.  Basic exact-match and score threshold
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, ExactMatchResolves) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"gear_down","type":"DirectControl","control":"GEAR","value":"DOWN",
         "phrases":["gear down"]}
    ])"));
    auto r = resolver_.Resolve("gear down");
    EXPECT_EQ(r.type, IntentType::DirectControl);
    EXPECT_EQ(r.intentName, "gear_down");
    EXPECT_FLOAT_EQ(r.score, 1.0f);
}

TEST_F(PhraseResolverTest, BelowThresholdReturnsUnknown) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"gear_down","type":"DirectControl","control":"GEAR","value":"DOWN",
         "phrases":["gear down"]}
    ])"));
    auto r = resolver_.Resolve("completely unrelated utterance here");
    EXPECT_EQ(r.type, IntentType::Unknown);
}

// ─────────────────────────────────────────────────────────────────────────────
// 2.  Pattern A – compound word fusion
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, TakeOffFusesToTakeoff) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"takeoff_checklist","type":"StartChecklist","resource_id":"f4e_takeoff",
         "phrases":["takeoff checklist","before takeoff checklist"]}
    ])"));
    // ASR says "take off checklist" — Canonicalize must fuse it to "takeoff checklist"
    auto r = resolver_.Resolve("take off checklist");
    EXPECT_EQ(r.intentName, "takeoff_checklist");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, ShutDownFusesToShutdown) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"shutdown_checklist","type":"StartChecklist","resource_id":"f4e_shutdown_checklist",
         "phrases":["shutdown checklist","start shutdown checklist"]}
    ])"));
    auto r = resolver_.Resolve("shut down checklist");
    EXPECT_EQ(r.intentName, "shutdown_checklist");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, InterLockFusesToInterlock) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"interlock_in","type":"DirectControl","control":"INTERLOCK","value":"IN",
         "phrases":["interlock in","set interlock in"]}
    ])"));
    auto r = resolver_.Resolve("inter lock in");
    EXPECT_EQ(r.intentName, "interlock_in");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, BullPupFusesToBullpup) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"weapon_select_agm12","type":"DirectControl","control":"WEAPON_SELECT","value":"AGM12",
         "phrases":["select bullpup","weapon select agm 12"]}
    ])"));
    auto r = resolver_.Resolve("select bull pup");
    EXPECT_EQ(r.intentName, "weapon_select_agm12");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, SideWinderFusesToSidewinder) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"aim9_launch_checklist","type":"StartChecklist","resource_id":"f4e_aim9_launch",
         "phrases":["sidewinder checklist","aim 9 checklist"]}
    ])"));
    auto r = resolver_.Resolve("side winder checklist");
    EXPECT_EQ(r.intentName, "aim9_launch_checklist");
    EXPECT_GE(r.score, 0.6f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 3.  Pattern B – digit / number-word equivalence
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, AimSevenEqualsAim7) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"aim7_launch_checklist","type":"StartChecklist","resource_id":"f4e_aim7_launch",
         "phrases":["aim seven checklist","aim seven launch checklist"]}
    ])"));
    // ASR gives "aim 7 checklist" — Canonicalize maps stored "aim seven" → "aim 7"
    auto r = resolver_.Resolve("aim 7 checklist");
    EXPECT_EQ(r.intentName, "aim7_launch_checklist");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, AimNineEqualsAim9) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"aim9_launch_checklist","type":"StartChecklist","resource_id":"f4e_aim9_launch",
         "phrases":["aim nine checklist","aim nine launch checklist"]}
    ])"));
    auto r = resolver_.Resolve("aim 9 checklist");
    EXPECT_EQ(r.intentName, "aim9_launch_checklist");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, AgmTwelveEqualsAgm12) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"weapon_select_agm12","type":"DirectControl","control":"WEAPON_SELECT","value":"AGM12",
         "phrases":["weapon select agm twelve","agm twelve selected"]}
    ])"));
    auto r = resolver_.Resolve("weapon select agm 12");
    EXPECT_EQ(r.intentName, "weapon_select_agm12");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, AgmSixtyFiveEqualsAgm65) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"maverick_checklist","type":"StartChecklist","resource_id":"f4e_maverick",
         "phrases":["agm sixty five checklist","maverick checklist"]}
    ])"));
    auto r = resolver_.Resolve("agm 65 checklist");
    EXPECT_EQ(r.intentName, "maverick_checklist");
    EXPECT_GE(r.score, 0.6f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 4.  Pattern C – acronym spacing ("a g m" → "agm")
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, AGMSpacedMergesAcronym) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"weapon_select_agm12","type":"DirectControl","control":"WEAPON_SELECT","value":"AGM12",
         "phrases":["weapon select agm twelve","agm twelve selected"]}
    ])"));
    // ASR spells letters individually: "a g m twelve selected"
    auto r = resolver_.Resolve("a g m twelve selected");
    EXPECT_EQ(r.intentName, "weapon_select_agm12");
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, AGMSpacedWithDigit) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"weapon_select_agm12","type":"DirectControl","control":"WEAPON_SELECT","value":"AGM12",
         "phrases":["weapon select agm twelve","agm twelve selected"]}
    ])"));
    // "a g m 12 selected" → acronym merge + digit already canonical → "agm 12 selected"
    // stored phrase "agm twelve selected" → canonicalize → "agm 12 selected" → exact match
    auto r = resolver_.Resolve("a g m 12 selected");
    EXPECT_EQ(r.intentName, "weapon_select_agm12");
    EXPECT_GE(r.score, 0.6f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 5.  Regression: existing exact-match phrases still score perfectly
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, ExistingPhrasesUnaffected) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"radar_off","type":"DirectControl","control":"RADAR_POWER","value":"OFF",
         "phrases":["radar off","turn off radar","radar power off"]}
    ])"));
    EXPECT_FLOAT_EQ(resolver_.Resolve("radar off").score,      1.0f);
    EXPECT_FLOAT_EQ(resolver_.Resolve("turn off radar").score, 1.0f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 6.  Canonicalize is symmetric: phrase stored as split resolves from compound
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, CompoundInputMatchesSplitPhrase) {
    // Phrase stored as "shut down checklist"; user says "shutdown checklist"
    // — both canonicalize to "shutdown checklist".
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"shutdown_checklist","type":"StartChecklist","resource_id":"x",
         "phrases":["shut down checklist"]}
    ])"));
    auto r = resolver_.Resolve("shutdown checklist");
    EXPECT_EQ(r.intentName, "shutdown_checklist");
    EXPECT_GE(r.score, 0.6f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 7.  ResolveTopN still works with canonicalization in place
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, ResolveTopNReturnsSortedCandidates) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"aim7","type":"StartChecklist","resource_id":"aim7",
         "phrases":["aim 7 checklist"]},
        {"name":"aim9","type":"StartChecklist","resource_id":"aim9",
         "phrases":["aim 9 checklist"]},
        {"name":"maverick","type":"StartChecklist","resource_id":"mav",
         "phrases":["maverick checklist"]}
    ])"));
    auto top = resolver_.ResolveTopN("aim 7 checklist", 3);
    ASSERT_FALSE(top.empty());
    EXPECT_EQ(top[0].intentName, "aim7");
    EXPECT_FLOAT_EQ(top[0].score, 1.0f);
    // Scores must be in descending order
    for (size_t i = 1; i < top.size(); ++i)
        EXPECT_LE(top[i].score, top[i - 1].score);
}

// ─────────────────────────────────────────────────────────────────────────────
// 8.  Engine shutdown compound variants
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, EngineShutdownSplitVariant) {
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"engine_shutdown","type":"RunSequence","resource_id":"f4e_shutdown",
         "phrases":["shutdown engines","engine shutdown","shut it down","engines off"]}
    ])"));
    // "shut down engines" → Canonicalize → "shutdown engines" → exact match
    auto r = resolver_.Resolve("shut down engines");
    EXPECT_EQ(r.intentName, "engine_shutdown");
    EXPECT_GE(r.score, 0.6f);

    // "engine shut down" → Canonicalize → "engine shutdown" → exact match
    auto r2 = resolver_.Resolve("engine shut down");
    EXPECT_EQ(r2.intentName, "engine_shutdown");
    EXPECT_GE(r2.score, 0.6f);
}

// ─────────────────────────────────────────────────────────────────────────────
// 9.  LoadCorrections — coverage for static correction map (issue 7.1)
// ─────────────────────────────────────────────────────────────────────────────
TEST_F(PhraseResolverTest, LoadCorrectionsAppliesSubstitutions) {
    // Write a known corrections map to a temp file and load it.
    const std::string corrPath = TmpCorrectionsPath();
    {
        std::ofstream f(corrPath);
        ASSERT_TRUE(f.is_open()) << "Could not write temp corrections file";
        f << R"({"foresight":"boresight","fuse":"fuze"})";
    }
    EXPECT_TRUE(PhraseResolver::LoadCorrections(corrPath));

    // Verify that "foresight" is substituted to "boresight" before scoring.
    ASSERT_TRUE(LoadJSON(R"([
        {"name":"boresight_check","type":"DirectControl","control":"BORESIGHT","value":"CHECK",
         "phrases":["boresight check"]}
    ])"));
    auto r = resolver_.Resolve("foresight check");
    EXPECT_EQ(r.intentName, "boresight_check")
        << "LoadCorrections: ASR substitution 'foresight'→'boresight' not applied";
    EXPECT_GE(r.score, 0.6f);
}

TEST_F(PhraseResolverTest, LoadCorrectionsReturnsFalseForMissingFile) {
    EXPECT_FALSE(PhraseResolver::LoadCorrections(
        "C:\\nonexistent\\path\\corrections.json"));
}
