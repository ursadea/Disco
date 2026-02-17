#include "lean_jve/piper_tts_engine.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>

// Simple WAV file writer
bool WriteWAV(const std::string& filename,
              const std::vector<float>& audio,
              int sampleRate) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }
    
    // WAV header
    int32_t dataSize = audio.size() * sizeof(int16_t);
    int32_t fileSize = 36 + dataSize;
    int16_t numChannels = 1;
    int16_t bitsPerSample = 16;
    int32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
    int16_t blockAlign = numChannels * (bitsPerSample / 8);
    
    // RIFF header
    file.write("RIFF", 4);
    file.write(reinterpret_cast<char*>(&fileSize), 4);
    file.write("WAVE", 4);
    
    // fmt chunk
    file.write("fmt ", 4);
    int32_t fmtSize = 16;
    int16_t audioFormat = 1; // PCM
    file.write(reinterpret_cast<char*>(&fmtSize), 4);
    file.write(reinterpret_cast<char*>(&audioFormat), 2);
    file.write(reinterpret_cast<char*>(&numChannels), 2);
    file.write(reinterpret_cast<char*>(&sampleRate), 4);
    file.write(reinterpret_cast<char*>(&byteRate), 4);
    file.write(reinterpret_cast<char*>(&blockAlign), 2);
    file.write(reinterpret_cast<char*>(&bitsPerSample), 2);
    
    // data chunk
    file.write("data", 4);
    file.write(reinterpret_cast<char*>(&dataSize), 4);
    
    // Convert float to int16 and write
    for (float sample : audio) {
        // Clamp to [-1.0, 1.0]
        sample = std::max(-1.0f, std::min(1.0f, sample));
        // Convert to int16
        int16_t pcm = static_cast<int16_t>(sample * 32767.0f);
        file.write(reinterpret_cast<char*>(&pcm), 2);
    }
    
    return true;
}

int main() {
    std::cout << "====================================" << std::endl;
    std::cout << "Lean JVE - TTS Test" << std::endl;
    std::cout << "====================================" << std::endl;
    std::cout << std::endl;
    
    // Initialize TTS engine
    std::cout << "Initializing TTS engine..." << std::endl;
    LeanJVE::PiperTTSEngine tts;

    std::string modelPath = "lean_jve/models/tts/en_US-joe-medium.onnx";
    std::string configPath = "lean_jve/models/tts/en_US-joe-medium.onnx.json";

    if (!tts.Initialize(modelPath, configPath)) {
        std::cerr << "Failed to initialize TTS engine" << std::endl;
        std::cerr << "Make sure you ran: python scripts/download_dependencies.py" << std::endl;
        return 1;
    }
    
    std::cout << "✓ TTS engine initialized" << std::endl;
    std::cout << std::endl;
    
    // Test phrases
    std::vector<std::string> testPhrases = {
        "roger gear down",
        "master arm on",
        "flaps full",
        "good afternoon pilot"
    };
    
    for (size_t i = 0; i < testPhrases.size(); ++i) {
        const auto& text = testPhrases[i];
        
        std::cout << "-----------------------------------" << std::endl;
        std::cout << "Test " << (i+1) << ": \"" << text << "\"" << std::endl;
        std::cout << "-----------------------------------" << std::endl;
        
        // Synthesize
        std::vector<float> audio;
        int sampleRate;
        
        if (!tts.Synthesize(text, audio, sampleRate)) {
            std::cerr << "✗ Synthesis failed" << std::endl;
            continue;
        }
        
        std::cout << "✓ Generated " << audio.size() << " samples at " 
                  << sampleRate << " Hz" << std::endl;
        
        // Write WAV file
        std::string filename = "test_output_" + std::to_string(i+1) + ".wav";
        if (WriteWAV(filename, audio, sampleRate)) {
            std::cout << "✓ Written to: " << filename << std::endl;
        } else {
            std::cerr << "✗ Failed to write WAV file" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    std::cout << "====================================" << std::endl;
    std::cout << "TTS test complete!" << std::endl;
    std::cout << "Play the .wav files to verify audio quality" << std::endl;
    std::cout << "====================================" << std::endl;
    
    return 0;
}
