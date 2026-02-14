#include "tts/piper_tts_engine.h"
#include <iostream>
#include <cassert>
#include <filesystem>

namespace fs = std::filesystem;

std::string FindModel() {
    std::vector<std::string> paths = {
        "data/voices/en_US-joe-medium.onnx",
        "../../../data/voices/en_US-joe-medium.onnx",
        "../../../../data/voices/en_US-joe-medium.onnx"
    };
    for (const auto& p : paths) {
        if (fs::exists(p)) return p;
    }
    return "";
}

int main() {
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     Text-Mode Piper TTS Test                ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n\n";

    std::string model_path = FindModel();
    if (model_path.empty()) {
        std::cerr << "ERROR: Model not found!\n";
        return 1;
    }
    
    std::string model_dir = model_path.substr(0, model_path.find_last_of("/\\") + 1);
    
    // Test 1: Initialize
    std::cout << "[TEST 1] Initialize Piper Engine\n";
    jester::PiperTTSEngine engine;
    assert(engine.Initialize(model_dir) && "Should initialize");
    std::cout << "  ✓ Initialized\n\n";
    
    // Test 2: Load voice
    std::cout << "[TEST 2] Load Voice\n";
    assert(engine.LoadVoice("en_US-joe-medium", model_path) && "Should load voice");
    engine.SetDefaultVoice("en_US-joe-medium");
    std::cout << "  ✓ Voice loaded\n\n";
    
    // Test 3: Simple text
    std::cout << "[TEST 3] Synthesize Simple Text\n";
    jester::TTSRequest req1;
    req1.text = "hello";
    req1.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result1 = engine.Synthesize(req1);
    assert(result1.IsValid() && "Should produce valid audio");
    assert(result1.audio_samples.size() > 0 && "Should have audio samples");
    assert(result1.sample_rate == 22050 && "Sample rate should be 22050");
    
    std::cout << "  Audio samples: " << result1.audio_samples.size() << "\n";
    std::cout << "  Duration: " << result1.GetDuration() << "s\n";
    std::cout << "  ✓ Simple text works\n\n";
    
    // Test 4: Text with punctuation
    std::cout << "[TEST 4] Synthesize Text with Punctuation\n";
    jester::TTSRequest req2;
    req2.text = "Hello, world! How are you?";
    req2.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result2 = engine.Synthesize(req2);
    assert(result2.IsValid() && "Should handle punctuation");
    assert(result2.audio_samples.size() > result1.audio_samples.size() 
           && "Longer text should produce more audio");
    
    std::cout << "  Audio samples: " << result2.audio_samples.size() << "\n";
    std::cout << "  ✓ Punctuation works\n\n";
    
    // Test 5: Numbers (spelled out is better, but raw should work)
    std::cout << "[TEST 5] Synthesize Text with Numbers\n";
    jester::TTSRequest req3;
    req3.text = "the number 123";
    req3.voice_id = "en_US-joe-medium";
    
    jester::TTSResult result3 = engine.Synthesize(req3);
    assert(result3.IsValid() && "Should handle numbers");
    
    std::cout << "  Audio samples: " << result3.audio_samples.size() << "\n";
    std::cout << "  ✓ Numbers work\n\n";
    
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     All Tests PASSED! ✓                     ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n";
    
    return 0;
}
