# 06: Operational Mode Implementations
## Building All 8 Operating Modes

**Document:** 06 of 09  
**Phase:** 2-6 (Weeks 4-13)  
**Estimated Time:** 10 weeks  
**Prerequisites:** Document 05 complete

---

## 🎯 Overview

Implement all 8 operational modes from the functionality guide:
1. Direct Pilot Control
2. Pilot Semi-Automation  
3. Information Mode
4. Educational Mode
5. Direct WSO/RIO Control
6. WSO/RIO Task Automation
7. Interactive Checklists
8. Banter Mode (Overlay)

---

## 📋 Mode 1: Direct Control (Week 4)

### Implementation

**File: `include/jester/modes/direct_control_mode.h`**

```cpp
#pragma once

#include "mode_handler.h"
#include "../dcs/dcs_manager.h"

namespace Jester {

class DirectControlMode : public ModeHandler {
public:
    DirectControlMode(DCSManager& dcsManager);
    
    bool HandleIntent(const Intent& intent) override;
    std::string GenerateResponse(const Intent& intent) override;
    
private:
    DCSManager& dcs_;
    
    bool ExecuteControl(const std::string& control, 
                       const std::string& position);
    
    std::map<std::string, std::string> controlMappings_;
};

} // namespace Jester
```

**Implementation:**

```cpp
bool DirectControlMode::HandleIntent(const Intent& intent) {
    if (intent.type != IntentType::DIRECT_COMMAND) {
        return false;
    }
    
    auto control = intent.parameters.at("control");
    auto position = intent.parameters.at("position");
    
    return ExecuteControl(control, position);
}

bool DirectControlMode::ExecuteControl(const std::string& control, 
                                       const std::string& position) {
    // Map to DCS-BIOS control
    std::string dcsbiosControl = controlMappings_[control];
    
    // Send to DCS
    return dcs_.SendControl(dcsbiosControl, position);
}
```

### Commands

- Gear up/down
- Flaps positions
- Master arm on/off
- Hook up/down
- Speed brake
- Arresting hook

---

## 📋 Mode 2: Semi-Automation (Week 5)

### Sequence Definitions

**File: `data/sequences/f4e_landing.json`**

```json
{
  "sequence": "rig_for_landing",
  "aircraft": "F-4E",
  "steps": [
    {
      "action": "set_control",
      "control": "GEAR",
      "position": "DOWN",
      "delay_ms": 500
    },
    {
      "action": "set_control",
      "control": "FLAPS",
      "position": "FULL",
      "delay_ms": 1000
    },
    {
      "action": "set_control",
      "control": "HOOK",
      "position": "DOWN",
      "delay_ms": 0
    },
    {
      "action": "set_control",
      "control": "MASTER_ARM",
      "position": "SAFE",
      "delay_ms": 0
    }
  ],
  "responses": {
    "start": "Roger, rigging for landing",
    "complete": "Aircraft configured for landing"
  }
}
```

### Sequence Engine

```cpp
class SequenceEngine {
public:
    bool LoadSequence(const std::string& sequencePath);
    void Execute(const std::string& sequenceName);
    void Pause();
    void Resume();
    void Abort();
    
    bool IsExecuting() const;
    float GetProgress() const;
    
private:
    struct Step {
        std::string action;
        std::map<std::string, std::string> parameters;
        int delayMs;
    };
    
    std::vector<Step> currentSequence_;
    size_t currentStep_;
    bool executing_;
    
    void ExecuteStep(const Step& step);
};
```

---

## 📋 Mode 3: Information Queries (Week 6)

### State Queries

```cpp
class InformationMode : public ModeHandler {
public:
    bool HandleIntent(const Intent& intent) override;
    std::string GenerateResponse(const Intent& intent) override;
    
private:
    std::string QueryAltitude();
    std::string QueryHeading();
    std::string QuerySpeed();
    std::string QueryFuel();
    std::string QueryWeaponStatus();
};
```

### Example Responses

```cpp
std::string InformationMode::QueryAltitude() {
    float altitude = dcs_.GetState().altitude;
    
    std::ostringstream ss;
    ss << "Altitude is " << std::fixed << std::setprecision(0) 
       << altitude << " feet";
    return ss.str();
}
```

---

## 📋 Mode 4: Educational (Week 7)

### Knowledge Base

**File: `data/training/f4e_systems.json`**

```json
{
  "topic": "engine_start",
  "steps": [
    {
      "instruction": "Set battery switch to ON",
      "control": "BATTERY",
      "position": "ON"
    },
    {
      "instruction": "Turn on fuel pumps",
      "control": "FUEL_PUMPS",
      "position": "ON"
    },
    {
      "instruction": "Set throttles to IDLE",
      "control": "THROTTLE",
      "position": "IDLE"
    }
  ]
}
```

### Educational Handler

```cpp
class EducationalMode : public ModeHandler {
public:
    bool HandleIntent(const Intent& intent) override;
    void ProvideHelp(const std::string& topic);
    
private:
    struct HelpTopic {
        std::string name;
        std::vector<std::string> steps;
    };
    
    std::map<std::string, HelpTopic> topics_;
    int currentStep_;
};
```

---

## 📋 Mode 5-6: WSO/RIO Commands (Week 8)

### Backseat Controls

```cpp
class WSOMode : public ModeHandler {
public:
    // Direct commands
    bool SetRadarMode(const std::string& mode);
    bool TuneTACAN(int channel, bool xBand);
    bool SelectWeapon(const std::string& weapon);
    
    // Task automation
    bool LockTarget(int targetId);
    bool EngageWithWeapon(const std::string& weapon);
    bool DesignateGround Target(float lat, float lon);
};
```

---

## 📋 Mode 7: Checklists (Week 9)

### Checklist Format

**File: `data/checklists/f4e_preflight.json`**

```json
{
  "checklist": "preflight",
  "aircraft": "F-4E",
  "items": [
    {
      "challenge": "Canopy",
      "response": "Closed and locked",
      "verification": "CANOPY_CLOSED"
    },
    {
      "challenge": "Ejection seat",
      "response": "Armed",
      "verification": "SEAT_ARMED"
    },
    {
      "challenge": "Flight controls",
      "response": "Checked",
      "verification": "MANUAL"
    }
  ]
}
```

### Checklist Engine

```cpp
class ChecklistMode : public ModeHandler {
public:
    void StartChecklist(const std::string& checklistName);
    void ReadNextItem();
    void ConfirmItem(bool confirmed);
    
    bool IsComplete() const;
    float GetProgress() const;
    
private:
    struct ChecklistItem {
        std::string challenge;
        std::string expectedResponse;
        std::string verification;
        bool completed;
    };
    
    std::vector<ChecklistItem> items_;
    size_t currentItem_;
};
```

---

## 📋 Mode 8: Banter (Overlay)

### Contextual Responses

```cpp
class BanterMode : public ModeHandler {
public:
    std::string GenerateBanter(const DCSState& state);
    
private:
    struct BanterCondition {
        std::function<bool(const DCSState&)> condition;
        std::vector<std::string> responses;
    };
    
    std::vector<BanterCondition> banterLibrary_;
    
    void InitializeBanter();
};
```

### Example Conditions

```cpp
void BanterMode::InitializeBanter() {
    // Low fuel
    banterLibrary_.push_back({
        [](const DCSState& s) { return s.fuel < 1000; },
        {
            "We're getting low on gas",
            "Fuel's running low, boss",
            "Better find that tanker soon"
        }
    });
    
    // High G
    banterLibrary_.push_back({
        [](const DCSState& s) { return s.gForce > 7.0; },
        {
            "That's a lot of Gs!",
            "Easy on the stick!",
            "My kidneys!"
        }
    });
}
```

---

## 🧪 Testing Each Mode

### Mode Testing Template

```cpp
TEST(DirectControlMode, GearDown) {
    MockDCSManager dcs;
    DirectControlMode mode(dcs);
    
    Intent intent;
    intent.type = IntentType::DIRECT_COMMAND;
    intent.command = "GEAR_DOWN";
    intent.parameters = {{"control", "GEAR"}, {"position", "DOWN"}};
    
    EXPECT_TRUE(mode.HandleIntent(intent));
    EXPECT_EQ(dcs.GetLastControl(), "GEAR");
    EXPECT_EQ(dcs.GetLastPosition(), "DOWN");
}
```

---

## ✅ Validation Checklist

### Mode 1
- [ ] All direct controls work
- [ ] Immediate execution
- [ ] Proper acknowledgment

### Mode 2
- [ ] Sequences load from JSON
- [ ] Multi-step execution
- [ ] Pause/resume works
- [ ] Abort works

### Mode 3
- [ ] State queries accurate
- [ ] Natural language responses
- [ ] Handles unavailable data

### Mode 4
- [ ] Step-by-step instructions
- [ ] Can pause for questions
- [ ] Context retention

### Mode 5-6
- [ ] Backseat controls work
- [ ] Task automation functional
- [ ] Progress reporting

### Mode 7
- [ ] Challenge-response dialogue
- [ ] Progress tracking
- [ ] Verification checks

### Mode 8
- [ ] Context-aware banter
- [ ] Not intrusive
- [ ] Mission-relevant

---

**Next:** [07_Aircraft_Modules.md](./07_Aircraft_Modules.md)
