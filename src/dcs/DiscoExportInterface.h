#pragma once

#include "ui/ui_event_queue.h"
#include <atomic>
#include <chrono>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace disco {

// =============================================================================
//  OwnshipState — flight data received from DiscoExport.lua each frame
// =============================================================================
struct OwnshipState {
    double modelTime   = 0.0;

    float  ias_ms      = 0.0f;   // Indicated airspeed  m/s  (× 1.944 → kts)
    float  tas_ms      = 0.0f;   // True airspeed        m/s
    float  mach        = 0.0f;
    float  alt_msl     = 0.0f;   // Barometric altitude  m    (× 3.281 → ft)
    float  alt_agl     = 0.0f;   // Radar altitude       m
    float  vs_ms       = 0.0f;   // Vertical speed       m/s
    float  hdg_rad     = 0.0f;   // Magnetic heading     rad  (× 57.296 → °)
    float  aoa_rad     = 0.0f;   // Angle of attack      rad
    float  gx          = 0.0f;   // Longitudinal G
    float  gy          = 0.0f;   // Lateral G
    float  gz          = 0.0f;   // Normal G (pull)
    float  fuel_int_kg = 0.0f;   // Internal fuel        kg
    float  fuel_ext_kg = 0.0f;   // External fuel        kg
    float  rpm_left    = 0.0f;   // Left engine RPM %
    float  rpm_right   = 0.0f;   // Right engine RPM %

    std::string aircraftType;    // e.g. "F-4E-45MC"
};

// Callback for cockpit argument value changes.
// Called on the receive thread — do not call DCS APIs; only post events.
using ArgumentCallback = std::function<void(int argNum, float newVal, float oldVal)>;

// Callback fired when DCS connection state changes.
// connected=true: aircraft name is populated. connected=false: aircraft is empty.
// Called on the receive thread — implementations must be thread-safe.
using ConnectionCallback = std::function<void(bool connected, const std::string& aircraft)>;

// =============================================================================
//  DiscoExportInterface — UDP link to the DiscoExport.lua DCS plugin
//
//  OUT (DCS → Disco): JSON telemetry on port 7779 (receive)
//  IN  (Disco → DCS): plain-text CLICK commands on port 7780 (send)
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

    /// Bind the receive socket and start the receive thread.
    /// sendHost / sendPort: where to send CLICK commands (DCS inbound).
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
    // Receive thread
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
