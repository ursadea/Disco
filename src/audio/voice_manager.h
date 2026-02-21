#pragma once

#include "util/thread_safe_queue.h"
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
    
    // Audio queue for captured samples
    ThreadSafeQueue<float> audio_queue_;
    
    // Worker threads
    std::thread input_thread_;
    std::thread processing_thread_;
    
    // Thread control
    std::atomic<bool> running_{false};
    std::atomic<bool> is_speaking_{false};
    
    // Optional transcript callback
    TranscriptCallback transcript_callback_;
    std::mutex callback_mutex_;
    
    // Microphone device index
    int mic_device_index_{-1};
};

} // namespace disco
