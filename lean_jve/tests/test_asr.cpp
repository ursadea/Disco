#include "lean_jve/jester_asr.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>
#include <cstring>

// miniaudio for mic capture
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

// ─── Forward declarations ────────────────────────────────────────────────
static LeanJVE::JesterASR* g_asr = nullptr;

// ─── miniaudio callback ──────────────────────────────────────────────────
void AudioCallback(ma_device* pDevice, void* pOutput, const void* pInput,
                   ma_uint32 frameCount)
{
    (void)pDevice; (void)pOutput;
    if (g_asr && pInput) {
        g_asr->FeedAudio(
            static_cast<const float*>(pInput),
            static_cast<int>(frameCount)
        );
    }
}

// ─── WAV file loader (16-bit PCM mono only) ──────────────────────────────
bool LoadWAV(const std::string& path, std::vector<float>& samples, int& sr)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) { std::cerr << "Cannot open: " << path << "\n"; return false; }

    char  riff[4], wave[4], fmt_[4], data[4];
    int32_t fileSize, fmtSize, byteRate, dataSize;
    int16_t audioFmt, numCh, bps, blockAlign;
    int32_t sampleRate;

    f.read(riff, 4);
    f.read(reinterpret_cast<char*>(&fileSize), 4);
    f.read(wave, 4);
    f.read(fmt_, 4);
    f.read(reinterpret_cast<char*>(&fmtSize), 4);
    f.read(reinterpret_cast<char*>(&audioFmt), 2);
    f.read(reinterpret_cast<char*>(&numCh),    2);
    f.read(reinterpret_cast<char*>(&sampleRate), 4);
    f.read(reinterpret_cast<char*>(&byteRate),   4);
    f.read(reinterpret_cast<char*>(&blockAlign), 2);
    f.read(reinterpret_cast<char*>(&bps),        2);

    // Skip extra fmt bytes and find data chunk
    f.seekg(4 + 4 + 4 + 4 + 4 + fmtSize, std::ios::beg);
    f.read(data, 4);
    f.read(reinterpret_cast<char*>(&dataSize), 4);

    if (audioFmt != 1 || numCh != 1 || bps != 16) {
        std::cerr << "Need 16-bit PCM mono WAV\n";
        return false;
    }

    int n = dataSize / 2;
    std::vector<int16_t> pcm(n);
    f.read(reinterpret_cast<char*>(pcm.data()), dataSize);

    samples.resize(n);
    for (int i = 0; i < n; ++i) {
        samples[i] = static_cast<float>(pcm[i]) / 32768.0f;
    }

    sr = static_cast<int>(sampleRate);
    return true;
}

// ─── Build config from relative paths ────────────────────────────────────
LeanJVE::JesterAsrConfig MakeConfig()
{
    LeanJVE::JesterAsrConfig cfg;

    // When run from build/Release/, the CMake copy commands put models here
    cfg.vadModelPath = "silero_vad.onnx";

    std::string zf = "zipformer/";
    cfg.encoderPath = zf + "encoder-epoch-99-avg-1.int8.onnx";
    cfg.decoderPath = zf + "decoder-epoch-99-avg-1.int8.onnx";
    cfg.joinerPath  = zf + "joiner-epoch-99-avg-1.int8.onnx";
    cfg.tokensPath  = zf + "tokens.txt";

    // Tuned for short voice commands
    cfg.vadThreshold          = 0.5f;
    cfg.vadMinSilenceDuration = 0.15f;  // commit after 150 ms silence
    cfg.vadMinSpeechDuration  = 0.10f;  // ignore < 100 ms blips
    cfg.vadMaxSpeechDuration  = 8.0f;
    cfg.numThreads            = 2;

    return cfg;
}

// ─── Mode A: decode a WAV file ────────────────────────────────────────────
int TestFile(const std::string& wavPath)
{
    std::cout << "=== File Decode Mode: " << wavPath << " ===\n\n";

    std::vector<float> samples;
    int sampleRate;
    if (!LoadWAV(wavPath, samples, sampleRate)) return 1;

    std::cout << "Loaded: " << samples.size() << " samples @ " << sampleRate << " Hz\n";

    std::atomic<bool> gotResult{false};
    std::string       resultText;

    LeanJVE::JesterASR asr;
    auto cfg = MakeConfig();

    bool ok = asr.Initialize(cfg, [&](const std::string& text) {
        resultText = text;
        gotResult  = true;
    });
    if (!ok) return 1;

    // Feed audio
    asr.FeedAudio(samples.data(), static_cast<int>(samples.size()));

    // Flush to trigger decode of any buffered speech
    asr.FlushUtterance();

    // Wait for the worker thread (max 5 seconds)
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!gotResult && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    asr.Shutdown();

    std::cout << "\n────────────────────────────────\n";
    if (gotResult) {
        std::cout << "RESULT: \"" << resultText << "\"\n";
        return 0;
    } else {
        std::cout << "No speech detected in file.\n";
        return 1;
    }
}

// ─── Mode B: live microphone ──────────────────────────────────────────────
int TestMic()
{
    std::cout << "=== Live Microphone Mode ===\n";
    std::cout << "Speak aviation commands. Press ENTER to quit.\n\n";

    LeanJVE::JesterASR asr;
    g_asr = &asr;

    auto cfg = MakeConfig();
    bool ok  = asr.Initialize(cfg, [](const std::string& text) {
        std::cout << "\n>>> RECOGNISED: \"" << text << "\" <<<\n\n";
    });
    if (!ok) return 1;

    // Set up miniaudio capture at 16 kHz mono float32
    ma_device_config dCfg = ma_device_config_init(ma_device_type_capture);
    dCfg.capture.format   = ma_format_f32;
    dCfg.capture.channels = 1;
    dCfg.sampleRate       = 16000;
    dCfg.dataCallback     = AudioCallback;
    dCfg.periodSizeInFrames = 512;   // must match VAD window_size

    ma_device device;
    if (ma_device_init(nullptr, &dCfg, &device) != MA_SUCCESS) {
        std::cerr << "Failed to open microphone.\n";
        return 1;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        std::cerr << "Failed to start microphone.\n";
        ma_device_uninit(&device);
        return 1;
    }

    std::cout << "Microphone running. Speak now...\n";
    std::cin.get();   // wait for ENTER

    ma_device_uninit(&device);
    asr.Shutdown();
    g_asr = nullptr;

    return 0;
}

// ─── Entry point ─────────────────────────────────────────────────────────
int main(int argc, char* argv[])
{
    std::cout << "============================================================\n";
    std::cout << "  JesterASR — Silero VAD + Zipformer Offline Test\n";
    std::cout << "============================================================\n\n";

    if (argc == 2) {
        // Usage: test_asr my_recording.wav
        return TestFile(argv[1]);
    } else {
        // Usage: test_asr
        return TestMic();
    }
}