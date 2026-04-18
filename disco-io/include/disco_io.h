#pragma once
// =============================================================================
// disco-io/include/disco_io.h
// Public API facade for the Disco-IO library.
// Owns and wires together the control registry, UDP receiver, and command sender.
//
// Architecture:
//   DCS (DiscoExport.lua) → JSON UDP packets on port 7779
//     → UdpReceiver → onDatagramReceived() → parse JSON "args" section
//       → arg_values_ map (arg_number → float)
//
//   Disco app calls command(id, value)
//     → registry_.findInput(id) → device_id, command_id
//       → sender_.clickDevice(device_id, command_id, value)
//         → "CLICK <device_id> <command_id> <value>\n" UDP to port 7780
// =============================================================================

#include "command_sender.h"
#include "control_registry.h"
#include "control_types.h"
#include "udp_receiver.h"

#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

namespace disco_io {

class DiscoIO {
public:
    // -------------------------------------------------------------------------
    // Configuration
    // -------------------------------------------------------------------------

    struct Config {
        std::string data_dir    = "data";        // directory containing F-4E.json
        std::string aircraft    = "F-4E";         // base name of the JSON file
        std::string listen_addr = "0.0.0.0";     // local bind address for telemetry
        uint16_t    export_port = 7779;           // UDP port receiving telemetry from DCS
        std::string import_host = "127.0.0.1";   // DCS host to send commands to
        uint16_t    import_port = 7780;           // UDP port DCS receives commands on
        /// When false the UDP receiver is not started (send-only / command-dispatch mode).
        /// readFloat() will always return 0.0f and onArgChange() callbacks never fire.
        /// Use this when another component (e.g. DiscoExportInterface) already owns port 7779.
        bool        receive_enabled = true;
    };

    DiscoIO() = default;
    ~DiscoIO() { shutdown(); }

    // Non-copyable
    DiscoIO(const DiscoIO&)            = delete;
    DiscoIO& operator=(const DiscoIO&) = delete;

    /// Initialise all sub-components. Must be called before any other method.
    bool init(const Config& cfg = {});

    /// Tear down all sub-components.
    void shutdown();

    // -------------------------------------------------------------------------
    // Outbound commands  (Disco → DCS)
    // -------------------------------------------------------------------------

    /// Send a CLICK command to DCS using the input definition for 'id'.
    /// Looks up device_id and command_id from the registry.
    /// No-op and logs a warning if 'id' is not found.
    void command(const std::string& id, float value);

    /// Send a raw string datagram directly to DCS (port 7780).
    /// Useful for debug/diagnostic commands such as "INDICATOR_SCAN\n".
    void sendRaw(const std::string& msg);

    // -------------------------------------------------------------------------
    // Inbound state reads  (polled; DCS → arg_values_ → here)
    // -------------------------------------------------------------------------

    /// Read the latest float value for the output identified by 'id'.
    /// Returns 0.0f if the ID is not found or no data has been received yet.
    float readFloat(const std::string& id) const;

    // -------------------------------------------------------------------------
    // Push-model callbacks
    // -------------------------------------------------------------------------

    using ArgCb = std::function<void(const std::string& id, float value)>;

    /// Register a callback fired whenever the float value of output 'id' changes.
    void onArgChange(const std::string& id, ArgCb cb);

    // -------------------------------------------------------------------------
    // RWR state  (ALR-46 display via indicator 11)
    // -------------------------------------------------------------------------

    using RwrCb = std::function<void(const RwrState&)>;

    /// Returns a snapshot of the latest RWR state.
    RwrState rwrState() const;

    /// Register a callback fired whenever the RWR state changes.
    void onRwrUpdate(RwrCb cb);

    // -------------------------------------------------------------------------
    // Flight state  (IAS, TAS, Mach, altitude, VS, heading, AoA)
    // -------------------------------------------------------------------------

    using FlightCb = std::function<void(const FlightState&)>;

    /// Returns a snapshot of the latest flight state.
    FlightState flightState() const;

    /// Register a callback fired whenever the flight state changes.
    void onFlightUpdate(FlightCb cb);

    // -------------------------------------------------------------------------
    // Utilities
    // -------------------------------------------------------------------------

    const ControlRegistry& registry() const { return registry_; }

private:
    // Called from the UDP receive thread for each datagram
    void onDatagramReceived(const uint8_t* data, int len);

    // Called internally when a new arg value arrives
    void onArgUpdate(int arg_number, float value);

    // Called internally when an "rwr" JSON object string is received
    void onRwrData(const std::string& rwrJson);

    // Called internally when a "flight" JSON object string is received
    void onFlightData(const std::string& flightJson);

    UdpReceiver     receiver_;
    CommandSender   sender_;
    ControlRegistry registry_;

    mutable std::mutex                      arg_mutex_;
    std::unordered_map<int, float>          arg_values_;          // arg_number → latest value
    std::unordered_map<std::string, ArgCb>  arg_callbacks_;       // output id → callback
    std::unordered_map<std::string, float>  prev_arg_values_;     // output id → previous value

    mutable std::mutex  rwr_mutex_;
    RwrState            rwr_state_;
    RwrCb               rwr_callback_;

    mutable std::mutex  flight_mutex_;
    FlightState         flight_state_;
    FlightCb            flight_callback_;
};

} // namespace disco_io
