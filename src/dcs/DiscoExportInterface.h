#pragma once

#include "ui/ui_event_queue.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace disco {

// =============================================================================
//  Contact — nearby aircraft from world object export
// =============================================================================
struct Contact {
    int         id       = 0;
    std::string name;
    int         coalition = 0;
    float       hdg_rad  = 0.0f;
    float       alt_m    = 0.0f;
    double      lat      = 0.0;
    double      lon      = 0.0;
    float       dist_m   = 0.0f;
};

// =============================================================================
//  OwnshipState — flight data received from DiscoExport.lua each frame
// =============================================================================
struct OwnshipState {
    double modelTime   = 0.0;
    std::string aircraftType;    // e.g. "F-4E-45MC"

    // ── Flight data ──────────────────────────────────────────────────────
    float  ias_ms      = 0.0f;   // Indicated airspeed  m/s  (× 1.944 → kts)
    float  tas_ms      = 0.0f;   // True airspeed        m/s
    float  mach        = 0.0f;
    float  alt_msl     = 0.0f;   // Barometric altitude  m    (× 3.281 → ft)
    float  alt_agl     = 0.0f;   // Radar altitude       m
    float  vs_ms       = 0.0f;   // Vertical speed       m/s
    float  hdg_rad     = 0.0f;   // Magnetic heading     rad  (× 57.296 → °)
    float  aoa_rad     = 0.0f;   // Angle of attack      rad
    float  sideslip_rad = 0.0f;  // Sideslip angle       rad
    float  slip_ball   = 0.0f;   // Slip ball position   -1..1
    float  pitch_rad   = 0.0f;   // Pitch                rad
    float  bank_rad    = 0.0f;   // Bank                 rad
    float  yaw_rad     = 0.0f;   // Yaw                  rad
    float  gx          = 0.0f;   // Longitudinal G
    float  gy          = 0.0f;   // Lateral G
    float  gz          = 0.0f;   // Normal G (pull)
    float  vel_x       = 0.0f;   // Velocity vector world coords m/s
    float  vel_y       = 0.0f;
    float  vel_z       = 0.0f;
    float  wind_x      = 0.0f;   // Wind vector world coords m/s
    float  wind_y      = 0.0f;
    float  wind_z      = 0.0f;

    // ── Navigation ───────────────────────────────────────────────────────
    float       hsi_heading = 0.0f;    // HSI heading       rad
    float       hsi_course  = 0.0f;    // HSI course        rad
    float       hsi_bearing = 0.0f;    // HSI bearing       rad
    float       hsi_dev     = 0.0f;    // Course deviation  rad
    float       glide_dev   = 0.0f;    // Glide slope dev   -1..1
    float       side_dev    = 0.0f;    // Localizer dev     -1..1
    float       radar_alt_m = 0.0f;    // Radar altimeter   m
    float       baro_mmhg   = 0.0f;    // Baro pressure     mmHg
    std::string nav_mode;              // "NAV", "BVR", "A2G", etc.
    std::string nav_submode;           // "ROUTE", "GUN", "TWS", etc.
    std::string acs_mode;              // "FOLLOW_ROUTE", "BARO_HOLD", etc.
    int         wp_num      = 0;       // Current waypoint number
    float       wp_speed    = 0.0f;    // Required speed m/s
    std::string wp_action;             // "TURNPOINT", "ATTACKPOINT", etc.

    // ── Engine ───────────────────────────────────────────────────────────
    float rpm_left     = 0.0f;   // Left engine RPM %
    float rpm_right    = 0.0f;   // Right engine RPM %
    float temp_left    = 0.0f;   // Left engine temp   °C
    float temp_right   = 0.0f;   // Right engine temp  °C
    float fuel_flow_l  = 0.0f;   // Left fuel flow     kg/s
    float fuel_flow_r  = 0.0f;   // Right fuel flow    kg/s
    float hyd_l        = 0.0f;   // Left hydraulic     kg/cm²
    float hyd_r        = 0.0f;   // Right hydraulic    kg/cm²
    float fuel_int_kg  = 0.0f;   // Internal fuel      kg
    float fuel_ext_kg  = 0.0f;   // External fuel      kg

    // ── Mechanization ────────────────────────────────────────────────────
    float gear_value      = 0.0f;  // 0=retracted, 1=extended
    float flaps_value     = 0.0f;  // 0=up, 1=full
    float speedbrake_value = 0.0f; // 0=off, 1=full
    float hook_value      = 0.0f;  // 0=up, 1=down
    float canopy_value    = 0.0f;  // 0=closed, 1=open
    float elevator_left   = 0.0f;  // -1..1
    float elevator_right  = 0.0f;
    float aileron_left    = 0.0f;
    float aileron_right   = 0.0f;
    float rudder          = 0.0f;

    // ── Weapons & countermeasures ────────────────────────────────────────
    int current_station = 0;    // 0 = none selected
    int cannon_rounds   = 0;
    int chaff_count     = 0;
    int flare_count     = 0;

    // ── Warnings ─────────────────────────────────────────────────────────
    bool master_warning  = false;
    bool autopilot_on    = false;
    bool canopy_open     = false;
    bool stall_warning   = false;
    bool gear_failure    = false;
    bool radar_failure   = false;
    bool eng_l_failure   = false;
    bool eng_r_failure   = false;

    // ── Position / identification ────────────────────────────────────────
    double      latitude     = 0.0;
    double      longitude    = 0.0;
    std::string unit_name;
    std::string group_name;
    int         coalition_id = 0;
    bool        radar_active = false;

    // ── Nearby contacts (world objects, rate-limited) ────────────────────
    std::vector<Contact> contacts;
};

// Callback for cockpit argument value changes.
// Called on the receive thread — do not call DCS APIs; only post events.
using ArgumentCallback = std::function<void(int argNum, float newVal, float oldVal)>;

// Callback fired when DCS connection state changes.
// connected=true: aircraft name is populated. connected=false: aircraft is empty.
// Called on the receive thread — implementations must be thread-safe.
using ConnectionCallback = std::function<void(bool connected, const std::string& aircraft)>;

// =============================================================================
//  DiscoExportInterface — Communication link to the DiscoExport.lua DCS plugin
//
//  Supports two transport modes:
//  1. Named Pipes (default, recommended) - No external dependencies
//     OUT (DCS → Disco): Named pipe \\.\pipe\DiscoExport (receive)
//     IN  (Disco → DCS): Named pipe \\.\pipe\DiscoCommand (send)
//  2. UDP (legacy fallback) - Requires working lua-socket.dll
//     OUT (DCS → Disco): UDP port 7779 (receive)
//     IN  (Disco → DCS): UDP port 7780 (send)
//
//  Thread-safe: all public methods may be called from any thread.
//  Events are posted to UIEventQueue for the main thread to dispatch.
// =============================================================================
class DiscoExportInterface {
public:
    explicit DiscoExportInterface(UIEventQueue* queue);
    ~DiscoExportInterface();

    DiscoExportInterface(const DiscoExportInterface&)            = delete;
    DiscoExportInterface& operator=(const DiscoExportInterface&) = delete;

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    /// Start listening using named pipes (recommended, no socket dependency).
    /// recvPipe: pipe name for DCS → Disco telemetry (default: "DiscoExport")
    /// sendPipe: pipe name for Disco → DCS commands (default: "DiscoCommand")
    bool StartNamedPipeListening(const std::string& recvPipe = "\\\\.\\pipe\\DiscoExport",
                                  const std::string& sendPipe = "\\\\.\\pipe\\DiscoCommand");

    /// Legacy UDP listening (requires working lua-socket.dll in DCS).
    bool StartListening(uint16_t recvPort  = 7779,
                        const std::string& sendHost = "127.0.0.1",
                        uint16_t sendPort  = 7780);

    void Stop();

    // ── State queries ─────────────────────────────────────────────────────────

    bool         IsConnected()    const { return m_connected.load(); }
    OwnshipState GetCurrentState() const;
    float        GetArgumentValue(int argNum) const;

    // ── Argument monitoring ────────────────────────────────────────────────────

    /// Register a cockpit argument to monitor. The callback fires on every
    /// packet where |newVal - lastVal| > 0.01. argName is used only for logs.
    void RegisterArgument(int argNum, std::string argName, ArgumentCallback cb);
    void UnregisterArgument(int argNum);

    // ── Connection callback ────────────────────────────────────────────────────

    /// Register a callback invoked whenever the DCS connection state changes.
    /// Called on the receive thread with the aircraft name (e.g. "F-4E-45MC")
    /// when connected, and an empty string when disconnected.
    void SetConnectionCallback(ConnectionCallback cb);

    // ── Command sending ────────────────────────────────────────────────────────

    /// Send a performClickableAction command to DiscoExport.lua.
    /// Wire format: "CLICK <deviceId> <cmdId> <value>\n"
    /// Returns true if the datagram was sent (does NOT confirm DCS received it).
    bool SendClick(int deviceId, int cmdId, float value,
                   const std::string& description = {});

    // ── Tuning ────────────────────────────────────────────────────────────────

    void SetHeartbeatTimeoutMs(int ms) { m_heartbeatTimeoutMs = ms; }

private:
    // ── Transport mode ─────────────────────────────────────────────────────────
    enum class TransportMode { None, UDP, NamedPipe };
    TransportMode m_transportMode{ TransportMode::None };

    // ── Named Pipe receive thread ──────────────────────────────────────────────
    void NamedPipeReceiveThreadFunc();
    void NamedPipeAcceptLoop();

    // Named pipe handles (Windows HANDLE stored as uintptr_t)
    uintptr_t m_recvPipeHandle{ static_cast<uintptr_t>(~0u) };
    uintptr_t m_sendPipeHandle{ static_cast<uintptr_t>(~0u) };
    std::string m_recvPipeName;
    std::string m_sendPipeName;

    // ── UDP receive thread ─────────────────────────────────────────────────────
    void ReceiveThreadFunc();
    void ParsePacket(const std::string& json);
    void CheckHeartbeat();
    void SetConnected(bool connected, const std::string& aircraft = {});

    // Argument monitoring entry
    struct ArgEntry {
        std::string      name;
        float            lastValue = -999.0f;  // sentinel: not yet populated
        ArgumentCallback callback;
    };

    // UIEventQueue — nullable (headless/test mode)
    UIEventQueue* m_queue;

    // Optional connection-state callback (set before StartListening)
    ConnectionCallback m_connectionCallback;

    // Sockets (WinSock2 HANDLEs stored as uintptr_t to avoid pulling in winsock2.h)
    uintptr_t   m_recvSocket{ static_cast<uintptr_t>(~0u) };
    uintptr_t   m_sendSocket{ static_cast<uintptr_t>(~0u) };
    std::string m_sendHost;
    uint16_t    m_sendPort{ 7780 };

    // Receive thread
    std::thread       m_thread;
    std::atomic<bool> m_running{ false };

    // Connection state
    std::atomic<bool> m_connected{ false };
    std::string       m_lastAircraft;
    std::chrono::steady_clock::time_point m_lastPacketTime;
    int               m_heartbeatTimeoutMs{ 2000 };

    // OwnshipState (protected by m_stateMutex)
    mutable std::mutex m_stateMutex;
    OwnshipState       m_state;

    // Argument table (protected by m_argMutex)
    mutable std::mutex               m_argMutex;
    std::unordered_map<int, ArgEntry> m_args;
};

} // namespace disco
