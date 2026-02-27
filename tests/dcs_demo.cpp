#include "dcs/dcs_manager.h"
#include "dcs/mock_dcs_connection.h"
#include "dcs/control_definitions.h"
#include "core/config_manager.h"
#include <iostream>
#include <string>
#include <thread>
#include <filesystem>
#include "demo_cli.h"

using namespace disco;

namespace {
std::string ResolveRepoRelative(const std::string& rel) {
    namespace fs = std::filesystem;
    fs::path p = fs::current_path();
    for (int i = 0; i < 8; ++i) {
        fs::path c = p / rel;
        if (fs::exists(c)) return c.string();
        if (!p.has_parent_path()) break;
        p = p.parent_path();
    }
    return rel;
}
}

void PrintStateCallback(uint16_t address, uint16_t old_value, uint16_t new_value) {
    std::cout << ">>> STATE CHANGE: Address 0x" << std::hex << address 
              << " changed from " << std::dec << old_value 
              << " to " << new_value << "\n";
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "DCS integration functional demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "DCS Integration Layer Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create config
    ConfigManager config;
    config.Set("dcs.host", std::string("127.0.0.1"));
    config.Set("dcs.send_port", 7778);
    config.Set("dcs.receive_port", 5010);
    
    // Create DCS manager
    DCSManager dcs_manager(config);
    
    // Initialize
    if (!dcs_manager.Initialize()) {
        std::cerr << "Failed to initialize DCS manager\n";
        return 1;
    }
    
    // Ask user if they want to use mock or real DCS
    bool use_mock = true;
    if (!opts.nonInteractive) {
        std::cout << "Use mock DCS connection? (y/n): ";
        std::string use_mock_str;
        std::getline(std::cin, use_mock_str);
        use_mock = (use_mock_str == "y" || use_mock_str == "Y" || use_mock_str == "yes");
    }
    
    // Load control definitions
    ControlDefinitions controls;
    const std::string controlDefPath = ResolveRepoRelative("data/controls/f4e_controls.json");
    if (!controls.LoadFromFile(controlDefPath)) {
        std::cerr << "Warning: Failed to load control definitions: " << controls.GetLastError() << "\n";
        std::cerr << "Resolved path: " << controlDefPath << "\n";
        std::cerr << "Continuing without validation...\n";
    } else {
        std::cout << "Loaded " << controls.GetControlCount() << " control definitions\n\n";
    }
    
    // Connect (for now, we'll use mock until real DCS-BIOS testing is done)
    std::cout << "\nConnecting to " << (use_mock ? "MOCK" : "REAL") << " DCS-BIOS...\n";
    
    if (use_mock) {
        // For mock, we need to create a mock connection manually
        // This is a simplified demo - in production, DCSManager would support mock mode
        std::cout << "\n=== MOCK MODE ===\n";
        MockDCSConnection mock("127.0.0.1", 7778, 5010, &dcs_manager.GetState());
        
        if (!mock.Connect()) {
            std::cerr << "Failed to connect to mock DCS\n";
            return 1;
        }
        
        // Subscribe to some state changes
        dcs_manager.SubscribeToState(0x1000, PrintStateCallback);  // Gear
        dcs_manager.SubscribeToState(0x1010, PrintStateCallback);  // Flaps
        dcs_manager.SubscribeToState(0x1020, PrintStateCallback);  // Landing lights
        
        std::cout << "\nSubscribed to state changes for gear, flaps, and lights\n";
        
        // Test commands
        std::vector<std::pair<std::string, std::string>> test_commands = {
            {"GEAR_LEVER", "0"},      // Gear UP
            {"GEAR_LEVER", "1"},      // Gear DOWN
            {"FLAPS_LEVER", "2"},     // Flaps AUTO
            {"LANDING_LIGHT_SW", "1"}, // Lights ON
            {"CANOPY_HANDLE", "1"},   // Canopy OPEN
            {"MASTER_ARM_SW", "1"}    // Master arm ON
        };
        
        std::cout << "\n=== Running Test Commands ===\n\n";
        
        for (const auto& [control, value] : test_commands) {
            std::cout << "-------------------------------\n";
            std::cout << "Executing: " << control << " = " << value << "\n";
            
            // Validate command if definitions loaded
            if (controls.HasControl(control)) {
                std::string error;
                if (!controls.ValidateCommand(control, value, error)) {
                    std::cerr << "Validation error: " << error << "\n";
                    continue;
                }
            }
            
            mock.SendCommand(control, value);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        
        // Show current state
        std::cout << "\n=== Current Aircraft State ===\n";
        dcs_manager.GetState().DumpState();
        
        if (opts.nonInteractive) {
            std::cout << "Non-interactive run complete.\n";
            mock.Disconnect();
            dcs_manager.Shutdown();
            return 0;
        }

        // Interactive mode
        std::cout << "\n=== Interactive Mode ===\n";
        std::cout << "Enter commands in format: CONTROL VALUE\n";
        std::cout << "Examples:\n";
        std::cout << "  GEAR_LEVER 0\n";
        std::cout << "  LANDING_LIGHT_SW 1\n";
        std::cout << "  state (show current state)\n";
        std::cout << "  quit (exit)\n\n";
        
        std::string line;
        const auto loopStart = std::chrono::steady_clock::now();
        while (true) {
            if (TimedOut(opts, loopStart)) {
                std::cout << "\nTimeout reached, exiting.\n";
                break;
            }
            std::cout << "DCS> ";
            std::getline(std::cin, line);
            
            if (line == "quit" || line == "exit" || line == "q") {
                break;
            }
            
            if (line == "state" || line == "dump") {
                dcs_manager.GetState().DumpState();
                continue;
            }
            
            if (line.empty()) {
                continue;
            }
            
            // Parse command
            size_t space_pos = line.find(' ');
            if (space_pos == std::string::npos) {
                std::cerr << "Invalid command format. Use: CONTROL VALUE\n";
                continue;
            }
            
            std::string control = line.substr(0, space_pos);
            std::string value = line.substr(space_pos + 1);
            
            // Validate and execute
            if (controls.HasControl(control)) {
                std::string error;
                if (!controls.ValidateCommand(control, value, error)) {
                    std::cerr << "Validation error: " << error << "\n";
                    continue;
                }
            }
            
            mock.SendCommand(control, value);
        }
        
    } else {
        // Real DCS connection
        std::cout << "\n=== REAL DCS MODE ===\n";
        std::cout << "Attempting to connect to DCS World...\n";
        
        if (!dcs_manager.Connect()) {
            std::cerr << "Failed to connect to DCS-BIOS\n";
            std::cerr << "Make sure DCS World is running and DCS-BIOS is installed\n";
            return 1;
        }
        
        std::cout << "Connected! Listening for aircraft state...\n";
        std::cout << "Press Ctrl+C to exit\n\n";
        
        // Subscribe to state changes
        dcs_manager.SubscribeToStateRange(0x0000, 0xFFFF, PrintStateCallback);
        
        // Wait and monitor
        std::cout << "Monitoring DCS state updates...\n";
        
        while (dcs_manager.IsConnected()) {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            
            std::cout << "\nCurrent state addresses: " << dcs_manager.GetStateAddressCount() << "\n";
            std::cout << "Aircraft: " << dcs_manager.GetCurrentAircraft() << "\n";
        }
    }
    
    std::cout << "\nShutting down...\n";
    dcs_manager.Shutdown();
    
    std::cout << "Demo complete!\n";
    return 0;
}
