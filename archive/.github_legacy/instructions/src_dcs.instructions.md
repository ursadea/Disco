# src/dcs - DCS Integration

## Purpose
Interface with DCS World via UDP for telemetry and command sending. PREFER the export interface stack over legacy DCS manager.

## Key Files (PREFER THESE)
- `DiscoExportInterface.h/cpp` - Modern UDP interface for telemetry and commands
- `DiscoCommandTable.h/cpp` - Command lookup and action dispatch
- `F4E_CommandTable.json` - Aircraft-specific command mappings

## Legacy Files (Avoid for New Code)
- `DCSConnection.h/cpp` - Older connection management
- `DCSManager.h/cpp` - Older state management
- `DCSState.h/cpp` - Older state representation

## Command Table Format (JSON)
```json
{
    "aircraft": "F-4E",
    "version": "1.0",
    "actions": {
        "LANDING_GEAR_TOGGLE": {
            "device": 1,
            "code": 100,
            "value": 1.0,
            "description": "Toggle landing gear"
        },
        "MASTER_ARM_ON": {
            "device": 2,
            "code": 201,
            "value": 1.0,
            "description": "Master arm switch ON"
        }
    }
}
```

## Patterns to Follow

### Initialization
```cpp
class DiscoExportInterface {
public:
    DiscoExportInterface(uint16_t sendPort, uint16_t receivePort);
    
    bool Initialize();
    void Shutdown();
    
    // Core operations
    bool SendClick(int device, int code, float value);
    void RegisterCallback(const std::string& argument, ArgumentCallback callback);
};

// In your code:
DiscoExportInterface exportInterface(7778, 7779);
if (!exportInterface.Initialize()) {
    DISCO_LOG_ERROR("Failed to initialize export interface");
    return false;
}

// Link ws2_32!
// target_link_libraries(your_target PRIVATE ws2_32)
```

### Sending Commands
```cpp
// Via command table (PREFERRED)
DiscoCommandTable commandTable;
commandTable.LoadFromFile("data/F4E_CommandTable.json");

auto action = commandTable.GetAction("LANDING_GEAR_TOGGLE");
if (action) {
    exportInterface.SendClick(action->device, action->code, action->value);
}

// Direct (when you know device/code/value)
exportInterface.SendClick(1, 100, 1.0);
```

### Receiving Telemetry
```cpp
// Register callbacks for specific data points
exportInterface.RegisterCallback("altitude", [](float value) {
    DISCO_LOG_DEBUG("Altitude: {}", value);
});

exportInterface.RegisterCallback("speed", [this](float value) {
    currentSpeed_ = value;
    UpdateUI();
});
```

### Heartbeat/Connection State
```cpp
// Export interface monitors connection
if (exportInterface.IsConnected()) {
    // Send commands
} else {
    DISCO_LOG_WARN("DCS not connected");
}

// Heartbeat is automatic, but you can check:
auto lastHeartbeat = exportInterface.GetLastHeartbeatTime();
auto timeSince = std::chrono::steady_clock::now() - lastHeartbeat;
if (timeSince > std::chrono::seconds(5)) {
    // Connection likely lost
}
```

## Integration Points

### With Mode Controller
```cpp
// DirectControlMode sends commands via export interface
void DirectControlMode::ExecuteControl(const std::string& controlId) {
    auto action = commandTable_->GetAction(controlId);
    if (action) {
        exportInterface_->SendClick(action->device, action->code, action->value);
    }
}
```

### With Sequence Runner
```cpp
// Sequences send timed command sequences
void SequenceRunner::RunSequence(const SequenceDefinition& sequence) {
    for (const auto& step : sequence.steps) {
        auto action = commandTable_->GetAction(step.action);
        if (action) {
            exportInterface_->SendClick(action->device, action->code, action->value);
            std::this_thread::sleep_for(std::chrono::milliseconds(step.delay_ms));
        }
    }
}
```

### With Aircraft Modules
```cpp
// Aircraft state queries use telemetry
void F4EModule::UpdateState(const DiscoTelemetry& telemetry) {
    altitude_ = telemetry.GetValue("altitude");
    speed_ = telemetry.GetValue("speed");
    fuelLevel_ = telemetry.GetValue("fuel");
}
```

## Common Issues

### ❌ Don't: Forget to link ws2_32
```cmake
# This will cause unresolved WinSock symbols:
add_executable(your_demo demo.cpp)
target_link_libraries(your_demo PRIVATE disco_core)  # Missing ws2_32!
```

### ✅ Do: Always link ws2_32 when using DiscoExportInterface
```cmake
add_executable(your_demo demo.cpp)
target_link_libraries(your_demo 
    PRIVATE 
        disco_core
        ws2_32  # Required for UDP sockets
)
```

### ❌ Don't: Use legacy DCS stack for new features
```cpp
#include "dcs/DCSManager.h"     // Legacy
#include "dcs/DCSConnection.h"  // Legacy
```

### ✅ Do: Use export interface stack
```cpp
#include "dcs/DiscoExportInterface.h"
#include "dcs/DiscoCommandTable.h"
```

### ❌ Don't: Hardcode device/code values
```cpp
exportInterface.SendClick(1, 100, 1.0);  // What does this do?
```

### ✅ Do: Use command table with semantic action names
```cpp
auto action = commandTable.GetAction("LANDING_GEAR_TOGGLE");
exportInterface.SendClick(action->device, action->code, action->value);
```

## Resource Naming Alignment
**CRITICAL**: Command table action names MUST match:
1. Intent control IDs (in intent JSON files)
2. Aircraft control names (in aircraft module C++ code)

Example alignment:
```json
// data/intents/flight_controls.json
{
    "intent": "lower_landing_gear",
    "controlId": "LANDING_GEAR_DOWN"
}

// data/F4E_CommandTable.json
{
    "actions": {
        "LANDING_GEAR_DOWN": { "device": 1, "code": 100 }
    }
}
```

```cpp
// src/modes/aircraft/F4EModule.cpp
void F4EModule::InitializeControls() {
    controls_["LANDING_GEAR_DOWN"] = ControlInfo{...};
}
```

## Current Issues
- Duplicate DCS stack (export interface vs legacy manager)
- ws2_32 not consistently linked to all targets using DiscoExportInterface
- Command table naming not always aligned with intent/control IDs

## When Adding Code Here
1. Use DiscoExportInterface, not DCSManager
2. Always link ws2_32 in CMakeLists.txt
3. Load commands from JSON, don't hardcode
4. Maintain action name alignment across systems
5. Handle connection loss gracefully
6. Add callbacks for telemetry you need
7. Test both connected and disconnected states

## UDP Protocol Notes
- Send port: typically 7778 (DCS → Disco)
- Receive port: typically 7779 (Disco → DCS)
- Format: Simple text protocol or JSON (check current impl)
- Heartbeat: Periodic to detect connection loss
