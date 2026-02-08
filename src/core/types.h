#pragma once

#include <chrono>
#include <string>

namespace jester {

enum class ApplicationState {
    UNINITIALIZED,
    INITIALIZING,
    READY,
    RUNNING,
    SHUTTING_DOWN,
    STOPPED,
    ERROR
};

enum class LogLevel {
    TRACE,
    DEBUG,
    INFO,
    WARNING,
    ERROR_LEVEL,
    FATAL
};

enum class EventType {
    APPLICATION_STARTED,
    APPLICATION_STOPPING,
    CONFIG_LOADED,
    CONFIG_CHANGED,
    ASR_RESULT,
    TTS_COMPLETE,
    MODE_CHANGED,
    AIRCRAFT_STATE_CHANGED,
    COMMAND_EXECUTED,
    ERROR_OCCURRED
};

inline const char* ApplicationStateToString(ApplicationState state) {
    switch (state) {
        case ApplicationState::UNINITIALIZED: return "UNINITIALIZED";
        case ApplicationState::INITIALIZING: return "INITIALIZING";
        case ApplicationState::READY: return "READY";
        case ApplicationState::RUNNING: return "RUNNING";
        case ApplicationState::SHUTTING_DOWN: return "SHUTTING_DOWN";
        case ApplicationState::STOPPED: return "STOPPED";
        case ApplicationState::ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

inline const char* LogLevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::TRACE: return "TRACE";
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO: return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR_LEVEL: return "ERROR";
        case LogLevel::FATAL: return "FATAL";
        default: return "UNKNOWN";
    }
}

inline const char* EventTypeToString(EventType type) {
    switch (type) {
        case EventType::APPLICATION_STARTED: return "APPLICATION_STARTED";
        case EventType::APPLICATION_STOPPING: return "APPLICATION_STOPPING";
        case EventType::CONFIG_LOADED: return "CONFIG_LOADED";
        case EventType::CONFIG_CHANGED: return "CONFIG_CHANGED";
        case EventType::ASR_RESULT: return "ASR_RESULT";
        case EventType::TTS_COMPLETE: return "TTS_COMPLETE";
        case EventType::MODE_CHANGED: return "MODE_CHANGED";
        case EventType::AIRCRAFT_STATE_CHANGED: return "AIRCRAFT_STATE_CHANGED";
        case EventType::COMMAND_EXECUTED: return "COMMAND_EXECUTED";
        case EventType::ERROR_OCCURRED: return "ERROR_OCCURRED";
        default: return "UNKNOWN";
    }
}

} // namespace jester
