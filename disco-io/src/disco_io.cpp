// =============================================================================
// disco-io/src/disco_io.cpp
// Public API facade implementation
// =============================================================================

#include "disco_io.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace disco_io {

// ---------------------------------------------------------------------------
// init()
// ---------------------------------------------------------------------------

bool DiscoIO::init(const Config& cfg)
{
    // 1. Load control definitions
    std::string jsonPath = cfg.data_dir + "/" + cfg.aircraft + ".json";
    if (!registry_.load(jsonPath)) {
        std::cerr << "[disco-io] DiscoIO::init failed: could not load '" << jsonPath << "'\n";
        return false;
    }

    // 2. Set up command sender (DCS import port)
    if (!sender_.init(cfg.import_host, cfg.import_port)) {
        std::cerr << "[disco-io] DiscoIO::init failed: CommandSender could not open socket\n";
        return false;
    }

    // 3. Wire parser callbacks
    parser_.setWriteCallback(
        [this](const std::string& key, const std::string& value) {
            onNamedWrite(key, value);
        });

    parser_.setFrameSyncCallback(
        [this]() {
            onSync();
        });

    // 4. Start UDP receiver (DCS export multicast)
    if (!receiver_.start(cfg.multicast_addr, cfg.export_port,
                          cfg.local_iface, &parser_)) {
        std::cerr << "[disco-io] DiscoIO::init failed: UdpReceiver could not start\n";
        sender_.shutdown();
        return false;
    }

    return true;
}

// ---------------------------------------------------------------------------
// shutdown()
// ---------------------------------------------------------------------------

void DiscoIO::shutdown()
{
    receiver_.stop();
    sender_.shutdown();
}

// ---------------------------------------------------------------------------
// Outbound commands
// ---------------------------------------------------------------------------

void DiscoIO::setState(const std::string& id, int value)
{
    sender_.setState(id, value);
}

void DiscoIO::fixedStep(const std::string& id, bool increment)
{
    sender_.fixedStep(id, increment);
}

void DiscoIO::variableStep(const std::string& id, int delta)
{
    sender_.variableStep(id, delta);
}

void DiscoIO::action(const std::string& id, const std::string& arg)
{
    sender_.action(id, arg);
}

// ---------------------------------------------------------------------------
// Inbound state reads
// ---------------------------------------------------------------------------

uint16_t DiscoIO::readInt(const std::string& id) const
{
    const ControlDef* def = registry_.find(id);
    if (!def) return 0;

    for (const auto& out : def->outputs) {
        if (out.type == OutputType::Integer) {
            return buffer_.readInt(out.address, out.mask, out.shift_by);
        }
    }
    return 0;
}

std::string DiscoIO::readString(const std::string& id) const
{
    const ControlDef* def = registry_.find(id);
    if (!def) return {};

    for (const auto& out : def->outputs) {
        if (out.type == OutputType::String) {
            return buffer_.readString(out.address, out.max_length);
        }
    }
    return {};
}

// ---------------------------------------------------------------------------
// Callback registration
// ---------------------------------------------------------------------------

void DiscoIO::onIntChange(const std::string& id, IntCb cb)
{
    int_callbacks_[id] = std::move(cb);
}

void DiscoIO::onStringChange(const std::string& id, StringCb cb)
{
    string_callbacks_[id] = std::move(cb);
}

void DiscoIO::onFrameSync(SyncCb cb)
{
    sync_callbacks_.push_back(std::move(cb));
}

// ---------------------------------------------------------------------------
// Private — named-write callback (receive thread)
// Called by the parser for each KEY:VALUE token in a received datagram.
// Looks up the control definition by identifier, packs the logical value into
// the 16-bit word format expected by StateBuffer, and writes it to the buffer.
// Unknown keys (foreign packets or unregistered controls) are silently ignored.
// ---------------------------------------------------------------------------

void DiscoIO::onNamedWrite(const std::string& key, const std::string& value)
{
    const ControlDef* def = registry_.find(key);
    if (!def) return; // unknown key — silently discard

    for (const auto& out : def->outputs) {
        if (out.type == OutputType::Integer) {
            // Parse the logical value (unsigned decimal integer)
            char* end_ptr = nullptr;
            const unsigned long logical = std::strtoul(value.c_str(), &end_ptr, 10);
            if (end_ptr == value.c_str()) return; // no digits parsed — malformed

            // Pack: word = (logical << shift_by) & mask
            // This is the inverse of StateBuffer::readInt: (word & mask) >> shift_by
            const uint16_t word = static_cast<uint16_t>(
                (static_cast<uint32_t>(logical) << out.shift_by) & out.mask);

            const uint8_t bytes[2] = {
                static_cast<uint8_t>(word & 0xFF),
                static_cast<uint8_t>((word >> 8) & 0xFF)
            };
            buffer_.write(out.address, bytes, 2);

        } else if (out.type == OutputType::String) {
            // Pad or truncate to exactly max_length bytes
            std::string padded = value;
            if (static_cast<uint16_t>(padded.size()) < out.max_length) {
                padded.resize(out.max_length, '\0');
            } else {
                padded.resize(out.max_length);
            }
            buffer_.write(out.address,
                          reinterpret_cast<const uint8_t*>(padded.data()),
                          out.max_length);
        }
    }
}

// ---------------------------------------------------------------------------
// Private — frame-sync callback (receive thread)
// Fire all registered callbacks if values have changed.
// ---------------------------------------------------------------------------

void DiscoIO::onSync()
{
    // Fire all frame-sync callbacks
    for (auto& cb : sync_callbacks_) {
        cb();
    }

    // Fire integer-change callbacks.
    // Always fire on the FIRST sync for an ID so that a DCS-reported value of 0
    // is not silently suppressed by the prev==0 / val==0 comparison.
    for (auto& [id, cb] : int_callbacks_) {
        const ControlDef* def = registry_.find(id);
        if (!def) continue;
        for (const auto& out : def->outputs) {
            if (out.type != OutputType::Integer) continue;
            uint16_t val  = buffer_.readInt(out.address, out.mask, out.shift_by);
            auto&    prev = prev_int_[id];
            bool first    = (seen_int_.find(id) == seen_int_.end());
            if (first || val != prev) {
                seen_int_.insert(id);
                prev = val;
                cb(id, val);
            }
        }
    }

    // Fire string-change callbacks (same first-fire logic).
    for (auto& [id, cb] : string_callbacks_) {
        const ControlDef* def = registry_.find(id);
        if (!def) continue;
        for (const auto& out : def->outputs) {
            if (out.type != OutputType::String) continue;
            std::string val  = buffer_.readString(out.address, out.max_length);
            auto&       prev = prev_str_[id];
            bool first       = (seen_str_.find(id) == seen_str_.end());
            if (first || val != prev) {
                seen_str_.insert(id);
                prev = val;
                cb(id, val);
            }
        }
    }
}

} // namespace disco_io
