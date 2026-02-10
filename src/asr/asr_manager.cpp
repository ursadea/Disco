#include "asr/asr_manager.h"
#include "asr/mock_asr_engine.h"
#include <iostream>

namespace jester {

ASRManager::ASRManager(ConfigManager& config, EventBus& event_bus)
    : config_(config)
    , event_bus_(event_bus)
    , max_buffer_size_(48000 * 5)  // 5 seconds at 16kHz
    , is_active_(false)
    , is_processing_(false)
    , running_(false)
    , min_confidence_(0.7f) {
}

ASRManager::~ASRManager() {
    Shutdown();
}

bool ASRManager::Initialize() {
    std::cout << "[ASRManager] Initializing ASR subsystem...\n";
    
    // Get configuration
    std::string engine_type = config_.Get<std::string>("asr.engine", "mock");
    std::string model_path = config_.Get<std::string>("asr.model_path", "");
    min_confidence_ = config_.Get<float>("asr.min_confidence", 0.7f);
    
    std::cout << "[ASRManager] Engine type: " << engine_type << "\n";
    std::cout << "[ASRManager] Min confidence: " << min_confidence_ << "\n";
    
    // Create engine
    if (engine_type == "mock" || model_path.empty()) {
        std::cout << "[ASRManager] Using Mock ASR engine\n";
        engine_ = std::make_unique<MockASREngine>();
    }
    // Future: Add Whisper.cpp engine here
    // else if (engine_type == "whisper") {
    //     engine_ = std::make_unique<WhisperEngine>();
    // }
    else {
        std::cerr << "[ASRManager] Unknown engine type: " << engine_type << "\n";
        return false;
    }
    
    // Initialize engine
    if (!engine_->Initialize(model_path)) {
        std::cerr << "[ASRManager] Failed to initialize ASR engine\n";
        return false;
    }
    
    std::cout << "[ASRManager] Engine: " << engine_->GetEngineName() << "\n";
    std::cout << "[ASRManager] Model: " << engine_->GetModelInfo() << "\n";
    
    // Start processing thread
    running_ = true;
    processing_thread_ = std::make_unique<std::thread>([this]() {
        ProcessingWorker();
    });
    
    std::cout << "[ASRManager] ASR subsystem initialized successfully\n";
    return true;
}

void ASRManager::Shutdown() {
    if (!running_) {
        return;
    }
    
    std::cout << "[ASRManager] Shutting down ASR subsystem...\n";
    
    // Stop processing thread
    running_ = false;
    queue_cv_.notify_all();
    
    if (processing_thread_ && processing_thread_->joinable()) {
        processing_thread_->join();
    }
    
    // Shutdown engine
    if (engine_) {
        engine_->Shutdown();
        engine_.reset();
    }
    
    std::cout << "[ASRManager] ASR subsystem shutdown complete\n";
}

void ASRManager::ProcessAudio(const float* samples, size_t sample_count) {
    if (!is_active_ || !running_) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(buffer_mutex_);
    
    // Append samples to buffer
    audio_buffer_.insert(audio_buffer_.end(), samples, samples + sample_count);
    
    // Check if buffer is getting too large
    if (audio_buffer_.size() > max_buffer_size_) {
        std::cerr << "[ASRManager] Audio buffer full ("
                  << audio_buffer_.size() << " samples), truncating\n";
        audio_buffer_.resize(max_buffer_size_);
    }
}

void ASRManager::Activate() {
    std::cout << "[ASRManager] ASR activated\n";
    is_active_ = true;
    ClearAudioBuffer();
}

void ASRManager::Deactivate() {
    std::cout << "[ASRManager] ASR deactivated\n";
    is_active_ = false;
    
    // Get accumulated audio
    std::vector<float> buffer_copy;
    {
        std::lock_guard<std::mutex> lock(buffer_mutex_);
        buffer_copy = audio_buffer_;
        audio_buffer_.clear();
    }
    
    // Only process if we have enough audio
    const size_t MIN_SAMPLES = 8000;  // ~0.5 seconds at 16kHz
    if (buffer_copy.size() < MIN_SAMPLES) {
        std::cout << "[ASRManager] Audio too short (" << buffer_copy.size()
                  << " samples), ignoring\n";
        return;
    }
    
    std::cout << "[ASRManager] Queuing " << buffer_copy.size()
              << " samples for processing\n";
    
    // Queue for processing
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        processing_queue_.push(std::move(buffer_copy));
    }
    queue_cv_.notify_one();
}

void ASRManager::SetEngine(std::unique_ptr<IASREngine> engine) {
    if (is_processing_) {
        std::cerr << "[ASRManager] Cannot change engine while processing\n";
        return;
    }
    
    if (engine_) {
        engine_->Shutdown();
    }
    
    engine_ = std::move(engine);
    std::cout << "[ASRManager] Engine changed to: " << engine_->GetEngineName() << "\n";
}

void ASRManager::SetMinConfidence(float confidence) {
    min_confidence_ = std::clamp(confidence, 0.0f, 1.0f);
    std::cout << "[ASRManager] Min confidence set to: " << min_confidence_ << "\n";
}

void ASRManager::ClearAudioBuffer() {
    std::lock_guard<std::mutex> lock(buffer_mutex_);
    audio_buffer_.clear();
}

void ASRManager::ProcessingWorker() {
    std::cout << "[ASRManager] Processing worker thread started\n";
    
    while (running_) {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        
        // Wait for audio to process
        queue_cv_.wait(lock, [this] {
            return !processing_queue_.empty() || !running_;
        });
        
        if (!running_ && processing_queue_.empty()) {
            break;
        }
        
        if (processing_queue_.empty()) {
            continue;
        }
        
        // Get audio from queue
        std::vector<float> audio = std::move(processing_queue_.front());
        processing_queue_.pop();
        lock.unlock();
        
        // Process
        std::cout << "[ASRManager] Processing " << audio.size() << " samples...\n";
        is_processing_ = true;
        
        ASRResult result = engine_->Recognize(audio.data(), audio.size());
        
        is_processing_ = false;
        
        // Handle result
        OnASRComplete(result);
    }
    
    std::cout << "[ASRManager] Processing worker thread stopped\n";
}

void ASRManager::OnASRComplete(const ASRResult& result) {
    if (!result.IsValid()) {
        std::cerr << "[ASRManager] ASR produced invalid result\n";
        
        // Publish failure event
        Event evt;
        evt.type = EventType::ASR_FAILED;
        event_bus_.Publish(evt);
        return;
    }
    
    // Check confidence
    float min_conf = min_confidence_.load();
    if (result.confidence < min_conf) {
        std::cout << "[ASRManager] Low confidence result: \"" << result.text << "\" "
                  << "(confidence: " << result.confidence << " < " << min_conf << ")\n";
        
        // Publish low confidence event
        Event evt;
        evt.type = EventType::ASR_LOW_CONFIDENCE;
        evt.data = std::make_any<ASRResult>(result);
        event_bus_.Publish(evt);
        return;
    }
    
    // Success!
    std::cout << "[ASRManager] ASR result: \"" << result.text << "\" "
              << "(confidence: " << result.confidence << ", "
              << "time: " << result.processing_time.count() << "ms)\n";
    
    // Publish result event
    Event evt;
    evt.type = EventType::ASR_RESULT;
    evt.data = std::make_any<ASRResult>(result);
    event_bus_.Publish(evt);
}

} // namespace jester
