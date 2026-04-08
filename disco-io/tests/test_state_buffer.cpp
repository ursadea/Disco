// =============================================================================
// disco-io/tests/test_state_buffer.cpp
// Unit tests for StateBuffer — readInt masking/shifting, readString, write.
// =============================================================================

#include "state_buffer.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>
#include <string>

using namespace disco_io;

// Helper: write a 16-bit value at address (little-endian)
static void writeWord(StateBuffer& buf, uint16_t addr, uint16_t value)
{
    uint8_t bytes[2] = {
        static_cast<uint8_t>(value & 0xFF),
        static_cast<uint8_t>((value >> 8) & 0xFF)
    };
    buf.write(addr, bytes, 2);
}

// -----------------------------------------------------------------------------
// Reading a zero-initialised buffer returns 0
// -----------------------------------------------------------------------------
TEST(StateBuffer, InitialisedToZero)
{
    StateBuffer buf;
    EXPECT_EQ(buf.readInt(0x0000, 0xFFFF, 0), 0u);
    EXPECT_EQ(buf.readInt(0x1000, 0xFFFF, 0), 0u);
}

// -----------------------------------------------------------------------------
// Basic write then read (no masking/shifting)
// -----------------------------------------------------------------------------
TEST(StateBuffer, WriteAndReadFullWord)
{
    StateBuffer buf;
    writeWord(buf, 0x0100, 0xBEEF);
    EXPECT_EQ(buf.readInt(0x0100, 0xFFFF, 0), 0xBEEFu);
}

// -----------------------------------------------------------------------------
// Mask isolates the correct bits
// -----------------------------------------------------------------------------
TEST(StateBuffer, MaskIsolateLowByte)
{
    StateBuffer buf;
    writeWord(buf, 0x0200, 0x1234);
    // mask 0x00FF => low byte = 0x34
    EXPECT_EQ(buf.readInt(0x0200, 0x00FF, 0), 0x34u);
}

TEST(StateBuffer, MaskIsolateHighByte)
{
    StateBuffer buf;
    writeWord(buf, 0x0200, 0x1234);
    // mask 0xFF00 => 0x1200, shift 8 => 0x12
    EXPECT_EQ(buf.readInt(0x0200, 0xFF00, 8), 0x12u);
}

// -----------------------------------------------------------------------------
// MASTER_ARM_SW: address=0x1000, mask=0x8000, shift=15 => single bit
// -----------------------------------------------------------------------------
TEST(StateBuffer, MasterArmBitExtraction)
{
    StateBuffer buf;

    // ARM state: bit 15 set
    writeWord(buf, 0x1000, 0x8000);
    EXPECT_EQ(buf.readInt(0x1000, 0x8000, 15), 1u);

    // SAFE state: bit 15 clear
    writeWord(buf, 0x1000, 0x0000);
    EXPECT_EQ(buf.readInt(0x1000, 0x8000, 15), 0u);
}

// -----------------------------------------------------------------------------
// HUD_MODE: address=0x1002, mask=0x000F, shift=0 => low nibble (0–5)
// -----------------------------------------------------------------------------
TEST(StateBuffer, HudModeNibble)
{
    StateBuffer buf;

    for (uint16_t mode = 0; mode <= 5; ++mode) {
        writeWord(buf, 0x1002, mode); // low nibble == mode
        EXPECT_EQ(buf.readInt(0x1002, 0x000F, 0), mode);
    }
}

// -----------------------------------------------------------------------------
// readString returns exactly max_length bytes
// -----------------------------------------------------------------------------
TEST(StateBuffer, ReadStringExactLength)
{
    StateBuffer buf;
    const char* acft = "F-4E";
    buf.write(0x0002, reinterpret_cast<const uint8_t*>(acft), 4);

    std::string s = buf.readString(0x0002, 4);
    ASSERT_EQ(s.size(), 4u);
    EXPECT_EQ(s[0], 'F');
    EXPECT_EQ(s[1], '-');
    EXPECT_EQ(s[2], '4');
    EXPECT_EQ(s[3], 'E');
}

// -----------------------------------------------------------------------------
// Writes at adjacent addresses don't clobber each other
// -----------------------------------------------------------------------------
TEST(StateBuffer, AdjacentWritesIsolated)
{
    StateBuffer buf;
    writeWord(buf, 0x0440, 0x1111);
    writeWord(buf, 0x0442, 0x2222);

    EXPECT_EQ(buf.readInt(0x0440, 0xFFFF, 0), 0x1111u);
    EXPECT_EQ(buf.readInt(0x0442, 0xFFFF, 0), 0x2222u);
}

// -----------------------------------------------------------------------------
// Overwrite: second write replaces first
// -----------------------------------------------------------------------------
TEST(StateBuffer, OverwriteUpdatesValue)
{
    StateBuffer buf;
    writeWord(buf, 0x0010, 0xAAAA);
    EXPECT_EQ(buf.readInt(0x0010, 0xFFFF, 0), 0xAAAAu);
    writeWord(buf, 0x0010, 0x5555);
    EXPECT_EQ(buf.readInt(0x0010, 0xFFFF, 0), 0x5555u);
}
