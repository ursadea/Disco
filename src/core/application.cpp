#include "core/application.h"
#include "dcs/DiscoExportInterface.h"
#include "dcs/DiscoCommandTable.h"
// Sequencing classes needed for DCS integration - work without audio (headless mode)
#if defined(DISCO_HAS_DCS)
#  include "sequencing/SequenceRunner.h"
#  include "sequencing/ChecklistManager.h"
#  include "sequencing/ChecklistLibrary.h"
#  include "conversation/IntentPipeline.h"
#  include "modes/mode_handler.h"
#  include "modes/direct_control_mode.h"
#  include "modes/information_mode.h"
#  include "aircraft/aircraft_module.h"
#  include "aircraft/f4e_module.h"
#endif
#include <filesystem>
#include <iostream>
#include <thread>
#if defined(_WIN32)
#  include <windows.h>
#endif

// Returns the directory containing the running executable.
// Used to resolve data/ and logs/ paths relative to the binary.
static std::string GetExecutableDir() {
#if defined(_WIN32)
    char buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::string p(buf);
        auto pos = p.find_last_of("/\\");
        if (pos != std::string::npos) return p.substr(0, pos);
    }
#else
    char buf[1024] = {};
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        std::string p(buf, len);
        auto pos = p.find_last_of("/\\");
        if (pos != std::string::npos) return p.substr(0, pos);
    }
#endif
    return ".";
}

// =============================================================================
//  VoiceManager initialization — two-layer exception isolation.
//
//  VoiceManagerInitCpp  — catches C++ exceptions (std::exception, unknown)
//  VoiceManagerInitSEH  — catches Windows structured exceptions (abort(),
//                         access violations, ONNX runtime assertion faults)
//
//  MSVC forbids mixing C++ try/catch and __try/__except in the same function
//  scope, so the two layers live in separate functions.
// =============================================================================
static bool VoiceManagerInitCpp(disco::VoiceManager* vm,
                                const std::string& asr_model_dir,
                                const std::string& tts_model_dir,
                                int mic_idx) {
    try {
        return vm->Initialize(asr_model_dir, tts_model_dir, mic_idx);
    }
    catch (const std::exception& e) {
        std::cerr << "[VoiceManager] C++ exception during initialization: "
                  << e.what() << " — voice pipeline disabled.\n";
        return false;
    }
    catch (...) {
        std::cerr << "[VoiceManager] Unknown C++ exception during initialization "
                  << "— voice pipeline disabled.\n";
        return false;
    }
}

#if defined(_WIN32)
static bool VoiceManagerInitSEH(disco::VoiceManager* vm,
                                const std::string& asr_model_dir,
                                const std::string& tts_model_dir,
                                int mic_idx) {
    __try {
        return VoiceManagerInitCpp(vm, asr_model_dir, tts_model_dir, mic_idx);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        std::cerr << "[VoiceManager] Structured exception during initialization "
                     "(code 0x" << std::hex << GetExceptionCode() << std::dec
                  << ") — voice pipeline disabled.\n";
        return false;
    }
}
#else
static bool VoiceManagerInitSEH(disco::VoiceManager* vm,
                                const std::string& asr_model_dir,
                                const std::string& tts_model_dir,
                                int mic_idx) {
    return VoiceManagerInitCpp(vm, asr_model_dir, tts_model_dir, mic_idx);
}
#endif

namespace disco {

Application::Application(int argc, char** argv)
    : state_(ApplicationState::UNINITIALIZED)
    , shutdown_requested_(false)
    , config_path_("data/config/config.json")
{
    ParseCommandLine(argc, argv);
    // Resolve config_path_ relative to the exe dir so the app works
    // regardless of the working directory it is launched from.
    namespace fs = std::filesystem;
    if (!fs::path(config_path_).is_absolute()) {
        config_path_ = (fs::path(GetExecutableDir()) / config_path_).string();
    }
}

Application::~Application() {
    if (state_ != ApplicationState::STOPPED && state_ != ApplicationState::UNINITIALIZED) {
        Shutdown();
    }
}

void Application::ParseCommandLine(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--config" && i + 1 < argc) {
            config_path_ = argv[++i];
        }
        else if (arg == "--help" || arg == "-h") {
            std::cout << "Disco Flight Assistant\n"
                     << "Usage: DiscoFlightAssistant [options]\n"
                     << "Options:\n"
                     << "  --config <path>  Path to configuration file\n"
                     << "  --help, -h       Show this help message\n";
            std::exit(0);
        }
    }
}

bool Application::Initialize(UIEventQueue* uiQueue) {
    ui_queue_ = uiQueue;
    state_ = ApplicationState::INITIALIZING;

    std::cout << "Disco Flight Assistant v1.0.0\n";
    std::cout << "Initializing...\n";

    // 1. Initialize logging first (so we can log everything else)
    if (!InitializeLogging()) {
        std::cerr << "Failed to initialize logging system\n";
        state_ = ApplicationState::ERROR_STATE;
        return false;
    }

    logger_->Info("===========================================");
    logger_->Info("Disco Flight Assistant Starting");
    logger_->Info("===========================================");
    logger_->Info("Build: " + std::string(__DATE__) + " " + std::string(__TIME__));
    logger_->Info("C++ Standard: " + std::to_string(__cplusplus));

    // 2. Load configuration
    if (!LoadConfiguration()) {
        logger_->Error("Failed to load configuration");
        state_ = ApplicationState::ERROR_STATE;
        return false;
    }

    // 3. Initialize event bus
    event_bus_ = std::make_unique<EventBus>();
    logger_->Info("Event bus initialized");
    event_bus_->Publish(Event(EventType::CONFIG_LOADED));

    // 4. Initialize subsystems (stubs for Phase 0)
    if (!InitializeSubsystems()) {
        logger_->Error("Failed to initialize subsystems");
        state_ = ApplicationState::ERROR_STATE;
        return false;
    }

    state_ = ApplicationState::READY;
    logger_->Info("Initialization complete - ready to run");

    // Publish application started event
    event_bus_->Publish(Event(EventType::APPLICATION_STARTED));

    return true;
}

bool Application::InitializeLogging() {
    try {
        // Resolve log path relative to exe so it works from any working dir
        namespace fs = std::filesystem;
        std::string logPath =
            (fs::path(GetExecutableDir()) / "logs" / "disco.log").string();
        logger_ = std::make_unique<LogManager>(logPath, LogLevel::INFO);
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Exception during logging initialization: " << e.what() << "\n";
        return false;
    }
}

bool Application::LoadConfiguration() {
    namespace fs = std::filesystem;

    // Verify file exists before attempting to load
    if (!fs::exists(config_path_)) {
        logger_->Error("Configuration file does not exist: " + config_path_);
        return false;
    }

    logger_->Info("Loading configuration from: " + config_path_);

    config_ = std::make_unique<ConfigManager>();

    if (!config_->Load(config_path_)) {
        logger_->Error("Failed to load configuration file: " + config_path_);
        return false;
    }

    logger_->Info("Configuration loaded successfully");

    // Update log level from config
    std::string log_level_str = config_->Get<std::string>("application.log_level", "info");
    LogLevel log_level = LogLevel::INFO;
    
    if (log_level_str == "trace") log_level = LogLevel::TRACE;
    else if (log_level_str == "debug") log_level = LogLevel::DEBUG;
    else if (log_level_str == "info") log_level = LogLevel::INFO;
    else if (log_level_str == "warning") log_level = LogLevel::WARNING;
    else if (log_level_str == "error") log_level = LogLevel::ERROR_LEVEL;
    else if (log_level_str == "fatal") log_level = LogLevel::FATAL;
    
    logger_->SetLevel(log_level);
    logger_->Info("Log level set to: " + log_level_str);

    return true;
}

bool Application::InitializeSubsystems() {
    logger_->Info("Initializing subsystems...");

#ifdef DISCO_HAS_AUDIO
    // ── Conversation (intent resolution pipeline) ──────────────────────────
    conversation_ = std::make_unique<ConversationSubsystem>();
    if (!conversation_->Initialize()) {
        logger_->Error("ConversationSubsystem initialization failed");
        return false;
    }

    // Load intent patterns (non-fatal: warn and continue if files are absent)
    const std::string common_pats  = "data/patterns/common_patterns.json";
    const std::string aircraft_pats = "data/patterns/f4e_commands.json";
    if (!conversation_->LoadPatterns(common_pats, aircraft_pats)) {
        logger_->Warning("Pattern files not found — intent resolution will be limited");
    }

    // ── Voice Manager (ASR + TTS + audio I/O) ─────────────────────────────
    voice_manager_ = std::make_unique<VoiceManager>(conversation_->GetManager());

    if (ui_queue_) {
        voice_manager_->SetUIEventQueue(ui_queue_);
    }

    // Walk up from the exe directory to find the repo root so that model
    // paths like "voice_engine/models/asr" resolve correctly whether the exe
    // is run from the build directory, the repo root, or anywhere else.
    auto resolveModelPath = [](const std::string& rel) -> std::string {
        namespace fs = std::filesystem;
        fs::path base = GetExecutableDir();
        for (int i = 0; i <= 6; ++i, base = base.parent_path()) {
            auto candidate = base / rel;
            if (fs::exists(candidate)) return candidate.string();
        }
        return rel;  // VoiceManager will log the failure non-fatally
    };

    const std::string asr_model_dir = resolveModelPath(
        config_->Get<std::string>("voice.asr_model_dir",
            "voice_engine/models/asr"));
    const std::string tts_model_dir = resolveModelPath(
        config_->Get<std::string>("voice.tts_model_dir",
            "voice_engine/models/tts/vits-piper-en_US-joe-medium"));
    const int mic_idx = config_->Get<int>("audio.mic_device_index", -1);

    if (!VoiceManagerInitSEH(voice_manager_.get(), asr_model_dir, tts_model_dir, mic_idx)) {
        logger_->Error("VoiceManager initialization failed — check models directory: "
                       + asr_model_dir);
        // Non-fatal: the UI will still show, audio will just be silent
        voice_manager_.reset();
    } else {
        logger_->Info("Voice pipeline initialized (ASR + TTS ready)");
    }
#else
    logger_->Info("Audio disabled — voice pipeline skipped (DISCO_HAS_AUDIO not set)");
#endif

    // ── Export Interface (Phase 3)
    InitializeExportInterface();

    // ── Sequencing managers
    // Note: IntentPipeline can work without audio (headless mode) - it just won't
    // receive voice input but can still be used for command resolution if needed.
#if defined(DISCO_HAS_DCS)
    if (ui_queue_) {
        InitializeSequencing();
    }
#endif

    // Intent pipeline needs ui_queue for event dispatch; can work without audio
    // (voice callback will just be null, so no voice input but intents are loaded).
#if defined(DISCO_HAS_DCS)
    if (ui_queue_) {
        InitializeIntentPipeline();
    }
#endif

    logger_->Info("Subsystems initialized");
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Sequencing managers
// ─────────────────────────────────────────────────────────────────────────────

// InitializeSequencing can work without audio - SequenceRunner/ChecklistManager
// handle null VoiceManager gracefully. Needed for sequences/checklists even in headless mode.
#if defined(DISCO_HAS_DCS)
void Application::InitializeSequencing() {
    namespace fs = std::filesystem;

    checklistLibrary_ = std::make_unique<ChecklistLibrary>();
    const std::string checklistDir =
        (fs::path(GetExecutableDir()) / "data" / "checklists").string();
    if (!checklistLibrary_->LoadDirectory(checklistDir)) {
        logger_->Warning("ChecklistLibrary loaded zero checklists from: " + checklistDir);
    }

    sequenceRunner_  = std::make_unique<SequenceRunner>(
        voice_manager_.get(), *ui_queue_, exportInterface_.get(), commandTable_.get());
    checklistManager_ = std::make_unique<ChecklistManager>(
        voice_manager_.get(), *ui_queue_);

    // Initialize mode system
    modeController_ = std::make_unique<ModeController>();

    // Create F-4E aircraft module
    aircraftModule_ = std::make_unique<F4EModule>();

    // Register Direct Control Mode with DiscoExportInterface and command table
    auto directMode = std::make_unique<DirectControlMode>(
        exportInterface_.get(), aircraftModule_.get(), commandTable_.get());
    modeController_->RegisterMode("direct_control", std::move(directMode));

    // Create Information Mode
    informationMode_ = std::make_unique<InformationMode>(exportInterface_.get());

    logger_->Info("SequenceRunner, ChecklistManager, ChecklistLibrary, ModeController, and InformationMode initialized");
}
#endif

// InitializeIntentPipeline can work without audio - IntentPipeline handles null
// VoiceManager/Seq/Checklist gracefully. Loads intents for voice command resolution.
#if defined(DISCO_HAS_DCS)
void Application::InitializeIntentPipeline() {
    // Get voice manager pointer - may be null if audio is disabled
#ifdef DISCO_HAS_AUDIO
    VoiceManager* voicePtr = voice_manager_.get();
#else
    VoiceManager* voicePtr = nullptr;
#endif

    intentPipeline_ = std::make_unique<IntentPipeline>(
        voicePtr,
        sequenceRunner_.get(), checklistManager_.get(), checklistLibrary_.get(),
        modeController_.get(),
        informationMode_.get(),
        *ui_queue_);

    // Wire VoiceManager so every ASR transcript routes through the pipeline
    // Only when audio is available
#ifdef DISCO_HAS_AUDIO
    if (voice_manager_) {
        voice_manager_->SetSpeechCallback(
            [this](const std::string& text, float conf) {
                intentPipeline_->ProcessSpeech(text, conf);
            });
    }
#endif

    // Load F-4E intents immediately so the voice pipeline is functional at startup.
    // The event-driven path (SetConnectionCallback) will reload when DCS connects
    // with a confirmed aircraft name, covering aircraft-switch scenarios.
    intentPipeline_->LoadAircraftIntents("F-4E-45MC");
    logger_->Info("IntentPipeline: loaded F-4E-45MC intents at startup");

    logger_->Info("IntentPipeline initialized");
}
#endif

SequenceRunner* Application::GetSequenceRunner() {
#if defined(DISCO_HAS_DCS)
    return sequenceRunner_.get();
#else
    return nullptr;
#endif
}

ChecklistManager* Application::GetChecklistManager() {
#if defined(DISCO_HAS_DCS)
    return checklistManager_.get();
#else
    return nullptr;
#endif
}

IntentPipeline* Application::GetIntentPipeline() {
#if defined(DISCO_HAS_DCS)
    return intentPipeline_.get();
#else
    return nullptr;
#endif
}

ModeController* Application::GetModeController() {
#if defined(DISCO_HAS_DCS)
    return modeController_.get();
#else
    return nullptr;
#endif
}

int Application::Run() {
    if (state_ != ApplicationState::READY) {
        logger_->Error("Cannot run - application not in READY state");
        return 1;
    }
    
    state_ = ApplicationState::RUNNING;
    logger_->Info("Entering main loop");
    
    MainLoop();
    
    Shutdown();
    return 0;
}

void Application::MainLoop() {
    constexpr int target_fps = 60;
    constexpr auto frame_time = std::chrono::milliseconds(1000 / target_fps);
    
    while (state_ == ApplicationState::RUNNING && !shutdown_requested_) {
        auto frame_start = std::chrono::steady_clock::now();
        
        // Phase 0: Just maintain the loop
        // Future phases will add:
        // - UI rendering
        // - Event processing
        // - Subsystem updates
        
        // Sleep to maintain target frame rate
        auto frame_end = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(frame_end - frame_start);
        
        if (elapsed < frame_time) {
            std::this_thread::sleep_for(frame_time - elapsed);
        }
    }
    
    logger_->Info("Exiting main loop");
}

void Application::RequestShutdown() {
    logger_->Info("Shutdown requested");
    shutdown_requested_ = true;
}

void Application::MarkAsRunning() {
    if (state_ == ApplicationState::READY) {
        state_ = ApplicationState::RUNNING;
        logger_->Info("Application marked as running (wxWidgets event loop)");
        event_bus_->Publish(Event(EventType::APPLICATION_STARTED));
    }
}

void Application::Shutdown() {
    if (state_ == ApplicationState::STOPPED || state_ == ApplicationState::SHUTTING_DOWN) {
        return;
    }
    
    logger_->Info("===========================================");
    logger_->Info("Disco Flight Assistant Shutting Down");
    logger_->Info("===========================================");
    
    state_ = ApplicationState::SHUTTING_DOWN;
    
    // Publish shutdown event
    if (event_bus_) {
        event_bus_->Publish(Event(EventType::APPLICATION_STOPPING));
    }
    
    // Shutdown subsystems in reverse order
    ShutdownSubsystems();
    
    // Clear event bus
    if (event_bus_) {
        event_bus_->Clear();
        logger_->Info("Event bus cleared");
    }
    
    logger_->Info("Shutdown complete");
    state_ = ApplicationState::STOPPED;
    
    // Logger will auto-flush in destructor
}

// ─────────────────────────────────────────────────────────────────────────────
//  DiscoExportInterface initialization — Phase 3
// ─────────────────────────────────────────────────────────────────────────────

bool Application::InitializeExportInterface() {
    namespace fs = std::filesystem;

    // Load command table
    commandTable_ = std::make_unique<DiscoCommandTable>();
    const std::string tablePath =
        (fs::path(GetExecutableDir()) / "data" / "F4E_CommandTable.json").string();

    if (!commandTable_->LoadFromFile(tablePath)) {
        logger_->Warning("DiscoCommandTable not loaded — cockpit commands unavailable");
        // Non-fatal: voice control still works; DCS commands will just fail silently
    }

    // Create Export Interface
    exportInterface_ = std::make_unique<DiscoExportInterface>(ui_queue_);

    // Get transport mode from config (default: named_pipe)
    std::string transportMode = config_->Get<std::string>("dcs.transport", "named_pipe");
    
    if (transportMode == "named_pipe") {
        // Named pipe mode (recommended - no socket dependency)
        std::string recvPipe = config_->Get<std::string>("dcs.recv_pipe", "\\\\.\\pipe\\DiscoExport");
        std::string sendPipe = config_->Get<std::string>("dcs.send_pipe", "\\\\.\\pipe\\DiscoCommand");

        logger_->Info("DCS Export Configuration (Named Pipe Mode):");
        logger_->Info("  Receive Pipe: " + recvPipe);
        logger_->Info("  Send Pipe: " + sendPipe);

        if (!exportInterface_->StartNamedPipeListening(recvPipe, sendPipe)) {
            logger_->Warning("Named pipe mode failed — trying UDP fallback");
            transportMode = "udp";  // Fall through to UDP
        } else {
            logger_->Info("DiscoExportInterface waiting for DCS on named pipe");
        }
    }

    if (transportMode == "udp") {
        // Legacy UDP mode (requires working lua-socket.dll in DCS)
        uint16_t recvPort = config_->Get<int>("dcs.export_port", 7779);
        uint16_t sendPort = config_->Get<int>("dcs.command_port", 7780);
        bool diagnosticLogging = config_->Get<bool>("dcs.diagnostic_logging", false);

        logger_->Info("DCS Export Configuration (UDP Mode):");
        logger_->Info("  Export Port (DCS→Disco): " + std::to_string(recvPort));
        logger_->Info("  Command Port (Disco→DCS): " + std::to_string(sendPort));

        // Check for port conflicts with DCS-BIOS
        if (recvPort == 5010 || recvPort == 7778) {
            logger_->Warning("Export port " + std::to_string(recvPort) + 
                            " may conflict with DCS-BIOS (ports 5010/7778)");
        }
        if (sendPort == 5010 || sendPort == 7778) {
            logger_->Warning("Command port " + std::to_string(sendPort) + 
                            " may conflict with DCS-BIOS (ports 5010/7778)");
        }

        if (!exportInterface_->StartListening(recvPort, "127.0.0.1", sendPort)) {
            logger_->Warning("DiscoExportInterface failed to start — DCS connection unavailable");
            logger_->Warning("Check if ports " + std::to_string(recvPort) + " and " + 
                            std::to_string(sendPort) + " are available");
            // Non-fatal: app runs without DCS
            exportInterface_.reset();
            return false;
        }

        logger_->Info("DiscoExportInterface listening on UDP port " + std::to_string(recvPort));
    }

    // Wire the connection callback so IntentPipeline reloads when DCS reports a
    // (new) aircraft type — covers aircraft-switch scenarios at runtime.
    // Works without audio since intent reloading doesn't require voice.
#if defined(DISCO_HAS_DCS)
    exportInterface_->SetConnectionCallback(
        [this](bool connected, const std::string& aircraft) {
            if (connected && !aircraft.empty() && intentPipeline_) {
                logger_->Info("DCS connected — aircraft: " + aircraft + ". Reloading intents.");
                intentPipeline_->LoadAircraftIntents(aircraft);
            }
        });
#endif

    // Register RWR argument monitoring callbacks (Phase 6)
    // NOTE: Argument numbers are PLACEHOLDERS until Witchcraft discovery is complete.
    //       See dcs_scripts/Disco/DiscoArguments.lua for the discovery procedure.
    //       Once real argument numbers are known, update them here.

    // Example placeholder registration (disabled until args are discovered):
    /*
    exportInterface_->RegisterArgument(
        384,  // PILOT_APR37_MISSILE_LAUNCH_BUTTON arg (from draw_args.lua)
        "rwr_launch",
        [this](int argNum, float newVal, float oldVal) {
            bool isOn = (newVal > 0.5f);
            bool wasOn = (oldVal > 0.5f);
            if (isOn && !wasOn) {
                // RWR LAUNCH light illuminated
                logger_->Info("RWR LAUNCH detected (arg " + std::to_string(argNum) + ")");
                // TODO Phase 6: Call m_wsoResponder->OnLaunchDetected() when WSO AI is wired
            }
        });
    */

    logger_->Info("DiscoExportInterface initialized — awaiting DCS connection");
    return true;
}

void Application::ShutdownSubsystems() {
    logger_->Info("Shutting down subsystems...");

    // CRITICAL: Shutdown voice_manager FIRST, before DCS, to prevent
    // DCS receiver callbacks from triggering voice operations after
    // the ASR/TTS engines are destroyed.
#ifdef DISCO_HAS_AUDIO
    if (voice_manager_) {
        logger_->Info("Stopping VoiceManager...");
        voice_manager_->Shutdown();
        voice_manager_.reset();
        logger_->Info("VoiceManager stopped");
    }
    conversation_.reset();
#endif

    // Now safe to shutdown DCS - no callbacks can touch voice_manager
#if defined(DISCO_HAS_DCS)
    intentPipeline_.reset();
    if (sequenceRunner_)   { sequenceRunner_->Abort();  }
    if (checklistManager_) { checklistManager_->Abort(); }
    sequenceRunner_.reset();
    checklistManager_.reset();
    checklistLibrary_.reset();
#endif

    // Shutdown Export Interface last (stops UDP receive thread)
    if (exportInterface_) {
        exportInterface_->Stop();
        exportInterface_.reset();
    }
    commandTable_.reset();

logger_->Info("Subsystems shutdown complete");
}

} // namespace disco
