#pragma once

#include "util/thread_safe_queue.h"
#include <string>
#include <variant>
#include <vector>
#include <memory>

namespace disco {

// Forward declarations to avoid circular includes
struct ChecklistUIState;

/**
 * @brief Types of UI events that can be sent from other threads
 */
enum class UIEventType {
    TRANSCRIPT_UPDATE,      // New transcript line
    STATUS_UPDATE,          // System status change
    CHECKLIST_UPDATE,       // Checklist state change
    SEQUENCE_UPDATE,        // Sequence progress update
    DCS_CONNECTION_CHANGE,  // DCS connection status
    ASR_CONFIDENCE,         // ASR recognition confidence
    INTENT_RESOLVED,        // Intent resolution trace
    COMMAND_SENT,           // Outbound command sent to DCS (replaces BIOS_DEBUG_LINE)
    LATENCY_UPDATE,         // Average latency metric (§8.6)
    TTS_STATE_UPDATE        // TTS speaking started/stopped
};

/**
 * @brief Event data for UI updates
 */
struct UIEvent {
    UIEventType type;
    std::string text;           // Generic text payload
    int value1 = 0;             // Generic int payload 1
    int value2 = 0;             // Generic int payload 2
    float confidence = 0.0f;    // For ASR confidence
    bool flag = false;          // Generic boolean flag
    bool speaking = false;      // For TTS_STATE_UPDATE: true = started, false = stopped

    // Full checklist state for CHECKLIST_UPDATE events (§6.2)
    std::shared_ptr<ChecklistUIState> checklistState;

    // Factory methods for common events
    static UIEvent TranscriptUpdate(const std::string& speaker, const std::string& message);
    static UIEvent StatusUpdate(const std::string& status);
    static UIEvent ChecklistUpdate(int current_item, int total_items, const std::string& challenge);
    static UIEvent ChecklistStateChange(std::shared_ptr<ChecklistUIState> state);
    static UIEvent SequenceUpdate(const std::string& sequence_name, const std::string& step);
    static UIEvent DCSConnectionChange(bool connected, const std::string& aircraft = {});
    static UIEvent ASRConfidence(const std::string& text, float confidence);
    static UIEvent IntentResolved(const std::string& trace);
    static UIEvent CommandSent(const std::string& line);
    static UIEvent LatencyUpdate(float latencyMs);
    static UIEvent TTSStateUpdate(bool speaking);
};

/**
 * @brief Thread-safe queue for UI events
 * 
 * Other threads (audio, ASR, sequences) post events here.
 * Main thread drains events before rendering UI.
 */
using UIEventQueue = ThreadSafeQueue<UIEvent>;

} // namespace disco
