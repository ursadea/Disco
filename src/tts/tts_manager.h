#pragma once

#include "tts/tts_engine.h"
#include "core/config_manager.h"
#include "core/event_bus.h"
#include <memory>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <map>
#include <functional>

namespace jester {

// Forward declare AudioManager to avoid circular dependency
class AudioManager;

class TTSManager {
public:
    TTSManager(ConfigManager& config, EventBus& event_bus);
    ~TTSManager();
    
    // Prevent copying
    TTSManager(const TTSManager&) = delete;
    TTSManager& operator=(const TTSManager&) = delete;
    
    // Initialization
    bool Initialize();
    void Shutdown();
    
    // Set audio manager (for playback)
    void SetAudioManager(AudioManager* audio_manager);
    
    // Speech generation and playback
    void Speak(const std::string& text, const std::string& voice_id = "");
    void SpeakWithPriority(const TTSRequest& request);
    
    void Stop();   // Stop current speech and clear queue
    void Pause();  // Pause current speech
    void Resume(); // Resume paused speech
    
    bool IsSpeaking() const { return is_speaking_; }
    bool IsPaused() const { return is_paused_; }
    
    // Voice management
    bool LoadVoice(const std::string& voice_id, const std::string& voice_path);
    void SetDefaultVoice(const std::string& voice_id);
    std::vector<std::string> GetAvailableVoices() const;
    
    // Crew personality mapping
    void SetCrewVoice(const std::string& crew_role, const std::string& voice_id);
    std::string GetCrewVoice(const std::string& crew_role) const;
    
    // Statistics
    int GetQueueSize() const;
    
private:
    void ProcessQueue();
    void OnSynthesisComplete(const TTSResult& result);
    
    // Priority comparison for queue
    struct RequestCompare {
        bool operator()(const TTSRequest& a, const TTSRequest& b) const {
            return a.priority < b.priority;  // Higher priority first
        }
    };
    
    ConfigManager& config_;
    EventBus& event_bus_;
    AudioManager* audio_manager_;  // Not owned
    
    std::unique_ptr<ITTSEngine> engine_;
    
    // Request queue (priority queue)
    std::priority_queue<TTSRequest, std::vector<TTSRequest>, RequestCompare> request_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    
    // Processing thread
    std::unique_ptr<std::thread> worker_thread_;
    std::atomic<bool> running_;
    std::atomic<bool> is_speaking_;
    std::atomic<bool> is_paused_;
    
    // Crew voice mapping
    std::map<std::string, std::string> crew_voices_;  // "jester" -> "voice_male_1"
    
    // Phrase cache (for common responses)
    std::map<std::string, std::vector<float>> phrase_cache_;
    std::mutex cache_mutex_;
};

} // namespace jester
