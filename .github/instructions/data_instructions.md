# data/ - Configuration and Data Files

## CRITICAL: Resource Naming Alignment

Control IDs MUST match exactly across:
1. `data/intents/*.json` → `"controlId": "LANDING_GEAR_DOWN"`
2. `data/aircraft/*_CommandTable.json` → `"LANDING_GEAR_DOWN": {...}`
3. `src/modes/aircraft/*.cpp` → `controls_["LANDING_GEAR_DOWN"] = ...`

Use `UPPERCASE_WITH_UNDERSCORES` everywhere.

## File Formats

**Intent:**
```json
{"pattern": "lower|drop landing gear", "intent": "...", "controlId": "LANDING_GEAR_DOWN", "confidence": 0.9}
```

**Command Table:**
```json
{"aircraft": "F-4E", "actions": {"ACTION_NAME": {"device": 1, "code": 100, "value": 1.0}}}
```

**Checklist (REQUIRED format):**
```json
{"id": "f4e_cold_start", "name": "F-4E Cold Start", "items": [{"challenge": "Battery", "response": "ON"}]}
```
❌ DON'T use: `{"checklist": "...", "steps": [...]}`

**Sequence:**
```json
{"id": "...", "steps": [{"action": "MASTER_ARM_ON", "delay_ms": 500}]}
```

## Adding New Resources

**New Control:**
1. Add to `data/intents/*.json` with controlId
2. Add to `data/aircraft/*_CommandTable.json` (same name)
3. Register in aircraft C++: `controls_["SAME_NAME"] = ...`

**New Checklist:**
1. Create `data/checklists/{aircraft}_{procedure}.json`
2. Register in aircraft: `checklistIds_.push_back("...")`
3. Add intent pattern if needed

**New Sequence:**
1. Create `data/sequences/*.json`
2. Ensure all action names exist in command table

## Validation Rules
- Verify controlIds in intents exist in command table
- Verify sequence actions exist in command table
- Use consistent casing (UPPERCASE_UNDERSCORES)
- Valid JSON syntax

## Current Issues
- Some naming misalignment (being fixed)
- Mix of old/new checklist formats (use new only)
