#include <gtest/gtest.h>
#include "conversation/pattern_matcher.h"
#include "conversation/intent.h"

using namespace jester;

class PatternMatcherTest : public ::testing::Test {
protected:
    PatternMatcher matcher_;
    
    void SetUp() override {
        // Add test patterns using the helper functions
        matcher_.RegisterPattern(
            patterns::CreateCommandPattern(
                "gear\\s+down",
                "gear_down",
                0.95f,
                1.0f
            )
        );
        
        matcher_.RegisterPattern(
            patterns::CreateCommandPattern(
                "gear\\s+up",
                "gear_up",
                0.95f,
                1.0f
            )
        );
        
        matcher_.RegisterPattern(
            patterns::CreateCommandPatternWithParams(
                "(lower|raise|extend|retract)\\s+(?:the\\s+)?gear",
                "gear",
                {{1, "action"}},  // Capture group 1 -> "action" parameter
                0.90f,
                0.9f
            )
        );
        
        matcher_.RegisterPattern(
            patterns::CreateCommandPatternWithParams(
                "flaps\\s+(up|down|half|full|maneuvering)",
                "flaps",
                {{1, "position"}},
                0.95f,
                1.0f
            )
        );
        
        matcher_.RegisterPattern(
            patterns::CreateConfirmationPattern(
                "^(roger|check|yes|affirmative)$",
                1.0f,
                1.5f  // Higher priority
            )
        );
        
        matcher_.RegisterPattern(
            patterns::CreateNegationPattern(
                "^(negative|no)$",
                1.0f,
                1.5f
            )
        );
    }
};

TEST_F(PatternMatcherTest, ExactMatch) {
    auto intent = matcher_.Match("gear down");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::COMMAND);
    
    auto& cmd = static_cast<CommandIntent&>(*intent);
    EXPECT_EQ(cmd.command_name, "gear_down");
    EXPECT_GT(cmd.confidence, 0.9f);
}

TEST_F(PatternMatcherTest, CaseInsensitive) {
    auto intent1 = matcher_.Match("GEAR DOWN");
    auto intent2 = matcher_.Match("Gear Down");
    auto intent3 = matcher_.Match("gear down");
    
    ASSERT_NE(intent1, nullptr);
    ASSERT_NE(intent2, nullptr);
    ASSERT_NE(intent3, nullptr);
    
    auto& cmd1 = static_cast<CommandIntent&>(*intent1);
    auto& cmd2 = static_cast<CommandIntent&>(*intent2);
    auto& cmd3 = static_cast<CommandIntent&>(*intent3);
    
    EXPECT_EQ(cmd1.command_name, "gear_down");
    EXPECT_EQ(cmd2.command_name, "gear_down");
    EXPECT_EQ(cmd3.command_name, "gear_down");
}

TEST_F(PatternMatcherTest, ParameterExtraction) {
    auto intent = matcher_.Match("lower the gear");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::COMMAND);
    
    auto& cmd = static_cast<CommandIntent&>(*intent);
    EXPECT_EQ(cmd.command_name, "gear");
    EXPECT_TRUE(cmd.parameters.count("action") > 0);
    EXPECT_EQ(cmd.parameters["action"], "lower");
}

TEST_F(PatternMatcherTest, FlapsWithPositions) {
    auto intent = matcher_.Match("flaps maneuvering");
    
    ASSERT_NE(intent, nullptr);
    auto& cmd = static_cast<CommandIntent&>(*intent);
    EXPECT_EQ(cmd.command_name, "flaps");
    EXPECT_EQ(cmd.parameters["position"], "maneuvering");
}

TEST_F(PatternMatcherTest, ConfirmationPattern) {
    auto intent = matcher_.Match("roger");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::CONFIRMATION);
    EXPECT_FLOAT_EQ(intent->confidence, 1.0f);
}

TEST_F(PatternMatcherTest, NegationPattern) {
    auto intent = matcher_.Match("negative");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::NEGATION);
}

TEST_F(PatternMatcherTest, NoMatch) {
    auto intent = matcher_.Match("fire missile");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::UNKNOWN);
    EXPECT_FLOAT_EQ(intent->confidence, 0.0f);
}

TEST_F(PatternMatcherTest, PriorityOrdering) {
    // Confirmation patterns have higher priority (1.5)
    // Should match before commands
    auto intent = matcher_.Match("check");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::CONFIRMATION);
}

TEST_F(PatternMatcherTest, WhitespaceNormalization) {
    auto intent1 = matcher_.Match("  gear   down  ");
    auto intent2 = matcher_.Match("gear down");
    
    ASSERT_NE(intent1, nullptr);
    ASSERT_NE(intent2, nullptr);
    
    auto& cmd1 = static_cast<CommandIntent&>(*intent1);
    auto& cmd2 = static_cast<CommandIntent&>(*intent2);
    
    EXPECT_EQ(cmd1.command_name, cmd2.command_name);
}

TEST_F(PatternMatcherTest, EmptyInput) {
    auto intent = matcher_.Match("");
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->type, Intent::Type::UNKNOWN);
}

TEST_F(PatternMatcherTest, MultiplePatterns) {
    // Test that multiple patterns can coexist
    auto intent1 = matcher_.Match("gear down");
    auto intent2 = matcher_.Match("flaps up");
    auto intent3 = matcher_.Match("roger");
    
    ASSERT_NE(intent1, nullptr);
    ASSERT_NE(intent2, nullptr);
    ASSERT_NE(intent3, nullptr);
    
    EXPECT_EQ(intent1->type, Intent::Type::COMMAND);
    EXPECT_EQ(intent2->type, Intent::Type::COMMAND);
    EXPECT_EQ(intent3->type, Intent::Type::CONFIRMATION);
}

TEST_F(PatternMatcherTest, PatternCount) {
    EXPECT_EQ(matcher_.GetPatternCount(), 6);
}

TEST_F(PatternMatcherTest, ClearPatterns) {
    matcher_.Clear();
    EXPECT_EQ(matcher_.GetPatternCount(), 0);
    
    auto intent = matcher_.Match("gear down");
    EXPECT_EQ(intent->type, Intent::Type::UNKNOWN);
}

TEST_F(PatternMatcherTest, RawTextPreserved) {
    std::string originalText = "Gear Down";
    auto intent = matcher_.Match(originalText);
    
    ASSERT_NE(intent, nullptr);
    EXPECT_EQ(intent->raw_text, originalText);
}

// Test performance with many patterns
TEST_F(PatternMatcherTest, DISABLED_PerformanceTest) {
    // Add 100 more patterns
    for (int i = 0; i < 100; ++i) {
        std::string pattern = "test_command_" + std::to_string(i);
        matcher_.RegisterPattern(
            patterns::CreateCommandPattern(pattern, pattern, 0.9f, 1.0f)
        );
    }
    
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < 1000; ++i) {
        auto intent = matcher_.Match("gear down");
        EXPECT_EQ(intent->type, Intent::Type::COMMAND);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    // Should be fast even with many patterns
    EXPECT_LT(duration, 100);  // Less than 100ms for 1000 matches
    
    std::cout << "Pattern matching performance: " << duration << "ms for 1000 iterations\n";
}
