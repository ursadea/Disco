#pragma once
#include "conversation/PhraseResolver.h"
#include "banter/banter_engine.h"
#include "ui/ui_event_queue.h"
#include <mutex>
#include <string>

namespace disco {

// Forward-declarations keep audio/sequencing headers out of this header
class VoiceManager;
class SequenceRunner;
class ChecklistManager;
class ChecklistLibrary;
class ModeController;
class InformationMode;
class WSOControlMode;
class WSOTaskAutomationMode;

// =============================================================================
//  IntentPipeline — central ASR-to-action dispatcher
//
//  Receives every transcript from VoiceManager and routes it:
//    1. Active checklist  → ChecklistManager::HandleInput()
//    2. Phrase resolution → PhraseResolver::Resolve()
//    3. Dispatch:
//         DirectControl  → ModeController::HandleIntent() (via DirectControlMode)
//         RunSequence    → SequenceRunner::Start()
//         StartChecklist → ChecklistManager::Start()
//         Unknown        → silence or "say again"
//
//  All member pointers are nullable; subsystem calls are skipped when null.
//  Thread-safe: ProcessSpeech / InjectCommand may be called from any thread.
// =============================================================================
class IntentPipeline {
public:
    // voice, seq, checklist, modeController, informationMode, wsoMode, wsoTaskMode may all be nullptr.
    // dataDir: absolute path to the data/ directory (e.g. exe_dir/data).
    //          Defaults to "data" (CWD-relative) for backward compatibility.
    IntentPipeline(VoiceManager*          voice,
                   SequenceRunner*        seq,
                   ChecklistManager*      checklist,
                   ChecklistLibrary*      checklistLibrary,
                   ModeController*        modeController,
                   InformationMode*       informationMode,
                   WSOControlMode*        wsoMode,
                   WSOTaskAutomationMode* wsoTaskMode,
                   UIEventQueue&          queue,
                   std::string            dataDir = "data");

    // Wire a BanterEngine for Mode 8 banter.  Pointer is nullable; banter is
    // silently skipped when nullptr.  Ownership stays with the caller.
    void SetBanterEngine(BanterEngine* banter) { banter_ = banter; }

    void SetChecklistEnabled(bool enabled) { checklistEnabled_ = enabled; }
    bool IsChecklistEnabled() const { return checklistEnabled_; }

    void SetSemiAutoEnabled(bool enabled) { semiAutoEnabled_ = enabled; }
    bool IsSemiAutoEnabled() const { return semiAutoEnabled_; }

    void SetInfoModeEnabled(bool enabled) { infoModeEnabled_ = enabled; }
    bool IsInfoModeEnabled() const { return infoModeEnabled_; }

    void SetWsoModeEnabled(bool enabled) { wsoModeEnabled_ = enabled; }
    bool IsWsoModeEnabled() const { return wsoModeEnabled_; }

    void SetWsoTaskModeEnabled(bool enabled) { wsoTaskModeEnabled_ = enabled; }
    bool IsWsoTaskModeEnabled() const { return wsoTaskModeEnabled_; }

    // Load intent phrase table for the given aircraft string.
    // Maps e.g. "F-4E-45MC" → <dataDir>/intents/f4e_intents.json.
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
    void HandleWSOControl(const IntentResult& result);
    void HandleWSOTaskAutomation(const IntentResult& result);
    void HandleRunSequence(const IntentResult& result);
    void HandleAbortSequence();
    void HandlePauseSequence();
    void HandleResumeSequence();
    void HandleStartChecklist(const IntentResult& result);
    void HandleQueryState(const IntentResult& result);
    void HandleUnknown(const std::string& rawText);
    void PushTrace(const IntentResult& result, const std::string& raw);
    void Speak(const std::string& text);    // null-safe voice call
    void FireBanter(BanterTrigger trigger); // null-safe banter fire + speak

    bool              wsoModeEnabled_     = true;
    bool              wsoTaskModeEnabled_ = true;

    VoiceManager*          voice_;
    SequenceRunner*        seq_;
    ChecklistManager*      checklist_;
    ChecklistLibrary*      checklistLibrary_;
    ModeController*        modeController_;
    InformationMode*       informationMode_;
    WSOControlMode*        wsoMode_;
    WSOTaskAutomationMode* wsoTaskMode_;
    BanterEngine*          banter_ = nullptr;
    UIEventQueue&     uiQueue_;
    bool              checklistEnabled_ = true;
    bool              semiAutoEnabled_  = true;
    bool              infoModeEnabled_  = true;

    PhraseResolver resolver_;
    std::string    dataDir_;        // root of the data/ directory (exe-relative)
    std::string    currentAircraft_;
    std::mutex     aircraftMutex_;  // guards currentAircraft_ + resolver_ reload
};

} // namespace disco
