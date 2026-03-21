# Medium Priority Fixes — Disco Flight Assistant
**Priority:** 🟡 Medium  
**Fixes:** 6, 7, 8  
**Prerequisite:** Complete `01_critical_fixes.md` and `02_high_priority_fixes.md` first.

These fixes enable cockpit state monitoring and complete the Sound panel UI backend. Fix 6 requires manual research inside DCS (Witchcraft procedure) — it cannot be completed by code changes alone.

---

## Fix 6 — Discover and Fill In `DiscoArguments.lua` Argument Numbers

### Problem
`dcs_scripts/Disco/DiscoArguments.lua` contains a monitoring table for F-4E cockpit argument numbers (e.g. RWR warning lights). All entries are currently commented out with `[???]` placeholders because the real DCS argument IDs have not been looked up. Until real argument numbers are filled in, the `args` delta field in every telemetry JSON packet will always be empty `{}`.

This fix requires running DCS and using the **Witchcraft** argument discovery procedure described in the comments of `DiscoArguments.lua` itself.

### Files to Edit
- `dcs_scripts/Disco/DiscoArguments.lua`

### Step-by-Step Instructions

**Step 6.1 — Read the Witchcraft procedure in `DiscoArguments.lua`**

Open `dcs_scripts/Disco/DiscoArguments.lua` and read the discovery procedure described in the comments at the top of the file. It will describe how to use the DCS Scripting Engine (or a tool like Witchcraft / DCS-BIOS argument viewer) to enumerate all cockpit argument IDs for the F-4E.

**Step 6.2 — Launch DCS with argument discovery enabled**

Start DCS and load a mission with the F-4E. Use whichever discovery method is described in the Lua comments. Typically this involves:
- Enabling a special Lua snippet that dumps argument values to a file or the DCS log.
- Moving cockpit switches (e.g. RWR MODE, HANDOFF, LAUNCH lights) and observing which argument index changes.
- Recording the argument index for each monitored item.

Common F-4E argument IDs to discover (as listed in the placeholder table):
- RWR MODE switch
- RWR HANDOFF light
- RWR LAUNCH light
- RWR UNKNOWN light
- RWR POWER indicator

**Step 6.3 — Fill in the argument numbers**

For each discovered argument, uncomment the corresponding line in `DISCO_MONITORED_ARGS` and replace `[???]` with the real index:

```lua
-- Before:
-- [???] = { name = "RWR_HANDOFF",  threshold = 0.5 },

-- After:
[42] = { name = "RWR_HANDOFF",  threshold = 0.5 },
```

**Step 6.4 — Redeploy the updated Lua file**

Copy the updated `DiscoArguments.lua` to:
```
%USERPROFILE%\Saved Games\DCS\Scripts\Disco\DiscoArguments.lua
```
(Overwrite the previously deployed file from Fix 2.)

**Step 6.5 — Verify in DCS log**

Restart DCS. In `dcs.log`, `[DISCO] LuaExportStart` should report the number of monitored args loaded (not zero). Activate a cockpit switch you mapped — check that the `args` field in the telemetry JSON contains the argument change.

---

## Fix 7 — Implement RWR Argument Registration in `Application`

### Problem
In `Application::InitializeExportInterface()`, the `RegisterArgument()` calls for RWR lights are inside a large `/* ... */` comment block. Nothing registers any argument callbacks at startup. This means even after Fix 6 fills in the Lua argument numbers, the C++ side does not subscribe to those argument changes.

**Prerequisite:** Fix 6 must be completed first — you need the real argument numbers before wiring them in C++.

### Files to Edit
- `src/core/application.cpp`

### Step-by-Step Instructions

**Step 7.1 — Locate the commented-out `RegisterArgument()` block**

Open `src/core/application.cpp` and find `Application::InitializeExportInterface()`. There will be a `/* ... */` block containing planned `RegisterArgument()` calls. Read the full block to understand the intended argument names and callback structure.

**Step 7.2 — Verify the `RegisterArgument()` API**

Check `DiscoExportInterface`'s header (likely `src/dcs/DiscoExportInterface.h`) for the signature of `RegisterArgument()`. It will look something like:

```cpp
void RegisterArgument(int argIndex, std::function<void(double value)> callback);
```

**Step 7.3 — Uncomment and update the registration block**

Uncomment the `RegisterArgument()` block. Replace placeholder argument numbers with the real ones discovered in Fix 6. The pattern for each argument is:

```cpp
// Register RWR HANDOFF light callback (arg 42 — discovered via Witchcraft)
exportInterface_->RegisterArgument(42, [this](double value) {
    const bool isActive = (value >= 0.5);
    LOG_DEBUG("RWR HANDOFF light: " + std::string(isActive ? "ON" : "OFF"));
    // Post a UI event or publish to event bus here if the UI needs to react
    DispatchUIEvent(UIEvent::CreateRWRUpdate("RWR_HANDOFF", isActive));
});
```

Repeat for each monitored argument (`RWR_LAUNCH`, `RWR_UNKNOWN`, `RWR_MODE`, etc.).

**Step 7.4 — Check that callbacks are registered after `StartListening()`**

Ensure the `RegisterArgument()` calls happen **after** `exportInterface_->StartListening()` is called, not before. The receive thread must already be running when arguments are registered.

**Step 7.5 — Build and verify**

Build the project. In a DCS session with Fix 6 deployed, activate an RWR switch in the cockpit. Check `logs/disco.log` for the callback debug lines (e.g. `"RWR HANDOFF light: ON"`). If they appear, argument monitoring is fully working end-to-end.

---

## Fix 8 — Wire `DiscoSoundPanel` to `VoiceManager`

### Problem
The Sound tab in the Disco UI has device selection and volume control widgets, but they have no backend wiring to `VoiceManager`. Changing the microphone device, speaker device, or volume slider in the UI has no effect on the actual audio pipeline.

### Files to Edit
- `src/ui/DiscoSoundPanel.cpp`
- `src/audio/voice_manager.h` (read-only — inspect available API)
- *(possibly)* `src/audio/voice_manager.cpp` (if new API methods need to be added)

### Step-by-Step Instructions

**Step 8.1 — Audit the existing `VoiceManager` API**

Open `src/audio/voice_manager.h`. Identify which methods currently exist for device and volume control. Look for methods like:
- `SetInputDevice(int deviceIndex)` or `SetMicrophoneDevice(...)`
- `SetOutputDevice(int deviceIndex)` or `SetSpeakerDevice(...)`
- `SetVolume(float volume)`
- `GetAvailableInputDevices()` / `GetAvailableOutputDevices()`

Note what is available. If these methods do not exist, they need to be added to `VoiceManager` before the panel can wire to them.

**Step 8.2 — (If needed) Add device/volume API to `VoiceManager`**

If `VoiceManager` lacks device and volume setters, add minimal stubs to `voice_manager.h` and implement them in `voice_manager.cpp`:

```cpp
// In voice_manager.h
std::vector<std::string> GetAvailableInputDevices() const;
std::vector<std::string> GetAvailableOutputDevices() const;
void SetInputDevice(int deviceIndex);
void SetOutputDevice(int deviceIndex);
void SetMasterVolume(float normalizedVolume); // 0.0 to 1.0
```

Internally, these should delegate to the miniaudio device enumeration and reconfiguration API. Refer to the existing `DiscoASR` and `DiscoTTS` constructors for the miniaudio context already in use.

**Step 8.3 — Populate device lists in `DiscoSoundPanel::OnInit()` (or equivalent)**

In `DiscoSoundPanel.cpp`, find the initialization path (constructor or `OnInit()`). After `VoiceManager` is available (passed in via the panel's constructor or retrieved from the Application), populate the device dropdowns:

```cpp
// Populate microphone device list
const auto inputDevices = voiceManager_->GetAvailableInputDevices();
for (int i = 0; i < static_cast<int>(inputDevices.size()); ++i) {
    microphoneChoice_->Append(wxString::FromUTF8(inputDevices[i]), new wxIntClientData(i));
}

// Populate speaker device list
const auto outputDevices = voiceManager_->GetAvailableOutputDevices();
for (int i = 0; i < static_cast<int>(outputDevices.size()); ++i) {
    speakerChoice_->Append(wxString::FromUTF8(outputDevices[i]), new wxIntClientData(i));
}
```

> **Note for Copilot:** Check what widget type is used for device selection — `wxChoice`, `wxComboBox`, or `wxListBox`. Use the correct append/insert API for the widget type found in the existing code.

**Step 8.4 — Wire selection-change events to `VoiceManager`**

Bind `wxEVT_CHOICE` (or equivalent) events for the microphone and speaker dropdowns. In the handler, call the appropriate `VoiceManager` setter:

```cpp
// Microphone selection changed
microphoneChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) {
    const int deviceIndex = event.GetSelection();
    if (voiceManager_ && deviceIndex >= 0) {
        voiceManager_->SetInputDevice(deviceIndex);
    }
});

// Speaker selection changed
speakerChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) {
    const int deviceIndex = event.GetSelection();
    if (voiceManager_ && deviceIndex >= 0) {
        voiceManager_->SetOutputDevice(deviceIndex);
    }
});
```

**Step 8.5 — Wire the volume slider to `VoiceManager`**

Find the volume slider widget (likely `wxSlider`). Bind its scroll/change event:

```cpp
volumeSlider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent& event) {
    const int rawValue = event.GetInt(); // e.g. 0–100
    const float normalized = rawValue / 100.0f;
    if (voiceManager_) {
        voiceManager_->SetMasterVolume(normalized);
    }
});
```

**Step 8.6 — Persist selections to `ConfigManager`**

Optionally, after each device or volume change, persist the selection to `config.json` via `ConfigManager::Set(...)` so the choice is remembered across restarts:

```cpp
configManager_->Set("audio.input_device_index", deviceIndex);
configManager_->Set("audio.output_device_index", deviceIndex);
configManager_->Set("audio.master_volume", normalized);
configManager_->Save();
```

And on panel init, read these back and pre-select the saved device:
```cpp
const int savedInput = configManager_->Get<int>("audio.input_device_index", 0);
microphoneChoice_->SetSelection(savedInput);
```

**Step 8.7 — Build and verify**

Build and launch Disco. Open the Sound tab. Confirm:
- Device dropdowns are populated with real audio device names.
- Changing the microphone selection changes the active input device (test by recording a phrase and checking ASR still works).
- Moving the volume slider changes TTS playback volume.

---

## Post-Medium-Priority Verification

After completing Fixes 6, 7, and 8:

- [ ] `DiscoArguments.lua` has real argument numbers — no more `[???]` placeholders.
- [ ] DCS log shows non-empty monitored arg count at startup.
- [ ] Activating a cockpit RWR switch produces a C++ log line from the registered callback.
- [ ] Sound tab device dropdowns are populated with real device names.
- [ ] Changing device selection or volume slider in Sound tab has an audible effect.
- [ ] Device selection is preserved after restarting the application (if Step 8.6 was implemented).
