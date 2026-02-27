#include "conversation/conversation_subsystem.h"
#include "conversation/intent.h"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <chrono>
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

// Demo command handler
void HandleCommandIntent(const Intent& intent) {
    const auto& cmd = static_cast<const CommandIntent&>(intent);
    
    std::cout << "\n>>> COMMAND EXECUTED <<<\n";
    std::cout << "Command: " << cmd.command_name << "\n";
    
    if (!cmd.parameters.empty()) {
        std::cout << "Parameters:\n";
        for (const auto& [key, value] : cmd.parameters) {
            std::cout << "  " << key << " = " << value << "\n";
        }
    }
    
    std::cout << "Confidence: " << cmd.confidence << "\n";
    std::cout << ">>>>>>>>>>>>>>>>>>>>>>>\n\n";
}

// Demo query handler
void HandleQueryIntent(const Intent& intent) {
    const auto& query = static_cast<const QueryIntent&>(intent);
    
    std::cout << "\n>>> QUERY RECEIVED <<<\n";
    std::cout << "Subject: " << query.subject << "\n";
    std::cout << "Type: " << QueryTypeToString(query.query_type) << "\n";
    std::cout << ">>>>>>>>>>>>>>>>>>>\n\n";
}

// Demo TTS callback
void TTSCallback(const std::string& text) {
    std::cout << "\n[TTS] >> " << text << " <<\n\n";
}

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "Conversation subsystem demo.");
        return 0;
    }

    std::cout << "==============================================\n";
    std::cout << "Jester Conversation System Demo\n";
    std::cout << "==============================================\n\n";
    
    // Create conversation subsystem
    ConversationSubsystem conversation;
    
    // Initialize
    if (!conversation.Initialize()) {
        std::cerr << "Failed to initialize conversation subsystem\n";
        return 1;
    }
    
    const std::string commonPatterns = ResolveRepoRelative("data/patterns/common_patterns.json");
    const std::string aircraftPatterns = ResolveRepoRelative("data/patterns/f4e_commands.json");

    if (!conversation.LoadPatterns(commonPatterns, aircraftPatterns)) {
        std::cerr << "Failed to load patterns\n";
        std::cerr << "Resolved common path: " << commonPatterns << "\n";
        std::cerr << "Resolved aircraft path: " << aircraftPatterns << "\n";
        return 1;
    }
    
    // Register handlers
    conversation.RegisterIntentHandler(Intent::Type::COMMAND, HandleCommandIntent);
    conversation.RegisterIntentHandler(Intent::Type::QUERY, HandleQueryIntent);
    conversation.RegisterResponseCallback(TTSCallback);
    
    // Test inputs
    std::vector<std::pair<std::string, float>> test_inputs = {
        {"gear down", 1.0f},
        {"roger", 1.0f},
        {"raise the gear", 0.95f},
        {"flaps maneuvering", 1.0f},
        {"what's my fuel", 0.9f},
        {"lights on", 0.85f},
        {"landing lights on", 0.95f},
        {"canopy open", 1.0f},
        {"master arm on", 1.0f},
        {"help", 1.0f},
        {"start engines", 0.95f},
        {"check", 1.0f},
        {"negative", 1.0f},
        {"cancel that", 1.0f},
        {"some unknown command", 0.7f}
    };
    
    std::cout << "\n=== Running Test Inputs ===\n\n";
    
    for (const auto& [text, confidence] : test_inputs) {
        std::cout << "----------------------------------------------\n";
        std::cout << "INPUT: \"" << text << "\" (ASR confidence: " << confidence << ")\n";
        std::cout << "----------------------------------------------\n";
        
        conversation.ProcessSpeech(text, confidence);
        
        // Small delay for readability
        std::cout << "\n";
    }
    
    // Print conversation history
    conversation.PrintHistory(10);

    if (opts.nonInteractive) {
        std::cout << "\nNon-interactive run complete.\n";
        return 0;
    }
    
    // Interactive mode
    std::cout << "\n=== Interactive Mode ===\n";
    std::cout << "Enter commands (or 'quit' to exit):\n\n";
    
    std::string input;
    const auto loopStart = std::chrono::steady_clock::now();
    while (true) {
        if (TimedOut(opts, loopStart)) {
            std::cout << "\nTimeout reached, exiting.\n";
            break;
        }
        std::cout << "PILOT> ";
        std::getline(std::cin, input);
        
        if (input == "quit" || input == "exit" || input == "q") {
            break;
        }
        
        if (input.empty()) {
            continue;
        }
        
        conversation.ProcessSpeech(input, 1.0f);
        std::cout << "\n";
    }
    
    std::cout << "\n=== Final Conversation History ===\n";
    conversation.PrintHistory(10);
    
    std::cout << "\nDemo complete!\n";
    return 0;
}
