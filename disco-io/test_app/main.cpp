// =============================================================================
// disco-io/test_app/main.cpp
// Interactive console test application for the Disco-IO library.
//
// Menu:
//   [1] Gear DOWN action
//   [2] Gear UP action
//   [3] Flaps FULL action
//   [4] Flaps UP action
//   [5] Read PLT_GEAR_HANDLE float value
//   [i] List all inputs (first 10)
//   [a] List all actions
//   [q] Quit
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
    // Register arg-change callback for gear handle
    // ------------------------------------------------------------------
    io.onArgChange("PLT_GEAR_HANDLE", [](const std::string& id, float v) {
        std::printf("[CB] %s = %.3f  (%s)\n",
                    id.c_str(), v,
                    v > 0.5f ? "DOWN" : "UP");
    });

    // Register RWR push callback
    io.onRwrUpdate([](const disco_io::RwrState& rwr) {
        std::printf("[RWR] bearing=%d launch=%s priority=%s contacts=%d type=%d\n",
                    rwr.bearing,
                    rwr.launch    ? "YES" : "no",
                    rwr.priority  ? "YES" : "no",
                    rwr.contacts,
                    rwr.threat_type);
    });

    // ------------------------------------------------------------------
    // Initialise in receive-enabled mode (listens on port 7779)
    // ------------------------------------------------------------------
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
    std::printf("      [q] Quit\n\n");

    bool running = true;
    while (running) {
        if (_kbhit()) {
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
                std::printf("[INPUTS] First 10 input IDs:\n");
                int count = 0;
                // Print a sampling via the actions list (inputs don't have an
                // allInputIds() yet; print action IDs instead as a demo).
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
            case 'q':
            case 'Q':
            case 27: // ESC
                running = false;
                break;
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
                std::printf("[RWR] bearing=%d launch=%s priority=%s contacts=%d type=%d\n",
                            rwr.bearing,
                            rwr.launch    ? "YES" : "no",
                            rwr.priority  ? "YES" : "no",
                            rwr.contacts,
                            rwr.threat_type);
                break;
            }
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
