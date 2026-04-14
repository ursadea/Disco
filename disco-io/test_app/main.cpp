// =============================================================================
// disco-io/test_app/main.cpp
// Interactive console test application for the Disco-IO library.
//
// Menu:
//   [1] Master Arm ON
//   [2] Master Arm OFF
//   [3] HUD Mode CW  (INC)
//   [4] HUD Mode CCW (DEC)
//   [5] Display current airspeed
//   [6] Display current altitude
//   [7] Quit
//
// Callbacks print MASTER_ARM and HUD_MODE whenever their values change.
// A frame counter is printed every 30 frame syncs.
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <conio.h>
#include <cstdio>

#include "disco_io.h"

int main()
{
    std::printf("=== Disco-IO Test App ===\n");
    std::printf("Initialising...\n");

    disco_io::DiscoIO io;

    // ------------------------------------------------------------------
    // Register callbacks before init() so we don't miss early frames
    // ------------------------------------------------------------------

    io.onIntChange("ALT_MSL_FT", [](const std::string& /*id*/, uint16_t v) {
        std::printf("[ALT]  %5u ft\n", static_cast<unsigned>(v));
    });

    io.onIntChange("IAS_KTS", [](const std::string& /*id*/, uint16_t v) {
        std::printf("[IAS]  %5u kts\n", static_cast<unsigned>(v));
    });

    io.onIntChange("MASTER_ARM_SW", [](const std::string& /*id*/, uint16_t v) {
        std::printf("[MARM] %s\n", v ? "ARM" : "SAFE");
    });

    io.onIntChange("HUD_MODE", [](const std::string& /*id*/, uint16_t v) {
        std::printf("[HUD]  mode %u\n", static_cast<unsigned>(v));
    });

    io.onStringChange("_ACFT_NAME", [](const std::string& /*id*/, const std::string& v) {
        std::printf("[ACFT] name='%s'  (DCS live)\n", v.c_str());
    });

    // Frame counter — print every 5 syncs (~167 ms at 30 Hz) so real values
    // appear quickly in the console output after connection.
    static int frame_counter = 0;
    io.onFrameSync([&]() {
        ++frame_counter;
        if (frame_counter % 5 == 0) {
            uint16_t alt = io.readInt("ALT_MSL_FT");
            uint16_t ias = io.readInt("IAS_KTS");
            std::printf("[SYNC] frame=%d  ALT=%u ft  IAS=%u kts\n",
                        frame_counter,
                        static_cast<unsigned>(alt),
                        static_cast<unsigned>(ias));
        }
    });

    // ------------------------------------------------------------------
    // Initialise
    // ------------------------------------------------------------------

    disco_io::DiscoIO::Config cfg;
    cfg.data_dir = "data";
    cfg.aircraft = "F-4E";

    if (!io.init(cfg)) {
        std::fprintf(stderr, "ERROR: DiscoIO::init() failed.\n");
        return 1;
    }

    std::printf("Connected.\n");
    std::printf("  Multicast : %s:%u  (DCS -> app)\n",
                cfg.multicast_addr.c_str(), cfg.export_port);
    std::printf("  Import    : %s:%u  (app -> DCS)\n",
                cfg.import_host.c_str(), cfg.import_port);
    std::printf("\n");

    // ------------------------------------------------------------------
    // Print the available controls from the registry
    // ------------------------------------------------------------------

    const auto& reg = io.registry();
    std::printf("Loaded %zu controls:\n", reg.size());
    for (const auto& id : reg.allIdentifiers()) {
        const auto* def = reg.find(id);
        if (def) {
            std::printf("  %-24s  [%s]  %s\n",
                        def->identifier.c_str(),
                        def->category.c_str(),
                        def->description.c_str());
        }
    }
    std::printf("\n");

    // ------------------------------------------------------------------
    // Menu loop
    // ------------------------------------------------------------------

    std::printf("Keys: [1] Arm ON  [2] Arm OFF  [3] HUD CW  [4] HUD CCW  [5] IAS  [6] ALT  [7] Quit\n\n");

    bool running = true;
    while (running) {
        if (_kbhit()) {
            int ch = _getch();
            switch (ch) {
            case '1':
                std::printf("[CMD] Master Arm -> ARM\n");
                io.setState("MASTER_ARM_SW", 1);
                break;
            case '2':
                std::printf("[CMD] Master Arm -> SAFE\n");
                io.setState("MASTER_ARM_SW", 0);
                break;
            case '3':
                std::printf("[CMD] HUD Mode -> CW (INC)\n");
                io.fixedStep("HUD_MODE", true);
                break;
            case '4':
                std::printf("[CMD] HUD Mode -> CCW (DEC)\n");
                io.fixedStep("HUD_MODE", false);
                break;
            case '5': {
                uint16_t ias = io.readInt("IAS_KTS");
                std::printf("[IAS]  %u kts\n", static_cast<unsigned>(ias));
                break;
            }
            case '6': {
                uint16_t alt = io.readInt("ALT_MSL_FT");
                std::printf("[ALT]  %u ft\n", static_cast<unsigned>(alt));
                break;
            }
            case '7':
            case 'q':
            case 'Q':
            case 27: // ESC
                running = false;
                break;
            default:
                break;
            }
        }
        // Yield CPU — callbacks fire from the receiver thread independently
        Sleep(10);
    }

    std::printf("\nShutting down...\n");
    io.shutdown();
    std::printf("Done.\n");
    return 0;
}
