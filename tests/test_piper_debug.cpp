#include "tts/piper_tts_engine.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstdint>

namespace fs = std::filesystem;

// Simple WAV file writer
void WriteWAV(const std::string& filename, const std::vector<float>& samples, int sample_rate) {
    std::ofstream file(filename, std::ios::binary);
    
    // WAV header
    file.write("RIFF", 4);
    uint32_t file_size = 36 + samples.size() * 2;  // 16-bit samples
    file.write(reinterpret_cast<char*>(&file_size), 4);
    file.write("WAVE", 4);
    
    // fmt chunk
    file.write("fmt ", 4);
    uint32_t fmt_size = 16;
    file.write(reinterpret_cast<char*>(&fmt_size), 4);
    uint16_t audio_format = 1;  // PCM
    file.write(reinterpret_cast<char*>(&audio_format), 2);
    uint16_t num_channels = 1;
    file.write(reinterpret_cast<char*>(&num_channels), 2);
    uint32_t sr = sample_rate;
    file.write(reinterpret_cast<char*>(&sr), 4);
    uint32_t byte_rate = sample_rate * 2;
    file.write(reinterpret_cast<char*>(&byte_rate), 4);
    uint16_t block_align = 2;
    file.write(reinterpret_cast<char*>(&block_align), 2);
    uint16_t bits_per_sample = 16;
    file.write(reinterpret_cast<char*>(&bits_per_sample), 2);
    
    // data chunk
    file.write("data", 4);
    uint32_t data_size = samples.size() * 2;
    file.write(reinterpret_cast<char*>(&data_size), 4);
    
    // Convert float to int16
    for (float sample : samples) {
        int16_t int_sample = static_cast<int16_t>(sample * 32767.0f);
        file.write(reinterpret_cast<char*>(&int_sample), 2);
    }
    
    file.close();
}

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
    std::cout << "=== Piper TTS Debug Test ===\n\n";

    std::string model_path = FindModel();
    if (model_path.empty()) {
        std::cerr << "ERROR: Model not found!\n";
        return 1;
    }
    
    std::string model_dir = model_path.substr(0, model_path.find_last_of("/\\") + 1);
    
    // Initialize
    jester::PiperTTSEngine engine;
    engine.Initialize(model_dir);
    engine.LoadVoice("en_US-joe-medium", model_path);
    engine.SetDefaultVoice("en_US-joe-medium");
    
    // Test simple word
    jester::TTSRequest req;
    req.text = "hello";
    req.voice_id = "en_US-joe-medium";
    
    std::cout << "Synthesizing: " << req.text << "\n";
    jester::TTSResult result = engine.Synthesize(req);
    
    if (!result.IsValid()) {
        std::cerr << "Synthesis failed!\n";
        return 1;
    }
    
    std::cout << "Samples: " << result.audio_samples.size() << "\n";
    std::cout << "Sample rate: " << result.sample_rate << "\n";
    std::cout << "Duration: " << result.GetDuration() << "s\n";
    
    // Print first 20 samples
    std::cout << "\nFirst 20 samples:\n";
    for (size_t i = 0; i < std::min(size_t(20), result.audio_samples.size()); ++i) {
        std::cout << "  [" << i << "] = " << result.audio_samples[i] << "\n";
    }
    
    // Write to WAV file
    std::string wav_file = "test_output.wav";
    WriteWAV(wav_file, result.audio_samples, result.sample_rate);
    std::cout << "\nWrote audio to: " << wav_file << "\n";
    std::cout << "You can play this file to hear the output.\n";
    
    return 0;
}
