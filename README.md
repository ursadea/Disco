# Jester Voice Control System - Phase 0: Core Application

## Overview

This is the Phase 0 implementation of the Jester Voice Control System, establishing the core application architecture and lifecycle management.

## Current Status: Phase 0 Complete ✅

### Implemented Components

1. **Application Class** - Complete lifecycle management with state machine
2. **ConfigManager** - JSON-based configuration with nested key access
3. **LogManager** - Thread-safe logging with timestamps and log levels
4. **EventBus** - Publish-subscribe system for decoupled communication
5. **Type Definitions** - Clean enums and helper functions

## Project Structure

```
JesterVoiceControlSystem/
├── CMakeLists.txt              # Build configuration
├── JesterVoiceControlSystem.cpp # Main entry point
├── JesterVoiceControlSystem.h   # Main header
├── README.md                    # This file
├── src/
│   └── core/                   # Core subsystem
│       ├── types.h             # Type definitions
│       ├── application.h       # Application class
│       ├── application.cpp
│       ├── config_manager.h    # Configuration management
│       ├── config_manager.cpp
│       ├── log_manager.h       # Logging system
│       ├── log_manager.cpp
│       ├── event_bus.h         # Event system
│       └── event_bus.cpp
├── data/
│   └── config/
│       └── config.json         # Application configuration
├── docs/
│   └── master_implementation_plan.md # Project roadmap
└── logs/                       # Log files (created at runtime)
```

## Build Instructions

### Prerequisites

- **CMake** 3.10 or later
- **C++20** compatible compiler (MSVC 2019+, GCC 11+, Clang 12+)
- **nlohmann/json** library

### Installing Dependencies

#### Windows with vcpkg:
```powershell
vcpkg install nlohmann-json
```

#### Linux (Ubuntu/Debian):
```bash
sudo apt-get install nlohmann-json3-dev
```

#### Linux (Fedora):
```bash
sudo dnf install json-devel
```

### Building the Project

#### Using CMake with Ninja:
```bash
# Configure
cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=[path-to-vcpkg]/scripts/buildsystems/vcpkg.cmake

# Build
cmake --build build

# Run
./build/bin/JesterVoiceControlSystem
```

#### Using CMake with Visual Studio:
```powershell
# Configure
cmake -B build -DCMAKE_TOOLCHAIN_FILE=[path-to-vcpkg]/scripts/buildsystems/vcpkg.cmake

# Build
cmake --build build --config Release

# Run
.\build\bin\Release\JesterVoiceControlSystem.exe
```

## Running the Application

### Basic Usage:
```bash
./build/bin/JesterVoiceControlSystem
```

### Command Line Options:
```bash
./build/bin/JesterVoiceControlSystem --config path/to/config.json
./build/bin/JesterVoiceControlSystem --help
```

### Expected Output:
```
Jester Voice Control System v1.0.0
Initializing...
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] ===========================================
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Jester Voice Control System Starting
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] ===========================================
...
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Initialization complete - ready to run
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Entering main loop
```

Press `Ctrl+C` to exit (currently runs indefinitely in Phase 0).

## Configuration

The application reads configuration from `data/config/config.json`. Key settings:

- **application.log_level**: `trace`, `debug`, `info`, `warning`, `error`, `fatal`
- **application.log_file**: Path to log file
- **audio.sample_rate**: Audio sample rate (8000-48000 Hz)
- **dcs.host/ports**: DCS-BIOS connection settings

## Features Implemented

### ✅ Phase 0 Complete:
- [x] CMake build system with C++20
- [x] Application lifecycle management
- [x] JSON configuration loading/saving
- [x] Thread-safe logging with multiple levels
- [x] Event-driven architecture
- [x] Command-line argument parsing
- [x] Graceful error handling
- [x] Session logging with timestamps

### 🚧 Coming Next (Phase 1):
- [ ] Audio capture subsystem
- [ ] Whisper ASR integration
- [ ] TTS integration
- [ ] Basic UI with Nuklear
- [ ] DCS-BIOS connectivity

## Architecture Highlights

### Application State Machine:
```
UNINITIALIZED → INITIALIZING → READY → RUNNING → SHUTTING_DOWN → STOPPED
                                  ↓
                               ERROR
```

### Core Services:
- **ConfigManager**: Thread-safe configuration access with nested keys
- **LogManager**: File and console logging with automatic log rotation
- **EventBus**: Decoupled subsystem communication

### Thread Safety:
- `ConfigManager` uses `std::shared_mutex` for read/write locking
- `LogManager` uses `std::mutex` for synchronized writes
- `EventBus` uses `std::mutex` for handler registration

## Logging

Logs are written to both console (INFO+) and file (all levels):

**Log Format:**
```
[TIMESTAMP] [LEVEL] [ThreadID] Message
```

**Example:**
```
[2024-01-15 14:32:15.234] [INFO] [Thread:1234] Application initialized
[2024-01-15 14:32:15.456] [DEBUG] [Thread:5678] Config key accessed: audio.sample_rate
[2024-01-15 14:32:20.789] [ERROR] [Thread:1234] Failed to load module: xyz
```

## Testing

### Manual Testing:
1. Run the application
2. Verify log file is created in `logs/jester.log`
3. Check console output matches log file
4. Test with invalid config path: `--config nonexistent.json`
5. Test help command: `--help`

### Future Testing:
Unit tests will be added in Phase 1 for:
- ConfigManager load/save/get/set
- LogManager level filtering
- EventBus subscribe/publish/unsubscribe

## Known Limitations (Phase 0)

- Main loop runs indefinitely (no UI controls yet)
- No subsystems connected (Audio, ASR, TTS, DCS, UI coming in Phase 1)
- Exit requires Ctrl+C or process termination
- No interactive commands yet

## Next Steps

According to the master implementation plan:

1. **Week 3-5**: Phase 1 - Audio & Speech Pipeline
   - Integrate PortAudio for mic input
   - Add Whisper ASR via ONNX Runtime
   - Add Piper TTS for voice output
   - Implement echo test: speak → transcribe → synthesize → play

2. **Week 2**: Phase 0 Extension
   - Add Nuklear UI overlay
   - Implement DCS-BIOS basic connectivity
   - Show connection status in UI

## Contributing

See `docs/master_implementation_plan.md` for the full project roadmap and architecture details.

## License

[To be determined]

---

**Phase 0 Status**: ✅ COMPLETE  
**Last Updated**: 2024  
**Next Milestone**: Phase 1 - Audio & Speech Pipeline
