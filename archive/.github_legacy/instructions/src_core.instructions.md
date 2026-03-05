# src/core - Core Application Instructions

## Purpose
Core application lifecycle, initialization, configuration, logging, and main event loop.

## Key Files
- `Application.h/cpp` - Main application lifecycle
- `MainLoop.h/cpp` - Event loop when not UI-driven
- `Config.h/cpp` - Configuration loading/management
- `Logger.h/cpp` - Logging system

## Patterns to Follow

### Application Lifecycle
```cpp
class Application {
public:
    bool Initialize();
    int Run();
    void Shutdown();
    
private:
    // Initialize subsystems in order:
    // 1. Logging
    // 2. Config
    // 3. Event bus
    // 4. Voice engine (if DISCO_BUILD_AUDIO)
    // 5. DCS interface
    // 6. UI (if DISCO_BUILD_UI)
};
```

### Logging
```cpp
// Always use DISCO_LOG_* macros, not cout/cerr
DISCO_LOG_INFO("Starting Disco Flight Assistant");
DISCO_LOG_ERROR("Failed to initialize: {}", error);
DISCO_LOG_DEBUG("State change: {} -> {}", oldState, newState);
```

### Configuration
```cpp
// Config should be loaded early, used throughout
auto& config = Config::GetInstance();
config.Load("config.json");

// Access config values with defaults
bool audioEnabled = config.Get<bool>("audio.enabled", true);
std::string asrModel = config.Get<std::string>("audio.asr_model", "default");
```

## Dependencies
Core links to:
- `nlohmann_json::nlohmann_json`
- `ws2_32` (for DCS interface)
- `disco_voice_engine` (when DISCO_BUILD_AUDIO enabled)

## Common Issues

### ❌ Don't: Use "Jester" in logs or config
```cpp
DISCO_LOG_INFO("Jester starting...");  // WRONG
```

### ✅ Do: Use "Disco" consistently
```cpp
DISCO_LOG_INFO("Disco Flight Assistant starting...");
```

### ❌ Don't: Placeholder main loop without graceful shutdown
```cpp
void MainLoop::Run() {
    while (true) {  // No exit condition
        // ...
    }
}
```

### ✅ Do: Implement proper shutdown signals
```cpp
void MainLoop::Run() {
    while (!shouldShutdown_) {
        ProcessEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}
```

## Current Issues in This Subsystem
- Main loop is placeholder when not UI-driven
- Some legacy "Jester" strings in logs/help text
- Shutdown path could be more robust

## When Adding Code Here
1. Update Application::Initialize() if adding new subsystem
2. Update Application::Shutdown() for cleanup
3. Use DISCO_LOG_* for all logging
4. Load config early, validate thoroughly
5. Consider both UI and headless modes
