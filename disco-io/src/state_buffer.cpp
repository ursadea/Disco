// =============================================================================
// disco-io/src/state_buffer.cpp
// =============================================================================

#include "state_buffer.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <mutex>

namespace disco_io {

namespace {

constexpr uint32_t kStateBufferSize = 65536;

bool isRangeValid(uint16_t address, uint16_t length)
{
    return static_cast<uint32_t>(address) + static_cast<uint32_t>(length) <= kStateBufferSize;
}

} // namespace

uint16_t StateBuffer::readInt(uint16_t address, uint16_t mask, uint8_t shift_by) const
{
    if (!isRangeValid(address, static_cast<uint16_t>(sizeof(uint16_t)))) {
        std::cerr << "[disco-io] StateBuffer::readInt out of range: addr=" << address << "\n";
        return 0;
    }

    std::shared_lock lock(mutex_);
    uint16_t word = 0;
    // Safe little-endian read regardless of alignment
    std::memcpy(&word, buffer_ + address, sizeof(word));
    return static_cast<uint16_t>((word & mask) >> shift_by);
}

std::string StateBuffer::readString(uint16_t address, uint16_t max_length) const
{
    if (!isRangeValid(address, max_length)) {
        std::cerr << "[disco-io] StateBuffer::readString out of range: addr=" << address
                  << " len=" << max_length << "\n";
        return {};
    }

    std::shared_lock lock(mutex_);
    return std::string(reinterpret_cast<const char*>(buffer_ + address),
                       static_cast<std::size_t>(max_length));
}

void StateBuffer::write(uint16_t address, const uint8_t* data, uint16_t length)
{
    if (!data || length == 0) {
        return;
    }

    if (!isRangeValid(address, length)) {
        std::cerr << "[disco-io] StateBuffer::write out of range: addr=" << address
                  << " len=" << length << "\n";
        return;
    }

    std::unique_lock lock(mutex_);
    std::memcpy(buffer_ + address, data, static_cast<std::size_t>(length));
}

} // namespace disco_io
