#pragma once
// =============================================================================
// disco-io/include/disco_io.h
// Public API facade for the Disco-IO DCS-BIOS replacement library.
// Owns and wires together all sub-components.
// =============================================================================

#include "command_sender.h"
#include "control_registry.h"
#include "control_types.h"
#include "protocol_parser.h"
#include "state_buffer.h"
#include "udp_receiver.h"

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace disco_io {

class DiscoIO {
public:
    // -------------------------------------------------------------------------
    // Configuration
    // -------------------------------------------------------------------------

    struct Config {
        std::string data_dir       = "data";          // directory containing F-4E.json
        std::string aircraft       = "F-4E";          // base name of the JSON file
        std::string multicast_addr = "239.255.50.10"; // multicast group (shared with DCS-BIOS; port differentiates us)
        uint16_t    export_port    = 42674;           // Disco-IO export port (NOT 5010 — that is DCS-BIOS; using our own port avoids cross-contamination)
        std::string import_host    = "127.0.0.1";    // DCS host for commands
        uint16_t    import_port    = 7778;            // UDP port DCS listens on
        std::string local_iface    = "0.0.0.0";      // local interface for multicast join (0.0.0.0 = default adapter, same one DCS uses)
    };

    DiscoIO() = default;
    ~DiscoIO() { shutdown(); }

    // Non-copyable
    DiscoIO(const DiscoIO&)            = delete;
    DiscoIO& operator=(const DiscoIO&) = delete;

    /// Initialise all sub-components. Must be called before any other method.
    /// @return true on success
    bool init(const Config& cfg = {});

    /// Tear down all sub-components.
    void shutdown();

    // -------------------------------------------------------------------------
    // Outbound commands  (C++ → DCS)
    // -------------------------------------------------------------------------

    void setState    (const std::string& id, int value);
    void fixedStep   (const std::string& id, bool increment);
    void variableStep(const std::string& id, int delta);
    void action      (const std::string& id, const std::string& arg = "TOGGLE");

    // -------------------------------------------------------------------------
    // Inbound state reads (polled; DCS → buffer → here)
    // -------------------------------------------------------------------------

    /// Read an integer value for the named control.
    /// Returns 0 if the control is not found or has no integer output.
    uint16_t    readInt   (const std::string& id) const;

    /// Read a string value for the named control.
    /// Returns "" if the control is not found or has no string output.
    std::string readString(const std::string& id) const;

    // -------------------------------------------------------------------------
    // Push-model callbacks
    // -------------------------------------------------------------------------

    using IntCb    = std::function<void(const std::string& id, uint16_t value)>;
    using StringCb = std::function<void(const std::string& id, const std::string& value)>;
    using SyncCb   = std::function<void()>;

    /// Register a callback that fires whenever the integer value of 'id' changes.
    void onIntChange   (const std::string& id, IntCb    cb);

    /// Register a callback that fires whenever the string value of 'id' changes.
    void onStringChange(const std::string& id, StringCb cb);

    /// Register a callback that fires on every DCS-BIOS frame sync.
    void onFrameSync(SyncCb cb);

    // -------------------------------------------------------------------------
    // Utilities
    // -------------------------------------------------------------------------

    const ControlRegistry& registry() const { return registry_; }

private:
    // Called from the parser's write callback (receive thread)
    void onNamedWrite(const std::string& key, const std::string& value);

    // Called from the parser's frame-sync callback (receive thread)
    void onSync();

    StateBuffer      buffer_;
    ProtocolParser   parser_;
    UdpReceiver      receiver_;
    CommandSender    sender_;
    ControlRegistry  registry_;

    std::unordered_map<std::string, IntCb>    int_callbacks_;
    std::unordered_map<std::string, StringCb> string_callbacks_;
    std::vector<SyncCb>                       sync_callbacks_;

    // Cache previous integer values to detect changes
    mutable std::unordered_map<std::string, uint16_t>    prev_int_;
    mutable std::unordered_map<std::string, std::string> prev_str_;

    // Track which IDs have been fired at least once (so value=0 on first frame is not suppressed)
    mutable std::unordered_set<std::string> seen_int_;
    mutable std::unordered_set<std::string> seen_str_;
};

} // namespace disco_io
