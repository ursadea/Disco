#include "lean_jve/jester_tts.h"
#include <iostream>
#include <vector>
#include <string>
#include <chrono>

int main() {
    std::cout << "============================================================\n";
    std::cout << "  JesterTTS / Sherpa-ONNX Piper Test\n";
    std::cout << "============================================================\n\n";

    LeanJVE::JesterTTS tts;

    // Path relative to the working directory when you run the test.
    // CMake copies espeak-ng-data next to the exe; the .onnx and tokens.txt
    // are referenced by absolute path here for clarity.
    const std::string modelDir = "../../models/tts/vits-piper-en_US-joe-medium";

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