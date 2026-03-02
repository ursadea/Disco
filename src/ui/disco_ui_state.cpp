#include "ui/disco_ui_state.h"

namespace disco {

void DiscoUIState::AddTranscript(const std::string& line) {
    transcript.push_back(line);
    while (transcript.size() > MAX_TRANSCRIPT_LINES) {
        transcript.pop_front();
    }
}

void DiscoUIState::AddCommandSent(const std::string& msg) {
    command_stream.push_back(msg);
    while (command_stream.size() > MAX_COMMAND_LINES) {
        command_stream.pop_front();
    }
}

void DiscoUIState::AddIntentTrace(const std::string& trace) {
    intent_trace.push_back(trace);
    while (intent_trace.size() > MAX_INTENT_LINES) {
        intent_trace.pop_front();
    }
}

} // namespace disco
