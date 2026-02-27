#include "aircraft/aircraft_module.h"
#include "aircraft/f4e_module.h"
#include "dcs/dcs_manager.h"
#include "core/config_manager.h"
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <chrono>
#include "demo_cli.h"

using namespace disco;

void PrintAircraftInfo(const AircraftModule& aircraft) {
    std::cout << "\n";
    std::cout << "================================================\n";
    std::cout << "Aircraft: " << aircraft.GetAircraftName() << "\n";
    std::cout << "Variant:  " << aircraft.GetVariant() << "\n";
    std::cout << "Module ID: " << aircraft.GetModuleId() << "\n";
    std::cout << "================================================\n\n";
    
    // Controls
    std::cout << "Available Controls (" << aircraft.GetControls().size() << "):\n";
    for (const auto& ctrl : aircraft.GetControls()) {
        std::cout << "  - " << ctrl.name << " (" << ctrl.description << ")\n";
        std::cout << "    DCS-BIOS: " << ctrl.dcsbiosId << "\n";
        std::cout << "    Positions: ";
        for (size_t i = 0; i < ctrl.validPositions.size(); ++i) {
            std::cout << ctrl.validPositions[i];
            if (i < ctrl.validPositions.size() - 1) std::cout << ", ";
        }
        std::cout << "\n    Current: " << ctrl.currentPosition << "\n\n";
    }
    
    // Weapons
    std::cout << "Weapons (" << aircraft.GetWeapons().size() << "):\n";
    for (const auto& wpn : aircraft.GetWeapons()) {
        std::cout << "  - " << wpn.name << " (" << wpn.type << ")\n";
        std::cout << "    Quantity: " << wpn.quantity << "/" << wpn.maxQuantity << "\n";
    }
    std::cout << "\n";
    
    // Sequences
    std::cout << "Sequences (" << aircraft.GetSequences().size() << "):\n";
    for (const auto& seq : aircraft.GetSequences()) {
        std::cout << "  - " << seq.name << " [" << seq.category << "]\n";
    }
    std::cout << "\n";
    
    // Checklists
    std::cout << "Checklists (" << aircraft.GetChecklists().size() << "):\n";
    for (const auto& cl : aircraft.GetChecklists()) {
        std::cout << "  - " << cl.name << " [" << cl.category << "]\n";
    }
    std::cout << "\n";
}

void TestControlExecution(AircraftModule& aircraft) {
    std::cout << "\n";
    std::cout << "================================================\n";
    std::cout << "Testing Control Execution\n";
    std::cout << "================================================\n\n";
    
    struct TestCommand {
        std::string control;
        std::string position;
        int delayMs;
    };
    
    std::vector<TestCommand> tests = {
        {"gear", "DOWN", 2000},
        {"flaps", "FULL", 1500},
        {"hook", "DOWN", 1000},
        {"speed_brake", "OUT", 1000},
        {"landing_lights", "ON", 500},
        {"nav_lights", "BRIGHT", 500},
        // Return to normal
        {"speed_brake", "IN", 1000},
        {"hook", "UP", 1000},
        {"flaps", "UP", 1500},
        {"gear", "UP", 2000},
        {"landing_lights", "OFF", 500},
        {"nav_lights", "OFF", 500}
    };
    
    for (const auto& test : tests) {
        std::cout << "Executing: " << test.control << " → " << test.position << "\n";
        
        bool success = aircraft.ExecuteControl(test.control, test.position);
        
        if (success) {
            std::cout << "  ✓ SUCCESS\n";
        } else {
            std::cout << "  ✗ FAILED\n";
        }
        
        if (test.delayMs > 0) {
            std::cout << "  Waiting " << test.delayMs << "ms...\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(test.delayMs));
        }
        std::cout << "\n";
    }
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "Aircraft module live integration demo.");
        return 0;
    }

    std::cout << "================================================\n";
    std::cout << "Jester Aircraft Module Test\n";
    std::cout << "Testing with LIVE DCS CONNECTION\n";
    std::cout << "================================================\n\n";
    
    // Create config manager
    ConfigManager config;
    
    // Create DCS manager
    DCSManager dcsManager(config);
    
    std::cout << "Initializing DCS connection...\n";
    if (!dcsManager.Initialize()) {
        std::cerr << "Failed to initialize DCS manager\n";
        return 1;
    }
    
    std::cout << "Connecting to DCS...\n";
    if (!dcsManager.Connect()) {
        std::cerr << "Failed to connect to DCS\n";
        std::cerr << "Make sure DCS is running and DCS-BIOS is active\n";
        return 1;
    }
    
    std::cout << "✓ Connected to DCS!\n\n";
    
    // Wait a moment for initial state
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    // Create F-4E module
    std::cout << "Creating F-4E aircraft module...\n";
    F4EModule f4e(&dcsManager);
    
    // Print aircraft information
    PrintAircraftInfo(f4e);
    
    // Test factory
    std::cout << "\n";
    std::cout << "================================================\n";
    std::cout << "Testing Aircraft Factory\n";
    std::cout << "================================================\n\n";
    
    auto supportedAircraft = AircraftFactory::GetSupportedAircraft();
    std::cout << "Supported aircraft:\n";
    for (const auto& ac : supportedAircraft) {
        std::cout << "  - " << ac << "\n";
    }
    std::cout << "\n";
    
    // Test creating via factory
    auto aircraft = AircraftFactory::Create("F-4E");
    if (aircraft) {
        std::cout << "✓ Factory created: " << aircraft->GetAircraftName() << "\n\n";
    }

    if (opts.nonInteractive) {
        std::cout << "Non-interactive run complete.\n";
        dcsManager.Disconnect();
        return 0;
    }
    
    // Interactive mode
    std::cout << "================================================\n";
    std::cout << "Interactive Control Mode\n";
    std::cout << "================================================\n\n";
    std::cout << "Commands:\n";
    std::cout << "  test      - Run automated control test sequence\n";
    std::cout << "  gear up   - Raise landing gear\n";
    std::cout << "  gear down - Lower landing gear\n";
    std::cout << "  flaps <pos> - Set flaps (UP/HALF/FULL)\n";
    std::cout << "  hook <pos>  - Set hook (UP/DOWN)\n";
    std::cout << "  status    - Show aircraft status\n";
    std::cout << "  controls  - List all controls\n";
    std::cout << "  quit      - Exit\n\n";
    
    std::string input;
    const auto loopStart = std::chrono::steady_clock::now();
    while (true) {
        if (TimedOut(opts, loopStart)) {
            std::cout << "\nTimeout reached, exiting.\n";
            break;
        }
        std::cout << "F-4E> ";
        std::getline(std::cin, input);
        
        if (input.empty()) continue;
        
        if (input == "quit" || input == "exit" || input == "q") {
            break;
        }
        
        if (input == "test") {
            TestControlExecution(f4e);
            continue;
        }
        
        if (input == "status") {
            std::cout << f4e.GetStateInfo("status") << "\n";
            continue;
        }
        
        if (input == "controls") {
            for (const auto& ctrl : f4e.GetControls()) {
                std::cout << "  " << ctrl.name << " - " << ctrl.description << "\n";
            }
            continue;
        }
        
        // Parse command (e.g., "gear down")
        size_t spacePos = input.find(' ');
        if (spacePos != std::string::npos) {
            std::string control = input.substr(0, spacePos);
            std::string position = input.substr(spacePos + 1);
            
            // Convert to uppercase
            std::transform(position.begin(), position.end(), position.begin(), ::toupper);
            
            std::cout << "Executing: " << control << " → " << position << "\n";
            
            bool success = f4e.ExecuteControl(control, position);
            if (success) {
                std::cout << "✓ Command executed\n";
            } else {
                std::cout << "✗ Command failed\n";
            }
        } else {
            std::cout << "Invalid command format. Use: <control> <position>\n";
        }
    }
    
    std::cout << "\nDisconnecting from DCS...\n";
    dcsManager.Disconnect();
    
    std::cout << "Test complete!\n";
    return 0;
}
