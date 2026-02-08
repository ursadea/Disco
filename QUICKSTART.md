# Quick Start Guide - Jester Voice Control System

## Phase 0: Core Application Foundation

Welcome to the Jester Voice Control System! This guide will help you get started with the Phase 0 implementation.

## What's Implemented (Phase 0)

✅ **Complete Core Architecture:**
- Application lifecycle management
- JSON-based configuration system
- Thread-safe logging with multiple levels
- Event-driven communication bus
- Command-line argument parsing

## Prerequisites

### Required:
- CMake 3.10 or later
- C++20 compatible compiler:
  - Windows: Visual Studio 2019+ or MSVC
  - Linux: GCC 11+ or Clang 12+
- Internet connection (for automatic dependency download)

### Automatically Downloaded by CMake:
- nlohmann/json library (auto-fetched if not installed)

## Building the Project

### Option 1: Using CMake Directly

```bash
# Configure
cmake -B build -G Ninja

# Build
cmake --build build

# Run
./build/bin/JesterVoiceControlSystem
```

### Option 2: Using the Build Script (Recommended)

```bash
# Install Python 3.7+ if not already installed

# Build release version
python build.py

# Build and run
python build.py --run

# Clean build
python build.py --clean

# Debug build
python build.py --config Debug --run
```

### Option 3: Using Visual Studio

```bash
# Generate Visual Studio solution
cmake -B build

# Open in Visual Studio
start build/JesterVoiceControlSystem.sln

# Or build from command line
cmake --build build --config Release
```

## First Run

After building, run the executable:

```bash
# Windows
.\build\bin\Release\JesterVoiceControlSystem.exe

# Linux/macOS
./build/bin/JesterVoiceControlSystem
```

### Expected Output:
```
Jester Voice Control System v1.0.0
Initializing...
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] ===========================================
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Jester Voice Control System Starting
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] ===========================================
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Loading configuration from: data/config/config.json
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Configuration loaded successfully
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Event bus initialized
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Initializing subsystems...
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Phase 0: Core subsystems ready
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Initialization complete - ready to run
[2024-XX-XX XX:XX:XX.XXX] [INFO] [Thread:XXXX] Entering main loop
```

**Note:** In Phase 0, the application runs indefinitely. Press `Ctrl+C` to exit.

## Checking the Logs

Logs are written to `logs/jester.log`:

```bash
# View logs in real-time (Linux/macOS)
tail -f logs/jester.log

# View logs (Windows)
type logs\jester.log

# View last 20 lines (PowerShell)
Get-Content logs\jester.log -Tail 20
```

## Configuration

The configuration file is located at `data/config/config.json`. You can modify it to customize behavior:

### Key Settings:

```json
{
  "application": {
    "log_level": "info"    // Options: trace, debug, info, warning, error, fatal
  }
}
```

### Testing Configuration Loading:

1. Edit `data/config/config.json`
2. Change `log_level` from `"info"` to `"debug"`
3. Restart the application
4. You'll see more detailed debug logs

## Command-Line Options

```bash
# Use custom config file
./JesterVoiceControlSystem --config path/to/config.json

# Show help
./JesterVoiceControlSystem --help
```

## Verifying the Installation

### Test 1: Check Build Output
```bash
# Should show the executable
ls -l build/bin/JesterVoiceControlSystem  # Linux/macOS
dir build\bin\Release\JesterVoiceControlSystem.exe  # Windows
```

### Test 2: Check Log Files
```bash
# After running, verify log file exists
ls -l logs/jester.log
```

### Test 3: Check Configuration
```bash
# Verify config file exists
cat data/config/config.json
```

## Troubleshooting

### Build Fails with "C++20 not supported"
**Solution:** Update your compiler:
- Windows: Install Visual Studio 2019 or later
- Linux: Install GCC 11+ (`sudo apt install g++-11`)

### Build Fails with "nlohmann_json not found"
**Solution:** The CMakeLists.txt should auto-download it. If it fails:
```bash
# Manual install (Linux)
sudo apt install nlohmann-json3-dev

# Or use vcpkg (Windows/Linux)
vcpkg install nlohmann-json
```

### Application Crashes on Startup
**Solution:** Check that `data/config/config.json` exists and is valid JSON:
```bash
# Validate JSON (requires jq)
jq . data/config/config.json
```

### "Cannot open log file" Error
**Solution:** Ensure write permissions in the project directory. The application will create the `logs/` directory automatically.

## Project Structure

```
JesterVoiceControlSystem/
├── CMakeLists.txt           # Build configuration
├── build.py                 # Build helper script
├── README.md                # Full documentation
├── QUICKSTART.md           # This file
├── JesterVoiceControlSystem.cpp  # Main entry point
├── src/
│   └── core/               # Core subsystem (Phase 0)
│       ├── application.*   # Application lifecycle
│       ├── config_manager.*  # Configuration system
│       ├── log_manager.*   # Logging system
│       ├── event_bus.*     # Event system
│       └── types.h         # Type definitions
├── data/
│   └── config/
│       └── config.json     # Configuration file
├── docs/
│   └── master_implementation_plan.md  # Full project plan
└── logs/                   # Log files (auto-created)
```

## What's Next?

This is Phase 0 - the foundation. Next phases will add:

### Phase 1 (Weeks 3-5): Audio & Speech Pipeline
- Microphone input capture
- Whisper speech recognition
- Text-to-speech output
- Echo test functionality

### Phase 2 (Weeks 6-7): Basic Commands
- Direct aircraft control
- F-4E Phantom II module
- DCS-BIOS integration
- "Gear down", "Flaps extend" commands

See `docs/master_implementation_plan.md` for the complete roadmap.

## Getting Help

- Review `README.md` for detailed documentation
- Check `docs/master_implementation_plan.md` for architecture details
- Review code comments in `src/core/` files
- Check logs in `logs/jester.log` for runtime information

## Development Tips

### Watch Mode (Linux/macOS):
```bash
# Auto-rebuild on file changes (requires entr)
find src -name "*.cpp" -o -name "*.h" | entr -r python build.py --run
```

### Debug Mode:
```bash
# Build with debug symbols
python build.py --config Debug

# Run with debugger (GDB)
gdb build/bin/JesterVoiceControlSystem

# Run with debugger (LLDB)
lldb build/bin/JesterVoiceControlSystem
```

### Verbose Logging:
1. Edit `data/config/config.json`
2. Set `"log_level": "trace"`
3. Restart application

## Success Criteria - Phase 0 ✅

You've successfully completed Phase 0 if:

- [x] Application builds without errors
- [x] Application launches and shows startup messages
- [x] Log file is created in `logs/jester.log`
- [x] Configuration is loaded from `data/config/config.json`
- [x] Application runs without crashes
- [x] Application can be terminated with Ctrl+C

## Ready for Phase 1?

Once you're comfortable with the Phase 0 foundation, you're ready to move on to Phase 1: Audio & Speech Pipeline!

---

**Phase 0 Status:** ✅ COMPLETE  
**Last Updated:** 2024  
**Next:** Phase 1 - Audio & Speech Pipeline
