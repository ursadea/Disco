#include "ui/ui_event_queue.h"
#include "ui/disco_ui_state.h"

namespace disco {

UIEvent UIEvent::TranscriptUpdate(const std::string& speaker, const std::string& message) {
    UIEvent evt;
    evt.type = UIEventType::TRANSCRIPT_UPDATE;
    evt.text = "[" + speaker + "] " + message;
    return evt;
}

UIEvent UIEvent::StatusUpdate(const std::string& status) {
    UIEvent evt;
    evt.type = UIEventType::STATUS_UPDATE;
    evt.text = status;
    return evt;
}

UIEvent UIEvent::ChecklistUpdate(int current_item, int total_items, const std::string& challenge) {
    UIEvent evt;
    evt.type = UIEventType::CHECKLIST_UPDATE;
    evt.value1 = current_item;
    evt.value2 = total_items;
    evt.text = challenge;
    return evt;
}

UIEvent UIEvent::ChecklistStateChange(std::shared_ptr<ChecklistUIState> state) {
    UIEvent evt;
    evt.type = UIEventType::CHECKLIST_UPDATE;
    evt.checklistState = state;
    return evt;
}

UIEvent UIEvent::SequenceUpdate(const std::string& sequence_name, const std::string& step) {
    UIEvent evt;
    evt.type = UIEventType::SEQUENCE_UPDATE;
    evt.text = sequence_name + ": " + step;
    return evt;
}

UIEvent UIEvent::DCSConnectionChange(bool connected, const std::string& aircraft) {
    UIEvent evt;
    evt.type = UIEventType::DCS_CONNECTION_CHANGE;
    evt.flag = connected;
    evt.text = aircraft;
    return evt;
}

UIEvent UIEvent::ASRConfidence(const std::string& text, float confidence) {
    UIEvent evt;
    evt.type = UIEventType::ASR_CONFIDENCE;
    evt.text = text;
    evt.confidence = confidence;
    return evt;
}

UIEvent UIEvent::IntentResolved(const std::string& trace) {
    UIEvent evt;
    evt.type = UIEventType::INTENT_RESOLVED;
    evt.text = trace;
    return evt;
}

UIEvent UIEvent::CommandSent(const std::string& line) {
    UIEvent evt;
    evt.type = UIEventType::COMMAND_SENT;
    evt.text = line;
    return evt;
}

UIEvent UIEvent::LatencyUpdate(float latencyMs) {
    UIEvent evt;
    evt.type = UIEventType::LATENCY_UPDATE;
    evt.confidence = latencyMs;  // Reuse confidence field for latency
    return evt;
}

UIEvent UIEvent::TTSStateUpdate(bool isSpeaking) {
    UIEvent evt;
    evt.type = UIEventType::TTS_STATE_UPDATE;
    evt.speaking = isSpeaking;
    return evt;
}

} // namespace disco
