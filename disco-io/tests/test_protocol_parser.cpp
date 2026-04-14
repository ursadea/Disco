// =============================================================================
// disco-io/tests/test_protocol_parser.cpp
// Unit tests for ProtocolParser — text-based datagram parser.
// =============================================================================

#include "protocol_parser.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace disco_io;

namespace {

// Helper: call processDatagram with a plain C string (includes the '\0' terminator? No — pass strlen)
void feedString(ProtocolParser& p, const char* str)
{
    p.processDatagram(reinterpret_cast<const uint8_t*>(str),
                      static_cast<int>(std::strlen(str)));
}

} // anonymous namespace

// -----------------------------------------------------------------------------
// A single KEY:VALUE token fires the write callback with the correct key/value.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, SingleTokenFiresWriteCallback)
{
    ProtocolParser p;
    std::string cb_key, cb_val;
    p.setWriteCallback([&](const std::string& k, const std::string& v) {
        cb_key = k;
        cb_val = v;
    });

    feedString(p, "ALT_MSL_FT:57737\n");

    EXPECT_EQ(cb_key, "ALT_MSL_FT");
    EXPECT_EQ(cb_val, "57737");
}

// -----------------------------------------------------------------------------
// Multiple TAB-separated tokens all fire the write callback in order.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, MultipleTabSeparatedTokensFireInOrder)
{
    ProtocolParser p;
    std::vector<std::pair<std::string, std::string>> records;
    p.setWriteCallback([&](const std::string& k, const std::string& v) {
        records.push_back({k, v});
    });

    feedString(p, "_UPDATE_COUNTER:42\tALT_MSL_FT:57737\tIAS_KTS:270\n");

    ASSERT_EQ(records.size(), 3u);
    EXPECT_EQ(records[0].first,  "_UPDATE_COUNTER");
    EXPECT_EQ(records[0].second, "42");
    EXPECT_EQ(records[1].first,  "ALT_MSL_FT");
    EXPECT_EQ(records[1].second, "57737");
    EXPECT_EQ(records[2].first,  "IAS_KTS");
    EXPECT_EQ(records[2].second, "270");
}

// -----------------------------------------------------------------------------
// Frame-sync callback fires once per datagram (when at least one token found).
// -----------------------------------------------------------------------------
TEST(ProtocolParser, SyncFiresOncePerDatagram)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    feedString(p, "ALT_MSL_FT:1000\n");
    EXPECT_EQ(sync_count, 1);

    feedString(p, "ALT_MSL_FT:1001\n");
    EXPECT_EQ(sync_count, 2);
}

// -----------------------------------------------------------------------------
// Frame-sync fires only once per datagram, regardless of how many tokens it has.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, SyncFiresOnlyOncePerDatagram)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    feedString(p, "_UPDATE_COUNTER:1\tALT_MSL_FT:57737\tIAS_KTS:270\tMASTER_ARM_SW:0\tHUD_MODE:2\t_ACFT_NAME:F-4E-45MC\n");
    EXPECT_EQ(sync_count, 1);
}

// -----------------------------------------------------------------------------
// Garbage datagram (no KEY:VALUE tokens) does NOT fire write or sync callbacks.
// This validates the fix for the mysterious 70-byte foreign UDP packet that
// previously corrupted the binary protocol state machine.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, GarbageDatagram_NoCallbacks)
{
    ProtocolParser p;
    int write_count = 0;
    int sync_count  = 0;
    p.setWriteCallback   ([&](const std::string&, const std::string&) { ++write_count; });
    p.setFrameSyncCallback([&]()                                       { ++sync_count;  });

    // Raw binary data that contains no ':' character — simulates the 70-byte mystery packet
    const uint8_t garbage[] = {0x55, 0x55, 0x55, 0x55, 0x00, 0x00, 0x02, 0x00,
                                0x12, 0x34, 0x56, 0x78, 0xAB, 0xCD, 0xEF, 0x00};
    p.processDatagram(garbage, static_cast<int>(sizeof(garbage)));

    EXPECT_EQ(write_count, 0);
    EXPECT_EQ(sync_count,  0);
}

// -----------------------------------------------------------------------------
// Tokens without a colon are silently skipped; valid tokens in the same datagram
// still fire normally.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, TokenWithoutColonSkipped)
{
    ProtocolParser p;
    std::vector<std::string> keys;
    p.setWriteCallback([&](const std::string& k, const std::string&) {
        keys.push_back(k);
    });

    // First token has no colon — should be skipped; second is valid
    feedString(p, "GARBAGE\tALT_MSL_FT:1000\n");

    ASSERT_EQ(keys.size(), 1u);
    EXPECT_EQ(keys[0], "ALT_MSL_FT");
}

// -----------------------------------------------------------------------------
// Empty datagram does not fire any callbacks.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, EmptyDatagram_NoCallbacks)
{
    ProtocolParser p;
    int write_count = 0;
    int sync_count  = 0;
    p.setWriteCallback    ([&](const std::string&, const std::string&) { ++write_count; });
    p.setFrameSyncCallback([&]()                                        { ++sync_count;  });

    p.processDatagram(nullptr, 0);
    EXPECT_EQ(write_count, 0);
    EXPECT_EQ(sync_count,  0);
}

// -----------------------------------------------------------------------------
// reset() is a no-op but must not crash.
// Parser continues to work normally after reset().
// -----------------------------------------------------------------------------
TEST(ProtocolParser, ResetIsNoOpAndParserRemainsUsable)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    p.reset(); // must not crash

    feedString(p, "ALT_MSL_FT:999\n");
    EXPECT_EQ(sync_count, 1);
}

// -----------------------------------------------------------------------------
// Full-line datagram matching the shim's actual output format.
// Validates the complete key set sent by DiscoIOShim.lua.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, FullShimDatagram)
{
    ProtocolParser p;
    std::vector<std::pair<std::string, std::string>> records;
    int sync_count = 0;
    p.setWriteCallback([&](const std::string& k, const std::string& v) {
        records.push_back({k, v});
    });
    p.setFrameSyncCallback([&]() { ++sync_count; });

    feedString(p,
        "_UPDATE_COUNTER:123\t"
        "ALT_MSL_FT:57737\t"
        "IAS_KTS:270\t"
        "MASTER_ARM_SW:1\t"
        "HUD_MODE:3\t"
        "_ACFT_NAME:F-4E-45MC\n");

    ASSERT_EQ(records.size(), 6u);
    EXPECT_EQ(records[0].first,  "_UPDATE_COUNTER");  EXPECT_EQ(records[0].second, "123");
    EXPECT_EQ(records[1].first,  "ALT_MSL_FT");       EXPECT_EQ(records[1].second, "57737");
    EXPECT_EQ(records[2].first,  "IAS_KTS");          EXPECT_EQ(records[2].second, "270");
    EXPECT_EQ(records[3].first,  "MASTER_ARM_SW");    EXPECT_EQ(records[3].second, "1");
    EXPECT_EQ(records[4].first,  "HUD_MODE");         EXPECT_EQ(records[4].second, "3");
    EXPECT_EQ(records[5].first,  "_ACFT_NAME");       EXPECT_EQ(records[5].second, "F-4E-45MC");
    EXPECT_EQ(sync_count, 1);
}
