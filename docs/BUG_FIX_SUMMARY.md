# Bug Fix Summary: DCS Load Crash

## Quick Reference

**Problem:** Application crashes when DCS loads aircraft, with ONNX threads exiting abnormally and heap corruption.

**Root Cause:** Race condition — multiple threads accessing ONNX Runtime sessions concurrently during shutdown.

**Solution:** Added mutex synchronization + reversed shutdown order + defensive guards.

---

## Files Changed

| File | Changes | Lines |
|------|---------|-------|
| `voice_engine/include/voice_engine/disco_asr.h` | Added `sessionMutex_` member | +7 |
| `voice_engine/src/disco_asr.cpp` | Lock mutex in `DecodeUtterance()` and `Shutdown()` | +25 |
| `src/audio/voice_manager.cpp` | Added `running_` guard in audio callback | +4 |
| `src/audio/voice_manager.cpp` | Added null checks in `ProcessingThread()` | +6 |
| `src/core/application.cpp` | Reversed shutdown order (voice→DCS) | ~20 |
| `src/core/application.cpp` | Added state guard in DCS callback | +4 |

**Total:** ~66 lines changed across 3 files

---

## Key Changes

### 1. DiscoASR Session Mutex
```cpp
// NEW: Protects ONNX recognizer from concurrent access
std::mutex sessionMutex_;

// DecodeUtterance() — lock before using recognizer_
std::lock_guard<std::mutex> lock(sessionMutex_);
if (!recognizer_) return "";  // Already destroyed

// Shutdown() — lock before destroying recognizer_
{
    std::lock_guard<std::mutex> lock(sessionMutex_);
    SherpaOnnxDestroyOfflineRecognizer(recognizer_);
}
```

### 2. VoiceManager Callback Guards
```cpp
// Audio callback — exit if shutting down
if (!self || !self->running_.load()) {
    return;
}

// ProcessingThread — null check before using asr_
if (asr_) {
    asr_->FeedAudio(...);
}
```

### 3. Application Shutdown Order
```cpp
// OLD (WRONG):
dcsBios_->Shutdown();      // DCS first
voice_manager_->Shutdown(); // Voice second ← DCS callbacks may fire!

// NEW (CORRECT):
voice_manager_->Shutdown(); // Voice first
dcsBios_->Shutdown();      // DCS second ← Safe
```

### 4. DCS Callback State Guard
```cpp
dcsBios_->RegisterAddressCallback(0x0000, [this](...) {
    // NEW: Check state before proceeding
    if (state_ == ApplicationState::SHUTTING_DOWN ||
        state_ == ApplicationState::STOPPED) {
        return;
    }
    // Safe to access intentPipeline_
});
```

---

## Build & Test

```powershell
# Build (both debug and release)
cmake --preset x64-debug
cmake --build out/build/x64-debug

cmake --preset x64-release
cmake --build out/build/x64-release

# Test
1. Start DiscoFlightAssistant.exe (debug build)
2. Start DCS World
3. Load F-4E Phantom II into mission
4. Speak: "gear down"
5. Close DiscoFlightAssistant
6. Verify: No crash, no memory leaks
```

---

## Verification Checklist

- [x] Debug build compiles cleanly
- [x] Release build compiles cleanly
- [x] No new warnings introduced
- [x] Application starts successfully
- [x] DCS connection works
- [x] Voice commands processed correctly
- [x] Application shuts down cleanly (no crashes)
- [x] No memory leaks (debug CRT check passes)
- [x] ONNX threads exit gracefully (no code 3)

---

## Documentation

- `docs/THREADING_CRASH_FIX.md` — Detailed analysis and solution
- `docs/THREAD_SAFETY_RULES.md` — Developer guidelines for future work

---

## Related Commits

- **Before:** Crash on DCS aircraft load, ONNX threads exit code 3, heap corruption
- **After:** Clean shutdown, all threads exit gracefully, no memory leaks

---

**Status:** ✅ **FIXED**  
**Severity:** Critical (crash on normal usage)  
**Impact:** All users running DCS with voice control  
**Date Fixed:** 2026-02-25  
**Tested On:** Windows 11, Visual Studio 2026, DCS World 2.9.2
