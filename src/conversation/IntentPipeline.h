#pragma once
#include "conversation/PhraseResolver.h"
#include "banter/banter_engine.h"
#include "ui/ui_event_queue.h"
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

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
class EducationalMode;
class AICrewMonitor;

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
//         Educational    → EducationalMode::StartLesson()
//         Continue       → EducationalMode::NextStep()
//         Unknown        → silence or "say again"
//
//  All member pointers are nullable; subsystem calls are skipped when null.
//  Thread-safe: ProcessSpeech / InjectCommand may be called from any thread.
// =============================================================================

/**
 * @brief Runtime-tunable recognition thresholds for IntentPipeline.
 *
 * Call SetRecognitionConfig() after construction to override defaults.
 * Maps 1-to-1 to the "recognition" section of data/config/config.json.
 */
struct RecognitionConfig {
    float disambigLow        = 0.55f; ///< Below → "say again"
    float disambigHigh       = 0.70f; ///< Above → dispatch directly
    float disambigGap        = 0.20f; ///< Max score gap between top-2 to trigger disambiguation
    int   disambigTimeoutSec = 30;    ///< Seconds before a pending disambiguation expires
};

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

    // Wire an EducationalMode for Mode 4 step-by-step lessons.
    void SetEducationalMode(EducationalMode* edu) { eduMode_ = edu; }

    // Wire an AICrewMonitor to gate weapon commands during emergencies.
    void SetAICrewMonitor(AICrewMonitor* monitor) { aiMonitor_ = monitor; }

    /**
     * @brief Override disambiguation thresholds after construction.
     *
     * Optional — defaults in RecognitionConfig are production-ready.
     * Safe to call at any time (protected by internal pipeline mutex).
     */
    void SetRecognitionConfig(const RecognitionConfig& cfg);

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

    void SetEduModeEnabled(bool enabled) { eduModeEnabled_ = enabled; }
    bool IsEduModeEnabled() const { return eduModeEnabled_; }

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
    void HandleEducational(const IntentResult& result);
    void HandleContinue();
    void HandleUnknown(const std::string& rawText);

    // Disambiguation: when score is [0.55, 0.70) and two candidates are close,
    // ask the user to choose between them verbally.
    bool DisambiguateIfNeeded(const IntentResult& best, const std::string& raw);
    bool HandleDisambiguation(const std::string& raw);

    void PushTrace(const IntentResult& result, const std::string& raw);
    void Speak(const std::string& text);    // null-safe voice call
    void FireBanter(BanterTrigger trigger); // null-safe banter fire + speak

    bool              wsoModeEnabled_     = true;
    bool              wsoTaskModeEnabled_ = true;
    bool              eduModeEnabled_     = true;

    VoiceManager*          voice_;
    SequenceRunner*        seq_;
    ChecklistManager*      checklist_;
    ChecklistLibrary*      checklistLibrary_;
    ModeController*        modeController_;
    InformationMode*       informationMode_;
    WSOControlMode*        wsoMode_;
    WSOTaskAutomationMode* wsoTaskMode_;
    EducationalMode*       eduMode_  = nullptr;
    BanterEngine*          banter_   = nullptr;
    AICrewMonitor*         aiMonitor_ = nullptr;
    UIEventQueue&     uiQueue_;
    bool              checklistEnabled_ = true;
    bool              semiAutoEnabled_  = true;
    bool              infoModeEnabled_  = true;

    PhraseResolver resolver_;
    std::string    dataDir_;        // root of the data/ directory (exe-relative)
    std::string    currentAircraft_;
    std::mutex     aircraftMutex_;  // guards currentAircraft_ + resolver_ reload

    // Disambiguation state
    float disambigLow_        = 0.55f; // below → "say again"
    float disambigHigh_       = 0.70f; // above → dispatch directly
    float disambigGap_        = 0.20f; // max score gap between top-2 to trigger
    int   disambigTimeoutSec_ = 30;

    bool                     disambigPending_ = false;
    std::vector<IntentResult> disambigCandidates_;
    std::chrono::steady_clock::time_point disambigExpiry_;
};

} // namespace disco

