// =============================================================================
// disco-io/tests/test_protocol_parser.cpp
// Unit tests for ProtocolParser — verifies the DCS-BIOS §4.7 state machine.
// =============================================================================

#include "protocol_parser.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <vector>

using namespace disco_io;

namespace {

// Helper: feed a byte vector through the parser
void feedBytes(ProtocolParser& p, const std::vector<uint8_t>& bytes)
{
    for (uint8_t b : bytes) {
        p.processByte(b);
    }
}

// Build a minimal valid DCS-BIOS frame:
//   sync (4x 0x55) | addr_lo | addr_hi | len_lo | len_hi | data...
std::vector<uint8_t> makeFrame(uint16_t addr, const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> frame = {0x55, 0x55, 0x55, 0x55};
    frame.push_back(static_cast<uint8_t>(addr & 0xFF));
    frame.push_back(static_cast<uint8_t>((addr >> 8) & 0xFF));
    uint16_t len = static_cast<uint16_t>(data.size());
    frame.push_back(static_cast<uint8_t>(len & 0xFF));
    frame.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
    for (uint8_t b : data) frame.push_back(b);
    return frame;
}

} // anonymous namespace

// -----------------------------------------------------------------------------
// Frame sync fires after a complete frame (sentinel marks END of prior frame).
// The first sentinel is skipped — no data precedes it.
// The second sentinel fires the callback for the first completed frame.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, FrameSyncFiresOnFourSyncBytes)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    // First sentinel — skipped (no prior data)
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 0);

    // Second sentinel — fires callback for the (empty) first frame
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 1);
}

// -----------------------------------------------------------------------------
// Frame sync does NOT fire on fewer than four 0x55 bytes
// -----------------------------------------------------------------------------
TEST(ProtocolParser, FrameSyncRequiresFourBytes)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    feedBytes(p, {0x55, 0x55, 0x55}); // only 3
    EXPECT_EQ(sync_count, 0);
}

// -----------------------------------------------------------------------------
// A non-0x55 byte resets the sync counter
// -----------------------------------------------------------------------------
TEST(ProtocolParser, SyncCounterResetsOnNonSyncByte)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    // 0xAA resets partial sync; 4 good bytes after = first sentinel (skipped)
    feedBytes(p, {0x55, 0x55, 0xAA, 0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 0);

    // Second sentinel fires for the (empty) first frame
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 1);
}

// -----------------------------------------------------------------------------
// Write callback fires with correct address and data
// -----------------------------------------------------------------------------
TEST(ProtocolParser, WriteCallbackReceivesCorrectData)
{
    ProtocolParser p;

    uint16_t             cb_addr = 0xFFFF;
    std::vector<uint8_t> cb_data;

    p.setWriteCallback([&](uint16_t addr, const uint8_t* data, uint16_t len) {
        cb_addr = addr;
        cb_data.assign(data, data + len);
    });

    // Sync first, then write record at 0x0440 with 2 bytes {0xAB, 0xCD}
    auto frame = makeFrame(0x0440, {0xAB, 0xCD});
    feedBytes(p, frame);

    EXPECT_EQ(cb_addr, 0x0440u);
    ASSERT_EQ(cb_data.size(), 2u);
    EXPECT_EQ(cb_data[0], 0xABu);
    EXPECT_EQ(cb_data[1], 0xCDu);
}

// -----------------------------------------------------------------------------
// Multiple write records in one stream, only the last is at a specific address
// -----------------------------------------------------------------------------
TEST(ProtocolParser, MultipleWriteRecords)
{
    ProtocolParser p;

    std::vector<std::pair<uint16_t, std::vector<uint8_t>>> records;
    p.setWriteCallback([&](uint16_t addr, const uint8_t* data, uint16_t len) {
        records.push_back({addr, std::vector<uint8_t>(data, data + len)});
    });

    // Sync
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});

    // Record 1: addr=0x0002, data={0x46, 0x2D} ("F-")
    feedBytes(p, {0x02, 0x00,   // addr 2 LE
                  0x02, 0x00,   // len 2
                  0x46, 0x2D}); // 'F', '-'

    // Record 2: addr=0x0440, data={0x34, 0x12}
    feedBytes(p, {0x40, 0x04,   // addr 0x0440 LE
                  0x02, 0x00,   // len 2
                  0x34, 0x12});

    ASSERT_EQ(records.size(), 2u);
    EXPECT_EQ(records[0].first, 0x0002u);
    EXPECT_EQ(records[1].first, 0x0440u);
    EXPECT_EQ(records[1].second[0], 0x34u);
    EXPECT_EQ(records[1].second[1], 0x12u);
}

// -----------------------------------------------------------------------------
// reset() returns parser to SyncWait state
// -----------------------------------------------------------------------------
TEST(ProtocolParser, ResetReturnsToSyncWait)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    // Feed 2 sync bytes, then reset — first_frame_ is re-armed
    feedBytes(p, {0x55, 0x55});
    p.reset();
    // First sentinel after reset is skipped (first_frame_ = true again)
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 0);
    // Second sentinel fires
    feedBytes(p, {0x55, 0x55, 0x55, 0x55});
    EXPECT_EQ(sync_count, 1);
}

// -----------------------------------------------------------------------------
// addr==0x5555 && len==0x5555 also triggers a frame sync (per spec §4.7).
// With deferred semantics: first sentinel skipped, inline fires for frame 1.
// -----------------------------------------------------------------------------
TEST(ProtocolParser, InlineFrameSyncSentinel)
{
    ProtocolParser p;
    int sync_count = 0;
    p.setFrameSyncCallback([&]() { ++sync_count; });

    // First sentinel — skipped (first_frame_)
    feedBytes(p, {0x55, 0x55, 0x55, 0x55}); // sync 1 -> state AddrLow, count=0
    EXPECT_EQ(sync_count, 0);

    // Inline sentinel 0x5555/0x5555 — fires callback for completed (empty) frame 1
    feedBytes(p, {0x55, 0x55,   // addr = 0x5555
                  0x55, 0x55}); // len  = 0x5555 -> inline sync
    EXPECT_EQ(sync_count, 1);
}
