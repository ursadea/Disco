# 07: Aircraft Module System
## Creating Modular Aircraft Support

**Document:** 07 of 09  
**Phase:** 2-8 (Throughout)  
**Estimated Time:** Ongoing  
**Prerequisites:** Modes implemented

---

## 🎯 Goals

- ✅ Design modular aircraft architecture
- ✅ Implement F-4E Phantom II module
- ✅ Implement F-14 Tomcat module
- ✅ Create aircraft module template
- ✅ Support easy addition of new aircraft

---

## 📋 Aircraft Module Architecture

### Module Interface

**File: `include/jester/aircraft/aircraft_module.h`**

```cpp
#pragma once

#include <string>
#include <vector>
#include <map>
#include "../conversation/intent.h"

namespace Jester {

struct ControlDefinition {
    std::string name;
    std::string dcsbiosId;
    std::vector<std::string> validPositions;
    std::string currentPosition;
};

struct WeaponDefinition {
    std::string name;
    std::string type;  // "AAM", "AGM", "BOMB", "GUN"
    std::vector<std::string> selectModes;
    int quantity;
};

struct ChecklistDefinition {
    std::string name;
    std::string jsonPath;
};

struct SequenceDefinition {
    std::string name;
    std::string jsonPath;
};

class AircraftModule {
public:
    virtual ~AircraftModule() = default;
    
    // Identification
    virtual std::string GetAircraftName() const = 0;
    virtual std::string GetVariant() const = 0;
    
    // Controls
    virtual const std::vector<ControlDefinition>& GetControls() const = 0;
    virtual bool ExecuteControl(const std::string& name, const std::string& position) = 0;
    
    // Weapons
    virtual const std::vector<WeaponDefinition>& GetWeapons() const = 0;
    virtual bool SelectWeapon(const std::string& weapon) = 0;
    
    // Procedures
    virtual const std::vector<SequenceDefinition>& GetSequences() const = 0;
    virtual const std::vector<ChecklistDefinition>& GetChecklists() const = 0;
    
    // State
    virtual void UpdateState(const DCSState& state) = 0;
    virtual std::string GetStateInfo(const std::string& query) const = 0;
    
    // Patterns
    virtual std::string GetPatternsPath() const = 0;
};

} // namespace Jester
```

---

## 🛩️ F-4E Phantom II Module

### Implementation

**File: `include/jester/aircraft/f4e_module.h`**

```cpp
#pragma once

#include "aircraft_module.h"

namespace Jester {

class F4EModule : public AircraftModule {
public:
    F4EModule();
    
    // Identification
    std::string GetAircraftName() const override { return "F-4E Phantom II"; }
    std::string GetVariant() const override { return "F-4E"; }
    
    // Controls
    const std::vector<ControlDefinition>& GetControls() const override;
    bool ExecuteControl(const std::string& name, const std::string& position) override;
    
    // Weapons
    const std::vector<WeaponDefinition>& GetWeapons() const override;
    bool SelectWeapon(const std::string& weapon) override;
    
    // Procedures
    const std::vector<SequenceDefinition>& GetSequences() const override;
    const std::vector<ChecklistDefinition>& GetChecklists() const override;
    
    // State
    void UpdateState(const DCSState& state) override;
    std::string GetStateInfo(const std::string& query) const override;
    
    // Patterns
    std::string GetPatternsPath() const override;

private:
    std::vector<ControlDefinition> controls_;
    std::vector<WeaponDefinition> weapons_;
    std::vector<SequenceDefinition> sequences_;
    std::vector<ChecklistDefinition> checklists_;
    
    DCSState currentState_;
    
    void InitializeControls();
    void InitializeWeapons();
    void InitializeSequences();
    void InitializeChecklists();
};

} // namespace Jester
```

**File: `src/aircraft/f4e_module.cpp`**

```cpp
#include "jester/aircraft/f4e_module.h"

namespace Jester {

F4EModule::F4EModule() {
    InitializeControls();
    InitializeWeapons();
    InitializeSequences();
    InitializeChecklists();
}

void F4EModule::InitializeControls() {
    // Landing gear
    controls_.push_back({
        "GEAR",
        "GEAR_LEVER",
        {"UP", "DOWN"},
        "UP"
    });
    
    // Flaps
    controls_.push_back({
        "FLAPS",
        "FLAP_SWITCH",
        {"UP", "HALF", "FULL"},
        "UP"
    });
    
    // Master arm
    controls_.push_back({
        "MASTER_ARM",
        "MASTER_ARM_SW",
        {"SAFE", "ON"},
        "SAFE"
    });
    
    // Hook
    controls_.push_back({
        "HOOK",
        "HOOK_LEVER",
        {"UP", "DOWN"},
        "UP"
    });
    
    // Speed brake
    controls_.push_back({
        "SPEED_BRAKE",
        "SPEED_BRAKE_SWITCH",
        {"IN", "OUT", "HOLD"},
        "IN"
    });
    
    // (Add more controls...)
}

void F4EModule::InitializeWeapons() {
    // AIM-7 Sparrow
    weapons_.push_back({
        "AIM-7 Sparrow",
        "AAM",
        {"SPARROW"},
        4
    });
    
    // AIM-9 Sidewinder
    weapons_.push_back({
        "AIM-9 Sidewinder",
        "AAM",
        {"SIDEWINDER"},
        4
    });
    
    // AGM-65 Maverick
    weapons_.push_back({
        "AGM-65 Maverick",
        "AGM",
        {"MAVERICK"},
        6
    });
    
    // Bombs
    weapons_.push_back({
        "Mk-82",
        "BOMB",
        {"BOMBS"},
        12
    });
    
    // Gun
    weapons_.push_back({
        "M61 Vulcan",
        "GUN",
        {"GUN"},
        640
    });
}

void F4EModule::InitializeSequences() {
    sequences_.push_back({
        "Cold Start",
        "data/sequences/f4e_cold_start.json"
    });
    
    sequences_.push_back({
        "Rig for Landing",
        "data/sequences/f4e_landing.json"
    });
    
    sequences_.push_back({
        "Air-to-Air Setup",
        "data/sequences/f4e_a2a.json"
    });
    
    sequences_.push_back({
        "Air-to-Ground Setup",
        "data/sequences/f4e_a2g.json"
    });
}

void F4EModule::InitializeChecklists() {
    checklists_.push_back({
        "Pre-Flight",
        "data/checklists/f4e_preflight.json"
    });
    
    checklists_.push_back({
        "Engine Start",
        "data/checklists/f4e_engine_start.json"
    });
    
    checklists_.push_back({
        "Before Takeoff",
        "data/checklists/f4e_before_takeoff.json"
    });
    
    checklists_.push_back({
        "Landing",
        "data/checklists/f4e_landing.json"
    });
}

bool F4EModule::ExecuteControl(const std::string& name, const std::string& position) {
    // Find control
    for (auto& control : controls_) {
        if (control.name == name) {
            // Validate position
            auto it = std::find(control.validPositions.begin(),
                              control.validPositions.end(),
                              position);
            if (it == control.validPositions.end()) {
                return false;  // Invalid position
            }
            
            // Send to DCS-BIOS
            // (Implementation depends on DCS manager)
            control.currentPosition = position;
            return true;
        }
    }
    
    return false;  // Control not found
}

void F4EModule::UpdateState(const DCSState& state) {
    currentState_ = state;
    
    // Update control positions based on state
    // (Read from DCS-BIOS)
}

std::string F4EModule::GetStateInfo(const std::string& query) const {
    if (query == "altitude") {
        return std::to_string((int)currentState_.altitude) + " feet";
    } else if (query == "speed") {
        return std::to_string((int)currentState_.speed) + " knots";
    } else if (query == "fuel") {
        return std::to_string((int)currentState_.fuel) + " pounds";
    }
    
    return "Unknown";
}

std::string F4EModule::GetPatternsPath() const {
    return "data/patterns/f4e_commands.json";
}

const std::vector<ControlDefinition>& F4EModule::GetControls() const {
    return controls_;
}

const std::vector<WeaponDefinition>& F4EModule::GetWeapons() const {
    return weapons_;
}

const std::vector<SequenceDefinition>& F4EModule::GetSequences() const {
    return sequences_;
}

const std::vector<ChecklistDefinition>& F4EModule::GetChecklists() const {
    return checklists_;
}

bool F4EModule::SelectWeapon(const std::string& weapon) {
    // Find weapon
    for (const auto& wpn : weapons_) {
        if (wpn.name == weapon) {
            // Send weapon selection to DCS
            return true;
        }
    }
    
    return false;
}

} // namespace Jester
```

---

## 🛩️ F-14 Tomcat Module

### Key Differences from F-4E

```cpp
class F14Module : public AircraftModule {
public:
    F14Module();
    
    std::string GetAircraftName() const override { return "F-14 Tomcat"; }
    std::string GetVariant() const override { return "F-14B"; }
    
    // F-14 specific features
    bool SetRadarMode(const std::string& mode);
    bool SetWingSweep(int degrees);
    bool SelectPhoenix(int station);
    
    // RIO (backseat) controls
    class RIOControls {
    public:
        bool TuneTACAN(int channel, bool xBand);
        bool SetRadarRange(int miles);
        bool SetBarScan(int bars);
        bool IFFInterrogate();
    };
    
    RIOControls& GetRIOControls();

private:
    std::unique_ptr<RIOControls> rioControls_;
    
    void InitializeF14Weapons();  // Phoenix, etc.
};
```

---

## 🔧 Aircraft Module Factory

**File: `include/jester/aircraft/aircraft_factory.h`**

```cpp
#pragma once

#include "aircraft_module.h"
#include <memory>

namespace Jester {

class AircraftFactory {
public:
    static std::unique_ptr<AircraftModule> Create(const std::string& aircraftType);
    
    static std::vector<std::string> GetSupportedAircraft();
};

} // namespace Jester
```

**Implementation:**

```cpp
#include "f4e_module.h"
#include "f14_module.h"

std::unique_ptr<AircraftModule> AircraftFactory::Create(const std::string& type) {
    if (type == "F-4E" || type == "f4e") {
        return std::make_unique<F4EModule>();
    } else if (type == "F-14" || type == "f14") {
        return std::make_unique<F14Module>();
    }
    
    return nullptr;
}

std::vector<std::string> AircraftFactory::GetSupportedAircraft() {
    return {"F-4E Phantom II", "F-14 Tomcat"};
}
```

---

## 📝 Creating New Aircraft Module Template

### Step-by-Step Guide

1. **Create header file**: `include/jester/aircraft/YOUR_AIRCRAFT_module.h`
2. **Inherit from AircraftModule**
3. **Implement required methods**
4. **Define controls** in InitializeControls()
5. **Define weapons** in InitializeWeapons()
6. **Create sequences** JSON files
7. **Create checklists** JSON files
8. **Create patterns** JSON file
9. **Add to factory**
10. **Test all modes**

---

## 🧪 Testing Aircraft Modules

```cpp
class AircraftModuleTest : public ::testing::Test {
protected:
    std::unique_ptr<AircraftModule> module_;
    
    void SetUp() override {
        module_ = AircraftFactory::Create("F-4E");
        ASSERT_NE(module_, nullptr);
    }
};

TEST_F(AircraftModuleTest, ControlsInitialized) {
    auto controls = module_->GetControls();
    EXPECT_GT(controls.size(), 0);
    
    // Check for essential controls
    bool hasGear = false;
    for (const auto& ctrl : controls) {
        if (ctrl.name == "GEAR") {
            hasGear = true;
            break;
        }
    }
    EXPECT_TRUE(hasGear);
}

TEST_F(AircraftModuleTest, ExecuteGearDown) {
    EXPECT_TRUE(module_->ExecuteControl("GEAR", "DOWN"));
}

TEST_F(AircraftModuleTest, WeaponsAvailable) {
    auto weapons = module_->GetWeapons();
    EXPECT_GT(weapons.size(), 0);
}
```

---

## ✅ Validation

- [ ] F-4E module complete
- [ ] F-14 module complete
- [ ] All controls defined
- [ ] All weapons defined
- [ ] Sequences working
- [ ] Checklists working
- [ ] Factory pattern works
- [ ] Easy to add new aircraft

---

**Next:** [08_Testing_Strategy.md](./08_Testing_Strategy.md)
