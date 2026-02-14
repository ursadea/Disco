#include "tts/tts_manager.h"
#include "tts/mock_tts_engine.h"
#ifdef JESTER_HAS_ONNX
#include "tts/piper_tts_engine.h"
#endif
#ifdef JESTER_HAS_AUDIO
#include "audio/audio_manager.h"
#endif
#include <iostream>

namespace jester {

TTSManager::TTSManager(ConfigManager& config, EventBus& event_bus)
    : config_(config)
    , event_bus_(event_bus)
    , audio_manager_(nullptr)
    , running_(false)
    , is_speaking_(false)
    , is_paused_(false) {
}

TTSManager::~TTSManager() {
    Shutdown();
}

bool TTSManager::Initialize() {
    std::cout << "[TTSManager] Initializing TTS subsystem...\n";

    // Get configuration
    std::string engine_type = config_.Get<std::string>("tts.engine", "mock");
    std::string default_voice = config_.Get<std::string>("tts.default_voice", "default");

    std::cout << "[TTSManager] Engine type: " << engine_type << "\n";

    // Create engine
    if (engine_type == "mock") {
        std::cout << "[TTSManager] Using Mock TTS engine\n";
        engine_ = std::make_unique<MockTTSEngine>();
    }
#ifdef JESTER_HAS_ONNX
    else if (engine_type == "piper") {
        std::cout << "[TTSManager] Using Piper TTS engine (ONNX Runtime)\n";

        auto piper = std::make_unique<PiperTTSEngine>();
        std::string model_dir = config_.Get<std::string>("tts.model_dir", "data/voices/");

        // Initialize Piper engine
        if (!piper->Initialize(model_dir)) {
            std::cerr << "[TTSManager] Failed to initialize Piper TTS engine\n";
            std::cerr << "[TTSManager] Falling back to Mock TTS engine\n";
            engine_ = std::make_unique<MockTTSEngine>();
        } else {
            // Load default voice model
            std::string voice_name = config_.Get<std::string>("tts.voice", "en_US-joe-medium");
            std::string voice_path = model_dir + voice_name + ".onnx";

            std::cout << "[TTSManager] Loading voice: " << voice_name << "\n";
            std::cout << "[TTSManager] Voice path: " << voice_path << "\n";

            if (!piper->LoadVoice(voice_name, voice_path)) {
                std::cerr << "[TTSManager] Failed to load voice model\n";
                std::cerr << "[TTSManager] Falling back to Mock TTS engine\n";
                engine_ = std::make_unique<MockTTSEngine>();
            } else {
                piper->SetDefaultVoice(voice_name);
                engine_ = std::move(piper);
                std::cout << "[TTSManager] Piper TTS engine initialized successfully\n";
            }
        }
    }
#endif
    else {
        std::cerr << "[TTSManager] Unknown engine type: " << engine_type << "\n";
#ifdef JESTER_HAS_ONNX
        std::cerr << "[TTSManager] Available engines: mock, piper\n";
#else
        std::cerr << "[TTSManager] Available engines: mock (Piper requires ONNX Runtime)\n";
#endif
        return false;
    }

    // Initialize engine
    if (!engine_->Initialize("")) {
        std::cerr << "[TTSManager] Failed to initialize TTS engine\n";
        return false;
    }

    std::cout << "[TTSManager] Engine: " << engine_->GetEngineName() << "\n";

    // Set default voice
    if (!default_voice.empty()) {
        engine_->SetDefaultVoice(default_voice);
    }

    // Load crew voice mappings (all use the same voice for now)
    std::string crew_voice = default_voice.empty() ? "en_US-joe-medium" : default_voice;
    crew_voices_["jester"] = crew_voice;
    crew_voices_["pilot"] = crew_voice;
    crew_voices_["rio"] = crew_voice;
    crew_voices_["wso"] = crew_voice;

    std::cout << "[TTSManager] Crew voices configured\n";

    // Preload common phrases
    std::vector<std::string> common_phrases = {
        "Roger", "Check", "Wilco", "Negative", "Affirmative",
        "Say again", "Copy that", "Ready", "Standing by"
    };

    for (const auto& phrase : common_phrases) {
        TTSRequest req;
        req.text = phrase;
        req.voice_id = crew_voice;  // Use the crew voice
        TTSResult result = engine_->Synthesize(req);

        if (result.IsValid()) {
            std::lock_guard<std::mutex> lock(cache_mutex_);
            phrase_cache_[phrase] = result.audio_samples;
        }
    }
    
    std::cout << "[TTSManager] Preloaded " << common_phrases.size() 
              << " common phrases\n";
    
    // Start worker thread
    running_ = true;
    worker_thread_ = std::make_unique<std::thread>([this]() {
        ProcessQueue();
    });
    
    std::cout << "[TTSManager] TTS subsystem initialized successfully\n";
    return true;
}

void TTSManager::Shutdown() {
    if (!running_) {
        return;
    }
    
    std::cout << "[TTSManager] Shutting down TTS subsystem...\n";
    
    // Stop processing
    running_ = false;
    queue_cv_.notify_all();
    
    if (worker_thread_ && worker_thread_->joinable()) {
        worker_thread_->join();
    }
    
    // Shutdown engine
    if (engine_) {
        engine_->Shutdown();
        engine_.reset();
    }
    
    std::cout << "[TTSManager] TTS subsystem shutdown complete\n";
}

void TTSManager::SetAudioManager(AudioManager* audio_manager) {
    audio_manager_ = audio_manager;
}

void TTSManager::Speak(const std::string& text, const std::string& voice_id) {
    TTSRequest request;
    request.text = text;
    request.voice_id = voice_id;
    request.priority = 5;  // Normal priority
    
    SpeakWithPriority(request);
}

void TTSManager::SpeakWithPriority(const TTSRequest& request) {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        request_queue_.push(request);
    }
    queue_cv_.notify_one();
    
    std::cout << "[TTSManager] TTS request queued: \"" << request.text 
              << "\" (priority: " << request.priority << ")\n";
}

void TTSManager::Stop() {
    std::cout << "[TTSManager] Stopping TTS...\n";

    // Clear queue
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        while (!request_queue_.empty()) {
            request_queue_.pop();
        }
    }

    // Stop audio playback
#ifdef JESTER_HAS_AUDIO
    if (audio_manager_) {
        audio_manager_->StopPlayback();
    }
#endif

    is_speaking_ = false;
    is_paused_ = false;
}

void TTSManager::Pause() {
    std::cout << "[TTSManager] Pausing TTS\n";
    is_paused_ = true;
    
    // Note: Actual pause of audio playback would need AudioManager support
}

void TTSManager::Resume() {
    std::cout << "[TTSManager] Resuming TTS\n";
    is_paused_ = false;
}

bool TTSManager::LoadVoice(const std::string& voice_id, const std::string& voice_path) {
    return engine_->LoadVoice(voice_id, voice_path);
}

void TTSManager::SetDefaultVoice(const std::string& voice_id) {
    engine_->SetDefaultVoice(voice_id);
}

std::vector<std::string> TTSManager::GetAvailableVoices() const {
    return engine_->GetAvailableVoices();
}

void TTSManager::SetCrewVoice(const std::string& crew_role, const std::string& voice_id) {
    crew_voices_[crew_role] = voice_id;
    std::cout << "[TTSManager] Crew voice set: " << crew_role 
              << " -> " << voice_id << "\n";
}

std::string TTSManager::GetCrewVoice(const std::string& crew_role) const {
    auto it = crew_voices_.find(crew_role);
    if (it != crew_voices_.end()) {
        return it->second;
    }
    return "";  // Use default
}

int TTSManager::GetQueueSize() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(queue_mutex_));
    return static_cast<int>(request_queue_.size());
}

void TTSManager::ProcessQueue() {
    std::cout << "[TTSManager] Processing thread started\n";
    
    while (running_) {
        TTSRequest request;
        
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            
            // Wait for request or shutdown
            queue_cv_.wait(lock, [this] {
                return !request_queue_.empty() || !running_;
            });
            
            if (!running_ && request_queue_.empty()) {
                break;
            }
            
            if (request_queue_.empty()) {
                continue;
            }
            
            // Get highest priority request
            request = request_queue_.top();
            request_queue_.pop();
        }
        
        // Check if paused
        while (is_paused_ && running_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        if (!running_) break;
        
        // Publish TTS started event
        Event evt_start;
        evt_start.type = EventType::TTS_STARTED;
        evt_start.data = std::make_any<std::string>(request.text);
        event_bus_.Publish(evt_start);
        
        is_speaking_ = true;
        
        // Check cache first
        std::vector<float> audio_samples;
        bool from_cache = false;
        
        {
            std::lock_guard<std::mutex> lock(cache_mutex_);
            auto it = phrase_cache_.find(request.text);
            if (it != phrase_cache_.end()) {
                audio_samples = it->second;
                from_cache = true;
            }
        }
        
        // Synthesize if not cached
        TTSResult result;
        if (from_cache) {
            std::cout << "[TTSManager] Using cached phrase: \"" 
                      << request.text << "\"\n";
            result.audio_samples = audio_samples;
            result.sample_rate = 22050;
            result.generation_time = std::chrono::milliseconds(0);
        }
        else {
            result = engine_->Synthesize(request);
        }
        
        if (result.IsValid()) {
            // Play audio through audio manager
#ifdef JESTER_HAS_AUDIO
            if (audio_manager_) {
                audio_manager_->PlayAudio(result.audio_samples);

                // Wait for playback to finish
                while (audio_manager_->IsPlaying() && running_ && !is_paused_) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
            }
            else
#endif
            {
                // No audio manager - just simulate duration
                int duration_ms = static_cast<int>(result.GetDuration() * 1000);
                std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
            }
        }
        
        is_speaking_ = false;
        
        // Publish TTS complete event
        Event evt_complete;
        evt_complete.type = EventType::TTS_COMPLETE;
        event_bus_.Publish(evt_complete);
    }
    
    std::cout << "[TTSManager] Processing thread stopped\n";
}

} // namespace jester
