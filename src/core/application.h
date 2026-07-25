#pragma once

#include "core/types.h"
#include "core/config_manager.h"
#include "core/log_manager.h"
#include "core/event_bus.h"
#include "ui/ui_event_queue.h"
#include <memory>
#include <atomic>
#include <string>
#include <vector>

#ifdef DISCO_HAS_AUDIO
#include "audio/voice_manager.h"
#include "conversation/conversation_subsystem.h"
#endif

namespace disco {

// Forward-declare sequencing managers
// pulling in all sequencing headers.  GetSequenceRunner() /
// GetChecklistManager() return nullptr when audio or DCS is unavailable.
class SequenceRunner;
class ChecklistManager;
class IntentPipeline;
class ChecklistLibrary;
class ModeController;
class InformationMode;
class WSOControlMode;
class WSOTaskAutomationMode;
class EducationalMode;
class AircraftModule;
class BanterEngine;
class DiscoExportInterface;
class AICrewMonitor;

} // namespace disco

namespace disco_io { class DiscoIO; }

namespace disco {

class Application {
public:
    explicit Application(const std::vector<std::string>& args);
    ~Application();

    // Prevent copying
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /// @param uiQueue  Optional UI event queue owned by DiscoApp.
    ///                 Pass nullptr (default) when running headless / in unit tests.
    bool Initialize(UIEventQueue* uiQueue = nullptr);
    int Run();
    void Shutdown();
    void RequestShutdown();

    /// Set state to RUNNING without entering the blocking MainLoop().
    /// Called by DiscoApp::OnInit() — the wxWidgets event loop takes over
    /// the main-loop role, so Run() must not be called.
    void MarkAsRunning();

    // Service access
    ConfigManager& GetConfig() { return *config_; }
    LogManager& GetLogger() { return *logger_; }
    EventBus& GetEventBus() { return *event_bus_; }

#ifdef DISCO_HAS_AUDIO
    // Voice pipeline accessors (nullptr until InitializeSubsystems succeeds)
    VoiceManager*           GetVoiceManager()  { return voice_manager_.get(); }
    ConversationSubsystem*  GetConversation()  { return conversation_.get(); }
#endif

    // DCS Export Interface (Phase 3+) — nullptr until InitializeExportInterface() succeeds
    DiscoExportInterface* GetExportInterface()  { return exportInterface_.get(); }

    /// Disco-IO command dispatch facade — available after Initialize() succeeds.
    /// Handles all cockpit command dispatch via the F-4E control registry.
    /// nullptr until InitializeExportInterface().
    disco_io::DiscoIO*    GetDiscoIO()           { return discoIO_.get(); }

    // Sequencing managers
    SequenceRunner*   GetSequenceRunner();
    ChecklistManager* GetChecklistManager();

    // Intent pipeline — nullptr when audio or DCS is unavailable
    IntentPipeline*   GetIntentPipeline();

    // Mode controller — nullptr when audio or DCS is unavailable
    ModeController*   GetModeController();

    // State queries
    bool IsRunning() const { return state_ == ApplicationState::RUNNING; }
    ApplicationState GetState() const { return state_; }

private:
    void ParseCommandLine(const std::vector<std::string>& args);
    bool LoadConfiguration();
    bool InitializeLogging();
    bool InitializeSubsystems();
    bool InitializeExportInterface();
    // Sequencing functions work without audio - needed for headless DCS integration
#if defined(DISCO_HAS_DCS)
    void InitializeSequencing();
    void InitializeIntentPipeline();
#endif
    void MainLoop();
    void ShutdownSubsystems();

    ApplicationState state_;
    std::atomic<bool> shutdown_requested_;

    // Command line args
    std::string config_path_;

    // Core services
    std::unique_ptr<ConfigManager> config_;
    std::unique_ptr<LogManager> logger_;
    std::unique_ptr<EventBus> event_bus_;

    // UI event queue — not owned; points to DiscoApp's queue when running with UI
    UIEventQueue* ui_queue_{nullptr};

#ifdef DISCO_HAS_AUDIO
    // Voice pipeline (created in InitializeSubsystems)
    std::unique_ptr<ConversationSubsystem> conversation_;
    std::unique_ptr<VoiceManager>          voice_manager_;
#endif

    // DCS Export Interface
    std::unique_ptr<DiscoExportInterface> exportInterface_;

    /// Disco-IO library facade — initialized in send-only mode (receive_enabled=false)
    /// so it shares the port-7779 listen socket with DiscoExportInterface.
    /// Handles all cockpit command dispatch via the F-4E control registry.
    std::unique_ptr<disco_io::DiscoIO>    discoIO_;

    // Sequencing managers - available without audio for headless DCS integration
#if defined(DISCO_HAS_DCS)
    std::unique_ptr<SequenceRunner>   sequenceRunner_;
    std::unique_ptr<ChecklistManager> checklistManager_;
    std::unique_ptr<ChecklistLibrary> checklistLibrary_;
    std::unique_ptr<IntentPipeline>   intentPipeline_;
    std::unique_ptr<ModeController>   modeController_;
    std::unique_ptr<InformationMode>  informationMode_;
    std::unique_ptr<WSOControlMode>   wsoMode_;
    std::unique_ptr<WSOTaskAutomationMode> wsoTaskMode_;
    std::unique_ptr<EducationalMode>  educationalMode_;
    std::unique_ptr<AICrewMonitor>    aiCrewMonitor_;
    std::unique_ptr<AircraftModule>   aircraftModule_;
    std::unique_ptr<BanterEngine>     banterEngine_;
    std::string                       lastLoadedAircraft_;
#endif
};

} // namespace disco
