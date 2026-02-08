#pragma once

#include "core/types.h"
#include "core/config_manager.h"
#include "core/log_manager.h"
#include "core/event_bus.h"
#include <memory>
#include <atomic>

namespace jester {

class Application {
public:
    Application(int argc, char** argv);
    ~Application();
    
    // Prevent copying
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    
    bool Initialize();
    int Run();
    void Shutdown();
    void RequestShutdown();
    
    // Service access
    ConfigManager& GetConfig() { return *config_; }
    LogManager& GetLogger() { return *logger_; }
    EventBus& GetEventBus() { return *event_bus_; }
    
    // State queries
    bool IsRunning() const { return state_ == ApplicationState::RUNNING; }
    ApplicationState GetState() const { return state_; }
    
private:
    void ParseCommandLine(int argc, char** argv);
    bool LoadConfiguration();
    bool InitializeLogging();
    bool InitializeSubsystems();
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
};

} // namespace jester
