#pragma once

#include "sequences/sequence.h"
#include <string>
#include <unordered_map>
#include <thread>
#include <atomic>
#include <mutex>
#include <functional>

namespace disco {

// Forward declarations
class VoiceManager;
class DCSConnection;

/**
 * @brief Executes automated sequences asynchronously
 * 
 * The SequenceRunner loads sequence definitions and runs them on a
 * dedicated thread to avoid blocking the main loop or UI.
 */
class SequenceRunner {
public:
    using BiosCommandCallback = std::function<void(const std::string&, int)>;
    using TTSCallback = std::function<void(const std::string&)>;
    using StatusCallback = std::function<void(const std::string&)>;
    
    SequenceRunner();
    ~SequenceRunner();
    
    // Non-copyable, non-movable
    SequenceRunner(const SequenceRunner&) = delete;
    SequenceRunner& operator=(const SequenceRunner&) = delete;
    
    /**
     * @brief Load sequences from a directory
     * Loads all .json files in the directory as sequence definitions
     */
    bool LoadSequences(const std::string& data_dir);
    
    /**
     * @brief Load a single sequence file
     */
    bool LoadSequence(const std::string& filepath);
    
    /**
     * @brief Start executing a sequence by ID
     * @return true if sequence was found and started
     */
    bool StartSequence(const std::string& sequence_id);
    
    /**
     * @brief Start executing a sequence by trigger phrase
     * @return true if matching sequence was found and started
     */
    bool StartSequenceByPhrase(const std::string& trigger_phrase);
    
    /**
     * @brief Stop the currently running sequence
     */
    void Stop();
    
    /**
     * @brief Check if a sequence is currently running
     */
    bool IsRunning() const { return running_.load(); }
    
    /**
     * @brief Get description of current step (for UI display)
     */
    std::string GetCurrentStepDescription() const;
    
    /**
     * @brief Get name of currently running sequence
     */
    std::string GetCurrentSequenceName() const;
    
    /**
     * @brief Register callback for BIOS commands
     */
    void SetBiosCallback(BiosCommandCallback callback) {
        bios_callback_ = callback;
    }
    
    /**
     * @brief Register callback for TTS
     */
    void SetTTSCallback(TTSCallback callback) {
        tts_callback_ = callback;
    }
    
    /**
     * @brief Register callback for status updates
     */
    void SetStatusCallback(StatusCallback callback) {
        status_callback_ = callback;
    }
    
    /**
     * @brief Get list of loaded sequence IDs
     */
    std::vector<std::string> GetLoadedSequenceIds() const;
    
private:
    void RunThread(Sequence seq);
    
    std::unordered_map<std::string, Sequence> sequences_;
    std::thread thread_;
    
    std::atomic<bool> running_{false};
    std::atomic<bool> abort_{false};
    
    mutable std::mutex current_step_mutex_;
    std::string current_step_;
    std::string current_sequence_name_;
    
    BiosCommandCallback bios_callback_;
    TTSCallback tts_callback_;
    StatusCallback status_callback_;
};

} // namespace disco
