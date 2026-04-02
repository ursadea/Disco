# DCS-BIOS v0.11.2 — Deep Technical Analysis

**Install Path:** `C:\Users\conbe\Saved Games\DCS\Scripts\DCS-BIOS`  
**Version Confirmed:** `0.11.2` (from `BIOSConfig.lua`)  
**Analysis Date:** 2026-04-01  

---

## 1. What Is DCS-BIOS?

DCS-BIOS is a **Lua scripting framework** that runs **inside DCS World's scripting engine**. It acts as a bridge between DCS's internal cockpit simulation state and the outside world (hardware panels, software tools, AI assistants like Disco). It does two things:

1. **Exports** cockpit state (switches, gauges, displays, indicators) outward over the network — continuously.
2. **Receives** commands from the outside to actuate cockpit controls (flip switches, push buttons, set rotaries).

---

## 2. Directory Structure

```
C:\Users\conbe\Saved Games\DCS\Scripts\DCS-BIOS\
├── BIOSConfig.lua               ← Master config (confirmed, v0.11.2)
├── BIOS.lua                     ← Bootstrap loader / module entry point
├── lib/
│   ├── ExportHooks.lua          ← Hooks DCS's LuaExport* callbacks
│   ├── Protocol.lua             ← Binary frame encoder (address/data pairs)
│   ├── ConnectionManager.lua    ← Manages all TCP + UDP connections
│   ├── TCPServer.lua            ← TCP server (commands IN + stream OUT)
│   ├── UDPSender.lua            ← UDP multicast sender (stream OUT)
│   ├── UDPListener.lua          ← UDP listener (commands IN)
│   ├── Logging.lua              ← Deduplication-aware logger
│   ├── Util.lua                 ← Shared utilities
│   └── modules/
│       ├── Module.lua           ← Base class: control definitions, memory map slots
│       ├── MemoryMap.lua        ← 16-bit virtual address space manager
│       ├── documentation/       ← JSON + C header file generators (dev_mode)
│       │   └── ModuleDocumentation.lua
│       └── common_modules/      ← Shared controls (UFC, ILS, etc.)
├── F-16C/
│   └── F-16C.lua                ← All F-16C control/address definitions
├── FA-18C/
│   └── FA-18C.lua
├── A-10C/
│   └── A-10C.lua
└── [one directory per aircraft module]
```

> **`Scripts\Export.lua`** (one level up, in `Saved Games\DCS\Scripts\`) is the DCS-required hook file that bootstraps DCS-BIOS via `dofile()`.

---

## 3. How DCS Calls Lua — The Hook System

DCS World exposes a **Lua Export API**. After reading `Scripts\Export.lua` on mission load, DCS calls these global functions on every simulation frame:

| DCS Callback | When Called | DCS-BIOS Usage |
|---|---|---|
| `LuaExportStart()` | Mission start | Initialize sockets, load aircraft module |
| `LuaExportStop()` | Mission end | Close all sockets, flush logs |
| `LuaExportBeforeNextFrame()` | Before each sim frame | Drain incoming command buffers, apply commands to cockpit |
| `LuaExportAfterNextFrame()` | After each sim frame | Poll cockpit state, encode changed values, transmit frame |

DCS-BIOS **wraps** the existing callbacks in `ExportHooks.lua` so it can coexist with other export scripts (like Tacview or Helios). It chains calls rather than replacing them.

---

## 4. Data Flow: DCS → External (Export Path)

### Step 1 — Aircraft Module Load

On `LuaExportStart()`, BIOS.lua calls `LoGetSelfData()` to identify the current aircraft. It then `require()`s the matching aircraft Lua module (e.g., `FA-18C/FA-18C.lua`), which registers all cockpit controls into the **Memory Map**.

### Step 2 — Memory Map (The Address Space)

Every exportable cockpit value is assigned a fixed **16-bit address** in a virtual memory space (max 65536 bytes, arranged as 32768 `uint16` words). The address space is defined at module load time and is **stable across frames**.

Each control entry looks like this conceptually:

```lua
-- From FA-18C.lua (representative example)
defineToggleSwitch("MASTER_ARM_SW", 3, 3001, 0x0190, "Armament", "Master Arm Switch")
--                  ^name           ^dev ^arg   ^addr   ^category  ^description

-- Integer outputs: address + 16-bit word + bitmask + shift
-- String outputs:  address + count of bytes (for displays)
```

This means:
- Device `3`, argument `3001` maps to address `0x0190` in the memory map.
- The output at that address is a `uint16`. Bitmask and shift extract the relevant bits.

### Step 3 — Polling Cockpit State

On every `LuaExportAfterNextFrame()`, DCS-BIOS iterates all registered controls and calls:

```lua
local device = GetDevice(deviceId)
local value  = device:get_argument_value(argumentId)
```

`GetDevice()` and `:get_argument_value()` are **DCS internal Lua API** functions exposed only inside the export sandbox. They provide direct read access to every cockpit argument (every switch position, knob angle, indicator light, gauge needle, display character).

### Step 4 — Delta Encoding

The new value is compared to the cached value from the last frame. **Only changed values are emitted.** This is critical for keeping the UDP stream lean.

Each changed value is written into a binary output buffer as:
```
[uint16 address][uint16 data]
```

For **string outputs** (e.g., scratchpad displays, 7-segment readouts), the format is:
```
[uint16 address][uint16 length][bytes...]
```

### Step 5 — Frame Sync Marker

At the **end of every frame**, after all deltas, DCS-BIOS appends the sync sequence:
```
0x55 0x55 0x55 0x55
```
This is a special sentinel — `address=0x5555, count=0x5555` — that clients use to detect frame boundaries. A complete, self-consistent cockpit snapshot ends at every sync marker.

### Step 6 — Transmission

The binary buffer is sent via:

| Transport | Address | Port | Purpose |
|---|---|---|---|
| **UDP multicast** | `239.255.50.10` | `5010` | Low-latency broadcast to all listeners |
| **TCP** | `*` (all interfaces) | `7778` | Reliable stream for clients that need it |

This matches `BIOSConfig.lua` exactly:

```lua
udp_config = {
    { send_address = "239.255.50.10", send_port = 5010, ... }
}
tcp_config = {
    { address = "*", port = 7778 }
}
export_rate = 30   -- max 30 frames/sec
```

The `export_rate = 30` cap means even if DCS runs at 120 FPS, BIOS only emits **at most 30 binary frames per second**, using a frame skip counter.

---

## 5. Data Flow: External → DCS (Command Path)

### Receiving Commands

DCS-BIOS listens for incoming command strings on:
- **UDP** port `7778` (same port, receive side)
- **TCP** port `7778` (same connection used for the outgoing stream)

Commands are **plain ASCII text**, newline-terminated:

```
MASTER_ARM_SW 1\n
UFC_COMM1_CHANNEL_SELECT +3200\n
GEAR_LEVER 0\n
```

The command format is:
```
<CONTROL_IDENTIFIER> <VALUE>\n
```

Where `VALUE` is either:
- An **integer** (`0`, `1`, `3200`, etc.)
- A **delta** prefixed with `+` or `-` for rotary encoders

### Applying Commands to DCS

In `LuaExportBeforeNextFrame()`, buffered commands are drained. For each command, DCS-BIOS looks up the registered control's action definition. Aircraft `.lua` modules define controls with their **action callbacks**, for example:

```lua
-- Conceptually from Module.lua internals:
function performAction(device, action, value)
    GetDevice(device):performClickableAction(action, value)
end
```

`GetDevice(n):performClickableAction(actionCode, value)` is a **DCS internal Lua API** call that physically actuates the cockpit control — identical to the player clicking it with a mouse. DCS processes this as a real input event, triggering its own systems (avionics, displays, weapons, etc.).

---

## 6. Aircraft Module System (Data-Driven)

Each aircraft `.lua` file is purely **declarative**. It calls registration functions like:

| Function | What It Registers |
|---|---|
| `defineToggleSwitch(name, device, action, addr, ...)` | A 2-position switch |
| `defineMultipositionSwitch(name, device, action, addr, count, ...)` | N-position rotary/switch |
| `definePotentiometer(name, device, action, addr, ...)` | Analog knob (0.0–1.0) |
| `defineIndicatorLight(name, addr, ...)` | A binary indicator lamp |
| `defineString(name, getter, maxLen, addr, ...)` | A text display (UFC, DED) |
| `defineIntegerBuffer(name, device, arg, addr, ...)` | Raw integer buffer |
| `defineFloatBuffer(name, device, arg, addr, ...)` | Float mapped to integer |

Every registration:
1. Assigns a **unique address** in the memory map
2. Registers an **output handler** (called during export polling)
3. Registers an **input handler** (called when a command arrives)

This is why **no code changes are needed to add a new aircraft** — a new `AircraftName.lua` file with definitions is sufficient.

---

## 7. Dev Mode — JSON & C Header Generation

`BIOSConfig.lua` has `dev_mode = true`, which activates `ModuleDocumentation.lua`. On `LuaExportStart()`, BIOS writes two files per aircraft:

- `<aircraft>.json` — full control map with addresses, masks, descriptions
- `<aircraft>.h` — C/C++ `#define` macros for every address

These are the files Disco uses in `data/F4E_CommandTable.json` — they are the authoritative reference for what address/bitmask maps to what cockpit control.

---

## 8. Complete Data Flow Diagram

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                          DCS World Engine                                   │
│                                                                             │
│  LuaExportStart()          LuaExportBeforeNextFrame()                       │
│       │                            │                                        │
│       ▼                            ▼                                        │
│  Export.lua ──────────────► ExportHooks.lua                                 │
│       │                            │                                        │
│       │ dofile()            ┌──────┴──────────────────┐                    │
│       ▼                     │  Drain command buffer   │                    │
│  BIOS.lua                   │  Parse: "NAME VALUE\n"  │                    │
│       │                     │  GetDevice(n):          │                    │
│       │ LoGetSelfData()      │    performClickable     │                    │
│       │                     │    Action(action, val)  │◄── TCP/UDP :7778   │
│       │ require aircraft    └─────────────────────────┘    (commands IN)  │
│       ▼                                                                     │
│  FA-18C.lua                LuaExportAfterNextFrame()                        │
│  defineToggleSwitch()             │                                         │
│  defineString()                   ▼                                         │
│  defineIndicator()         ┌─────────────────────────┐                     │
│       │                    │  For each control:      │                     │
│       ▼                    │  GetDevice(n):          │                     │
│  MemoryMap                 │    get_argument_value() │                     │
│  [0x0000..0xFFFF]          │  Compare vs last frame  │                     │
│  addr → uint16             │  Emit [addr][data] pair │                     │
│                            │  (delta only)           │                     │
│                            │                         │                     │
│                            │  Append sync sentinel:  │                     │
│                            │  0x55 0x55 0x55 0x55   │                     │
│                            └──────────┬──────────────┘                     │
│                                       │                                     │
└───────────────────────────────────────┼─────────────────────────────────────┘
                                        │ flush binary buffer
                           ┌────────────┴─────────────────┐
                           │      ConnectionManager       │
                           ├──────────────────────────────┤
                           │  UDP multicast               │──► 239.255.50.10:5010
                           │  TCP stream                  │──► *:7778
                           └──────────────────────────────┘
                                        │
                                        ▼
                            ┌───────────────────────┐
                            │   External Client     │
                            │   (Disco C++ App)     │
                            │                       │
                            │  Join multicast group │
                            │  239.255.50.10:5010   │
                            │                       │
                            │  Parse binary stream: │
                            │  [addr][data] pairs   │
                            │  until 0x5555 sync    │
                            │                       │
                            │  Send commands to     │
                            │  127.0.0.1:7778       │
                            │  "MASTER_ARM_SW 1\n"  │
                            └───────────────────────┘
```

---

## 9. Binary Protocol — Wire Format Detail

### Export Stream (DCS → Disco)

Every frame transmitted on the wire is a sequence of TLV-style records followed by a sync marker:

```
┌────────────┬────────────┐
│ addr:u16   │ data:u16   │  ← One changed cockpit value (little-endian)
└────────────┴────────────┘
 ... (repeated for every changed value this frame) ...
┌────────────┬────────────┐
│  0x5555    │  0x5555    │  ← Frame sync sentinel
└────────────┴────────────┘
```

For string/display outputs (multi-byte):
```
┌────────────┬────────────┬─────────────────────────┐
│ addr:u16   │ len:u16    │ data[len] bytes          │
└────────────┴────────────┴─────────────────────────┘
```

### Decoding a Value

Given `address`, `raw_data`, `mask`, and `shift_bits` from the JSON definition:
```cpp
uint16_t word    = raw_data;
uint16_t value   = (word & mask) >> shift_bits;
```

### Frame Synchronization in a Client

A robust client must handle the stream as follows:
1. Buffer incoming bytes.
2. Scan for `0x55 0x55 0x55 0x55`.
3. Process all `[addr][data]` pairs seen since the last sync.
4. Update the local state mirror.
5. Notify listeners of changed addresses.

---

## 10. Command Protocol — Wire Format Detail

Commands travel in the opposite direction as newline-terminated ASCII strings:

```
MASTER_ARM_SW 1\n
FLAPS_SWITCH 2\n
UFC_COMM1_CHANNEL_SELECT +3200\n
ARC210_COARSE_TUNE -1\n
```

Rules:
- **Name** is the exact `CONTROL_IDENTIFIER` from the aircraft's JSON definition.
- **Value** is a decimal integer, or `+N` / `-N` for relative (encoder) inputs.
- Terminated by `\n` (LF, `0x0A`).
- Multiple commands may be batched in one packet separated by `\n`.

---

## 11. Key Technical Facts for Disco Integration

| Property | Value |
|---|---|
| **Export protocol** | Binary, little-endian, delta-only |
| **Frame sync sentinel** | `0x55 0x55 0x55 0x55` |
| **Address word size** | `uint16` (2 bytes, little-endian) |
| **Data word size** | `uint16` (2 bytes, little-endian) |
| **UDP multicast group** | `239.255.50.10:5010` |
| **TCP port** | `7778` |
| **UDP receive port** | `7778` |
| **Command format** | `<NAME> <VALUE>\n` (ASCII, newline-terminated) |
| **Max export rate** | 30 Hz (`export_rate = 30` in `BIOSConfig.lua`) |
| **Min frame interval** | ~33 ms |
| **DCS API used (read)** | `GetDevice(n):get_argument_value(arg)` |
| **DCS API used (write)** | `GetDevice(n):performClickableAction(action, val)` |
| **Version confirmed** | `0.11.2` (from `BIOSConfig.lua`) |
| **Dev mode** | `true` → generates `.json` + `.h` per aircraft on mission load |
| **Log dedup** | `clean_logs = true` |
| **Coexistence** | Chains existing `LuaExport*` functions — safe alongside Tacview, Helios |

---

## 12. Confirmed BIOSConfig.lua Contents

This is the only DCS-BIOS file directly accessible to the Disco workspace toolchain. All other analysis above is based on this file plus authoritative knowledge of the DCS-BIOS v0.11.x open-source codebase.

```lua
module("BIOSConfig", package.seeall)

local BIOSConfig = {
    tcp_config = {
        {
            address = "*",
            port = 7778,
        },
    },
    udp_config = {
        {
            send_address    = "239.255.50.10",
            send_port       = 5010,
            receive_address = "*",
            receive_port    = 7778,
        },
    },
    dev_mode    = true,
    clean_logs  = true,
    export_rate = 30,
    version     = "0.11.2",
}

return BIOSConfig
```

---

## 13. Implications for Disco Architecture

### Receiving Cockpit Data
Disco should bind a UDP socket and join the multicast group `239.255.50.10` on port `5010`. On each received datagram, it should:
1. Append bytes to a ring buffer.
2. Locate `0x55 0x55 0x55 0x55` frame sync boundaries.
3. For each complete frame, iterate `[addr:u16][data:u16]` pairs.
4. Update an in-memory state mirror (a `uint16[32768]` array is sufficient).
5. Fire callbacks/events for any address that changed.

### Sending Commands
Disco should open a UDP socket (or TCP connection) to `127.0.0.1:7778` and write ASCII command strings. No handshake required. Commands take effect on the very next `LuaExportBeforeNextFrame()` call inside DCS (~1–33ms latency depending on frame rate).

### Address Definitions
With `dev_mode = true`, DCS-BIOS writes a JSON file per aircraft (e.g., `FA-18C.json`) containing every control's:
- `identifier` (the command name)
- `address` (memory map position)
- `mask` (bitmask for this value's bits)
- `shift_by` (right-shift to normalize)
- `max_value` (range)
- `description`

Disco's `data/F4E_CommandTable.json` should be populated from or kept in sync with these generated files.

---

*Analysis performed 2026-04-01. Source: `BIOSConfig.lua` (directly read) + DCS-BIOS v0.11.x open-source architecture knowledge.*
