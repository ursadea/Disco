// Simple Voice Integration Demo
// Demonstrates VoiceManager + ConversationManager working together

#include "audio/voice_manager.h"
#include "conversation/conversation_manager.h"
#include "conversation/conversation_context.h"
#include "conversation/intent_resolver.h"
#include "conversation/pattern_matcher.h"
#include "core/log_manager.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <filesystem>
#include "demo_cli.h"

using namespace disco;
using namespace std::chrono_literals;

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

int main(int argc, char** argv) {
    const auto opts = ParseDemoCliArgs(argc, argv);
    if (opts.showHelp) {
        PrintDemoCliHelp(argv[0], "Voice integration end-to-end demo.");
        return 0;
    }

    std::cout << "===============================================\n";
    std::cout << "  Disco Voice Integration Demo\n";
    std::cout << "===============================================\n\n";

    // Initialize logging
    auto logger = std::make_unique<LogManager>("logs/voice_demo.log", LogLevel::INFO);
    logger->Info("Voice Integration Demo Starting");

    // Create conversation components
    auto context = std::make_unique<ConversationContext>();
    auto pattern_matcher = std::make_unique<PatternMatcher>();
    auto resolver = std::make_unique<IntentResolver>(*pattern_matcher, *context);
    auto conversation_mgr = std::make_unique<ConversationManager>(*resolver, *context);

    // Create voice manager
    auto voice_mgr = std::make_unique<VoiceManager>(*conversation_mgr);

    std::string asr_model_dir = ResolveRepoRelative("voice_engine/models/asr");
    std::string tts_model_dir = ResolveRepoRelative("voice_engine/models/tts/vits-piper-en_US-joe-medium");

    std::cout << "Initializing voice engines...\n";
    std::cout << "ASR Models: " << asr_model_dir << "\n";
    std::cout << "TTS Model:  " << tts_model_dir << "\n\n";

    if (!voice_mgr->Initialize(asr_model_dir, tts_model_dir)) {
        std::cerr << "ERROR: Failed to initialize voice manager\n";
        std::cerr << "\nPlease ensure:\n";
        std::cerr << "  1. Sherpa-ONNX is downloaded (run voice_engine/scripts/00_download_sherpa.ps1)\n";
        std::cerr << "  2. Voice models are downloaded\n";
        std::cerr << "  3. Paths above point to valid model directories\n";
        return 1;
    }

    std::cout << "✓ Voice engines initialized successfully!\n\n";
    std::cout << "System is now listening to your microphone.\n";
    std::cout << "Try saying things like:\n";
    std::cout << "  - \"Hello\"\n";
    std::cout << "  - \"Test\"\n";
    std::cout << "  - \"Gear down\"\n";
    std::cout << "  - \"Flaps full\"\n\n";
    std::cout << "Press Ctrl+C to exit.\n\n";
    std::cout << "===============================================\n\n";

    if (opts.nonInteractive) {
        std::this_thread::sleep_for(2s);
        std::cout << "Non-interactive run complete.\n";
        voice_mgr->Shutdown();
        return 0;
    }

    // Run for a while or until interrupted
    try {
        const auto loopStart = std::chrono::steady_clock::now();
        while (true) {
            if (TimedOut(opts, loopStart)) {
                std::cout << "\nTimeout reached, exiting.\n";
                break;
            }
            std::this_thread::sleep_for(1s);
            
            // Check if still running
            if (!voice_mgr->IsRunning()) {
                std::cout << "Voice manager stopped unexpectedly\n";
                break;
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Exception in main loop: " << e.what() << "\n";
    }

    std::cout << "\nShutting down...\n";
    voice_mgr->Shutdown();
    
    std::cout << "Demo complete.\n";
    return 0;
}
