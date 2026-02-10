#pragma once

#include "asr/asr_engine.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <memory>
#include <vector>
#include <mutex>
#include <atomic>
#include <thread>
#include <queue>
#include <condition_variable>

namespace jester {

class ASRManager {
public:
    ASRManager(ConfigManager& config, EventBus& event_bus);
    ~ASRManager();
    
    // Prevent copying
    ASRManager(const ASRManager&) = delete;
    ASRManager& operator=(const ASRManager&) = delete;
    
    // Initialization
    bool Initialize();
    void Shutdown();
    
    // Audio processing
    void ProcessAudio(const float* samples, size_t sample_count);
    
    // Activation control (PTT or continuous)
    void Activate();
    void Deactivate();
    
    bool IsActive() const { return is_active_; }
    bool IsProcessing() const { return is_processing_; }
    
    // Engine management
    void SetEngine(std::unique_ptr<IASREngine> engine);
    IASREngine* GetEngine() const { return engine_.get(); }
    
    // Configuration
    void SetMinConfidence(float confidence);
    float GetMinConfidence() const { return min_confidence_; }
    
private:
    void ProcessingWorker();
    void OnASRComplete(const ASRResult& result);
    void ClearAudioBuffer();
    
    ConfigManager& config_;
    EventBus& event_bus_;
    
    std::unique_ptr<IASREngine> engine_;
    
    // Audio buffering
    std::vector<float> audio_buffer_;
    std::mutex buffer_mutex_;
    size_t max_buffer_size_;
    
    // State
    std::atomic<bool> is_active_;
    std::atomic<bool> is_processing_;
    std::atomic<bool> running_;
    
    // Confidence threshold
    std::atomic<float> min_confidence_;
    
    // Threading
    std::unique_ptr<std::thread> processing_thread_;
    std::queue<std::vector<float>> processing_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
};

} // namespace jester
