# Subsystem 01: Core Application & Lifecycle

## Overview

The Application Core manages the fundamental lifecycle, configuration, and dependency coordination for the entire system. It knows nothing about aircraft specifics or speech processing—it simply orchestrates the other subsystems.

## Responsibilities

1. Application startup and shutdown
2. Configuration loading and management
3. Module discovery and loading (aircraft modules)
4. Service/dependency management
5. Global state coordination
6. Thread lifecycle management
7. Error handling and logging

## Key Components

### 1. Application Class

**Purpose:** Single entry point and orchestrator

**Interface:**
```cpp
class Application {
public:
    Application(int argc, char** argv);
    ~Application();
    
    bool Initialize();
    int Run();
    void Shutdown();
    
    // Service access
    ConfigManager& GetConfig();
    LogManager& GetLogger();
    
    // State queries
    bool IsRunning() const;
    ApplicationState GetState() const;
    
private:
    void LoadConfiguration();
    void InitializeSubsystems();
    void StartThreads();
    void MainLoop();
    void StopThreads();
    void ShutdownSubsystems();
    
    ApplicationState state_;
    std::unique_ptr<ConfigManager> config_;
    std::unique_ptr<LogManager> logger_;
    // ... subsystem pointers
};
```

**Lifecycle:**
```
Startup → Initialize → Run (main loop) → Shutdown → Exit
```

**State Machine:**
```
UNINITIALIZED → INITIALIZING → READY → RUNNING → SHUTTING_DOWN → STOPPED
```

### 2. ConfigManager Class

**Purpose:** Load, validate, and provide access to configuration

**Configuration File Structure (config.json):**
```json
{
  "application": {
    "log_level": "info",
    "log_file": "logs/jester.log"
  },
  "audio": {
    "input_device": "default",
    "output_device": "default",
    "sample_rate": 16000,
    "buffer_size": 1024
  },
  "asr": {
    "engine": "whisper",
    "model_path": "data/models/whisper-base.onnx",
    "language": "en",
    "activation_mode": "ptt"  // "ptt" or "hotword"
  },
  "tts": {
    "engine": "piper",
    "voice": "en_US-lessac-medium",
    "speaking_rate": 1.0
  },
  "dcs": {
    "host": "127.0.0.1",
    "send_port": 7778,
    "receive_port": 5010
  },
  "aircraft": {
    "active_module": "f4e",
    "module_directory": "aircraft_modules/"
  },
  "modes": {
    "default_mode": "direct_control",
    "allow_mode_switching": true
  }
}
```

**Interface:**
```cpp
class ConfigManager {
public:
    bool Load(const std::string& filepath);
    bool Save(const std::string& filepath);
    bool Reload();
    
    template<typename T>
    T Get(const std::string& key, const T& default_value) const;
    
    template<typename T>
    bool Set(const std::string& key, const T& value);
    
    bool Validate() const;
    
private:
    nlohmann::json config_;
    std::string filepath_;
    mutable std::shared_mutex mutex_;
};
```

**Usage Examples:**
```cpp
auto sample_rate = config.Get<int>("audio.sample_rate", 16000);
config.Set<std::string>("aircraft.active_module", "f14");
```

### 3. LogManager Class

**Purpose:** Centralized logging with levels, timestamps, thread IDs

**Interface:**
```cpp
enum class LogLevel {
    TRACE,
    DEBUG,
    INFO,
    WARNING,
    ERROR,
    FATAL
};

class LogManager {
public:
    LogManager(const std::string& log_file, LogLevel level = LogLevel::INFO);
    ~LogManager();
    
    void Log(LogLevel level, const std::string& message);
    void SetLevel(LogLevel level);
    void Flush();
    
    // Convenience methods
    void Trace(const std::string& msg);
    void Debug(const std::string& msg);
    void Info(const std::string& msg);
    void Warning(const std::string& msg);
    void Error(const std::string& msg);
    void Fatal(const std::string& msg);
    
private:
    void WriteLog(LogLevel level, const std::string& message);
    
    std::ofstream log_file_;
    LogLevel min_level_;
    std::mutex mutex_;
};

// Global macros for convenience
#define LOG_TRACE(msg) g_app->GetLogger().Trace(msg)
#define LOG_INFO(msg) g_app->GetLogger().Info(msg)
#define LOG_ERROR(msg) g_app->GetLogger().Error(msg)
```

**Log Format:**
```
[2026-02-07 14:32:15.234] [INFO] [ThreadID: 1234] Application initialized
[2026-02-07 14:32:15.456] [DEBUG] [ThreadID: 5678] ASR engine loaded
[2026-02-07 14:32:20.789] [ERROR] [ThreadID: 1234] DCS connection failed: timeout
```

### 4. ServiceLocator Pattern (Optional)

**Purpose:** Dependency injection alternative for global services

**Interface:**
```cpp
class ServiceLocator {
public:
    static void Provide(ConfigManager* config);
    static void Provide(LogManager* logger);
    static void Provide(EventBus* event_bus);
    
    static ConfigManager& GetConfig();
    static LogManager& GetLogger();
    static EventBus& GetEventBus();
    
    static void Reset();
    
private:
    static ConfigManager* config_;
    static LogManager* logger_;
    static EventBus* event_bus_;
};
```

**Usage:**
```cpp
// In Application::Initialize()
ServiceLocator::Provide(&config_);
ServiceLocator::Provide(&logger_);

// Anywhere in code
ServiceLocator::GetLogger().Info("Hello");
```

**Alternative:** Explicit dependency injection (pass pointers in constructors) — cleaner but more verbose.

### 5. EventBus (Decoupling Subsystems)

**Purpose:** Allow subsystems to communicate without direct coupling

**Interface:**
```cpp
enum class EventType {
    ASR_RESULT,
    TTS_COMPLETE,
    MODE_CHANGED,
    AIRCRAFT_STATE_CHANGED,
    COMMAND_EXECUTED,
    ERROR_OCCURRED
};

struct Event {
    EventType type;
    std::any data;
    std::chrono::steady_clock::time_point timestamp;
};

class EventBus {
public:
    using EventHandler = std::function<void(const Event&)>;
    
    void Subscribe(EventType type, EventHandler handler);
    void Unsubscribe(EventType type, EventHandler handler);
    void Publish(const Event& event);
    
private:
    std::unordered_map<EventType, std::vector<EventHandler>> handlers_;
    std::mutex mutex_;
};
```

**Usage:**
```cpp
// ASR subsystem publishes result
Event evt;
evt.type = EventType::ASR_RESULT;
evt.data = std::make_any<ASRResult>(result);
event_bus.Publish(evt);

// Conversation manager subscribes
event_bus.Subscribe(EventType::ASR_RESULT, [](const Event& e) {
    auto result = std::any_cast<ASRResult>(e.data);
    // Process result...
});
```

## Thread Architecture

### Thread Model

```
Main Thread (UI + Orchestration)
├── Audio Capture Thread
├── ASR Worker Thread(s)
├── TTS Generation Thread
├── TTS Playback Thread
├── Sequencer Thread
└── DCS Communication Thread
```

### Thread Management

**Interface:**
```cpp
class ThreadManager {
public:
    void StartThread(const std::string& name, std::function<void()> task);
    void StopThread(const std::string& name);
    void StopAllThreads();
    bool IsThreadRunning(const std::string& name) const;
    
private:
    struct ThreadInfo {
        std::thread thread;
        std::atomic<bool> running;
        std::string name;
    };
    
    std::unordered_map<std::string, ThreadInfo> threads_;
    std::mutex mutex_;
};
```

**Usage:**
```cpp
thread_manager_.StartThread("audio_capture", [this]() {
    while (thread_running) {
        // Capture audio...
    }
});
```

### Synchronization Primitives

Use appropriate primitives for different scenarios:

- **Lock-free queues** (e.g., `moodycamel::ConcurrentQueue`) for audio buffers, ASR results
- **Mutexes** for infrequent config access, logging
- **Atomics** for simple flags (shutdown signals, state checks)
- **Condition variables** for blocking on events

## Error Handling Strategy

### Error Categories

1. **Recoverable Errors** - Log, notify user, continue
   - DCS connection lost → retry
   - ASR confidence low → ask user to repeat
   - Audio device unavailable → fall back to default

2. **Non-Recoverable Errors** - Log, graceful shutdown
   - Config file corrupted
   - Critical dependency missing (ASR model not found)
   - Out of memory

### Error Handling Pattern

```cpp
class Result {
public:
    static Result Success();
    static Result Error(const std::string& message);
    
    bool IsSuccess() const;
    bool IsError() const;
    std::string GetError() const;
    
private:
    bool success_;
    std::string error_message_;
};

// Usage
Result result = InitializeASR();
if (result.IsError()) {
    LOG_ERROR("ASR init failed: " + result.GetError());
    return false;
}
```

**Alternative:** Use exceptions for exceptional cases, but avoid in hot paths (audio loop, ASR processing).

## Implementation Steps

### Step 1: Build System Setup (1-2 days)

**CMakeLists.txt:**
```cmake
cmake_minimum_required(VERSION 3.20)
project(Jester VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Dependencies
find_package(nlohmann_json REQUIRED)

# Sources
add_executable(jester
    src/main.cpp
    src/core/application.cpp
    src/core/config_manager.cpp
    src/core/log_manager.cpp
    src/core/event_bus.cpp
)

target_link_libraries(jester PRIVATE nlohmann_json::nlohmann_json)

# Install
install(TARGETS jester DESTINATION bin)
```

**Directory Structure:**
```
jester/
├── CMakeLists.txt
├── src/
│   ├── main.cpp
│   └── core/
│       ├── application.h
│       ├── application.cpp
│       ├── config_manager.h
│       ├── config_manager.cpp
│       ├── log_manager.h
│       └── log_manager.cpp
├── data/
│   └── config/
│       └── config.json
└── build/
```

### Step 2: Basic Application Scaffold (1 day)

**main.cpp:**
```cpp
#include "core/application.h"
#include <iostream>

int main(int argc, char** argv) {
    try {
        Application app(argc, argv);
        
        if (!app.Initialize()) {
            std::cerr << "Failed to initialize application" << std::endl;
            return 1;
        }
        
        return app.Run();
    }
    catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }
}
```

**application.cpp (skeleton):**
```cpp
#include "application.h"

Application::Application(int argc, char** argv) 
    : state_(ApplicationState::UNINITIALIZED) {
    // Parse command line args
}

bool Application::Initialize() {
    state_ = ApplicationState::INITIALIZING;
    
    // 1. Initialize logger
    logger_ = std::make_unique<LogManager>("logs/jester.log");
    LOG_INFO("Jester Voice Control System starting...");
    
    // 2. Load configuration
    config_ = std::make_unique<ConfigManager>();
    if (!config_->Load("data/config/config.json")) {
        LOG_ERROR("Failed to load configuration");
        return false;
    }
    
    // 3. Initialize subsystems (stubs for now)
    // InitializeAudio();
    // InitializeASR();
    // etc.
    
    state_ = ApplicationState::READY;
    LOG_INFO("Initialization complete");
    return true;
}

int Application::Run() {
    state_ = ApplicationState::RUNNING;
    LOG_INFO("Entering main loop");
    
    while (state_ == ApplicationState::RUNNING) {
        // Main loop (stub)
        std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60 FPS
    }
    
    Shutdown();
    return 0;
}

void Application::Shutdown() {
    LOG_INFO("Shutting down...");
    state_ = ApplicationState::SHUTTING_DOWN;
    
    // Stop threads
    // Shutdown subsystems in reverse order
    
    state_ = ApplicationState::STOPPED;
    LOG_INFO("Shutdown complete");
}
```

### Step 3: Configuration Manager (1 day)

Implement `ConfigManager` using `nlohmann/json`:

```cpp
#include "config_manager.h"
#include <fstream>
#include <nlohmann/json.hpp>

bool ConfigManager::Load(const std::string& filepath) {
    filepath_ = filepath;
    
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return false;
    }
    
    try {
        file >> config_;
        return Validate();
    }
    catch (const nlohmann::json::exception& e) {
        return false;
    }
}

bool ConfigManager::Validate() const {
    // Check required keys exist
    if (!config_.contains("application") ||
        !config_.contains("audio") ||
        !config_.contains("asr")) {
        return false;
    }
    
    // Validate value ranges
    auto sample_rate = Get<int>("audio.sample_rate", 16000);
    if (sample_rate < 8000 || sample_rate > 48000) {
        return false;
    }
    
    return true;
}

template<typename T>
T ConfigManager::Get(const std::string& key, const T& default_value) const {
    std::shared_lock lock(mutex_);
    
    // Split key by '.' for nested access
    std::vector<std::string> parts = SplitString(key, '.');
    nlohmann::json current = config_;
    
    for (const auto& part : parts) {
        if (!current.contains(part)) {
            return default_value;
        }
        current = current[part];
    }
    
    return current.get<T>();
}
```

### Step 4: Logging System (1 day)

Implement thread-safe, formatted logging:

```cpp
#include "log_manager.h"
#include <iomanip>
#include <sstream>
#include <chrono>

LogManager::LogManager(const std::string& log_file, LogLevel level)
    : log_file_(log_file, std::ios::app), min_level_(level) {
    if (!log_file_.is_open()) {
        throw std::runtime_error("Failed to open log file: " + log_file);
    }
}

void LogManager::Log(LogLevel level, const std::string& message) {
    if (level < min_level_) return;
    
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    
    std::ostringstream oss;
    oss << "[" << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S") << "] "
        << "[" << LevelToString(level) << "] "
        << "[ThreadID: " << std::this_thread::get_id() << "] "
        << message << std::endl;
    
    log_file_ << oss.str();
    log_file_.flush();
    
    // Also print to console for important messages
    if (level >= LogLevel::WARNING) {
        std::cerr << oss.str();
    }
}
```

### Step 5: Event Bus (1 day)

Simple publish-subscribe system:

```cpp
void EventBus::Subscribe(EventType type, EventHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_[type].push_back(handler);
}

void EventBus::Publish(const Event& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto it = handlers_.find(event.type);
    if (it != handlers_.end()) {
        for (const auto& handler : it->second) {
            handler(event);
        }
    }
}
```

### Step 6: Integration & Testing (1 day)

Create simple test cases:

```cpp
// test_config.cpp
void TestConfigLoading() {
    ConfigManager config;
    assert(config.Load("data/config/config.json"));
    
    auto log_level = config.Get<std::string>("application.log_level", "info");
    assert(log_level == "info");
    
    auto sample_rate = config.Get<int>("audio.sample_rate", 16000);
    assert(sample_rate == 16000);
}

// test_logging.cpp
void TestLogging() {
    LogManager logger("test.log");
    logger.Info("Test message");
    logger.Error("Test error");
    
    // Verify log file contains messages
}

// test_event_bus.cpp
void TestEventBus() {
    EventBus bus;
    bool received = false;
    
    bus.Subscribe(EventType::ASR_RESULT, [&](const Event& e) {
        received = true;
    });
    
    Event evt;
    evt.type = EventType::ASR_RESULT;
    bus.Publish(evt);
    
    assert(received);
}
```

## Testing Strategy

### Unit Tests
- ConfigManager: load, save, get, set, validation
- LogManager: levels, formatting, thread safety
- EventBus: subscribe, publish, unsubscribe

### Integration Tests
- Application lifecycle: init → run → shutdown
- Config changes propagate to subsystems
- Error handling during initialization

### Manual Testing
- Run application, verify logs
- Modify config, reload, verify changes
- Force errors (missing files, bad config), verify recovery

## Dependencies

### Required Libraries
- **nlohmann/json** - JSON parsing (header-only)

### Build Requirements
- CMake 3.20+
- C++17 compiler (MSVC 2022, GCC 11+, Clang 12+)

## Deliverables

1. ✅ CMake build system
2. ✅ Application class with lifecycle management
3. ✅ ConfigManager with JSON support
4. ✅ LogManager with levels and threading
5. ✅ EventBus for decoupled communication
6. ✅ Thread management utilities
7. ✅ Unit tests for core components
8. ✅ Sample config.json

## Success Criteria

- Application launches successfully
- Configuration loads from JSON file
- Logs are written to file with proper formatting
- Can cleanly shut down without crashes
- All unit tests pass
- Code compiles with zero warnings

## Next Steps

After Core subsystem is complete:
1. Integrate UI layer (Nuklear)
2. Add DCS-BIOS stub for testing
3. Begin audio subsystem development

---

**Estimated Time:** 5-7 days  
**Priority:** Critical (blocks all other subsystems)
