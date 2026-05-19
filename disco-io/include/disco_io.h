#pragma once
// =============================================================================
// disco-io/include/disco_io.h
// Public API facade for the Disco-IO library.
// Owns and wires together the control registry, UDP receiver, and command sender.
//
// Architecture:
//   DCS (DiscoExport.lua) → JSON UDP packets on port 7779
//     → UdpReceiver → onDatagramReceived() → parse JSON sections
//       → state structs + push callbacks
//
//   Disco app calls command(id, value)
//     → registry_.findInput(id) → device_id, command_id
//       → sender_.clickDevice(device_id, command_id, value)
//         → "CLICK <device_id> <command_id> <value>\n" UDP to port 7780
//
// Telemetry sections parsed from each 20 Hz packet:
//   "args"     → individual cockpit arg deltas  → onArgChange callbacks
//   "flight"   → airspeed/altitude/attitude/vectors → onFlightUpdate
//   "nav"      → HSI / ILS / nav mode / waypoints  → onNavUpdate
//   "engine"   → RPM / EGT / fuel flow / hydraulics → onEngineUpdate
//   "mech"     → gear / flaps / control surfaces    → onMechUpdate
//   "weapons"  → weapon stations / cannon / CM      → onWeaponsUpdate
//   "warnings" → master caution panel flags         → onWarningsUpdate
//   "position" → lat/lon / unit/group identity      → onPositionUpdate
//   "contacts" → nearby aircraft (1 Hz, 20nm)       → onContactsUpdate
//   "rwr"      → ALR-46 RWR display (indicator 11)  → onRwrUpdate
// =============================================================================

#include "command_sender.h"
#include "control_registry.h"
#include "control_types.h"
#include "udp_receiver.h"

#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>

// nlohmann/json forward declarations are not sufficient for references in API;
// include here for private parser helper signatures.
#include <nlohmann/json.hpp>

namespace disco_io {

class DiscoIO {
public:
    // -------------------------------------------------------------------------
    // Configuration
    // -------------------------------------------------------------------------

    struct Config {
        std::string data_dir    = "data";        // directory containing F-4E.json
        std::string aircraft    = "F-4E";         // base name of the JSON file
        std::string listen_addr = "127.0.0.1";   // local bind address for telemetry (loopback by default; DCS runs on the same machine)
        uint16_t    export_port = 7779;           // UDP port receiving telemetry from DCS
        std::string import_host = "127.0.0.1";   // DCS host to send commands to
        uint16_t    import_port = 7780;           // UDP port DCS receives commands on
        /// When false the UDP receiver is not started (send-only / command-dispatch mode).
        /// readFloat() will always return 0.0f and callbacks never fire.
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
    /// The callback receives the value that triggered the change (captured atomically).
    /// WARNING (HIGH-5): During callback execution, other state getters (readFloat(),
    /// rwrState(), etc.) may return newer values than the one that triggered this
    /// callback. Callbacks should only use the provided 'value' parameter, not query
    /// additional state, to avoid TOCTOU inconsistencies.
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
    // Flight state  (airspeed, altitude, attitude, G, velocity vectors)
    // -------------------------------------------------------------------------

    using FlightCb = std::function<void(const FlightState&)>;

    /// Returns a snapshot of the latest flight state.
    FlightState flightState() const;

    /// Register a callback fired whenever the flight state changes.
    void onFlightUpdate(FlightCb cb);

    // -------------------------------------------------------------------------
    // Navigation state  (HSI, ILS, nav mode, waypoints)
    // -------------------------------------------------------------------------

    using NavCb = std::function<void(const NavState&)>;

    /// Returns a snapshot of the latest navigation state.
    NavState navState() const;

    /// Register a callback fired whenever the navigation state changes.
    void onNavUpdate(NavCb cb);

    // -------------------------------------------------------------------------
    // Engine state  (RPM, EGT, fuel flow, hydraulics, fuel quantities)
    // -------------------------------------------------------------------------

    using EngineCb = std::function<void(const EngineState&)>;

    /// Returns a snapshot of the latest engine state.
    EngineState engineState() const;

    /// Register a callback fired whenever the engine state changes.
    void onEngineUpdate(EngineCb cb);

    // -------------------------------------------------------------------------
    // Mechanization state  (gear, flaps, speedbrake, hook, canopy, surfaces)
    // -------------------------------------------------------------------------

    using MechCb = std::function<void(const MechState&)>;

    /// Returns a snapshot of the latest mechanization state.
    MechState mechState() const;

    /// Register a callback fired whenever the mechanization state changes.
    void onMechUpdate(MechCb cb);

    // -------------------------------------------------------------------------
    // Weapons state  (stations, cannon, chaff, flares)
    // -------------------------------------------------------------------------

    using WeaponsCb = std::function<void(const WeaponsState&)>;

    /// Returns a snapshot of the latest weapons state.
    WeaponsState weaponsState() const;

    /// Register a callback fired whenever the weapons state changes.
    void onWeaponsUpdate(WeaponsCb cb);

    // -------------------------------------------------------------------------
    // Warnings state  (master caution panel flags)
    // -------------------------------------------------------------------------

    using WarningsCb = std::function<void(const WarningsState&)>;

    /// Returns a snapshot of the latest warnings state.
    WarningsState warningsState() const;

    /// Register a callback fired whenever the warnings state changes.
    void onWarningsUpdate(WarningsCb cb);

    // -------------------------------------------------------------------------
    // Position state  (lat/lon, unit/group identity, coalition, radar)
    // -------------------------------------------------------------------------

    using PositionCb = std::function<void(const PositionState&)>;

    /// Returns a snapshot of the latest position state.
    PositionState positionState() const;

    /// Register a callback fired whenever the position state changes.
    void onPositionUpdate(PositionCb cb);

    // -------------------------------------------------------------------------
    // Contacts state  (nearby aircraft within 20nm, updated at 1 Hz)
    // -------------------------------------------------------------------------

    using ContactsCb = std::function<void(const ContactsState&)>;

    /// Returns a snapshot of the latest contacts state.
    ContactsState contactsState() const;

    /// Register a callback fired whenever the contacts list is updated.
    void onContactsUpdate(ContactsCb cb);

    // -------------------------------------------------------------------------
    // Utilities
    // -------------------------------------------------------------------------

    const ControlRegistry& registry() const { return registry_; }

private:
    using json = nlohmann::json;

    // Called from the UDP receive thread for each datagram
    void onDatagramReceived(const uint8_t* data, int len);

    // Called internally when a new arg value arrives
    void onArgUpdate(int arg_number, float value);

    // Per-section JSON handlers (called with already-parsed section values)
    void onRwrData(const json& section);
    void onFlightData(const json& section);
    void onNavData(const json& section);
    void onEngineData(const json& section);
    void onMechData(const json& section);
    void onWeaponsData(const json& section);
    void onWarningsData(const json& section);
    void onPositionData(const json& section);
    void onContactsData(const json& section);  // receives contacts array

    UdpReceiver     receiver_;
    CommandSender   sender_;
    ControlRegistry registry_;
    bool            initialized_ = false;  // HIGH-4: guard against double-init

    // Single mutex covers arg_values_, arg_callbacks_, and prev_arg_values_.
    // Previously arg_callbacks_ and prev_arg_values_ lived under a separate
    // arg_callbacks_mutex_, which created a TOCTOU race: two concurrent
    // onArgUpdate() calls could both pass the prev != value check and fire
    // the same callback twice.  Consolidating under one mutex eliminates that gap.
    mutable std::mutex                      arg_mutex_;
    std::unordered_map<int, float>          arg_values_;          // arg_number → latest value
    std::unordered_map<std::string, ArgCb>  arg_callbacks_;       // output id → callback  (guarded by arg_mutex_)
    std::unordered_map<std::string, float>  prev_arg_values_;     // output id → previous value  (guarded by arg_mutex_)

    mutable std::mutex  rwr_mutex_;
    RwrState            rwr_state_;
    RwrCb               rwr_callback_;
    bool                rwr_initialized_      = false;

    mutable std::mutex  flight_mutex_;
    FlightState         flight_state_;
    FlightCb            flight_callback_;
    bool                flight_initialized_   = false;

    mutable std::mutex  nav_mutex_;
    NavState            nav_state_;
    NavCb               nav_callback_;
    bool                nav_initialized_      = false;

    mutable std::mutex  engine_mutex_;
    EngineState         engine_state_;
    EngineCb            engine_callback_;
    bool                engine_initialized_   = false;

    mutable std::mutex  mech_mutex_;
    MechState           mech_state_;
    MechCb              mech_callback_;
    bool                mech_initialized_     = false;

    mutable std::mutex  weapons_mutex_;
    WeaponsState        weapons_state_;
    WeaponsCb           weapons_callback_;
    bool                weapons_initialized_  = false;

    mutable std::mutex  warnings_mutex_;
    WarningsState       warnings_state_;
    WarningsCb          warnings_callback_;
    bool                warnings_initialized_ = false;

    mutable std::mutex  position_mutex_;
    PositionState       position_state_;
    PositionCb          position_callback_;
    bool                position_initialized_ = false;

    mutable std::mutex  contacts_mutex_;
    ContactsState       contacts_state_;
    ContactsCb          contacts_callback_;
};

} // namespace disco_io
