#include "core/application.h"
#include "dcs/DiscoExportInterface.h"
#include "disco_io.h"
// Sequencing classes needed for DCS integration - work without audio (headless mode)
#if defined(DISCO_HAS_DCS)
#  include "sequencing/SequenceRunner.h"
#  include "sequencing/ChecklistManager.h"
#  include "sequencing/ChecklistLibrary.h"
#  include "conversation/IntentPipeline.h"
#  include "modes/mode_handler.h"
#  include "modes/direct_control_mode.h"
#  include "modes/information_mode.h"
#  include "modes/wso_control_mode.h"
#  include "modes/wso_task_automation_mode.h"
#  include "modes/educational_mode.h"
#  include "aircraft/aircraft_module.h"
#  include "aircraft/f4e_module.h"
#  include "banter/banter_engine.h"
#  include "ai_monitor/ai_crew_monitor.h"
#  include "ai_monitor/ai_activity_state.h"
#endif
#ifdef DISCO_HAS_AUDIO
#  include "core/emotion_level.h"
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

    // ── Apply VAD tuning from config before the SEH-wrapped init ─────────
    {
        VoiceConfig vadCfg;
        vadCfg.vadThreshold          = config_->Get<float>("vad.threshold",            0.5f);
        vadCfg.vadMinSilenceDuration = config_->Get<float>("vad.min_silence_duration", 0.30f);
        vadCfg.vadMinSpeechDuration  = config_->Get<float>("vad.min_speech_duration",  0.10f);
        vadCfg.vadMaxSpeechDuration  = config_->Get<float>("vad.max_speech_duration",  8.0f);
        vadCfg.activationMode        = config_->Get<std::string>("vad.activation_mode", "vad");
        vadCfg.pttVirtualKey         = config_->Get<int>("vad.ptt_key", 0x91);
        voice_manager_->Configure(vadCfg);
        logger_->Info("VAD config applied: threshold=" + std::to_string(vadCfg.vadThreshold)
                      + " min_silence=" + std::to_string(vadCfg.vadMinSilenceDuration)
                      + " min_speech=" + std::to_string(vadCfg.vadMinSpeechDuration)
                      + " max_speech=" + std::to_string(vadCfg.vadMaxSpeechDuration)
                      + " activation=" + vadCfg.activationMode
                      + " ptt_key=" + std::to_string(vadCfg.pttVirtualKey));
    }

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
        voice_manager_.get(), *ui_queue_, discoIO_.get());
    checklistManager_ = std::make_unique<ChecklistManager>(
        voice_manager_.get(), *ui_queue_);

    // Initialize mode system
    modeController_ = std::make_unique<ModeController>();

    // Create F-4E aircraft module
    aircraftModule_ = std::make_unique<F4EModule>();

    // Register Direct Control Mode with disco-io command dispatch
    auto directMode = std::make_unique<DirectControlMode>(
        discoIO_.get(), aircraftModule_.get(), logger_.get());
    modeController_->RegisterMode("direct_control", std::move(directMode));

    // Create Information Mode
    informationMode_ = std::make_unique<InformationMode>(exportInterface_.get());

    // Create WSO Control Mode (Mode 5)
    wsoMode_ = std::make_unique<WSOControlMode>(discoIO_.get());

    // Create WSO Task Automation Mode (Mode 6)
    wsoTaskMode_ = std::make_unique<WSOTaskAutomationMode>(
        sequenceRunner_.get(),
        (fs::path(GetExecutableDir()) / "data").string());

    // Create Educational Mode (Mode 4)
    educationalMode_ = std::make_unique<EducationalMode>();
    const std::string eduDir =
        (fs::path(GetExecutableDir()) / "data" / "educational").string();
    educationalMode_->LoadDirectory(eduDir);

    logger_->Info("SequenceRunner, ChecklistManager, ChecklistLibrary, ModeController, InformationMode, WSOControlMode, WSOTaskAutomationMode, and EducationalMode initialized");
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
        wsoMode_.get(),
        wsoTaskMode_.get(),
        *ui_queue_,
        (std::filesystem::path(GetExecutableDir()) / "data").string());

    // ── Apply recognition thresholds from config ──────────────────────────
    {
        RecognitionConfig recCfg;
        recCfg.disambigLow        = config_->Get<float>("recognition.disambig_low",        0.55f);
        recCfg.disambigHigh       = config_->Get<float>("recognition.disambig_high",       0.70f);
        recCfg.disambigGap        = config_->Get<float>("recognition.disambig_gap",        0.20f);
        recCfg.disambigTimeoutSec = config_->Get<int>  ("recognition.disambig_timeout_sec", 30);
        intentPipeline_->SetRecognitionConfig(recCfg);
        logger_->Info("Recognition config applied: disambig_low=" + std::to_string(recCfg.disambigLow)
                      + " high=" + std::to_string(recCfg.disambigHigh)
                      + " gap=" + std::to_string(recCfg.disambigGap)
                      + " timeout=" + std::to_string(recCfg.disambigTimeoutSec) + "s");
    }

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

    // ── Banter Engine (Mode 8) ────────────────────────────────────────────────
    banterEngine_ = std::make_unique<BanterEngine>();
    const std::string banterPool =
        (std::filesystem::path(GetExecutableDir()) / "data" / "banter" / "f4e_banter.json").string();
    if (banterEngine_->Load(banterPool)) {
        const int intensity = config_->Get<int>("banter.intensity", 50);
        const bool enabled  = config_->Get<bool>("banter.enabled",   true);
        banterEngine_->SetIntensity(intensity);
        banterEngine_->SetEnabled(enabled);
        intentPipeline_->SetBanterEngine(banterEngine_.get());
        logger_->Info("BanterEngine loaded — intensity=" + std::to_string(intensity)
                      + " enabled=" + (enabled ? "true" : "false"));
    } else {
        logger_->Warning("BanterEngine: pool file not found — banter disabled");
    }

    // ── Educational Mode (Mode 4) ─────────────────────────────────────────────
    if (educationalMode_) {
        const bool eduEnabled = config_->Get<bool>("educational.enabled", true);
        intentPipeline_->SetEducationalMode(educationalMode_.get());
        intentPipeline_->SetEduModeEnabled(eduEnabled);
        logger_->Info("EducationalMode wired to IntentPipeline");
    }

    // ── AI Crew Monitor (Item 6) ──────────────────────────────────────────────
    // DCSManager is passed as nullptr here; the monitor operates in fallback
    // mode (IDLE unless a future DCSManager is wired at runtime).
    aiCrewMonitor_ = std::make_unique<AICrewMonitor>(
        nullptr, *config_, *event_bus_);
    if (aiCrewMonitor_->Initialize()) {
        const bool aiEnabled = config_->Get<bool>("ai_integration.respect_ai_priority", true);
        intentPipeline_->SetAICrewMonitor(aiCrewMonitor_.get());
        logger_->Info("AICrewMonitor wired to IntentPipeline — gating="
                      + std::string(aiEnabled ? "on" : "off"));

        // Adjust TTS emotion based on activity level changes
#ifdef DISCO_HAS_AUDIO
        aiCrewMonitor_->RegisterActivityCallback(
            [this](const AIActivityState& state) {
                if (!voice_manager_) return;
                switch (state.level) {
                case AIActivityLevel::EMERGENCY:
                    voice_manager_->SetEmotion(EmotionLevel::CALM);   // slow + deliberate
                    break;
                case AIActivityLevel::TACTICAL:
                    voice_manager_->SetEmotion(EmotionLevel::URGENT);  // fast + tense
                    break;
                default:
                    voice_manager_->SetEmotion(EmotionLevel::NORMAL);
                    break;
                }
            });
#endif
    } else {
        logger_->Warning("AICrewMonitor: initialization failed — AI gating disabled");
        aiCrewMonitor_.reset();
    }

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

    // Throttle state warning checks to avoid spamming voice/logs
    auto lastWarningCheck = std::chrono::steady_clock::now();
    constexpr auto warning_interval = std::chrono::seconds(5);

    while (state_ == ApplicationState::RUNNING && !shutdown_requested_) {
        auto frame_start = std::chrono::steady_clock::now();

        // State-reactive monitoring (throttled to every 5 seconds)
        auto now = std::chrono::steady_clock::now();
        if (now - lastWarningCheck >= warning_interval && exportInterface_ && exportInterface_->IsConnected()) {
            const OwnshipState state = exportInterface_->GetCurrentState();

            // Master warning
            if (state.master_warning) {
                logger_->Warning("Master warning active");
                // TODO: m_wsoResponder->OnMasterWarning()
            }

            // Stall warning
            if (state.stall_warning) {
                logger_->Warning("Stall warning!");
                // TODO: m_wsoResponder->OnStallWarning()
            }

            // Engine failures
            if (state.eng_l_failure) {
                logger_->Error("Left engine failure!");
                // TODO: m_wsoResponder->OnEngineFailure("left")
            }
            if (state.eng_r_failure) {
                logger_->Error("Right engine failure!");
                // TODO: m_wsoResponder->OnEngineFailure("right")
            }

            // Low fuel (threshold: 500 kg; TODO: make configurable via JSON)
            if (state.fuel_int_kg < 500.0f && state.fuel_int_kg > 0.0f) {
                logger_->Warning("Low fuel: " + std::to_string(state.fuel_int_kg) + " kg");
                // TODO: m_wsoResponder->OnLowFuel(state.fuel_int_kg)
            }

            // G-limit caution (F-4E limit: 7.33G clean; TODO: make configurable)
            if (state.gz > 7.0f) {
                logger_->Warning("G-limit caution: " + std::to_string(state.gz) + "G");
                // TODO: m_wsoResponder->OnGLimitCaution(state.gz)
            }

            lastWarningCheck = now;
        }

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

    // ── Disco-IO (command dispatch + control registry) ──────────────────────
    // Initialized in send-only mode so it does not compete with DiscoExportInterface
    // for the port-7779 listen socket.  registry() is fully populated for lookups.
    discoIO_ = std::make_unique<disco_io::DiscoIO>();
    {
        const std::string dataDir =
            (fs::path(GetExecutableDir()) / "data").string();

        disco_io::DiscoIO::Config ioCfg;
        ioCfg.data_dir       = dataDir;
        ioCfg.aircraft       = "F-4E";
        ioCfg.import_host    = config_->Get<std::string>("dcs.import_host", "127.0.0.1");
        ioCfg.import_port    = static_cast<uint16_t>(
                                   config_->Get<int>("dcs.command_port", 7780));
        ioCfg.receive_enabled = false;   // port 7779 is owned by DiscoExportInterface

        if (!discoIO_->init(ioCfg)) {
            logger_->Warning("DiscoIO init failed — cockpit command dispatch unavailable");
            discoIO_.reset();
        } else {
            logger_->Info("DiscoIO initialized (send-only, " +
                          std::to_string(discoIO_->registry().inputCount()) +
                          " inputs / " +
                          std::to_string(discoIO_->registry().actionCount()) +
                          " actions loaded)");
        }
    }

    // Create Export Interface
    exportInterface_ = std::make_unique<DiscoExportInterface>(ui_queue_);

    // UDP-only transport (DCS built-in lua-socket.dll via require("socket"))
    uint16_t recvPort = static_cast<uint16_t>(config_->Get<int>("dcs.export_port", 7779));
    uint16_t sendPort = static_cast<uint16_t>(config_->Get<int>("dcs.command_port", 7780));

    logger_->Info("DCS Export Configuration (UDP):");
    logger_->Info("  Export Port (DCS→Disco): " + std::to_string(recvPort));
    logger_->Info("  Command Port (Disco→DCS): " + std::to_string(sendPort));

    if (!exportInterface_->StartListening(recvPort, "127.0.0.1", sendPort)) {
        logger_->Warning("DiscoExportInterface failed to start — DCS connection unavailable");
        logger_->Warning("Check if ports " + std::to_string(recvPort) + " and " +
                        std::to_string(sendPort) + " are available");
        // Non-fatal: app runs without DCS
        exportInterface_.reset();
        return false;
    }

    logger_->Info("DiscoExportInterface listening on UDP port " + std::to_string(recvPort));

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

    // ── Argument callbacks — registered by symbolic output ID via disco-io registry ───
    // The registry maps output IDs to arg_numbers, making callbacks self-documenting
    // and immune to arg-number changes in future DCS updates.
    //
    // Callbacks run on the DiscoExportInterface receive thread.
    // Rule: only call logger_ and post to uiQueue_ — never call DCS APIs or
    // touch voice_manager_ directly (it may be destroyed first on shutdown).

    // Helper: look up arg_number by output ID; returns -1 if not found.
    auto argNumFor = [this](const std::string& outputId) -> int {
        if (!discoIO_) return -1;
        const auto* def = discoIO_->registry().findOutput(outputId);
        return (def && def->arg_number > 0) ? def->arg_number : -1;
    };

    // Gear handle — PLT_GEAR_HANDLE  (0.0=UP, 1.0=DOWN)
    int gearArg = argNumFor("PLT_GEAR_HANDLE");
    if (gearArg < 0) gearArg = 5;  // fallback to known-good arg if not in registry
    exportInterface_->RegisterArgument(
        gearArg, "PLT_GEAR_HANDLE",
        [this](int argNum, float newVal, float oldVal) {
            bool isDown  = (newVal > 0.5f);
            bool wasDown = (oldVal > 0.5f);
            if (isDown != wasDown) {
                logger_->Info("Gear handle changed: " +
                              std::string(isDown ? "DOWN" : "UP") +
                              " (arg " + std::to_string(argNum) + ")");
            }
        });

    // Master arm — PLT_MASTER_ARM_SW  (0.0=SAFE, 1.0=ARMED)
    int masterArmArg = argNumFor("PLT_MASTER_ARM_SW");
    if (masterArmArg < 0) masterArmArg = 247;  // fallback
    exportInterface_->RegisterArgument(
        masterArmArg, "PLT_MASTER_ARM_SW",
        [this](int argNum, float newVal, float oldVal) {
            bool isArm  = (newVal > 0.5f);
            bool wasArm = (oldVal > 0.5f);
            if (isArm != wasArm) {
                logger_->Info("Master arm changed: " +
                              std::string(isArm ? "ARM" : "SAFE") +
                              " (arg " + std::to_string(argNum) + ")");
            }
        });

    // RWR launch button — PLT_APR_MISSILE_LAUNCH_BUTTON
    // NOTE: This detects the pilot pressing the MISSILE LAUNCH button on the RWR
    // panel, NOT the RWR missile launch indicator light illuminating.
    int rwrLaunchArg = argNumFor("PLT_APR_MISSILE_LAUNCH_BUTTON");
    if (rwrLaunchArg < 0) rwrLaunchArg = 384;  // fallback
    exportInterface_->RegisterArgument(
        rwrLaunchArg, "PLT_APR_MISSILE_LAUNCH_BUTTON",
        [this](int argNum, float newVal, float oldVal) {
            bool isPressed  = (newVal > 0.5f);
            bool wasPressed = (oldVal > 0.5f);
            if (isPressed && !wasPressed) {
                logger_->Info("RWR launch button pressed (arg " +
                              std::to_string(argNum) + ")");
            }
        });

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
    banterEngine_.reset();   // reset before pipeline so pipeline doesn't dangle
    intentPipeline_.reset();
    if (aiCrewMonitor_) { aiCrewMonitor_->Shutdown(); aiCrewMonitor_.reset(); }
    if (sequenceRunner_)   { sequenceRunner_->Abort();  }
    if (checklistManager_) { checklistManager_->Abort(); }
    sequenceRunner_.reset();
    checklistManager_.reset();
    checklistLibrary_.reset();
#endif

    // Shutdown disco-io before the export interface (send-only, no thread to stop)
    discoIO_.reset();

    // Shutdown Export Interface last (stops UDP receive thread)
    if (exportInterface_) {
        exportInterface_->Stop();
        exportInterface_.reset();
    }

logger_->Info("Subsystems shutdown complete");
}

} // namespace disco
