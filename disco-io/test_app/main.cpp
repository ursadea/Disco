// =============================================================================
// disco-io/test_app/main.cpp
// Interactive console test application for the Disco-IO library.
//
// Keys:
//   [1] Gear DOWN        [2] Gear UP
//   [3] Flaps FULL       [4] Flaps UP
//   [5] Read gear handle
//   [i] List actions     [a] List all actions
//   [s] INDICATOR_SCAN   [r] RWR_DUMP   [w] Read RWR state
//   [f] Read flight state (IAS/TAS/Mach/Alt/AGL/VS/Hdg/AoA)
//   [t] Tag current RWR type code with a name -> saved to rwr_types.csv
//   [q] Quit
//
// RWR type discovery:
//   Every unique type code received is automatically appended to rwr_types.csv.
//   Use [t] to label the current threat while it is active.
//   rwr_types.csv format: type_code,name,first_seen_timestamp
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <conio.h>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>
#include <mutex>
#include <string>

#include "disco_io.h"

static const char* RWR_CSV = "rwr_types.csv";

// ---------------------------------------------------------------------------
// RWR type registry — persisted to rwr_types.csv
// ---------------------------------------------------------------------------

struct RwrTypeEntry {
    int         code      = -1;
    std::string name;            // empty = unseen/untagged
    std::string first_seen;      // ISO timestamp
};

static std::mutex                  g_rwr_map_mutex;
static std::map<int, RwrTypeEntry> g_rwr_map;   // type_code -> entry
static int                         g_current_type = -1;
static bool                        g_tagging = false; // true while tag input is active

static std::string timestamp_now()
{
    time_t t = time(nullptr);
    char buf[32];
    struct tm tm_info;
    localtime_s(&tm_info, &t);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_info);
    return buf;
}

// Load existing CSV into g_rwr_map
static void load_rwr_csv()
{
    std::ifstream f(RWR_CSV);
    if (!f.is_open()) return;
    std::string line;
    std::getline(f, line); // skip header
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        // format: code,name,first_seen
        auto c1 = line.find(',');
        auto c2 = line.find(',', c1 + 1);
        if (c1 == std::string::npos) continue;
        int code = std::stoi(line.substr(0, c1));
        std::string name = (c2 != std::string::npos)
                           ? line.substr(c1 + 1, c2 - c1 - 1)
                           : line.substr(c1 + 1);
        std::string ts   = (c2 != std::string::npos) ? line.substr(c2 + 1) : "";
        g_rwr_map[code] = { code, name, ts };
    }
}

// Rewrite full CSV from g_rwr_map
static void save_rwr_csv()
{
    std::ofstream f(RWR_CSV, std::ios::trunc);
    f << "type_code,name,first_seen\n";
    for (auto& [code, e] : g_rwr_map) {
        f << code << "," << e.name << "," << e.first_seen << "\n";
    }
}

// Called from RWR callback — records new type codes automatically
static void record_rwr_type(int code)
{
    if (code < 0) return;
    std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
    if (g_rwr_map.find(code) == g_rwr_map.end()) {
        std::string ts = timestamp_now();
        g_rwr_map[code] = { code, "", ts };
        save_rwr_csv();
        std::printf("\n[RWR-MAP] New type code recorded: %d (first seen %s)\n"
                    "          Press [t] to tag with a threat name.\n",
                    code, ts.c_str());
    }
    g_current_type = code;
}

// Tag the current type with a user-supplied name
static void tag_current_type()
{
    int code;
    {
        std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
        code = g_current_type;
    }
    if (code < 0) {
        std::printf("[TAG] No active RWR type to tag (type=-1).\n");
        return;
    }
    std::printf("[TAG] Current type code: %d\n", code);
    std::printf("      Enter threat name (e.g. SA-2, MiG-21), Enter to confirm, Esc to cancel:\n      > ");
    fflush(stdout);

    // Suspend main loop key handling and read input exclusively via _getch
    g_tagging = true;

    char buf[128] = {};
    int  pos = 0;
    while (true) {
        int ch = _getch();
        if (ch == 27) { // ESC — cancel
            std::printf("\n[TAG] Cancelled.\n");
            g_tagging = false;
            return;
        }
        if (ch == '\r' || ch == '\n') { // Enter — confirm
            buf[pos] = '\0';
            std::printf("\n");
            break;
        }
        if ((ch == 8 || ch == 127) && pos > 0) { // Backspace
            buf[--pos] = '\0';
            std::printf("\b \b");
            fflush(stdout);
            continue;
        }
        if (ch >= 32 && ch < 127 && pos < 127) { // printable
            buf[pos++] = static_cast<char>(ch);
            std::printf("%c", ch);
            fflush(stdout);
        }
    }

    g_tagging = false;

    std::string name(buf);
    if (name.empty()) {
        std::printf("[TAG] Cancelled.\n");
        return;
    }

    {
        std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
        auto& e = g_rwr_map[code];
        e.code = code;
        e.name = name;
        if (e.first_seen.empty()) e.first_seen = timestamp_now();
        save_rwr_csv();
    }
    std::printf("[TAG] Saved: type %d = \"%s\"\n", code, name.c_str());
}

// Print the current known type table
static void print_rwr_map()
{
    std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
    std::printf("[RWR-MAP] %zu known type codes:\n", g_rwr_map.size());
    for (auto& [code, e] : g_rwr_map) {
        std::printf("  type %3d  %-20s  first seen: %s\n",
                    code,
                    e.name.empty() ? "(untagged)" : e.name.c_str(),
                    e.first_seen.c_str());
    }
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main()
{
    std::printf("=== Disco-IO Test App ===\n");
    std::printf("Initialising...\n");

    load_rwr_csv();
    std::printf("RWR type map loaded: %zu known codes from %s\n",
                g_rwr_map.size(), RWR_CSV);

    disco_io::DiscoIO io;

    // Gear handle change callback
    io.onArgChange("PLT_GEAR_HANDLE", [](const std::string& id, float v) {
        std::printf("[CB] %s = %.3f  (%s)\n",
                    id.c_str(), v, v > 0.5f ? "DOWN" : "UP");
    });

    // RWR push callback — prints state + auto-records new type codes
    io.onRwrUpdate([](const disco_io::RwrState& rwr) {
        // Look up name if known
        std::string name;
        if (rwr.threat_type >= 0) {
            std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
            auto it = g_rwr_map.find(rwr.threat_type);
            if (it != g_rwr_map.end() && !it->second.name.empty())
                name = " (" + it->second.name + ")";
        }

        // Build all-syms display string
        std::string symsStr;
        if (!rwr.all_syms.empty()) {
            symsStr = " syms=[";
            for (size_t k = 0; k < rwr.all_syms.size(); ++k) {
                if (k) symsStr += ',';
                symsStr += rwr.all_syms[k];
            }
            symsStr += ']';
        }

        std::printf("[RWR] bearing=%3d launch=%s priority=%s contacts=%d sym=%s type=%d%s%s\n",
                    rwr.bearing,
                    rwr.launch   ? "YES" : "no",
                    rwr.priority ? "YES" : "no",
                    rwr.contacts,
                    rwr.priority_sym.empty() ? "?" : rwr.priority_sym.c_str(),
                    rwr.threat_type,
                    name.c_str(),
                    symsStr.c_str());

        record_rwr_type(rwr.threat_type);
    });

    disco_io::DiscoIO::Config cfg;
    cfg.data_dir        = "data";
    cfg.aircraft        = "F-4E";
    cfg.receive_enabled = true;

    if (!io.init(cfg)) {
        std::fprintf(stderr, "ERROR: DiscoIO::init() failed.\n");
        return 1;
    }

    const auto& reg = io.registry();
    std::printf("Registry loaded: %zu inputs, %zu outputs, %zu actions\n\n",
                reg.inputCount(), reg.outputCount(), reg.actionCount());

    std::printf("Keys: [1] Gear DN  [2] Gear UP  [3] Flaps FULL  [4] Flaps UP\n");
    std::printf("      [5] Read gear handle  [i] List inputs  [a] List actions\n");
    std::printf("      [s] INDICATOR_SCAN  [r] RWR_DUMP  [w] Read RWR state\n");
    std::printf("      [f] Read flight state\n");
    std::printf("      [m] Print RWR type map\n");
    std::printf("      [t] Tag current RWR type with a name -> saved to %s\n", RWR_CSV);
    std::printf("      [q] Quit\n\n");

    bool running = true;
    while (running) {
        if (_kbhit() && !g_tagging) {
            int ch = _getch();
            switch (ch) {
            case '1':
                std::printf("[CMD] GEAR_DOWN\n");
                io.command("GEAR_DOWN", 0.0f);
                break;
            case '2':
                std::printf("[CMD] GEAR_UP\n");
                io.command("GEAR_UP", 0.0f);
                break;
            case '3':
                std::printf("[CMD] FLAPS_FULL\n");
                io.command("FLAPS_FULL", 0.0f);
                break;
            case '4':
                std::printf("[CMD] FLAPS_UP\n");
                io.command("FLAPS_UP", 0.0f);
                break;
            case '5': {
                float v = io.readFloat("PLT_GEAR_HANDLE");
                std::printf("[READ] PLT_GEAR_HANDLE = %.3f\n", v);
                break;
            }
            case 'i':
            case 'I': {
                std::printf("[INPUTS] First 10 actions:\n");
                int count = 0;
                for (const auto& id : reg.allActionIds()) {
                    const auto* a = reg.findAction(id);
                    if (a) std::printf("  ACTION %-30s  (%zu steps)\n",
                                       id.c_str(), a->steps.size());
                    if (++count >= 10) break;
                }
                break;
            }
            case 'a':
            case 'A': {
                std::printf("[ACTIONS] %zu actions:\n", reg.actionCount());
                for (const auto& id : reg.allActionIds()) {
                    const auto* a = reg.findAction(id);
                    if (a) std::printf("  %-30s  (%zu steps)\n",
                                       id.c_str(), a->steps.size());
                }
                break;
            }
            case 's':
            case 'S':
                std::printf("[CMD] INDICATOR_SCAN -> check dcs.log for indicator IDs\n");
                io.sendRaw("INDICATOR_SCAN\n");
                break;
            case 'r':
            case 'R':
                std::printf("[CMD] RWR_DUMP -> full indicator[11] content in dcs.log\n");
                io.sendRaw("RWR_DUMP\n");
                break;
            case 'w':
            case 'W': {
                auto rwr = io.rwrState();
                std::string name;
                if (rwr.threat_type >= 0) {
                    std::lock_guard<std::mutex> lk(g_rwr_map_mutex);
                    auto it = g_rwr_map.find(rwr.threat_type);
                    if (it != g_rwr_map.end() && !it->second.name.empty())
                        name = " (" + it->second.name + ")";
                }
                std::string symsStr2;
                if (!rwr.all_syms.empty()) {
                    symsStr2 = " syms=[";
                    for (size_t k = 0; k < rwr.all_syms.size(); ++k) {
                        if (k) symsStr2 += ',';
                        symsStr2 += rwr.all_syms[k];
                    }
                    symsStr2 += ']';
                }
                std::printf("[RWR] bearing=%3d launch=%s priority=%s contacts=%d sym=%s type=%d%s%s\n",
                            rwr.bearing,
                            rwr.launch   ? "YES" : "no",
                            rwr.priority ? "YES" : "no",
                            rwr.contacts,
                            rwr.priority_sym.empty() ? "?" : rwr.priority_sym.c_str(),
                            rwr.threat_type,
                            name.c_str(),
                            symsStr2.c_str());
                break;
            }
            case 'm':
            case 'M':
                print_rwr_map();
                break;
            case 'f':
            case 'F': {
                auto f = io.flightState();
                std::printf("[FLT] IAS=%.1f TAS=%.1f Mach=%.3f Alt=%.0f AGL=%.0f VS=%+.0f Hdg=%.1f AoA=%.1f\n",
                            f.ias, f.tas, f.mach, f.alt, f.agl, f.vs, f.hdg, f.aoa);
                break;
            }
            case 't':
            case 'T':
                tag_current_type();
                break;
            case 'q':
            case 'Q':
            case 27: // ESC
                running = false;
                break;
            default:
                break;
            }
        }
        Sleep(10);
    }

    std::printf("\nShutting down...\n");
    io.shutdown();
    std::printf("Done.\n");
    return 0;
}
