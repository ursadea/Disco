#include "conversation/IntentPipeline.h"
#include "sequencing/SequenceDefinition.h"
#include "sequencing/ChecklistDefinition.h"
#include "sequencing/ChecklistLibrary.h"
#include "conversation/intent.h"
#include "modes/information_mode.h"
#include "modes/wso_control_mode.h"
#include "modes/wso_task_automation_mode.h"

#ifdef DISCO_HAS_AUDIO
#  include "audio/voice_manager.h"
#endif
// SequenceRunner / ChecklistManager / ModeController are nullable
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    if (confidence < 0.55f) {
        Speak("Say again?");
        return;
    }

    // Active checklist gets first refusal on every transcript
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    if (checklist_ &&
        checklist_->GetState() == ChecklistManager::State::WaitingResponse) {
        if (checklist_->HandleInput(text)) return;
    }
#endif

    IntentResult result = resolver_.Resolve(text);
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
    default:                         HandleUnknown(rawText);
                                     FireBanter(BanterTrigger::UnknownCommand);
                                     break;
    }
}

void IntentPipeline::HandleDirectControl(const IntentResult& result) {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    if (modeController_) {
        auto cmdIntent = std::make_unique<CommandIntent>();
        cmdIntent->command_name = result.controlId;
        cmdIntent->confidence = result.score;
        cmdIntent->parameters["position"] = result.controlValue;

        bool handled = modeController_->HandleIntent(*cmdIntent);

        std::string response;
        if (!result.responseText.empty()) {
            response = result.responseText;
        } else if (handled) {
            response = modeController_->GenerateResponse(*cmdIntent);
        } else {
            response = "Unable to execute that command.";
        }

        Speak(response);
    } else {
        // ModeController not available yet (Phase 5 pending)
        Speak(result.responseText.empty() ? "Roger." : result.responseText);
    }
#else
    Speak("Direct control requires DCS and audio subsystems.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "DIRECT";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleRunSequence(const IntentResult& result) {
    // Guard: don't start a sequence while a checklist is active
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("Sequencing requires DCS and audio subsystems.");
#endif
}

void IntentPipeline::HandleAbortSequence() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("Sequencing requires DCS and audio subsystems.");
#endif
}

void IntentPipeline::HandlePauseSequence() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("Sequencing requires DCS and audio subsystems.");
#endif
}

void IntentPipeline::HandleResumeSequence() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("Sequencing requires DCS and audio subsystems.");
#endif
}

void IntentPipeline::HandleStartChecklist(const IntentResult& result) {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("Checklists require DCS and audio subsystems.");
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
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    if (wsoMode_) {
        auto cmdIntent = std::make_unique<CommandIntent>();
        cmdIntent->command_name = result.controlId;
        cmdIntent->confidence   = result.score;
        cmdIntent->parameters["position"] = result.controlValue;

        bool handled = wsoMode_->HandleIntent(*cmdIntent);

        std::string response;
        if (!result.responseText.empty()) {
            response = result.responseText;
        } else if (handled) {
            response = wsoMode_->GenerateResponse(*cmdIntent);
        } else {
            response = "WSO: unable to execute that command.";
        }

        Speak(response);
    } else {
        // WSOControlMode not wired — speak a static fallback so the command
        // is at least acknowledged in headless / partial builds.
        Speak(result.responseText.empty() ? "WSO, Roger." : result.responseText);
    }
#else
    Speak("WSO control requires DCS and audio subsystems.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "WSO";
    uiQueue_.Push(mev);
}

void IntentPipeline::HandleWSOTaskAutomation(const IntentResult& result) {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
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
    Speak("WSO task automation requires DCS and audio subsystems.");
#endif

    // Mode badge
    UIEvent mev;
    mev.type = UIEventType::SEQUENCE_UPDATE;
    mev.text = "WSO TASK";
    uiQueue_.Push(mev);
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

} // namespace disco
