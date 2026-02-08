# DCS Integration Layer - Quick Start

## Overview

The DCS Integration Layer provides communication with DCS World via DCS-BIOS protocol. It handles:
- UDP socket communication (send commands, receive state)
- Aircraft state management with callbacks
- Command validation
- Automatic reconnection
- Mock mode for testing without DCS

## Quick Start

### Running the Demo

```bash
# Build
cmake --build build

# Run DCS demo
./build/bin/dcs_demo
```

### Basic Usage

```cpp
#include "dcs/dcs_manager.h"

// Create config
ConfigManager config;
config.Set("dcs.host", std::string("127.0.0.1"));
config.Set("dcs.send_port", 7778);
config.Set("dcs.receive_port", 5010);

// Create and initialize
DCSManager dcs(config);
dcs.Initialize();
dcs.Connect();

// Execute command
dcs.ExecuteCommand("GEAR_LEVER", "1");  // Gear down

// Subscribe to state changes
dcs.SubscribeToState(0x1000, [](uint16_t addr, uint16_t old_val, uint16_t new_val) {
    std::cout << "Gear changed: " << old_val << " -> " << new_val << "\n";
});

// Query state
uint16_t gear_state = dcs.GetStateValue(0x1000);
```

## Architecture

```
DCSManager (High-level API)
├── DCSConnection (UDP sockets)
├── DCSState (State storage + callbacks)
└── ControlDefinitions (Validation)
```

## DCS-BIOS Protocol

### Communication
- **Send port 7778**: Commands to DCS (text)
- **Receive port 5010**: State from DCS (binary)

### Command Format (Text)
```
CONTROL_NAME VALUE\n
```

Example:
```
GEAR_LEVER 1\n
LANDING_LIGHT_SW 1\n
```

### Export Data Format (Binary)
```
[Address: 2 bytes][Value: 2 bytes][Address][Value]...
```

All values are little-endian uint16_t.

## Control Definitions

Located in `data/controls/f4e_controls.json`:

```json
{
  "controls": {
    "GEAR_LEVER": {
      "address": "0x1000",
      "type": "set_state",
      "values": {
        "UP": "0",
        "DOWN": "1"
      }
    }
  }
}
```

### Control Types

- **set_state**: Discrete positions (gear, switches)
- **variable**: Continuous range (throttle, trim)
- **action**: Momentary action (button press)
- **fixed_step**: Stepped control (rotary switch)

## Mock Mode

Test without DCS running:

```cpp
MockDCSConnection mock("127.0.0.1", 7778, 5010, &dcs_state);
mock.Connect();  // Simulates F-4E initial state
mock.SendCommand("GEAR_LEVER", "1");  // Updates mock state
```

## F-4E Controls

### Flight Controls
- `GEAR_LEVER`: Landing gear (UP=0, DOWN=1)
- `FLAPS_LEVER`: Flaps (UP=0, DOWN=1, AUTO=2, MANEUVERING=3)
- `SPEED_BRAKE_SW`: Speed brake (IN=0, OUT=1)
- `HOOK_HANDLE`: Arresting hook (UP=0, DOWN=1)

### Lights
- `LANDING_LIGHT_SW`: Landing lights (OFF=0, ON=1)
- `NAV_LIGHT_SW`: Navigation lights (OFF=0, ON=1)
- `TAXI_LIGHT_SW`: Taxi light (OFF=0, ON=1)

### Systems
- `CANOPY_HANDLE`: Canopy (CLOSE=0, OPEN=1)
- `MASTER_ARM_SW`: Master arm (SAFE=0, ARM=1)

### Instruments (Read-only)
- `ALTITUDE_INDICATOR`: Altitude in feet (address 0x2000)
- `AIRSPEED_INDICATOR`: Airspeed in knots (address 0x2010)
- `FUEL_QUANTITY`: Total fuel in pounds (address 0x2020)
- `HEADING_INDICATOR`: Heading in degrees (address 0x2030)

## State Callbacks

Subscribe to specific addresses:

```cpp
// Single address
dcs.SubscribeToState(0x1000, [](uint16_t addr, uint16_t old, uint16_t new) {
    std::cout << "Address " << std::hex << addr << " changed\n";
});

// Address range
dcs.SubscribeToStateRange(0x1000, 0x1100, callback);
```

## Reconnection

Automatic reconnection on connection loss:
- Checks every 5 seconds
- Up to 5 retry attempts
- 2-second delay between retries

## Thread Safety

- DCSConnection: Receive thread updates state
- DCSState: Thread-safe with shared_mutex
- DCSManager: Connection monitor thread

## Integration

### With Conversation Engine

```cpp
// Register command handler
conversation.RegisterIntentHandler(Intent::Type::COMMAND,
    [&dcs](const Intent& intent) {
        auto& cmd = static_cast<const CommandIntent&>(intent);
        dcs.ExecuteCommand(cmd.command_name, cmd.parameters["value"]);
    });
```

### With Mode Controllers

```cpp
class DirectControlMode {
    void ExecuteCommand(const CommandIntent& intent) {
        dcs_manager_.ExecuteCommand(intent.command_name, "1");
    }
    
private:
    DCSManager& dcs_manager_;
};
```

## Files

- `src/dcs/dcs_connection.h/cpp` - UDP socket layer
- `src/dcs/dcs_state.h/cpp` - State storage
- `src/dcs/dcs_manager.h/cpp` - High-level API
- `src/dcs/mock_dcs_connection.h/cpp` - Mock for testing
- `src/dcs/control_definitions.h/cpp` - Control validation
- `data/controls/f4e_controls.json` - F-4E control definitions
- `tests/dcs_demo.cpp` - Interactive demo

## Performance

- State updates: ~1000 updates/second (typical)
- Command latency: < 10ms
- Memory: ~100 KB (state + callbacks)
- Thread-safe: Yes

## Troubleshooting

### "Failed to bind receive socket"
- Port 5010 already in use
- Close other DCS-BIOS applications
- Try different port in config

### "No state updates"
- DCS World not running
- DCS-BIOS not installed/configured
- Wrong ports in configuration

### "Commands not working"
- Check DCS-BIOS is receiving (monitor send port)
- Verify control names match DCS-BIOS definitions
- Check DCS World is in a flyable aircraft

## See Also

- `DCS_SUBSYSTEM_SUMMARY.md` - Full implementation details
- `docs/subsystem_10_dcs.md` - Original design document
- DCS-BIOS documentation: https://github.com/DCS-Skunkworks/dcs-bios
