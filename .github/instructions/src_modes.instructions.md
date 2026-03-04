# src/modes - Mode Controller and Aircraft Modules

## Purpose
Mode management (DirectControl, Automation, Information, etc.) and aircraft-specific implementations.

## Key Files
- `ModeController.h/cpp` - Mode switching and lifecycle
- `Mode.h` - Mode enumeration and base interface
- `DirectControlMode.h/cpp` - Direct pilot control mode
- `aircraft/AircraftModule.h` - Base class for aircraft
- `aircraft/F4EModule.h/cpp` - F-4E Phantom II implementation

## Mode System

### Mode Types
```cpp
enum class Mode {
    DirectControl,      // Mode 1: Direct pilot control
    SemiAutomation,     // Mode 2: Pilot semi-automation
    Information,        // Mode 3: Information queries
    Educational,        // Mode 4: Educational/tutorial
    DirectWSO,          // Mode 5: Direct WSO/RIO control
    WSOAutomation,      // Mode 6: WSO/RIO automation
    InteractiveChecklist, // Mode 7: Interactive checklists
    Banter              // Mode 8: Banter overlay
};
```

### Mode Controller Pattern
```cpp
class ModeController {
public:
    void SetMode(Mode newMode);
    Mode GetCurrentMode() const;
    
    void ProcessIntent(const Intent& intent);
    
private:
    Mode currentMode_;
    std::unique_ptr<DirectControlMode> directControlMode_;
    // ... other mode handlers
};
```

## Aircraft Module Pattern

### CRITICAL: Proper Initialization
```cpp
// ❌ BAD - This is the current F4EModule bug:
class F4EModule : public AircraftModule {
public:
    F4EModule() = default;  // Doesn't call init methods!
    
    void InitializeControls();   // Never called!
    void InitializeWeapons();    // Never called!
    void InitializeChecklists(); // Never called!
};

// ✅ GOOD - Always call initialization in constructor:
class F4EModule : public AircraftModule {
public:
    F4EModule() {
        InitializeControls();
        InitializeWeapons();
        InitializeChecklists();
    }
    
private:
    void InitializeControls();
    void InitializeWeapons();
    void InitializeChecklists();
};
```

### Initialization Methods Pattern
```cpp
class F4EModule : public AircraftModule {
private:
    void InitializeControls() {
        // MUST populate controls_ map
        controls_["LANDING_GEAR_TOGGLE"] = ControlInfo{
            "Landing Gear Toggle",
            "Toggle landing gear up/down",
            1, 100, 1.0  // device, code, value
        };
        
        controls_["MASTER_ARM_ON"] = ControlInfo{
            "Master Arm On",
            "Enable master armament switch",
            2, 201, 1.0
        };
        
        // Add all available controls
    }
    
    void InitializeWeapons() {
        weapons_["AIM-7"] = WeaponInfo{
            "AIM-7 Sparrow",
            WeaponType::MissileRadar,
            8  // max count
        };
        
        weapons_["AIM-9"] = WeaponInfo{
            "AIM-9 Sidewinder", 
            WeaponType::MissileInfrared,
            4
        };
    }
    
    void InitializeChecklists() {
        checklistIds_.push_back("f4e_cold_start");
        checklistIds_.push_back("f4e_engine_start");
        checklistIds_.push_back("f4e_takeoff");
        checklistIds_.push_back("f4e_landing");
    }
};
```

### Base Class Contract
```cpp
class AircraftModule {
public:
    virtual ~AircraftModule() = default;
    
    // Queries
    virtual std::string GetName() const = 0;
    virtual std::string GetStateInfo(const std::string& query) const = 0;
    
    // Control access
    virtual const ControlMap& GetControls() const { return controls_; }
    virtual const WeaponMap& GetWeapons() const { return weapons_; }
    virtual const std::vector<std::string>& GetChecklistIds() const { return checklistIds_; }
    
protected:
    ControlMap controls_;
    WeaponMap weapons_;
    std::vector<std::string> checklistIds_;
};
```

## Mode Implementation Patterns

### Direct Control Mode
```cpp
class DirectControlMode {
public:
    DirectControlMode(
        DiscoExportInterface* exportInterface,
        DiscoCommandTable* commandTable,
        AircraftModule* aircraft
    );
    
    void HandleIntent(const Intent& intent);
    
private:
    void ExecuteControl(const std::string& controlId);
    void ValidateControl(const std::string& controlId);
};

// Usage:
void DirectControlMode::HandleIntent(const Intent& intent) {
    if (intent.type == IntentType::Control) {
        ExecuteControl(intent.controlId);
    }
}

void DirectControlMode::ExecuteControl(const std::string& controlId) {
    // Verify control exists in aircraft
    const auto& controls = aircraft_->GetControls();
    if (controls.find(controlId) == controls.end()) {
        DISCO_LOG_WARN("Control not available: {}", controlId);
        return;
    }
    
    // Get command from table
    auto action = commandTable_->GetAction(controlId);
    if (!action) {
        DISCO_LOG_ERROR("No command table entry for: {}", controlId);
        return;
    }
    
    // Execute
    exportInterface_->SendClick(action->device, action->code, action->value);
}
```

## Integration Points

### With Intent Pipeline
```cpp
// Intent pipeline dispatches to mode controller
void IntentPipeline::ProcessIntent(const Intent& intent) {
    modeController_->ProcessIntent(intent);
}

// Mode controller routes to active mode
void ModeController::ProcessIntent(const Intent& intent) {
    switch (currentMode_) {
        case Mode::DirectControl:
            directControlMode_->HandleIntent(intent);
            break;
        case Mode::SemiAutomation:
            // ...
            break;
        // ...
    }
}
```

### With Aircraft Selection
```cpp
// Switch aircraft (updates available controls/weapons/checklists)
void ModeController::SetAircraft(const std::string& aircraftType) {
    if (aircraftType == "F-4E") {
        currentAircraft_ = std::make_unique<F4EModule>();
    } else if (aircraftType == "F-14") {
        currentAircraft_ = std::make_unique<F14Module>();
    }
    
    // Update all modes with new aircraft
    directControlMode_->SetAircraft(currentAircraft_.get());
}
```

## Common Issues

### ❌ Don't: Create module without calling Init methods
```cpp
F4EModule::F4EModule() = default;  // Empty vectors!
```

### ✅ Do: Initialize in constructor
```cpp
F4EModule::F4EModule() {
    InitializeControls();
    InitializeWeapons();
    InitializeChecklists();
}
```

### ❌ Don't: Forget to register controls
```cpp
void F4EModule::InitializeControls() {
    // Empty! No controls registered!
}
```

### ✅ Do: Populate all control maps
```cpp
void F4EModule::InitializeControls() {
    controls_["CONTROL_ID_1"] = ControlInfo{...};
    controls_["CONTROL_ID_2"] = ControlInfo{...};
    // Register ALL available controls
}
```

### ❌ Don't: Use mismatched control IDs
```cpp
// Intent uses "GEAR_TOGGLE"
// Aircraft module uses "LANDING_GEAR_TOGGLE" 
// Command table uses "gear_toggle"
// These won't match!
```

### ✅ Do: Align all control ID naming
```cpp
// Use consistent naming everywhere:
// Intent: "LANDING_GEAR_TOGGLE"
// Aircraft: controls_["LANDING_GEAR_TOGGLE"]
// CommandTable: actions["LANDING_GEAR_TOGGLE"]
```

## Current Issues in This Subsystem
- **F4EModule initialization bug**: defaulted constructor doesn't call Init methods
- Control name alignment issues across intent/aircraft/command table
- F-14 module not implemented (Mode 5/6)
- Educational mode not implemented (Mode 4)
- Information mode responses are placeholders (Mode 3)

## When Adding Code Here
1. **ALWAYS call Init methods in aircraft constructor**
2. Maintain control ID naming consistency across all layers
3. Validate controls exist before executing
4. Handle mode-specific state properly
5. Add tests for new aircraft modules
6. Document available controls/weapons in aircraft

## Testing Aircraft Modules
```cpp
TEST(F4EModuleTest, InitializesControls) {
    F4EModule module;
    
    const auto& controls = module.GetControls();
    EXPECT_FALSE(controls.empty());
    EXPECT_NE(controls.find("LANDING_GEAR_TOGGLE"), controls.end());
}

TEST(F4EModuleTest, InitializesWeapons) {
    F4EModule module;
    
    const auto& weapons = module.GetWeapons();
    EXPECT_FALSE(weapons.empty());
    EXPECT_NE(weapons.find("AIM-7"), weapons.end());
}

TEST(F4EModuleTest, InitializesChecklists) {
    F4EModule module;
    
    const auto& checklists = module.GetChecklistIds();
    EXPECT_FALSE(checklists.empty());
    EXPECT_NE(std::find(checklists.begin(), checklists.end(), "f4e_cold_start"),
              checklists.end());
}
```

## Adding New Aircraft
1. Create `YourAircraftModule.h/cpp` in `aircraft/`
2. Inherit from `AircraftModule`
3. **Implement constructor that calls all Init methods**
4. Implement `InitializeControls()`, `InitializeWeapons()`, `InitializeChecklists()`
5. Implement `GetName()` and `GetStateInfo()`
6. Create corresponding command table JSON: `YourAircraft_CommandTable.json`
7. Add unit tests
8. Register in mode controller aircraft selection
