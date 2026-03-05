# Disco Flight Assistant - Naming Convention Specification
**Version:** 1.0  
**Date:** January 2025  
**Status:** Active

---

## Overview

This document defines the naming conventions for the three-layer architecture that connects user speech to DCS cockpit actions. Consistent naming across all three layers is critical for reliable intent resolution and command execution.

---

## Architecture Layers

### Layer 1: Intent Definition (JSON)
**Location:** `data/intents/*.json`  
**Purpose:** Maps user phrases to control identifiers

### Layer 2: Aircraft Module (C++)
**Location:** `src/aircraft/*_module.cpp`  
**Purpose:** Defines aircraft-specific controls and their DCS-BIOS identifiers

### Layer 3: Command Table (JSON)
**Location:** `data/*_CommandTable.json`  
**Purpose:** Maps control actions to DCS device/command/value triples

---

## Naming Rules

### General Principles
1. **UPPERCASE_WITH_UNDERSCORES** for all control identifiers
2. **Consistency across layers** - use identical naming
3. **Descriptive names** - clearly indicate the control's function
4. **No abbreviations** unless industry-standard (e.g., RWR, TTS)

### Layer 1: Intent Definitions

**Structure:**
```json
{
    "name": "intent_name",
    "type": "DirectControl",
    "control": "CONTROL_IDENTIFIER",
    "value": "POSITION_VALUE",
    "phrases": ["user phrase 1", "user phrase 2"],
    "response": "Crew acknowledgment"
}
```

**Rules:**
- `control` field MUST match aircraft module `dcsbiosId` exactly
- `value` field MUST match command table action suffix or be a numeric value
- Intent names use lowercase_with_underscores
- Phrases use natural language

**Example:**
```json
{
    "name": "gear_down",
    "control": "GEAR_LEVER",
    "value": "DOWN",
    "phrases": ["gear down", "lower the gear"]
}
```

### Layer 2: Aircraft Module Controls

**Structure (ControlDefinition):**
```cpp
controls_.push_back({
    "internal_name",        // Internal reference (lowercase_with_underscores)
    "DCSBIOS_IDENTIFIER",   // Must match intent layer control field
    {"POSITION1", "POSITION2"},  // Valid positions (UPPERCASE)
    "DEFAULT_POSITION",     // Current position
    "Human readable description"
});
```

**Rules:**
- `dcsbiosId` (2nd field) MUST match intent layer `control` field
- Valid positions MUST include all values used in intent definitions
- Internal name uses lowercase_with_underscores for code clarity

**Example:**
```cpp
controls_.push_back({
    "gear",
    "GEAR_LEVER",         // Matches intent "control": "GEAR_LEVER"
    {"UP", "DOWN"},       // Matches intent "value": "DOWN"
    "UP",
    "Landing gear lever"
});
```

### Layer 3: Command Table Actions

**Structure:**
```json
{
    "CONTROL_ACTION_POSITION": [
        {
            "deviceId": 20,
            "cmdId": 3001,
            "value": 1.0,
            "description": "Human readable description"
        }
    ]
}
```

**Rules:**
- Action names follow pattern: `{CONTROL}_{POSITION}`
- `{CONTROL}` should be similar to aircraft module `dcsbiosId` (may differ for clarity)
- `{POSITION}` must match the position values from Layer 2
- Multiple actions can exist for one control (one per position)

**Example:**
```json
{
    "GEAR_DOWN": [
        { "deviceId": 20, "cmdId": 3001, "value": 1.0,
          "description": "Landing gear handle DOWN" }
    ],
    "GEAR_UP": [
        { "deviceId": 20, "cmdId": 3001, "value": 0.0,
          "description": "Landing gear handle UP" }
    ]
}
```

---

## Control Flow

When a user says "gear down":

1. **Intent Layer** matches phrase → resolves to:
   - `control`: "GEAR_LEVER"
   - `value`: "DOWN"

2. **IntentPipeline** routes to DirectControlMode with control + value

3. **DirectControlMode** lookups:
   - Aircraft module validates: GEAR_LEVER exists, DOWN is valid position
   - Command table finds action: "GEAR_LEVER_DOWN" or constructs from control + value

4. **DiscoExportInterface** sends CLICK command to DCS

---

## Naming Alignment Requirements

For each control, these MUST align:

| Layer | Field/Pattern | Example |
|-------|---------------|---------|
| Intent | `"control"` | `"GEAR_LEVER"` |
| Aircraft | `dcsbiosId` (2nd field) | `"GEAR_LEVER"` |
| Intent | `"value"` | `"DOWN"` |
| Aircraft | validPositions element | `"DOWN"` |
| CommandTable | Action name | `"GEAR_DOWN"` |

**The action name in the command table is constructed as: `{control}_{value}`**

---

## Standard Control Naming Patterns

### Flight Controls
- `GEAR_LEVER` with positions: `UP`, `DOWN`
- `FLAP_SWITCH` with positions: `UP`, `HALF`, `FULL`
- `SPEED_BRAKE_SWITCH` with positions: `IN`, `OUT`, `HOLD`
- `HOOK_LEVER` with positions: `UP`, `DOWN`

### Lighting Controls
- `LANDING_LIGHT_SWITCH` with positions: `OFF`, `ON`
- `NAV_LIGHTS_SWITCH` with positions: `OFF`, `DIM`, `BRIGHT`
- `POSITION_LIGHTS_SWITCH` with positions: `OFF`, `ON`
- `TAXI_LIGHT_SWITCH` with positions: `OFF`, `ON`

### Weapons Controls
- `MASTER_ARM_SWITCH` with positions: `SAFE`, `ARM`
- `WEAPON_SELECTOR` with positions: weapon-specific
- `SIGHT_MODE` with positions: mode-specific

### Canopy/Doors
- `CANOPY_HANDLE` with positions: `OPEN`, `CLOSE`

---

## Validation Checklist

When adding or modifying a control:

- [ ] Intent JSON `control` field matches aircraft module `dcsbiosId`
- [ ] Intent JSON `value` field is in aircraft module `validPositions`
- [ ] Command table has action for each position: `{CONTROL}_{POSITION}`
- [ ] All three layers use UPPERCASE_WITH_UNDERSCORES
- [ ] Position names are consistent (e.g., always "DOWN", never "down" or "Down")
- [ ] Internal aircraft module name uses lowercase_with_underscores
- [ ] Human-readable descriptions provided in all three layers

---

## Common Mistakes to Avoid

### ❌ Inconsistent Naming
```json
// Intent
"control": "GEAR_HANDLE"  // ❌ WRONG

// Aircraft
"GEAR_LEVER"  // ❌ MISMATCH
```

### ❌ Case Inconsistency
```json
// Intent
"value": "down"  // ❌ WRONG (lowercase)

// Aircraft
{"UP", "DOWN"}  // Uses UPPERCASE
```

### ❌ Missing Action Mappings
```json
// Command table only has:
"GEAR_DOWN": [...]
// ❌ MISSING "GEAR_UP"
```

### ✅ Correct Alignment
```json
// Intent
"control": "GEAR_LEVER",
"value": "DOWN"

// Aircraft
"GEAR_LEVER",
{"UP", "DOWN"}

// Command Table
"GEAR_DOWN": [...]
"GEAR_UP": [...]
```

---

## Testing and Validation

### Automated Tests
- `test_naming_alignment.cpp` (Phase 3.3 deliverable)
- Validates all three layers align correctly
- Catches mismatches during CI/CD

### Manual Validation
1. Speak phrase from intent definition
2. Verify crew acknowledgment (confirms intent resolved)
3. Verify cockpit action occurs (confirms command sent)
4. Check logs for any lookup failures

---

## Future Enhancements

### Planned for Phase 4+
- Auto-generate command table from aircraft module definitions
- Lint tool to detect naming mismatches in JSON files
- Visual mapping tool to show intent → control → action flow
- Support for parameterized controls (e.g., rotary knobs with numeric values)

---

## References

- **Implementation Plan:** `docs/Disco_Implementation_Plan.md`
- **Path Instructions:** `.github/instructions/src_conversation.instructions.md`
- **Data Format:** `.github/instructions/data.instructions.md`
- **Aircraft Modules:** `.github/instructions/src_modes.instructions.md`

---

## Change Log

| Date | Version | Changes |
|------|---------|---------|
| Jan 2025 | 1.0 | Initial specification (Phase 3.3) |

---

*This document is authoritative for all naming conventions in the Disco Flight Assistant project.*
