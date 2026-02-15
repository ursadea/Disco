# Jester Voice Engine - Quick Start Guide

**Goal:** Get voice working in 2-3 days  
**For:** Developers who want to jump straight in  
**Assumes:** Windows 11, Visual Studio 2022, basic C++ knowledge

---

## What You're Building

A voice-controlled DCS co-pilot that:
- Hears you speak → transcribes with Whisper
- Understands commands → parses intent
- Responds vocally → synthesizes with Piper TTS
- Controls aircraft → sends to DCS-BIOS

**All running offline, no cloud, no internet required.**

---

## Prerequisites (5 minutes)

### Must Have
- ✅ Windows 11 (or 10)
- ✅ Visual Studio 2022 (Community Edition is free)
- ✅ CMake 3.20+ ([download](https://cmake.org/download/))
- ✅ Git ([download](https://git-scm.com/))
- ✅ 2GB free disk space
- ✅ Microphone (any USB or built-in)
- ✅ Speakers or headphones

### Verify Installation

Open PowerShell and run:

```powershell
cmake --version  # Should show 3.20 or higher
git --version    # Should show git version 2.x
cl               # Should show MSVC (run from VS Developer Command Prompt)
```

If any command fails, install the missing tool.

---

## Day 1: TTS (2-4 hours)

### Step 1: Create Project (5 minutes)

```powershell
# Create project folder
New-Item -ItemType Directory -Path "C:\Projects\lean_jve"
Set-Location "C:\Projects\lean_jve"

# Create structure
$dirs = @(
    "include/lean_jve",
    "src",
    "tests",
    "external/onnxruntime",
    "external/miniaudio",
    "models/tts",
    "models/asr",
    "models/vad",
    "scripts"
)

foreach ($dir in $dirs) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}

Write-Host "✓ Project structure created" -ForegroundColor Green
```

### Step 2: Download Dependencies (30-60 minutes)

**Create: `scripts/download_all.ps1`**

Copy the download script from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Phase 1: Setup", Step 1.2)

Then run:

```powershell
.\scripts\download_all.ps1
```

**This downloads:**
- ONNX Runtime (~100MB)
- miniaudio (1 file)
- TTS model (~60MB)
- ASR model (~140MB)
- VAD model (~2MB)

**Expected output:**
```
[1/5] Downloading ONNX Runtime...
  ✓ ONNX Runtime downloaded
[2/5] Downloading miniaudio...
  ✓ miniaudio downloaded
...
All dependencies downloaded!
```

### Step 3: Create CMakeLists.txt (10 minutes)

**Create: `CMakeLists.txt`**

Copy the CMakeLists.txt from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Phase 1: Setup", Step 1.4)

### Step 4: Implement Phonemizer (45 minutes)

**Create: `include/lean_jve/phonemizer.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 3-4: Custom Phonemizer", Step 2.1)

**Create: `src/phonemizer.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 3-4: Custom Phonemizer", Step 2.2)

### Step 5: Implement TTS Engine (60 minutes)

**Create: `include/lean_jve/piper_tts_engine.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 5-6: TTS Engine", Step 3.1)

**Create: `src/piper_tts_engine.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 5-6: TTS Engine", Step 3.2)

### Step 6: Create TTS Test (15 minutes)

**Create: `tests/test_tts.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 7-8: TTS Testing", Step 4.1)

### Step 7: Build and Test (15 minutes)

```powershell
# Configure CMake
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build (this will take 1-2 minutes)
cmake --build build --config Release

# Run TTS test
.\build\Release\test_tts.exe
```

**Expected output:**
```
==================================
Lean JVE - TTS Test
==================================
Loading TTS model...
Loaded 150 phonemes
TTS model loaded successfully
Synthesizing: "Roger, gear down"
Generated 44100 audio samples
Duration: 2.0 seconds
✓ Generated audio
...
```

**🎉 SUCCESS:** You should see phoneme IDs printed and sample counts. Audio playback comes next (Day 2).

**Checkpoint:** If TTS test runs without crashes and shows audio generation, you're ready for Day 2!

---

## Day 2: ASR + Audio (3-5 hours)

### Step 1: Implement ASR Engine (90 minutes)

**Create: `include/lean_jve/whisper_asr_engine.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 1-3: ASR Engine", Step 5.1)

**Create: `src/whisper_asr_engine.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 1-3: ASR Engine", Step 5.2)

**Note:** The mel spectrogram is simplified. For production, you'll need a proper implementation.

### Step 2: Implement VAD (60 minutes)

**Create: `include/lean_jve/silero_vad.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 4-5: VAD", Step 6.1)

**Create: `src/silero_vad.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 4-5: VAD", Step 6.2)

### Step 3: Implement Audio Manager (90 minutes)

**Create: `include/lean_jve/audio_manager.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 6-8: Audio Manager", Step 7.1)

**Create: `src/audio_manager.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 6-8: Audio Manager", Step 7.2)

### Step 4: Build and Test (30 minutes)

```powershell
# Rebuild
cmake --build build --config Release

# Test ASR
.\build\Release\test_asr.exe
```

**Expected:**
1. "Ready! Speak into your microphone."
2. **Speak clearly for 5 seconds** (e.g., "Roger, gear down")
3. See: "Recording complete. Transcribing..."
4. See transcription (may be imperfect with simplified mel spectrogram)

**Checkpoint:** If you see any transcription output (even if not perfect), ASR is working!

---

## Day 3: Integration (2-4 hours)

### Step 1: Implement Main Voice Engine (90 minutes)

**Create: `include/lean_jve/lean_voice_engine.h`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 1-2: Main Voice Engine", Step 8.1)

**Create: `src/lean_voice_engine.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 1-2: Main Voice Engine", Step 8.2)

### Step 2: Create Full Loop Test (15 minutes)

**Create: `tests/test_full.cpp`**

Copy from `JVE_DETAILED_IMPLEMENTATION.md` (Section "Hour 3-4: Complete Testing", Step 9.2)

### Step 3: Build and Test Full Loop (30 minutes)

```powershell
# Rebuild
cmake --build build --config Release

# Test full loop (with audio playback!)
.\build\Release\test_full.exe
```

**Expected:**
1. "Listening... Speak into microphone."
2. **Say something** (e.g., "Gear down")
3. See: ">>> You said: 'gear down'"
4. **HEAR:** "You said: gear down" (synthesized voice)
5. Repeat!

**🎉 MASSIVE SUCCESS:** Voice loop is working end-to-end!

### Step 4: Integrate with Jester (60 minutes)

If you have the main Jester application:

**Update: `jester/CMakeLists.txt`**

```cmake
# Add JVE
add_subdirectory(lean_jve)

# Link to application
target_link_libraries(jester_app PRIVATE
    # ... existing ...
    lean_jve
)
```

**Update: `jester/src/core/application.cpp`**

```cpp
#include "lean_jve/lean_voice_engine.h"

class Application {
private:
    std::unique_ptr<LeanJVE::LeanVoiceEngine> voiceEngine_;
    
public:
    bool Initialize() {
        // ... existing initialization ...
        
        // Initialize voice engine
        voiceEngine_ = std::make_unique<LeanJVE::LeanVoiceEngine>();
        
        if (!voiceEngine_->Initialize("models")) {
            LOG_ERROR("Failed to initialize voice engine");
            return false;
        }
        
        // Set up transcript callback
        voiceEngine_->SetTranscriptCallback([this](const std::string& text) {
            // Forward to conversation manager
            conversationManager_->ProcessSpeech(text);
        });
        
        // Start listening
        voiceEngine_->StartListening();
        
        LOG_INFO("Voice engine ready");
        return true;
    }
    
    void HandleJesterResponse(const std::string& text) {
        // Make Jester speak
        voiceEngine_->Speak(text, false);
    }
    
    void Shutdown() {
        if (voiceEngine_) {
            voiceEngine_->Shutdown();
        }
        // ... existing shutdown ...
    }
};
```

**Build and Test:**

```powershell
cd jester
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release

# Launch DCS
# Then run:
.\build\Release\jester_app.exe
```

**Test in DCS:**
- Say "Gear down" → Jester: "Roger, gear down" → Gear extends
- Say "Radar on" → Jester: "Radar is up and tracking"
- Say "Weapons hot" → Jester: "Weapons hot"

---

## Troubleshooting

### Problem: "ONNX Runtime DLL not found"

**Fix:**
```powershell
copy external\onnxruntime\onnxruntime-win-x64-1.17.0\lib\onnxruntime.dll build\Release\
```

### Problem: TTS produces garbled audio

**Diagnosis:** Print phoneme IDs in `phonemizer.cpp`

**Likely fix:** Adjust BOS/EOS token IDs:
```cpp
// In phonemizer.cpp, try different values:
bosId_ = 0;  // Or try 1
eosId_ = 1;  // Or try 2
```

### Problem: ASR transcription is gibberish

**Cause:** Simplified mel spectrogram placeholder

**Fix:** Implement proper mel spectrogram or use Whisper's preprocessing library. For now, verify VAD is working:
```cpp
std::cout << "Speech probability: " << speechProb << std::endl;
```

### Problem: No audio output

**Fix:**
1. Check Windows audio settings
2. Verify speakers/headphones are connected
3. Check volume isn't muted
4. Try different audio device

### Problem: High latency (>2 seconds)

**Optimization:**
1. Use quantized models (smaller Whisper, lower-quality Piper)
2. Enable GPU acceleration (if you have CUDA)
3. Reduce VAD chunk size
4. Run in Release mode (not Debug)

---

## What You've Built

After 3 days, you have:

✅ **TTS Engine** - Piper VITS voice synthesis  
✅ **ASR Engine** - Whisper speech recognition  
✅ **VAD Engine** - Silero voice activity detection  
✅ **Audio I/O** - miniaudio capture and playback  
✅ **Unified API** - LeanVoiceEngine black box  
✅ **Tests** - TTS, ASR, full loop  
✅ **Integration** - Works with Jester application

**Total code:** ~1500 lines  
**Dependencies:** 2 (ONNX Runtime + miniaudio)  
**Models:** 3 (TTS, ASR, VAD)  
**Build complexity:** Low (prebuilt binaries)

---

## Next Steps

### Improve ASR (Week 4)
1. Implement proper mel spectrogram
2. Use Whisper tokenizer for decoding
3. Add noise cancellation
4. Tune VAD threshold

### Improve TTS (Week 4)
1. Fine-tune phoneme mapping
2. Test with more phrases
3. Add prosody control
4. Support multiple voices

### Optimize Performance (Week 5)
1. Profile with real workload
2. Enable GPU acceleration
3. Reduce latency targets
4. Minimize memory usage

### Add Features (Weeks 6+)
1. Wake word detection
2. Speaker identification
3. Emotion detection in voice
4. Multiple crew personalities

---

## File Checklist

After Day 3, you should have:

```
lean_jve/
├── CMakeLists.txt                    ✅
├── include/lean_jve/
│   ├── phonemizer.h                  ✅
│   ├── piper_tts_engine.h            ✅
│   ├── whisper_asr_engine.h          ✅
│   ├── silero_vad.h                  ✅
│   ├── audio_manager.h               ✅
│   └── lean_voice_engine.h           ✅
├── src/
│   ├── phonemizer.cpp                ✅
│   ├── piper_tts_engine.cpp          ✅
│   ├── whisper_asr_engine.cpp        ✅
│   ├── silero_vad.cpp                ✅
│   ├── audio_manager.cpp             ✅
│   └── lean_voice_engine.cpp         ✅
├── tests/
│   ├── test_tts.cpp                  ✅
│   ├── test_asr.cpp                  ✅
│   └── test_full.cpp                 ✅
├── external/
│   ├── onnxruntime/                  ✅ (downloaded)
│   └── miniaudio/miniaudio.h         ✅ (downloaded)
├── models/
│   ├── tts/
│   │   ├── en_US-lessac-medium.onnx  ✅
│   │   └── *.onnx.json               ✅
│   ├── asr/
│   │   └── whisper-base.onnx         ✅
│   └── vad/
│       └── silero_vad.onnx           ✅
└── scripts/
    └── download_all.ps1              ✅
```

---

## Success Criteria

You're ready to move on when:

- [ ] `test_tts.exe` generates audio samples
- [ ] `test_asr.exe` transcribes your speech
- [ ] `test_full.exe` echoes back what you say
- [ ] You hear synthesized voice output
- [ ] No crashes or ONNX errors
- [ ] Latency is acceptable (<2 seconds)

---

## Getting Help

If you get stuck:

1. **Check JVE_DETAILED_IMPLEMENTATION.md** for detailed explanations
2. **Check MASTER_PLAN_JVE_EDITION.md** for big-picture context
3. **Enable debug logging** to see what's happening
4. **Test components in isolation** (TTS, ASR, VAD separately)
5. **Print intermediate values** (phoneme IDs, audio buffer sizes, etc.)

---

## Common Gotchas

### CMake Configuration Fails

**Cause:** ONNX Runtime not found

**Fix:**
```powershell
# Verify path exists
Test-Path "external/onnxruntime/onnxruntime-win-x64-1.17.0"

# If false, re-run download script
.\scripts\download_all.ps1
```

### Build Fails with Linker Errors

**Cause:** Wrong architecture (x86 instead of x64)

**Fix:**
```powershell
# Always specify -A x64
cmake -B build -G "Visual Studio 17 2022" -A x64
```

### Test Crashes Immediately

**Cause:** Missing DLL

**Fix:**
```powershell
# Copy DLL manually
copy external\onnxruntime\onnxruntime-win-x64-1.17.0\lib\onnxruntime.dll build\Release\
```

---

## Timeline Recap

| Day | Hours | Milestone |
|-----|-------|-----------|
| 1 | 2-4 | TTS working (audio generation) |
| 2 | 3-5 | ASR working (transcription) |
| 3 | 2-4 | Full loop working (voice I/O) |
| **Total** | **7-13** | **Voice engine complete** |

**Then:** Integrate with Jester application (Week 4+)

---

## You're Ready!

You now have:
- ✅ A working voice engine
- ✅ Offline TTS and ASR
- ✅ Clean API for integration
- ✅ Minimal dependencies
- ✅ Proven architecture

**Go build something awesome!** 🚀

---

**Document Version:** 1.0  
**Last Updated:** February 14, 2026  
**For:** Lean JVE Quick Start  
**See Also:** JVE_DETAILED_IMPLEMENTATION.md, MASTER_PLAN_JVE_EDITION.md
