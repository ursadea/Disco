// =============================================================================
// disco-io/test_app/main.cpp
// Interactive manual test console for disco-io.
//
// Verifies telemetry reads (flight state) and command dispatch (DCS CLICK)
// against a live DCS World F-4E session.
//
// UDP ports: 7779 (receive telemetry), 7780 (send commands)
//
// Commands
// --------
//   a   Display current indicated airspeed (IAS)
//   b   Display current altitude MSL
//   c   Master Arm switch → ARM
//   d   Master Arm switch → SAFE
//   e   HUD mode switch clockwise     (+1 position, max 2)
//   f   HUD mode switch counter-clockwise (-1 position, min 0)
//   q   Quit
//
// Also logs new RWR contacts to disco_rwr_contacts.csv (original behaviour).
// =============================================================================

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <set>
#include <string>

#include "disco_io.h"

#ifdef _WIN32
    #define localtime_threadsafe(t, buf) localtime_s(buf, t)
#else
    #define localtime_threadsafe(t, buf) localtime_r(t, buf)
#endif

// ---------------------------------------------------------------------------
// Telemetry state (written by receive thread, read by main thread)
// ---------------------------------------------------------------------------

namespace {

std::mutex              g_flight_mutex;
disco_io::FlightState   g_flight;
std::atomic<bool>       g_flight_received{false};

// HUD mode position tracked locally.
// PNT_HUD_Mode_Knob: 7 positions, step = 1/6 ≈ 0.1666 (from clickabledata.lua).
// DCS has no output arg for PLT_HUD_MODE so we cannot read it back;
// counter starts at 0 on launch.  Align the physical switch to position 0 first.
static constexpr int   kHudPosMax  = 6;           // 7 positions: 0..6
static constexpr float kHudStep    = 1.0f / 6.0f; // 0.1666...
int g_hud_pos = 0;

// RWR CSV logging -------------------------------------------------------
std::ofstream         g_csv;
std::set<std::string> g_seen;
std::mutex            g_rwr_mutex;

std::string timestamp()
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[32];
    struct tm tmi;
    localtime_threadsafe(&t, &tmi);
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tmi);
    return buf;
}

void seedSeenFromCsv(const char* path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line;
    std::getline(f, line); // skip header
    while (std::getline(f, line)) {
        auto first  = line.find(',');
        if (first == std::string::npos) continue;
        auto second = line.find(',', first + 1);
        if (second == std::string::npos) continue;
        std::string sym = line.substr(first + 1, second - first - 1);
        if (!sym.empty()) g_seen.insert(sym);
    }
}

// ---------------------------------------------------------------------------
// Callbacks (called on the UDP receive thread)
// ---------------------------------------------------------------------------

void onFlight(const disco_io::FlightState& s)
{
    std::lock_guard<std::mutex> lock(g_flight_mutex);
    g_flight = s;
    g_flight_received.store(true);
}

void onRwr(const disco_io::RwrState& state)
{
    if (state.all_syms.empty()) return;

    std::lock_guard<std::mutex> lock(g_rwr_mutex);
    for (const auto& sym : state.all_syms) {
        if (sym.empty() || g_seen.count(sym)) continue;
        g_seen.insert(sym);
        g_csv << timestamp()
              << "," << sym
              << "," << state.bearing
              << "," << (state.launch ? "YES" : "NO") << "\n";
        g_csv.flush();
        std::printf("[RWR] contact: [%s]  bearing=%d  launch=%s\n",
                    sym.c_str(), state.bearing,
                    state.launch ? "YES" : "NO");
    }
}

// ---------------------------------------------------------------------------
// Command handlers (called on main thread)
// ---------------------------------------------------------------------------

void cmdShowAirspeed()
{
    if (!g_flight_received.load()) {
        std::printf("  [airspeed] No telemetry received yet.\n");
        return;
    }
    disco_io::FlightState s;
    {
        std::lock_guard<std::mutex> lock(g_flight_mutex);
        s = g_flight;
    }
    const float kts = s.ias * 1.94384f;
    std::printf("  [airspeed] IAS = %.1f m/s  (%.1f kts)\n", s.ias, kts);
}

void cmdShowAltitude()
{
    if (!g_flight_received.load()) {
        std::printf("  [altitude] No telemetry received yet.\n");
        return;
    }
    disco_io::FlightState s;
    {
        std::lock_guard<std::mutex> lock(g_flight_mutex);
        s = g_flight;
    }
    const float ft = s.alt * 3.28084f;
    std::printf("  [altitude] ALT = %.0f m MSL  (%.0f ft)\n", s.alt, ft);
}

void cmdMasterArmOn(disco_io::DiscoIO& io)
{
    io.command("PLT_WPN_MASTER_ARM", 1.0f);
    std::printf("  [cmd] Master Arm -> ARM\n");
}

void cmdMasterArmOff(disco_io::DiscoIO& io)
{
    io.command("PLT_WPN_MASTER_ARM", 0.0f);
    std::printf("  [cmd] Master Arm -> SAFE\n");
}

void cmdHudModeCW(disco_io::DiscoIO& io)
{
    if (g_hud_pos >= kHudPosMax) {
        std::printf("  [hud] Already at maximum position (%d).\n", g_hud_pos);
        return;
    }
    g_hud_pos++;
    const float val = g_hud_pos * kHudStep;
    io.command("PLT_HUD_MODE", val);
    std::printf("  [hud] HUD mode CW  -> position %d  (value %.4f)\n",
                g_hud_pos, val);
}

void cmdHudModeCCW(disco_io::DiscoIO& io)
{
    if (g_hud_pos <= 0) {
        std::printf("  [hud] Already at minimum position (%d).\n", g_hud_pos);
        return;
    }
    g_hud_pos--;
    const float val = g_hud_pos * kHudStep;
    io.command("PLT_HUD_MODE", val);
    std::printf("  [hud] HUD mode CCW -> position %d  (value %.4f)\n",
                g_hud_pos, val);
}

} // namespace

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main()
{
    static constexpr const char* kCsvPath = "disco_rwr_contacts.csv";

    // --- RWR CSV setup ---
    seedSeenFromCsv(kCsvPath);
    const bool write_header = !std::filesystem::exists(kCsvPath)
                           || std::filesystem::file_size(kCsvPath) == 0;
    g_csv.open(kCsvPath, std::ios::out | std::ios::app);
    if (!g_csv.is_open()) {
        std::fprintf(stderr, "ERROR: cannot open %s\n", kCsvPath);
        return 1;
    }
    if (write_header)
        g_csv << "timestamp,symbol,bearing,launch\n";

    // --- Print menu ---
    std::printf("=== Disco-IO Test App ===\n");
    std::printf("Connecting to DCS on UDP 7779 (telemetry) / 7780 (commands).\n\n");
    std::printf("Commands:\n");
    std::printf("  a   Display current IAS\n");
    std::printf("  b   Display current altitude MSL\n");
    std::printf("  c   Master Arm switch → ARM\n");
    std::printf("  d   Master Arm switch → SAFE\n");
    std::printf("  e   HUD mode switch clockwise     (+1 position)\n");
    std::printf("  f   HUD mode switch counter-clockwise (-1 position)\n");
    std::printf("  q   Quit\n");
    std::printf("\nNotes:\n");
    std::printf("  * HUD mode tracks a local position counter (0-6, 7 positions).\n");
    std::printf("    Align the physical switch to position 0 before using e/f.\n");
    std::printf("  * RWR contacts are logged to: %s\n\n", kCsvPath);

    // --- Init disco-io ---
    disco_io::DiscoIO io;

    // Register callbacks before init so no packets are missed
    io.onFlightUpdate(onFlight);
    io.onRwrUpdate(onRwr);

    disco_io::DiscoIO::Config cfg;
    cfg.data_dir        = "data";
    cfg.aircraft        = "F-4E";
    cfg.receive_enabled = true;

    if (!io.init(cfg)) {
        std::fprintf(stderr, "ERROR: DiscoIO::init() failed.\n");
        return 1;
    }

    std::printf("Listening. Type a command and press Enter.\n\n");

    // --- Input loop ---
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;

        const char cmd = static_cast<char>(line[0]);

        switch (cmd) {
        case 'a': case 'A': cmdShowAirspeed();        break;
        case 'b': case 'B': cmdShowAltitude();        break;
        case 'c': case 'C': cmdMasterArmOn(io);       break;
        case 'd': case 'D': cmdMasterArmOff(io);      break;
        case 'e': case 'E': cmdHudModeCW(io);         break;
        case 'f': case 'F': cmdHudModeCCW(io);        break;
        case 'q': case 'Q': goto done;
        default:
            std::printf("  Unknown command '%c'. Valid: a b c d e f q\n", cmd);
            break;
        }
    }

done:
    std::printf("Shutting down...\n");
    io.shutdown();
    g_csv.close();
    return 0;
}
