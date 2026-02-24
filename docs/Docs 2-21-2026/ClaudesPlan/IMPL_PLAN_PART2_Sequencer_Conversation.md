# Disco — Implementation Plan Part 2
## SequenceRunner, ChecklistManager & ConversationManager / Intent Pipeline

**Version:** 1.0  
**Date:** February 2026  
**Covers:** Next Steps 4 & 5 from 2-21_Status.md  
**Prerequisite:** Part 1 complete. `VoiceManager` transcribes speech and speaks. `DCSBIOSInterface` is connected and `SendControl()` works. `Application::Initialize()` calls both. The UI is wired and responsive.

---

## Step 4 — SequenceRunner & ChecklistManager

### 4.0 Overview

**SequenceRunner** executes ordered lists of timed DCS-BIOS control writes, giving you "Rig for landing" — a single phrase that triggers a 6-step procedure. Each step in a sequence can have a delay before and after it, an optional confirmation speech line, and a condition check against live DCS state.

**ChecklistManager** implements the interactive challenge-response pattern: Disco reads each item, waits for the pilot's verbal acknowledgment, then moves to the next. It drives the `ChecklistPanel` UI and can be aborted at any time.

These two managers are distinct classes but share the same underlying concept: a state machine operating on a list of items, driven by either a timer (SequenceRunner) or ASR input (ChecklistManager).

---

### 4.1 Data Definitions

Both managers load their content from JSON files. Define a shared `data/` directory:

```
data/
├── sequences/
│   ├── f4e_startup.json
│   ├── f4e_rig_for_landing.json
│   ├── f4e_fence_in.json
│   └── f14_rig_for_landing.json
└── checklists/
    ├── f4e_engine_start.json
    ├── f4e_landing.json
    ├── f14_carrier_landing.json
    └── f14_air_to_air.json
```

**Sequence definition schema** (`f4e_rig_for_landing.json`):

```json
{
    "id": "f4e_rig_for_landing",
    "name": "Rig for Landing",
    "aircraft": "F-4E-45MC",
    "steps": [
        {
            "id": "step_flaps",
            "description": "Flaps down",
            "control": "FLAP_LEVER",
            "value": "1",
            "pre_delay_ms": 0,
            "post_delay_ms": 500,
            "speak": "Flaps coming down."
        },
        {
            "id": "step_hook",
            "description": "Hook down (carrier only)",
            "control": "HOOK_HANDLE",
            "value": "1",
            "pre_delay_ms": 0,
            "post_delay_ms": 300,
            "speak": null,
            "condition": {
                "address": "0x1234",
                "mask": "0x0001",
                "expected": "1",
                "on_fail": "skip"
            }
        },
        {
            "id": "step_master_arm",
            "description": "Master Arm safe",
            "control": "MASTER_ARM",
            "value": "0",
            "pre_delay_ms": 0,
            "post_delay_ms": 200,
            "speak": "Master arm safe."
        }
    ]
}
```

**Checklist definition schema** (`f4e_engine_start.json`):

```json
{
    "id": "f4e_engine_start",
    "name": "Engine Start Checklist",
    "aircraft": "F-4E-45MC",
    "preamble": "Engine start checklist. Acknowledge each item.",
    "items": [
        { "id": "item_battery",    "challenge": "Battery",          "response": "ON" },
        { "id": "item_fuel_pump",  "challenge": "Fuel pumps",        "response": "ON" },
        { "id": "item_throttle",   "challenge": "Throttles",         "response": "IDLE" },
        { "id": "item_eng_left",   "challenge": "Engine start, left","response": "STARTING" },
        { "id": "item_monitor",    "challenge": "Monitor RPM",       "response": "CHECKED" },
        { "id": "item_eng_right",  "challenge": "Engine start, right","response": "STARTING" },
        { "id": "item_generators", "challenge": "Generators",        "response": "ON" }
    ]
}
```

---

### 4.2 SequenceStep & SequenceDefinition Structs

**File:** `src/sequencing/SequenceDefinition.h`

```cpp
#pragma once
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

struct SequenceCondition {
    uint16_t    address   = 0;
    uint16_t    mask      = 0xFFFF;
    uint16_t    expected  = 0;
    std::string onFail    = "skip";   // "skip" | "abort" | "retry"
};

struct SequenceStep {
    std::string  id;
    std::string  description;
    std::string  controlId;     // DCS-BIOS control name
    std::string  value;         // value to write
    int          preDelayMs  = 0;
    int          postDelayMs = 200;
    std::string  speak;         // optional TTS line; empty = silent
    std::optional<SequenceCondition> condition;
};

struct SequenceDefinition {
    std::string              id;
    std::string              name;
    std::string              aircraft;
    std::vector<SequenceStep> steps;

    // Loads from JSON file. Returns false on parse error.
    static bool LoadFromFile(const std::string& path, SequenceDefinition& out);
};
```

---

### 4.3 SequenceDefinition::LoadFromFile

**File:** `src/sequencing/SequenceDefinition.cpp`

```cpp
#include "SequenceDefinition.h"
#include <fstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

bool SequenceDefinition::LoadFromFile(const std::string& path, SequenceDefinition& out) {
    std::ifstream f(path);
    if (!f.is_open()) return false;

    try {
        json j = json::parse(f);
        out.id       = j.at("id").get<std::string>();
        out.name     = j.at("name").get<std::string>();
        out.aircraft = j.value("aircraft", "");

        for (auto& s : j.at("steps")) {
            SequenceStep step;
            step.id          = s.at("id").get<std::string>();
            step.description = s.value("description", "");
            step.controlId   = s.at("control").get<std::string>();
            step.value       = s.at("value").get<std::string>();
            step.preDelayMs  = s.value("pre_delay_ms", 0);
            step.postDelayMs = s.value("post_delay_ms", 200);
            step.speak       = s.value("speak", "");

            if (s.contains("condition")) {
                SequenceCondition cond;
                std::string addrStr = s["condition"].value("address", "0");
                cond.address  = static_cast<uint16_t>(std::stoul(addrStr, nullptr, 16));
                std::string maskStr = s["condition"].value("mask", "0xFFFF");
                cond.mask     = static_cast<uint16_t>(std::stoul(maskStr, nullptr, 16));
                std::string expStr  = s["condition"].value("expected", "0");
                cond.expected = static_cast<uint16_t>(std::stoul(expStr, nullptr, 16));
                cond.onFail   = s["condition"].value("on_fail", "skip");
                step.condition = cond;
            }
            out.steps.push_back(std::move(step));
        }
    } catch (const std::exception& e) {
        return false;
    }
    return true;
}
```

---

### 4.4 SequenceRunner

**File:** `src/sequencing/SequenceRunner.h`

```cpp
#pragma once
#include "SequenceDefinition.h"
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>

class DCSBIOSInterface;
class VoiceManager;
class UIEventQueue;

class SequenceRunner {
public:
    enum class State { Idle, Running, Paused, Completed, Aborted };

    SequenceRunner(DCSBIOSInterface& dcs, VoiceManager& voice, UIEventQueue& queue);
    ~SequenceRunner();

    // Start a sequence. Returns false if already running.
    bool Start(const SequenceDefinition& def);

    void Pause();
    void Resume();
    void Abort();

    State       GetState() const;
    int         GetCurrentStepIndex() const;
    std::string GetCurrentStepDescription() const;

    // Callback invoked on each step completion (optional)
    void SetStepCallback(std::function<void(int stepIdx, const std::string& desc)> cb);

private:
    void RunThread();
    bool ExecuteStep(const SequenceStep& step);
    void PushUIUpdate();

    DCSBIOSInterface& dcs_;
    VoiceManager&     voice_;
    UIEventQueue&     uiQueue_;

    SequenceDefinition current_;
    std::atomic<int>   stepIndex_{ 0 };
    std::atomic<State> state_{ State::Idle };

    std::thread             thread_;
    std::mutex              pauseMutex_;
    std::condition_variable pauseCV_;
    std::atomic<bool>       abortFlag_{ false };

    std::function<void(int, const std::string&)> stepCb_;
};
```

**File:** `src/sequencing/SequenceRunner.cpp`

```cpp
#include "SequenceRunner.h"
#include "../dcs/DCSBIOSInterface.h"
#include "../core/VoiceManager.h"
#include "../ui/UIEventQueue.h"
#include "../ui/UIEvent.h"
#include <thread>
#include <chrono>

SequenceRunner::SequenceRunner(DCSBIOSInterface& dcs, VoiceManager& voice,
                                UIEventQueue& queue)
    : dcs_(dcs), voice_(voice), uiQueue_(queue) {}

SequenceRunner::~SequenceRunner() {
    Abort();
    if (thread_.joinable()) thread_.join();
}

bool SequenceRunner::Start(const SequenceDefinition& def) {
    if (state_ != State::Idle && state_ != State::Completed
        && state_ != State::Aborted) {
        return false;
    }
    current_   = def;
    stepIndex_ = 0;
    abortFlag_ = false;
    state_     = State::Running;

    if (thread_.joinable()) thread_.join();
    thread_ = std::thread(&SequenceRunner::RunThread, this);
    return true;
}

void SequenceRunner::Pause() {
    if (state_ == State::Running) {
        state_ = State::Paused;
    }
}

void SequenceRunner::Resume() {
    if (state_ == State::Paused) {
        state_ = State::Running;
        pauseCV_.notify_one();
    }
}

void SequenceRunner::Abort() {
    abortFlag_ = true;
    state_     = State::Aborted;
    pauseCV_.notify_one();
}

SequenceRunner::State SequenceRunner::GetState() const { return state_; }
int SequenceRunner::GetCurrentStepIndex() const { return stepIndex_; }

void SequenceRunner::RunThread() {
    PushUIUpdate();
    voice_.Speak("Beginning " + current_.name + ".", false);

    for (int i = 0; i < (int)current_.steps.size(); ++i) {
        if (abortFlag_) break;

        // Handle pause
        {
            std::unique_lock<std::mutex> lk(pauseMutex_);
            pauseCV_.wait(lk, [this] {
                return state_ != State::Paused || abortFlag_.load();
            });
        }
        if (abortFlag_) break;

        stepIndex_ = i;
        PushUIUpdate();

        if (!ExecuteStep(current_.steps[i])) {
            // Step returned false and condition.onFail == "abort"
            state_ = State::Aborted;
            voice_.Speak("Sequence aborted.", false);
            PushUIUpdate();
            return;
        }
    }

    if (!abortFlag_) {
        state_ = State::Completed;
        voice_.Speak(current_.name + " complete.", false);
    } else {
        state_ = State::Aborted;
    }
    PushUIUpdate();
}

bool SequenceRunner::ExecuteStep(const SequenceStep& step) {
    using namespace std::chrono_literals;

    // Pre-delay
    if (step.preDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.preDelayMs));
    }
    if (abortFlag_) return false;

    // Condition check
    if (step.condition.has_value()) {
        auto& cond = step.condition.value();
        uint16_t live = dcs_.GetIntegerValue(cond.address) & cond.mask;
        if (live != cond.expected) {
            if (cond.onFail == "abort") return false;
            // "skip" or "retry" not fully implemented here — add as needed
            return true;
        }
    }

    // Execute DCS-BIOS write
    dcs_.SendControl(step.controlId, step.value);

    // Optional speech
    if (!step.speak.empty()) {
        voice_.Speak(step.speak, false);
    }

    // Step callback
    if (stepCb_) {
        stepCb_(stepIndex_, step.description);
    }

    // Post-delay
    if (step.postDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step.postDelayMs));
    }

    return true;
}

void SequenceRunner::PushUIUpdate() {
    // For now, push a status update with the current step description.
    // The ChecklistPanel can show sequences too if we reuse the checklist state
    // event — or define a dedicated SequenceStateUpdate event type.
    UIEvent ev;
    ev.type    = UIEvent::Type::StatusUpdate;
    ev.payload = (state_ == State::Running)
                 ? "SEQ: " + (stepIndex_ < (int)current_.steps.size()
                               ? current_.steps[stepIndex_].description
                               : "done")
                 : "SEQ: idle";
    uiQueue_.Push(ev);
}

void SequenceRunner::SetStepCallback(
    std::function<void(int, const std::string&)> cb) {
    stepCb_ = std::move(cb);
}
```

---

### 4.5 ChecklistItem & ChecklistDefinition

**File:** `src/sequencing/ChecklistDefinition.h`

```cpp
#pragma once
#include <string>
#include <vector>

struct ChecklistItem {
    std::string id;
    std::string challenge;   // What Disco says: "Battery"
    std::string response;    // Expected answer shown in UI: "ON"
};

struct ChecklistDefinition {
    std::string                id;
    std::string                name;
    std::string                aircraft;
    std::string                preamble;
    std::vector<ChecklistItem> items;

    static bool LoadFromFile(const std::string& path, ChecklistDefinition& out);
};
```

Implementation of `LoadFromFile` mirrors `SequenceDefinition::LoadFromFile` — parse the `"items"` array, reading `"id"`, `"challenge"`, and `"response"` fields for each entry.

---

### 4.6 ChecklistManager

**File:** `src/sequencing/ChecklistManager.h`

```cpp
#pragma once
#include "ChecklistDefinition.h"
#include <atomic>
#include <functional>
#include <mutex>

class VoiceManager;
class UIEventQueue;

class ChecklistManager {
public:
    enum class State { Idle, WaitingResponse, Completed, Aborted };

    ChecklistManager(VoiceManager& voice, UIEventQueue& queue);

    bool Start(const ChecklistDefinition& def);
    void Abort();

    // Called by ConversationManager when a transcript arrives during checklist
    // Returns true if the input was consumed (don't route it elsewhere)
    bool HandleInput(const std::string& text);

    State GetState() const;
    int   GetCurrentItemIndex() const;

private:
    void ReadCurrentItem();
    void AdvanceOrComplete();
    void PushUIUpdate();

    // Fuzzy match: returns true if input text counts as acknowledging `expected`
    bool MatchesAcknowledgment(const std::string& input,
                               const std::string& expected) const;

    VoiceManager&  voice_;
    UIEventQueue&  uiQueue_;

    ChecklistDefinition current_;
    std::atomic<int>    itemIndex_{ 0 };
    std::atomic<State>  state_{ State::Idle };
    mutable std::mutex  mutex_;
};
```

**File:** `src/sequencing/ChecklistManager.cpp`

```cpp
#include "ChecklistManager.h"
#include "../core/VoiceManager.h"
#include "../ui/UIEventQueue.h"
#include "../ui/UIEvent.h"
#include <algorithm>
#include <cctype>

ChecklistManager::ChecklistManager(VoiceManager& voice, UIEventQueue& queue)
    : voice_(voice), uiQueue_(queue) {}

bool ChecklistManager::Start(const ChecklistDefinition& def) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (state_ == State::WaitingResponse) return false;

    current_   = def;
    itemIndex_ = 0;
    state_     = State::WaitingResponse;

    PushUIUpdate();

    if (!def.preamble.empty()) {
        voice_.Speak(def.preamble, false);
    }

    // Small delay then read first item
    std::thread([this] {
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        ReadCurrentItem();
    }).detach();

    return true;
}

void ChecklistManager::Abort() {
    std::lock_guard<std::mutex> lk(mutex_);
    state_ = State::Aborted;
    PushUIUpdate();
    voice_.Speak("Checklist aborted.", true);
}

bool ChecklistManager::HandleInput(const std::string& text) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (state_ != State::WaitingResponse) return false;

    int idx = itemIndex_.load();
    if (idx >= (int)current_.items.size()) return false;

    const auto& item = current_.items[idx];

    // Check for abort phrase
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.find("abort") != std::string::npos ||
        lower.find("stop checklist") != std::string::npos) {
        // Unlock before Abort() re-acquires mutex
        mutex_.unlock();
        Abort();
        mutex_.lock();
        return true;
    }

    if (MatchesAcknowledgment(lower, item.response)) {
        // Accepted
        itemIndex_ = idx + 1;
        PushUIUpdate();
        AdvanceOrComplete();
        return true;
    }

    // Not recognized — re-read the item
    voice_.Speak("Say again?", false);
    std::thread([this] {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        ReadCurrentItem();
    }).detach();
    return true;
}

ChecklistManager::State ChecklistManager::GetState() const { return state_; }
int ChecklistManager::GetCurrentItemIndex() const { return itemIndex_; }

void ChecklistManager::ReadCurrentItem() {
    int idx = itemIndex_.load();
    if (idx >= (int)current_.items.size()) return;
    const auto& item = current_.items[idx];
    // Read: "<Challenge>?" and show expected response in UI
    voice_.Speak(item.challenge + "?", false);
}

void ChecklistManager::AdvanceOrComplete() {
    if (itemIndex_ >= (int)current_.items.size()) {
        state_ = State::Completed;
        PushUIUpdate();
        voice_.Speak("Checklist complete.", false);
        return;
    }

    std::thread([this] {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        ReadCurrentItem();
    }).detach();
}

bool ChecklistManager::MatchesAcknowledgment(const std::string& input,
                                              const std::string& expected) const {
    // Lower-case both
    std::string lExpected = expected;
    std::transform(lExpected.begin(), lExpected.end(), lExpected.begin(), ::tolower);

    // Exact match
    if (input.find(lExpected) != std::string::npos) return true;

    // Generic acknowledgment words
    static const std::vector<std::string> kAck = {
        "check", "checked", "set", "done", "confirmed", "roger", "affirmative",
        "good", "on", "up", "down", "armed", "safe", "starting", "starting engine"
    };
    for (const auto& w : kAck) {
        if (input.find(w) != std::string::npos) return true;
    }
    return false;
}

void ChecklistManager::PushUIUpdate() {
    UIEvent ev;
    ev.type = UIEvent::Type::ChecklistStateChange;

    // Build the checklist state payload
    UIEvent::ChecklistFields& cs = ev.checklistState;
    cs.checklistName   = current_.name;
    cs.currentItemIdx  = itemIndex_;
    cs.totalItems      = static_cast<int>(current_.items.size());
    cs.state           = static_cast<int>(state_);

    // Include item names for the panel to render
    cs.items.clear();
    for (const auto& item : current_.items) {
        cs.items.push_back({ item.challenge, item.response });
    }

    uiQueue_.Push(ev);
}
```

---

### 4.7 UIEvent::ChecklistFields Extension

Open `src/ui/UIEvent.h` and expand `ChecklistFields`:

```cpp
struct ChecklistFields {
    std::string name;
    int currentItemIdx = 0;
    int totalItems     = 0;
    int state          = 0;   // maps to ChecklistManager::State

    struct Item {
        std::string challenge;
        std::string response;
    };
    std::vector<Item> items;
} checklistState;
```

Update `ChecklistPanel::LoadChecklist()` to consume these fields:

```cpp
void ChecklistPanel::LoadChecklist(const UIEvent::ChecklistFields& cs) {
    // Clear existing rows
    m_itemList->DeleteAllItems();

    for (int i = 0; i < (int)cs.items.size(); ++i) {
        long row = m_itemList->InsertItem(i, wxString::FromUTF8(cs.items[i].challenge));
        m_itemList->SetItem(row, 1, wxString::FromUTF8(cs.items[i].response));

        if (i < cs.currentItemIdx) {
            // Completed: green check
            m_itemList->SetItemBackgroundColour(row, wxColour(50, 100, 50));
        } else if (i == cs.currentItemIdx) {
            // Current: highlight yellow
            m_itemList->SetItemBackgroundColour(row, wxColour(100, 100, 30));
        }
    }

    // Update header label
    m_headerLabel->SetLabel(wxString::FromUTF8(cs.name)
        + wxString::Format(" (%d/%d)", cs.currentItemIdx, cs.totalItems));
}
```

---

### 4.8 Application Integration

Add both managers to `Application`:

```cpp
// Application.h
#include "sequencing/SequenceRunner.h"
#include "sequencing/ChecklistManager.h"
// ...
private:
    std::unique_ptr<SequenceRunner>    sequenceRunner_;
    std::unique_ptr<ChecklistManager>  checklistManager_;
```

In `Application::Initialize()`, after `dcsBios_` init:

```cpp
sequenceRunner_  = std::make_unique<SequenceRunner>(*dcsBios_, *voiceManager_, uiEventQueue_);
checklistManager_= std::make_unique<ChecklistManager>(*voiceManager_, uiEventQueue_);
```

No separate startup call needed — both are idle until triggered by `ConversationManager` in Step 5. Expose getters:

```cpp
SequenceRunner&   GetSequenceRunner()   { return *sequenceRunner_; }
ChecklistManager& GetChecklistManager() { return *checklistManager_; }
```

---

### 4.9 Wiring the Abort Button

The `ChecklistPanel` has an abort button. Wire it in `ChecklistPanel::OnAbort()`:

```cpp
void ChecklistPanel::OnAbort(wxCommandEvent&) {
    Application::Get().GetChecklistManager().Abort();
}
```

---

### 4.10 Sequence & Checklist Smoke Test

At this point, use the Debug tab's manual command entry to trigger sequences and checklists directly (before intent routing exists in Step 5). Add a temporary dispatcher in the command entry handler:

```cpp
// In DebugPanel::OnSendCommand — TEMPORARY for testing
void DebugPanel::OnSendCommand(wxCommandEvent&) {
    wxString cmd = m_cmdEntry->GetValue().Trim();
    if (cmd.IsEmpty()) return;

    std::string s = cmd.ToStdString();

    if (s == "test_sequence") {
        SequenceDefinition def;
        SequenceDefinition::LoadFromFile("data/sequences/f4e_rig_for_landing.json", def);
        Application::Get().GetSequenceRunner().Start(def);
    } else if (s == "test_checklist") {
        ChecklistDefinition def;
        ChecklistDefinition::LoadFromFile("data/checklists/f4e_engine_start.json", def);
        Application::Get().GetChecklistManager().Start(def);
    } else if (s == "abort") {
        Application::Get().GetChecklistManager().Abort();
        Application::Get().GetSequenceRunner().Abort();
    }

    m_cmdEntry->Clear();
}
```

**Verification:**
1. Type `test_sequence` in Debug tab → Hear "Beginning Rig for Landing." → DCS gear and flaps animate.
2. Type `test_checklist` → Hear "Engine start checklist." → Hear "Battery?" → Say "check" → Hear "Fuel pumps?" → Continue through all items → Hear "Checklist complete."
3. Midway through checklist, type `abort` → Hear "Checklist aborted." → `ChecklistPanel` clears.

---

### 4.11 Step 4 Task Table

| # | Task | Est. Time | Priority |
|---|------|-----------|----------|
| 1 | Create `data/sequences/` directory; write `f4e_rig_for_landing.json` | 30 min | Critical |
| 2 | Create `data/checklists/` directory; write `f4e_engine_start.json` | 30 min | Critical |
| 3 | Implement `SequenceDefinition` struct + `LoadFromFile` | 1 hr | Critical |
| 4 | Implement `ChecklistDefinition` struct + `LoadFromFile` | 30 min | Critical |
| 5 | Implement `SequenceRunner.h/.cpp` (full state machine + thread) | 2 hrs | Critical |
| 6 | Implement `ChecklistManager.h/.cpp` (full state machine + input handler) | 2 hrs | Critical |
| 7 | Expand `UIEvent::ChecklistFields`; update `ChecklistPanel::LoadChecklist()` | 1 hr | High |
| 8 | Add both managers to `Application::Initialize()` | 20 min | Critical |
| 9 | Wire abort button in `ChecklistPanel` | 15 min | High |
| 10 | Add temp Debug tab commands for smoke testing | 30 min | High |
| 11 | Run sequence smoke test: DCS control writes confirmed | 30 min | Critical |
| 12 | Run checklist smoke test: full 7-item F-4E engine start via voice | 30 min | Critical |
| 13 | Write remaining sequence + checklist JSON files (F-4E + F-14) | 1.5 hrs | High |

**Total estimated time: ~11 hours**

---

### 4.12 Step 4 Completion Criteria

- ✅ `test_sequence` command triggers F-4E rig-for-landing; all DCS controls write in order.
- ✅ `test_checklist` triggers engine start checklist; each verbal acknowledgment advances the panel.
- ✅ `ChecklistPanel` highlights the current item and colors completed items.
- ✅ Aborting mid-checklist clears the panel and speaks the abort line.
- ✅ Aborting mid-sequence stops DCS writes and speaks the abort line.
- ✅ `SequenceRunner` thread terminates cleanly when `Abort()` or destructor is called.
- ✅ JSON load failures (missing file, bad syntax) are logged but do not crash the app.

---

---

## Step 5 — ConversationManager & Intent Pipeline

### 5.0 Overview

The `ConversationManager` is the brain of the system. It:
1. Receives raw transcript strings from `VoiceManager`.
2. Routes active checklist inputs to `ChecklistManager`.
3. Resolves all other text into `IntentResult` objects using the `IntentResolver`.
4. Dispatches the resolved intent to the correct handler (Mode 1 direct control, Mode 2 sequence, Mode 7 checklist trigger).
5. Sends Disco's spoken response back via `VoiceManager`.
6. Pushes intent trace data to the DebugPanel.

The `IntentResolver` performs pattern-based matching. In v1 there is no LLM — matching is done against phrase tables defined in JSON per aircraft. This is fast, deterministic, and debuggable.

---

### 5.1 Intent Data Types

**File:** `src/conversation/IntentResult.h`

```cpp
#pragma once
#include <string>
#include <unordered_map>

enum class IntentType {
    Unknown,
    DirectControl,      // Mode 1: single DCS-BIOS write
    RunSequence,        // Mode 2: trigger a named sequence
    StartChecklist,     // Mode 7: trigger a named checklist
    QueryState,         // Mode 3: ask about a value (future)
    BanterAcknowledge,  // generic filler
};

struct IntentResult {
    IntentType  type    = IntentType::Unknown;
    float       score   = 0.0f;    // 0.0 = no match, 1.0 = exact

    // For DirectControl:
    std::string controlId;
    std::string controlValue;

    // For RunSequence / StartChecklist:
    std::string resourceId;    // e.g. "f4e_rig_for_landing"

    // Human-readable intent name for DebugPanel
    std::string intentName;

    // Optional Disco response override (null = use default)
    std::string responseText;
};
```

---

### 5.2 Intent Phrase Definitions

Each aircraft module provides a JSON file with intent mappings. These live in:

```
data/intents/
├── f4e_intents.json
└── f14_intents.json
```

**Schema** (`f4e_intents.json` excerpt):

```json
{
    "aircraft": "F-4E-45MC",
    "intents": [
        {
            "name": "gear_down",
            "type": "DirectControl",
            "control": "GEAR_HANDLE",
            "value": "1",
            "phrases": [
                "gear down",
                "lower the gear",
                "put the gear down",
                "landing gear down",
                "drop the gear"
            ],
            "response": "Gear coming down."
        },
        {
            "name": "gear_up",
            "type": "DirectControl",
            "control": "GEAR_HANDLE",
            "value": "0",
            "phrases": [
                "gear up",
                "raise the gear",
                "retract gear",
                "wheels up"
            ],
            "response": "Gear up."
        },
        {
            "name": "master_arm_on",
            "type": "DirectControl",
            "control": "MASTER_ARM",
            "value": "1",
            "phrases": [
                "master arm on",
                "arm the master arm",
                "weapons hot",
                "go hot"
            ],
            "response": "Master arm on. We're hot."
        },
        {
            "name": "rig_for_landing",
            "type": "RunSequence",
            "resource_id": "f4e_rig_for_landing",
            "phrases": [
                "rig for landing",
                "configure for landing",
                "set up for landing",
                "landing config"
            ],
            "response": null
        },
        {
            "name": "engine_start_checklist",
            "type": "StartChecklist",
            "resource_id": "f4e_engine_start",
            "phrases": [
                "engine start checklist",
                "start checklist",
                "run engine start",
                "give me engine start"
            ],
            "response": null
        }
    ]
}
```

---

### 5.3 IntentResolver

**File:** `src/conversation/IntentResolver.h`

```cpp
#pragma once
#include "IntentResult.h"
#include <string>
#include <vector>

struct IntentEntry {
    std::string        name;
    IntentType         type;
    std::string        controlId;
    std::string        controlValue;
    std::string        resourceId;
    std::string        responseText;
    std::vector<std::string> phrases;
};

class IntentResolver {
public:
    // Load intent definitions for an aircraft from JSON
    bool LoadFromFile(const std::string& path);
    void Clear();

    // Resolve a transcript string to the best intent
    IntentResult Resolve(const std::string& text) const;

private:
    // Normalize: lowercase, strip punctuation, collapse whitespace
    static std::string Normalize(const std::string& text);

    // Simple fuzzy match score: 0.0–1.0
    // Returns 1.0 for exact phrase match, partial credit for word overlap
    static float MatchScore(const std::string& input,
                            const std::string& phrase);

    std::vector<IntentEntry> entries_;
};
```

**File:** `src/conversation/IntentResolver.cpp`

```cpp
#include "IntentResolver.h"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

bool IntentResolver::LoadFromFile(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return false;

    try {
        json j = json::parse(f);
        for (auto& entry : j.at("intents")) {
            IntentEntry e;
            e.name        = entry.at("name").get<std::string>();
            std::string t = entry.at("type").get<std::string>();

            if (t == "DirectControl")  e.type = IntentType::DirectControl;
            else if (t == "RunSequence")  e.type = IntentType::RunSequence;
            else if (t == "StartChecklist") e.type = IntentType::StartChecklist;
            else e.type = IntentType::Unknown;

            e.controlId   = entry.value("control", "");
            e.controlValue= entry.value("value", "");
            e.resourceId  = entry.value("resource_id", "");
            e.responseText= entry.value("response", "");

            for (auto& p : entry.at("phrases")) {
                e.phrases.push_back(Normalize(p.get<std::string>()));
            }
            entries_.push_back(std::move(e));
        }
    } catch (...) {
        return false;
    }
    return true;
}

void IntentResolver::Clear() { entries_.clear(); }

IntentResult IntentResolver::Resolve(const std::string& text) const {
    std::string normalized = Normalize(text);
    IntentResult best;
    best.score = 0.0f;

    for (const auto& entry : entries_) {
        for (const auto& phrase : entry.phrases) {
            float score = MatchScore(normalized, phrase);
            if (score > best.score) {
                best.score        = score;
                best.intentName   = entry.name;
                best.type         = entry.type;
                best.controlId    = entry.controlId;
                best.controlValue = entry.controlValue;
                best.resourceId   = entry.resourceId;
                best.responseText = entry.responseText;
            }
        }
    }

    // Require minimum score of 0.6 to fire
    if (best.score < 0.6f) {
        best.type = IntentType::Unknown;
    }
    return best;
}

std::string IntentResolver::Normalize(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool lastSpace = false;
    for (char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            lastSpace = false;
        } else if (!lastSpace && !out.empty()) {
            out += ' ';
            lastSpace = true;
        }
    }
    // Trim trailing space
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

float IntentResolver::MatchScore(const std::string& input,
                                  const std::string& phrase) {
    if (input == phrase) return 1.0f;
    if (input.find(phrase) != std::string::npos) return 0.95f;

    // Word-level Jaccard similarity
    auto split = [](const std::string& s) {
        std::vector<std::string> words;
        std::istringstream iss(s);
        std::string w;
        while (iss >> w) words.push_back(w);
        return words;
    };

    auto inputWords  = split(input);
    auto phraseWords = split(phrase);

    int matches = 0;
    for (const auto& pw : phraseWords) {
        if (std::find(inputWords.begin(), inputWords.end(), pw) != inputWords.end()) {
            ++matches;
        }
    }

    int total = static_cast<int>(
        inputWords.size() + phraseWords.size() - matches);
    if (total == 0) return 0.0f;
    return static_cast<float>(matches) / static_cast<float>(total);
}
```

---

### 5.4 ConversationManager

**File:** `src/conversation/ConversationManager.h`

```cpp
#pragma once
#include "IntentResolver.h"
#include "IntentResult.h"
#include <string>
#include <memory>

class VoiceManager;
class DCSBIOSInterface;
class SequenceRunner;
class ChecklistManager;
class UIEventQueue;

class ConversationManager {
public:
    ConversationManager(VoiceManager& voice,
                        DCSBIOSInterface& dcs,
                        SequenceRunner& seq,
                        ChecklistManager& checklist,
                        UIEventQueue& queue);

    // Load intent definitions for the current aircraft
    bool LoadAircraftIntents(const std::string& aircraft);

    // Entry point: called by VoiceManager on every transcript
    void ProcessSpeech(const std::string& text, float confidence);

    // Entry point: called by DebugPanel manual command entry
    void InjectCommand(const std::string& text);

private:
    void DispatchIntent(const IntentResult& result, const std::string& rawText);
    void HandleDirectControl(const IntentResult& result);
    void HandleRunSequence(const IntentResult& result);
    void HandleStartChecklist(const IntentResult& result);
    void HandleUnknown(const std::string& rawText);
    void PushIntentTrace(const IntentResult& result, const std::string& raw);

    VoiceManager&     voice_;
    DCSBIOSInterface& dcs_;
    SequenceRunner&   seq_;
    ChecklistManager& checklist_;
    UIEventQueue&     uiQueue_;

    IntentResolver    resolver_;
    std::string       currentAircraft_;
};
```

**File:** `src/conversation/ConversationManager.cpp`

```cpp
#include "ConversationManager.h"
#include "../core/VoiceManager.h"
#include "../dcs/DCSBIOSInterface.h"
#include "../sequencing/SequenceRunner.h"
#include "../sequencing/ChecklistManager.h"
#include "../ui/UIEventQueue.h"
#include "../ui/UIEvent.h"
#include <algorithm>

ConversationManager::ConversationManager(VoiceManager& voice,
                                          DCSBIOSInterface& dcs,
                                          SequenceRunner& seq,
                                          ChecklistManager& checklist,
                                          UIEventQueue& queue)
    : voice_(voice), dcs_(dcs), seq_(seq)
    , checklist_(checklist), uiQueue_(queue)
{}

bool ConversationManager::LoadAircraftIntents(const std::string& aircraft) {
    currentAircraft_ = aircraft;
    resolver_.Clear();

    // Map aircraft name to intent file
    std::string file;
    if (aircraft.find("F-4E") != std::string::npos)  file = "data/intents/f4e_intents.json";
    else if (aircraft.find("F-14") != std::string::npos) file = "data/intents/f14_intents.json";
    else {
        // Fallback: try to derive filename from aircraft string
        std::string safe = aircraft;
        std::transform(safe.begin(), safe.end(), safe.begin(), ::tolower);
        file = "data/intents/" + safe + "_intents.json";
    }

    return resolver_.LoadFromFile(file);
}

void ConversationManager::ProcessSpeech(const std::string& text, float confidence) {
    // Low confidence — ask for a repeat
    if (confidence < 0.55f) {
        voice_.Speak("Say again?", false);
        return;
    }

    // If checklist is active, route to checklist first
    if (checklist_.GetState() == ChecklistManager::State::WaitingResponse) {
        bool consumed = checklist_.HandleInput(text);
        if (consumed) return;
    }

    IntentResult result = resolver_.Resolve(text);
    PushIntentTrace(result, text);
    DispatchIntent(result, text);
}

void ConversationManager::InjectCommand(const std::string& text) {
    // Bypass confidence check; same routing as speech
    ProcessSpeech(text, 1.0f);
}

void ConversationManager::DispatchIntent(const IntentResult& result,
                                          const std::string& rawText) {
    switch (result.type) {
    case IntentType::DirectControl:   HandleDirectControl(result);  break;
    case IntentType::RunSequence:     HandleRunSequence(result);    break;
    case IntentType::StartChecklist:  HandleStartChecklist(result); break;
    default:                          HandleUnknown(rawText);       break;
    }
}

void ConversationManager::HandleDirectControl(const IntentResult& result) {
    dcs_.SendControl(result.controlId, result.controlValue);

    std::string resp = result.responseText.empty()
                       ? "Roger."
                       : result.responseText;
    voice_.Speak(resp, false);
}

void ConversationManager::HandleRunSequence(const IntentResult& result) {
    // Load sequence definition
    std::string path = "data/sequences/" + result.resourceId + ".json";
    SequenceDefinition def;
    if (!SequenceDefinition::LoadFromFile(path, def)) {
        voice_.Speak("I couldn't find that sequence.", false);
        return;
    }

    if (!seq_.Start(def)) {
        voice_.Speak("I'm already running a sequence. Abort first.", false);
        return;
    }
    // SequenceRunner speaks its own preamble
}

void ConversationManager::HandleStartChecklist(const IntentResult& result) {
    std::string path = "data/checklists/" + result.resourceId + ".json";
    ChecklistDefinition def;
    if (!ChecklistDefinition::LoadFromFile(path, def)) {
        voice_.Speak("I don't have that checklist.", false);
        return;
    }

    if (!checklist_.Start(def)) {
        voice_.Speak("A checklist is already running. Abort first.", false);
        return;
    }
}

void ConversationManager::HandleUnknown(const std::string& rawText) {
    // Only respond if it sounds like it was directed at Disco
    // Basic heuristic: contains "disco" or sounds like a command
    std::string lower = rawText;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    if (lower.find("disco") != std::string::npos) {
        voice_.Speak("I didn't catch that. Say again?", false);
    }
    // Otherwise stay silent — don't respond to background chatter
}

void ConversationManager::PushIntentTrace(const IntentResult& result,
                                           const std::string& raw) {
    UIEvent ev;
    ev.type                       = UIEvent::Type::IntentTrace;
    ev.intentTrace.rawText        = raw;
    ev.intentTrace.resolvedIntent = result.intentName.empty() ? "unknown"
                                                               : result.intentName;
    ev.intentTrace.resolvedAction = result.controlId.empty()
                                    ? result.resourceId
                                    : result.controlId + "=" + result.controlValue;
    ev.intentTrace.score          = result.score;
    uiQueue_.Push(ev);
}
```

---

### 5.5 Wiring VoiceManager → ConversationManager

In `Application::Initialize()`, after constructing `ConversationManager`, set the transcript callback on `VoiceManager`:

```cpp
// In Application.h
#include "conversation/ConversationManager.h"
// ...
private:
    std::unique_ptr<ConversationManager> conversationManager_;
```

```cpp
// In Application::Initialize(), after all managers are constructed:
conversationManager_ = std::make_unique<ConversationManager>(
    *voiceManager_, *dcsBios_, *sequenceRunner_,
    *checklistManager_, uiEventQueue_
);

// Wire transcript callback
voiceManager_->SetTranscriptCallback([this](const std::string& text, float conf) {
    conversationManager_->ProcessSpeech(text, conf);
});

// Load intents for whichever aircraft DCS reports
// At startup this may be empty; reload when aircraft name changes
std::string aircraft = dcsBios_->IsConnected()
                       ? dcsBios_->GetAircraftName()
                       : "";
if (!aircraft.empty()) {
    conversationManager_->LoadAircraftIntents(aircraft);
}
```

---

### 5.6 Dynamic Aircraft Intent Reload

When DCS connects or the pilot changes aircraft mid-session, the intent set must reload. In `DCSBIOSInterface`, register a callback on address `0x0000` (aircraft name) to trigger this:

```cpp
// In Application::Initialize(), after dcsBios_ is ready:
dcsBios_->RegisterAddressCallback(0x0000, [this](uint16_t, uint16_t) {
    std::string aircraft = dcsBios_->GetAircraftName();
    if (!aircraft.empty() && aircraft != lastLoadedAircraft_) {
        lastLoadedAircraft_ = aircraft;
        conversationManager_->LoadAircraftIntents(aircraft);
        LOG_INFO("Loaded intents for: " + aircraft);
    }
});
```

Add `std::string lastLoadedAircraft_` to `Application` private members.

> **Thread safety:** The `RegisterAddressCallback` fires on the DCSBIOS receiver thread. `LoadAircraftIntents()` reads a file and rebuilds `resolver_` — this is safe because no voice activity can fire during a file load in practice, but add a `std::mutex` around `resolver_` operations in `IntentResolver` if you observe any race conditions in testing.

---

### 5.7 DebugPanel Manual Command Entry — Final Wire

Remove the temporary test code from Step 4.10 and replace with the clean final version:

```cpp
void DebugPanel::OnSendCommand(wxCommandEvent&) {
    wxString cmd = m_cmdEntry->GetValue().Trim();
    if (cmd.IsEmpty()) return;

    // Route through ConversationManager exactly as if it came from ASR
    Application::Get().GetConversationManager().InjectCommand(cmd.ToStdString());
    m_cmdEntry->Clear();
}
```

This gives you a real-time command REPL in the Debug tab for testing any intent.

---

### 5.8 ModeBadge Update

When the system is running a sequence or checklist, update the mode badge on `MonitorPanel` to reflect the active mode. Add this to `SequenceRunner::PushUIUpdate()` and `ChecklistManager::PushUIUpdate()`:

**In SequenceRunner:**
```cpp
ev.status.modeName = (state_ == State::Running) ? "SEQ" : "DIRECT";
```

**In ChecklistManager:**
```cpp
ev.status.modeName = (state_ == State::WaitingResponse) ? "CHECKLIST" : "DIRECT";
```

Also push `modeName = "DIRECT"` in `ConversationManager::HandleDirectControl()`:
```cpp
UIEvent modeEv;
modeEv.type            = UIEvent::Type::StatusUpdate;
modeEv.status.modeName = "DIRECT";
uiQueue_.Push(modeEv);
```

---

### 5.9 Full End-to-End Smoke Test

With DCS World running, an F-4E spawned, and Disco launched:

1. **Speak:** "Gear down" → Hear "Gear coming down." → F-4E gear handle animates.
2. **Speak:** "Master arm on" → Hear "Master arm on. We're hot." → Master arm switch moves.
3. **Speak:** "Rig for landing" → Hear "Beginning Rig for Landing." → Multiple controls execute in sequence.
4. **Speak:** "Give me engine start" → Hear preamble → Hear "Battery?" → Say "check" → Hear "Fuel pumps?" → Complete the checklist.
5. **Type** "flaps down" in Debug command entry → Same result as speaking it.
6. **Check Debug tab:** Intent trace shows resolved intent name, action, and score for each command.
7. **Switch aircraft in DCS** (if second airframe available) → Intents reload automatically.
8. **Speak complete gibberish** → App stays silent (not directed at Disco) or says "say again" (if name is mentioned).

---

### 5.10 Step 5 Task Table

| # | Task | Est. Time | Priority |
|---|------|-----------|----------|
| 1 | Write `data/intents/f4e_intents.json` (15–20 core commands) | 1.5 hrs | Critical |
| 2 | Write `data/intents/f14_intents.json` (15–20 core commands) | 1.5 hrs | High |
| 3 | Implement `IntentResult.h` data types | 20 min | Critical |
| 4 | Implement `IntentResolver.h/.cpp` (load + resolve + match) | 1.5 hrs | Critical |
| 5 | Implement `ConversationManager.h/.cpp` (dispatch + handlers) | 2 hrs | Critical |
| 6 | Wire `VoiceManager` transcript callback to `ConversationManager` | 30 min | Critical |
| 7 | Add `conversationManager_` to `Application::Initialize()` | 30 min | Critical |
| 8 | Implement dynamic aircraft intent reload via `RegisterAddressCallback` | 45 min | High |
| 9 | Wire `DebugPanel::OnSendCommand` to `ConversationManager::InjectCommand` | 15 min | Critical |
| 10 | Implement `HandleUnknown` silence heuristic (directed vs. background) | 30 min | Medium |
| 11 | Update mode badge pushes in Sequence/Checklist/Direct handlers | 30 min | Medium |
| 12 | Run full end-to-end smoke test (8 items in 5.9) | 1 hr | Critical |
| 13 | Adjust match score threshold based on real-world testing | 30 min | High |

**Total estimated time: ~11.5 hours**

---

### 5.11 Step 5 Completion Criteria

- ✅ Speaking "gear down" reliably causes the F-4E gear handle to move in DCS.
- ✅ Speaking a sequence trigger phrase starts the correct multi-step procedure.
- ✅ Speaking a checklist trigger phrase starts the interactive checklist.
- ✅ Checklist verbal acknowledgments correctly advance the panel and audio.
- ✅ Typing any intent phrase in the Debug command entry produces identical behavior to speaking it.
- ✅ Debug tab IntentTrace panel shows resolved intent, action, and score for every input.
- ✅ Low-confidence ASR transcripts trigger "say again" rather than firing wrong commands.
- ✅ Background speech not directed at Disco does not trigger any action.
- ✅ Aircraft intent set reloads automatically when DCS reports a different aircraft name.
- ✅ Unknown intent while Disco's name is mentioned triggers a polite "say again" response.

---

## Common Pitfalls

### SequenceRunner

**Thread join on Abort().** If `Abort()` is called from the UI thread (e.g., pressing the abort button while a step is sleeping on `post_delay_ms`), the destructor's `thread_.join()` will block the UI. Use a non-blocking join with a deadline, or ensure `Abort()` only sets the flag and the destructor handles the join asynchronously.

**Post-delay survives abort.** The `std::this_thread::sleep_for()` calls inside `ExecuteStep` will not wake up when `abortFlag_` is set. Replace them with a loop that checks `abortFlag_` every 50ms, or use a `std::condition_variable` with a timeout. For post-delay values under 500ms this is acceptable latency; for longer delays (startup sequences can have 2–5 second gaps) a CV-based sleep is required.

**Momentary switch timing.** Some DCS-BIOS controls are momentary — they need a `1` followed by `0` 50–100ms later. Define these as two consecutive steps in the JSON with appropriate delays rather than trying to handle them as a special case in `ExecuteStep`.

### ChecklistManager

**Re-entrancy from detached threads.** `ReadCurrentItem()` and `AdvanceOrComplete()` are called from `std::thread([this] { ... }).detach()` which is a known footgun — if `ChecklistManager` is destroyed while a detached thread is sleeping, the `this` pointer becomes dangling. For v1 this is acceptable (the manager lives for the application lifetime), but note this for v2.

**"Say again" loop.** If the pilot consistently says something that partially matches an acknowledgment word (e.g., "not yet" contains "yet" but not an ack word) the system will loop on "say again" indefinitely. Add a counter: after 3 unrecognized responses, re-read the item verbatim and speak "respond with [expected response]".

### ConversationManager / IntentResolver

**Score threshold tuning.** The 0.6 threshold in `IntentResolver::Resolve()` is a starting point. In practice, short phrases like "gear up" will score very high against exact matches, but longer conversational phrases may score lower due to extra words. Run the Debug tab command entry with variations of your phrases and watch the score in the intent trace panel before flying in DCS.

**Aircraft name format.** DCS-BIOS reports aircraft names with variant suffixes (e.g., `"F-4E-45MC"` not `"F-4E"`). The `LoadAircraftIntents` function uses `find()` substring matching which handles this correctly. If a new module variant appears, verify the substring match covers it.

**Checklist intercept during sequence.** If a checklist is running and a sequence trigger phrase is spoken, the checklist `HandleInput` will likely not consume it (since it's not an acknowledgment word), and `DispatchIntent` will attempt to start a sequence. Decide whether this is desired behavior or whether the sequence should be blocked while a checklist is active. Add a guard in `HandleRunSequence` if needed:

```cpp
void ConversationManager::HandleRunSequence(const IntentResult& result) {
    if (checklist_.GetState() == ChecklistManager::State::WaitingResponse) {
        voice_.Speak("Finish the checklist first.", false);
        return;
    }
    // ... rest of handler
}
```

---

## Full Integration Completion Criteria

When all four steps are done, the following full-system scenario should work without human intervention after "Disco online" is heard:

1. Launch Disco → Hear "Disco online. Ready for your orders."
2. DCS status dot turns green within 3 seconds of DCS connecting.
3. Aircraft name shows correctly in Monitor tab.
4. Say "gear down" → gear moves in DCS.
5. Say "rig for landing" → multi-step sequence executes with voice callouts.
6. Say "give me the landing checklist" → interactive checklist runs.
7. Abort mid-checklist → panel clears, voice confirms.
8. Change aircraft in DCS → intents reload automatically.
9. All config settings (mic, mode, PTT) persist after app restart.
10. Debug tab shows live BIOS stream, ASR confidence, and intent traces throughout.

---

*End of Part 2 — IMPL_PLAN_PART2_Sequencer_Conversation.md*
