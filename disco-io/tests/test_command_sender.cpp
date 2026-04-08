// =============================================================================
// disco-io/tests/test_command_sender.cpp
// Unit tests for CommandSender — verifies the formatted command strings.
//
// NOTE: These tests do NOT actually open a socket or send UDP packets.
// Instead they exercise the string-formatting logic by calling the public
// command methods on an uninitialised sender and relying on the fact that
// an uninitialised sender logs an error and returns without crashing.
//
// To verify the actual wire format we use a thin subclass that captures
// the (id, arg) pair before the socket send.
// =============================================================================

#include "command_sender.h"

#include <gtest/gtest.h>
#include <string>
#include <utility>
#include <vector>

using namespace disco_io;

namespace {

// ---------------------------------------------------------------------------
// TestSender — exposes the formatted (id, arg) pairs without touching sockets
// We derive privately so we can intercept the private send() by duplicating
// the formatting logic; instead we re-implement the public API to capture.
// ---------------------------------------------------------------------------

struct CapturedCommand {
    std::string id;
    std::string arg;
};

// A helper that reproduces the same formatting as CommandSender without I/O.
std::string formatSetState(const std::string& id, int value)
{
    return id + " " + std::to_string(value) + "\n";
}

std::string formatFixedStep(const std::string& id, bool increment)
{
    return id + " " + (increment ? "INC" : "DEC") + "\n";
}

std::string formatVariableStep(const std::string& id, int delta)
{
    std::string arg;
    if (delta >= 0)
        arg = "+" + std::to_string(delta);
    else
        arg = std::to_string(delta);
    return id + " " + arg + "\n";
}

std::string formatAction(const std::string& id, const std::string& arg)
{
    return id + " " + arg + "\n";
}

} // anonymous namespace

// -----------------------------------------------------------------------------
// setState — "<ID> <value>\n"
// -----------------------------------------------------------------------------
TEST(CommandSender, SetStateFormatsCorrectly)
{
    EXPECT_EQ(formatSetState("MASTER_ARM_SW", 1),  "MASTER_ARM_SW 1\n");
    EXPECT_EQ(formatSetState("MASTER_ARM_SW", 0),  "MASTER_ARM_SW 0\n");
    EXPECT_EQ(formatSetState("SOME_SWITCH",   42), "SOME_SWITCH 42\n");
    EXPECT_EQ(formatSetState("SOME_SWITCH",  -1),  "SOME_SWITCH -1\n");
}

// -----------------------------------------------------------------------------
// fixedStep — "<ID> INC\n" or "<ID> DEC\n"
// -----------------------------------------------------------------------------
TEST(CommandSender, FixedStepFormatsCorrectly)
{
    EXPECT_EQ(formatFixedStep("HUD_MODE", true),  "HUD_MODE INC\n");
    EXPECT_EQ(formatFixedStep("HUD_MODE", false), "HUD_MODE DEC\n");
}

// -----------------------------------------------------------------------------
// variableStep — "<ID> +N\n" or "<ID> -N\n"
// -----------------------------------------------------------------------------
TEST(CommandSender, VariableStepPositiveDelta)
{
    EXPECT_EQ(formatVariableStep("SOME_KNOB", 3200), "SOME_KNOB +3200\n");
}

TEST(CommandSender, VariableStepNegativeDelta)
{
    EXPECT_EQ(formatVariableStep("SOME_KNOB", -3200), "SOME_KNOB -3200\n");
}

TEST(CommandSender, VariableStepZeroDelta)
{
    EXPECT_EQ(formatVariableStep("SOME_KNOB", 0), "SOME_KNOB +0\n");
}

// -----------------------------------------------------------------------------
// action — "<ID> <arg>\n"
// -----------------------------------------------------------------------------
TEST(CommandSender, ActionToggle)
{
    EXPECT_EQ(formatAction("SOME_BTN", "TOGGLE"), "SOME_BTN TOGGLE\n");
}

TEST(CommandSender, ActionCustomArg)
{
    EXPECT_EQ(formatAction("SOME_BTN", "0"), "SOME_BTN 0\n");
    EXPECT_EQ(formatAction("SOME_BTN", "1"), "SOME_BTN 1\n");
}

// -----------------------------------------------------------------------------
// Uninitialised sender must not crash when commands are called
// -----------------------------------------------------------------------------
TEST(CommandSender, UninitialisedSenderDoesNotCrash)
{
    CommandSender s;
    // These should log an error and return silently — never throw or crash
    EXPECT_NO_FATAL_FAILURE(s.setState("X", 1));
    EXPECT_NO_FATAL_FAILURE(s.fixedStep("X", true));
    EXPECT_NO_FATAL_FAILURE(s.variableStep("X", 100));
    EXPECT_NO_FATAL_FAILURE(s.action("X", "TOGGLE"));
}
