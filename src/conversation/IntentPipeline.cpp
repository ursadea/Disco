#include "conversation/IntentPipeline.h"
#include "sequencing/SequenceDefinition.h"
#include "sequencing/ChecklistDefinition.h"
#include "sequencing/ChecklistLibrary.h"
#include "conversation/intent.h"
#include "modes/information_mode.h"
#include "modes/wso_control_mode.h"
#include "modes/wso_task_automation_mode.h"
#include "modes/educational_mode.h"
#include "ai_monitor/ai_crew_monitor.h"

#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif
// SequenceRunner / ChecklistManager / ModeController are nullable
#ifdef DISCO_HAS_DCS
#  include "sequencing/SequenceRunner.h"
#  include "sequencing/ChecklistManager.h"
#  include "modes/mode_handler.h"
#endif

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <iomanip>

namespace disco {

IntentPipeline::IntentPipeline(VoiceManager*          voice,
                                SequenceRunner*        seq,
                                ChecklistManager*      checklist,
                                ChecklistLibrary*      checklistLibrary,
                                ModeController*        modeController,
                                InformationMode*       informationMode,
                                WSOControlMode*        wsoMode,
                                WSOTaskAutomationMode* wsoTaskMode,
                                UIEventQueue&          queue,
                                std::string            dataDir)
    : voice_(voice)
    , seq_(seq)
    , checklist_(checklist)
    , checklistLibrary_(checklistLibrary)
    , modeController_(modeController)
    , informationMode_(informationMode)
    , wsoMode_(wsoMode)
    , wsoTaskMode_(wsoTaskMode)
    , uiQueue_(queue)
    , dataDir_(std::move(dataDir))
{}

// ─────────────────────────────────────────────────────────────────────────────
//  Recognition config
// ─────────────────────────────────────────────────────────────────────────────

void IntentPipeline::SetRecognitionConfig(const RecognitionConfig& cfg) {
    disambigLow_        = cfg.disambigLow;
    disambigHigh_       = cfg.disambigHigh;
    disambigGap_        = cfg.disambigGap;
    disambigTimeoutSec_ = cfg.disambigTimeoutSec;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Aircraft intent loading
// ─────────────────────────────────────────────────────────────────────────────

bool IntentPipeline::LoadAircraftIntents(const std::string& aircraft) {
    // Map DCS aircraft module name → intent file
    namespace fs = std::filesystem;
    const fs::path intentsDir = fs::path(dataDir_) / "intents";

    std::string file;
    std::string queriesFile;
    if (aircraft.find("F-4E") != std::string::npos) {
        file        = (intentsDir / "f4e_intents.json").string();
        queriesFile = (intentsDir / "f4e_queries.json").string();
    } else if (aircraft.find("F-14") != std::string::npos ||
               aircraft.find("Tomcat") != std::string::npos) {
        file = (intentsDir / "f14_intents.json").string();
    } else {
        // Generic fallback: lowercase the name, strip spaces
        std::string safe = aircraft;
        std::transform(safe.begin(), safe.end(), safe.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (char& c : safe) {
            if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
        }
        file = (intentsDir / (safe + "_intents.json")).string();
    }

    // Clear previous aircraft's intents before loading the new set
    resolver_.Clear();

    // (Re)load ASR corrections — data-driven substitution of common ASR errors
    // (e.g. "foresight" → "boresight", "fuse" → "fuze").  Non-fatal if absent.
    {
        const std::string correctionsPath =
            (fs::path(dataDir_) / "config" / "asr_corrections.json").string();
        PhraseResolver::LoadCorrections(correctionsPath);
    }

    bool ok = resolver_.LoadFromFile(file);
    if (ok) {
        // Load supplemental query intents if present (non-fatal if missing)
        if (!queriesFile.empty()) {
            if (!resolver_.LoadFromFile(queriesFile)) {
                std::cerr << "[IntentPipeline] Note: no queries file for: "
                          << aircraft << " (tried " << queriesFile << ")\n";
            }
        }

        std::lock_guard<std::mutex> lk(aircraftMutex_);
        currentAircraft_ = aircraft;
        std::cout << "[IntentPipeline] Loaded intents for: " << aircraft << "\n";

        // Notify UI so the user can see that voice commands are ready
        UIEvent evt;
        evt.type = UIEventType::STATUS_UPDATE;
        evt.text = "Voice intents loaded for " + aircraft;
        uiQueue_.Push(evt);
    } else {
        std::string msg = "[IntentPipeline] FATAL: intent file not found for aircraft: "
                          + aircraft + " (tried " + file + ")";
        std::cerr << msg << "\n";

        // Surface the failure as a visible status event so it appears in the
        // Debug panel's Received log rather than silently dying in stderr.
        UIEvent evt;
        evt.type = UIEventType::STATUS_UPDATE;
        evt.text = "WARNING: voice commands disabled - intent file missing for " + aircraft
                   + ". Expected: " + file;
        uiQueue_.Push(evt);
    }
    return ok;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Entry points
// ─────────────────────────────────────────────────────────────────────────────

void IntentPipeline::ProcessSpeech(const std::string& text, float confidence) {
    if (confidence < disambigLow_) {
        Speak("Say again?");
        return;
    }

    // Active checklist gets first refusal on every transcript
#ifdef DISCO_HAS_DCS
    if (checklist_ &&
        checklist_->GetState() == ChecklistManager::State::WaitingResponse) {
        if (checklist_->HandleInput(text)) return;
    }
#endif

    // If disambiguation is pending, route to that handler first
    if (disambigPending_) {
        if (HandleDisambiguation(text)) return;
        // Fell through — proceed with normal resolution
    }

    IntentResult result = resolver_.Resolve(text);

    // Low-confidence zone: try to ask for clarification
    if (result.score >= disambigLow_ && result.score < disambigHigh_) {
        if (DisambiguateIfNeeded(result, text)) return;
    }

    PushTrace(result, text);
    Dispatch(result, text);
}

void IntentPipeline::InjectCommand(const std::string& text) {
    // Bypass confidence gate — identical routing
    ProcessSpeech(text, 1.0f);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Dispatch
// ─────────────────────────────────────────────────────────────────────────────

void IntentPipeline::Dispatch(const IntentResult& result,
                               const std::string& rawText) {
    switch (result.type) {
    case IntentType::DirectControl:  HandleDirectControl(result);
                                     FireBanter(BanterTrigger::DirectControl);
                                     break;
    case IntentType::RunSequence:
        if (semiAutoEnabled_) {
            HandleRunSequence(result);
            FireBanter(BanterTrigger::SequenceStart);
        } else {
            Speak("Semi-automation is disabled. Enable it in the Mode tab.");
        }
        break;
    case IntentType::AbortSequence:  HandleAbortSequence();        break;
    case IntentType::PauseSequence:  HandlePauseSequence();        break;
    case IntentType::ResumeSequence: HandleResumeSequence();       break;
    case IntentType::StartChecklist:
        if (checklistEnabled_) {
            HandleStartChecklist(result);
            FireBanter(BanterTrigger::ChecklistStart);
        } else {
            Speak("Checklists are disabled. Enable them in the Mode tab.");
        }
        break;
    case IntentType::AbortChecklist:
        if (checklist_) {
            checklist_->Abort();
            Speak("Checklist aborted.");
        }
        break;
    case IntentType::QueryState:
        if (infoModeEnabled_) {
            HandleQueryState(result);
        } else {
            Speak("Information mode is disabled. Enable it in the Mode tab.");
        }
        break;
    case IntentType::WSOControl:
        if (wsoModeEnabled_) {
            HandleWSOControl(result);
            FireBanter(BanterTrigger::WSOCommand);
        } else {
            Speak("WSO control mode is disabled. Enable it in the Mode tab.");
        }
        break;
    case IntentType::WSOTaskAutomation:
        if (wsoTaskModeEnabled_) {
            HandleWSOTaskAutomation(result);
            FireBanter(BanterTrigger::SequenceStart);
        } else {
            Speak("WSO task automation is disabled. Enable it in the Mode tab.");
        }
        break;
    case IntentType::Educational:
        if (eduModeEnabled_) {
            HandleEducational(result);
        } else {
            Speak("Educational mode is disabled. Enable it in the Mode tab.");
        }
        break;
    case IntentType::Continue:
        HandleContinue();
        break;
    default:                         HandleUnknown(rawText);
                                     FireBanter(BanterTrigger::UnknownCommand);
                                     break;
    }
}

void IntentPipeline::HandleDirectControl(const IntentResult& result) {
#ifdef DISCO_HAS_DCS
    // ── AI crew safety gate ───────────────────────────────────────────────────
    if (aiMonitor_ && !aiMonitor_->CanExecuteCommand(result.controlId)) {
        const auto level = aiMonitor_->GetActivityLevel();
        if (level == AIActivityLevel::EMERGENCY) {
            Speak("Negative — AI crew is handling an emergency.");
        } else {
            Speak("Standby — AI crew is tactically engaged.");
        }
        return;
    }

    if (modeController_) {
        auto cmdIntent = std::make_unique<CommandIntent>();
        cmdIntent->command_name = result.controlId;
        cmdIntent->confidence = result.score;
        cmdIntent->parameters["position"] = result.controlValue;

        bool handled = modeController_->HandleIntent(*cmdIntent);

        std::string response;
        if (handled) {
            response = result.responseText.empty()
                           ? modeController_->GenerateResponse(*cmdIntent)
                           : result.responseText;
        } else {
            std::cerr << "[IntentPipeline] HandleIntent failed for control='"
                      << result.controlId << "' value='" << result.controlValue
                      << "' — command not dispatched\n";
            response = "Unable to execute that command.";
        }

        Speak(response);
    } else {
        std::cerr << "[IntentPipeline] ModeController unavailable — direct control command dropped (control='"
                  << result.controlId << "')\n";
        Speak("Systems not ready. Please try again.");
    }
#else
    Speak("Direct control requires DCS subsystem.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "DIRECT";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleRunSequence(const IntentResult& result) {
    // Guard: don't start a sequence while a checklist is active
#ifdef DISCO_HAS_DCS
    if (checklist_ &&
        checklist_->GetState() == ChecklistManager::State::WaitingResponse) {
        Speak("Finish the checklist first.");
        return;
    }

    if (!seq_) {
        Speak("Sequence runner is not available.");
        return;
    }

    std::string path = (std::filesystem::path(dataDir_) / "sequences" / (result.resourceId + ".json")).string();
    SequenceDefinition def;
    if (!SequenceDefinition::LoadFromFile(path, def)) {
        Speak("I couldn't load that sequence.");
        std::cerr << "[IntentPipeline] Failed to load: " << path << "\n";
        return;
    }

    if (!seq_->Start(def)) {
        Speak("I'm already running a sequence. Abort first.");
        return;
    }
    // SequenceRunner speaks its own "Beginning <name>" preamble
#else
    Speak("Sequencing requires DCS subsystem.");
#endif
}

void IntentPipeline::HandleAbortSequence() {
#ifdef DISCO_HAS_DCS
    if (!seq_) {
        Speak("Sequence runner is not available.");
        return;
    }
    seq_->Abort();
    Speak("Sequence aborted.");

    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "SEQ: aborted";
    uiQueue_.Push(mev);
#else
    Speak("Sequencing requires DCS subsystem.");
#endif
}

void IntentPipeline::HandlePauseSequence() {
#ifdef DISCO_HAS_DCS
    if (!seq_) {
        Speak("Sequence runner is not available.");
        return;
    }
    seq_->Pause();
    Speak("Sequence paused.");

    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "SEQ: paused";
    uiQueue_.Push(mev);
#else
    Speak("Sequencing requires DCS subsystem.");
#endif
}

void IntentPipeline::HandleResumeSequence() {
#ifdef DISCO_HAS_DCS
    if (!seq_) {
        Speak("Sequence runner is not available.");
        return;
    }
    seq_->Resume();
    Speak("Resuming sequence.");

    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "SEQ: running";
    uiQueue_.Push(mev);
#else
    Speak("Sequencing requires DCS subsystem.");
#endif
}

void IntentPipeline::HandleStartChecklist(const IntentResult& result) {
#ifdef DISCO_HAS_DCS
    if (!checklist_) {
        Speak("Checklist manager is not available.");
        return;
    }

    const ChecklistDefinition* def =
        checklistLibrary_ ? checklistLibrary_->Find(result.resourceId) : nullptr;
    if (!def) {
        Speak("I don't have that checklist.");
        std::cerr << "[IntentPipeline] Checklist id not found: " << result.resourceId << "\n";
        return;
    }

    if (!checklist_->Start(*def)) {
        Speak("A checklist is already running. Abort first.");
        return;
    }
    // ChecklistManager speaks its own preamble and first item
#else
    Speak("Checklists require DCS subsystem.");
#endif
}

void IntentPipeline::HandleQueryState(const IntentResult& result) {
    if (!informationMode_) {
        Speak("Information mode is not available.");
        return;
    }

    // The resourceId contains the query subject (e.g., "fuel", "speed", "altitude")
    std::string response = informationMode_->ProcessQuery(result.resourceId);
    Speak(response);

    // UI update
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "INFO";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleWSOControl(const IntentResult& result) {
#ifdef DISCO_HAS_DCS
    if (wsoMode_) {
        auto cmdIntent = std::make_unique<CommandIntent>();
        cmdIntent->command_name = result.controlId;
        cmdIntent->confidence   = result.score;
        cmdIntent->parameters["position"] = result.controlValue;

        bool handled = wsoMode_->HandleIntent(*cmdIntent);

        std::string response;
        if (handled) {
            response = result.responseText.empty()
                           ? wsoMode_->GenerateResponse(*cmdIntent)
                           : result.responseText;
        } else {
            std::cerr << "[IntentPipeline] WSO HandleIntent failed for control='"
                      << result.controlId << "' value='" << result.controlValue
                      << "' — command not dispatched\n";
            response = "WSO: unable to execute that command.";
        }

        Speak(response);
    } else {
        std::cerr << "[IntentPipeline] WSOControlMode unavailable — WSO command dropped (control='"
                  << result.controlId << "')\n";
        Speak("WSO systems not ready. Please try again.");
    }
#else
    Speak("WSO control requires DCS subsystem.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "WSO";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleWSOTaskAutomation(const IntentResult& result) {
#ifdef DISCO_HAS_DCS
    // Guard: don't start a WSO task sequence while a checklist is running
    if (checklist_ &&
        checklist_->GetState() == ChecklistManager::State::WaitingResponse) {
        Speak("Finish the checklist first.");
        return;
    }

    if (!wsoTaskMode_) {
        // Fall back to raw seq_ path when the mode object isn't wired
        if (!seq_) {
            Speak("WSO task automation is not available.");
            return;
        }
        std::string path =
            (std::filesystem::path(dataDir_) / "sequences" /
             (result.resourceId + ".json")).string();
        SequenceDefinition def;
        if (!SequenceDefinition::LoadFromFile(path, def)) {
            Speak("I couldn't load that WSO task.");
            std::cerr << "[IntentPipeline] Failed to load WSO task: " << path << "\n";
            return;
        }
        if (!seq_->Start(def)) {
            Speak("I'm already running a sequence. Abort first.");
        }
        return;
    }

    if (!wsoTaskMode_->Execute(result.resourceId)) {
        // Execute() logs internally; check if it failed due to busy runner
        if (wsoTaskMode_->IsRunning()) {
            Speak("WSO task already running. Abort first.");
        } else {
            Speak("I couldn't start that WSO task.");
        }
        return;
    }
    // WSOTaskAutomationMode / SequenceRunner speaks its own preamble
#else
    (void)result;
    Speak("WSO task automation requires DCS subsystem.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "WSO TASK";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleEducational(const IntentResult& result) {
    if (!eduMode_) {
        Speak("Educational mode is not available.");
        return;
    }

    if (result.resourceId.empty()) {
        Speak("I don't know which lesson you want. Try 'how do I fire a Maverick' or 'walk me through engine start'.");
        return;
    }

    std::string firstStep = eduMode_->StartLesson(result.resourceId);
    if (firstStep.empty()) {
        Speak("I don't have a lesson on that topic yet.");
        return;
    }

    Speak(firstStep);

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "LESSON";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleContinue() {
    if (!eduMode_ || !eduMode_->IsActive()) {
        Speak("Nothing to continue.");
        return;
    }

    std::string step = eduMode_->NextStep();
    if (step.empty()) {
        Speak("Lesson complete.");
    } else {
        Speak(step);
    }

    // Clear badge when lesson finishes
    if (!eduMode_->IsActive()) {
        UIEvent mev;
        mev.type = UIEventType::SEQUENCE_UPDATE;
        mev.text = "IDLE";
        uiQueue_.Push(mev);
    }
}

void IntentPipeline::HandleUnknown(const std::string& rawText) {
    // Provide audible feedback for recognized speech that doesn't resolve to a
    // mapped intent. This keeps the TTS path observable in debug sessions.
    if (!rawText.empty()) {
        Speak("I didn't catch that. Say again?");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

void IntentPipeline::PushTrace(const IntentResult& result,
                                const std::string& raw) {
    std::ostringstream oss;
    oss << "[" << result.intentName << "] "
        << "score=" << std::fixed << std::setprecision(2) << result.score;

    if (!result.controlId.empty()) {
        oss << " action=" << result.controlId << "=" << result.controlValue;
    } else if (!result.resourceId.empty()) {
        oss << " resource=" << result.resourceId;
    }

    oss << " raw=\"" << raw << "\"";
    uiQueue_.Push(UIEvent::IntentResolved(oss.str()));
}

void IntentPipeline::Speak(const std::string& text) {
#ifdef DISCO_HAS_AUDIO
    if (voice_) voice_->Speak(text);
#else
    std::cout << "[IntentPipeline] (TTS) " << text << "\n";
#endif
}

void IntentPipeline::FireBanter(BanterTrigger trigger) {
    if (!banter_) return;
    std::string line = banter_->MaybeFire(trigger);
    if (!line.empty()) Speak(line);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Disambiguation
// ─────────────────────────────────────────────────────────────────────────────

// Called when the top-1 result has moderate confidence [kDisambigLow, kDisambigHigh).
// Returns true if disambiguation was triggered (caller should not dispatch).
// Returns false when only one viable candidate exists → caller may dispatch it.
bool IntentPipeline::DisambiguateIfNeeded(const IntentResult& best,
                                           const std::string& raw) {
    // Ask PhraseResolver for the top 2 candidates without the 0.6 gate
    auto candidates = resolver_.ResolveTopN(raw, 2);
    if (candidates.size() < 2) {
        // Single candidate — proceed normally even at moderate confidence
        return false;
    }

    const float gap = candidates[0].score - candidates[1].score;
    if (gap >= disambigGap_ || candidates[1].score < 0.35f) {
        // Clear winner — no need to ask
        return false;
    }

    // Both candidates are plausible — ask the user
    disambigCandidates_ = candidates;
    disambigPending_    = true;
    disambigExpiry_     = std::chrono::steady_clock::now()
                          + std::chrono::seconds(disambigTimeoutSec_);

    // Build a human-readable prompt using the intent name
    auto prettyName = [](const std::string& id) {
        std::string out = id;
        for (char& c : out) if (c == '_') c = ' ';
        return out;
    };

    const std::string prompt =
        "Did you mean \"" + prettyName(candidates[0].intentName) +
        "\", or \"" + prettyName(candidates[1].intentName) + "\"?";
    Speak(prompt);

    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "DISAMBIG";
    uiQueue_.Push(mev);

    std::cout << "[IntentPipeline] Disambiguation: \""
              << candidates[0].intentName << "\" (" << candidates[0].score
              << ") vs \""
              << candidates[1].intentName << "\" (" << candidates[1].score << ")\n";
    return true;
}

// Handles input when disambiguation is pending.
// Returns true if the input resolved (disambig handled/cancelled).
bool IntentPipeline::HandleDisambiguation(const std::string& raw) {
    using clock = std::chrono::steady_clock;

    // Timeout check
    if (clock::now() > disambigExpiry_) {
        disambigPending_ = false;
        disambigCandidates_.clear();
        return false; // fall through to normal resolution
    }

    const std::string norm = [&]() {
        std::string s = raw;
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }();

    // "cancel" / "never mind" / "forget it" → cancel
    if (norm.find("cancel") != std::string::npos ||
        norm.find("never mind") != std::string::npos ||
        norm.find("forget") != std::string::npos) {
        Speak("Okay, cancelling.");
        disambigPending_ = false;
        disambigCandidates_.clear();
        return true;
    }

    // "first" / "one" / "alpha" → pick candidate 0
    bool pickFirst  = (norm.find("first") != std::string::npos ||
                       norm == "one" || norm == "alpha");
    // "second" / "two" / "bravo" → pick candidate 1
    bool pickSecond = (norm.find("second") != std::string::npos ||
                       norm == "two" || norm == "bravo");

    // If they just repeated the full phrase, re-resolve and pick closest match
    if (!pickFirst && !pickSecond) {
        auto top2 = resolver_.ResolveTopN(raw, 2);
        if (!top2.empty() && top2[0].score >= 0.60f) {
            // Check if it closely matches one of our pending candidates
            for (int i = 0; i < static_cast<int>(disambigCandidates_.size()); ++i) {
                if (top2[0].intentName == disambigCandidates_[i].intentName) {
                    if (i == 0) pickFirst  = true;
                    else        pickSecond = true;
                    break;
                }
            }
        }
    }

    if (!pickFirst && !pickSecond) {
        // Still ambiguous — re-prompt once
        Speak("Say \"first\" or \"second\".");
        return true;
    }

    const IntentResult& chosen = pickFirst ? disambigCandidates_[0]
                                           : disambigCandidates_[1];
    disambigPending_ = false;
    disambigCandidates_.clear();

    PushTrace(chosen, raw);
    Dispatch(chosen, raw);
    return true;
}

} // namespace disco
