#pragma once
#include "conversation/PhraseResolver.h"
#include "ui/ui_event_queue.h"
#include <mutex>
#include <string>

namespace disco {

// Forward-declarations keep DCS/audio/sequencing headers out of this header
class VoiceManager;
class DCSBIOSInterface;
class SequenceRunner;
class ChecklistManager;
class ChecklistLibrary;

// =============================================================================
//  IntentPipeline — central ASR-to-action dispatcher
//
//  Receives every transcript from VoiceManager and routes it:
//    1. Active checklist  → ChecklistManager::HandleInput()
//    2. Phrase resolution → PhraseResolver::Resolve()
//    3. Dispatch:
//         DirectControl  → DCSBIOSInterface::SendControl()
//         RunSequence    → SequenceRunner::Start()
//         StartChecklist → ChecklistManager::Start()
//         Unknown        → silence or "say again"
//
//  All member pointers are nullable; subsystem calls are skipped when null.
//  Thread-safe: ProcessSpeech / InjectCommand may be called from any thread.
// =============================================================================
class IntentPipeline {
public:
    // voice, dcs, seq, checklist may all be nullptr.
    IntentPipeline(VoiceManager*     voice,
                   DCSBIOSInterface* dcs,
                   SequenceRunner*   seq,
                   ChecklistManager* checklist,
                   ChecklistLibrary* checklistLibrary,
                   UIEventQueue&     queue);

    void SetChecklistEnabled(bool enabled) { checklistEnabled_ = enabled; }
    bool IsChecklistEnabled() const { return checklistEnabled_; }

    // Load intent phrase table for the given aircraft string.
    // Maps e.g. "F-4E-45MC" → data/intents/f4e_intents.json.
    // Thread-safe.
    bool LoadAircraftIntents(const std::string& aircraft);

    // Entry point called by VoiceManager ASR callback.
    // confidence: 0–1 (currently always 1.0 from the ASR engine).
    void ProcessSpeech(const std::string& text, float confidence);

    // Entry point for DebugPanel::OnSendCommand.
    // Bypasses the confidence gate; identical routing otherwise.
    void InjectCommand(const std::string& text);

private:
    void Dispatch(const IntentResult& result, const std::string& rawText);
    void HandleDirectControl(const IntentResult& result);
    void HandleRunSequence(const IntentResult& result);
    void HandleStartChecklist(const IntentResult& result);
    void HandleUnknown(const std::string& rawText);
    void PushTrace(const IntentResult& result, const std::string& raw);
    void Speak(const std::string& text);  // null-safe voice call

    VoiceManager*     voice_;
    DCSBIOSInterface* dcs_;
    SequenceRunner*   seq_;
    ChecklistManager* checklist_;
    ChecklistLibrary* checklistLibrary_;
    UIEventQueue&     uiQueue_;
    bool              checklistEnabled_ = true;

    PhraseResolver resolver_;
    std::string    currentAircraft_;
    std::mutex     aircraftMutex_;  // guards currentAircraft_ + resolver_ reload
};

} // namespace disco
