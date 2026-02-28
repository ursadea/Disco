#include "core/application.h"
#ifdef DISCO_HAS_DCS
#  include "dcs/DCSBIOSInterface.h"
#endif
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
#  include "sequencing/SequenceRunner.h"
#  include "sequencing/ChecklistManager.h"
#  include "sequencing/ChecklistLibrary.h"
#  include "conversation/IntentPipeline.h"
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
            std::cout << "Jester Voice Control System\n"
                     << "Usage: jester [options]\n"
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

    std::cout << "Jester Voice Control System v1.0.0\n";
    std::cout << "Initializing...\n";

    // 1. Initialize logging first (so we can log everything else)
    if (!InitializeLogging()) {
        std::cerr << "Failed to initialize logging system\n";
        state_ = ApplicationState::ERROR_STATE;
        return false;
    }

    logger_->Info("===========================================");
    logger_->Info("Jester Voice Control System Starting");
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
            (fs::path(GetExecutableDir()) / "logs" / "jester.log").string();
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

    if (!voice_manager_->Initialize(asr_model_dir, tts_model_dir, mic_idx)) {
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

    // ── DCS-BIOS Interface ─────────────────────────────────────────────────────
#ifdef DISCO_HAS_DCS
    if (ui_queue_) {
        InitializeDCS();  // non-fatal — handled inside
    } else {
        logger_->Info("No UIEventQueue — DCS-BIOS skipped (headless mode)");
    }
#endif

    // ── Sequencing managers ────────────────────────────────────────────────────
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    if (ui_queue_) {
        InitializeSequencing();
        InitializeIntentPipeline();
    }
#endif

    logger_->Info("Subsystems initialized");
    return true;
}

#ifdef DISCO_HAS_DCS
bool Application::InitializeDCS() {    const std::string exportAddr = config_->Get<std::string>(
        "dcs.export_addr", "239.255.50.10");
    const uint16_t exportPort = static_cast<uint16_t>(
        config_->Get<int>("dcs.receive_port", 5010));
    const std::string importAddr = config_->Get<std::string>(
        "dcs.host", "127.0.0.1");
    const uint16_t importPort = static_cast<uint16_t>(
        config_->Get<int>("dcs.send_port", 7778));

    dcsBios_ = std::make_unique<DCSBIOSInterface>(*ui_queue_);

    // Register aircraft-name callback BEFORE Initialize() starts the thread.
    // The lambda checks intentPipeline_ for null — it may not be created yet
    // when this fires on the receiver thread during the first DCS frame.
    // ALSO checks running_ to prevent post-shutdown invocations.
    dcsBios_->RegisterAddressCallback(0x0000,
        [this](uint16_t /*addr*/, uint16_t /*data*/) {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
            // Guard: do not process if shutting down
            if (state_ == ApplicationState::SHUTTING_DOWN ||
                state_ == ApplicationState::STOPPED) {
                return;
            }
            if (!intentPipeline_) return;
            std::string ac = dcsBios_->GetAircraftName();
            if (!ac.empty() && ac != lastLoadedAircraft_) {
                lastLoadedAircraft_ = ac;
                intentPipeline_->LoadAircraftIntents(ac);
                logger_->Info("IntentPipeline: reloaded intents for " + ac);
            }
#endif
        });

    if (!dcsBios_->Initialize(exportAddr, exportPort, importAddr, importPort)) {
        logger_->Warning("DCSBIOSInterface init failed — DCS connectivity unavailable");
        dcsBios_.reset();
        return false;
    }
    logger_->Info("DCSBIOSInterface initialized (" + exportAddr
                  + ":" + std::to_string(exportPort) + ")");
    return true;
}
#endif

// ─────────────────────────────────────────────────────────────────────────────
//  Sequencing managers
// ─────────────────────────────────────────────────────────────────────────────

#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
void Application::InitializeSequencing() {
    namespace fs = std::filesystem;

    checklistLibrary_ = std::make_unique<ChecklistLibrary>();
    const std::string checklistDir =
        (fs::path(GetExecutableDir()) / "data" / "checklists").string();
    if (!checklistLibrary_->LoadDirectory(checklistDir)) {
        logger_->Warning("ChecklistLibrary loaded zero checklists from: " + checklistDir);
    }

    sequenceRunner_  = std::make_unique<SequenceRunner>(
        dcsBios_.get(), voice_manager_.get(), *ui_queue_);
    checklistManager_ = std::make_unique<ChecklistManager>(
        voice_manager_.get(), *ui_queue_);
    logger_->Info("SequenceRunner, ChecklistManager, and ChecklistLibrary initialized");
}

void Application::InitializeIntentPipeline() {
    intentPipeline_ = std::make_unique<IntentPipeline>(
        voice_manager_.get(), dcsBios_.get(),
        sequenceRunner_.get(), checklistManager_.get(), checklistLibrary_.get(),
        *ui_queue_);

    // Wire VoiceManager so every ASR transcript routes through the pipeline
    if (voice_manager_) {
        voice_manager_->SetSpeechCallback(
            [this](const std::string& text, float conf) {
                intentPipeline_->ProcessSpeech(text, conf);
            });
    }

    // Load intents for the current aircraft (may be empty at startup)
    if (dcsBios_ && dcsBios_->IsConnected()) {
        std::string ac = dcsBios_->GetAircraftName();
        if (!ac.empty()) {
            lastLoadedAircraft_ = ac;
            intentPipeline_->LoadAircraftIntents(ac);
        }
    }

    logger_->Info("IntentPipeline initialized");
}
#endif

SequenceRunner* Application::GetSequenceRunner() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    return sequenceRunner_.get();
#else
    return nullptr;
#endif
}

ChecklistManager* Application::GetChecklistManager() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    return checklistManager_.get();
#else
    return nullptr;
#endif
}

IntentPipeline* Application::GetIntentPipeline() {
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    return intentPipeline_.get();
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
    logger_->Info("Jester Voice Control System Shutting Down");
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
#if defined(DISCO_HAS_DCS) && defined(DISCO_HAS_AUDIO)
    intentPipeline_.reset();
    if (sequenceRunner_)   { sequenceRunner_->Abort();  }
    if (checklistManager_) { checklistManager_->Abort(); }
    sequenceRunner_.reset();
    checklistManager_.reset();
#endif

#ifdef DISCO_HAS_DCS
    if (dcsBios_) {
        logger_->Info("Stopping DCSBIOSInterface...");
        dcsBios_->Shutdown();
        dcsBios_.reset();
        logger_->Info("DCSBIOSInterface stopped");
    }
#endif

    logger_->Info("Subsystems shutdown complete");
}

} // namespace disco
