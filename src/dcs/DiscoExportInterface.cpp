#include "dcs/DiscoExportInterface.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <iostream>

// WinSock2 — must be included before windows.h
#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
   using socket_t = SOCKET;
#  define INVALID_SOCK INVALID_SOCKET
#  define CLOSE_SOCK   closesocket
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <unistd.h>
#  include <fcntl.h>
   using socket_t = int;
#  define INVALID_SOCK (-1)
#  define CLOSE_SOCK   close
#endif

namespace disco {

namespace {
    inline socket_t toSock(uintptr_t h) {
        return static_cast<socket_t>(h);
    }
    inline bool sockValid(uintptr_t h) {
        return toSock(h) != static_cast<socket_t>(INVALID_SOCK);
    }
}

// =============================================================================
//  Construction / destruction
// =============================================================================

DiscoExportInterface::DiscoExportInterface(UIEventQueue* queue)
    : m_queue(queue)
{
#if defined(_WIN32)
    WSADATA wsaData{};
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

DiscoExportInterface::~DiscoExportInterface() {
    Stop();
#if defined(_WIN32)
    WSACleanup();
#endif
}

// =============================================================================
//  StartListening
// =============================================================================

bool DiscoExportInterface::StartListening(uint16_t recvPort,
                                          const std::string& sendHost,
                                          uint16_t sendPort) {
    if (m_running.load()) return true;

    m_sendHost = sendHost;
    m_sendPort = sendPort;

    // ── Receive socket ────────────────────────────────────────────────────────
    socket_t rs = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (rs == static_cast<socket_t>(INVALID_SOCK)) {
        std::cerr << "[DiscoExportInterface] socket() failed\n";
        return false;
    }

    // Allow reuse so multiple tools can listen on the same port
    int yes = 1;
    ::setsockopt(rs, SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&yes), sizeof(yes));

    // 100 ms receive timeout so the thread can check m_running and heartbeat
#if defined(_WIN32)
    DWORD tv = 100;
    ::setsockopt(rs, SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    struct timeval tv{ 0, 100'000 };
    ::setsockopt(rs, SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&tv), sizeof(tv));
#endif

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(recvPort);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (::bind(rs, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
#if defined(_WIN32)
        int err = WSAGetLastError();
        std::cerr << "[DiscoExportInterface] bind() on port " << recvPort << " failed (WinSock error " << err << ")\n";
        if (err == WSAEADDRINUSE) {
            std::cerr << "  Port " << recvPort << " is already in use by another application.\n";
            std::cerr << "  Check for DCS-BIOS or another Disco instance using this port.\n";
        } else if (err == WSAEACCES) {
            std::cerr << "  Access denied. Try running as administrator or check firewall settings.\n";
        }
#else
        std::cerr << "[DiscoExportInterface] bind() on port " << recvPort << " failed\n";
#endif
        CLOSE_SOCK(rs);
        return false;
    }

    m_recvSocket = static_cast<uintptr_t>(rs);

    // ── Send socket ───────────────────────────────────────────────────────────
    socket_t ss = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (ss == static_cast<socket_t>(INVALID_SOCK)) {
#if defined(_WIN32)
        int err = WSAGetLastError();
        std::cerr << "[DiscoExportInterface] send socket() failed (WinSock error " << err << ")\n";
#else
        std::cerr << "[DiscoExportInterface] send socket() failed\n";
#endif
        CLOSE_SOCK(rs);
        m_recvSocket = static_cast<uintptr_t>(~0u);
        return false;
    }
    m_sendSocket = static_cast<uintptr_t>(ss);

    // ── Start receive thread ──────────────────────────────────────────────────
    m_running.store(true);
    m_lastPacketTime = std::chrono::steady_clock::now();
    m_thread = std::thread(&DiscoExportInterface::ReceiveThreadFunc, this);

    std::cout << "[DiscoExportInterface] Listening on port " << recvPort
              << ", sending to " << sendHost << ":" << sendPort << "\n";
    std::cout << "[DiscoExportInterface] DCS connection diagnostics:\n";
    std::cout << "  - Ensure DiscoExport.lua is installed in Saved Games\\DCS\\Scripts\\Disco\\\n";
    std::cout << "  - Ensure Export.lua includes the Disco loader code\n";
    std::cout << "  - Check DCS log for 'DISCO' entries to verify plugin loaded\n";
    std::cout << "  - If no connection: check Windows Firewall allows UDP " << recvPort << "/" << sendPort << "\n";
    return true;
}

// =============================================================================
//  StartNamedPipeListening
// =============================================================================

bool DiscoExportInterface::StartNamedPipeListening(const std::string& recvPipe,
                                                    const std::string& sendPipe) {
#if !defined(_WIN32)
    std::cerr << "[DiscoExportInterface] Named pipes are only supported on Windows.\n";
    return false;
#else
    if (m_running.load()) return true;

    m_transportMode = TransportMode::NamedPipe;
    m_recvPipeName = recvPipe;
    m_sendPipeName = sendPipe;

    // ── Create receive pipe (DCS → Disco) ──────────────────────────────────
    // DCS (Lua) will connect as a client and write telemetry JSON
    HANDLE hRecv = ::CreateNamedPipeA(
        recvPipe.c_str(),
        PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1,          // Max instances
        0,          // Out buffer (not used - inbound only)
        65536,      // In buffer (telemetry JSON can be large)
        0,          // Default timeout
        nullptr     // Security attributes
    );

    if (hRecv == INVALID_HANDLE_VALUE) {
        DWORD err = ::GetLastError();
        std::cerr << "[DiscoExportInterface] CreateNamedPipe('" << recvPipe
                  << "') failed (error " << err << ")\n";
        if (err == ERROR_ACCESS_DENIED) {
            std::cerr << "  Access denied - pipe name may already exist or permissions issue.\n";
        }
        return false;
    }
    m_recvPipeHandle = reinterpret_cast<uintptr_t>(hRecv);

    // ── Create send pipe (Disco → DCS) ─────────────────────────────────────
    // Disco writes commands, DCS (Lua) connects as a client and reads them
    HANDLE hSend = ::CreateNamedPipeA(
        sendPipe.c_str(),
        PIPE_ACCESS_OUTBOUND,
        PIPE_TYPE_MESSAGE | PIPE_WAIT,
        1,          // Max instances
        65536,      // Out buffer
        0,          // In buffer (not used - outbound only)
        0,          // Default timeout
        nullptr     // Security attributes
    );

    if (hSend == INVALID_HANDLE_VALUE) {
        DWORD err = ::GetLastError();
        std::cerr << "[DiscoExportInterface] CreateNamedPipe('" << sendPipe
                  << "') failed (error " << err << ")\n";
        ::CloseHandle(hRecv);
        m_recvPipeHandle = static_cast<uintptr_t>(~0u);
        return false;
    }
    m_sendPipeHandle = reinterpret_cast<uintptr_t>(hSend);

    // ── Start receive thread ───────────────────────────────────────────────
    m_running.store(true);
    m_lastPacketTime = std::chrono::steady_clock::now();
    m_thread = std::thread(&DiscoExportInterface::NamedPipeReceiveThreadFunc, this);

    std::cout << "[DiscoExportInterface] Named pipe mode started\n";
    std::cout << "  Receive pipe: " << recvPipe << "\n";
    std::cout << "  Send pipe: " << sendPipe << "\n";
    std::cout << "[DiscoExportInterface] Waiting for DCS Lua connection...\n";
    return true;
#endif
}

// =============================================================================
//  Stop
// =============================================================================

void DiscoExportInterface::Stop() {
    m_running.store(false);

    if (m_thread.joinable()) {
        m_thread.join();
    }

    // Close UDP sockets if in UDP mode
    if (sockValid(m_recvSocket)) {
        CLOSE_SOCK(toSock(m_recvSocket));
        m_recvSocket = static_cast<uintptr_t>(~0u);
    }
    if (sockValid(m_sendSocket)) {
        CLOSE_SOCK(toSock(m_sendSocket));
        m_sendSocket = static_cast<uintptr_t>(~0u);
    }

#if defined(_WIN32)
    // Close named pipe handles if in named pipe mode
    if (m_recvPipeHandle != static_cast<uintptr_t>(~0u)) {
        ::CloseHandle(reinterpret_cast<HANDLE>(m_recvPipeHandle));
        m_recvPipeHandle = static_cast<uintptr_t>(~0u);
    }
    if (m_sendPipeHandle != static_cast<uintptr_t>(~0u)) {
        ::CloseHandle(reinterpret_cast<HANDLE>(m_sendPipeHandle));
        m_sendPipeHandle = static_cast<uintptr_t>(~0u);
    }
#endif

    m_transportMode = TransportMode::None;
}

// =============================================================================
//  Named Pipe receive thread (Windows only)
// =============================================================================

#if defined(_WIN32)
void DiscoExportInterface::NamedPipeReceiveThreadFunc() {
    constexpr int kBufSize = 16384;
    char buf[kBufSize];

    while (m_running.load()) {
        // Wait for a client to connect to the receive pipe
        HANDLE hRecv = reinterpret_cast<HANDLE>(m_recvPipeHandle);
        HANDLE hSend = reinterpret_cast<HANDLE>(m_sendPipeHandle);

        std::cout << "[DiscoExportInterface] Waiting for DCS connection on named pipe...\n";

        // ConnectNamedPipe blocks until a client connects
        BOOL connected = ::ConnectNamedPipe(hRecv, nullptr);
        if (!connected && ::GetLastError() == ERROR_PIPE_CONNECTED) {
            connected = TRUE;  // Client connected before we called ConnectNamedPipe
        }

        if (!connected) {
            DWORD err = ::GetLastError();
            std::cerr << "[DiscoExportInterface] ConnectNamedPipe failed (error " << err << ")\n";
            if (!m_running.load()) break;
            ::Sleep(1000);
            continue;
        }

        std::cout << "[DiscoExportInterface] DCS connected via named pipe!\n";
        SetConnected(true);

        // Connect the send pipe (DCS will connect as client)
        BOOL sendConnected = ::ConnectNamedPipe(hSend, nullptr);
        if (!sendConnected && ::GetLastError() == ERROR_PIPE_CONNECTED) {
            sendConnected = TRUE;
        }

        // Read loop - process messages until disconnect
        while (m_running.load()) {
            DWORD bytesRead = 0;
            BOOL readOk = ::ReadFile(hRecv, buf, kBufSize - 1, &bytesRead, nullptr);

            if (!readOk || bytesRead == 0) {
                DWORD err = ::GetLastError();
                if (err == ERROR_BROKEN_PIPE) {
                    std::cout << "[DiscoExportInterface] DCS disconnected (pipe broken)\n";
                } else if (err != ERROR_OPERATION_ABORTED) {
                    std::cerr << "[DiscoExportInterface] ReadFile error " << err << "\n";
                }
                break;
            }

            buf[bytesRead] = '\0';
            m_lastPacketTime = std::chrono::steady_clock::now();
            ParsePacket(std::string(buf, bytesRead));
        }

        // Disconnect and prepare for next client
        SetConnected(false);
        ::DisconnectNamedPipe(hRecv);
        ::DisconnectNamedPipe(hSend);

        if (m_running.load()) {
            std::cout << "[DiscoExportInterface] Waiting for DCS to reconnect...\n";
        }
    }
}
#endif

// =============================================================================
//  Public accessors
// =============================================================================

OwnshipState DiscoExportInterface::GetCurrentState() const {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    return m_state;
}

float DiscoExportInterface::GetArgumentValue(int argNum) const {
    std::lock_guard<std::mutex> lk(m_argMutex);
    auto it = m_args.find(argNum);
    return (it != m_args.end()) ? it->second.lastValue : 0.0f;
}

// =============================================================================
//  Argument monitoring registration
// =============================================================================

void DiscoExportInterface::RegisterArgument(int argNum,
                                             std::string argName,
                                             ArgumentCallback cb) {
    std::lock_guard<std::mutex> lk(m_argMutex);
    ArgEntry& e = m_args[argNum];
    e.name      = std::move(argName);
    e.callback  = std::move(cb);
    // lastValue stays at -999 sentinel until first packet populates it
}

void DiscoExportInterface::UnregisterArgument(int argNum) {
    std::lock_guard<std::mutex> lk(m_argMutex);
    m_args.erase(argNum);
}

// =============================================================================
//  Connection callback registration
// =============================================================================

void DiscoExportInterface::SetConnectionCallback(ConnectionCallback cb) {
    m_connectionCallback = std::move(cb);
}

// =============================================================================
//  SendClick
// =============================================================================

bool DiscoExportInterface::SendClick(int deviceId, int cmdId, float value,
                                      const std::string& description) {
    char buf[96];
    int  len = std::snprintf(buf, sizeof(buf),
                             "CLICK %d %d %.4f\n", deviceId, cmdId, value);

    bool ok = false;

    if (m_transportMode == TransportMode::NamedPipe) {
#if defined(_WIN32)
        // Send via named pipe
        HANDLE hSend = reinterpret_cast<HANDLE>(m_sendPipeHandle);
        if (hSend == INVALID_HANDLE_VALUE || hSend == nullptr) {
            return false;
        }
        DWORD bytesWritten = 0;
        ok = ::WriteFile(hSend, buf, static_cast<DWORD>(len), &bytesWritten, nullptr);
        ok = ok && (bytesWritten == static_cast<DWORD>(len));
#endif
    } else {
        // Send via UDP (legacy)
        if (!sockValid(m_sendSocket)) return false;

        sockaddr_in dest{};
        dest.sin_family      = AF_INET;
        dest.sin_port        = htons(m_sendPort);
        ::inet_pton(AF_INET, m_sendHost.c_str(), &dest.sin_addr);

        ok = (::sendto(toSock(m_sendSocket), buf, len, 0,
                             reinterpret_cast<sockaddr*>(&dest),
                             sizeof(dest)) == len);
    }

    // Post to debug panel (COMMAND_SENT)
    if (ok && m_queue) {
        std::string line = description.empty()
            ? std::string(buf, static_cast<size_t>(len > 0 ? len - 1 : 0))
            : description + " → " + std::string(buf, static_cast<size_t>(len > 0 ? len - 1 : 0));
        m_queue->Push(UIEvent::CommandSent(line));
    }

    return ok;
}

// =============================================================================
//  Receive thread
// =============================================================================

void DiscoExportInterface::ReceiveThreadFunc() {
    constexpr int kBufSize = 16384;  // Increased for nested JSON with world objects
    char buf[kBufSize];

    while (m_running.load()) {
        int n = ::recv(toSock(m_recvSocket), buf, kBufSize - 1, 0);

        if (n > 0) {
            buf[n] = '\0';
            m_lastPacketTime = std::chrono::steady_clock::now();
            ParsePacket(std::string(buf, static_cast<size_t>(n)));

            if (!m_connected.load()) {
                // Connection just came up — SetConnected posts the event
                std::lock_guard<std::mutex> lk(m_stateMutex);
                SetConnected(true, m_state.aircraftType);
            }
        }

        CheckHeartbeat();
    }
}

// =============================================================================
//  CheckHeartbeat
// =============================================================================

void DiscoExportInterface::CheckHeartbeat() {
    if (!m_connected.load()) return;

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - m_lastPacketTime)
                   .count();

    if (elapsed > m_heartbeatTimeoutMs) {
        SetConnected(false);
    }
}

// =============================================================================
//  SetConnected  (called on receive thread — queue-safe)
// =============================================================================

void DiscoExportInterface::SetConnected(bool connected,
                                        const std::string& aircraft) {
    bool was = m_connected.exchange(connected);
    if (was == connected) {
        // Check if aircraft name changed while already connected
        if (connected && aircraft != m_lastAircraft && !aircraft.empty()) {
            m_lastAircraft = aircraft;
            if (m_queue)
                m_queue->Push(UIEvent::DCSConnectionChange(true, aircraft));
            if (m_connectionCallback)
                m_connectionCallback(true, aircraft);
        }
        return;
    }

    if (connected) {
        m_lastAircraft = aircraft;
        std::cout << "[DiscoExportInterface] DCS connected — aircraft: "
                  << (aircraft.empty() ? "(unknown)" : aircraft) << "\n";
    } else {
        m_lastAircraft.clear();
        std::cout << "[DiscoExportInterface] DCS disconnected (heartbeat timeout)\n";
    }

    if (m_queue)
        m_queue->Push(UIEvent::DCSConnectionChange(connected, aircraft));
    if (m_connectionCallback)
        m_connectionCallback(connected, aircraft);
}

// =============================================================================
//  ParsePacket  — nested JSON parse using nlohmann::json (v2.0 format)
// =============================================================================

void DiscoExportInterface::ParsePacket(const std::string& json) {
    try {
        auto j = nlohmann::json::parse(json, nullptr, /*exceptions=*/false);
        if (!j.is_object()) return;

        // ── Top-level fields ─────────────────────────────────────────────
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_state.modelTime    = j.value("t", 0.0);
            m_state.aircraftType = j.value("ac", std::string{});

            // ── Flight data ──────────────────────────────────────────────
            if (j.contains("flight") && j["flight"].is_object()) {
                auto& f = j["flight"];
                m_state.ias_ms        = f.value("ias", 0.0f);
                m_state.tas_ms        = f.value("tas", 0.0f);
                m_state.mach          = f.value("mach", 0.0f);
                m_state.alt_msl       = f.value("alt", 0.0f);
                m_state.alt_agl       = f.value("agl", 0.0f);
                m_state.vs_ms         = f.value("vs", 0.0f);
                m_state.hdg_rad       = f.value("hdg", 0.0f);
                m_state.aoa_rad       = f.value("aoa", 0.0f);
                m_state.sideslip_rad  = f.value("sideslip", 0.0f);
                m_state.slip_ball     = f.value("slip_ball", 0.0f);
                m_state.pitch_rad     = f.value("pitch", 0.0f);
                m_state.bank_rad      = f.value("bank", 0.0f);
                m_state.yaw_rad       = f.value("yaw", 0.0f);
                m_state.gx            = f.value("gx", 0.0f);
                m_state.gy            = f.value("gy", 0.0f);
                m_state.gz            = f.value("gz", 0.0f);
                m_state.vel_x         = f.value("vx", 0.0f);
                m_state.vel_y         = f.value("vy", 0.0f);
                m_state.vel_z         = f.value("vz", 0.0f);
                m_state.wind_x        = f.value("wx", 0.0f);
                m_state.wind_y        = f.value("wy", 0.0f);
                m_state.wind_z        = f.value("wz", 0.0f);
            }

            // ── Navigation ───────────────────────────────────────────────
            if (j.contains("nav") && j["nav"].is_object()) {
                auto& n = j["nav"];
                m_state.hsi_heading  = n.value("hsi_hdg", 0.0f);
                m_state.hsi_course   = n.value("hsi_course", 0.0f);
                m_state.hsi_bearing  = n.value("hsi_bearing", 0.0f);
                m_state.hsi_dev      = n.value("hsi_dev", 0.0f);
                m_state.glide_dev    = n.value("glide_dev", 0.0f);
                m_state.side_dev     = n.value("side_dev", 0.0f);
                m_state.radar_alt_m  = n.value("radar_alt", 0.0f);
                m_state.baro_mmhg    = n.value("baro_mmhg", 0.0f);
                m_state.nav_mode     = n.value("mode", std::string{});
                m_state.nav_submode  = n.value("submode", std::string{});
                m_state.acs_mode     = n.value("acs", std::string{});
                m_state.wp_num       = n.value("wp_num", 0);
                m_state.wp_speed     = n.value("wp_speed", 0.0f);
                m_state.wp_action    = n.value("wp_action", std::string{});
            }

            // ── Engine ───────────────────────────────────────────────────
            if (j.contains("engine") && j["engine"].is_object()) {
                auto& e = j["engine"];
                m_state.rpm_left    = e.value("rpm_l", 0.0f);
                m_state.rpm_right   = e.value("rpm_r", 0.0f);
                m_state.temp_left   = e.value("temp_l", 0.0f);
                m_state.temp_right  = e.value("temp_r", 0.0f);
                m_state.fuel_flow_l = e.value("fuel_flow_l", 0.0f);
                m_state.fuel_flow_r = e.value("fuel_flow_r", 0.0f);
                m_state.hyd_l       = e.value("hyd_l", 0.0f);
                m_state.hyd_r       = e.value("hyd_r", 0.0f);
                m_state.fuel_int_kg = e.value("fuel_int", 0.0f);
                m_state.fuel_ext_kg = e.value("fuel_ext", 0.0f);
            }

            // ── Mechanization ────────────────────────────────────────────
            if (j.contains("mech") && j["mech"].is_object()) {
                auto& m = j["mech"];
                m_state.gear_value       = m.value("gear", 0.0f);
                m_state.flaps_value      = m.value("flaps", 0.0f);
                m_state.speedbrake_value = m.value("speedbrake", 0.0f);
                m_state.hook_value       = m.value("hook", 0.0f);
                m_state.canopy_value     = m.value("canopy", 0.0f);
                m_state.elevator_left    = m.value("elev_l", 0.0f);
                m_state.elevator_right   = m.value("elev_r", 0.0f);
                m_state.aileron_left     = m.value("ail_l", 0.0f);
                m_state.aileron_right    = m.value("ail_r", 0.0f);
                m_state.rudder           = m.value("rudder", 0.0f);
            }

            // ── Weapons ──────────────────────────────────────────────────
            if (j.contains("weapons") && j["weapons"].is_object()) {
                auto& w = j["weapons"];
                m_state.current_station = w.value("station", 0);
                m_state.cannon_rounds   = w.value("cannon", 0);
                m_state.chaff_count     = w.value("chaff", 0);
                m_state.flare_count     = w.value("flare", 0);
            }

            // ── Warnings ─────────────────────────────────────────────────
            if (j.contains("warnings") && j["warnings"].is_object()) {
                auto& w = j["warnings"];
                m_state.master_warning = w.value("master_warn", false);
                m_state.autopilot_on   = w.value("ap_on", false);
                m_state.canopy_open    = w.value("canopy_open", false);
                m_state.stall_warning  = w.value("stall", false);
                m_state.gear_failure   = w.value("gear_fail", false);
                m_state.radar_failure  = w.value("radar_fail", false);
                m_state.eng_l_failure  = w.value("eng_l_fail", false);
                m_state.eng_r_failure  = w.value("eng_r_fail", false);
            }

            // ── Position ─────────────────────────────────────────────────
            if (j.contains("position") && j["position"].is_object()) {
                auto& p = j["position"];
                m_state.latitude     = p.value("lat", 0.0);
                m_state.longitude    = p.value("lon", 0.0);
                m_state.unit_name    = p.value("unit", std::string{});
                m_state.group_name   = p.value("group", std::string{});
                m_state.coalition_id = p.value("coalition", 0);
                m_state.radar_active = p.value("radar_on", false);
            }

            // ── Contacts (world objects) ─────────────────────────────────
            m_state.contacts.clear();
            if (j.contains("contacts") && j["contacts"].is_array()) {
                for (auto& c : j["contacts"]) {
                    Contact contact;
                    contact.id        = c.value("id", 0);
                    contact.name      = c.value("name", std::string{});
                    contact.coalition = c.value("coal", 0);
                    contact.hdg_rad   = c.value("hdg", 0.0f);
                    contact.alt_m     = c.value("alt", 0.0f);
                    contact.lat       = c.value("lat", 0.0);
                    contact.lon       = c.value("lon", 0.0);
                    contact.dist_m    = c.value("dist", 0.0f);
                    m_state.contacts.push_back(std::move(contact));
                }
            }
        }

        // ── Argument deltas ──────────────────────────────────────────────
        if (j.contains("args") && j["args"].is_object()) {
            std::lock_guard<std::mutex> lk(m_argMutex);
            for (auto& [keyStr, val] : j["args"].items()) {
                int argNum = 0;
                try { argNum = std::stoi(keyStr); } catch (...) { continue; }
                float newVal = val.get<float>();

                auto it = m_args.find(argNum);
                if (it == m_args.end()) continue;

                float oldVal = it->second.lastValue;

                // Handle the first-ever value (sentinel -999)
                if (oldVal < -100.0f) {
                    it->second.lastValue = newVal;
                    continue;
                }

                it->second.lastValue = newVal;

                if (std::abs(newVal - oldVal) > 0.01f && it->second.callback) {
                    it->second.callback(argNum, newVal, oldVal);
                }
            }
        }

        // ── Aircraft name change detection ───────────────────────────────
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            const std::string& ac = m_state.aircraftType;
            if (m_connected.load() && !ac.empty() && ac != m_lastAircraft) {
                std::string acCopy = ac;
                m_lastAircraft = acCopy;
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "[DiscoExportInterface] JSON parse error: " << e.what() << "\n";
    }
}

} // namespace disco
