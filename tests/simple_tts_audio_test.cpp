#include "tts/piper_tts_engine.h"
#include "audio/audio_manager.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <iostream>
#include <thread>
#include <filesystem>

using namespace jester;
namespace fs = std::filesystem;

std::string FindVoiceModel() {
    std::vector<std::string> paths = {
        "data/voices/en_US-lessac-medium.onnx",
        "../../../data/voices/en_US-lessac-medium.onnx",
        "../../../../data/voices/en_US-lessac-medium.onnx"
    };
    for (const auto& path : paths) {
        if (fs::exists(path)) return path;
    }
    return "";
}

int main() {
    std::cout << "╔════════════════════════════════════════════╗\n";
    std::cout << "║     Simple TTS Audio Test                  ║\n";
    std::cout << "╚════════════════════════════════════════════╝\n\n";

    // Find voice
    std::string voice_path = FindVoiceModel();
    if (voice_path.empty()) {
        std::cerr << "Voice model not found!\n";
        return 1;
    }
    
    std::string model_dir = voice_path.substr(0, voice_path.find_last_of("/\\") + 1);
    
    // Initialize Piper
    std::cout << "[1] Initializing Piper TTS...\n";
    PiperTTSEngine piper;
    if (!piper.Initialize(model_dir)) {
        std::cerr << "Failed to initialize Piper!\n";
        return 1;
    }
    
    std::cout << "[2] Loading voice model...\n";
    if (!piper.LoadVoice("en_US-lessac-medium", voice_path)) {
        std::cerr << "Failed to load voice!\n";
        return 1;
    }
    piper.SetDefaultVoice("en_US-lessac-medium");
    
    // Initialize AudioManager
    std::cout << "[3] Initializing Audio Manager...\n";
    ConfigManager config;
    config.Set("audio.sample_rate", 22050);
    config.Set("audio.channels", 1);
    
    EventBus event_bus;
    AudioManager audio(config);
    if (!audio.Initialize()) {
        std::cerr << "Failed to initialize audio!\n";
        return 1;
    }
    
    // Synthesize
    std::cout << "[4] Synthesizing speech...\n";
    TTSRequest req;
    req.text = "Hello! This is a test of the Piper text to speech system.";
    req.voice_id = "en_US-lessac-medium";
    
    TTSResult result = piper.Synthesize(req);
    
    if (!result.IsValid() || result.audio_samples.empty()) {
        std::cerr << "Synthesis failed!\n";
        return 1;
    }
    
    std::cout << "[5] Playing audio (" << result.audio_samples.size() << " samples)...\n";
    std::cout << "    Duration: " << result.GetDuration() << " seconds\n";
    std::cout << "    Listen for sound from your speakers!\n\n";
    
    // Play audio
    if (!audio.PlayAudio(result.audio_samples)) {
        std::cerr << "Failed to play audio!\n";
        return 1;
    }
    
    // Wait for playback
    while (audio.IsPlaying()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "." << std::flush;
    }
    
    std::cout << "\n\n[6] ✓ Audio playback complete!\n";
    
    audio.Shutdown();
    piper.Shutdown();
    
    return 0;
}
