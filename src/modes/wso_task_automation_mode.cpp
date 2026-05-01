#include "modes/wso_task_automation_mode.h"
#include "conversation/intent.h"

// SequenceRunner + SequenceDefinition are only available with DCS build flag.
// We guard all usage so the translation unit compiles in headless/test builds.
#if defined(DISCO_HAS_DCS)
#  include "sequencing/SequenceRunner.h"
#  include "sequencing/SequenceDefinition.h"
#endif

#include <filesystem>
#include <iostream>

namespace disco {

// =============================================================================
//  Construction
// =============================================================================

WSOTaskAutomationMode::WSOTaskAutomationMode(SequenceRunner* seq,
                                             std::string     dataDir)
    : seq_(seq)
    , dataDir_(std::move(dataDir))
{
    if (!seq_) {
        std::cerr << "[WSOTaskAutomationMode] WARNING: Initialized with null "
                     "SequenceRunner — WSO task sequences will not execute.\n";
    }
}

// =============================================================================
//  Primary entry point
// =============================================================================

bool WSOTaskAutomationMode::Execute(const std::string& resourceId) {
#if defined(DISCO_HAS_DCS)
    if (!seq_) {
        std::cerr << "[WSOTaskAutomationMode] Execute: SequenceRunner is null.\n";
        return false;
    }

    namespace fs = std::filesystem;
    const std::string path =
        (fs::path(dataDir_) / "sequences" / (resourceId + ".json")).string();

    SequenceDefinition def;
    if (!SequenceDefinition::LoadFromFile(path, def)) {
        std::cerr << "[WSOTaskAutomationMode] Failed to load sequence: " << path << "\n";
        return false;
    }

    if (!seq_->Start(def)) {
        std::cerr << "[WSOTaskAutomationMode] SequenceRunner busy; abort first.\n";
        return false;
    }

    std::cout << "[WSOTaskAutomationMode] Started WSO task: " << resourceId << "\n";
    return true;
#else
    (void)resourceId;
    std::cerr << "[WSOTaskAutomationMode] Execute: requires DISCO_HAS_DCS build.\n";
    return false;
#endif
}

// =============================================================================
//  Sequence control wrappers
// =============================================================================

bool WSOTaskAutomationMode::Abort() {
#if defined(DISCO_HAS_DCS)
    if (!seq_) return false;
    seq_->Abort();
    return true;
#else
    return false;
#endif
}

bool WSOTaskAutomationMode::Pause() {
#if defined(DISCO_HAS_DCS)
    if (!seq_) return false;
    seq_->Pause();
    return true;
#else
    return false;
#endif
}

bool WSOTaskAutomationMode::Resume() {
#if defined(DISCO_HAS_DCS)
    if (!seq_) return false;
    seq_->Resume();
    return true;
#else
    return false;
#endif
}

bool WSOTaskAutomationMode::IsRunning() const {
#if defined(DISCO_HAS_DCS)
    if (!seq_) return false;
    const auto state = seq_->GetState();
    return state == SequenceRunner::State::Running ||
           state == SequenceRunner::State::Paused;
#else
    return false;
#endif
}

// =============================================================================
//  ModeHandler interface
// =============================================================================

bool WSOTaskAutomationMode::CanHandle(const Intent& intent) const {
    return intent.type == Intent::Type::COMMAND;
}

bool WSOTaskAutomationMode::HandleIntent(const Intent& intent) {
    // IntentPipeline calls Execute(resourceId) directly; HandleIntent provides
    // interface completeness for ModeController registration paths.
    if (intent.type != Intent::Type::COMMAND) return false;
    const auto& cmd = static_cast<const CommandIntent&>(intent);
    return Execute(cmd.command_name);
}

std::string WSOTaskAutomationMode::GenerateResponse(const Intent& /*intent*/) {
    // SequenceRunner speaks its own preamble per step.
    return "";
}

void WSOTaskAutomationMode::OnEnter() {
    std::cout << "[WSOTaskAutomationMode] Entered WSO task automation mode\n";
}

void WSOTaskAutomationMode::OnExit() {
    std::cout << "[WSOTaskAutomationMode] Exited WSO task automation mode\n";
}

} // namespace disco
