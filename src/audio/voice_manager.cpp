#include "audio/voice_manager.h"
#include "conversation/conversation_manager.h"
#include "audio/audio_output.h"
#include "core/log_manager.h"

// Voice engine
#include "voice_engine/disco_tts.h"
#include "voice_engine/disco_asr.h"

// miniaudio for audio capture (implementation in miniaudio_impl.cpp)
#include "miniaudio.h"

// GetAsyncKeyState for PTT keyboard polling (User32, not pulled in by
// miniaudio which uses WIN32_LEAN_AND_MEAN)
#if defined(_WIN32)
#  include <windows.h>
#endif

#include <iostream>
#include <chrono>
#include <thread>
#include <filesystem>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace disco {

// ============================================================================
// Configuration (call before Initialize)
// ============================================================================

void VoiceManager::Configure(const VoiceConfig& cfg) {
    if (running_.load()) {
        std::cerr << "[VoiceManager] Configure() called after Initialize() — ignored\n";
        return;
    }
    voice_config_ = cfg;
}

// ============================================================================
// Constructor / Destructor
// ============================================================================

VoiceManager::VoiceManager(ConversationManager& conversation_manager)
    : conversation_manager_(conversation_manager)
    , tts_(std::make_unique<DiscoTTS>())
    , asr_(std::make_unique<DiscoASR>())
{
}

VoiceManager::~VoiceManager() {
    Shutdown();
}

// ============================================================================
// Initialization
// ============================================================================

bool VoiceManager::Initialize(const std::string& asr_model_dir,
                               const std::string& tts_model_dir,
                               int mic_device_index)
{
    if (running_.load()) {
        std::cerr << "[VoiceManager] Already initialized\n";
        return false;
    }

    mic_device_index_ = mic_device_index;

    // ── Initialize TTS ───────────────────────────────────────────────────
    std::cout << "[VoiceManager] Initializing TTS...\n";
    if (!tts_->Initialize(tts_model_dir, 0, 1.0f)) {
        std::cerr << "[VoiceManager] TTS initialization failed\n";
        return false;
    }

    // ── Initialize ASR ───────────────────────────────────────────────────
    std::cout << "[VoiceManager] Initializing ASR...\n";
    
    DiscoAsrConfig asr_config;
    
    // Build paths to model files
    asr_config.vadModelPath = (fs::path(asr_model_dir) / "silero_vad.onnx").string();
    
    fs::path zipformer_dir = fs::path(asr_model_dir) / "sherpa-onnx-zipformer-en-2023-04-01";
    asr_config.encoderPath = (zipformer_dir / "encoder-epoch-99-avg-1.int8.onnx").string();
    asr_config.decoderPath = (zipformer_dir / "decoder-epoch-99-avg-1.int8.onnx").string();
    asr_config.joinerPath  = (zipformer_dir / "joiner-epoch-99-avg-1.int8.onnx").string();
    asr_config.tokensPath  = (zipformer_dir / "tokens.txt").string();
    
    // VAD tuning from VoiceConfig (set via Configure() or defaults)
    asr_config.vadThreshold          = voice_config_.vadThreshold;
    asr_config.vadMinSilenceDuration = voice_config_.vadMinSilenceDuration;
    asr_config.vadMinSpeechDuration  = voice_config_.vadMinSpeechDuration;
    asr_config.vadMaxSpeechDuration  = voice_config_.vadMaxSpeechDuration;
    
    // ASR callback: when speech is recognized, send to ConversationManager
    auto asr_callback = [this](const std::string& text) {
        std::cout << "[VoiceManager] ASR: \"" << text << "\"\n";

        // Push transcript and ASR confidence to UI
        if (ui_queue_) {
            ui_queue_->Push(UIEvent::TranscriptUpdate("You", text));
            ui_queue_->Push(UIEvent::ASRConfidence(text, 1.0f));
        }

        // Notify transcript callback if registered (for UI)
        {
            std::lock_guard<std::mutex> lock(callback_mutex_);
            if (transcript_callback_) {
                transcript_callback_(text);
            }
        }

        // Route to intent pipeline or legacy conversation manager.
        // Run synchronously on this thread (ProcessingThread).
        // This is safe because the mic is muted via is_speaking_ during TTS
        // playback, so no new audio arrives while we are processing.
        SpeechCallback cb;
        {
            std::lock_guard<std::mutex> lock(callback_mutex_);
            cb = speech_callback_;
        }
        if (cb) {
            cb(text, 1.0f);
        } else {
            conversation_manager_.ProcessSpeech(text);
        }
    };
    
    if (!asr_->Initialize(asr_config, asr_callback)) {
        std::cerr << "[VoiceManager] ASR initialization failed\n";
        return false;
    }

    // ── Register TTS callback with ConversationManager ──────────────────
    conversation_manager_.RegisterResponseCallback(
        [this](const std::string& response) {
            Speak(response);
        }
    );

    // ── Start audio threads ──────────────────────────────────────────────
    running_.store(true);
    
    input_thread_      = std::thread(&VoiceManager::InputThread, this);
    processing_thread_ = std::thread(&VoiceManager::ProcessingThread, this);

    // ── Start PTT thread if configured ──────────────────────────────────
    ptt_mode_ = (voice_config_.activationMode == "ptt");
    if (ptt_mode_) {
        ptt_thread_ = std::thread(&VoiceManager::PttThread, this);
        std::cout << "[VoiceManager] PTT mode enabled (vk=0x"
                  << std::hex << voice_config_.pttVirtualKey << std::dec << ")\n";
    }

    std::cout << "[VoiceManager] Initialized successfully\n";
    return true;
}

// ============================================================================
// Shutdown
// ============================================================================

void VoiceManager::Shutdown() {
    if (!running_.load()) {
        return;
    }

    std::cout << "[VoiceManager] Shutting down...\n";
    
    running_.store(false);
    
    // Wait for threads to complete
    if (input_thread_.joinable()) {
        input_thread_.join();
    }
    if (processing_thread_.joinable()) {
        processing_thread_.join();
    }
    if (ptt_thread_.joinable()) {
        ptt_thread_.join();
    }
    
    // Shutdown ASR/TTS
    if (asr_) {
        asr_->Shutdown();
    }
    
    std::cout << "[VoiceManager] Shutdown complete\n";
}

// ============================================================================
// Input Thread (Microphone Capture)
// ============================================================================

void VoiceManager::InputThread() {
    std::cout << "[VoiceManager] Input thread started\n";

    ma_device device;
    ma_device_config config = ma_device_config_init(ma_device_type_capture);
    
    config.capture.format   = ma_format_f32;
    config.capture.channels = 1;
    config.sampleRate       = 16000;  // Sherpa ASR requires 16kHz
    
    // Data callback: invoked by miniaudio when audio samples are available.
    // Push the entire buffer as one batch to avoid per-sample mutex contention.
    config.dataCallback = [](ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
        (void)pOutput;  // unused for capture

        auto* self = static_cast<VoiceManager*>(pDevice->pUserData);
        if (!self || !self->running_.load()) {
            return;  // Shutting down - ignore audio
        }

        // CRITICAL: Do NOT push audio while TTS is speaking
        // This prevents the system from hearing its own voice and creating a feedback loop
        if (self->is_speaking_.load()) {
            return;
        }

        // PTT gate: in PTT mode, only capture audio while the key is held down.
        // ptt_mode_ is a plain bool set once before threads start — no atomic needed.
        if (self->ptt_mode_ && !self->ptt_active_.load()) {
            return;
        }

        const float* samples = static_cast<const float*>(pInput);
        // Batch the entire callback buffer into a single queue entry
        std::vector<float> buf(samples, samples + frameCount);
        self->audio_queue_.Push(std::move(buf));
    };
    
    config.pUserData = this;

    // Initialize and start the audio device
    if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) {
        std::cerr << "[VoiceManager] Failed to initialize audio capture device\n";
        return;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        std::cerr << "[VoiceManager] Failed to start audio capture device\n";
        ma_device_uninit(&device);
        return;
    }

    std::cout << "[VoiceManager] Audio capture started (16kHz mono)\n";

    // Keep thread alive while running
    while (running_.load()) {
        std::this_thread::sleep_for(100ms);
    }

    // Clean up
    ma_device_uninit(&device);
    std::cout << "[VoiceManager] Input thread stopped\n";
}

// ============================================================================
// Processing Thread (ASR)
// ============================================================================

void VoiceManager::ProcessingThread() {
    std::cout << "[VoiceManager] Processing thread started\n";

    // Accumulate samples here until we have a meaningful chunk for the VAD.
    // The VAD window is 512 samples; we send multiples of that.
    static constexpr int FEED_SIZE = 1024;  // 64ms at 16kHz (2 x VAD window)
    std::vector<float> accum;
    accum.reserve(FEED_SIZE * 2);

    while (running_.load()) {
        // Drain all queued buffers into the accumulator
        std::vector<float> batch;
        while (audio_queue_.TryPop(batch)) {
            accum.insert(accum.end(), batch.begin(), batch.end());
        }

        if (accum.size() < static_cast<size_t>(FEED_SIZE)) {
            // Not enough data yet — sleep briefly and retry
            std::this_thread::sleep_for(10ms);
            continue;
        }

        // Apply DC-offset / high-pass IIR filter before feeding to ASR.
        // y[n] = x[n] - x[n-1] + kHpAlpha * y[n-1]
        // Removes DC bias and sub-80 Hz rumble without touching voice content.
        for (int i = 0; i < FEED_SIZE; ++i) {
            const float x = accum[i];
            const float y = x - hp_x_prev_ + kHpAlpha * hp_y_prev_;
            hp_x_prev_ = x;
            hp_y_prev_ = y;
            accum[i]   = y;
        }

        // Feed a FEED_SIZE chunk to ASR; keep the remainder in accum
        if (asr_) {
            asr_->FeedAudio(accum.data(), FEED_SIZE);
        }
        accum.erase(accum.begin(), accum.begin() + FEED_SIZE);
    }

    // Flush any remaining audio so the last utterance is decoded
    if (!accum.empty() && asr_) {
        // Apply HP filter to the tail before flushing
        for (auto& s : accum) {
            const float x = s;
            const float y = x - hp_x_prev_ + kHpAlpha * hp_y_prev_;
            hp_x_prev_ = x;
            hp_y_prev_ = y;
            s = y;
        }
        asr_->FeedAudio(accum.data(), static_cast<int>(accum.size()));
    }
    if (asr_) {
        asr_->FlushUtterance();
    }

    std::cout << "[VoiceManager] Processing thread stopped\n";
}

// ============================================================================
// TTS Playback
// ============================================================================

void VoiceManager::Speak(const std::string& text) {
    if (text.empty()) {
        return;
    }

    // Prevent concurrent TTS calls (rapid ASR results, or external callers).
    std::lock_guard<std::mutex> speak_guard(speak_mutex_);

    std::cout << "[VoiceManager] Speaking: \"" << text << "\"\n";

    // Notify UI that TTS is starting and append transcript line
    if (ui_queue_) {
        ui_queue_->Push(UIEvent::TranscriptUpdate("Disco", text));
        ui_queue_->Push(UIEvent::TTSStateUpdate(true));
    }

    // Set speaking flag to mute microphone input
    is_speaking_.store(true);

    // Drain any mic samples that leaked into the queue in the ~5 ms gap
    // between Speak() being called and is_speaking_ becoming visible to the
    // audio callback.  Without this a burst of captured audio could ripple
    // through the pipeline as a spurious intent immediately after TTS ends.
    audio_queue_.Clear();

    // Generate audio
    auto audio_result = tts_->Synthesize(text);
    
    if (!audio_result.ok || audio_result.samples.empty()) {
        std::cerr << "[VoiceManager] TTS synthesis failed\n";
        is_speaking_.store(false);
        if (ui_queue_) ui_queue_->Push(UIEvent::TTSStateUpdate(false));
        return;
    }

    // Play audio (blocking)
    PlayAudioBlocking(audio_result.samples, audio_result.sampleRate);

    // Clear speaking flag to re-enable microphone
    is_speaking_.store(false);

    // Reset HP filter state so the muted-mic discontinuity (gap while TTS was
    // playing) does not inject a spurious transient into the first post-TTS chunk.
    hp_x_prev_ = 0.0f;
    hp_y_prev_ = 0.0f;

    if (ui_queue_) ui_queue_->Push(UIEvent::TTSStateUpdate(false));
}

// ============================================================================
// Audio Playback Helper
// ============================================================================

void VoiceManager::PlayAudioBlocking(const std::vector<float>& samples, int sample_rate) {
    if (samples.empty()) {
        return;
    }

    ma_device playback_device;
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    
    config.playback.format   = ma_format_f32;
    config.playback.channels = 1;
    config.sampleRate        = sample_rate;

    // Shared data for callback
    struct PlaybackData {
        const float* samples;
        size_t total_frames;
        std::atomic<size_t> current_frame{0};
    };

    PlaybackData data;
    data.samples = samples.data();
    data.total_frames = samples.size();

    config.dataCallback = [](ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
        (void)pInput;  // unused for playback
        
        auto* data = static_cast<PlaybackData*>(pDevice->pUserData);
        float* output = static_cast<float*>(pOutput);
        
        size_t start_frame = data->current_frame.load();
        size_t frames_to_copy = std::min<size_t>(frameCount, data->total_frames - start_frame);
        
        if (frames_to_copy > 0) {
            std::memcpy(output, data->samples + start_frame, frames_to_copy * sizeof(float));
            data->current_frame.fetch_add(frames_to_copy);
        }
        
        // Fill remaining with silence
        if (frames_to_copy < frameCount) {
            std::memset(output + frames_to_copy, 0, (frameCount - frames_to_copy) * sizeof(float));
        }
    };

    config.pUserData = &data;

    if (ma_device_init(nullptr, &config, &playback_device) != MA_SUCCESS) {
        std::cerr << "[VoiceManager] Failed to initialize playback device\n";
        return;
    }

    if (ma_device_start(&playback_device) != MA_SUCCESS) {
        std::cerr << "[VoiceManager] Failed to start playback device\n";
        ma_device_uninit(&playback_device);
        return;
    }

    // Wait for playback to complete
    while (data.current_frame.load() < data.total_frames) {
        std::this_thread::sleep_for(10ms);
    }

    // Give a small buffer to ensure all audio is played
    std::this_thread::sleep_for(50ms);

    ma_device_uninit(&playback_device);
}

// ============================================================================
// Transcript Callback Registration
// ============================================================================

void VoiceManager::RegisterTranscriptCallback(TranscriptCallback callback) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    transcript_callback_ = std::move(callback);
}

void VoiceManager::SetSpeechCallback(SpeechCallback cb) {
    std::lock_guard<std::mutex> lock(callback_mutex_);
    speech_callback_ = std::move(cb);
}

void VoiceManager::SetUIEventQueue(UIEventQueue* queue) {
    ui_queue_ = queue;
}

void VoiceManager::SetEmotion(EmotionLevel level) {
    if (tts_) tts_->SetEmotion(level);
}

EmotionLevel VoiceManager::GetEmotion() const {
    if (tts_) return tts_->GetEmotion();
    return EmotionLevel::NORMAL;
}

// ============================================================================
// Push-to-talk
// ============================================================================

void VoiceManager::SetPttActive(bool active) {
    if (!ptt_mode_) return;
    const bool was_active = ptt_active_.exchange(active);
    if (was_active && !active) {
        // Simulated key release — flush accumulated audio immediately
        if (asr_) {
            asr_->FlushUtterance();
        }
    }
}

void VoiceManager::PttThread() {
    std::cout << "[VoiceManager] PTT thread started (vk=0x"
              << std::hex << voice_config_.pttVirtualKey << std::dec << ")\n";

    bool was_down = false;
    while (running_.load()) {
#if defined(_WIN32)
        const bool is_down =
            (GetAsyncKeyState(voice_config_.pttVirtualKey) & 0x8000) != 0;
#else
        const bool is_down = false;
#endif
        if (is_down != was_down) {
            ptt_active_.store(is_down);
            if (!is_down) {
                // Key released — flush the accumulated audio as one utterance
                if (asr_) {
                    asr_->FlushUtterance();
                }
                if (ui_queue_) {
                    ui_queue_->Push(UIEvent::StatusUpdate("PTT released — processing..."));
                }
            } else {
                if (ui_queue_) {
                    ui_queue_->Push(UIEvent::StatusUpdate("PTT active — listening..."));
                }
            }
            was_down = is_down;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    std::cout << "[VoiceManager] PTT thread stopped\n";
}

} // namespace disco
