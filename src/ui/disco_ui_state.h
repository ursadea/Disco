#pragma once

#include <string>
#include <vector>
#include <deque>

namespace disco {

/**
 * @brief Checklist item for UI display
 */
struct ChecklistItemUI {
    std::string challenge;
    std::string response;           // Expected pilot answer shown alongside the challenge
    bool completed = false;
};

/**
 * @brief Checklist state for UI rendering (wxWidget_Plan.md §6.2)
 */
struct ChecklistUIState {
    std::string name;
    int currentIndex = 0;
    int managerState = 0;           // maps to ChecklistManager::State enum
    std::vector<ChecklistItemUI> items;
};

/**
 * @brief Configuration values for Config Panel (§7)
 */
struct UIConfig {
    std::string micDevice;
    std::string voiceModel;
    bool alwaysOn = true;
    int pttKey = 0;
    float ttsVolume = 0.7f;
    float banterVolume = 0.85f;
    bool banterEnabled = true;
};

/**
 * @brief UI state structure - holds all data needed for rendering
 * 
 * This is updated by the main thread from UIEventQueue.
 * Never modified directly by audio/ASR threads.
 */
struct DiscoUIState {
    // ========================================
    // Monitor Tab
    // ========================================
    std::string active_aircraft = "No Aircraft Detected";
    bool dcs_connected = false;
    bool mic_active = false;
    bool tts_ready = false;
    bool is_listening = false;
    float listening_animation_phase = 0.0f;
    
    std::deque<std::string> transcript;  // Last 20 lines
    static constexpr size_t MAX_TRANSCRIPT_LINES = 20;
    
    std::string active_mode = "IDLE";
    
    // ========================================
    // Checklist Tab
    // ========================================
    bool checklist_active = false;
    std::string checklist_name;
    int checklist_current_index = 0;
    int checklist_total_items = 0;
    std::vector<std::string> checklist_items;
    std::vector<bool> checklist_item_completed;
    
    // ========================================
    // Config Tab
    // ========================================
    std::vector<std::string> available_microphones;
    int selected_microphone_index = 0;
    
    std::vector<std::string> available_voices;
    int selected_voice_index = 0;
    
    bool always_listening_mode = true;  // vs PTT mode
    int ptt_key_code = 0;  // Virtual key code for PTT
    
    float tts_volume = 1.0f;
    float banter_volume = 0.8f;
    bool banter_enabled = true;
    
    // ========================================
    // Debug Tab
    // ========================================
    std::deque<std::string> command_stream;  // Last 50 outbound DCS commands
    static constexpr size_t MAX_COMMAND_LINES = 50;

    std::string last_asr_text;
    float last_asr_confidence = 0.0f;

    std::deque<std::string> intent_trace;  // Last 20 intent resolutions
    static constexpr size_t MAX_INTENT_LINES = 20;

    std::string manual_command_input;

    float average_latency_ms = 0.0f;

    // Helper methods
    void AddTranscript(const std::string& line);
    void AddCommandSent(const std::string& msg);  // was AddBIOSMessage
    void AddIntentTrace(const std::string& trace);
};

} // namespace disco
