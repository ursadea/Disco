#include "ai_monitor/ai_crew_monitor.h"
#include "dcs/dcs_manager.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>
#include "demo_cli.h"

using namespace disco;

void PrintActivityState(const AIActivityState& state) {
    std::cout << "\n╔═══════════════════════════════════════╗\n";
    std::cout << "║      AI Crew Activity State           ║\n";
    std::cout << "╚═══════════════════════════════════════╝\n";
    std::cout << "  Level:       " << ActivityLevelToString(state.level) << "\n";
    std::cout << "  Description: " << state.description << "\n";
    std::cout << "  Speaking:    " << (state.is_speaking ? "Yes" : "No") << "\n";
    std::cout << "  Task Active: " << (state.is_executing_task ? "Yes" : "No") << "\n";
    std::cout << "  Threats:     " << state.threat_count << "\n";
    std::cout << "  Can Interrupt: " << (state.CanInterrupt() ? "YES" : "NO") << "\n";
    std::cout << "\n";
}

void PrintCommandSafety(const AICrewMonitor& monitor, const std::string& command) {
    bool can_execute = monitor.CanExecuteCommand(command);
    
    std::cout << "  Command: \"" << command << "\" - "
              << (can_execute ? "✓ SAFE" : "✗ BLOCKED") << "\n";
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "AI crew monitor functional demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "Jester AI Crew Monitor Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create core components
    ConfigManager config;
    EventBus event_bus;
    
    // Configure AI integration
    config.Set("ai_integration.respect_ai_priority", true);
    config.Set("ai_integration.defer_to_ai_in_emergency", true);
    config.Set("ai_integration.defer_to_ai_in_combat", true);
    config.Set("ai_integration.ai_activity_check_interval_ms", 100);

    // Configure DCS connection
    config.Set("dcs.port", 7778);
    config.Set("dcs.send_port", 7779);
    config.Set("dcs.use_mock", true);  // Mock mode

    // Create managers
    DCSManager dcs_manager(config);
    AICrewMonitor ai_monitor(dcs_manager, config, event_bus);

    if (!dcs_manager.Initialize()) {
        std::cerr << "Failed to initialize DCS manager\n";
        return 1;
    }
    
    if (!ai_monitor.Initialize()) {
        std::cerr << "Failed to initialize AI crew monitor\n";
        return 1;
    }

    if (opts.nonInteractive) {
        std::cout << "Running non-interactive smoke path...\n";
        auto state = ai_monitor.GetCurrentActivity();
        PrintActivityState(state);
        PrintCommandSafety(ai_monitor, "gear_down");
        PrintCommandSafety(ai_monitor, "weapon_select");
        ai_monitor.Shutdown();
        dcs_manager.Shutdown();
        std::cout << "Non-interactive run complete.\n";
        return 0;
    }
    
    // Subscribe to AI activity changes
    event_bus.Subscribe(EventType::AI_ACTIVITY_CHANGED, [](const Event& e) {
        if (e.data.has_value()) {
            try {
                const auto& state = std::any_cast<AIActivityState>(e.data);
                std::cout << "\n🔔 AI Activity Changed: " 
                          << ActivityLevelToString(state.level) << "\n";
            }
            catch (...) {}
        }
    });
    
    // Register activity callback
    ai_monitor.RegisterActivityCallback([](const AIActivityState& state) {
        if (state.IsEmergency()) {
            std::cout << "\n⚠️  EMERGENCY DETECTED - All commands blocked!\n";
        }
        else if (state.IsTactical()) {
            std::cout << "\n⚡ Tactical engagement - Complex commands blocked\n";
        }
    });
    
    std::cout << "\n=== AI Crew Monitor Demo ===\n";
    std::cout << "1. View current AI activity\n";
    std::cout << "2. Test command safety (simulated states)\n";
    std::cout << "3. Simulate emergency\n";
    std::cout << "4. Simulate tactical engagement\n";
    std::cout << "5. Simulate idle state\n";
    std::cout << "6. Toggle AI priority\n";
    std::cout << "7. Monitor real-time\n";
    std::cout << "0. Quit\n\n";
    
    bool running = true;
    const auto loopStart = std::chrono::steady_clock::now();
    while (running) {
        if (TimedOut(opts, loopStart)) {
            std::cout << "\nTimeout reached, exiting.\n";
            break;
        }
        std::cout << "Select option: ";
        std::string input;
        std::getline(std::cin, input);
        
        if (input.empty()) continue;
        
        int choice = std::stoi(input);
        
        switch (choice) {
            case 0:
                running = false;
                break;
                
            case 1: {
                // View current activity
                std::cout << "\n=== Current AI Activity ===\n";
                auto state = ai_monitor.GetCurrentActivity();
                PrintActivityState(state);
                break;
            }
            
            case 2: {
                // Test command safety
                std::cout << "\n=== Command Safety Check ===\n";
                std::cout << "Current AI Level: " 
                          << ActivityLevelToString(ai_monitor.GetActivityLevel()) << "\n\n";
                
                std::cout << "Testing Commands:\n";
                PrintCommandSafety(ai_monitor, "gear_down");
                PrintCommandSafety(ai_monitor, "flaps_up");
                PrintCommandSafety(ai_monitor, "lights_on");
                PrintCommandSafety(ai_monitor, "radar_mode");
                PrintCommandSafety(ai_monitor, "weapon_select");
                PrintCommandSafety(ai_monitor, "lock_target");
                
                std::cout << "\n";
                break;
            }
            
            case 3: {
                // Simulate emergency
                std::cout << "\n=== Simulating Emergency ===\n";
                std::cout << "Note: In real operation, this would be detected from DCS-BIOS\n";
                std::cout << "      (fire warnings, hydraulic failures, etc.)\n";
                std::cout << "\nIn production:\n";
                std::cout << "  - All commands would be blocked\n";
                std::cout << "  - Real Jester takes full control\n";
                std::cout << "  - Our system only provides status updates\n";
                std::cout << "\n";
                break;
            }
            
            case 4: {
                // Simulate tactical engagement
                std::cout << "\n=== Simulating Tactical Engagement ===\n";
                std::cout << "Note: In real operation, this would be detected from DCS-BIOS\n";
                std::cout << "      (radar locked, tracking targets, weapons armed)\n";
                std::cout << "\nIn production:\n";
                std::cout << "  - Simple commands (gear, flaps) still allowed\n";
                std::cout << "  - Complex commands (radar, weapons) blocked\n";
                std::cout << "  - Real Jester maintains tactical control\n";
                std::cout << "\n";
                break;
            }
            
            case 5: {
                // Simulate idle
                std::cout << "\n=== Idle State ===\n";
                std::cout << "AI crew is idle - all commands safe to execute\n\n";
                break;
            }
            
            case 6: {
                // Toggle AI priority
                bool current = config.Get<bool>("ai_integration.respect_ai_priority", true);
                config.Set("ai_integration.respect_ai_priority", !current);
                
                std::cout << "\nAI Priority: " 
                          << (current ? "DISABLED" : "ENABLED") << "\n";
                
                if (!current) {
                    std::cout << "⚠️  WARNING: AI priority disabled!\n";
                    std::cout << "    Commands will execute even during emergencies.\n";
                    std::cout << "    This is dangerous and not recommended.\n";
                } else {
                    std::cout << "✓ AI priority enabled (recommended)\n";
                }
                std::cout << "\n";
                break;
            }
            
            case 7: {
                // Real-time monitoring
                std::cout << "\n=== Real-Time Monitoring ===\n";
                std::cout << "Press Enter to stop...\n\n";
                
                auto start_time = std::chrono::steady_clock::now();
                AIActivityLevel last_level = ai_monitor.GetActivityLevel();
                int update_count = 0;
                
                while (true) {
                    auto current_level = ai_monitor.GetActivityLevel();
                    auto state = ai_monitor.GetCurrentActivity();
                    
                    // Print status line
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::steady_clock::now() - start_time).count();
                    
                    std::cout << "\r[" << std::setw(3) << elapsed << "s] "
                              << "Level: " << std::setw(10) << ActivityLevelToString(current_level)
                              << " | Emergency: " << (state.IsEmergency() ? "YES" : "NO ")
                              << " | Tactical: " << (state.IsTactical() ? "YES" : "NO ")
                              << " | Updates: " << update_count
                              << std::flush;
                    
                    if (current_level != last_level) {
                        last_level = current_level;
                        update_count++;
                    }
                    
                    // Check for Enter key
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    
                    // Simple check for input (non-blocking would be better)
                    if (std::cin.peek() != EOF && std::cin.peek() == '\n') {
                        std::cin.get();
                        break;
                    }
                }
                
                std::cout << "\n\nMonitoring stopped.\n\n";
                break;
            }
            
            default:
                std::cout << "Invalid option\n\n";
                break;
        }
    }
    
    std::cout << "\nShutting down...\n";
    ai_monitor.Shutdown();
    dcs_manager.Shutdown();
    
    std::cout << "\n=== Safety Summary ===\n";
    std::cout << "AI Crew Monitor provides:\n";
    std::cout << "  ✓ Emergency detection\n";
    std::cout << "  ✓ Tactical engagement awareness\n";
    std::cout << "  ✓ Command safety checking\n";
    std::cout << "  ✓ Priority-based control handoff\n";
    std::cout << "  ✓ Event-driven notifications\n";
    std::cout << "\nThis ensures our voice system never interferes\n";
    std::cout << "with Real Jester's critical safety functions!\n";
    std::cout << "\nDemo complete!\n";
    
    return 0;
}
