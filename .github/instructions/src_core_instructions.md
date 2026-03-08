# src/core - Core Application

## Purpose
Application lifecycle, initialization, configuration, logging, main event loop.

## Key Files
- `Application.h/cpp` - Lifecycle (Initialize, Run, Shutdown)
- `Config.h/cpp` - JSON config loading
- `Logger.h/cpp` - Logging macros
- `MainLoop.h/cpp` - Event loop (non-UI mode)

## Essential Patterns

**Logging:**
```cpp
DISCO_LOG_INFO("Starting Disco Flight Assistant");
DISCO_LOG_ERROR("Failed: {}", error);
// NEVER use cout/cerr
```

**Config:**
```cpp
auto& config = Config::GetInstance();
config.Load("config.json");
bool enabled = config.Get<bool>("audio.enabled", true);
```

**Initialization Order:**
1. Logging
2. Config
3. Event bus
4. Voice (if DISCO_BUILD_AUDIO)
5. DCS interface
6. UI (if DISCO_BUILD_UI)

**Shutdown:**
```cpp
while (!shouldShutdown_) {  // Must have exit condition
    ProcessEvents();
    std::this_thread::sleep_for(16ms);
}
```

## Current Issues
- Main loop placeholder in non-UI mode
- Some "Jester" strings in logs (replace with "Disco")

## Dependencies
Links: nlohmann_json, ws2_32, disco_voice_engine (if DISCO_BUILD_AUDIO)
