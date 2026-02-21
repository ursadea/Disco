# Disco Flight Assistant

**Voice-Controlled Crew Interaction for DCS World**

[![Status](https://img.shields.io/badge/Status-Phase%200%20Complete-green)](docs/race-to-finish_2-18-2026/Disco_Implementation_Plan_Part1.md)
[![Build](https://img.shields.io/badge/Build-Passing-brightgreen)](#building)
[![Phase](https://img.shields.io/badge/Phase-1%20Ready-blue)](docs/race-to-finish_2-18-2026/Disco_Implementation_Plan_Part1.md)

---

## Overview

The Disco Flight Assistant brings **natural voice interaction** to DCS World aircraft. Communicate with your AI crew (WSO/RIO) using voice commands, execute complex procedures, and control your aircraft hands-free—just like in real military aviation.

**Target Aircraft:**
- ✈️ F-4E Phantom II  
- ✈️ F-14 Tomcat  
- 🔜 More aircraft via modular system

**Key Features:**
- 🎤 **Natural Speech Recognition** - Talk naturally, not robotically
- 🔊 **High-Quality Voice Synthesis** - Immersive crew responses
- 🎯 **Multi-Mode Operation** - Direct control, automation, checklists, and training
- 🚫 **100% Offline** - No cloud, no internet required
- 🎮 **DCS-BIOS Integration** - Direct cockpit control
- 🧩 **Modular Architecture** - Easy to extend for new aircraft

---

## Current Status

### ✅ Phase 0 (Foundation) - **COMPLETE**
- Core application framework
- Audio I/O subsystem (miniaudio)
- DCS-BIOS integration
- Conversation & intent system
- Configuration & logging
- Event bus architecture

### 🔄 Phase 1 (Voice Pipeline) - **IN PROGRESS**
- **Status:** Cleanup phase complete, ready for JVE integration
- **Next:** Implement Lean Jester Voice Engine (JVE)
- **Timeline:** 2-3 days for JVE implementation

📊 **Detailed Status:** See [JVCE_STATUS_2-15-2026.md](docs/jve/JVCE_STATUS_2-15-2026.md)

---

## Voice Pipeline - Lean JVE

The voice engine has been redesigned from the ground up using the **Lean Jester Voice Engine (JVE)**:

### What is JVE?
JVE is a lightweight, self-contained voice processing solution that provides:
- **TTS (Text-to-Speech)** - High-quality voice synthesis via Piper VITS
- **ASR (Speech Recognition)** - Accurate transcription via Whisper
- **VAD (Voice Activity Detection)** - Smart speech detection via Silero
- **Audio Processing** - Complete mel-spectrogram and feature extraction

### Why JVE?
Previous attempts at integrating Piper and Whisper separately led to:
- ❌ Complex dependency chains
- ❌ Missing components (phonemizer, VAD)
- ❌ Fragile build configurations
- ❌ ~500 lines of broken code

JVE solves this with:
- ✅ Single ONNX Runtime dependency
- ✅ All components included
- ✅ Proven architecture (4th iteration success)
- ✅ 2-3 day implementation timeline

📖 **Learn More:** [JVE Quick Start Guide](docs/jve/JVE_QUICK_START.md)

---

## Operational Modes

### Mode 1: Direct Control
Direct voice mapping to cockpit controls.
```
"Gear down" → Landing gear extends
"Master arm on" → Master arm switch enabled
"Flaps half" → Flaps set to 50%
```

### Mode 2: Semi-Automation
Multi-step procedures executed with one command.
```
"Rig for landing" → Gear down, flaps down, hook down, DLC armed
"Configure for bomb run" → Master arm on, bombs selected, sight mode set
```

### Mode 3: Information Query
Query aircraft state and mission data.
```
"What's our fuel state?" → "2,500 pounds remaining"
"Distance to target?" → "47 miles, bearing 320"
```

### Mode 4: Training Mode
Step-by-step instructional guidance.
```
"How do I fire a Maverick?" → Detailed procedure with pauses
```

### Mode 5: Crew Control
Direct control of WSO/RIO systems.
```
"Set radar to pulse-doppler" → Backseater adjusts radar mode
"Tune TACAN 74X" → Navigation system configured
```

### Mode 6: Crew Task Automation
Delegate complex tasks to your crew.
```
"Lock that bandit" → Crew acquires target and reports
"Hit that house with a Maverick" → Full weapon employment sequence
```

### Mode 7: Interactive Checklists
Structured procedures with confirmations.
```
You: "Give me the landing checklist"
Jester: "Gear?"
You: "Down and locked"
Jester: "Flaps?"
You: "Full down"
```

### Mode 8: Banter (Optional)
Context-aware immersive dialogue.
```
Jester: "That was a close one!"
Jester: "We're painting him good."
```

📖 **Full Details:** [JVCS Functionality Guide](docs/jve/JVCS_FINAL_FUNCTIONALITY_GUIDE.md)

---

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    Jester Application                        │
├─────────────────────────────────────────────────────────────┤
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐     │
│  │ Core         │  │ Conversation │  │ DCS-BIOS     │     │
│  │ Framework    │  │ & Intent     │  │ Integration  │     │
│  └──────────────┘  └──────────────┘  └──────────────┘     │
├─────────────────────────────────────────────────────────────┤
│              Lean Jester Voice Engine (JVE)                  │
│  ┌──────────┐  ┌──────────┐  ┌──────────┐  ┌──────────┐   │
│  │   TTS    │  │   ASR    │  │   VAD    │  │  Audio   │   │
│  │  (Piper) │  │(Whisper) │  │(Silero)  │  │Processing│   │
│  └──────────┘  └──────────┘  └──────────┘  └──────────┘   │
├─────────────────────────────────────────────────────────────┤
│                    Audio I/O (miniaudio)                     │
│         ┌──────────────┐    ┌──────────────┐               │
│         │  Microphone  │    │   Speakers   │               │
│         └──────────────┘    └──────────────┘               │
└─────────────────────────────────────────────────────────────┘
```

**Key Strengths:**
- ✅ Well-designed interfaces (ITTSEngine, IASREngine)
- ✅ Proper separation of concerns
- ✅ Thread-safe operations
- ✅ Configuration-driven design
- ✅ Extensible pattern matching
- ✅ Event-based communication

---

## Building

### Prerequisites
- **CMake 3.20+**
- **Visual Studio 2022/2026** (or GCC 11+ on Linux)
- **C++20 compiler**
- **Git**
- **2GB free disk space**

### Quick Build

```powershell
# Clone repository
git clone https://github.com/Matthew-Beasley/Disco
cd Disco

# Configure (Visual Studio)
cmake -B build -G "Visual Studio 18 2026" -A x64

# Or configure (Ninja)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --config Release

# Run
.\build\bin\JesterVoiceControlSystem.exe
```

### Build Options

```cmake
# Enable/disable subsystems
-DJESTER_BUILD_AUDIO=ON         # Audio subsystem (required)
-DJESTER_BUILD_TESTS=ON          # Test executables
-DJESTER_DOWNLOAD_MODELS=ON      # Auto-download AI models
-DJESTER_USE_GPU=OFF             # GPU acceleration (future)
```

---

## Project Structure

```
JesterVoiceControlSystem/
├── src/
│   ├── core/              # Application framework ✅
│   ├── audio/             # Audio I/O (miniaudio) ✅
│   ├── conversation/      # Intent & dialogue ✅
│   ├── dcs/               # DCS-BIOS integration ✅
│   ├── tts/               # TTS manager ✅
│   ├── asr/               # ASR manager ✅
│   ├── ui/                # Nuklear UI ⚠️
│   └── ai_monitor/        # Crew state tracking ⚠️
├── lean_jve/              # Voice engine (Phase 1) 🔜
├── tests/                 # Test executables
├── docs/
│   └── jve/              # Implementation plans ✅
├── data/
│   ├── config/           # Configuration files
│   └── patterns/         # Intent patterns
└── external/             # Third-party dependencies
```

**Legend:**
- ✅ Complete and functional
- ⚠️ Partially implemented
- 🔜 Coming in Phase 1

---

## Documentation

### Getting Started
- 📖 [JVE Quick Start Guide](docs/jve/JVE_QUICK_START.md) - Get voice working in 2-3 days
- 📊 [Current Status Report](docs/jve/JVCE_STATUS_2-15-2026.md) - Detailed analysis
- 📋 [Cleanup Checklist](docs/jve/CLEANUP_CHECKLIST.md) - Pre-JVE preparation tasks

### Implementation Plans
- 🗺️ [Master Plan (JVE Edition)](docs/jve/MASTER_PLAN_JVE_EDITION.md) - 18-week roadmap
- 🔧 [JVE Detailed Implementation](docs/jve/JVE_DETAILED_IMPLEMENTATION.md) - Step-by-step guide
- 🎯 [Functionality Guide](docs/jve/JVCS_FINAL_FUNCTIONALITY_GUIDE.md) - End-state vision

### Navigation
- 🧭 [Document Index](docs/jve/INDEX_AND_NAVIGATION.md) - Find what you need
- ⚡ [Quick Reference](docs/jve/QUICK_REFERENCE.md) - Key facts & metrics

---

## Development Phases

| Phase | Duration | Status | Milestone |
|-------|----------|--------|-----------|
| **0. Foundation** | 2 weeks | ✅ **Complete** | Core architecture |
| **1. Lean JVE** | 1 week | 🔄 **In Progress** | Voice I/O working |
| **2. Basic Commands** | 2 weeks | ⏳ **Planned** | First operational mode |
| **3. Conversation** | 2 weeks | ⏳ **Planned** | Interactive dialogue |
| **4. Sequences** | 2 weeks | ⏳ **Planned** | Multi-step automation |
| **5. Checklists** | 2 weeks | ⏳ **Planned** | Challenge-response |
| **6. Crew Commands** | 2 weeks | ⏳ **Planned** | Task delegation |
| **7. Training** | 2 weeks | ⏳ **Planned** | Q&A system |
| **8. F-14 Module** | 2 weeks | ⏳ **Planned** | Second aircraft |
| **9. Polish** | 1 week | ⏳ **Planned** | Production ready |
| **Total** | **18 weeks** | **11% Complete** | **v1.0 Release** |

**Current Phase:** Phase 1 preparation complete, JVE implementation next

---

## Testing

### Current Tests
```powershell
# Audio subsystem test
.\build\bin\test_miniaudio.exe

# Audio demo (input/output)
.\build\bin\audio_demo.exe

# ASR demo (mock for now)
.\build\bin\asr_demo.exe

# Conversation demo
.\build\bin\conversation_demo.exe

# DCS integration demo
.\build\bin\dcs_demo.exe

# AI monitor demo
.\build\bin\ai_monitor_demo.exe
```

### Coming in Phase 1
```powershell
# JVE TTS test
.\build\bin\test_jve_tts.exe

# JVE ASR test
.\build\bin\test_jve_asr.exe

# JVE full loop test (echo test)
.\build\bin\test_jve_full.exe
```

---

## Contributing

We welcome contributions! Here's how to get started:

### For Developers
1. Read [JVCE_STATUS_2-15-2026.md](docs/jve/JVCE_STATUS_2-15-2026.md) to understand current state
2. Check [MASTER_PLAN_JVE_EDITION.md](docs/jve/MASTER_PLAN_JVE_EDITION.md) for roadmap
3. Pick a task from the current phase
4. Submit a pull request

### For Aircraft Module Developers
1. Study existing F-4E control definitions
2. Create aircraft-specific patterns
3. Define control mappings
4. Add checklist definitions

### For Voice/ML Experts
1. Help optimize JVE performance
2. Improve ASR accuracy
3. Enhance TTS naturalness
4. Contribute voice models

---

## Technical Specs

### Performance Targets (Phase 1)
- **ASR Processing:** <200ms
- **TTS Generation:** <300ms
- **End-to-End Latency:** <500ms (voice in → DCS action)
- **Frame Rate Impact:** <5%
- **Memory Usage:** <500MB
- **Command Recognition:** >90% accuracy

### Supported Platforms
- ✅ **Windows 11** (primary)
- ✅ **Windows 10** (supported)
- 🔜 **Linux** (future)

### Dependencies
- **miniaudio** - Public domain audio library
- **ONNX Runtime** - ML inference (via JVE)
- **Nuklear** - Immediate-mode UI
- **nlohmann/json** - JSON parsing
- **DCS-BIOS** - Aircraft integration

---

## Why JVCS?

### For Immersion
- **Realistic Crew Interaction** - Talk to your RIO/WSO naturally
- **Military Procedures** - Authentic checklist execution
- **Contextual Banter** - Crew responds to situations

### For Convenience
- **Hands-Free Operation** - Keep hands on throttle and stick
- **Complex Procedures** - Multi-step automation
- **Quick Commands** - Faster than clicking in VR

### For Learning
- **Training Mode** - Step-by-step guidance
- **Interactive Help** - Ask questions anytime
- **Procedure Validation** - Ensure correct execution

---

## Roadmap

### Phase 1 (Current - Week 3)
- ✅ Remove broken Piper TTS code
- ✅ Clean up build system
- 🔄 Update documentation
- 🔜 Implement Lean JVE (2-3 days)

### Phase 2 (Weeks 4-5)
- Basic command mode (10-15 commands)
- F-4E aircraft module
- DCS-BIOS write capability
- Intent-to-action pipeline

### Phase 3-9 (Weeks 6-18)
- Advanced modes (automation, checklists, training)
- F-14 Tomcat module
- Polish and optimization
- Beta testing

### Post-1.0
- Additional aircraft modules
- Advanced language understanding
- Linux support
- Multiplayer coordination
- Hardware integration

---

## License

[Insert license information here]

---

## Acknowledgments

- **DCS-BIOS** - Aircraft integration framework
- **Piper** - TTS model architecture
- **Whisper** - ASR model
- **Silero** - VAD model
- **miniaudio** - Audio library
- **Nuklear** - UI framework

---

## Contact & Support

- **GitHub Issues:** [Report bugs or request features](https://github.com/Matthew-Beasley/JesterVoiceControlSystem/issues)
- **Discussions:** [Ask questions and share ideas](https://github.com/Matthew-Beasley/JesterVoiceControlSystem/discussions)
- **Documentation:** [docs/jve/](docs/jve/)

---

## Quick Links

- 🚀 [Getting Started](docs/jve/JVE_QUICK_START.md)
- 📊 [Current Status](docs/jve/JVCE_STATUS_2-15-2026.md)
- 🗺️ [Master Plan](docs/jve/MASTER_PLAN_JVE_EDITION.md)
- 🔧 [JVE Implementation](docs/jve/JVE_DETAILED_IMPLEMENTATION.md)
- 📖 [Full Documentation](docs/jve/INDEX_AND_NAVIGATION.md)

---

**Status:** Phase 0 Complete ✅ | Phase 1 Ready 🔄 | [See detailed status →](docs/jve/JVCE_STATUS_2-15-2026.md)
