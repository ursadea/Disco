#include "ui/disco_ui_state.h"

namespace disco {

void DiscoUIState::AddTranscript(const std::string& line) {
    transcript.push_back(line);
    while (transcript.size() > MAX_TRANSCRIPT_LINES) {
        transcript.pop_front();
    }
}

void DiscoUIState::AddBIOSMessage(const std::string& msg) {
    bios_stream.push_back(msg);
    while (bios_stream.size() > MAX_BIOS_LINES) {
        bios_stream.pop_front();
    }
}

void DiscoUIState::AddIntentTrace(const std::string& trace) {
    intent_trace.push_back(trace);
    while (intent_trace.size() > MAX_INTENT_LINES) {
        intent_trace.pop_front();
    }
}

} // namespace disco
