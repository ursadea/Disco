#pragma once
#include <string>

namespace disco {

enum class IntentType {
    Unknown,
    DirectControl,   // Mode 1: single DCS-BIOS write (pilot seat)
    RunSequence,     // Mode 2: trigger a named sequence
    AbortSequence,   // Mode 2: abort the running sequence
    PauseSequence,   // Mode 2: pause the running sequence
    ResumeSequence,  // Mode 2: resume a paused sequence
    StartChecklist,  // Mode 7: trigger a named checklist
    AbortChecklist,  // Abort an active checklist
    QueryState,      // Mode 3: ask about a value (future)
    WSOControl,          // Mode 5: single DCS-BIOS write (WSO/RIO back seat)
    WSOTaskAutomation,   // Mode 6: multi-step WSO/RIO task sequence
    Educational,         // Mode 4: start a named step-by-step lesson
    Continue,            // Mode 4: advance to the next lesson step
};

struct IntentResult {
    IntentType  type         = IntentType::Unknown;
    float       score        = 0.0f;  // 0 = no match, 1 = exact

    // For DirectControl:
    std::string controlId;
    std::string controlValue;

    // For RunSequence / StartChecklist:
    std::string resourceId;   // e.g. "f4e_rig_for_landing"

    // Metadata for intent trace panel:
    std::string intentName;   // human-readable name
    std::string responseText; // optional TTS override; empty = default

    // C-1/C-2: safety level for confirmation flow
    enum class SafetyLevel { NONE, CONFIRM, BLOCK_IN_FLIGHT };
    SafetyLevel safety_level = SafetyLevel::NONE;
};

} // namespace disco
