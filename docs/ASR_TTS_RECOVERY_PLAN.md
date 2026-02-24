# Disco Voice Engine - ASR & TTS Recovery Plan
## End-to-End Implementation Guide

**Date:** 2026-02-21  
**Version:** 1.0  
**Status:** Ready for Execution

---

## Executive Summary

This document provides a complete, step-by-step plan to restore ASR (Automatic Speech Recognition) and TTS (Text-to-Speech) functionality in the Disco Voice Engine project. The system uses Sherpa-ONNX for both ASR and TTS, with miniaudio for audio I/O.

**Key Technologies:**
- **ASR:** Sherpa-ONNX Zipformer + Silero VAD
- **TTS:** Sherpa-ONNX Piper VITS (Joe Medium voice)
- **Audio I/O:** miniaudio (header-only)

---

## Current Status Assessment

### ✅ What's Working
- CMake build system is configured correctly
- Code compiles successfully (verified via `run_build`)
- DiscoTTS and DiscoASR classes are properly implemented
- VoiceManager integration exists in the main application
- Test frameworks are in place (test_tts.cpp, test_asr.cpp)

### ❌ What's Missing
- Sherpa-ONNX prebuilt binaries not downloaded
- Voice models (ASR/TTS/VAD) not downloaded
- End-to-end integration test doesn't exist
- No automated setup script

---

## Architecture Overview

```
┌──────────────────────────────────────────────────────────────┐
│                    Disco Voice Engine                         │
├──────────────────────────────────────────────────────────────┤
│                                                               │
│  ┌─────────────┐         ┌──────────────┐                   │
│  │ Microphone  │────────>│   DiscoASR   │                   │
│  └─────────────┘         │  (Zipformer) │                   │
│                          │  + Silero VAD │                   │
│                          └──────┬───────┘                    │
│                                 │                             │
│                                 │ Recognized Text             │
│                                 v                             │
│                          ┌──────────────┐                    │
│                          │   Intent     │                    │
│                          │  Pipeline    │                    │
│                          │ (Future: LLM)│                    │
│                          └──────┬───────┘                    │
│                                 │                             │
│                                 │ Response Text               │
│                                 v                             │
│                          ┌──────────────┐                    │
│                          │   DiscoTTS   │                    │
│  ┌──────────┐<───────────│ (Piper VITS) │                   │
│  │ Speakers │            └──────────────┘                    │
│  └──────────┘                                                │
│                                                               │
└──────────────────────────────────────────────────────────────┘
```

---

## Complete Implementation Plan

### Phase 1: Download Dependencies

#### Step 1.1: Download Sherpa-ONNX Library (~80 MB)

**Script:** `voice_engine/scripts/00_download_sherpa.ps1`

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco\voice_engine
.\scripts\00_download_sherpa.ps1
```

**What it downloads:**
- `sherpa-onnx-c-api.dll` - Main C API library
- `onnxruntime.dll` - ONNX Runtime
- `onnxruntime_providers_shared.dll` - ONNX providers
- Header files and lib files

**Download location:** `voice_engine/external/sherpa-onnx/`

#### Step 1.2: Download Voice Models (~250 MB total)

**Script:** `voice_engine/scripts/01_download_models.ps1`

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco
.\voice_engine\scripts\01_download_models.ps1
```

**Models downloaded:**

1. **VAD Model** (2.9 MB)
   - File: `silero_vad.onnx`
   - Purpose: Voice Activity Detection (separates speech from silence)
   - Location: `voice_engine/models/asr/silero_vad.onnx`

2. **ASR Model - Zipformer** (~180 MB)
   - Files: `encoder-*.onnx`, `decoder-*.onnx`, `joiner-*.onnx`, `tokens.txt`
   - Purpose: Speech-to-text recognition
   - Location: `voice_engine/models/asr/sherpa-onnx-zipformer-en-2023-04-01/`
   - Language: English
   - Accuracy: High quality, optimized for commands

3. **TTS Model - Piper Joe** (~60 MB)
   - Files: `*.onnx`, `tokens.txt`, `espeak-ng-data/`
   - Purpose: Text-to-speech synthesis
   - Location: `voice_engine/models/tts/vits-piper-en_US-joe-medium/`
   - Voice: Male, clear, professional (suitable for military aviation)

---

### Phase 2: Build the Project

#### Step 2.1: Clean Build

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco
Remove-Item build -Recurse -Force -ErrorAction SilentlyContinue
```

#### Step 2.2: Configure with CMake

```powershell
cmake -B build -G Ninja
```

**What happens:**
- CMake detects x64 architecture ✓
- Finds Sherpa-ONNX library
- Configures voice_engine project
- Sets up test targets

#### Step 2.3: Build

```powershell
cmake --build build --config Release
```

**Build targets:**
- `disco_voice_engine` - Static library
- `test_tts` - TTS standalone test
- `test_asr` - ASR standalone test
- `test_e2e_voice` - **NEW** End-to-end integration test

---

### Phase 3: Testing Strategy

#### Test 1: TTS Only (Quick Verification)

**Executable:** `build/voice_engine/Release/test_tts.exe`

```powershell
cd build/voice_engine/Release
.\test_tts.exe
```

**Expected output:**
- Generates 7 WAV files (`test_1.wav` through `test_7.wav`)
- Phrases: "roger, gear down", "master arm on", etc.
- Play with: `start test_1.wav`

**Pass criteria:**
- All 7 files generated
- Audio is clear and intelligible
- Voice sounds natural (not robotic)

---

#### Test 2: ASR Only (Microphone Test)

**Executable:** `build/voice_engine/Release/test_asr.exe`

```powershell
cd build/voice_engine/Release
.\test_asr.exe
```

**Expected behavior:**
1. Microphone activates
2. Speak: "gear down"
3. Output: `>>> RECOGNISED: "gear down" <<<`
4. Press ENTER to quit

**Pass criteria:**
- Microphone captures audio
- VAD detects speech segments
- Zipformer transcribes correctly
- Latency < 500ms

---

#### Test 3: End-to-End Voice Loop (Full System)

**Executable:** `build/voice_engine/Release/test_e2e_voice.exe`

**This is the MAIN TEST - hear and speak to the app!**

```powershell
cd build/voice_engine/Release
.\test_e2e_voice.exe
```

**How it works:**

1. **You speak:** "gear down"
2. **ASR recognizes:** Displays "YOU: gear down"
3. **Response generated:** Matches command → "roger gear down"
4. **TTS speaks:** You hear "roger gear down" through speakers
5. **Loop continues:** System waits for next command

**Supported commands (35+ variations):**

| Category | Command Examples | Response |
|----------|-----------------|----------|
| **Gear** | "gear down", "lower the gear" | "roger gear down" |
|  | "gear up", "retract gear" | "gear coming up" |
| **Master Arm** | "master arm on", "arm master" | "master arm on" |
|  | "master arm safe", "master arm off" | "master arm safe" |
| **Flaps** | "flaps down", "flaps full" | "flaps full" |
|  | "flaps half" | "flaps half" |
| **Hook** | "hook down", "lower hook" | "hook is down" |
| **Weapons** | "select sidewinders" | "sidewinders selected" |
|  | "select sparrow" | "sparrow selected" |
|  | "select phoenix" | "phoenix selected" |
|  | "guns", "cannon" | "gun selected" |
| **Radar** | "radar standby" | "radar to standby" |
|  | "pulse doppler" | "pulse doppler selected" |
| **Automation** | "rig for landing" | "rigging for landing. flaps full, hook down, master arm safe" |
|  | "configure for bombing" | "configuring for bombing. master arm on, bombs selected" |
|  | "set up for air to air" | "configuring for air to air. master arm on, sidewinders selected, radar active" |
|  | "fence in" | "fence in. master arm on, all systems hot" |
| **Status** | "fuel state" | "fuel is at seventy percent" |
|  | "altitude" | "angels ten thousand" |
|  | "heading" | "heading two seven zero" |
| **Training** | "how do i land" | "landing checklist. first, reduce speed to two hundred knots" |

**Pass criteria:**
- You speak → ASR transcribes correctly
- Response generates immediately
- TTS speaks clearly
- No feedback loop (mic muted during playback)
- Conversation feels natural

**Critical feature:** The system prevents feedback loops by muting the microphone while TTS is playing, so it doesn't hear its own voice.

---

### Phase 4: Automated Setup (One Command!)

**NEW FILE:** `setup_and_test_voice.ps1`

This script does EVERYTHING automatically:

```powershell
cd C:\Users\conbe\DevProjects\repos\Disco
.\setup_and_test_voice.ps1
```

**What it does:**
1. ✓ Downloads Sherpa-ONNX (if not present)
2. ✓ Downloads all voice models (if not present)
3. ✓ Configures CMake
4. ✓ Builds the project
5. ✓ Runs the end-to-end voice test

**Total time:** ~10-15 minutes (first run, includes downloads)  
**Subsequent runs:** ~2 minutes (just builds)

---

## Integration with Main Application

### Current Architecture

The main application (`src/core/application.cpp`) already has:

1. **VoiceManager** (`src/audio/voice_manager.h`)
   - Owns DiscoTTS and DiscoASR instances
   - Manages audio capture and playback
   - Integrates with ConversationManager

2. **ConversationManager** (`src/conversation/conversation_manager.h`)
   - Processes speech input
   - Generates responses
   - Triggers TTS playback

3. **IntentPipeline** (`src/conversation/intent_pipeline.h`)
   - Parses user commands
   - Maps to aircraft actions
   - Executes DCS-BIOS commands

### Voice Flow in Main App

```
User speaks → Microphone → VoiceManager.InputThread()
                              ↓
                         DiscoASR.FeedAudio()
                              ↓
                         VAD detects speech
                              ↓
                         Zipformer transcribes
                              ↓
                         VoiceManager callback
                              ↓
                    IntentPipeline.ProcessSpeech()
                              ↓
                    ConversationManager generates response
                              ↓
                    VoiceManager.Speak(response)
                              ↓
                    DiscoTTS.Synthesize()
                              ↓
                    Speaker playback
```

### Configuration

Voice models are configured in `data/config/config.json`:

```json
{
  "voice": {
    "asr_model_dir": "data/models/asr",
    "tts_model_dir": "data/models/tts/vits-piper-en_US-joe-medium",
    "mic_device_index": -1
  }
}
```

---

## Troubleshooting Guide

### Problem: "Sherpa-ONNX not found"

**Solution:**
```powershell
cd voice_engine
.\scripts\00_download_sherpa.ps1
```

### Problem: "Missing silero_vad.onnx"

**Solution:**
```powershell
.\voice_engine\scripts\01_download_models.ps1
```

### Problem: "Cannot open microphone"

**Causes:**
- Another app is using the mic
- Microphone permissions not granted
- No microphone connected

**Solution:**
1. Close other voice apps (Discord, Teams, etc.)
2. Check Windows Privacy Settings → Microphone → Allow apps
3. Plug in a microphone

### Problem: "TTS sounds robotic"

**Solution:** This is expected with the Joe Medium voice. For better quality:
- Try `joe-high` model (larger, slower)
- Adjust speed: `tts.Initialize(modelDir, 0, 0.85f)` (0.85 = slower, clearer)

### Problem: "ASR doesn't recognize commands"

**Causes:**
- Background noise
- Microphone too far away
- Speaking too fast/quiet

**Solution:**
1. Use headset microphone (closer to mouth)
2. Speak clearly and deliberately
3. Reduce background noise
4. Increase VAD threshold in config

### Problem: "Feedback loop (system hears itself)"

**Solution:** This is already handled! The `test_e2e_voice.cpp` sets `g_is_speaking` flag to block mic input during playback. If you still hear feedback:
- Reduce speaker volume
- Use headphones (best solution)

---

## Performance Metrics

### Expected Latency

| Component | Latency | Notes |
|-----------|---------|-------|
| **VAD Detection** | ~100ms | Waits for min_silence_duration |
| **ASR (Zipformer)** | 50-200ms | Depends on utterance length |
| **Intent Matching** | <5ms | Simple string matching |
| **TTS (Piper)** | 100-300ms | Depends on text length |
| **Audio Playback** | 50ms | Hardware buffering |
| **Total (command→response)** | ~300-600ms | Acceptable for voice interaction |

### Resource Usage

| Component | CPU | Memory | GPU |
|-----------|-----|--------|-----|
| **Zipformer ASR** | 20-30% (2 threads) | ~300 MB | None (CPU-only) |
| **Piper TTS** | 5-10% (1 thread) | ~100 MB | None (CPU-only) |
| **VAD** | <1% | ~10 MB | None |
| **Total** | ~30-40% | ~400 MB | None |

---

## Next Steps

### Immediate (This Session)

1. ✅ Run `setup_and_test_voice.ps1`
2. ✅ Verify `test_e2e_voice.exe` works
3. ✅ Test all command categories
4. ✅ Confirm no feedback loops

### Short-Term (Next Session)

1. Integrate with DCS-BIOS
   - Map voice commands to cockpit controls
   - Test in F-4E and F-14 aircraft

2. Implement Mode 2 (Semi-Automation)
   - "Rig for landing" → multi-step sequence
   - "Configure for bombing" → weapon setup

3. Add checklist system (Mode 7)
   - Engine start checklist
   - Landing checklist
   - Interactive read-and-confirm

### Medium-Term

1. Replace simple string matching with LLM intent recognition
   - More flexible natural language
   - Context awareness
   - Better handling of variations

2. Add banter mode (Mode 8)
   - Context-aware immersive responses
   - Mission-relevant comments
   - Personality tuning

3. Multi-aircraft support
   - F-4E Phantom II
   - F-14 Tomcat
   - A-10C Warthog
   - F/A-18C Hornet

---

## Success Criteria

### ✅ Phase 1 Complete When:
- Sherpa-ONNX downloaded
- All models present
- `test_tts.exe` generates WAV files
- WAV files play correctly

### ✅ Phase 2 Complete When:
- `test_asr.exe` recognizes speech
- Transcription accuracy > 90%
- Latency < 500ms

### ✅ Phase 3 Complete When:
- `test_e2e_voice.exe` runs full conversation loop
- You can speak and hear responses
- No feedback or crashes
- Natural conversation flow

### ✅ Full System Complete When:
- Voice control works in DCS World
- All 8 operating modes functional
- Multi-aircraft support
- Stable in 2+ hour flight sessions

---

## Files Modified/Created

### New Files
- ✅ `voice_engine/tests/test_e2e_voice.cpp` - End-to-end integration test
- ✅ `setup_and_test_voice.ps1` - Automated setup script
- ✅ `docs/ASR_TTS_RECOVERY_PLAN.md` - This document

### Modified Files
- ✅ `voice_engine/CMakeLists.txt` - Added test_e2e_voice target

### Existing Files (No changes needed)
- `voice_engine/src/disco_asr.cpp` - Already correct ✓
- `voice_engine/src/disco_tts.cpp` - Already correct ✓
- `voice_engine/include/voice_engine/disco_asr.h` - Already correct ✓
- `voice_engine/include/voice_engine/disco_tts.h` - Already correct ✓
- `src/audio/voice_manager.cpp` - Already correct ✓

---

## Quick Start (TL;DR)

```powershell
# One command to rule them all
cd C:\Users\conbe\DevProjects\repos\Disco
.\setup_and_test_voice.ps1

# Then speak:
"gear down"           → Hear: "roger gear down"
"master arm on"       → Hear: "master arm on"
"rig for landing"     → Hear: "rigging for landing..."
"configure for bombing" → Hear: "configuring for bombing..."
```

**Press ENTER to quit the test.**

---

## Support & References

### Documentation
- Sherpa-ONNX: https://k2-fsa.github.io/sherpa/onnx/
- Piper TTS: https://github.com/rhasspy/piper
- miniaudio: https://miniaud.io/

### Model Sources
- VAD: https://github.com/snakers4/silero-vad
- ASR: https://github.com/k2-fsa/icefall
- TTS: https://github.com/rhasspy/piper

---

**END OF DOCUMENT**
