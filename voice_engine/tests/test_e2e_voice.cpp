/**
 * @file test_e2e_voice.cpp
 * @brief End-to-End Voice Test: ASR + TTS Interactive Loop
 * 
 * This test demonstrates the complete voice pipeline:
 * 1. Listen to microphone (ASR)
 * 2. Recognize speech
 * 3. Generate response
 * 4. Speak response (TTS)
 * 
 * Usage: test_e2e_voice
 * Speak aviation commands and hear Disco respond.
 */

#include "voice_engine/disco_asr.h"
#include "voice_engine/disco_tts.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <atomic>
#include <map>
#include <vector>
#include <string>
#include <algorithm>  // for std::transform
#include <cstring>    // for std::memcpy, std::memset
#include <filesystem>

// Prevent Windows.h min/max macros from interfering with std::min/max
#ifndef NOMINMAX
#define NOMINMAX
#endif

// miniaudio for mic capture and speaker playback
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

// ============================================================================
// Global State (accessed by miniaudio callbacks)
// ============================================================================
static disco::DiscoASR* g_asr = nullptr;
static disco::DiscoTTS* g_tts = nullptr;
static std::atomic<bool> g_is_speaking{false};

namespace fs = std::filesystem;

static std::string ResolveTtsModelDir() {
    const fs::path cwd = fs::current_path();

    // Prefer local copied model layout if present.
    const fs::path local = cwd / "models" / "tts" / "vits-piper-en_US-joe-medium";
    if (fs::exists(local / "en_US-joe-medium.onnx") ||
        fs::exists(local / "model.onnx")) {
        return local.string();
    }

    // Fallback: search upward for repository-relative model directory.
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

    return "../../../voice_engine/models/tts/vits-piper-en_US-joe-medium";
}

// ============================================================================
// Command Response Database
// ============================================================================
struct CommandResponse {
    std::vector<std::string> triggers;
    std::string response;
};

static const std::vector<CommandResponse> g_responses = {
    // Gear
    {{"gear down", "lower the gear", "drop the gear"}, "roger gear down"},
    {{"gear up", "raise the gear", "retract gear"}, "gear coming up"},
    
    // Master Arm
    {{"master arm on", "arm master", "master arm hot"}, "master arm on"},
    {{"master arm off", "master arm safe", "safe the master arm"}, "master arm safe"},
    
    // Flaps
    {{"flaps down", "flaps full", "lower flaps"}, "flaps full"},
    {{"flaps up", "retract flaps", "raise flaps"}, "flaps coming up"},
    {{"flaps half", "flaps auto"}, "flaps half"},
    
    // Hook (Carrier)
    {{"hook down", "lower hook", "drop the hook"}, "hook is down"},
    {{"hook up", "raise hook", "retract hook"}, "hook up"},
    
    // Weapons
    {{"select sidewinders", "arm sidewinders", "sidewinder"}, "sidewinders selected"},
    {{"select sparrow", "arm sparrow", "sparrows"}, "sparrow selected"},
    {{"select phoenix", "arm phoenix"}, "phoenix selected"},
    {{"select maverick", "arm maverick"}, "maverick selected"},
    {{"select bombs", "arm bombs"}, "bombs selected"},
    {{"guns", "cannon", "select gun"}, "gun selected"},
    
    // Radar
    {{"radar standby", "radar off"}, "radar to standby"},
    {{"radar on", "radar active"}, "radar active"},
    {{"pulse doppler", "set pulse doppler"}, "pulse doppler selected"},
    {{"tws", "track while scan"}, "tws mode"},
    
    // Radio/TACAN
    {{"tune tacan", "set tacan"}, "tacan set"},
    
    // Automation Sequences
    {{"rig for landing", "configure for landing", "landing configuration"}, 
     "rigging for landing. flaps full, hook down, master arm safe"},
    {{"configure for bombing", "bomb run", "bombing configuration"}, 
     "configuring for bombing. master arm on, bombs selected"},
    {{"set up for air to air", "air to air", "configure for dogfight"}, 
     "configuring for air to air. master arm on, sidewinders selected, radar active"},
    {{"fence in", "entering combat area"}, "fence in. master arm on, all systems hot"},
    {{"fence out", "leaving combat area"}, "fence out. master arm safe, radar standby"},
    
    // Acknowledgments
    {{"wilco", "roger", "copy", "affirm", "affirmative"}, "roger"},
    {{"negative", "unable", "no"}, "negative"},
    {{"say again", "repeat", "what"}, "say again"},
    
    // Status
    {{"fuel state", "how much fuel", "fuel check"}, "fuel is at seventy percent"},
    {{"altitude", "what's our altitude"}, "angels ten thousand"},
    {{"heading", "what's our heading"}, "heading two seven zero"},
    
    // Training
    {{"how do i land", "landing procedure", "teach me to land"}, 
     "landing checklist. first, reduce speed to two hundred knots"},
    {{"how do i start", "startup procedure", "engine start"}, 
     "engine start checklist. first, battery on"},
};

// ============================================================================
// Response Matcher
// ============================================================================
std::string GetResponse(const std::string& text) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    for (const auto& cmd : g_responses) {
        for (const auto& trigger : cmd.triggers) {
            if (lower.find(trigger) != std::string::npos) {
                return cmd.response;
            }
        }
    }
    
    // Default fallback
    return "say again";
}

// ============================================================================
// Audio Playback Helper
// ============================================================================
void PlayAudio(const std::vector<float>& samples, int sample_rate) {
    if (samples.empty()) return;

    g_is_speaking.store(true);  // Block mic input during playback

    ma_device device;
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format   = ma_format_f32;
    config.playback.channels = 1;
    config.sampleRate        = sample_rate;

    struct PlaybackData {
        const float* samples;
        size_t       frameCount;
        size_t       currentFrame;
    };

    PlaybackData playback_data;
    playback_data.samples      = samples.data();
    playback_data.frameCount   = samples.size();
    playback_data.currentFrame = 0;

    config.dataCallback = [](ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
        (void)pInput;
        auto* data = static_cast<PlaybackData*>(pDevice->pUserData);
        float* output = static_cast<float*>(pOutput);

        size_t frames_to_copy = std::min(
            static_cast<size_t>(frameCount),
            data->frameCount - data->currentFrame
        );

        if (frames_to_copy > 0) {
            std::memcpy(output, data->samples + data->currentFrame, frames_to_copy * sizeof(float));
            data->currentFrame += frames_to_copy;
        }

        // Pad with silence if we've played all samples
        if (frames_to_copy < frameCount) {
            std::memset(output + frames_to_copy, 0, (frameCount - frames_to_copy) * sizeof(float));
        }
    };

    config.pUserData = &playback_data;

    if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) {
        std::cerr << "[Playback] Failed to init device\n";
        g_is_speaking.store(false);
        return;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        std::cerr << "[Playback] Failed to start device\n";
        ma_device_uninit(&device);
        g_is_speaking.store(false);
        return;
    }

    // Wait until all audio is played
    while (playback_data.currentFrame < playback_data.frameCount) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // Allow audio to finish playing completely
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ma_device_uninit(&device);
    g_is_speaking.store(false);
}

// ============================================================================
// Microphone Capture Callback
// ============================================================================
void MicCallback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    (void)pDevice;
    (void)pOutput;

    // Do NOT feed audio while TTS is speaking (prevents feedback loop)
    if (g_is_speaking.load()) {
        return;
    }

    if (g_asr && pInput) {
        g_asr->FeedAudio(
            static_cast<const float*>(pInput),
            static_cast<int>(frameCount)
        );
    }
}

// ============================================================================
// Build ASR Config
// ============================================================================
disco::DiscoAsrConfig MakeAsrConfig() {
    disco::DiscoAsrConfig cfg;

    cfg.vadModelPath = "silero_vad.onnx";

    std::string zf = "zipformer/";
    cfg.encoderPath = zf + "encoder-epoch-99-avg-1.int8.onnx";
    cfg.decoderPath = zf + "decoder-epoch-99-avg-1.int8.onnx";
    cfg.joinerPath  = zf + "joiner-epoch-99-avg-1.int8.onnx";
    cfg.tokensPath  = zf + "tokens.txt";

    // Tuned for short aviation commands
    cfg.vadThreshold          = 0.5f;
    cfg.vadMinSilenceDuration = 0.15f;  // commit after 150 ms silence
    cfg.vadMinSpeechDuration  = 0.10f;  // ignore < 100 ms noise
    cfg.vadMaxSpeechDuration  = 8.0f;   // 8 second max
    cfg.numThreads            = 2;

    return cfg;
}

// ============================================================================
// Main Entry Point
// ============================================================================
int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗\n";
    std::cout << "║       Disco Voice Engine - End-to-End Test                    ║\n";
    std::cout << "║       ASR + TTS Interactive Voice Loop                        ║\n";
    std::cout << "╚════════════════════════════════════════════════════════════════╝\n\n";

    // ========================================================================
    // Initialize TTS
    // ========================================================================
    disco::DiscoTTS tts;
    g_tts = &tts;

    std::string tts_model = ResolveTtsModelDir();
    std::cout << "[1/3] Initializing TTS...\n";
    std::cout << "      Model dir: " << tts_model << "\n";
    if (!tts.Initialize(tts_model, 0, 1.0f)) {
        std::cerr << "FAILED: Could not initialize TTS\n";
        std::cerr << "Check that models exist at: " << tts_model << "\n";
        return 1;
    }
    std::cout << "      ✓ TTS ready\n\n";

    // ========================================================================
    // Initialize ASR
    // ========================================================================
    disco::DiscoASR asr;
    g_asr = &asr;

    std::cout << "[2/3] Initializing ASR...\n";
    
    auto asr_config = MakeAsrConfig();
    
    // ASR callback: when speech is recognized, generate and speak response
    bool asr_ok = asr.Initialize(asr_config, [&tts](const std::string& text) {
        std::cout << "\n┌─────────────────────────────────────────────────────────┐\n";
        std::cout << "│ YOU: " << text << std::string(52 - text.length(), ' ') << "│\n";
        std::cout << "└─────────────────────────────────────────────────────────┘\n";

        // Match command to response
        std::string response = GetResponse(text);

        std::cout << "┌─────────────────────────────────────────────────────────┐\n";
        std::cout << "│ RIO: " << response << std::string(52 - response.length(), ' ') << "│\n";
        std::cout << "└─────────────────────────────────────────────────────────┘\n\n";

        // Synthesize and play response
        auto audio = tts.Synthesize(response);
        if (audio.ok) {
            PlayAudio(audio.samples, audio.sampleRate);
        } else {
            std::cerr << "[TTS] Synthesis failed\n";
        }

        std::cout << ">>> Listening...\n\n";
    });

    if (!asr_ok) {
        std::cerr << "FAILED: Could not initialize ASR\n";
        std::cerr << "Check that models exist in current directory:\n";
        std::cerr << "  - silero_vad.onnx\n";
        std::cerr << "  - zipformer/encoder-epoch-99-avg-1.int8.onnx\n";
        std::cerr << "  - zipformer/decoder-epoch-99-avg-1.int8.onnx\n";
        std::cerr << "  - zipformer/joiner-epoch-99-avg-1.int8.onnx\n";
        std::cerr << "  - zipformer/tokens.txt\n";
        return 1;
    }
    std::cout << "      ✓ ASR ready\n\n";

    // ========================================================================
    // Start Microphone Capture
    // ========================================================================
    std::cout << "[3/3] Starting microphone...\n";

    ma_device mic_device;
    ma_device_config mic_config = ma_device_config_init(ma_device_type_capture);
    mic_config.capture.format   = ma_format_f32;
    mic_config.capture.channels = 1;
    mic_config.sampleRate       = 16000;
    mic_config.dataCallback     = MicCallback;
    mic_config.periodSizeInFrames = 512;

    if (ma_device_init(nullptr, &mic_config, &mic_device) != MA_SUCCESS) {
        std::cerr << "FAILED: Could not open microphone\n";
        return 1;
    }

    if (ma_device_start(&mic_device) != MA_SUCCESS) {
        std::cerr << "FAILED: Could not start microphone\n";
        ma_device_uninit(&mic_device);
        return 1;
    }

    std::cout << "      ✓ Microphone active\n\n";

    // ========================================================================
    // Interactive Voice Loop
    // ========================================================================
    std::cout << "════════════════════════════════════════════════════════════════\n";
    std::cout << "  Voice system ONLINE\n";
    std::cout << "════════════════════════════════════════════════════════════════\n\n";
    std::cout << "Speak aviation commands. Examples:\n";
    std::cout << "  - \"gear down\"\n";
    std::cout << "  - \"master arm on\"\n";
    std::cout << "  - \"select sidewinders\"\n";
    std::cout << "  - \"rig for landing\"\n";
    std::cout << "  - \"configure for bombing\"\n\n";
    std::cout << ">>> Listening...\n\n";
    std::cout << "Press ENTER to quit.\n\n";

    std::cin.get();

    // ========================================================================
    // Cleanup
    // ========================================================================
    std::cout << "\nShutting down...\n";
    ma_device_uninit(&mic_device);
    asr.Shutdown();

    std::cout << "✓ Shutdown complete\n";
    return 0;
}
