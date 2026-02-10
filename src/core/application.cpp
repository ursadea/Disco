#include "core/application.h"
#include <iostream>
#include <thread>

namespace jester {

Application::Application(int argc, char** argv)
    : state_(ApplicationState::UNINITIALIZED)
    , shutdown_requested_(false)
    , config_path_("data/config/config.json") {
    
    ParseCommandLine(argc, argv);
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

bool Application::Initialize() {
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
        // Create logger with default settings
        // Will be updated after config is loaded
        logger_ = std::make_unique<LogManager>("logs/jester.log", LogLevel::INFO);
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Exception during logging initialization: " << e.what() << "\n";
        return false;
    }
}

bool Application::LoadConfiguration() {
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
    
    // Publish config loaded event
    event_bus_->Publish(Event(EventType::CONFIG_LOADED));
    
    return true;
}

bool Application::InitializeSubsystems() {
    logger_->Info("Initializing subsystems...");
    
    // Phase 0: No subsystems yet, just log that we're ready
    logger_->Info("Phase 0: Core subsystems ready");
    logger_->Info("Future: Audio, ASR, TTS, DCS, UI subsystems will be initialized here");
    
    return true;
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
    
    // Phase 0: Nothing to shutdown yet
    // Future: Shutdown DCS connection, audio, ASR, TTS, UI
    
    logger_->Info("Subsystems shutdown complete");
}

} // namespace jester
