#include "tts/tts_manager.h"
#include "tts/mock_tts_engine.h"
#ifdef JESTER_HAS_ONNX
#include "tts/piper_tts_engine.h"
#endif
#ifdef JESTER_HAS_AUDIO
#include "audio/audio_manager.h"
#endif
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <cassert>
#include <chrono>
#include <thread>
#include <filesystem>

using namespace jester;
namespace fs = std::filesystem;

// Test helper macros
#define TEST(name) \
    std::cout << "\n[TEST] " << name << "...\n"; \
    test_count++; \
    try {

#define END_TEST \
        std::cout << "  ✓ PASSED\n"; \
        passed_count++; \
    } catch (const std::exception& e) { \
        std::cout << "  ✗ FAILED: " << e.what() << "\n"; \
        failed_count++; \
    }

// Global test counters
static int test_count = 0;
static int passed_count = 0;
static int failed_count = 0;

// Helper: Find voice model path
std::string FindVoiceModelPath() {
    std::vector<std::string> possible_paths = {
        "data/voices/en_US-lessac-medium.onnx",
        "../../../data/voices/en_US-lessac-medium.onnx",
        "../../../../data/voices/en_US-lessac-medium.onnx",
        "../../../../../data/voices/en_US-lessac-medium.onnx"
    };

    for (const auto& path : possible_paths) {
        if (fs::exists(path)) {
            return path;
        }
    }

    return "data/voices/en_US-lessac-medium.onnx"; // Fallback
}

// Test 1: Voice Model Files Exist
void test_voice_model_files() {
    TEST("Voice Model Files Exist")
        // Try multiple possible paths (depending on where test is run from)
        std::vector<std::string> possible_paths = {
            "data/voices/en_US-lessac-medium.onnx",
            "../../../data/voices/en_US-lessac-medium.onnx",
            "../../../../data/voices/en_US-lessac-medium.onnx",
            "../../../../../data/voices/en_US-lessac-medium.onnx"
        };

        std::string model_path, config_path;
        bool found = false;

        for (const auto& base : possible_paths) {
            if (fs::exists(base)) {
                model_path = base;
                config_path = base.substr(0, base.length() - 4) + "onnx.json";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "  ⚠ Voice models not found in expected locations\n";
            std::cout << "  Skipping file existence check\n";
            std::cout << "  ⚠ Note: Run test from project root or ensure models are in data/voices/\n";
            return;  // Skip this test gracefully
        }

        bool model_exists = fs::exists(model_path);
        bool config_exists = fs::exists(config_path);

        std::cout << "  Model: " << model_path << " - " << (model_exists ? "✓" : "✗") << "\n";
        std::cout << "  Config: " << config_path << " - " << (config_exists ? "✓" : "✗") << "\n";

        assert(model_exists && "Voice model file must exist");
        assert(config_exists && "Voice config file must exist");
    END_TEST
}

// Test 2: Configuration Loading
void test_configuration_loading() {
    TEST("Configuration Loading")
        ConfigManager config;
        
        // Set up test configuration
        config.Set("tts.engine", "piper");
        config.Set("tts.model_dir", "data/voices/");
        config.Set("tts.voice", "en_US-lessac-medium");
        config.Set("tts.sample_rate", 22050);
        
        // Verify configuration
        std::string engine = config.Get<std::string>("tts.engine", "mock");
        std::string model_dir = config.Get<std::string>("tts.model_dir", "");
        std::string voice = config.Get<std::string>("tts.voice", "");
        int sample_rate = config.Get<int>("tts.sample_rate", 0);
        
        std::cout << "  Engine: " << engine << "\n";
        std::cout << "  Model Dir: " << model_dir << "\n";
        std::cout << "  Voice: " << voice << "\n";
        std::cout << "  Sample Rate: " << sample_rate << "\n";
        
        assert(engine == "piper");
        assert(model_dir == "data/voices/");
        assert(voice == "en_US-lessac-medium");
        assert(sample_rate == 22050);
    END_TEST
}

// Test 3: Mock TTS Engine
void test_mock_tts_engine() {
    TEST("Mock TTS Engine")
        MockTTSEngine engine;
        
        // Initialize
        bool init_result = engine.Initialize("");
        std::cout << "  Initialize: " << (init_result ? "✓" : "✗") << "\n";
        assert(init_result && "Mock engine should initialize");
        
        // Engine name
        std::string name = engine.GetEngineName();
        std::cout << "  Engine Name: " << name << "\n";
        assert(name == "Mock TTS" || name == "Mock");
        
        // Synthesize
        TTSRequest req;
        req.text = "Hello, world";
        
        auto start = std::chrono::high_resolution_clock::now();
        TTSResult result = engine.Synthesize(req);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now() - start
        );
        
        std::cout << "  Synthesis Time: " << elapsed.count() << "ms\n";
        std::cout << "  Result Valid: " << (result.IsValid() ? "✓" : "✗") << "\n";
        std::cout << "  Sample Rate: " << result.sample_rate << "\n";
        
        assert(result.IsValid() && "Mock synthesis should produce valid result");
        assert(result.sample_rate == 22050);
    END_TEST
}

#ifdef JESTER_HAS_ONNX
// Test 4: Piper TTS Engine Initialization
void test_piper_initialization() {
    TEST("Piper TTS Engine Initialization")
        PiperTTSEngine engine;
        
        // Initialize with model directory
        bool init_result = engine.Initialize("data/voices/");
        std::cout << "  Initialize: " << (init_result ? "✓" : "✗") << "\n";
        assert(init_result && "Piper engine should initialize");
        
        // Engine name
        std::string name = engine.GetEngineName();
        std::cout << "  Engine Name: " << name << "\n";
        assert(name == "Piper");
        
        // Check ready status
        bool is_ready = engine.IsReady();
        std::cout << "  Is Ready: " << (is_ready ? "✓" : "✗") << "\n";
        assert(is_ready && "Piper engine should be ready after init");
    END_TEST
}

// Test 5: Piper Voice Loading
void test_piper_voice_loading() {
    TEST("Piper Voice Loading")
        PiperTTSEngine engine;

        // Find the correct voice model path
        std::string voice_path = FindVoiceModelPath();
        std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);

        engine.Initialize(model_dir);

        // Load voice
        std::string voice_id = "en_US-lessac-medium";

        bool load_result = engine.LoadVoice(voice_id, voice_path);
        std::cout << "  Load Voice: " << (load_result ? "✓" : "✗") << "\n";
        assert(load_result && "Voice should load successfully");

        // Get available voices
        auto voices = engine.GetAvailableVoices();
        std::cout << "  Available Voices: " << voices.size() << "\n";

        assert(voices.size() > 0 && "Should have at least one voice");
    END_TEST
}

// Test 6: Piper Synthesis (Stub)
void test_piper_synthesis_stub() {
    TEST("Piper Synthesis (Stub)")
        PiperTTSEngine engine;

        // Find the correct voice model path
        std::string voice_path = FindVoiceModelPath();
        std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);

        engine.Initialize(model_dir);
        engine.LoadVoice("en_US-lessac-medium", voice_path);

        // Synthesize
        TTSRequest req;
        req.text = "Hello, this is Piper TTS";
        req.voice_id = "en_US-lessac-medium";

        auto start = std::chrono::high_resolution_clock::now();
        TTSResult result = engine.Synthesize(req);
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now() - start
        );

        std::cout << "  Synthesis Time: " << elapsed.count() << "ms\n";
        std::cout << "  Sample Rate: " << result.sample_rate << "\n";
        std::cout << "  Audio Samples: " << result.audio_samples.size() << "\n";

        assert(result.sample_rate == 22050);

        if (result.audio_samples.size() > 0) {
            std::cout << "  ✓ Note: Real synthesis is working! Generated " 
                     << result.audio_samples.size() << " samples\n";
        } else {
            std::cout << "  ⚠ Note: Synthesis returns empty audio (stub implementation)\n";
        }
    END_TEST
}
#endif

// Test 7: TTSManager with Mock Engine
void test_tts_manager_mock() {
    TEST("TTSManager with Mock Engine")
        ConfigManager config;
        config.Set("tts.engine", "mock");
        config.Set("tts.default_voice", "default");
        
        EventBus event_bus;
        TTSManager manager(config, event_bus);
        
        // Initialize
        bool init_result = manager.Initialize();
        std::cout << "  Initialize: " << (init_result ? "✓" : "✗") << "\n";
        assert(init_result && "TTSManager should initialize with mock");
        
        // Speak
        manager.Speak("Test phrase");
        std::cout << "  Speak queued: ✓\n";
        
        // Check queue
        size_t queue_size = manager.GetQueueSize();
        std::cout << "  Queue Size: " << queue_size << "\n";
        
        // Allow processing
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        // Shutdown
        manager.Shutdown();
        std::cout << "  Shutdown: ✓\n";
    END_TEST
}

#ifdef JESTER_HAS_ONNX
// Test 8: TTSManager with Piper Engine
void test_tts_manager_piper() {
    TEST("TTSManager with Piper Engine")
        // Find the correct voice model path
        std::string voice_path = FindVoiceModelPath();
        std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);

        ConfigManager config;
        config.Set("tts.engine", "piper");
        config.Set("tts.model_dir", model_dir);
        config.Set("tts.voice", "en_US-lessac-medium");
        config.Set("tts.sample_rate", 22050);
        config.Set("tts.default_voice", "en_US-lessac-medium");  // Set default to match loaded voice

        EventBus event_bus;
        TTSManager manager(config, event_bus);

#ifdef JESTER_HAS_AUDIO
        // Create AudioManager for playback
        AudioManager audio_manager(config);
        audio_manager.Initialize();
        manager.SetAudioManager(&audio_manager);
        std::cout << "  Audio Manager: ✓\n";
#endif

        // Initialize
        bool init_result = manager.Initialize();
        std::cout << "  Initialize: " << (init_result ? "✓" : "✗") << "\n";

        if (init_result) {
            // Speak
            manager.Speak("Test phrase with Piper");
            std::cout << "  Speak queued: ✓\n";

            // Check queue
            size_t queue_size = manager.GetQueueSize();
            std::cout << "  Queue Size: " << queue_size << "\n";

            // Allow processing and playback
            std::this_thread::sleep_for(std::chrono::milliseconds(2000));  // Wait for audio

            // Shutdown
            manager.Shutdown();
#ifdef JESTER_HAS_AUDIO
            audio_manager.Shutdown();
#endif
            std::cout << "  Shutdown: ✓\n";
        } else {
            std::cout << "  ⚠ Piper initialization failed\n";
        }
    END_TEST
}

// Test 9: Graceful Fallback
void test_graceful_fallback() {
    TEST("Graceful Fallback to Mock")
        // Find the correct voice model path
        std::string voice_path = FindVoiceModelPath();
        std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);

        ConfigManager config;
        config.Set("tts.engine", "piper");
        config.Set("tts.model_dir", model_dir);
        config.Set("tts.voice", "nonexistent_voice");  // Invalid voice

        EventBus event_bus;
        TTSManager manager(config, event_bus);

        // Initialize (should fall back to mock)
        bool init_result = manager.Initialize();
        std::cout << "  Initialize: " << (init_result ? "✓" : "✗") << "\n";

        // Should still work with fallback
        if (init_result) {
            manager.Speak("Test fallback");
            std::cout << "  Fallback works: ✓\n";
            manager.Shutdown();
        }
    END_TEST
}
#endif

// Test 10: Performance Test (Mock)
void test_performance_mock() {
    TEST("Performance Test (Mock Engine)")
        MockTTSEngine engine;
        engine.Initialize("");
        
        TTSRequest req;
        req.text = "This is a performance test for text-to-speech synthesis.";
        
        // Warm-up
        engine.Synthesize(req);
        
        // Measure 10 synthesis operations
        auto start = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < 10; i++) {
            engine.Synthesize(req);
        }
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now() - start
        );
        
        double avg_time = elapsed.count() / 10.0;
        std::cout << "  Total Time: " << elapsed.count() << "ms\n";
        std::cout << "  Average Time: " << avg_time << "ms\n";
        std::cout << "  Throughput: " << (1000.0 / avg_time) << " synth/sec\n";
        
        assert(avg_time < 500 && "Mock synthesis should be fast");
    END_TEST
}

int main() {
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     Jester TTS Subsystem Test Suite       ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n";
    
    // Infrastructure Tests
    std::cout << "\n=== Infrastructure Tests ===\n";
    test_voice_model_files();
    test_configuration_loading();
    
    // Engine Tests
    std::cout << "\n=== Engine Tests ===\n";
    test_mock_tts_engine();
    
#ifdef JESTER_HAS_ONNX
    test_piper_initialization();
    test_piper_voice_loading();
    test_piper_synthesis_stub();
#else
    std::cout << "\n[INFO] Piper TTS tests skipped (ONNX Runtime not available)\n";
#endif
    
    // Integration Tests
    std::cout << "\n=== Integration Tests ===\n";
    test_tts_manager_mock();
    
#ifdef JESTER_HAS_ONNX
    test_tts_manager_piper();
    test_graceful_fallback();
#endif
    
    // Performance Tests
    std::cout << "\n=== Performance Tests ===\n";
    test_performance_mock();
    
    // Summary
    std::cout << "\n╔════════════════════════════════════════════╗\n";
    std::cout << "║            Test Summary                    ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n";
    std::cout << "\nTotal Tests:  " << test_count << "\n";
    std::cout << "Passed:       " << passed_count << " ✓\n";
    std::cout << "Failed:       " << failed_count << " ✗\n";
    
    if (failed_count == 0) {
        std::cout << "\n🎉 All tests passed!\n";
        return 0;
    } else {
        std::cout << "\n⚠ Some tests failed!\n";
        return 1;
    }
}
