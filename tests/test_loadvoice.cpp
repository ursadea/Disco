#include "tts/piper_tts_engine.h"
#include "core/config_manager.h"
#include <iostream>
#include <cassert>

using namespace jester;

int main() {
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     Piper LoadVoice() Test                 ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n\n";
    
#ifdef JESTER_HAS_ONNX
    try {
        // Test 1: Initialize engine
        std::cout << "[TEST 1] Initializing Piper engine...\n";
        PiperTTSEngine engine;
        bool init = engine.Initialize("data/voices/");
        assert(init && "Engine should initialize");
        std::cout << "  ✓ Engine initialized\n\n";
        
        // Test 2: Load voice model
        std::cout << "[TEST 2] Loading voice model...\n";
        bool loaded = engine.LoadVoice(
            "en_US-lessac-medium",
            "data/voices/en_US-lessac-medium.onnx"
        );
        assert(loaded && "Voice should load");
        std::cout << "  ✓ Voice model loaded\n\n";
        
        // Test 3: Verify available voices
        std::cout << "[TEST 3] Checking available voices...\n";
        auto voices = engine.GetAvailableVoices();
        assert(voices.size() == 1 && "Should have 1 voice");
        assert(voices[0] == "en_US-lessac-medium" && "Voice ID should match");
        std::cout << "  ✓ Voice is available\n\n";
        
        // Test 4: Set default voice
        std::cout << "[TEST 4] Setting default voice...\n";
        bool set = engine.SetDefaultVoice("en_US-lessac-medium");
        assert(set && "Should set default voice");
        std::cout << "  ✓ Default voice set\n\n";
        
        std::cout << "╔════════════════════════════════════════════╗\n";
        std::cout << "║     All LoadVoice() tests PASSED! ✓       ║\n";
        std::cout << "╚════════════════════════════════════════════╝\n";
        
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "\n✗ Test failed with exception: " << e.what() << "\n";
        return 1;
    }
#else
    std::cout << "⚠ ONNX Runtime not available, skipping tests\n";
    return 0;
#endif
}
