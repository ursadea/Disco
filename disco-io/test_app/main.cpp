// =============================================================================
// disco-io/test_app/main.cpp
// Keeps the UDP receiver socket alive and logs new RWR contacts to CSV.
// Each unique contact symbol is written once per session.
//
// Output: disco_rwr_contacts.csv (next to the executable)
//
// Keys:
//   [q] / ESC  Quit
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <conio.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <string>

#include "disco_io.h"

namespace {

std::ofstream        g_csv;
std::set<std::string> g_seen;   // symbols logged this session
std::mutex           g_mutex;

std::string timestamp()
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[32];
    struct tm tm_info;
    localtime_s(&tm_info, &t);
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tm_info);
    return buf;
}

void onRwr(const disco_io::RwrState& state)
{
    if (state.all_syms.empty()) return;

    std::lock_guard<std::mutex> lock(g_mutex);
    for (const auto& sym : state.all_syms) {
        if (sym.empty())        continue;
        if (g_seen.count(sym))  continue;   // already logged this session

        g_seen.insert(sym);
        g_csv << timestamp()
              << "," << sym
              << "," << state.bearing
              << "," << (state.launch ? "YES" : "NO")
              << "\n";
        g_csv.flush();

        std::printf("RWR contact: [%s]  bearing=%d  launch=%s\n",
                    sym.c_str(), state.bearing,
                    state.launch ? "YES" : "NO");
    }
}

// Read symbols already in the CSV and seed g_seen so we never log duplicates
// across app restarts.
static void seedSeenFromCsv(const char* path)
{
    std::ifstream f(path);
    if (!f.is_open()) return;

    std::string line;
    std::getline(f, line); // skip header
    while (std::getline(f, line)) {
        // format: timestamp,symbol,bearing,launch
        auto first  = line.find(',');
        if (first == std::string::npos) continue;
        auto second = line.find(',', first + 1);
        if (second == std::string::npos) continue;
        std::string sym = line.substr(first + 1, second - first - 1);
        if (!sym.empty()) g_seen.insert(sym);
    }
}

} // namespace

int main()
{
    static constexpr const char* kCsvPath = "disco_rwr_contacts.csv";

    seedSeenFromCsv(kCsvPath);  // pre-populate g_seen from prior runs

    const bool write_header = !std::filesystem::exists(kCsvPath)
                           || std::filesystem::file_size(kCsvPath) == 0;

    g_csv.open(kCsvPath, std::ios::out | std::ios::app);
    if (!g_csv.is_open()) {
        std::fprintf(stderr, "ERROR: cannot open %s\n", kCsvPath);
        return 1;
    }

    if (write_header)
        g_csv << "timestamp,symbol,bearing,launch\n";

    std::printf("=== Disco-IO RWR Logger ===\n");
    std::printf("Listening on UDP 7779.\n");
    std::printf("Logging new RWR contacts to: %s\n", kCsvPath);
    std::printf("Press [q] or ESC to quit.\n\n");

    disco_io::DiscoIO io;

    disco_io::DiscoIO::Config cfg;
    cfg.data_dir        = "data";
    cfg.aircraft        = "F-4E";
    cfg.receive_enabled = true;

    io.onRwrUpdate(onRwr);  // register before init so no packets missed

    if (!io.init(cfg)) {
        std::fprintf(stderr, "ERROR: DiscoIO::init() failed.\n");
        return 1;
    }

    bool running = true;
    while (running) {
        if (_kbhit()) {
            const int ch = _getch();
            if (ch == 'q' || ch == 'Q' || ch == 27 /* ESC */)
                running = false;
        }
        Sleep(50);
    }

    std::printf("Shutting down...\n");
    io.shutdown();
    g_csv.close();
    return 0;
}
