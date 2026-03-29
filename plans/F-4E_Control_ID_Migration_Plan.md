# F-4E Control ID Migration Plan

## Executive Summary

Your custom extraction tool generated **~100 control entries** for the F-4E, each containing:
- **CLICK command IDs** (`device_id`, `command_on/off`, `value_on/off`) → For actuation via `performClickableAction()`
- **Argument IDs** (`arg`) → For state monitoring via `GetDevice(n):get_argument_value(argNum)`

This plan transforms the extracted data into Disco's required formats for both command tables and argument monitoring.

---

## Data Format Comparison

### Extracted JSON Structure (Source)
```json
{
  "name":       "throttle_R_speed_brake_help",
  "hint":       "Mic Switch",
  "device_id":  2,
  "device_name":"ICS",
  "arg":        2609,
  "class":      "BTN",
  "command_on": 3001,
  "command_off":3001,
  "value_on":   -1,
  "value_off":  1
}
```

### Target Format: Command Table (Actuation)
```json
"MIC_SWITCH_PUSH": [
  {
    "deviceId": 2,
    "cmdId": 3001,
    "value": -1.0,
    "description": "Push Mic Switch"
  }
]
```

### Target Format: Arguments Table (Monitoring)
```lua
DISCO_MONITORED_ARGS = {
    [2609] = "ics_mic_switch",
}
```

---

## Migration Strategy

### Phase 1: Automated Transformation (Code Mode Required)

#### Step 1.1: Parse Extracted JSON
- Read `docs/Docs 3-28-2026/f-4e_disco_controls.json`
- Validate structure: each entry must have `device_id`, `command_on`, `arg`
- Count total entries (~100 expected)
- Group by `device_name` for analysis

#### Step 1.2: Generate Command Table Entries
For each control, generate a semantic action name:
```python
# Pseudocode logic
def generate_action_name(control):
    if "command_on" == "command_off":  # Toggle/binary switch
        return f"{sanitize_name(control['name'])}_ON"
    elif control["class"] == "TUMB":   # Multi-position knob
        return f"{sanitize_name(control['name'])}"
    else:
        return f"{sanitize_name(control['name'])}_ACTIVATE"
```

#### Step 1.3: Generate Arguments Table Entries
Extract `device_id` + `arg` pairs for monitoring:
```lua
-- Example output format
DISCO_MONITORED_ARGS = {
    [2609] = "ics_mic_switch",
    [76]   = "ics_intercom_volume",
    [1409] = "ics_amplifier_select",
}
```

---

### Phase 2: Manual Review & Enhancement

#### Step 2.1: Semantic Action Grouping
The extracted data is a **flat list of individual controls**. Disco's command table uses **semantic action names** that may combine multiple controls:

**Example: Speed Brake Control**
```json
// Extracted: Single entry for speed brake handle
{
  "name": "throttle_R_speed_brake",
  "hint": "Speed Brake Handle",
  "device_id": 25,
  "class": "TUMB",
  "command_on": 3001,
  "value_on": -0.5
}

// Target: Split into semantic actions
"SPEED_BRAKE_OUT": [{"deviceId": 25, "cmdId": 3001, "value": 1.0}],
"SPEED_BRAKE_IN":  [{"deviceId": 25, "cmdId": 3001, "value": -1.0}],
```

#### Step 2.2: Control Classification by Type

| Class | Meaning | Typical Usage |
|-------|---------|---------------|
| `BTN` | Button (push) | Toggle switches, momentary buttons |
| `LEV` | Lever/Slider | Volume controls, continuous adjustment |
| `TUMB` | Thumbwheel/Rotary | Multi-position selectors, knobs |

**Value Mapping:**
- **BTN**: Typically `value_on=1`, `value_off=0` (or both `1` for toggle)
- **LEV**: Continuous range `-1.0 to 1.0`, often only `command_on`
- **TUMB**: Discrete positions, e.g., `-1/-0.5/0/0.5/1` for 5-position knob

#### Step 2.3: Device Name Resolution
Some entries have `device_name: "TODO"`. Cross-reference with:
- DCS-BIOS source code for F-4E device definitions
- Existing `F4E_CommandTable.json` device_id mappings
- Community documentation (e.g., FlightSimHub, Vspook's guides)

---

### Phase 3: Integration & Validation

#### Step 3.1: Merge with Existing Command Table
- Preserve existing entries that aren't in extracted data
- Replace placeholder entries (`deviceId: ???`) with real values
- Resolve conflicts where extracted data differs from current table

#### Step 3.2: Update DiscoArguments.lua
Replace `???` placeholders with discovered argument numbers:
```lua
-- Before (non-functional)
["rwr_launch"] = { device_id = 67, arg_id = ??? },

-- After (functional)
["rwr_launch"] = { device_id = 67, arg_id = 2847 },
```

#### Step 3.3: In-Flight Validation Checklist
1. **Connect to DCS**: Verify "Connected to DCS World" message
2. **Test Critical Controls**:
   - Landing gear up/down
   - Speed brake extend/retract
   - RWR power/mode selection
3. **Verify Argument Monitoring**: Check debug console for state values (0.0-1.0)
4. **Test Voice Commands**: "GEAR DOWN", "RWR POWER ON"

---

## Priority Matrix

### Critical Path (Week 1)
| Control Category | Controls | Impact |
|------------------|----------|-------|
| Flight Controls | Gear, Flaps, Speed Brake | Essential for operations |
| RWR Interface | Power, Mode Select | Situational awareness |
| Engine/Throttle | Start, Throttle Position | Basic aircraft control |

### High Priority (Week 2)
| Control Category | Controls | Impact |
|------------------|----------|-------|
| Communications | ARC-164, KY-28 | Pilot-WSO coordination |
| Navigation | TACAN, VOR/ILS | Mission execution |
| Weapons Systems | Master Arm, Selector | Combat operations |

### Medium Priority (Week 3)
| Control Category | Controls | Impact |
|------------------|----------|-------|
| ICS Panel | Intercom modes, Volume | Crew communication |
| Lighting | Nav, Landing, Taxi | Visual operations |
| ECM Controls | Mode selection | Countermeasures |

---

## Technical Considerations

### Control Type Handling

**Toggle Switches (command_on == command_off)**
```json
"RWR_POWER_ON": [{"deviceId": 67, "cmdId": 3012, "value": 1.0}],
"RWR_POWER_OFF": [{"deviceId": 67, "cmdId": 3012, "value": 0.0}]
```

**Multi-Position Knobs (TUMB class)**
```json
"FLAPS_UP":    [{"deviceId": 25, "cmdId": 3005, "value": 0.0}],
"FLAPS_HALF":  [{"deviceId": 25, "cmdId": 3005, "value": 0.5}],
"FLAPS_FULL":  [{"deviceId": 25, "cmdId": 3005, "value": 1.0}]
```

**Spring-Loaded Controls (BTN with center position)**
```json
"SPEED_BRAKE_OUT": [{"deviceId": 25, "cmdId": 3001, "value": 1.0}],
"SPEED_BRAKE_STOP": [{"deviceId": 25, "cmdId": 3001, "value": 0.0}],
"SPEED_BRAKE_IN":  [{"deviceId": 25, "cmdId": 3001, "value": -1.0}]
```

### Argument Monitoring Caveats
- **Value Range**: All arguments return `0.0 to 1.0` normalized values
- **Binary Indicators**: Use threshold of `> 0.5` for ON/OFF detection
- **Continuous Values**: May need scaling (e.g., frequency knobs)
- **Device Context**: Argument numbers are unique per device_id

---

## Implementation Commands

### Switch to Code Mode for Execution
```bash
# After plan approval, execute:
switch_mode mode_slug="code" reason="Implement control ID migration"
```

### Validation Commands
```bash
# Count extracted controls
cd "C:\Users\conbe\DevProjects\Disco"
powershell -Command "(Get-Content docs/Docs 3-28-2026/f-4e_disco_controls.json | Select-String '{').Count"

# Verify JSON syntax
python -c "import json; json.load(open('docs/Docs 3-28-2026/f-4e_disco_controls.json'))"
```

---

## Expected Outcomes

### Deliverables
1. **Updated `data/F4E_CommandTable.json`**: ~100+ action definitions with real device_id/cmdId values
2. **Updated `dcs_scripts/Disco/DiscoArguments.lua`**: Argument mappings for RWR lights, warning panels, critical indicators
3. **Migration Script**: Reusable tool for future aircraft (F-14, etc.)

### Success Criteria
- ✅ All placeholder entries (`???`) replaced with real values
- ✅ Critical controls functional in DCS World
- ✅ RWR awareness feature operational
- ✅ Voice commands recognized and executed correctly
- ✅ No regression in existing functionality

---

## Next Steps

1. **Review this plan** - Confirm approach aligns with your expectations
2. **Request adjustments** - Modify priorities, scope, or methodology as needed
3. **Approve for implementation** - I'll switch to Code mode and execute the migration

Would you like me to proceed with this plan, or would you like to modify any aspects?
