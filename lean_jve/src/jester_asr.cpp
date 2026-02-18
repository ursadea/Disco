#include "lean_jve/jester_asr.h"
#include "sherpa-onnx/c-api/c-api.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <cstring>
#include <chrono>

namespace LeanJVE {

// ============================================================================
JesterASR::JesterASR()  = default;
JesterASR::~JesterASR() { Shutdown(); }

// ============================================================================
bool JesterASR::Initialize(const JesterAsrConfig& cfg,
                           AsrResultCallback       callback)
{
    if (initialized_) {
        std::cerr << "[JesterASR] Already initialized.\n";
        return false;
    }

    callback_   = std::move(callback);
    sampleRate_ = cfg.sampleRate;
    windowSize_ = cfg.vadWindowSize;

    // ── 1. Silero VAD ────────────────────────────────────────────────────
    std::cout << "[JesterASR] Loading Silero VAD: " << cfg.vadModelPath << "\n";

    SherpaOnnxSileroVadModelConfig sileroConfig{};
    sileroConfig.model               = cfg.vadModelPath.c_str();
    sileroConfig.threshold           = cfg.vadThreshold;
    sileroConfig.min_silence_duration = cfg.vadMinSilenceDuration;
    sileroConfig.min_speech_duration  = cfg.vadMinSpeechDuration;
    sileroConfig.max_speech_duration  = cfg.vadMaxSpeechDuration;
    sileroConfig.window_size          = cfg.vadWindowSize;

    SherpaOnnxVadModelConfig vadModelConfig{};
    vadModelConfig.silero_vad  = sileroConfig;
    vadModelConfig.sample_rate = cfg.sampleRate;
    vadModelConfig.num_threads = 1;        // VAD is always single-threaded
    vadModelConfig.provider    = "cpu";
    vadModelConfig.debug       = 0;

    // Buffer 30 seconds of audio (VAD internal ring buffer)
    float bufferSeconds = 30.0f;
    vad_ = const_cast<SherpaOnnxVoiceActivityDetector*>(
        SherpaOnnxCreateVoiceActivityDetector(&vadModelConfig, bufferSeconds));
    if (!vad_) {
        std::cerr << "[JesterASR] Failed to create VAD.\n";
        std::cerr << "  Check: " << cfg.vadModelPath << " exists.\n";
        return false;
    }
    std::cout << "[JesterASR] VAD ready.\n";

    // ── 2. Zipformer Offline Recogniser ──────────────────────────────────
    std::cout << "[JesterASR] Loading Zipformer:\n";
    std::cout << "  encoder: " << cfg.encoderPath << "\n";
    std::cout << "  decoder: " << cfg.decoderPath << "\n";
    std::cout << "  joiner:  " << cfg.joinerPath  << "\n";
    std::cout << "  tokens:  " << cfg.tokensPath  << "\n";

    SherpaOnnxOfflineTransducerModelConfig transducer{};
    transducer.encoder = cfg.encoderPath.c_str();
    transducer.decoder = cfg.decoderPath.c_str();
    transducer.joiner  = cfg.joinerPath.c_str();

    SherpaOnnxOfflineModelConfig modelConfig{};
    modelConfig.transducer   = transducer;
    modelConfig.tokens       = cfg.tokensPath.c_str();
    modelConfig.num_threads  = cfg.numThreads;
    modelConfig.debug        = 0;
    modelConfig.provider     = "cpu";
    // model_type left empty — Sherpa auto-detects from ONNX metadata

    SherpaOnnxOfflineRecognizerConfig recConfig{};
    recConfig.model_config      = modelConfig;
    recConfig.decoding_method   = cfg.decodingMethod.c_str();

    // Feature extractor defaults (correct for all Zipformer models)
    recConfig.feat_config.sample_rate  = cfg.sampleRate;
    recConfig.feat_config.feature_dim  = 80;

    recognizer_ = const_cast<SherpaOnnxOfflineRecognizer*>(
        SherpaOnnxCreateOfflineRecognizer(&recConfig));
    if (!recognizer_) {
        std::cerr << "[JesterASR] Failed to create recognizer.\n";
        SherpaOnnxDestroyVoiceActivityDetector(vad_);
        vad_ = nullptr;
        return false;
    }
    std::cout << "[JesterASR] Zipformer ready.\n";

    // ── 3. Start decode worker thread ────────────────────────────────────
    workerRunning_ = true;
    workerThread_  = std::thread(&JesterASR::WorkerLoop, this);

    initialized_ = true;
    std::cout << "[JesterASR] Listening. Speak a command.\n";
    return true;
}

// ============================================================================
void JesterASR::FeedAudio(const float* samples, int n)
{
    if (!initialized_) return;

    // The Sherpa VAD API expects audio fed in window_size chunks.
    // We handle any chunk size here by slicing.
    int offset = 0;
    while (offset < n) {
        int remaining  = n - offset;
        int chunkSize  = std::min(remaining, windowSize_);

        // Feed to VAD
        SherpaOnnxVoiceActivityDetectorAcceptWaveform(
            vad_, samples + offset, chunkSize);

        // Process all VAD results
        while (!SherpaOnnxVoiceActivityDetectorEmpty(vad_)) {
            // Pop the next detected speech segment
            const SherpaOnnxSpeechSegment* seg =
                SherpaOnnxVoiceActivityDetectorFront(vad_);

            if (seg && seg->n > 0) {
                // Enqueue for Zipformer decode
                std::vector<float> utterance(seg->samples,
                                             seg->samples + seg->n);
                {
                    std::lock_guard<std::mutex> lock(queueMutex_);
                    decodeQueue_.push(std::move(utterance));
                }
                queueCv_.notify_one();
            }

            SherpaOnnxDestroySpeechSegment(seg);
            SherpaOnnxVoiceActivityDetectorPop(vad_);
        }

        offset += chunkSize;
    }
}

// ============================================================================
void JesterASR::FlushUtterance()
{
    if (!initialized_) return;
    SherpaOnnxVoiceActivityDetectorFlush(vad_);

    // Drain any segments produced by flush
    while (!SherpaOnnxVoiceActivityDetectorEmpty(vad_)) {
        const SherpaOnnxSpeechSegment* seg =
            SherpaOnnxVoiceActivityDetectorFront(vad_);

        if (seg && seg->n > 0) {
            std::vector<float> utterance(seg->samples, seg->samples + seg->n);
            {
                std::lock_guard<std::mutex> lock(queueMutex_);
                decodeQueue_.push(std::move(utterance));
            }
            queueCv_.notify_one();
        }

        SherpaOnnxDestroySpeechSegment(seg);
        SherpaOnnxVoiceActivityDetectorPop(vad_);
    }
}

// ============================================================================
void JesterASR::Shutdown()
{
    if (!initialized_) return;

    // Signal worker to stop
    workerRunning_ = false;
    queueCv_.notify_all();

    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    if (recognizer_) {
        SherpaOnnxDestroyOfflineRecognizer(recognizer_);
        recognizer_ = nullptr;
    }
    if (vad_) {
        SherpaOnnxDestroyVoiceActivityDetector(vad_);
        vad_ = nullptr;
    }

    initialized_ = false;
    std::cout << "[JesterASR] Shutdown complete.\n";
}

// ============================================================================
void JesterASR::WorkerLoop()
{
    std::cout << "[JesterASR] Decode worker started.\n";

    while (workerRunning_) {
        std::vector<float> utterance;

        // Wait for work
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            queueCv_.wait(lock, [this] {
                return !decodeQueue_.empty() || !workerRunning_;
            });

            if (!workerRunning_ && decodeQueue_.empty()) break;
            if (decodeQueue_.empty()) continue;

            utterance = std::move(decodeQueue_.front());
            decodeQueue_.pop();
        }

        // Decode
        std::string text = DecodeUtterance(utterance);

        if (!text.empty() && callback_) {
            callback_(text);
        }
    }

    std::cout << "[JesterASR] Decode worker stopped.\n";
}

// ============================================================================
std::string JesterASR::DecodeUtterance(const std::vector<float>& samples)
{
    auto t0 = std::chrono::steady_clock::now();

    // Create a stream, feed samples, decode
    SherpaOnnxOfflineStream* stream = const_cast<SherpaOnnxOfflineStream*>(
        SherpaOnnxCreateOfflineStream(recognizer_));

    if (!stream) {
        std::cerr << "[JesterASR] Failed to create offline stream.\n";
        return "";
    }

    SherpaOnnxAcceptWaveformOffline(
        stream,
        sampleRate_,
        samples.data(),
        static_cast<int>(samples.size())
    );

    SherpaOnnxDecodeOfflineStream(recognizer_, stream);

    const SherpaOnnxOfflineRecognizerResult* result =
        SherpaOnnxGetOfflineStreamResult(stream);

    std::string text;
    if (result && result->text) {
        text = NormaliseText(result->text);
    }

    SherpaOnnxDestroyOfflineRecognizerResult(result);
    SherpaOnnxDestroyOfflineStream(stream);

    auto t1  = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    double dur = static_cast<double>(samples.size()) / sampleRate_;

    std::cout << "[JesterASR] \"" << text << "\""
              << "  (" << dur << "s audio -> " << ms << " ms decode)\n";

    return text;
}

// ============================================================================
std::string JesterASR::NormaliseText(const char* raw)
{
    if (!raw) return "";

    std::string s(raw);

    // Lowercase
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c){ return std::tolower(c); });

    // Trim leading/trailing whitespace
    auto start = s.find_first_not_of(" \t\n\r");
    if (start == std::string::npos) return "";
    auto end = s.find_last_not_of(" \t\n\r");
    return s.substr(start, end - start + 1);
}

} // namespace LeanJVE