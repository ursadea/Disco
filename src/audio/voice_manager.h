#pragma once

#include "util/thread_safe_queue.h"
#include "ui/ui_event_queue.h"
#include "core/emotion_level.h"
#include <thread>
#include <atomic>
#include <string>
#include <memory>
#include <functional>
#include <mutex>

namespace disco {

// Forward declarations
class ConversationManager;
class DiscoTTS;
class DiscoASR;

/**
 * @brief Runtime-tunable configuration for VoiceManager.
 *
 * Call Configure() before Initialize() to override defaults.
 * All fields map 1-to-1 to entries in data/config/config.json under the
 * "vad" key, allowing per-environment tuning without recompilation.
 */
struct VoiceConfig {
    float vadThreshold          = 0.5f;   ///< Silero VAD speech probability threshold [0,1]
    float vadMinSilenceDuration = 0.30f;  ///< Seconds of silence needed to commit an utterance
    float vadMinSpeechDuration  = 0.10f;  ///< Minimum speech length before decoding (seconds)
    float vadMaxSpeechDuration  = 8.0f;   ///< Hard cap on utterance length (seconds)

    /// Activation mode: "vad" (commit on silence) or "ptt" (commit on key release).
    /// In PTT mode the VAD still drives Silero buffering; utterances only commit
    /// when the push-to-talk key is released (or SetPttActive(false) is called).
    std::string activationMode  = "vad";

    /// Windows virtual-key code used for push-to-talk.
    /// Default 0x91 = VK_SCROLL (Scroll Lock) — rarely used inside DCS.
    /// Ignored when activationMode != "ptt".
    int pttVirtualKey = 0x91;
};

/**
 * @brief VoiceManager - Central nervous system for voice I/O
 * 
 * Owns the Sherpa-ONNX ASR and TTS engines, manages audio capture/playback threads,
 * and mediates between hardware audio and the ConversationManager.
 * 
 * Architecture:
 *   [Microphone] -> InputThread -> ASR -> ConversationManager -> TTS -> [Speaker]
 * 
 * Thread-safe: All public methods can be called from any thread.
 */
class VoiceManager {
public:
    using TranscriptCallback = std::function<void(const std::string&)>;
    
    explicit VoiceManager(ConversationManager& conversation_manager);
    ~VoiceManager();
    
    // Non-copyable, non-movable
    VoiceManager(const VoiceManager&) = delete;
    VoiceManager& operator=(const VoiceManager&) = delete;
    VoiceManager(VoiceManager&&) = delete;
    VoiceManager& operator=(VoiceManager&&) = delete;
    
    /**
     * @brief Set VAD and audio tuning before Initialize().
     *
     * Optional — defaults in VoiceConfig are production-ready.
     * Must be called before Initialize(); has no effect after initialization.
     */
    void Configure(const VoiceConfig& cfg);

    /**
     * @brief Initialize ASR and TTS engines, start audio threads.
     * 
     * @param asr_model_dir Path to ASR model directory (contains VAD and Zipformer models)
     * @param tts_model_dir Path to TTS model directory (Piper VITS model)
     * @param mic_device_index Microphone device index (-1 = system default)
     * @return true on success
     */
    bool Initialize(const std::string& asr_model_dir,
                    const std::string& tts_model_dir,
                    int mic_device_index = -1);
    
    /**
     * @brief Stop all audio processing and shut down engines.
     */
    void Shutdown();
    
    /**
     * @brief Synthesize and play audio through speakers.
     * Called by ConversationManager when crew responds.
     * Thread-safe, blocks until playback completes.
     */
    void Speak(const std::string& text);
    
    /**
     * @brief Check if TTS is currently playing audio.
     */
    bool IsSpeaking() const { return is_speaking_.load(); }
    
    /**
     * @brief Check if voice manager is running.
     */
    bool IsRunning() const { return running_.load(); }
    
    /**
     * @brief Register callback for ASR transcripts (for UI display).
     * Optional - primarily for debugging/UI feedback.
     */
    void RegisterTranscriptCallback(TranscriptCallback callback);

    /**
     * @brief Register a (text, confidence) callback for the IntentPipeline.
     * When set, this callback fires instead of the old ConversationManager
     * ProcessSpeech() path.  Set before Initialize() if possible; the tiny
     * race window after Initialize() is safe in practice (ASR needs real
     * audio before firing).  Protected by callback_mutex_.
     */
    using SpeechCallback = std::function<void(const std::string&, float)>;
    void SetSpeechCallback(SpeechCallback cb);

    /**
     * @brief Inject the UI event queue so VoiceManager can push transcript
     * and TTS-state events to the UI.  Call this after construction, before
     * Initialize().  The queue must outlive this VoiceManager instance.
     * Thread-safe (pointer is read-only after initialization completes).
     */
    void SetUIEventQueue(UIEventQueue* queue);

    /**
     * @brief Set the emotional register for TTS output.
     * Delegates to DiscoTTS::SetEmotion(); no-op if TTS is not initialized.
     * Thread-safe.
     *
     * CALM   → 0.85× speed  (emergencies, careful callouts)
     * NORMAL → 1.00× speed  (default)
     * URGENT → 1.20× speed  (combat, time-critical)
     */
    void SetEmotion(EmotionLevel level);
    EmotionLevel GetEmotion() const;

    /**
     * @brief Programmatically assert or release the push-to-talk gate.
     *
     * Allows external controllers (joystick middleware, UI button) to trigger PTT
     * without keyboard polling.  When @p active transitions false→false (key release)
     * and PTT mode is enabled, FlushUtterance() is called so the accumulated audio
     * is decoded immediately.  No-op when activationMode != "ptt".
     * Thread-safe.
     */
    void SetPttActive(bool active);

private:
    // Audio capture thread: mic -> queue
    void InputThread();
    
    // ASR processing thread: queue -> ASR -> ConversationManager
    void ProcessingThread();
    
    // Helper: Play audio samples through speakers (blocking)
    void PlayAudioBlocking(const std::vector<float>& samples, int sample_rate);
    
    // Reference to conversation manager (not owned)
    ConversationManager& conversation_manager_;
    
    // Voice engines (owned)
    std::unique_ptr<DiscoTTS> tts_;
    std::unique_ptr<DiscoASR> asr_;
    
    // Audio queue: capture callback pushes whole buffers, ProcessingThread drains them.
    // Using vector<float> batches avoids per-sample mutex contention (16k lock/unlock/s).
    ThreadSafeQueue<std::vector<float>> audio_queue_;
    
    // Worker threads
    std::thread input_thread_;
    std::thread processing_thread_;

    // PTT support — only active when VoiceConfig::activationMode == "ptt"
    // ptt_mode_ is set once in Initialize() before any thread starts; safe to
    // read from the audio callback without an atomic.
    void PttThread();
    bool              ptt_mode_{false};      ///< true when activationMode == "ptt"
    std::atomic<bool> ptt_active_{false};    ///< true while PTT key is held down
    std::thread       ptt_thread_;
    
    // Thread control
    std::atomic<bool> running_{false};
    std::atomic<bool> is_speaking_{false};

    // Prevents concurrent Speak() calls (e.g. two rapid ASR results)
    std::mutex speak_mutex_;

    // Optional transcript callback
    TranscriptCallback transcript_callback_;
    // Optional IntentPipeline speech callback (text + confidence)
    SpeechCallback     speech_callback_;
    std::mutex callback_mutex_;

    // Microphone device index
    int mic_device_index_{-1};

    // VAD / audio config (set via Configure() before Initialize())
    VoiceConfig voice_config_;

    // High-pass filter state for DC offset removal in ProcessingThread.
    // Single-pole IIR:  y[n] = x[n] - x[n-1] + kHpAlpha * y[n-1]
    // Cutoff ≈ 80 Hz at 16 kHz — removes DC bias, preserves all voice content.
    // State is reset whenever TTS ends so a muted gap never causes discontinuity.
    float hp_x_prev_{0.0f};
    float hp_y_prev_{0.0f};
    static constexpr float kHpAlpha = 0.995f;

    // Optional UI event queue — nullptr if UI is not running
    UIEventQueue* ui_queue_{nullptr};
};

} // namespace disco
