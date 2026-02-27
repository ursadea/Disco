#include "voice_engine/disco_tts.h"
#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <filesystem>

namespace fs = std::filesystem;

static std::string ResolveTtsModelDir() {
    const fs::path cwd = fs::current_path();

    // Prefer local copies next to the executable (post-build copy layout).
    const fs::path local = cwd / "models" / "tts" / "vits-piper-en_US-joe-medium";
    if (fs::exists(local / "en_US-joe-medium.onnx") ||
        fs::exists(local / "model.onnx")) {
        return local.string();
    }

    // Fallback: walk upward to locate repo-root voice_engine/models.
    fs::path p = cwd;
    for (int i = 0; i < 8; ++i) {
        const fs::path candidate = p / "voice_engine" / "models" / "tts" / "vits-piper-en_US-joe-medium";
        if (fs::exists(candidate / "en_US-joe-medium.onnx") ||
            fs::exists(candidate / "model.onnx")) {
            return candidate.string();
        }
        if (!p.has_parent_path()) break;
        p = p.parent_path();
    }

    // Last-resort fallback (legacy behavior)
    return "../../../voice_engine/models/tts/vits-piper-en_US-joe-medium";
}

int main() {
    std::cout << "============================================================\n";
    std::cout << "  DiscoTTS / Sherpa-ONNX Piper Test\n";
    std::cout << "============================================================\n\n";

    disco::DiscoTTS tts;

    const std::string modelDir = ResolveTtsModelDir();
    std::cout << "Model dir: " << modelDir << "\n";

    if (!tts.Initialize(modelDir, /*speakerId=*/0, /*speed=*/1.0f)) {
        std::cerr << "\nFailed to initialize TTS. Check paths above.\n";
        return 1;
    }

    std::cout << "\n";

    // Aviation command phrases
    const std::vector<std::string> phrases = {
        "roger, gear down",
        "master arm on",
        "flaps, full",
        "radar to pulse doppler",
        "select sidewinders",
        "wilco",
        "negative",
    };

    int passed = 0;
    for (size_t i = 0; i < phrases.size(); ++i) {
        auto t0 = std::chrono::steady_clock::now();

        std::string outFile = "test_" + std::to_string(i + 1) + ".wav";
        bool ok = tts.SynthesizeToFile(phrases[i], outFile);

        auto t1   = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

        if (ok) {
            std::cout << "  PASS [" << ms << " ms]  \"" << phrases[i]
                      << "\"  →  " << outFile << "\n";
            ++passed;
        } else {
            std::cout << "  FAIL                \"" << phrases[i] << "\"\n";
        }
    }

    std::cout << "\n";
    std::cout << "------------------------------------------------------------\n";
    std::cout << "  Passed: " << passed << "/" << phrases.size() << "\n";
    std::cout << "------------------------------------------------------------\n\n";

    if (passed == static_cast<int>(phrases.size())) {
        std::cout << "SUCCESS. Play the WAV files to verify clear, natural speech.\n\n";
        std::cout << "PowerShell: start test_1.wav\n";
        return 0;
    } else {
        std::cout << "Some tests failed. See output above.\n";
        return 1;
    }
}