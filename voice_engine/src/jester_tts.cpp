#include "lean_jve/jester_tts.h"

// Pull in the real Sherpa C API header here only
#include "sherpa-onnx/c-api/c-api.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>

namespace fs = std::filesystem;

namespace LeanJVE {

// ============================================================================
JesterTTS::JesterTTS()  = default;
JesterTTS::~JesterTTS() {
    if (tts_) {
        SherpaOnnxDestroyOfflineTts(tts_);
        tts_ = nullptr;
    }
}

// ============================================================================
bool JesterTTS::Initialize(const std::string& modelDir,
                           int   speakerId,
                           float speedScale)
{
    if (tts_) {
        std::cerr << "[JesterTTS] Already initialized\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Locate the three required files inside modelDir
    // ------------------------------------------------------------------
    std::string onnxFile   = FindOnnxFile(modelDir);
    std::string tokensFile = modelDir + "/tokens.txt";
    std::string dataDir    = modelDir + "/espeak-ng-data";

    // Validate
    auto check = [](const std::string& path, const std::string& label) -> bool {
        if (!fs::exists(path)) {
            std::cerr << "[JesterTTS] Missing " << label << ": " << path << "\n";
            return false;
        }
        return true;
    };

    if (!check(onnxFile,   "ONNX model")) return false;
    if (!check(tokensFile, "tokens.txt")) return false;
    if (!check(dataDir,    "espeak-ng-data")) return false;

    std::cout << "[JesterTTS] Loading model...\n";
    std::cout << "  ONNX:    " << onnxFile   << "\n";
    std::cout << "  Tokens:  " << tokensFile << "\n";
    std::cout << "  ESpeakDir: " << dataDir  << "\n";

    // ------------------------------------------------------------------
    // Fill in the configuration structs
    // (All fields NOT set here default to zero/null, which is correct.)
    // ------------------------------------------------------------------
    SherpaOnnxOfflineTtsVitsModelConfig vits{};
    vits.model    = onnxFile.c_str();
    vits.lexicon  = "";            // not needed for piper models
    vits.tokens   = tokensFile.c_str();
    vits.data_dir = dataDir.c_str();

    // Recommended values from Sherpa docs for Piper models:
    vits.noise_scale   = 0.667f;
    vits.noise_scale_w = 0.800f;
    vits.length_scale  = 1.0f / speedScale;   // length_scale > 1 = slower

    SherpaOnnxOfflineTtsModelConfig modelConfig{};
    modelConfig.vits        = vits;
    modelConfig.num_threads = 1;
    modelConfig.debug       = 0;   // set to 1 for verbose Sherpa output
    modelConfig.provider    = "cpu";

    SherpaOnnxOfflineTtsConfig config{};
    config.model            = modelConfig;
    config.rule_fsts        = "";  // no FST post-processing needed
    config.max_num_sentences = 1;

    // ------------------------------------------------------------------
    // Create the TTS object
    // ------------------------------------------------------------------
    tts_ = const_cast<SherpaOnnxOfflineTts*>(SherpaOnnxCreateOfflineTts(&config));

    if (!tts_) {
        std::cerr << "[JesterTTS] SherpaOnnxCreateOfflineTts() returned null\n";
        std::cerr << "  Check paths above are correct.\n";
        return false;
    }

    sampleRate_ = SherpaOnnxOfflineTtsSampleRate(tts_);
    speakerId_  = speakerId;
    speedScale_ = speedScale;

    std::cout << "[JesterTTS] Ready — sample rate: " << sampleRate_ << " Hz\n";
    return true;
}

// ============================================================================
JesterTTS::AudioResult JesterTTS::Synthesize(const std::string& text)
{
    AudioResult result;

    if (!tts_) {
        std::cerr << "[JesterTTS] Not initialized\n";
        return result;
    }

    if (text.empty()) {
        std::cerr << "[JesterTTS] Empty text\n";
        return result;
    }

    // SherpaOnnxOfflineTtsGenerate does everything:
    //   text → espeak phonemization → VITS inference → float32 audio
    const SherpaOnnxGeneratedAudio* audio =
        SherpaOnnxOfflineTtsGenerate(tts_, text.c_str(), speakerId_, speedScale_);

    if (!audio || audio->n == 0) {
        std::cerr << "[JesterTTS] Synthesis failed for: \"" << text << "\"\n";
        SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
        return result;
    }

    // Copy samples out before we free the Sherpa buffer
    result.samples.assign(audio->samples, audio->samples + audio->n);
    result.sampleRate = audio->sample_rate;
    result.ok         = true;

    float duration = static_cast<float>(audio->n) / audio->sample_rate;
    std::cout << "[JesterTTS] \"" << text << "\" → "
              << audio->n << " samples / " << duration << "s\n";

    SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    return result;
}

// ============================================================================
bool JesterTTS::SynthesizeToFile(const std::string& text,
                                 const std::string& wavPath)
{
    auto result = Synthesize(text);
    if (!result.ok) return false;

    return WriteWAV(wavPath, result.samples.data(),
                    static_cast<int>(result.samples.size()),
                    result.sampleRate);
}

// ============================================================================
std::string JesterTTS::FindOnnxFile(const std::string& dir)
{
    for (auto& entry : fs::directory_iterator(dir)) {
        if (entry.path().extension() == ".onnx") {
            return entry.path().string();
        }
    }
    return "";
}

// ============================================================================
bool JesterTTS::WriteWAV(const std::string& path,
                         const float*       samples,
                         int                n,
                         int                sampleRate)
{
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        std::cerr << "[JesterTTS] Cannot write: " << path << "\n";
        return false;
    }

    // Convert float32 [-1,1] to int16
    std::vector<int16_t> pcm(n);
    for (int i = 0; i < n; ++i) {
        float clamped = std::max(-1.0f, std::min(1.0f, samples[i]));
        pcm[i] = static_cast<int16_t>(clamped * 32767.0f);
    }

    int32_t dataBytes = static_cast<int32_t>(pcm.size() * sizeof(int16_t));
    int32_t fileBytes = 36 + dataBytes;
    int16_t numCh     = 1;
    int16_t bps       = 16;
    int32_t byteRate  = sampleRate * numCh * (bps / 8);
    int16_t blockAlign= numCh * (bps / 8);
    int16_t pcmFmt    = 1;
    int32_t fmtSize   = 16;

    f.write("RIFF", 4);
    f.write(reinterpret_cast<char*>(&fileBytes),  4);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    f.write(reinterpret_cast<char*>(&fmtSize),    4);
    f.write(reinterpret_cast<char*>(&pcmFmt),     2);
    f.write(reinterpret_cast<char*>(&numCh),      2);
    f.write(reinterpret_cast<char*>(&sampleRate), 4);
    f.write(reinterpret_cast<char*>(&byteRate),   4);
    f.write(reinterpret_cast<char*>(&blockAlign), 2);
    f.write(reinterpret_cast<char*>(&bps),        2);
    f.write("data", 4);
    f.write(reinterpret_cast<char*>(&dataBytes),  4);
    f.write(reinterpret_cast<char*>(pcm.data()),  dataBytes);

    return f.good();
}

} // namespace LeanJVE