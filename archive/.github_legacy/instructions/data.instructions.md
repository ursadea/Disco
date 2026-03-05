# data/ - Configuration and Data Files

## Purpose
JSON configuration files for intents, patterns, command tables, checklists, and sequences.

## Directory Structure
```
data/
├── intents/                 # Intent definitions
│   ├── flight_controls.json
│   ├── weapons.json
│   └── checklists.json
├── patterns/               # Conversation patterns
│   ├── greetings.json
│   └── commands.json
├── checklists/            # Checklist definitions
│   ├── f4e_cold_start.json
│   └── f4e_takeoff.json
├── sequences/             # Sequence definitions
│   ├── landing_gear.json
│   └── weapons_prep.json
├── aircraft/              # Aircraft-specific data
│   └── F4E_CommandTable.json
└── config.json            # Application configuration
```

## CRITICAL: Resource Naming Alignment

All control IDs, action names, and intent references MUST use identical naming across all systems:

1. **Intent JSON files** (data/intents/*.json)
2. **Aircraft C++ code** (src/modes/aircraft/*.cpp)
3. **Command Table JSON** (data/aircraft/*_CommandTable.json)

### Example of Correct Alignment:
```json
// data/intents/flight_controls.json
{
    "patterns": [
        {
            "pattern": "lower landing gear",
            "intent": "control_landing_gear",
            "controlId": "LANDING_GEAR_DOWN"  // ← This ID
        }
    ]
}

// data/aircraft/F4E_CommandTable.json
{
    "actions": {
        "LANDING_GEAR_DOWN": {  // ← Must match exactly
            "device": 1,
            "code": 100,
            "value": 1.0
        }
    }
}
```

```cpp
// src/modes/aircraft/F4EModule.cpp
void F4EModule::InitializeControls() {
    controls_["LANDING_GEAR_DOWN"] = ControlInfo{...};  // ← Must match exactly
}
```

## File Format Specifications

### Intent Files (data/intents/*.json)
```json
{
    "category": "flight_controls",
    "patterns": [
        {
            "pattern": "lower|drop|extend landing gear",
            "intent": "control_landing_gear_down",
            "controlId": "LANDING_GEAR_DOWN",
            "confidence": 0.9
        },
        {
            "pattern": "raise|retract landing gear",
            "intent": "control_landing_gear_up",
            "controlId": "LANDING_GEAR_UP",
            "confidence": 0.9
        }
    ]
}
```

**Rules:**
- Use pipe `|` for alternative words
- controlId MUST match command table action name
- confidence 0.0-1.0
- Patterns are regex-like but keep simple

### Pattern Files (data/patterns/*.json)
```json
{
    "category": "greetings",
    "patterns": [
        {
            "pattern": "hello|hi|hey disco",
            "response": "Hello! Ready to assist.",
            "intent": "greeting"
        }
    ]
}
```

### Command Table (data/aircraft/*.json)
```json
{
    "aircraft": "F-4E",
    "version": "1.0",
    "actions": {
        "ACTION_NAME": {
            "device": 1,        // DCS device ID
            "code": 100,        // DCS command code
            "value": 1.0,       // DCS value (usually 1.0 or -1.0)
            "description": "Human-readable description"
        }
    }
}
```

**Rules:**
- ACTION_NAME must match intent controlId
- ACTION_NAME must match aircraft module control name
- device/code/value from DCS clickabledata.lua
- Use uppercase with underscores: MASTER_ARM_ON

### Checklist Files (data/checklists/*.json)
**Modern Format (REQUIRED):**
```json
{
    "id": "f4e_cold_start",
    "name": "F-4E Cold Start Checklist",
    "items": [
        {
            "challenge": "Battery switch",
            "response": "ON"
        },
        {
            "challenge": "External power",
            "response": "CONNECTED"
        },
        {
            "challenge": "Generator switches",
            "response": "Both ON"
        }
    ]
}
```

**Legacy Format (DO NOT USE):**
```json
// ❌ OLD FORMAT - Don't create files like this:
{
    "checklist": "F-4E Cold Start",
    "steps": [
        "Battery ON",
        "External power CONNECTED"
    ]
}
```

### Sequence Files (data/sequences/*.json)
```json
{
    "id": "master_arm_sequence",
    "name": "Master Arm Activation Sequence",
    "steps": [
        {
            "action": "MASTER_ARM_COVER_OPEN",
            "delay_ms": 500
        },
        {
            "action": "MASTER_ARM_ON",
            "delay_ms": 0
        }
    ]
}
```

**Rules:**
- action names must match command table entries
- delay_ms is pause AFTER executing step
- Steps execute in order

## Common Patterns

### Adding New Control Intent
1. Add pattern to appropriate intent file:
```json
// data/intents/flight_controls.json
{
    "pattern": "flaps down|extend flaps",
    "intent": "control_flaps_down",
    "controlId": "FLAPS_DOWN"
}
```

2. Add action to command table:
```json
// data/aircraft/F4E_CommandTable.json
{
    "actions": {
        "FLAPS_DOWN": {
            "device": 1,
            "code": 150,
            "value": 1.0,
            "description": "Extend flaps"
        }
    }
}
```

3. Register in aircraft module:
```cpp
// src/modes/aircraft/F4EModule.cpp
void F4EModule::InitializeControls() {
    controls_["FLAPS_DOWN"] = ControlInfo{
        "Flaps Down",
        "Extend flaps for landing/takeoff",
        1, 150, 1.0
    };
}
```

### Adding New Checklist
1. Create checklist JSON:
```json
// data/checklists/f4e_engine_start.json
{
    "id": "f4e_engine_start",
    "name": "F-4E Engine Start",
    "items": [
        {"challenge": "Throttles", "response": "IDLE"},
        {"challenge": "Start button", "response": "PRESS AND HOLD"},
        {"challenge": "Engine RPM", "response": "Monitor 15% minimum"}
    ]
}
```

2. Register in aircraft module:
```cpp
void F4EModule::InitializeChecklists() {
    checklistIds_.push_back("f4e_engine_start");
}
```

3. Add intent pattern:
```json
// data/intents/checklists.json
{
    "pattern": "engine start checklist|start engines",
    "intent": "checklist_request",
    "checklistId": "f4e_engine_start"
}
```

## Validation Rules

### Naming Consistency Checks
Before committing new data files, verify:
```bash
# All controlIds in intents exist in command table
# All action names in sequences exist in command table
# All checklistIds referenced exist as files
# All resource names use consistent casing
```

### Schema Validation
- Valid JSON syntax (use JSON validator)
- Required fields present (id, name, etc.)
- Types correct (numbers for device/code, strings for names)
- No duplicate IDs within same file

## Common Issues

### ❌ Don't: Use inconsistent naming
```json
// Intent file:
"controlId": "landing_gear_down"

// Command table:
"LANDING_GEAR_DOWN": {...}  // Different casing!

// Aircraft module:
controls_["LandingGearDown"] = ...  // Different format!
```

### ✅ Do: Use exact same names everywhere
```json
// All systems use:
"LANDING_GEAR_DOWN"
```

### ❌ Don't: Use legacy checklist format
```json
{
    "checklist": "...",
    "steps": ["...", "..."]  // Old format
}
```

### ✅ Do: Use modern challenge/response format
```json
{
    "id": "...",
    "name": "...",
    "items": [
        {"challenge": "...", "response": "..."}
    ]
}
```

### ❌ Don't: Reference non-existent actions
```json
// Sequence references action that doesn't exist:
{
    "steps": [
        {"action": "NONEXISTENT_ACTION"}  // Will fail at runtime
    ]
}
```

### ✅ Do: Ensure all actions exist in command table
```json
// Verify this action exists in F4E_CommandTable.json:
{
    "steps": [
        {"action": "MASTER_ARM_ON"}  // Exists in command table
    ]
}
```

## Testing Data Files

### Manual Validation
```bash
# Check JSON syntax:
python -m json.tool data/intents/flight_controls.json

# Verify file loads:
# Run application with --validate-data flag (if implemented)
```

### Automated Validation
```cpp
// Unit test that validates all data files:
TEST(DataValidationTest, AllIntentsHaveCommandTableEntries) {
    IntentLibrary intents;
    CommandTable commands;
    
    intents.LoadAll("data/intents/");
    commands.LoadFromFile("data/aircraft/F4E_CommandTable.json");
    
    for (const auto& intent : intents.GetAll()) {
        if (!intent.controlId.empty()) {
            EXPECT_TRUE(commands.HasAction(intent.controlId))
                << "Intent " << intent.intent 
                << " references unknown control: " << intent.controlId;
        }
    }
}
```

## When Adding/Modifying Data Files

### Checklist:
1. ✅ Use consistent naming (UPPERCASE_WITH_UNDERSCORES)
2. ✅ Verify alignment across intent/command table/aircraft code
3. ✅ Use modern formats (challenge/response for checklists)
4. ✅ Include descriptions for documentation
5. ✅ Validate JSON syntax
6. ✅ Test in application before committing
7. ✅ Update corresponding C++ code if needed
8. ✅ Add unit test coverage if creating new resource types

### Common Additions:
- **New control** → Update intents, command table, aircraft module
- **New checklist** → Create checklist file, register in aircraft module
- **New sequence** → Create sequence file, reference valid actions
- **New pattern** → Add to appropriate pattern category file

## Current Issues
- Some naming misalignment between intent/control/command table layers
- Mix of old and new checklist formats in some files
- Not all sequences have modern JSON definitions

## File Naming Conventions
- Intent files: `{category}.json` (e.g., `flight_controls.json`)
- Checklists: `{aircraft}_{procedure}.json` (e.g., `f4e_cold_start.json`)
- Sequences: `{action_description}.json` (e.g., `landing_gear_sequence.json`)
- Command tables: `{AIRCRAFT}_CommandTable.json` (e.g., `F4E_CommandTable.json`)
