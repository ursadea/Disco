# disco-io

Static C++20 library that connects the Disco flight assistant to DCS World via UDP.

- **Receives** JSON telemetry from `DiscoExport.lua` on UDP port 7779 (20 Hz)
- **Sends** `CLICK` commands to DCS on UDP port 7780
- **Indexes** cockpit control definitions from `data/F-4E.json`

Currently supports the **F-4E Phantom II** (F-4E-45MC module).

---

## Architecture

```
DCS World (DiscoExport.lua)
        │  JSON packets  (UDP 7779, 20 Hz)
        ▼
   UdpReceiver
        │
   DiscoIO::onDatagramReceived()
        │  parse JSON sections
        ├─► flight / nav / engine / mech / weapons / warnings / position
        ├─► contacts  (1 Hz)
        ├─► rwr
        └─► args  (per-arg cockpit deltas)

Disco app
        │  command("GEAR_DOWN")
        ▼
   DiscoIO::command()
        │  registry_.findInput() / findAction()
        ▼
   CommandSender → "CLICK <device_id> <command_id> <value>\n"  (UDP 7780)
```

---

## Quick Start

```cpp
#include "disco_io.h"
using namespace disco_io;

DiscoIO io;

DiscoIO::Config cfg;
cfg.data_dir    = "data";       // directory containing F-4E.json
cfg.aircraft    = "F-4E";
cfg.export_port = 7779;         // telemetry from DCS
cfg.import_port = 7780;         // commands to DCS

if (!io.init(cfg)) {
    // logs reason to stderr
    return;
}

// Push-model: fire callback whenever flight data changes
io.onFlightUpdate([](const FlightState& s) {
    printf("IAS %.1f m/s  ALT %.0f m  HDG %.1f deg\n",
           s.ias, s.alt, s.hdg * 57.2958f);
});

// Send a named action to DCS
io.command("GEAR_DOWN");   // executes all steps defined in F-4E.json

// Or send a raw input by ID
io.command("PLT_GEAR_LEVER", 1.0f);

// Poll a cockpit value by output ID
float alt = io.readFloat("PLT_ALTIMETER");

io.shutdown();
```

---

## Configuration

| Field | Default | Description |
|---|---|---|
| `data_dir` | `"data"` | Directory containing the aircraft JSON file |
| `aircraft` | `"F-4E"` | Base name of the JSON file (without `.json`) |
| `listen_addr` | `"0.0.0.0"` | Local bind address for telemetry UDP socket |
| `export_port` | `7779` | UDP port receiving telemetry from DCS |
| `import_host` | `"127.0.0.1"` | DCS host to send commands to |
| `import_port` | `7780` | UDP port DCS receives commands on |
| `receive_enabled` | `true` | Set `false` for send-only / command-dispatch mode |

### Send-only mode

When `receive_enabled = false` the UDP receiver is not started and no telemetry socket is opened. `readFloat()` always returns `0.0f` and no callbacks ever fire. Use this when another component already owns port 7779.

---

## Telemetry Callbacks

All callbacks fire on the UDP receive thread. Copy data out quickly; do not call `shutdown()` from inside a callback.

Each section callback fires **on first receipt** and then only when at least one field changes.  
The `contacts` callback always fires whenever the `"contacts"` section is present in a packet (rate-limited to 1 Hz by Lua).

### Registration pattern

```cpp
// Register
io.onFlightUpdate([](const FlightState& s) { /* ... */ });

// Poll instead
FlightState snap = io.flightState();
```

### Sections

| Method | Struct | Rate | Source (Lua) |
|---|---|---|---|
| `onFlightUpdate` | `FlightState` | 20 Hz | `LoGetADIPitchBankYaw`, `LoGetVectorVelocity`, etc. |
| `onNavUpdate` | `NavState` | 20 Hz | `LoGetControlPanel_HSI`, `LoGetNavigationInfo` |
| `onEngineUpdate` | `EngineState` | 20 Hz | `LoGetEngineInfo` |
| `onMechUpdate` | `MechState` | 20 Hz | `LoGetMechInfo` |
| `onWeaponsUpdate` | `WeaponsState` | 20 Hz | `LoGetPayloadInfo`, `LoGetSnares` |
| `onWarningsUpdate` | `WarningsState` | 20 Hz | `LoGetMCPState` |
| `onPositionUpdate` | `PositionState` | 20 Hz | `LoGetSelfData` |
| `onContactsUpdate` | `ContactsState` | 1 Hz | `LoGetWorldObjects("units")` |
| `onRwrUpdate` | `RwrState` | 20 Hz | indicator 11 (ALR-46 set_file) |
| `onArgChange(id, cb)` | `float` | 20 Hz | per-arg cockpit delta |

---

## State Structs

### `FlightState`

| Field | Unit | Description |
|---|---|---|
| `ias` | m/s | Indicated airspeed |
| `tas` | m/s | True airspeed |
| `mach` | — | Mach number |
| `alt` | m | Altitude MSL |
| `agl` | m | Altitude AGL |
| `vs` | m/s | Vertical speed |
| `hdg` | rad | Magnetic heading |
| `aoa` | rad | Angle of attack |
| `pitch` | rad | Pitch (nose-up +) |
| `bank` | rad | Bank (right-wing-down +) |
| `yaw` | rad | Yaw |
| `sideslip` | rad | Sideslip angle |
| `slip_ball` | −1..+1 | Slip/skid ball position |
| `gx/gy/gz` | G | Lateral / vertical / longitudinal G |
| `vx/vy/vz` | m/s | Body-axis velocity vector |
| `wx/wy/wz` | m/s | Wind vector |

### `NavState`

| Field | Unit | Description |
|---|---|---|
| `hsi_hdg` | rad | HSI heading pointer |
| `hsi_course` | rad | Selected course |
| `hsi_bearing` | rad | Bearing pointer |
| `hsi_dev` | rad | Course deviation |
| `glide_dev` | rad | ILS glide slope deviation |
| `side_dev` | rad | ILS localizer deviation |
| `radar_alt` | m | Radar altimeter |
| `baro_mmhg` | mmHg | Barometric pressure |
| `mode` | string | Nav master mode |
| `submode` | string | Nav submode |
| `acs` | string | ACS mode |
| `wp_num` | — | Current waypoint number |
| `wp_speed` | m/s | Required waypoint speed |
| `wp_action` | string | Waypoint action |

### `EngineState`

| Field | Unit | Description |
|---|---|---|
| `rpm_l` / `rpm_r` | % | Engine RPM |
| `temp_l` / `temp_r` | °C | EGT |
| `fuel_flow_l` / `fuel_flow_r` | kg/s | Fuel flow |
| `hyd_l` / `hyd_r` | kg/cm² | Hydraulic pressure |
| `fuel_int` | kg | Internal fuel |
| `fuel_ext` | kg | External fuel |

### `MechState`

All positions normalized 0.0–1.0 unless noted.

| Field | Range | Description |
|---|---|---|
| `gear` | 0–1 | Landing gear (0=up, 1=down) |
| `flaps` | 0–1 | Flaps (0=retracted, 1=deployed) |
| `speedbrake` | 0–1 | Speed brake (0=closed, 1=open) |
| `hook` | 0–1 | Arresting hook (0=up, 1=down) |
| `canopy` | 0–1 | Canopy (0=closed, 1=open) |
| `elev_l` / `elev_r` | −1..+1 | Elevator deflection |
| `ail_l` / `ail_r` | −1..+1 | Aileron deflection |
| `rudder` | −1..+1 | Rudder deflection |

### `WeaponsState`

| Field | Description |
|---|---|
| `station` | Currently selected weapon station |
| `cannon` | 20mm rounds remaining |
| `chaff` | Chaff cartridges remaining |
| `flare` | Flare cartridges remaining |

### `WarningsState`

| Field | Description |
|---|---|
| `master_warn` | Master warning light |
| `ap_on` | Autopilot engaged |
| `canopy_open` | Canopy not locked |
| `stall` | Stall warning |
| `gear_fail` | Landing gear system failure |
| `radar_fail` | Radar system failure |
| `eng_l_fail` / `eng_r_fail` | Engine failure |

### `PositionState`

| Field | Unit | Description |
|---|---|---|
| `lat` / `lon` | degrees | Geodetic position |
| `unit` | string | DCS unit name |
| `group` | string | DCS group name |
| `coalition` | 0/1/2 | Neutral / Red / Blue |
| `radar_on` | bool | Radar emitting |

### `ContactEntry` / `ContactsState`

`ContactsState::contacts` is a `std::vector<ContactEntry>` of up to 20 aircraft within 20 nm.

| Field | Unit | Description |
|---|---|---|
| `id` | — | DCS world object ID |
| `name` | string | Unit name |
| `coalition` | 0/1/2 | Neutral / Red / Blue |
| `hdg` | rad | Heading |
| `alt` | m | Altitude MSL |
| `lat` / `lon` | degrees | Position |
| `dist` | m | Slant range |

### `RwrState`

| Field | Description |
|---|---|
| `bearing` | Bearing to priority contact (0–359°), −1 if none |
| `launch` | `true` when any missile symbol active |
| `priority` | `true` when priority diamond displayed |
| `contacts` | Total active contact symbols |
| `priority_sym` | Priority contact symbol string (e.g. `"2"`, `"6"`, `"H"`, `"M"`) |
| `threat_type` | Numeric parse of `priority_sym`, −1 if non-numeric |
| `all_syms` | All active contact symbols from RWR slots 2–20 |

---

## Commands

### Named inputs

```cpp
io.command("PLT_GEAR_LEVER", 1.0f);   // send CLICK with specific value
io.command("PLT_THROTTLE_MIC", 0.0f);
```

The ID must match an `"id"` field in `F-4E.json → inputs`.

### Named actions

```cpp
io.command("GEAR_DOWN");   // value parameter ignored for actions
io.command("GEAR_UP");
io.command("SPEED_BRAKE_IN");
```

Actions are defined in `F-4E.json → actions` and may contain multiple ordered steps (e.g. lift guard then move switch). The `value` parameter is ignored; each step uses its own predefined value.

### Raw commands

```cpp
io.sendRaw("INDICATOR_SCAN\n");
```

Sends a raw UDP datagram to port 7780. Use for debug/diagnostic commands not covered by the registry.

---

## Data File: `data/F-4E.json`

```
F-4E.json
├── "aircraft"  : "F-4E-45MC"
├── "inputs"    : [ InputDef, ... ]   631 entries
├── "outputs"   : [ OutputDef, ... ]  489 entries
└── "actions"   : [ ActionDef, ... ]   64 entries
```

### InputDef fields

| Field | Description |
|---|---|
| `id` | Unique string ID used with `command()` |
| `type` | `push_button`, `toggle_switch`, `spring_3pos`, `potentiometer`, etc. |
| `device_id` | DCS device ID for the `CLICK` command |
| `command_id` | DCS command ID for the `CLICK` command |
| `command_id_2` | Second command ID for spring-3pos release; omitted if not needed |
| `arg_number` | Cockpit arg number for readback; omitted if unavailable |
| `category` | Logical grouping (e.g. `"PLT Gear & Hook"`) |
| `description` | Human-readable label |

### OutputDef fields

| Field | Description |
|---|---|
| `id` | Unique string ID used with `readFloat()` / `onArgChange()` |
| `type` | `float`, `integer`, or `string` |
| `arg_number` | Cockpit argument number; −1 for export-hook-based outputs |
| `range_min` / `range_max` | Float range |
| `max_value` | Upper bound for integer outputs |
| `max_length` | Byte length for string outputs |

### ActionDef fields

| Field | Description |
|---|---|
| `id` | Unique string ID used with `command()` |
| `description` | Human-readable label |
| `category` | Logical grouping |
| `steps` | Array of `{ "input_id": "...", "value": 0.0 }` |

To add a new action, add an entry to the `"actions"` array — no code changes required.

---

## Build

disco-io is built as part of the Disco CMake project:

```
cmake -S . -B out/build/x64-release -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DDISCO_BUILD_TESTS=ON \
    -DDISCO_BUILD_IO_TESTS=ON

cmake --build out/build/x64-release --target disco_io_unit_tests
```

**Important:** invoke CMake through the MSVC developer environment (`vcvarsall.bat x64`) so the compiler can find standard library headers.

To run the unit tests, execute the binary from its own directory so `data/F-4E.json` is found at the relative path `data/F-4E.json`:

```
cd out/build/x64-release/bin
./disco_io_unit_tests.exe
```

### Standalone option

`DISCO_BUILD_IO_TESTS` defaults to the value of `DISCO_BUILD_TESTS`. It can also be set independently:

```
-DDISCO_BUILD_IO_TESTS=ON
```

---

## File Layout

```
disco-io/
├── CMakeLists.txt
├── data/
│   └── F-4E.json              canonical control definitions
├── include/
│   ├── disco_io.h             public facade (DiscoIO class)
│   ├── control_types.h        all state structs and registry types
│   ├── control_registry.h     ControlRegistry class
│   ├── command_sender.h       outbound UDP command writer
│   ├── udp_receiver.h         inbound UDP datagram thread
│   └── state_buffer.h         raw byte buffer for cockpit args
├── src/
│   ├── disco_io.cpp           DiscoIO implementation + all parsers
│   ├── control_registry.cpp   JSON load + index build
│   ├── command_sender.cpp     CLICK packet formatter + socket
│   ├── udp_receiver.cpp       WinSock2 receive thread
│   └── state_buffer.cpp       buffer read/write helpers
├── test_app/
│   └── main.cpp               standalone manual-test console app
└── tests/
    ├── CMakeLists.txt
    ├── test_disco_io.cpp       UDP-injection tests for all 10 sections
    ├── test_state_buffer.cpp
    ├── test_command_sender.cpp
    └── test_control_registry.cpp
```

---

## Limitations / Known Gaps

- **ECS inputs** (`TEMP_CONTROL_SWITCH`, `TEMP_CONTROL_KNOB`): device/command IDs are unknown — require a live DCS `DEBUG_DUMP` to resolve. Marked `ID?` in the extractor output. Do not guess.
- **19 null-arg outputs**: UHF channel digits, IFF code digits, AVTR timers, and CM counters have no `arg_number` and no `list_indication` export. Cannot be read without a DCS export hook.
- **RWR data**: populated via indicator 11 set_file parsing. Symbol strings match the ALR-46 threat library but numeric `threat_type` is −1 for non-numeric symbols (e.g. `"H"` for Hawk).
- **Windows only**: `UdpReceiver` and `CommandSender` use WinSock2. DCS World is Windows-only.
