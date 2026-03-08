# src/dcs - DCS Integration

## Key Files (PREFER THESE)
- `DiscoExportInterface.h/cpp` - UDP telemetry/commands
- `DiscoCommandTable.h/cpp` - Action lookup
- `*_CommandTable.json` - Aircraft command mappings

## Legacy (Avoid)
- `DCSConnection/Manager/State.*` - older architecture

## Essential Patterns

**Initialization:**
```cpp
DiscoExportInterface exportInterface(7778, 7779);
exportInterface.Initialize();
// MUST link ws2_32 in CMakeLists.txt
```

**Send Commands (PREFERRED via table):**
```cpp
DiscoCommandTable table;
table.LoadFromFile("data/F4E_CommandTable.json");
auto action = table.GetAction("LANDING_GEAR_DOWN");
exportInterface.SendClick(action->device, action->code, action->value);
```

**Receive Telemetry:**
```cpp
exportInterface.RegisterCallback("altitude", [](float val) { ... });
```

**Connection State:**
```cpp
if (exportInterface.IsConnected()) { /* send commands */ }
```

## Command Table JSON
```json
{"aircraft": "F-4E", "actions": {"ACTION_NAME": {"device": 1, "code": 100, "value": 1.0}}}
```

## Critical Alignment
Command table ACTION_NAME must match:
- Intent controlId
- Aircraft controls_ map key

## Common Error
❌ Missing ws2_32 → unresolved bind(), Socket(), recv()
✅ Link ws2_32 in CMakeLists.txt

## Current Issues
- Duplicate DCS stacks (use DiscoExportInterface)
- ws2_32 not consistently linked
