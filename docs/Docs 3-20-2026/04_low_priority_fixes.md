# Low Priority / Tech Debt Fixes — Disco Flight Assistant
**Priority:** ⚪ Low / Tech Debt  
**Fixes:** 9, 10, 11, 12  
**Prerequisite:** All higher-priority fixes should be complete and stable before tackling these.

These fixes clean up dead code, remove unused subsystems, complete stubbed functionality, and add missing user-facing features. They do not affect the core voice command pipeline but improve code quality, maintainability, and usability.

---

## Fix 9 — Remove or Isolate Legacy `ConversationSubsystem`

### Problem
A full older conversation pipeline exists alongside the current one:
- `ConversationSubsystem`, `PatternMatcher`, `IntentResolver`, `ConversationManager`, `PatternLoader`

These are initialized at startup, load `data/patterns/common_patterns.json` and `data/patterns/f4e_commands.json`, and execute — but their output is never consumed. `VoiceManager` routes ASR results directly to `IntentPipeline::ProcessSpeech()`, bypassing the legacy system entirely. The legacy subsystem wastes startup time, memory, and creates confusing parallel code paths.

**Decision required before starting:** Choose one of these approaches:
- **Option A (Recommended):** Remove the legacy subsystem entirely from the build.
- **Option B:** Wire it as an explicit fallback (lower-priority handler after `IntentPipeline` returns `Unknown`).

### Files to Edit (Option A — Remove)
- `src/core/application.cpp` (remove initialization and ownership)
- `CMakeLists.txt` or the relevant library CMake file (remove source files from build)
- Optionally: delete or archive the source files under `src/conversation/legacy/` or similar

### Step-by-Step Instructions (Option A — Remove)

**Step 9.1 — Identify all legacy subsystem files**

Search the codebase for these class names to find all related files:
- `ConversationSubsystem`
- `PatternMatcher`
- `IntentResolver` (the old one — not `IntentPipeline`)
- `ConversationManager`
- `PatternLoader`

Note their header and source file locations. Also note where they are `#include`d.

**Step 9.2 — Remove initialization from `application.cpp`**

In `Application::Initialize()` or the relevant init method, find and remove (or comment out) the construction and initialization of all legacy subsystem objects. Also remove any `eventBus_->Subscribe(...)` registrations or `SetSpeechCallback(...)` calls that route to them.

**Step 9.3 — Remove member variables from `Application`**

In `Application`'s header (`src/core/application.h`), remove the member variable declarations for the legacy subsystem (e.g. `std::unique_ptr<ConversationSubsystem> conversationSubsystem_;`).

**Step 9.4 — Remove the files from the CMake build**

Open the CMakeLists.txt file that builds the library containing these source files. Remove the legacy `.cpp` files from the `target_sources(...)` or `add_library(...)` source list. Do **not** delete the source files from disk until after a successful build — keep them in the repo as archived dead code until a deliberate cleanup commit.

**Step 9.5 — Resolve any compile errors**

Build the project. Resolve any remaining `#include` or undefined symbol errors caused by removed files. These may be in `application.cpp`, `DiscoApp.cpp`, or other files that `#include` the legacy headers.

**Step 9.6 — Verify no regression**

Run all 114 existing tests. None of them should test the legacy conversation subsystem (based on the test file list in code_status.md). All tests should still pass.

---

## Fix 10 — Remove `DCSManager` Dead Code

### Problem
`DCSManager` (`src/dcs/dcs_manager.h` and `src/dcs/dcs_manager.cpp`) is compiled into the `disco_core_dcs` library but is **never instantiated** anywhere. `DiscoExportInterface` replaced it. It reads `"send_port"` / `"receive_port"` — the exact wrong key names corrected in Fix 5 — confirming it is the old implementation.

### Files to Edit
- The CMakeLists.txt (or library cmake file) that builds `disco_core_dcs`
- Optionally: `src/dcs/dcs_manager.h` and `src/dcs/dcs_manager.cpp` (archive or delete)

### Step-by-Step Instructions

**Step 10.1 — Confirm `DCSManager` is truly unreferenced**

Search the entire codebase for `DCSManager`. It should appear only in:
- Its own header and source file.
- Possibly a `#include` in `application.h` or `application.cpp` that is vestigial.

If it appears in any constructor, factory, or instantiation call: stop and investigate before removing.

**Step 10.2 — Remove `dcs_manager.cpp` from the CMake build**

Open the CMakeLists.txt for `disco_core_dcs`. Remove `dcs_manager.cpp` from `target_sources(...)`. Do not delete the file from disk yet.

**Step 10.3 — Remove the `#include` (if present)**

If `dcs_manager.h` is `#include`d anywhere outside its own `.cpp`, remove those includes. The header should have no remaining consumers.

**Step 10.4 — Build and confirm no errors**

Build the project. `DCSManager` should no longer be compiled. Confirm no linker errors — if something references `DCSManager`, the linker will now report it, revealing an undetected dependency.

**Step 10.5 — Archive the source files**

Move `dcs_manager.h` and `dcs_manager.cpp` to a `src/dcs/archive/` folder (or similar) and add a `README.md` in that folder explaining they are superseded by `DiscoExportInterface`. This preserves the history without polluting the active build tree.

---

## Fix 11 — Implement `SequenceCondition` Evaluation (Phase 6)

### Problem
In `SequenceRunner::ExecuteStep()`, condition-guarded steps are currently stubbed:
```cpp
if (step.condition.has_value() && dcs_) {
    // TODO Phase 6: check dcs_->GetArgumentValue(condition.argNum) >= condition.threshold
    (void)step.condition;
}
```
This means sequences execute unconditionally regardless of cockpit state. A step intended to "wait until RPM > 65% before advancing" is skipped entirely.

**Prerequisite:** Fix 6 (real argument numbers) should be complete, otherwise there are no valid argument values to check against.

### Files to Edit
- `src/sequencing/SequenceRunner.cpp`
- *(possibly)* `src/dcs/DiscoExportInterface.h` — verify `GetArgumentValue()` exists

### Step-by-Step Instructions

**Step 11.1 — Inspect the `SequenceCondition` struct**

Open `src/sequencing/SequenceDefinition.h` (or equivalent). Find the `SequenceCondition` struct. It will look something like:

```cpp
struct SequenceCondition {
    int    argNum;     // DCS argument index to monitor
    double threshold;  // Minimum value required to proceed
};
```

Confirm the field names match. Also confirm `SequenceStep` has `std::optional<SequenceCondition> condition`.

**Step 11.2 — Verify `GetArgumentValue()` exists on `DiscoExportInterface`**

Open `src/dcs/DiscoExportInterface.h` and confirm there is a method like:
```cpp
double GetArgumentValue(int argIndex) const;
```
If it does not exist, add it. The implementation should look up the arg index in the current telemetry state's `args` map and return the value, defaulting to `0.0` if not found.

**Step 11.3 — Replace the stub with real evaluation**

In `SequenceRunner::ExecuteStep()`, replace the `(void)step.condition;` stub with:

```cpp
if (step.condition.has_value() && dcs_) {
    const auto& cond = step.condition.value();
    const double argValue = dcs_->GetArgumentValue(cond.argNum);

    if (argValue < cond.threshold) {
        // Condition not met — retry after a short delay
        LOG_DEBUG("SequenceRunner: condition not met for arg " +
                  std::to_string(cond.argNum) +
                  " (value=" + std::to_string(argValue) +
                  ", threshold=" + std::to_string(cond.threshold) + "). Waiting.");
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        return StepResult::ConditionNotMet; // or loop, depending on runner design
    }
}
```

> **Note for Copilot:** The exact retry/loop mechanism depends on how `SequenceRunner::ExecuteStep()` handles step results. If it has a `StepResult` enum, use the appropriate value. If the function loops internally, restructure accordingly. Look at how existing `preDelayMs` / `postDelayMs` waits are implemented for the correct threading pattern.

**Step 11.4 — Add a condition-wait timeout**

To prevent sequences from hanging indefinitely if a condition is never met, add a timeout:

```cpp
constexpr int kMaxConditionRetries = 120; // 120 × 250 ms = 30 second timeout
int retries = 0;
while (argValue < cond.threshold && retries < kMaxConditionRetries) {
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    argValue = dcs_->GetArgumentValue(cond.argNum);
    ++retries;
    if (IsAbortRequested()) return; // respect abort signal
}
if (retries >= kMaxConditionRetries) {
    LOG_WARN("SequenceRunner: condition timeout for arg " + std::to_string(cond.argNum));
}
```

**Step 11.5 — Build and test**

Add a test sequence step with a condition that cannot be met (e.g. an arg that stays at 0). Verify the runner waits and eventually times out with a log warning. Then test with a condition that is met immediately — verify the step executes without delay.

---

## Fix 12 — Implement PTT (Push-to-Talk) Keybind

### Problem
`config.json` declares `"activation_mode": "ptt"` but there is no push-to-talk key binding anywhere in the codebase. ASR currently runs in continuous VAD mode. A PTT mode should gate ASR so it only processes audio while a configurable key is held.

### Files to Edit
- `src/audio/voice_manager.cpp` and `src/audio/voice_manager.h` (PTT gate logic)
- `src/core/application.cpp` (keybind registration)
- `data/config/config.json` (PTT key configuration)
- *(possibly)* `src/ui/MainFrame.cpp` (global hotkey registration via wxWidgets)

### Step-by-Step Instructions

**Step 12.1 — Design the PTT gate**

PTT needs two things:
1. A way to detect a key press/release globally (even when the Disco window is not focused, since DCS has focus during flight).
2. A gate in the ASR pipeline that enables/disables audio feeding.

For global hotkey detection on Windows, use `RegisterHotKey()` / `WM_HOTKEY` via wxWidgets, or a raw Windows hook via `SetWindowsHookEx`.

**Step 12.2 — Add a `SetPTTActive(bool)` method to `VoiceManager`**

In `voice_manager.h`, add:
```cpp
void SetPTTActive(bool active);
bool IsPTTMode() const;
```

In `voice_manager.cpp`, implement by setting an `atomic<bool> pttActive_` that gates `DiscoASR::FeedAudio()`:
```cpp
void VoiceManager::SetPTTActive(bool active) {
    pttActive_.store(active);
    if (active) {
        LOG_DEBUG("PTT: active — listening.");
    } else {
        asr_->FlushUtterance(); // commit any in-progress utterance on release
        LOG_DEBUG("PTT: released — utterance flushed.");
    }
}
```

In the audio callback that feeds samples to `DiscoASR::FeedAudio()`, add the gate:
```cpp
if (isPTTMode_ && !pttActive_.load()) {
    return; // PTT not held, discard audio
}
asr_->FeedAudio(samples, count);
```

**Step 12.3 — Read PTT key from config**

In `application.cpp`, read the PTT configuration:
```cpp
const std::string activationMode = config_->Get<std::string>("voice.activation_mode", "vad");
const int pttKeyCode = config_->Get<int>("voice.ptt_key", VK_CAPITAL); // default: Caps Lock
```

Add to `data/config/config.json`:
```json
"voice": {
    "activation_mode": "ptt",
    "ptt_key": 20
}
```
(Key code `20` = `VK_CAPITAL` / Caps Lock. Common alternatives: `VK_RCONTROL` = 163, `VK_F1` = 112.)

**Step 12.4 — Register the global hotkey**

In `MainFrame.cpp` or `application.cpp`, register the hotkey after the window is created:
```cpp
if (activationMode == "ptt") {
    // Register PTT key down and up events
    // On Windows: use RegisterHotKey or a low-level keyboard hook
    RegisterHotKey(
        static_cast<HWND>(mainFrame_->GetHandle()),
        kPTTHotkeyId,
        0,           // no modifier
        pttKeyCode
    );
}
```

Handle `WM_HOTKEY` in the main window's event handler and call `voiceManager_->SetPTTActive(true/false)` accordingly.

> **Copilot note:** wxWidgets has `wxAcceleratorTable` for key shortcuts but it only works when the app has focus. For global (system-wide) hotkeys while DCS has focus, use the Win32 `RegisterHotKey` API directly via the HWND obtained from `GetHandle()`. Wrap the Win32 call in `#ifdef _WIN32` guards for portability.

**Step 12.5 — Fall back to VAD when PTT key is not configured**

In `VoiceManager::Initialize()`, check the activation mode. If it is `"vad"` or the config key is missing, set `isPTTMode_ = false` so the existing VAD-continuous path is unchanged.

**Step 12.6 — Build and verify**

Build the project. Set `"activation_mode": "ptt"` in config.json. Launch Disco. Hold the configured PTT key while speaking a command. Confirm:
- Audio is only processed while the key is held.
- Releasing the key flushes the utterance and triggers intent resolution.
- Without the key held, background audio does not produce false transcripts.

---

## Post-Low-Priority Verification

After completing Fixes 9–12:

- [ ] All 114 original tests still pass.
- [ ] No `ConversationSubsystem` classes appear in the active build (no longer compiled).
- [ ] `DCSManager` is no longer compiled — archived source files in `src/dcs/archive/`.
- [ ] Triggering a sequence step with an unmet condition causes the runner to wait and log a retry message, then time out gracefully.
- [ ] PTT mode: audio is gated by the configured key; speaking without holding PTT produces no transcript.
- [ ] VAD mode still works when `"activation_mode"` is `"vad"` — no regression.
