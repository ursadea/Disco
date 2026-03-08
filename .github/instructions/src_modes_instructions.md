# src/modes - Mode Controller and Aircraft Modules

## Key Files
- `ModeController.h/cpp` - Mode switching
- `DirectControlMode.h/cpp` - Direct control
- `aircraft/AircraftModule.h` - Base class
- `aircraft/F4EModule.h/cpp` - F-4E implementation

## Modes
DirectControl, SemiAutomation, Information, Educational, DirectWSO, WSOAutomation, InteractiveChecklist, Banter

## CRITICAL: Aircraft Initialization Bug

**Current F4EModule bug (MUST FIX):**
```cpp
// ❌ WRONG - Init methods never called!
class F4EModule : public AircraftModule {
    F4EModule() = default;
    void InitializeControls();    // Never called!
    void InitializeWeapons();     // Never called!
    void InitializeChecklists();  // Never called!
};

// ✅ REQUIRED - Call in constructor:
class F4EModule : public AircraftModule {
    F4EModule() {
        InitializeControls();    // MUST call
        InitializeWeapons();
        InitializeChecklists();
    }
};
```

## Initialization Pattern

```cpp
void F4EModule::InitializeControls() {
    // MUST populate controls_ map
    controls_["LANDING_GEAR_TOGGLE"] = ControlInfo{"...", "...", 1, 100, 1.0};
    controls_["MASTER_ARM_ON"] = ControlInfo{"...", "...", 2, 201, 1.0};
}

void F4EModule::InitializeWeapons() {
    weapons_["AIM-7"] = WeaponInfo{"AIM-7 Sparrow", WeaponType::MissileRadar, 8};
}

void F4EModule::InitializeChecklists() {
    checklistIds_.push_back("f4e_cold_start");
}
```

## Direct Control Mode
```cpp
void DirectControlMode::ExecuteControl(const std::string& controlId) {
    // 1. Verify control exists in aircraft
    if (aircraft_->GetControls().find(controlId) == controls.end()) return;
    // 2. Get action from command table
    auto action = commandTable_->GetAction(controlId);
    // 3. Execute
    exportInterface_->SendClick(action->device, action->code, action->value);
}
```

## Critical Alignment
Control IDs must match across:
- Intent JSON: `"controlId": "LANDING_GEAR_TOGGLE"`
- Command table: `"LANDING_GEAR_TOGGLE": {...}`
- Aircraft C++: `controls_["LANDING_GEAR_TOGGLE"] = ...`

## Adding New Aircraft
1. Create `YourAircraftModule.h/cpp` inheriting `AircraftModule`
2. **Constructor MUST call all Init methods**
3. Implement InitializeControls/Weapons/Checklists
4. Create `YourAircraft_CommandTable.json`
5. Add unit tests

## Current Issues
- F4EModule initialization bug (defaulted constructor)
- Control name alignment issues
- F-14, Educational, Info modes not implemented
