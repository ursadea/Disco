# Disco Flight Assistant — Feature Outline
## WSO RWR Threat Awareness: Audio Detection + DCS-BIOS Integration

**Version:** 1.0  
**Target Aircraft:** F-4E Phantom II (ALR-46 RWR)  
**Purpose:** Implementation outline for agentic AI coding assistant  
**Feature Name (suggested):** `RWR_AWARENESS`

---

## Executive Summary

This document answers two questions before prescribing implementation:

1. **What can DCS-BIOS tell us about RWR threats?**
2. **What is the best architecture for Disco to identify threats and alert the crew?**

The short answers: DCS-BIOS provides RWR *control panel indicator states* only — not threat identity, symbol, bearing, or count. Threat *type* identification must come from audio analysis of the RWR's cockpit tones. However, DCS-BIOS provides critical *event* data (missile launch, activity warnings, handoff state, mode changes) that can be combined with audio detection to create a high-quality WSO awareness system. The two approaches are **complementary**, not competing.

---

## Table of Contents

1. [What DCS-BIOS Can and Cannot Provide](#1-what-dcs-bios-can-and-cannot-provide)
2. [What the F-4E ALR-46 RWR Audio Tells Us](#2-what-the-f-4e-alr-46-rwr-audio-tells-us)
3. [Architecture Overview](#3-architecture-overview)
4. [Data Source 1 — DCS-BIOS RWR Indicator Lights](#4-data-source-1--dcs-bios-rwr-indicator-lights)
5. [Data Source 2 — RWR Audio Capture and Analysis](#5-data-source-2--rwr-audio-capture-and-analysis)
6. [Data Source 3 — Optional RWR Viewport Image Analysis](#6-data-source-3--optional-rwr-viewport-image-analysis)
7. [Threat State Machine](#7-threat-state-machine)
8. [Disco WSO Response Behaviors](#8-disco-wso-response-behaviors)
9. [Implementation Plan — Step by Step](#9-implementation-plan--step-by-step)
10. [F-4E ALR-46 Audio Reference Table](#10-f-4e-alr-46-audio-reference-table)
11. [F-4E ALR-46 DCS-BIOS Control IDs Reference](#11-f-4e-alr-46-dcs-bios-control-ids-reference)
12. [Known Limitations and Caveats](#12-known-limitations-and-caveats)

---

## 1. What DCS-BIOS Can and Cannot Provide

### What DCS-BIOS CAN provide for the F-4E RWR

DCS-BIOS exports the **state of physical cockpit controls and indicator lights**. For the ALR-46 RWR control panel, the following are available as DCS-BIOS data outputs:

| Data Type | What It Tells You | DCS-BIOS Data Kind |
|---|---|---|
| ACTIVITY light state | SAM guidance commands detected (possible or confirmed launch) | Indicator light (0/1) |
| MISSILE LAUNCH light state | Discrete launch guidance signal detected | Indicator light (0/1) |
| HANDOFF light state | Handoff mode engaged / priority diamond latched | Indicator light (0/1) |
| UNKNOWN light state | Unknown emitter detected | Indicator light (0/1) |
| SEARCH mode light | Search mode active (showing search/early warning radars) | Indicator light (0/1) |
| OPEN / PRIORITY mode lights | RWR display mode | Indicator light (0/1) |
| LOW ALT mode light | Low altitude threat priority mode active | Indicator light (0/1) |
| TGT SEP light | Target separation mode active | Indicator light (0/1) |
| System power state | RWR powered on | Button/switch state |
| Audio volume knob position | RWR audio volume | Potentiometer value (0.0–1.0) |

These are **binary events** (light on/off transitions). They tell you that *something important happened* but not *which specific threat caused it*.

### What DCS-BIOS CANNOT provide for the F-4E RWR

DCS-BIOS does **not** export:

- The identity of any detected threat (no threat type, no symbol number)
- The bearing to any threat
- The number of threats currently displayed
- Which specific emitter has the priority diamond
- The PRF (pulse repetition frequency) of any emitter
- Any threat-level data (engagement range status)
- The RWR CRT display contents as structured data

**The RWR CRT is a rendered graphic, not a data table.** As of late 2025, Heatblur added viewport export support (the RWR display can be rendered to a separate screen region), but this is a *video signal*, not structured data. Reading it requires image analysis.

### Bottom Line for Disco

DCS-BIOS gives Disco **event triggers** (launch detected, activity detected, handoff state changed). It does **not** give Disco threat identity. For threat identification, Disco must listen to the cockpit audio that the ALR-46 generates.

---

## 2. What the F-4E ALR-46 RWR Audio Tells Us

The ALR-46 is a fundamentally audio-driven system. Its CRT is a secondary reference; the primary crew interface is **auditory**. The system produces several well-defined audio signals, each with a distinct and detectable signature.

### 2.1 New Guy Audio (New Threat / PRF Change Alert)

- **Trigger:** A new emitter appears on display, OR the PRF (pulse repetition frequency) of the current priority emitter changes
- **Sound:** 3 short beeps within 1.5 seconds, each beep at the PRF of the emitter currently holding the priority diamond
- **Duration:** Approximately 1.5 seconds total
- **Crew meaning:** "Check your RWR display — the threat environment changed"
- **Detectability:** High — well-defined short burst of 3 pulses at a consistent PRF

### 2.2 Launch Audio (Missile Launch Warning)

- **Trigger:** A discrete SAM launch guidance signal is received
- **Sound:** Approximately 7 rapid beeps within 1.5 seconds, all at 1 kHz (constant, not PRF-based)
- **Duration:** Approximately 1.5 seconds, fires once per launch event (does not loop)
- **Crew meaning:** "A missile has been launched at you from a SAM system"
- **Detectability:** Very high — fixed 1 kHz frequency is highly distinctive; rapid cadence (7 beeps) differentiates it from the 3-beep new guy tone
- **Important:** Only certain SAM systems generate this signal; not all launches are detected

### 2.3 Handoff / Priority Diamond Tone (Continuous PRF Tone)

- **Trigger:** HANDOFF mode is engaged (diamond float, transient, or latched)
- **Sound:** A continuous synthetic tone generated at the PRF of the emitter currently selected by the diamond. The tone is steady — it does not vary in amplitude with received signal strength.
- **Duration:** Continuous while HANDOFF mode is active and an emitter is selected
- **Crew meaning:** "This is the frequency signature of the threat I'm currently focused on"
- **Detectability:** High for detection (it's a steady tone), but **PRF measurement is required** to identify the emitter type

### 2.4 System Test Tones

- **Trigger:** SYS TEST button pressed
- **Sound:** Sequence of tones cycling through band 1, 2, and 3 in all quadrants
- **Purpose:** Diagnostic only — not a threat signal
- **Detectability:** Distinct from threat audio due to longer duration and sequential banding pattern

### 2.5 PRF as the Identification Key

The pulse repetition frequency of the emitter heard in the handoff tone, or measured from the new guy beep cadence, is the primary means by which threat type can be identified. Different radar systems emit at characteristic PRF ranges. A reference library of PRF-to-threat mappings exists for the ALR-46's threat catalog.

Note: Heatblur provides an official PRF audio library at:
`https://officialdsplayer.github.io/F-4E-RWR-PRF-Library/`

This library should be used as the reference dataset for tone fingerprinting.

---

## 3. Architecture Overview

```
+------------------------+     +----------------------------+     +-----------------+
|   DCS-BIOS Export      |     |  Windows Audio Capture     |     |  RWR Viewport   |
|   Stream (UDP 7778)    |     |  (WASAPI loopback from     |     |  (optional image)|
|                        |     |   DCS audio output)        |     |                 |
| - ACTIVITY light       |     |  - New guy beep detection  |     | - Symbol reading|
| - MISSILE LAUNCH light |     |  - Launch tone detection   |     |   via CV (hard) |
| - HANDOFF light        |     |  - PRF measurement         |     |                 |
| - Mode lights          |     |  - Tone fingerprinting     |     |                 |
+----------+-------------+     +------------+---------------+     +--------+--------+
           |                                |                               |
           v                                v                               v
+----------+--------------------------------+-------------------------------+--------+
|                           RWR State Machine (C++)                                 |
|                                                                                   |
|  Inputs:   DCS-BIOS events + Audio analysis results + (optional) image data      |
|  State:    Current threat level, active alerts, last known threat type            |
|  Outputs:  Disco WSO response triggers                                            |
+-----------------------------------------------------------------------------------+
           |
           v
+----------+-----------+
|  Disco TTS / WSO     |
|  Response Engine     |
|                      |
| "SA-6 tracking us,  |
|  six o'clock"        |
|                      |
| "Launch! Break left" |
+---------------------+
```

The three data sources are prioritized as follows:

| Priority | Source | Reliability | Threat ID? | Latency |
|---|---|---|---|---|
| 1 (use always) | DCS-BIOS indicators | Very high | No — events only | ~50ms |
| 2 (core feature) | Audio capture / PRF analysis | High for detection, Medium for ID | Yes — via PRF | ~200–500ms |
| 3 (optional/advanced) | RWR viewport image analysis | Medium | Yes — via symbol | ~500ms+ |

---

## 4. Data Source 1 — DCS-BIOS RWR Indicator Lights

### 4.1 Addresses to Register

The DCS-BIOS module for the F-4E uses consistent naming. The coding AI must open the installed F-4E DCS-BIOS JSON file (located at `%USERPROFILE%\Saved Games\DCS\Scripts\DCS-BIOS\doc\json\F-4E.json` or the equivalent path) and locate the address values for the following control IDs. The names below follow DCS-BIOS F-4E naming conventions and may have `WSO_` or `PLT_` prefixes for cockpit-specific variants.

**Indicator lights to monitor (register in the DCS-BIOS export parser):**

| Control ID Pattern | Description | Expected values |
|---|---|---|
| `RWR_ACTIVITY_LT` | ACTIVITY button illuminated — SAM guidance detected | 0 = off, 1 = on |
| `RWR_MISSILE_LAUNCH_LT` | MISSILE LAUNCH button illuminated | 0 = off, 1 = on |
| `RWR_HANDOFF_LT` | HANDOFF mode active (diamond floating or latched) | 0 = off, 1 = on |
| `RWR_UNKNOWN_LT` | Unknown emitter detected | 0 = off, 1 = on |
| `RWR_SEARCH_LT` | Search mode active | 0 = off, 1 = on |
| `RWR_OPEN_LT` | OPEN mode active (default, up to 16 threats shown) | 0 = off, 1 = on |
| `RWR_PRIORITY_LT` | PRIORITY mode active (top 5 threats shown) | 0 = off, 1 = on |
| `RWR_LOW_ALT_LT` | LOW ALT mode active | 0 = off, 1 = on |
| `RWR_POWER_LT` | RWR system powered and operational | 0 = off, 1 = on |

**How to verify control IDs:** Use the Bort reference tool (available from DCS-Skunkworks GitHub) or open the JSON file directly and search for "RWR". The exact IDs may differ slightly (e.g., prefixed with `WSO_` or `PLT_`). Register both variants if they exist.

### 4.2 Event Handling in Disco

For each registered indicator light, implement an edge-triggered callback — fire only on state *change*, not on every frame:

```cpp
// Example callback structure in RWRStateMonitor
void OnActivityLightChanged(bool isOn) {
    if (isOn) {
        rwrState.activityActive = true;
        rwrState.activityOnsetTime = GetCurrentTime();
        NotifyWSOActivityDetected();
    } else {
        rwrState.activityActive = false;
    }
}

void OnMissileLaunchLightChanged(bool isOn) {
    if (isOn) {
        rwrState.launchDetected = true;
        rwrState.launchTime = GetCurrentTime();
        NotifyWSOLaunchDetected();  // Highest priority alert
    }
}
```

Edge detection logic (apply to all indicator callbacks):

```cpp
// In the DCS-BIOS address callback:
void OnRWRIndicatorUpdate(uint16_t address, uint16_t newValue) {
    bool newState = (newValue > 0);
    if (newState != m_lastState) {
        m_lastState = newState;
        m_changeCallback(newState);  // Only fires on transition
    }
}
```

---

## 5. Data Source 2 — RWR Audio Capture and Analysis

This is the **primary mechanism** for threat identification. It involves three sub-components: audio capture, event detection, and PRF measurement / tone fingerprinting.

### 5.1 Audio Capture — WASAPI Loopback

Capture the DCS World audio output stream using the Windows Audio Session API (WASAPI) in loopback mode. Loopback capture reads what is being sent to the speaker/headset — it does not require a physical microphone and does not interfere with ASR input.

**Implementation steps:**

1. Enumerate audio render endpoints using `IMMDeviceEnumerator`.
2. Select the endpoint that matches the user's configured DCS output device (from the Sound tab in Disco's UI).
3. Activate the device with `IAudioClient::Initialize()` using `AUDCLNT_STREAMFLAGS_LOOPBACK`.
4. Use `IAudioCaptureClient` to read audio samples in a background thread.
5. Store samples in a circular ring buffer sized for at least 3 seconds of audio at the native sample rate (typically 48000 Hz, 32-bit float, stereo).

```cpp
class RWRAudioCapture {
public:
    bool Initialize(IMMDevice* renderDevice);  // Pass the DCS output device
    void StartCapture();
    void StopCapture();
    // Called by the capture thread with new audio samples
    // Buffer: interleaved stereo 32-bit float at device sample rate
    std::function<void(const float* samples, uint32_t frameCount, uint32_t sampleRate)> OnAudioAvailable;
private:
    IAudioClient* m_audioClient = nullptr;
    IAudioCaptureClient* m_captureClient = nullptr;
    std::thread m_captureThread;
    std::atomic<bool> m_running{false};
};
```

**Important:** The captured audio contains all DCS sounds — engines, weapons, radio, cockpit ambience. The RWR tones must be isolated from this mix. See Section 5.3.

### 5.2 RWR Tone Detection Pipeline

Once audio samples are available, process them through a pipeline:

```
Raw audio samples (48kHz stereo)
         |
         v
[1] Mono downmix (average L+R)
         |
         v
[2] Short-time energy detection — gate on audio above noise floor
         |
         v
[3] Zero-crossing rate analysis — identify tonal (periodic) vs noise content
         |
         v
[4] Short-time FFT (512–1024 point) — identify dominant frequency
         |
         v
[5] Pulse envelope detection — measure pulse on/off timing (PRF calculation)
         |
         v
[6] Pattern classifier — match to known RWR tone signatures
         |
         v
[7] Event emission — fire callbacks for detected events
```

### 5.3 Distinguishing RWR Tones from Other DCS Audio

The RWR generates tones in a specific frequency and cadence range. The following characteristics distinguish RWR audio from other DCS sounds:

| Characteristic | RWR Tones | Engine / Ambience | Weapons |
|---|---|---|---|
| Frequency | 500–4000 Hz (tonal, periodic) | Broadband, aperiodic | Impulse / wideband burst |
| Duration | Short pulses (10–100ms each) or steady tone | Continuous and slowly varying | Very short transient |
| Pattern | Rhythmic repetition (PRF) | No regular repetition | Single event |
| Zero-crossing rate | Low (pure tone) | High (noise-like) | Very high (impulse) |

Use a **narrow bandpass filter** centered on the expected RWR frequency range (500 Hz to 4 kHz) before analysis to reduce interference from engines.

For launch audio specifically: target the 1 kHz band with a bandpass of ±200 Hz. Launch audio is the most distinctive signal in the mix.

### 5.4 Specific Event Detectors

#### Detector A — Launch Tone (Highest priority)

- **Target:** ~1000 Hz (1 kHz fixed tone)
- **Pattern:** 7 pulses within 1.5 seconds
- **Pulse duration:** Approximately 100–150ms on, 50–100ms off
- **Detection method:**
  1. Apply 800–1200 Hz bandpass filter
  2. Compute short-time energy in 20ms windows
  3. Detect pulse train: count rising edges above threshold within 1.5-second window
  4. If 6–8 pulses detected in 1.5 seconds at ~1kHz: LAUNCH EVENT
- **Confidence threshold:** 5+ pulses to reduce false positives from other transient sounds
- **Cooldown:** After firing, suppress re-detection for 3 seconds (launch audio is a one-shot per event)

#### Detector B — New Guy Tone (New threat / PRF change)

- **Pattern:** 3 pulses within 1.5 seconds, each at the PRF of the priority emitter
- **Frequency:** Variable — the frequency of each beep equals the PRF of the threat
- **Detection method:**
  1. Monitor for short pulse burst (3 rising edges within 1.5 seconds)
  2. Measure inter-pulse interval (time between pulse rising edges)
  3. Convert inter-pulse interval to PRF: `PRF_Hz = 1.0 / inter_pulse_interval_seconds`
  4. Look up PRF in threat table (Section 10) to identify threat type
  5. If pulse count = 3 and PRF maps to known threat: NEW THREAT EVENT + THREAT ID
- **Cooldown:** 2 seconds after detection

#### Detector C — Handoff Tone (Continuous PRF tone)

- **Pattern:** Continuous steady tone at the PRF of the priority emitter (no pulses, just continuous)
- **Triggered by:** HANDOFF button being active (cross-reference with DCS-BIOS HANDOFF light state)
- **Detection method:**
  1. Check DCS-BIOS HANDOFF light is ON (gate: only process when HANDOFF is active)
  2. Measure dominant frequency in 100ms FFT windows
  3. Track frequency stability over 500ms window
  4. If stable frequency detected: HANDOFF TONE ACTIVE + measure PRF
  5. Look up PRF in threat table (Section 10) to identify priority emitter type
- **Update rate:** Re-identify every 1 second while HANDOFF is active (PRF can change if diamond moves to new emitter)

### 5.5 PRF Measurement

PRF (pulse repetition frequency) is measured from the inter-pulse interval of the new guy tone beeps or from the frequency of the continuous handoff tone:

```cpp
float MeasurePRF_fromPulses(const std::vector<double>& pulseTimestamps) {
    // pulseTimestamps: timestamps of rising edge of each pulse in seconds
    if (pulseTimestamps.size() < 2) return 0.0f;
    double totalInterval = pulseTimestamps.back() - pulseTimestamps.front();
    double avgInterval = totalInterval / (pulseTimestamps.size() - 1);
    return (float)(1.0 / avgInterval);  // PRF in Hz
}

float MeasurePRF_fromContinuousTone(const float* fftMagnitudes, uint32_t fftSize, uint32_t sampleRate) {
    // Find peak frequency in FFT output
    uint32_t peakBin = 0;
    float peakMag = 0.0f;
    for (uint32_t i = 1; i < fftSize / 2; i++) {
        if (fftMagnitudes[i] > peakMag) {
            peakMag = fftMagnitudes[i];
            peakBin = i;
        }
    }
    return (float)peakBin * sampleRate / fftSize;  // Frequency in Hz = PRF
}
```

### 5.6 Audio Analysis Thread

Run the entire audio analysis pipeline on a dedicated background thread. Post results to the main thread via `wxQueueEvent` using custom events. Never block the main thread with FFT processing.

---

## 6. Data Source 3 — Optional RWR Viewport Image Analysis

As of late 2025, Heatblur added screen export support for the F-4E RWR display (`F4E_Rwr` viewport). This renders the RWR CRT to a configurable screen region. Disco could, in principle, capture this viewport via Windows GDI or DXGI screen capture and apply optical character recognition or template matching to read the symbol characters displayed.

### Why This Is Marked Optional

- Requires the user to configure the F-4E RWR viewport in their `MonitorSetup.lua`
- Requires screen capture integration (DXGI or GDI) — significant additional complexity
- Template matching is fragile to RWR brightness setting changes
- Symbol font is a custom seven-segment / CRT-style font requiring custom training
- Audio analysis already provides threat identification without this

### When to Implement This

Consider implementing viewport analysis as a **Phase 2** enhancement after the audio-based system is working and validated. It would primarily add bearing information (threat azimuth), which audio alone cannot provide.

---

## 7. Threat State Machine

Maintain a `RWRState` object that aggregates inputs from all three data sources. Update it on every relevant event. Disco's response logic reads from this state object.

```cpp
struct RWRThreatState {
    // DCS-BIOS sourced (always available)
    bool     systemPowered       = false;
    bool     activityActive      = false;   // SAM guidance detected
    bool     launchDetected      = false;   // ML light is on
    bool     handoffActive       = false;   // Diamond mode engaged
    bool     unknownActive       = false;   // Unknown emitter present
    bool     searchModeOn        = false;
    bool     priorityModeOn      = false;
    bool     lowAltModeOn        = false;
    double   launchDetectedTime  = 0.0;
    double   activityOnsetTime   = 0.0;

    // Audio-sourced (best-effort)
    float    lastMeasuredPRF      = 0.0f;   // Hz
    wxString lastIdentifiedThreat = "";      // e.g., "SA-6"
    wxString priorityThreat       = "";      // Current handoff tone threat
    bool     newGuyDetected       = false;
    double   newGuyTime           = 0.0;
    bool     launchToneDetected   = false;
    double   launchToneTime       = 0.0;

    // Derived
    bool     isUnderActiveEngagement() const {
        return launchDetected || launchToneDetected || activityActive;
    }
};
```

### State Transitions That Trigger WSO Responses

| Event | Trigger Condition | Priority |
|---|---|---|
| Launch warning | `launchToneDetected = true` OR `launchDetected` transitions to true | CRITICAL |
| New threat | `newGuyDetected = true` + threat ID available | HIGH |
| New threat (unknown) | `newGuyDetected = true` + no PRF match | MEDIUM |
| Activity warning | `activityActive` transitions to true | HIGH |
| Priority threat change | `priorityThreat` value changes | MEDIUM |
| Unknown emitter appears | `unknownActive` transitions to true | LOW |
| All-clear | `activityActive` and `launchDetected` both transition to false | LOW |

---

## 8. Disco WSO Response Behaviors

### 8.1 Response Rules

1. **Never interrupt a higher-priority alert** — if a launch warning is playing, do not interrupt with a new-guy announcement
2. **Queue medium/low priority alerts** — fire them after current TTS finishes (max queue depth: 2)
3. **Suppress redundant alerts** — if the same threat has already been called out within 10 seconds, do not repeat unless its state changes
4. **Cooldown per threat** — after identifying a threat, suppress re-identification for 8 seconds unless a more urgent event occurs
5. **Brevity** — WSO calls should be short military-style phrases, not sentences

### 8.2 Example TTS Response Library

The actual TTS response text should be stored in a data file (JSON or XML) so it can be edited without recompiling. Below are example entries:

**Launch Warning:**
```
"Launch! Break left!"
"Missile away, defensive!"  
"We're targeted, flares!"
"SAM launch — defeat it!"
```

**New Threat Identified (specific):**
```
"SA-6 tracking, eleven o'clock"   [if bearing available from viewport]
"Straight Flush, new contact"
"SA-10 painting us"
"Flanker radar, northeast"        [for airborne threats]
```

**New Threat (no PRF match / unknown):**
```
"New guy, unknown emitter"
"Something new on the scope"
"Unidentified radar, check RWR"
```

**Activity Warning:**
```
"Activity! SAM's got guidance"
"They're guiding something"
"Active SAM track, stand by"
```

**Priority Threat Change:**
```
"Diamond moved — SA-2 is primary now"
"Priority shifted, check six"
```

**All Clear (after sustained activity):**
```
"Activity's gone, looks clear"
"Lost the lock"
```

### 8.3 Response Trigger Implementation

```cpp
class DiscoRWRResponder {
public:
    void OnLaunchDetected();      // CRITICAL — immediate TTS, no queue
    void OnNewThreatIdentified(const wxString& threatName, float prfHz);
    void OnNewThreatUnknown();
    void OnActivityDetected();
    void OnPriorityThreatChanged(const wxString& newThreat);
    void OnAllClear();

private:
    bool ShouldSuppress(const wxString& eventKey, double cooldownSeconds);
    void QueueWSO(const wxString& responseText, int priority);

    std::unordered_map<wxString, double> m_lastCalledOut;  // event key -> timestamp
    std::queue<std::pair<int, wxString>> m_responseQueue;
    RWRState* m_rwrState = nullptr;
    DiscoTTSEngine* m_tts = nullptr;
};
```

---

## 9. Implementation Plan — Step by Step

Work through these steps in order. Each step has a clear deliverable and test condition.

---

### Phase 1 — DCS-BIOS RWR Indicator Integration (Foundation)

#### Step 1.1 — Locate F-4E RWR Control IDs in JSON

Open `%USERPROFILE%\Saved Games\DCS\Scripts\DCS-BIOS\doc\json\F-4E.json`. Search for the string "RWR". List all control IDs that match indicator lights relevant to the ALR-46 panel. Note their addresses and bit masks (DCS-BIOS stores multiple indicators packed into 16-bit integers using bitmask offsets).

Record findings in a header file: `F4E_RWR_Addresses.h`.

**Test:** Print all found IDs and addresses to wxLogDebug. Verify against the physical in-game RWR panel by toggling buttons.

---

#### Step 1.2 — Register RWR Indicator Addresses with the Export Parser

In the `DCSBIOSExportParser`, register callbacks for each RWR indicator address found in Step 1.1.

Use bitmask extraction for packed indicators:

```cpp
// Example: if ACTIVITY and MISSILE_LAUNCH are packed in the same 16-bit word
// at address 0x1234 with masks 0x0001 and 0x0002 respectively
parser.RegisterAddress(0x1234, 2, [this](const uint8_t* data) {
    uint16_t word = data[0] | (data[1] << 8);
    bool activity = (word & 0x0001) != 0;
    bool launch   = (word & 0x0002) != 0;
    OnActivityChanged(activity);
    OnLaunchChanged(launch);
});
```

**Test:** In DCS with F-4E mission, trigger the SYS TEST on the RWR. Verify the test sequence of button lights produces the expected DCS-BIOS callbacks in the debug log.

---

#### Step 1.3 — Build RWRStateMonitor Class

Create `RWRStateMonitor.h` / `RWRStateMonitor.cpp`.

This class:
- Holds the current `RWRThreatState` struct
- Receives edge-triggered callbacks from the DCS-BIOS parser
- Posts `wxCommandEvent` to `DiscoRWRResponder` on state changes
- Provides `GetCurrentState()` for read-only access

**Test:** Verify the MISSILE LAUNCH light callback fires and the responder receives the event when a SAM launches at the aircraft in a test mission.

---

#### Step 1.4 — Implement RWRResponder with DCS-BIOS Events Only

Implement `DiscoRWRResponder` using only the DCS-BIOS data (no audio yet). Wire it to the TTS engine.

At this stage, Disco can:
- Say a launch warning when the ML light illuminates
- Announce activity when the ACTIVITY light turns on
- Note handoff mode change

**Test:** Fly a mission with SAM threats. Verify Disco speaks a launch warning when the ML light illuminates. Verify no false positives.

---

### Phase 2 — Audio Capture

#### Step 2.1 — Implement WASAPI Loopback Capture

Implement `RWRAudioCapture` class using WASAPI loopback (see Section 5.1).

The class must:
- Initialize against the selected DCS output audio device (read from Disco's Sound tab settings)
- Capture audio in a background thread
- Call `OnAudioAvailable` callback with raw sample data

**Test:** Log the RMS energy level of the captured audio to `wxLogDebug` every 500ms. Confirm signal is present when DCS is running and zero when DCS is paused/silent.

---

#### Step 2.2 — Implement Launch Tone Detector

Implement `LaunchToneDetector` (see Section 5.4, Detector A).

Processing steps:
1. Apply 800–1200 Hz bandpass filter (use a second-order IIR Butterworth filter — implementation is ~10 lines of C++)
2. Compute short-time RMS energy in 20ms windows
3. Detect rising edges above threshold
4. Count edges within 1.5-second sliding window
5. If count >= 6: fire launch tone event

**Test:** Play the DCS launch tone audio sample from the Heatblur PRF library through the system speakers and confirm detection fires. Test with DCS audio playing simultaneously to verify resistance to engine noise.

---

#### Step 2.3 — Implement New Guy Tone Detector

Implement `NewGuyDetector` (see Section 5.4, Detector B).

Additional complexity over launch detector: the frequency of the beeps must be measured to determine PRF.

Steps:
1. Detect 3-pulse burst within 1.5 seconds (same edge detection as launch, but count = 3)
2. For each pulse, measure dominant FFT frequency
3. Calculate PRF from inter-pulse interval OR from frequency measurement
4. Look up PRF in threat table (Section 10)
5. Fire new threat event with identification result

**Test:** Using audio samples from the Heatblur PRF library, verify that each known threat PRF tone is correctly classified. Test with at least SA-2, SA-6, SA-10, and one airborne radar.

---

#### Step 2.4 — Implement Handoff Tone Analyzer

Implement `HandoffToneAnalyzer` (see Section 5.4, Detector C).

This is simpler than the new guy detector because the tone is continuous:
1. Gate on DCS-BIOS HANDOFF light being active
2. Run FFT on 100ms windows of bandpass-filtered audio
3. Track dominant frequency
4. Update `priorityThreat` in `RWRThreatState` when stable frequency identified

**Test:** In DCS, engage HANDOFF mode against a known SAM. Verify Disco announces the correct threat type.

---

#### Step 2.5 — Integrate Audio Results into RWRStateMonitor

Feed audio detector results into `RWRStateMonitor.rwrState`. The state monitor now combines DCS-BIOS events with audio-derived threat identification.

Update `DiscoRWRResponder` to use threat names when calling out:
- "SA-6 Straight Flush, lock warning" instead of just "Activity detected"
- "New contact — SA-10" instead of "New guy"

---

### Phase 3 — Testing and Tuning

#### Step 3.1 — False Positive Tuning

Run test missions with various weapon systems firing, radio chatter, countermeasure dispensing, and engine noise at high throttle. Measure false positive rate for each detector.

Adjust thresholds:
- Energy detection threshold for pulse onset
- Minimum pulse count for confidence
- PRF frequency tolerance (±10%)

Target: zero false launch warnings, <5% false rate for new guy detection.

---

#### Step 3.2 — Cooldown and Suppression Tuning

Test in scenarios with many simultaneous threats. Verify the response queue does not overflow and that critical alerts (launch) always break through.

Adjust:
- Per-event cooldown times
- Queue depth limits
- Priority hierarchy

---

#### Step 3.3 — User Volume Interaction

The RWR volume knob position is available from DCS-BIOS (potentiometer value 0.0–1.0). If the player has turned the RWR volume down very low, the audio capture will receive a weaker signal.

Implement an adaptive threshold that scales with detected RWR audio level. When the RWR volume knob DCS-BIOS value drops below 0.2, warn the user in Disco's UI that RWR threat audio detection may be unreliable.

---

## 10. F-4E ALR-46 Audio Reference Table

This table maps PRF frequency ranges to threat identities for the ALR-46 land file. Values are approximate — actual PRF frequencies should be verified against the Heatblur PRF library (URL in Section 2.5). This table is a starting reference for the threat lookup implementation.

**Store this table in an external JSON file** so it can be updated when DCS or the F-4E module updates threat behavior.

| PRF Range (Hz) | Symbol | Probable Threat(s) | Type |
|---|---|---|---|
| ~100–150 | 2 | SA-2 S-75 "Fan Song" | SAM TR |
| ~160–200 | 3 | SA-3 S-125 "Low Blow" | SAM TR |
| ~500–600 | 6 | SA-6 "Straight Flush" | SAM TR |
| ~200–250 | 5 | SA-5 "Square Pair" | SAM TR |
| ~300–400 | H | MIM-23 Hawk | SAM TR |
| ~700–900 | 10 | SA-10 S-300 "Flap Lid" | SAM TR |
| ~800–1000 | 11 | SA-11 9K37 Buk | SAM TR |
| ~1000–1200 | 8 | SA-8 Osa | SAM |
| ~1500–2000 | Triangle | F-15, F-16, F-18, MiG-29, Su-27 (modern fighters) | Airborne |
| ~2000–3000 | Two-triangle | F-4E, MiG-21, MiG-23, F-5E, Tornado (older fighters) | Airborne |
| 1000 Hz (fixed) | N/A | Launch tone (any SAM) | Launch warning |

**Implementation note:** Build the PRF table as a vector of structs sorted by PRF center value. Use a tolerance window of ±15% for matching:

```cpp
struct PRFEntry {
    float     prf_hz_center;
    float     prf_hz_tolerance_pct;  // e.g., 0.15 for 15%
    wxString  threatName;
    wxString  threatCategory;        // "SAM", "Airborne", "Launch"
    wxString  rwr_symbol;
};
```

Load from `F4E_RWR_PRF_Table.json` at startup. This allows updating threat identification without recompiling.

---

## 11. F-4E ALR-46 DCS-BIOS Control IDs Reference

The following control IDs are expected to be found in the F-4E DCS-BIOS JSON. **Verify all addresses by reading the JSON file** — do not hardcode addresses; always look them up from the JSON at startup or code generation time. These are provided as a search reference, not as confirmed address values.

### Indicator Lights (Output — Disco reads these)

| Suggested Control ID | Panel | Description |
|---|---|---|
| `RWR_ACTIVITY_LT` | ALR-46 Control Panel | ACTIVITY button illuminated |
| `RWR_MISSILE_LAUNCH_LT` | ALR-46 Control Panel | MISSILE LAUNCH button illuminated |
| `RWR_HANDOFF_LT` | ALR-46 Control Panel | HANDOFF mode indicator |
| `RWR_UNKNOWN_LT` | ALR-46 Control Panel | UNKNOWN emitter indicator |
| `RWR_SEARCH_LT` | ALR-46 Control Panel | SEARCH mode active |
| `RWR_OPEN_LT` | ALR-46 Control Panel | OPEN display mode |
| `RWR_PRIORITY_LT` | ALR-46 Control Panel | PRIORITY display mode |
| `RWR_LOW_ALT_LT` | ALR-46 Control Panel | LOW ALT mode active |
| `RWR_POWER_LT` | ALR-46 Control Panel | System powered on |

The F-4E has both pilot and WSO RWR control panels. Look for `WSO_` and `PLT_` prefixed variants (e.g., `WSO_RWR_ACTIVITY_LT`). Register both; they should mirror each other.

### Control Panel Inputs (Input — Disco can send these if needed)

These are available for Mode 6 (WSO Task Automation) — Disco could press RWR buttons on behalf of the crew:

| Suggested Control ID | Action |
|---|---|
| `RWR_HANDOFF_BTN` | Press HANDOFF button (engage/cycle diamond mode) |
| `RWR_PRIORITY_BTN` | Toggle PRIORITY / OPEN display mode |
| `RWR_SEARCH_BTN` | Toggle SEARCH mode |
| `RWR_UNKNOWN_BTN` | Acknowledge unknown emitter |
| `RWR_LOW_ALT_BTN` | Toggle LOW ALT mode |
| `RWR_POWER_BTN` | Toggle system power |

### Potentiometers (Output — Disco reads for volume compensation)

| Suggested Control ID | Description | Range |
|---|---|---|
| `RWR_AUDIO_VOL` | RWR audio volume knob position | 0.0 (min) – 1.0 (max) |
| `RWR_DIM_KNOB` | Panel brightness knob | 0.0 – 1.0 |

---

## 12. Known Limitations and Caveats

### 12.1 DCS-BIOS F-4E Module Is Under Active Development

As of the DCS-BIOS v0.8.1 release notes, Heatblur's F-4E module was actively developed, and some addresses or control IDs may change in future updates. The RWR control IDs listed in Section 11 must be verified against the currently installed JSON file. Disco should read addresses from the JSON dynamically rather than hardcoding them.

### 12.2 Audio Capture Has No Semantic Separation

WASAPI loopback captures all DCS audio mixed together. There is no way to isolate just the RWR audio channel using standard Windows APIs. The detectors must be robust to the presence of engine noise, radio audio, weapons fire, and music. The bandpass filtering and pulse-pattern requirements in Section 5.4 are designed to minimize false positives, but some environments (sustained cannon fire, vigorous radio chatter) will produce a higher false detection rate.

### 12.3 PRF Identification Is Probabilistic, Not Deterministic

PRF measurement has inherent uncertainty. Two threats with similar PRF values may be misidentified. The threat table in Section 10 must treat identification as a best-guess, not a certainty. Disco's TTS responses should reflect this: "Sounds like SA-6" rather than "SA-6 confirmed." This also maintains immersion — a real WSO would not have perfect certainty either.

### 12.4 No Bearing Data from Audio Alone

The ALR-46's audio does not encode bearing information. Threat identification via audio can tell *what* is out there but not *where*. Bearing information requires either RWR viewport image analysis (Phase 2, Section 6) or manual crew input ("check three o'clock"). Disco's Phase 1 responses should acknowledge this limitation in their wording.

### 12.5 RWR Viewport Export Requires User Configuration

Screen export of the F-4E RWR requires the user to add `F4E_Rwr` to their `MonitorSetup.lua`. This is a manual step outside of Disco's control. If Disco adds viewport analysis in Phase 2, it must first verify the viewport is accessible before attempting capture, and provide clear setup instructions to the user.

### 12.6 The ALR-46 Simulation Is Still Being Refined by Heatblur

The F-4E manual notes that the ALR-46 simulation is still being improved and behavior — including noises — may change over time. The PRF values and audio patterns in Section 10 may change with future Heatblur updates. The external JSON-based PRF table (Section 10) mitigates this — update the table file without recompiling.

---

*End of RWR Awareness Feature Outline — Disco Flight Assistant v1.0*
