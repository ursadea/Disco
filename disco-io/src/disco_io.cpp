// =============================================================================
// disco-io/src/disco_io.cpp
// Public API facade implementation
// =============================================================================

#include "disco_io.h"

#include <iostream>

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
        [this](uint16_t addr, const uint8_t* data, uint16_t len) {
            onWrite(addr, data, len);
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
// Private — write callback (receive thread)
// ---------------------------------------------------------------------------

void DiscoIO::onWrite(uint16_t addr, const uint8_t* data, uint16_t len)
{
    buffer_.write(addr, data, len);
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
