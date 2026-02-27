#include "modes/mode_handler.h"
#include "modes/direct_control_mode.h"
#include "dcs/dcs_manager.h"
#include "core/config_manager.h"
#include "aircraft/f4e_module.h"
#include "conversation/intent.h"
#include <iostream>
#include <memory>
#include "demo_cli.h"

using namespace disco;

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "Mode system functional demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "Jester Mode System Demo\n";
    std::cout << "Testing Direct Control Mode (Mode 1)\n";
    std::cout << "==============================================\n\n";

    // Create config manager
    ConfigManager configManager;
    // Note: In a real app, you'd call configManager.Load("config.json")

    // Create DCS manager
    DCSManager dcsManager(configManager);
    // Note: DCS manager will use mock connection if not connected

    // Create F-4E aircraft module
    F4EModule f4eModule(&dcsManager);

    // Create mode controller
    ModeController modeController;

    // Register Direct Control Mode
    auto directMode = std::make_unique<DirectControlMode>(dcsManager, &f4eModule);
    modeController.RegisterMode("direct_control", std::move(directMode));
    
    std::cout << "Modes registered: " << modeController.GetAvailableModes().size() << "\n";
    std::cout << "Current mode: " << modeController.GetCurrentMode() << "\n\n";
    
    // Test commands (use uppercase positions to match F4E module)
    struct TestCase {
        std::string description;
        std::string command_name;
        std::map<std::string, std::string> parameters;
    };

    std::vector<TestCase> tests = {
        {"Gear Down", "gear", {{"position", "DOWN"}}},
        {"Gear Up", "gear", {{"position", "UP"}}},
        {"Flaps Down", "flaps", {{"position", "DOWN"}}},
        {"Flaps Full", "flaps", {{"position", "FULL"}}},
        {"Master Arm On", "master_arm", {{"state", "ARM"}}},
        {"Master Arm Off", "master_arm", {{"state", "SAFE"}}},
        {"Hook Down", "hook", {{"position", "DOWN"}}},
        {"Hook Up", "hook", {{"position", "UP"}}},
        {"Speed Brake Out", "speed_brake", {{"position", "OUT"}}},
        {"Canopy Open", "canopy", {{"position", "OPEN"}}},
        {"Canopy Close", "canopy", {{"position", "CLOSE"}}},
        {"Landing Lights On", "landing_lights", {{"state", "ON"}}},
    };
    
    std::cout << "=== Running Test Commands ===\n\n";
    
    int passed = 0;
    int failed = 0;
    
    for (const auto& test : tests) {
        std::cout << "Test: " << test.description << "\n";
        std::cout << "----------------------------------------------\n";
        
        // Create command intent
        auto intent = std::make_unique<CommandIntent>();
        intent->command_name = test.command_name;
        intent->parameters = test.parameters;
        intent->confidence = 1.0f;
        
        // Handle intent
        bool handled = modeController.HandleIntent(*intent);
        
        // Generate response
        std::string response = modeController.GenerateResponse(*intent);
        
        if (handled) {
            std::cout << "✓ PASS\n";
            std::cout << "Response: " << response << "\n";
            passed++;
        } else {
            std::cout << "✗ FAIL\n";
            std::cout << "Could not handle intent\n";
            failed++;
        }
        
        std::cout << "\n";
    }
    
    std::cout << "==============================================\n";
    std::cout << "Test Results:\n";
    std::cout << "  Passed: " << passed << "\n";
    std::cout << "  Failed: " << failed << "\n";
    std::cout << "  Total:  " << (passed + failed) << "\n";
    std::cout << "==============================================\n\n";
    
    if (failed == 0) {
        std::cout << "✓ All tests passed!\n";
        std::cout << "Direct Control Mode is fully functional.\n\n";
        return 0;
    } else {
        std::cout << "✗ Some tests failed.\n\n";
        return 1;
    }
}
