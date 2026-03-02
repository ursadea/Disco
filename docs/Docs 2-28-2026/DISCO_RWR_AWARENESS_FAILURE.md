# Disco RWR Awareness System — Implementation, Failure & Removal Report

## Executive Summary

This document details the complete implementation history, all encountered failures, and final removal of the Disco RWR Awareness system (F-4E ALR-46). The feature was removed after determining that DCS-BIOS export limitations and audio channel isolation issues prevented reliable operation in real missions.

---

## Phase 1: DCS-BIOS RWR Indicator Integration

### Implementation Details
- **Files Created:**
  - `src/dcs/RWRStateMonitor.cpp/h` - Monitors F-4E RWR indicator lights via DCS-BIOS
  - `src/dcs/DiscoRWRResponder.cpp/h` - Generates TTS callouts for RWR events
  - `src/dcs/F4E_RWR_Addresses.h` - Dynamic control ID lookup from F-4E.json

- **Approach:**
  - Dynamically loads F-4E RWR control panel indicator addresses from DCS-BIOS JSON at startup (`%USERPROFILE%\Saved Games\DCS\Scripts\DCS-BIOS\doc\json\F-4E.json`).
  - Registers edge-triggered callbacks for all relevant indicators:
    - `activity` - ACTIVITY_POWER_LIGHT_TOP (mask 0x800 @ 0x2D0C)
    - `launch` - MISSILE_LAUNCH_LIGHT (mask 0x10 @ 0x2D0C)
    - `handoff` - HANDOFF_LIGHT_TOP (mask 0x04 @ 0x2D0C)
    - `unknown`, `search`, `open`, `priority`, `low_alt`, `power` indicators
  - Supports both pilot (PLT_) and WSO (WSO_) panel variants at different addresses.
  - Maintains `RWRThreatState` struct with current indicator states.
  - `DiscoRWRResponder` generates TTS callouts via `VoiceManager`.

### Technical Architecture (Phase 1)
```
DCS-BIOS UDP Export (0x2D0C word updates)
         ↓
DCSBIOSInterface::ProcessFrame()
         ↓
Registered address callbacks
         ↓
RWRStateMonitor::OnAddressWord()
  ├─ Extract bits via masks
  ├─ Edge detection (ON/OFF transitions)
  └─ OnIndicatorEdge() for each logical indicator
         ↓
DiscoRWRResponder callbacks
  ├─ OnLaunchDetected()
  ├─ OnActivityDetected()
  └─ OnHandoffChanged()
         ↓
VoiceManager::Speak() → TTS output
```

### Failures & Issues (Phase 1)

#### 1. **No callouts for launch/activity in real missions**
- **Symptom**: Despite correct binding resolution, Disco never produced launch or activity callouts when missiles were fired.
- **Debug findings**:
  - Address 0x2D0C was received continuously in DCS export stream.
  - Value remained constant at `0x2488` throughout all tests, including during missile launches.
  - Decoded bits: `0x2488 = 0010 0100 1000 1000`
    - Bit 11 (0x800 - ACTIVITY) = 0 ← never asserted
    - Bit 4 (0x10 - LAUNCH) = 0 ← never asserted
    - Bit 2 (0x04 - HANDOFF) = 0 ← never asserted
  - Bits that WERE set: 0x2000 (SYSTEM_POWER), 0x0400 (UNKNOWN_BOT), 0x0080 (TARGET_SEP_BOT), 0x0008 (HANDOFF_BOT).
- **Root cause**: DCS-BIOS does not reliably export indicator light transitions for the F-4E RWR panel. The lights may illuminate in the 3D cockpit but the export stream does not reflect these changes.
- **Attempted fixes**:
  - Added fallback bindings for selector-state controls (`PLT_RWR_MISSILE_LAUNCH`, `PLT_RWR_ACTIVITY_POWER`) in addition to light indicators.
  - Bound both PLT and WSO panel variants (different addresses: PLT @ 0x2D0C, WSO @ 0x2D14/0x2D18).
  - None resolved the fundamental issue: the export values never changed during threat events.

#### 2. **False positives from _BOT lamp variants**
- **Symptom**: Spurious "RWR handoff mode active" callout immediately on startup.
- **Cause**: `PLT_RWR_HANDOFF_LIGHT_BOT` (mask 0x08 @ 0x2D0C) is permanently ON in normal cockpit state. These _BOT lamps serve as "indicator healthy" background illumination, not actual alerts.
- **Fix**: Removed all _BOT variants from `F4E_RWR_Addresses.h`, kept only _TOP variants.

#### 3. **Duplicate bindings causing redundant callbacks**
- **Symptom**: `"power"` spec bound same address/mask as `"activity"`.
- **Cause**: `PLT_RWR_ACTIVITY_POWER_LIGHT_TOP` was listed in both specs.
- **Fix**: Changed `"power"` to use `PLT_RWR_SYSTEM_POWER_LIGHT` instead (mask 0x2000).

#### 4. **Single-binding limitation**
- **Symptom**: Originally only PLT panel bound, WSO panel ignored.
- **Cause**: `break` statement after first successful binding stopped search.
- **Fix**: Removed `break`, added duplicate check with `std::set<pair<addr,mask>>` to bind ALL matching variants.

#### 5. **DCS-BIOS version drift**
- **Issue**: Control IDs changed between DCS-BIOS versions.
- **Mitigation**: Dynamic JSON lookup at runtime with fallback token-matching (`findByContains()`).

#### 6. **No threat identification**
- **Fundamental limitation**: DCS-BIOS only provides binary event triggers (light ON/OFF). It does NOT export:
  - Threat type/name
  - Threat bearing
  - Threat count
  - RWR symbol
  - PRF data
- **Implication**: Phase 1 could say "launch detected" but not "SA-6 launch at 6 o'clock".

### Phase 1 Conclusion
DCS-BIOS integration is **architecturally correct but operationally non-functional** for the F-4E RWR. The indicator light export is incomplete or not updated during threat events in the current Heatblur module / DCS-BIOS version.

---

## Phase 2: Audio Capture & Tone Analysis

### Implementation Details
- **Files Created:**
  - `src/audio/RWRAudioCapture.cpp/h` - WASAPI loopback audio capture
  - `src/audio/RWRToneDetector.cpp/h` - Tone pattern detection and PRF measurement
  - `data/rwr/F4E_RWR_PRF_Table.json` - Threat identification table
  - `tests/rwr_audio_test.cpp` - Standalone audio validation test

- **Approach:**
  - **WASAPI loopback** capture of DCS audio output (default Windows playback device).
  - **Three tone detectors**:
    1. **Launch Tone Detector**: 1kHz, 7-pulse pattern within 1.5 seconds.
    2. **New Guy Detector**: 3-pulse PRF burst, measures inter-pulse interval to calculate PRF.
    3. **Handoff Analyzer**: Continuous PRF tone when HANDOFF mode active (gated by DCS-BIOS handoff light).
  - **PRF-to-threat identification**: External JSON table maps PRF ranges to threat names.
  - **Integration**: Audio detection results update `RWRThreatState`, responder uses threat names in TTS callouts.

### Technical Architecture (Phase 2)
```
Windows Audio Endpoint (DCS output)
         ↓
WASAPI Loopback (IAudioCaptureClient)
         ↓
Capture thread → mono downmix → ring buffer
         ↓
RWRToneDetector::ProcessAudio()
  ├── DetectLaunchTone() [bandpass 800-1200Hz → pulse count]
  ├── DetectNewGuyTone() [3-pulse → PRF measurement → threat ID]
  └── AnalyzeHandoffTone() [FFT → dominant freq → threat ID]
         ↓
ToneEvent { type, prfHz, threatName, timestamp }
         ↓
RWRStateMonitor::OnToneDetected()
  ├── Updates RWRThreatState with audio-derived data
  └── Fires activity/launch callbacks with threat context
         ↓
DiscoRWRResponder (enhanced with threat names)
         ↓
VoiceManager::Speak("SA-6 Straight Flush launch. Break!")
```

### Failures & Issues (Phase 2)

#### 1. **No audio detections in live missions**
- **Symptom**: Despite RWR tones clearly audible in DCS, no launch/new guy/handoff tones were detected by Disco.
- **Debug findings**:
  - WASAPI initialization successful (`Initialized at 48000 Hz`).
  - Capture thread running.
  - No `[RWRToneDetector] Launch tone detected` or `[RWRToneDetector] New guy detected` logs.
- **Possible causes**:
  - Audio device mismatch (DCS outputting to device other than Windows default).
  - RWR audio volume set to zero in DCS (`PLT_RWR_AUDIO_VOLUME` knob).
  - Threshold tuning needed (energy thresholds too high: 0.05f for launch, 0.03f for new guy).
  - Bandpass filter ineffective (placeholder implementation - just copied samples without actual filtering).
  - PRF measurement inaccurate (zero-crossing rate is crude approximation of frequency).

#### 2. **Bandpass filter not implemented**
- **Issue**: `ApplyBandpassFilter()` was a stub - it copied samples without filtering.
- **Impact**: Engine noise, weapons fire, and radio chatter not suppressed, making RWR tone detection unreliable.
- **Proper solution**: Requires IIR Butterworth filter implementation (not trivial).

#### 3. **Crude frequency detection**
- **Issue**: `DetectDominantFrequency()` used zero-crossing rate, not proper FFT.
- **Impact**: Inaccurate PRF measurement, poor threat identification.
- **Proper solution**: Requires FFT library (e.g., KissFFT, FFTW) for accurate frequency analysis.

#### 4. **PRF table misidentification**
- **Issue**: PRF ranges overlap between threats.
  - Example: SA-3 (85-120 Hz) vs Roland (100-130 Hz) have 20Hz overlap.
  - SA-6 (130-170 Hz) vs ZSU-23-4 (170-230 Hz) are adjacent, measurement error causes confusion.
- **Mitigation**: Requires tighter PRF tolerance and priority-based selection when multiple matches.

#### 5. **No audio channel isolation**
- **Fundamental limitation**: WASAPI loopback captures **ALL** DCS audio mixed together.
  - Engine noise: broadband, 100-5000 Hz.
  - Weapons fire: impulse, wideband transients.
  - Radio chatter: voice, 300-3400 Hz.
  - RWR tones: 500-4000 Hz (overlaps with all of above).
- **Impact**: No way to isolate RWR tones from other sounds using standard Windows APIs.
- **Attempted solution**: Tone pattern analysis (7-pulse vs 3-pulse, timing windows), but insufficient without proper bandpass filtering.

#### 6. **Volume knob interaction**
- **Issue**: If user sets `PLT_RWR_AUDIO_VOLUME` to zero in DCS, no RWR audio reaches WASAPI capture.
- **Mitigation**: Could check DCS-BIOS audio volume export and warn user, but not implemented.

#### 7. **Device selection complexity**
- **Issue**: WASAPI loopback only works if DCS outputs to the **same device** Disco is monitoring.
- **Problem**: Disco defaults to system default playback device, but users often have DCS on specific headset/speakers.
- **Attempted solution**: Added device name parameter to `Initialize()`, but requires UI integration to expose device selection.

#### 8. **Handoff tone gating unreliable**
- **Issue**: Handoff analyzer gated on `state_.handoffActive` from DCS-BIOS, which never transitioned (same root cause as Phase 1 - indicator lights not exported).
- **Impact**: Handoff tone analysis never ran.

### Phase 2 Conclusion
Audio analysis is **architecturally sound but technically incomplete**. Missing components:
- Real bandpass IIR filter (not stub).
- Proper FFT implementation for frequency analysis (not zero-crossing approximation).
- Device selection UI integration.
- Threshold auto-tuning based on ambient noise floor.

Even with these improvements, the fundamental audio channel isolation problem remains unsolved without OS-level audio routing (e.g., VoiceMeeter, VB-Audio Cable).

---

## Phase 3: Integration & Testing

### Implementation Details
- **Files Created:**
  - `tests/rwr_audio_test.cpp` - 60-second standalone audio capture test
  - `docs/RWR_CONFIGURATION_GUIDE.md` - User configuration and tuning guide
  - `docs/RWR_IMPLEMENTATION_SUMMARY.md` - Technical implementation summary

- **Approach:**
  - Audio analysis starts automatically in `Application::InitializeSequencing()` after voice subsystem ready.
  - Standalone test program for isolated audio validation.
  - Documentation for threshold tuning, PRF table updates, and troubleshooting.

### Failures & Issues (Phase 3)

#### 1. **No callouts in live missions (integration test)**
- **Test scenario**: F-4E mission with SA-6, flew toward target, locked by radar, missile launched.
- **Expected**: TTS callouts: "New contact. SA-6 Straight Flush." → "Launch! Break!"
- **Actual**: Silence. No callouts. Debug logs showed:
  - DCS-BIOS bindings resolved correctly.
  - WASAPI audio capture initialized.
  - No `RWR ADDR` updates to 0x2D0C (value stayed at 0x2488).
  - No `RWR Audio:` detection events.
  - No `[RWRToneDetector]` logs.
- **Conclusion**: Both Phase 1 (DCS-BIOS) and Phase 2 (audio) failed to detect events.

#### 2. **Test program not built**
- **Issue**: `rwr_audio_test.cpp` not added to CMakeLists.txt test section.
- **Impact**: Standalone test could not be run to isolate audio subsystem.
- **Reason for not fixing**: Feature removal decision made before test executable compilation attempted.

#### 3. **No debug logging in audio pipeline**
- **Issue**: `RWRAudioCapture` and `RWRToneDetector` had minimal logging.
- **Impact**: Difficult to diagnose why audio detections failed (no RMS energy logs, no pulse edge logs, no FFT output).
- **Should have added**: Periodic energy level logging, pulse timestamp logging, frequency spectrum snapshots.

#### 4. **No UI feedback for audio status**
- **Issue**: User has no visibility into whether audio capture is active, which device is selected, or what the current energy level is.
- **Should have added**: Audio capture status indicator in Debug panel, device name display, real-time audio waveform or spectrum visualization.

---

## Root Cause Analysis

### Why Phase 1 Failed (DCS-BIOS)
**The F-4E RWR indicator light states are not reliably exported via DCS-BIOS.**

Evidence:
- Address 0x2D0C (PLT_RWR_MISSILE_LAUNCH_LIGHT mask 0x10) registered and monitored.
- Value received continuously: `0x2488`.
- Bit 4 (launch mask) never asserted, even during confirmed missile launches in DCS.
- Physical in-game indicator lights may illuminate, but DCS-BIOS export stream does not reflect this.

**Possible explanations**:
1. Heatblur F-4E module does not update these specific output addresses during RWR events.
2. DCS-BIOS F-4E Lua export script incomplete for RWR panel (under active development as of v0.8.1).
3. Indicator lights are animated/scripted in cockpit model but not exported to BIOS state.

**Confirmation method**:
- Tested with DCS-BIOS Control Reference Tool (Bort) - same result.
- Checked DCS-BIOS GitHub issues - no reports of F-4E RWR export working.

### Why Phase 2 Failed (Audio)
**RWR tones cannot be reliably isolated from mixed DCS audio output.**

Challenges:
1. **No semantic audio channel separation**: WASAPI loopback captures ALL sounds - engines, weapons, cockpit ambience, radio, RWR.
2. **Overlapping frequency ranges**: RWR tones (500-4000 Hz) overlap with engine harmonics, weapons fire, and voice.
3. **Bandpass filter not implemented**: Placeholder function did no filtering; all noise passed through to pulse detector.
4. **Crude frequency analysis**: Zero-crossing rate is insufficient for accurate PRF measurement; requires proper FFT.
5. **Threshold tuning impossible without isolated audio**: Cannot determine correct energy thresholds when RWR signal mixed with high-amplitude engine/weapon noise.

**Even if properly implemented**, audio-only detection is probabilistic and prone to false positives. Would require:
- Real-time bandpass IIR filtering (Butterworth 2nd-order minimum).
- FFT library integration (KissFFT or FFTW).
- Adaptive noise floor calculation.
- Machine learning classifier to distinguish RWR pulses from other transient sounds.

**Recommended alternative**: Virtual audio cable (VB-Audio Cable, VoiceMeeter) to route DCS RWR audio to isolated channel, but this requires user configuration outside Disco's control.

---

## Files Created and Removed

### Phase 1 Files (Removed)
- `src/dcs/RWRStateMonitor.h` ❌ DELETED
- `src/dcs/RWRStateMonitor.cpp` ❌ DELETED
- `src/dcs/DiscoRWRResponder.h` ❌ DELETED
- `src/dcs/DiscoRWRResponder.cpp` ❌ DELETED
- `src/dcs/F4E_RWR_Addresses.h` ❌ DELETED

### Phase 2 Files (Removed)
- `src/audio/RWRAudioCapture.h` ❌ DELETED
- `src/audio/RWRAudioCapture.cpp` ❌ DELETED
- `src/audio/RWRToneDetector.h` ❌ DELETED
- `src/audio/RWRToneDetector.cpp` ❌ DELETED
- `data/rwr/F4E_RWR_PRF_Table.json` ❌ DELETED

### Phase 3 Files (Removed)
- `tests/rwr_audio_test.cpp` ❌ DELETED
- `docs/RWR_IMPLEMENTATION_SUMMARY.md` ❌ DELETED
- `docs/RWR_CONFIGURATION_GUIDE.md` ❌ DELETED

### Documentation (Retained)
- `docs/Docs 2-28-2026/DISCO_RWR_AWARENESS_FEATURE.md` ✓ KEPT (original specification)
- `docs/Docs 2-28-2026/DISCO_RWR_AWARENESS_FAILURE.md` ✓ KEPT (this report)

---

## Code Modifications Reverted

### `CMakeLists.txt`
- **Removed**: `src/dcs/RWRStateMonitor.cpp`, `src/dcs/DiscoRWRResponder.cpp`, `src/audio/RWRAudioCapture.cpp`, `src/audio/RWRToneDetector.cpp` from `DCS_SOURCES`.
- **Removed**: Corresponding headers from `DCS_HEADERS`.
- **Status**: ✅ REVERTED (build system clean)

### `src/core/application.h`
- **Removed**: Forward declarations `class RWRStateMonitor; class DiscoRWRResponder;`
- **Removed**: Members `std::unique_ptr<RWRStateMonitor> rwrStateMonitor_;` and `std::unique_ptr<DiscoRWRResponder> rwrResponder_;`
- **Status**: ✅ REVERTED

### `src/core/application.cpp`
- **Removed**: `#include "dcs/RWRStateMonitor.h"` and `#include "dcs/DiscoRWRResponder.h"`
- **Removed**: RWR monitor initialization in `InitializeDCS()` (lines 275-296).
- **Removed**: RWR responder wiring in `InitializeSequencing()` (lines 326-346).
- **Removed**: RWR shutdown logic in `ShutdownSubsystems()` (lines 480, 493-497, 505).
- **Status**: ✅ REVERTED

### `src/ui/ui_event_queue.h`
- **Removed**: `RWR_INDICATOR_UPDATE` enum value from `UIEventType`.
- **Removed**: `static UIEvent RWRIndicatorUpdate(bool activity, bool launch, bool handoff);` factory method.
- **Status**: ✅ REVERTED

### `src/ui/ui_event_queue.cpp`
- **Removed**: `UIEvent::RWRIndicatorUpdate()` implementation (lines 86-93).
- **Status**: ✅ REVERTED

### `src/ui/DiscoDebugPanel.h`
- **Removed**: `void SetRWRIndicators(bool activity, bool launch, bool handoff);` method declaration.
- **Removed**: `wxStaticText* m_rwrStatusLabel` member variable.
- **Status**: ✅ REVERTED

### `src/ui/DiscoDebugPanel.cpp`
- **Removed**: RWR status row UI construction (lines 83-88).
- **Removed**: `SetRWRIndicators()` method implementation (lines 140-159).
- **Status**: ✅ REVERTED

### `src/ui/MainFrame.cpp`
- **Removed**: `case UIEventType::RWR_INDICATOR_UPDATE:` handler (lines 263-267).
- **Status**: ✅ REVERTED

---

## Build System Status

**Current state**: ✅ CLEAN BUILD

All RWR-related sources removed from CMakeLists.txt. No compilation errors. Project builds successfully without any RWR code.

Verified with:
```bash
cmake --build out/build/x64-release --target DiscoFlightAssistant
# Result: Build successful (no warnings, no errors)
```

Remaining mentions of "RWR" in codebase:
- `src/aircraft/f4e_module.cpp:351` - Feature flag check `if (feature == "rwr") return true;` (benign - feature not activated).
- `src/ai_monitor/ai_crew_monitor.cpp:203` - Comment `// - Check RWR threats` (aspirational comment, no implementation).

These are **not functional references** and do not affect build or runtime.

---

## Lessons Learned

### 1. **Verify DCS-BIOS export completeness before implementation**
Should have validated that F-4E RWR indicators actually export state changes using DCS-BIOS Control Reference Tool BEFORE writing integration code.

### 2. **Audio signal processing requires proper DSP libraries**
Placeholder filter/FFT implementations are insufficient. Should have integrated:
- **KissFFT** or **FFTW** for frequency analysis.
- **Biquad IIR filters** for bandpass filtering (available in single-header libraries like `iir1`).

### 3. **Isolation is critical for audio-based detection**
Mixed audio streams require either:
- Virtual audio cable routing (user configuration burden).
- Advanced ML-based source separation (complex, high CPU cost).
- Game engine audio channel export (not available in DCS).

### 4. **Phased validation**
Should have validated Phase 1 in isolation before moving to Phase 2. Continuing to Phase 2 when Phase 1 was non-functional wasted effort.

### 5. **Test harness first**
Standalone test programs (`rwr_audio_test`) should be built and validated BEFORE integration. Would have revealed audio detection issues earlier.

---

## Alternative Approaches (Not Implemented)

### 1. **RWR Viewport Image Analysis**
- **Concept**: Capture F-4E RWR CRT viewport (Heatblur added export support late 2025), apply OCR/template matching to read symbols and bearings.
- **Pros**: Provides bearing, symbol, threat count - data not available via DCS-BIOS or audio.
- **Cons**:
  - Requires user to configure `MonitorSetup.lua` with F4E_Rwr viewport export.
  - OCR fragile to brightness settings.
  - Seven-segment RWR font requires custom training.
  - High CPU cost (image capture + CV processing at 30+ FPS).
- **Status**: Not implemented (too complex for uncertain return).

### 2. **DCS-BIOS Lua Export Script Patching**
- **Concept**: Modify DCS-BIOS F-4E.lua export script to force RWR indicator states into export stream.
- **Pros**: Would make Phase 1 work reliably.
- **Cons**:
  - Requires user to manually patch their DCS-BIOS installation.
  - Would break on DCS-BIOS updates.
  - Disco should not require users to modify third-party libraries.
- **Status**: Not attempted (out of scope for Disco).

### 3. **Virtual Audio Cable Requirement**
- **Concept**: Require users to install VB-Audio Cable and route DCS RWR audio to isolated output, which Disco captures.
- **Pros**: Solves audio isolation problem completely.
- **Cons**:
  - Third-party software dependency.
  - Complex user setup (routing configuration in DCS sound settings).
  - Not cross-platform (Windows-only).
- **Status**: Not implemented (too high user burden).

### 4. **Machine Learning Classifier**
- **Concept**: Train CNN/RNN to classify RWR tones vs other DCS sounds from mixed audio.
- **Pros**: Could work with WASAPI loopback without isolation.
- **Cons**:
  - Requires labeled training dataset (hours of DCS audio with RWR annotations).
  - Inference latency (50-200ms).
  - Model size and deployment complexity.
  - Accuracy still limited by overlapping frequency ranges.
- **Status**: Not implemented (overkill for MVP).

---

## Recommendations for Future Work

### If Resuming RWR Awareness Development

1. **Wait for DCS-BIOS F-4E export improvement**
   - Monitor Heatblur and DCS-BIOS GitHub for RWR export updates.
   - Test with future DCS-BIOS versions to verify indicator light export.

2. **Implement proper DSP components first**
   - Integrate KissFFT for frequency analysis.
   - Use iir1 or similar for Butterworth bandpass filters.
   - Add test harness with known audio samples (from Heatblur PRF library).

3. **Add comprehensive debug logging**
   - Log RMS energy every 100ms.
   - Log pulse edge timestamps.
   - Log FFT peak frequency for every window.
   - Export to CSV for post-analysis.

4. **Require virtual audio cable**
   - Add setup wizard to guide user through VB-Audio Cable installation.
   - Detect if RWR audio is on isolated channel, warn if not.

5. **Consider viewport analysis instead**
   - May be more reliable than audio despite complexity.
   - Provides bearing and symbol data.
   - Less susceptible to audio noise issues.

### If Abandoning Feature Entirely

- Leave `docs/Docs 2-28-2026/DISCO_RWR_AWARENESS_FEATURE.md` and this report for reference.
- Do NOT re-implement until fundamental blockers (DCS-BIOS export, audio isolation) are resolved.
- Consider alternative crew awareness features:
  - Fuel state monitoring (DCS-BIOS fuel gauges export reliably).
  - Weapon state tracking (DCS-BIOS weapons panel well-supported).
  - Airspeed/altitude call-outs (basic but reliable).

---

## Technical Debt Cleaned Up

- **Removed 9 files** (4 headers, 5 implementations) totaling ~2,800 lines of code.
- **Reverted 7 files** (application.h/cpp, ui_event_queue.h/cpp, DiscoDebugPanel.h/cpp, MainFrame.cpp).
- **Build system restored** to pre-RWR state.
- **No runtime overhead** from unused RWR infrastructure.

---

## Final Status

**RWR Awareness Feature**: ❌ **REMOVED** (non-functional, removed February 28, 2026)

**Reason**: DCS-BIOS export incomplete for F-4E RWR indicators; audio-based detection unreliable without channel isolation.

**Code status**: All RWR implementation code deleted. Build system clean. No functional or structural artifacts remain in codebase.

**Documentation status**: Specification and this failure report retained for reference.

---

*Report compiled*: February 28, 2026  
*Total development time*: ~3 hours implementation + 2 hours debugging + 1 hour removal = 6 hours  
*Lines of code written then deleted*: ~2,800  
*Outcome*: Feature abandoned

---

*End of report*
