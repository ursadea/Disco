#pragma once

#include "sequences/checklist.h"
#include <string>
#include <unordered_map>
#include <functional>
#include <chrono>
#include <mutex>

namespace disco {

/**
 * @brief Manages challenge-response checklist execution
 * 
 * The ChecklistManager runs a state machine that:
 * 1. Plays a challenge via TTS
 * 2. Listens for valid responses
 * 3. Confirms and advances to next item
 * 4. Handles timeouts with progressive prompting
 */
class ChecklistManager {
public:
    using TTSCallback = std::function<void(const std::string&)>;
    using StatusCallback = std::function<void(ChecklistState, int)>;  // state, current_index
    
    ChecklistManager();
    ~ChecklistManager() = default;
    
    /**
     * @brief Load checklists from a directory
     */
    bool LoadChecklists(const std::string& data_dir);
    
    /**
     * @brief Load a single checklist file
     */
    bool LoadChecklist(const std::string& filepath);
    
    /**
     * @brief Start a checklist by ID
     */
    bool StartChecklist(const std::string& checklist_id);
    
    /**
     * @brief Start a checklist by trigger phrase
     */
    bool StartChecklistByPhrase(const std::string& trigger_phrase);
    
    /**
     * @brief Process ASR result (check if it matches expected response)
     * @return true if response was valid and checklist advanced
     */
    bool ProcessResponse(const std::string& response);
    
    /**
     * @brief Abort the current checklist
     */
    void Abort();
    
    /**
     * @brief Call periodically to handle timeouts
     */
    void Tick();
    
    /**
     * @brief Check if a checklist is currently running
     */
    bool IsRunning() const { return state_ != ChecklistState::IDLE && state_ != ChecklistState::COMPLETE; }
    
    /**
     * @brief Get current state
     */
    ChecklistState GetState() const { return state_; }
    
    /**
     * @brief Get current checklist name
     */
    std::string GetCurrentChecklistName() const;
    
    /**
     * @brief Get current item index
     */
    int GetCurrentItemIndex() const { return current_item_index_; }
    
    /**
     * @brief Get total item count
     */
    int GetTotalItemCount() const;
    
    /**
     * @brief Get current challenge text
     */
    std::string GetCurrentChallenge() const;
    
    /**
     * @brief Register TTS callback
     */
    void SetTTSCallback(TTSCallback callback) { tts_callback_ = callback; }
    
    /**
     * @brief Register status update callback
     */
    void SetStatusCallback(StatusCallback callback) { status_callback_ = callback; }
    
    /**
     * @brief Get list of loaded checklist IDs
     */
    std::vector<std::string> GetLoadedChecklistIds() const;
    
private:
    void AdvanceToNextItem();
    void SpeakChallenge();
    bool IsValidResponse(const std::string& response) const;
    
    std::unordered_map<std::string, Checklist> checklists_;
    
    ChecklistState state_ = ChecklistState::IDLE;
    Checklist* current_checklist_ = nullptr;
    int current_item_index_ = 0;
    int repeat_count_ = 0;
    
    std::chrono::steady_clock::time_point challenge_time_;
    
    TTSCallback tts_callback_;
    StatusCallback status_callback_;
    
    mutable std::mutex state_mutex_;
};

} // namespace disco
