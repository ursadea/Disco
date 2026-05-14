#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>

// Forward-declare Sherpa opaque types — keeps c-api.h out of every TU
struct SherpaOnnxVoiceActivityDetector;
struct SherpaOnnxOfflineRecognizer;

namespace disco {

/**
 * @brief Callback signature for ASR results.
 *
 * Called from the worker thread after each utterance is decoded.
 * text  - lowercase trimmed transcript, e.g. "gear down"
 * Keep this callback fast; it blocks the decode worker.
 */
using AsrResultCallback = std::function<void(const std::string& text)>;

/**
 * @brief Configuration for DiscoASR.
 *
 * All paths are relative to the working directory when Initialize() is called,
 * or absolute.
 */
struct DiscoAsrConfig {
    // ── Model paths ──────────────────────────────────────────────────────
    std::string vadModelPath;       // silero_vad.onnx
    std::string encoderPath;        // encoder-epoch-99-avg-1.int8.onnx
    std::string decoderPath;        // decoder-epoch-99-avg-1.int8.onnx
    std::string joinerPath;         // joiner-epoch-99-avg-1.int8.onnx
    std::string tokensPath;         // tokens.txt

    // ── VAD tuning ───────────────────────────────────────────────────────
    float vadThreshold          = 0.5f;   // speech probability threshold
    float vadMinSilenceDuration = 0.15f;  // seconds of silence to commit utterance
    float vadMinSpeechDuration  = 0.10f;  // minimum speech to bother decoding
    float vadMaxSpeechDuration  = 8.0f;   // hard cap (prevents runaway buffering)
    int   vadWindowSize         = 512;    // samples per VAD chunk (must be 512 for v4)

    // ── ASR tuning ───────────────────────────────────────────────────────
    int   numThreads            = 2;
    std::string decodingMethod  = "modified_beam_search";  // or "greedy_search"
    int   maxActivePaths        = 4;   // beam width for modified_beam_search

    // ── Audio ─────────────────────────────────────────────────────────────
    int   sampleRate            = 16000;  // must match model (always 16 kHz)
};

/**
 * @brief VAD + Zipformer offline ASR for Disco.
 *
 * Thread safety:
 *   - Initialize() and Shutdown() must be called from the same thread.
 *   - FeedAudio() is safe to call from the miniaudio capture callback thread.
 *   - The result callback is invoked from an internal worker thread.
 */
class DiscoASR {
public:
    DiscoASR();
    ~DiscoASR();

    DiscoASR(const DiscoASR&)            = delete;
    DiscoASR& operator=(const DiscoASR&) = delete;

    /**
     * @brief Load models and start the decode worker thread.
     * @param config     Paths and tuning parameters.
     * @param callback   Invoked for every recognised utterance.
     */
    bool Initialize(const DiscoAsrConfig& config,
                    AsrResultCallback       callback);

    /**
     * @brief Feed raw 16 kHz float32 audio samples.
     *
     * Call this from your miniaudio data callback.
     * samples must be float32 normalised to [-1, 1].
     * n      is the number of samples (typically 512).
     */
    void FeedAudio(const float* samples, int n);

    /**
     * @brief Flush any buffered speech and decode it immediately.
     *
     * Useful when the user presses a push-to-talk release button.
     */
    void FlushUtterance();

    /**
     * @brief Stop processing and free all resources.
     */
    void Shutdown();

    bool IsInitialized() const { return initialized_.load(); }

private:
    // ── Sherpa handles ─────────────────────────────────────────────────
    SherpaOnnxVoiceActivityDetector* vad_        = nullptr;
    SherpaOnnxOfflineRecognizer*     recognizer_  = nullptr;

    // ── VAD state ──────────────────────────────────────────────────────
    std::vector<float> utteranceBuffer_;   // accumulates speech samples
    bool               inSpeech_   = false;
    int                sampleRate_ = 16000;
    int                windowSize_ = 512;

    // ── Decode worker ─────────────────────────────────────────────────
    std::thread                      workerThread_;
    std::mutex                       queueMutex_;
    std::condition_variable          queueCv_;
    std::queue<std::vector<float>>   decodeQueue_;
    std::atomic<bool>                workerRunning_{false};

    AsrResultCallback                callback_;
    std::atomic<bool>                initialized_{false};

    // ── Thread safety for ONNX sessions ───────────────────────────────
    // Protects recognizer_ from concurrent access during decode and shutdown.
    // ONNX Runtime internal threads are NOT thread-safe for concurrent
    // session destruction.
    std::mutex                       sessionMutex_;

    // Internal
    void WorkerLoop();
    std::string DecodeUtterance(const std::vector<float>& samples);
    std::string NormaliseText(const char* raw);
};

} // namespace disco