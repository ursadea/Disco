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

    // Optional UI event queue — nullptr if UI is not running
    UIEventQueue* ui_queue_{nullptr};
};

} // namespace disco
