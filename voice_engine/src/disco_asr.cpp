#include "voice_engine/disco_asr.h"
#include "sherpa-onnx/c-api/c-api.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <cstring>
#include <chrono>

namespace disco {

// ============================================================================
DiscoASR::DiscoASR()  = default;
DiscoASR::~DiscoASR() { Shutdown(); }

// ============================================================================
bool DiscoASR::Initialize(const DiscoAsrConfig& cfg,
                           AsrResultCallback       callback)
{
    if (initialized_) {
        std::cerr << "[DiscoASR] Already initialized.\n";
        return false;
    }

    callback_   = std::move(callback);
    sampleRate_ = cfg.sampleRate;
    windowSize_ = cfg.vadWindowSize;

    // ── 1. Silero VAD ────────────────────────────────────────────────────
    std::cout << "[DiscoASR] Loading Silero VAD: " << cfg.vadModelPath << "\n";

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
        std::cerr << "[DiscoASR] Failed to create VAD.\n";
        std::cerr << "  Check: " << cfg.vadModelPath << " exists.\n";
        return false;
    }
    std::cout << "[DiscoASR] VAD ready.\n";

    // ── 2. Zipformer Offline Recogniser ──────────────────────────────────
    std::cout << "[DiscoASR] Loading Zipformer:\n";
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
    recConfig.max_active_paths  = cfg.maxActivePaths;

    // Feature extractor defaults (correct for all Zipformer models)
    recConfig.feat_config.sample_rate  = cfg.sampleRate;
    recConfig.feat_config.feature_dim  = 80;

    recognizer_ = const_cast<SherpaOnnxOfflineRecognizer*>(
        SherpaOnnxCreateOfflineRecognizer(&recConfig));
    if (!recognizer_) {
        std::cerr << "[DiscoASR] Failed to create recognizer.\n";
        SherpaOnnxDestroyVoiceActivityDetector(vad_);
        vad_ = nullptr;
        return false;
    }
    std::cout << "[DiscoASR] Zipformer ready.\n";

    // ── 3. Start decode worker thread ────────────────────────────────────
    workerRunning_ = true;
    workerThread_  = std::thread(&DiscoASR::WorkerLoop, this);

    initialized_ = true;
    std::cout << "[DiscoASR] Listening. Speak a command.\n";
    return true;
}

// ============================================================================
void DiscoASR::FeedAudio(const float* samples, int n)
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
void DiscoASR::FlushUtterance()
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
void DiscoASR::Shutdown()
{
    if (!initialized_) return;

    std::cout << "[DiscoASR] Shutting down...\n";

    // Signal worker to stop
    workerRunning_ = false;
    queueCv_.notify_all();

    // Wait for worker thread to exit BEFORE destroying ONNX sessions
    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    // Now safe to destroy ONNX sessions - no worker thread active
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        if (recognizer_) {
            SherpaOnnxDestroyOfflineRecognizer(recognizer_);
            recognizer_ = nullptr;
        }
    }

    if (vad_) {
        SherpaOnnxDestroyVoiceActivityDetector(vad_);
        vad_ = nullptr;
    }

    initialized_ = false;
    std::cout << "[DiscoASR] Shutdown complete.\n";
}

// ============================================================================
void DiscoASR::WorkerLoop()
{
    std::cout << "[DiscoASR] Decode worker started.\n";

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

    std::cout << "[DiscoASR] Decode worker stopped.\n";
}

// ============================================================================
std::string DiscoASR::DecodeUtterance(const std::vector<float>& samples)
{
    // Early exit if shutting down
    if (!workerRunning_.load() || !initialized_.load()) {
        return "";
    }

    auto t0 = std::chrono::steady_clock::now();

    // Lock session mutex to prevent concurrent access during decode
    std::lock_guard<std::mutex> lock(sessionMutex_);

    // Double-check after acquiring lock (recognizer may have been destroyed)
    if (!recognizer_) {
        std::cerr << "[DiscoASR] Recognizer destroyed during decode.\n";
        return "";
    }

    // Create a stream, feed samples, decode
    SherpaOnnxOfflineStream* stream = const_cast<SherpaOnnxOfflineStream*>(
        SherpaOnnxCreateOfflineStream(recognizer_));

    if (!stream) {
        std::cerr << "[DiscoASR] Failed to create offline stream.\n";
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

    std::cout << "[DiscoASR] \"" << text << "\""
              << "  (" << dur << "s audio -> " << ms << " ms decode)\n";

    return text;
}

// ============================================================================
std::string DiscoASR::NormaliseText(const char* raw)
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

} // namespace disco