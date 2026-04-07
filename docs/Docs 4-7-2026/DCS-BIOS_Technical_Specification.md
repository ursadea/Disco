# DCS-BIOS: Full Technical Specification

> **Purpose:** This document provides sufficient technical depth for a capable C++ coding agent to replicate the core functionality of DCS-BIOS, retaining only the minimum Lua code required to hook into DCS World's export API. It covers all network protocols, binary wire formats, Lua integration points, control type definitions, address space layout, and the JSON schema for aircraft module definitions.

---

## Table of Contents

1. [Overview](#1-overview)
2. [Architecture and Data Flow](#2-architecture-and-data-flow)
3. [Network Ports and Transport Protocols](#3-network-ports-and-transport-protocols)
4. [Export Protocol (DCS → Client): Binary Format](#4-export-protocol-dcs--client-binary-format)
   - 4.1 [Address Space](#41-address-space)
   - 4.2 [Integer Values](#42-integer-values)
   - 4.3 [String Values](#43-string-values)
   - 4.4 [Wire Frame Format](#44-wire-frame-format)
   - 4.5 [Synchronization Sequence](#45-synchronization-sequence)
   - 4.6 [Update Rate](#46-update-rate)
   - 4.7 [Frame Parsing State Machine (C++ implementation guide)](#47-frame-parsing-state-machine-c-implementation-guide)
5. [Import Protocol (Client → DCS): Plain Text Commands](#5-import-protocol-client--dcs-plain-text-commands)
   - 5.1 [Command Syntax](#51-command-syntax)
   - 5.2 [Input Interface Types](#52-input-interface-types)
6. [Lua Integration with DCS World](#6-lua-integration-with-dcs-world)
   - 6.1 [Export Hook Functions](#61-export-hook-functions)
   - 6.2 [Key DCS Lua API Calls](#62-key-dcs-lua-api-calls)
   - 6.3 [BIOS.lua File Structure](#63-bios-lua-file-structure)
   - 6.4 [Minimal Lua Shim Required for C++ Replacement](#64-minimal-lua-shim-required-for-c-replacement)
7. [Module System](#7-module-system)
   - 7.1 [Built-in Always-Active Modules](#71-built-in-always-active-modules)
   - 7.2 [CommonData Module](#72-commondata-module)
   - 7.3 [Aircraft-Specific Modules](#73-aircraft-specific-modules)
   - 7.4 [Address Allocation Strategy](#74-address-allocation-strategy)
8. [Aircraft Module Definition: Lua API](#8-aircraft-module-definition-lua-api)
   - 8.1 [Module Lifecycle](#81-module-lifecycle)
   - 8.2 [Util.lua Helper Functions (defineXxx)](#82-utillua-helper-functions-definexxx)
   - 8.3 [Low-Level Module Construction](#83-low-level-module-construction)
9. [JSON Control Definition Schema](#9-json-control-definition-schema)
   - 9.1 [Top-Level Structure](#91-top-level-structure)
   - 9.2 [Control Object](#92-control-object)
   - 9.3 [Input Interface Objects](#93-input-interface-objects)
   - 9.4 [Output Objects](#94-output-objects)
   - 9.5 [Full Control Example (Battery Power Switch)](#95-full-control-example-battery-power-switch)
   - 9.6 [String Output Example (Scratchpad Display)](#96-string-output-example-scratchpad-display)
10. [MetadataStart and MetadataEnd Modules](#10-metadatastart-and-metadataend-modules)
11. [CommonData Module Address Map](#11-commondata-module-address-map)
12. [Known Aircraft Modules and Address Ranges](#12-known-aircraft-modules-and-address-ranges)
13. [BIOSConfig.lua Configuration Options](#13-biosconfiglua-configuration-options)
14. [C++ Implementation Blueprint](#14-c-implementation-blueprint)
    - 14.1 [UDP Export Receiver](#141-udp-export-receiver)
    - 14.2 [Protocol Parser](#142-protocol-parser)
    - 14.3 [State Buffer](#143-state-buffer)
    - 14.4 [Command Sender](#144-command-sender)
    - 14.5 [Control Registry](#145-control-registry)
    - 14.6 [Class Hierarchy for Controls](#146-class-hierarchy-for-controls)
15. [Supported Control Types (Full List)](#15-supported-control-types-full-list)
16. [Known Limitations and Edge Cases](#16-known-limitations-and-edge-cases)

---

## 1. Overview

DCS-BIOS is an export/import middleware for DCS: World that exposes every cockpit control of a supported aircraft to external software and hardware. It works by injecting Lua code into the DCS export pipeline, then bridging the cockpit state to external consumers over UDP/TCP.

**Key design goals:**
- Compact binary export stream, designed to saturate no more than a 115200 bps serial link.
- Plain-text import commands for human readability and ease of debug.
- 16-bit flat address space shared across all active modules in a given frame.
- ~30 updates per second, synchronized with a known 4-byte sentinel.
- Multicast UDP for zero-copy fan-out to multiple consumers.

---

## 2. Architecture and Data Flow

```
┌──────────────────────────────────────────────────────────────┐
│                        DCS World Process                      │
│                                                               │
│  clickabledata.lua  ←→  DCS Simulation Engine                │
│         ↕                                                     │
│  Export.lua (calls dofile → BIOS.lua)                        │
│         ↕                                                     │
│  LuaExportStart / LuaExportAfterNextFrame hooks              │
│         ↕                                                     │
│  Protocol.lua  →  MemoryMap  →  Binary Packet Builder        │
│         ↕                           ↕                        │
│  Input TCP listener (port 7778)     UDP multicast sender     │
│         ↕                           ↕                        │
└─────────────┼───────────────────────┼────────────────────────┘
              │                       │
   (plain text commands in)    (binary export stream out)
              │                       │
              ▼                       ▼
     ┌────────────────┐     ┌──────────────────────┐
     │  C++ App /     │     │  C++ App /           │
     │  Arduino /     │     │  Arduino / Panel /   │
     │  Sim Tool      │◄────│  Replay Tool         │
     └────────────────┘     └──────────────────────┘
```

**Direction summary:**
- **Export (DCS → Client):** DCS pushes binary UDP packets (~30 Hz) describing cockpit state changes.
- **Import (Client → DCS):** Clients push newline-terminated plain-text commands to manipulate cockpit controls.

---

## 3. Network Ports and Transport Protocols

| Direction | Transport | Address / Port | Notes |
|-----------|-----------|----------------|-------|
| Export (out from DCS) | UDP Multicast | `239.255.50.10:5010` | Primary export stream. RFC 2365 local-scope multicast block `239.255.0.0/16`. Loopback interface `127.0.0.1`. Must open socket with `SO_REUSEADDR`. |
| Export (alternate unicast) | UDP Unicast | Configurable in `BIOSConfig.lua` | For systems that cannot handle multicast. |
| Import + Export (bidirectional) | TCP | `127.0.0.1:7778` | Clients can both send commands and receive the export stream over a single TCP connection. Use sparingly; each open TCP connection adds CPU overhead inside the DCS process. |
| Import only (commands to DCS) | UDP | `127.0.0.1:7778` | Stateless command sending without subscribing to export data. |

### Socket Options Required

When binding to the multicast export stream:

```cpp
// Pseudocode
int sock = socket(AF_INET, SOCK_DGRAM, 0);
int reuse = 1;
setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

// Bind to INADDR_ANY (not the multicast group address) on port 5010
struct sockaddr_in addr = {};
addr.sin_family = AF_INET;
addr.sin_port = htons(5010);
addr.sin_addr.s_addr = INADDR_ANY;
bind(sock, (struct sockaddr*)&addr, sizeof(addr));

// Join the multicast group on the loopback interface
struct ip_mreq mreq = {};
mreq.imr_multiaddr.s_addr = inet_addr("239.255.50.10");
mreq.imr_interface.s_addr = inet_addr("127.0.0.1");
setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));
```

---

## 4. Export Protocol (DCS → Client): Binary Format

### 4.1 Address Space

The entire cockpit state of all currently active modules is mapped into a **flat 16-bit address space** of 65536 bytes (32768 16-bit words). Each active module occupies a non-overlapping slice of this space. Addresses are always **16-bit aligned** (even).

The address space is **logical** — DCS-BIOS does not send the full 64 KB every frame. It sends only **change records** (deltas) for values that have changed since the last frame.

### 4.2 Integer Values

Each integer cockpit value is described by three parameters:

| Parameter | Size | Description |
|-----------|------|-------------|
| `address` | 16-bit | Start address of the 16-bit word containing this value. Always even. |
| `mask` | 16-bit | Bitmask within that word that selects the bits belonging to this value. |
| `shift_by` | 4-bit | Number of bits to right-shift after masking. Derivable from mask (trailing zero count). |
| `max_value` | 16-bit | Maximum possible decoded integer value. |

**Decode formula (C++):**

```cpp
uint16_t word = *(uint16_t*)(state_buffer + address);
uint16_t value = (word & mask) >> shift_by;
```

Multiple integer values can be **packed into the same 16-bit word** if their masks are non-overlapping. This is how DCS-BIOS fits many binary switches into a single word.

### 4.3 String Values

String values have:

| Parameter | Description |
|-----------|-------------|
| `address` | 16-bit start address. Always 16-bit aligned. |
| `max_length` | Maximum byte length of the string (fixed). Strings are null-padded. |

Strings are written as raw ASCII bytes into the address space. A string longer than 2 bytes may be **partially updated** across multiple write records within the same frame. Consumers must wait for the **frame sync** (`0x55 0x55 0x55 0x55`) before committing a partially-updated string to avoid inconsistent reads.

### 4.4 Wire Frame Format

Every packet sent over UDP or TCP consists of one or more **write records**, followed or preceded by a sync sequence. Each write record has this structure:

```
Offset  Size  Field
0       2     start_address  (uint16_t, little-endian)
2       2     data_length    (uint16_t, little-endian) — always even
4       N     data           (raw bytes, N = data_length)
```

**Rules:**
- `start_address` is always even.
- `data_length` is always even (data is a sequence of 16-bit words).
- Byte order is **little-endian** throughout.
- Multiple write records may be concatenated in a single UDP datagram.
- A record can span multiple 16-bit words (e.g., a 4-byte string update is `data_length = 4`).

**Example:** Write 4 bytes at address `0x1000`:
```
0x00 0x10   ← address 0x1000 (little-endian)
0x04 0x00   ← length 4 (little-endian)
0x41 0x2D 0x31 0x30  ← data bytes "A-10"
```

### 4.5 Synchronization Sequence

At the **start of each frame**, DCS-BIOS emits the 4-byte sentinel:

```
0x55 0x55 0x55 0x55
```

This does **not** represent a write record. It is a reserved sentinel that cannot appear in normal data. DCS-BIOS guarantees this by splitting any write that would naturally produce this byte sequence into two separate writes.

Consumers use this sentinel to:
1. Detect the start of a new frame.
2. Commit deferred string updates.
3. Re-synchronize after connection drops or partial reads.

### 4.6 Update Rate

DCS-BIOS targets **30 frames per second** export updates. Only changed values are emitted per frame. A frame with no changes still emits the sync sentinel.

### 4.7 Frame Parsing State Machine (C++ implementation guide)

```
States:
  SYNC_WAIT      — searching for 0x55 0x55 0x55 0x55
  ADDR_LOW       — reading low byte of address
  ADDR_HIGH      — reading high byte of address
  LEN_LOW        — reading low byte of length
  LEN_HIGH       — reading high byte of length
  DATA           — reading `length` bytes of data

Transitions:
  SYNC_WAIT: if byte == 0x55, increment sync_count; if sync_count==4 → ADDR_LOW
             else reset sync_count=0 (restart)
  ADDR_LOW:  addr = byte; → ADDR_HIGH
  ADDR_HIGH: addr |= (byte << 8); → LEN_LOW
  LEN_LOW:   len = byte; → LEN_HIGH
  LEN_HIGH:  len |= (byte << 8); bytes_remaining = len; → DATA
  DATA:      write byte to state_buffer[addr + offset++];
             if bytes_remaining-- == 0 → notify listeners → ADDR_LOW
             (but if addr==0x5555 and len==0x5555 treat as SYNC)

On entry to ADDR_LOW after sync:
  - Commit all string updates to the public state buffer.
  - Fire all registered onFrameSync() callbacks.
```

---

## 5. Import Protocol (Client → DCS): Plain Text Commands

### 5.1 Command Syntax

```
<CONTROL_IDENTIFIER> <ARGUMENT>\n
```

- `CONTROL_IDENTIFIER`: ASCII string matching the `identifier` field in the control's JSON definition (e.g., `BATTERY_POWER`, `UFC_1`, `TACAN_MODE`).
- `ARGUMENT`: depends on the input interface type (see below).
- Commands are terminated by a **newline (`\n`)** character.
- Commands are **plain ASCII text** — no binary encoding.
- Commands are sent to **UDP port 7778** or via **TCP port 7778**.

**Example commands:**
```
BATTERY_POWER 1\n
UFC_1 1\n
TACAN_MODE INC\n
RADIO_VOLUME +3200\n
```

### 5.2 Input Interface Types

There are four input interface types. Each control's JSON definition declares which interface(s) it supports.

#### `set_state`

Sets the control to an absolute position.

```
<IDENTIFIER> <integer>\n
```

- Integer range: `0` to the `max_value` of the control's first output.
- Example: `TACAN_MODE 3\n` → sets TACAN mode dial to position 3.

#### `fixed_step`

Increments or decrements by one discrete position.

```
<IDENTIFIER> INC\n
<IDENTIFIER> DEC\n
```

- Used for rotary selectors, radio preset knobs.
- Example: `VHF_PRESET INC\n`

#### `variable_step`

Increments or decrements by a specified magnitude (0–65535).

```
<IDENTIFIER> +<integer>\n
<IDENTIFIER> -<integer>\n
```

- Default step size used by Arduino library: 3200.
- Full range: +65535 to -65535.
- Used for analog dials and continuous knobs.
- Example: `RADIO_VOLUME +3200\n`

#### `action`

Sends a momentary or named action. Used for push buttons and toggle-action controls.

```
<IDENTIFIER> TOGGLE\n
<IDENTIFIER> 0\n
<IDENTIFIER> 1\n
```

- The exact valid argument depends on the control; refer to its JSON definition.
- Example: `UFC_ENT TOGGLE\n`

---

## 6. Lua Integration with DCS World

DCS-BIOS is installed as a Lua script that hooks into DCS World's export system. Understanding these hooks is essential for knowing what minimal Lua must remain.

### 6.1 Export Hook Functions

DCS World calls the following Lua functions in `Export.lua` at defined lifecycle points. DCS-BIOS implements each of them:

| Function | When Called | DCS-BIOS Usage |
|----------|------------|----------------|
| `LuaExportStart()` | Once, just before mission starts | Initialize sockets, reset state buffer, activate modules for current aircraft. |
| `LuaExportStop()` | Once, just after mission ends | Close sockets, flush final state. |
| `LuaExportBeforeNextFrame()` | Before each simulation frame | Read pending commands from import socket; call `performClickableAction` on queued inputs. |
| `LuaExportAfterNextFrame()` | After each simulation frame | Poll all active module `exportHooks`, build binary delta packets, send via UDP/TCP. |

The entry point is:
```lua
-- In Export.lua (user's Saved Games/Scripts folder):
dofile(lfs.writedir() .. [[Scripts\DCS-BIOS\BIOS.lua]])
```

`BIOS.lua` then registers itself into those four hook slots.

### 6.2 Key DCS Lua API Calls

These are DCS World internal Lua API functions that DCS-BIOS relies on. They exist within the DCS export environment only.

| Lua Function | Description |
|-------------|-------------|
| `GetDevice(device_id)` | Returns a cockpit device object by integer ID. Device IDs are defined in each aircraft's `devices.lua`. |
| `dev:get_argument_value(arg_number)` | Returns the current float value (typically 0.0–1.0) of a cockpit argument (switch/dial position). Argument numbers come from the aircraft's `clickabledata.lua`. |
| `dev:performClickableAction(command, value)` | Sends a command to a cockpit device. `command` is the command code from `command_defs.lua`; `value` is the target float value. |
| `GetDevice(0):get_argument_value(arg)` | `device 0` is the mainpanel / primary cockpit device. Most switches live here. |
| `LoGetSelfData()` | Returns a table with position (lat, lon, alt), heading, speed, etc. Used by CommonData. |
| `LoGetIndicatorPowerSupplyStatus()` | Returns power status of cockpit indicators. |
| `BIOS.util.parse_indication(indicator_id)` | DCS-BIOS helper that reads CDU/scratchpad indicator text by indicator ID (calls internal DCS `list_indication()` equivalent). Returns a table of key/value pairs from the cockpit's indication system. |

**Important:** The float values from `get_argument_value()` are typically in range `[0.0, 1.0]` for switches, but some controls use custom ranges (e.g., a 5-position dial may use `0.0, 0.25, 0.5, 0.75, 1.0`). DCS-BIOS normalizes these into integer counts via scaling and masks.

### 6.3 BIOS.lua File Structure

```
Scripts/DCS-BIOS/
├── BIOS.lua              ← Entry point; sets up LuaExportXxx hooks; calls Protocol.lua
├── BIOSConfig.lua        ← User-overridable config: IP addresses, ports, enabled modules
├── lib/
│   ├── Protocol.lua      ← Core: module registry, per-frame stepping, packet assembly
│   ├── MemoryMap.lua     ← Address allocation, integer/string slot management, delta detection
│   ├── Util.lua          ← High-level define* helpers (defineToggleSwitch, etc.)
│   ├── AircraftList.lua  ← Maps aircraft name strings to clickable/FC3 capability flags
│   ├── modules/
│   │   ├── MetadataStart.lua
│   │   ├── MetadataEnd.lua
│   │   ├── CommonData.lua
│   │   ├── A-10C.lua
│   │   ├── F-16C.lua
│   │   ├── FA-18C.lua
│   │   └── ...           ← One file per aircraft
│   └── IOConnections.lua ← UDP/TCP socket management classes
```

**Protocol.lua responsibilities:**
- Maintains a list of all export modules and their associated aircraft names.
- On each frame (`BIOS.protocol.step()`): queries current aircraft name via `LoGetSelfData()`, activates matching modules, runs their `exportHooks`, detects deltas vs. last frame, builds write records, prepends sync sentinel, sends UDP/TCP.
- Receives text commands from import socket; dispatches to the appropriate module's `inputProcessors` table.

**MemoryMap.lua responsibilities:**
- Allocates integer and string slots at specific addresses.
- Each slot tracks its previous value; on `step()`, emits a write record only if the value changed.
- Ensures the sync sentinel `0x55 0x55 0x55 0x55` cannot appear in write record data (splits writes if necessary).

### 6.4 Minimal Lua Shim Required for C++ Replacement

If replacing the C++ Hub logic, the **only Lua code** that must remain is the DCS export hook implementation. The minimal shim looks like this:

```lua
-- MinimalBIOSShim.lua
-- Loaded by Export.lua via: dofile(lfs.writedir() .. "Scripts\\MinimalBIOSShim.lua")

local SHIM_HOST = "127.0.0.1"
local EXPORT_PORT = 5010       -- C++ app listens here (or use multicast)
local IMPORT_PORT = 7778       -- C++ app sends commands here

local socket = require("socket")
local udp_out = socket.udp()
local udp_in  = socket.udp()

function LuaExportStart()
    udp_out:setpeername(SHIM_HOST, EXPORT_PORT)
    udp_in:setsockname(SHIM_HOST, IMPORT_PORT)
    udp_in:settimeout(0)
end

function LuaExportStop()
    udp_out:close()
    udp_in:close()
end

function LuaExportBeforeNextFrame()
    -- Read commands from C++ app and dispatch to cockpit
    local cmd = udp_in:receive()
    while cmd do
        local id, arg = cmd:match("^(%S+)%s+(.+)$")
        if id and inputProcessors[id] then
            inputProcessors[id](arg)
        end
        cmd = udp_in:receive()
    end
end

function LuaExportAfterNextFrame()
    -- Build binary export packet and send to C++ app
    local packet = buildExportPacket()   -- your delta encoder
    udp_out:send(packet)
end
```

The real DCS-BIOS code is more sophisticated (TCP support, multicast, module system, delta encoding), but the above captures the minimal hookpoints. The C++ process handles everything else: parsing, buffering, exposing controls, and providing the API surface.

---

## 7. Module System

### 7.1 Built-in Always-Active Modules

Two modules are always active, regardless of the current aircraft:

| Module | Base Address | Purpose |
|--------|-------------|---------|
| `MetadataStart` | `0x0000` | Publishes frame counter and current aircraft name `_ACFT_NAME`. Always first in address space. |
| `MetadataEnd` | `0xFFFE` | Single 16-bit word at the very top of the address space. Frame counter increments each export frame. |

### 7.2 CommonData Module

Active whenever any aircraft in `AircraftList.lua` is loaded. Exports generic flight data:
- Latitude (degrees, minutes, seconds, fractional seconds)
- Longitude (degrees, minutes, seconds, fractional seconds)
- Altitude (meters MSL, AGL)
- Heading (integer degrees + fractional)
- Airspeed (indicated, true)
- Mach number
- Angle of attack
- Vertical speed
- Pitch and roll angles

The CommonData address block begins at **`0x0400`** in the standard build.

### 7.3 Aircraft-Specific Modules

Each aircraft has exactly one module file (e.g., `A-10C.lua`, `FA-18C.lua`). Each module:
1. Declares a `base_address` (see §7.4).
2. Registers one or more aircraft names it should activate for.
3. Defines all controls via the `defineXxx` helper functions.
4. Allocates integer and string slots from its `MemoryMap`.
5. Populates `exportHooks` (functions called each frame to read cockpit state).
6. Populates `inputProcessors` (functions called when a matching command arrives).

### 7.4 Address Allocation Strategy

Base addresses are assigned manually in each module definition. Convention:

- MetadataStart: `0x0000`
- MetadataEnd: `0xFFFE`
- CommonData: `0x0400`
- Aircraft modules: start after `0x0400 + CommonData size`, spaced at least `0x0400` (1 KiB) apart.
- Rule of thumb: take the highest existing module base address + `0x0400`.

Within a module, the `MemoryMap` object allocates integer slots greedily into 16-bit words, packing as many bits as possible per word. String slots are allocated at the next available even address.

---

## 8. Aircraft Module Definition: Lua API

### 8.1 Module Lifecycle

```lua
BIOS.protocol.beginModule("A-10C", 0x1000)
BIOS.protocol.setExportModuleAircrafts({"A-10C", "A-10C_2"})

-- ... control definitions here ...

BIOS.protocol.endModule()
```

- `beginModule(name, base_address)` — creates a new module with the given name and starting address.
- `setExportModuleAircrafts(list)` — array of DCS aircraft name strings. The module activates only when one of these is the current aircraft.
- `endModule()` — finalizes the module and writes its JSON definition.

Inside the `beginModule`/`endModule` block, the variable `moduleBeingDefined` refers to the current module being constructed.

### 8.2 Util.lua Helper Functions (defineXxx)

These are convenience wrappers that create `exportHooks`, `inputProcessors`, allocate memory, and emit `document{}` entries in a single call.

| Function | Control Type | Lua Signature |
|----------|-------------|---------------|
| `defineToggleSwitch` | 2-position toggle | `(id, device_id, command, arg_number, category, description)` |
| `defineSwitch3Pos` | 3-position switch | same |
| `defineSwitchMultiPos` | N-position rotary | `(id, device_id, command, arg_number, num_positions, category, description)` |
| `definePushButton` | Momentary button | `(id, device_id, command, arg_number, category, description)` |
| `defineRotaryEncoder` | Continuous rotary | `(id, device_id, command, step, category, description)` |
| `definePotentiometer` | Analog pot (0.0–1.0) | `(id, device_id, command, arg_number, category, description)` |
| `defineIndicatorLight` | Binary LED/indicator | `(id, arg_number, category, description)` |
| `defineString` | Text display | `(id, getter_fn, max_length, category, description)` |
| `defineIntegerFromGetter` | Integer from custom getter | `(id, getter_fn, max_value, category, description)` |
| `defineFloatFromArg` | Scaled float from arg | `(id, device_id, arg_number, scale, category, description)` |
| `define3PosTumb` | 3-pos with custom step | custom per aircraft |
| `defineTumb` | Thumbwheel/rotary with limits | `(id, device_id, command, arg_number, step, limits, cycle, reverse, category, description)` |

### 8.3 Low-Level Module Construction

For controls that cannot be expressed by helper functions, the raw API is:

```lua
-- Allocate an integer slot in the memory map
local myValue = moduleBeingDefined.memoryMap:allocateInt{ maxValue = 65535 }

-- Register an export hook: called once per frame with dev0 = GetDevice(0)
moduleBeingDefined.exportHooks[#moduleBeingDefined.exportHooks+1] = function(dev0)
    myValue:setValue(math.floor(dev0:get_argument_value(246) * 65535 + 0.5))
end

-- Register an input processor: called when command with matching id arrives
moduleBeingDefined.inputProcessors["MY_CONTROL"] = function(value)
    local v = tonumber(value)
    GetDevice(1):performClickableAction(3006, v)
end

-- Document the control for JSON output
BIOS.util.document {
    identifier = "MY_CONTROL",
    category = "Panel Name",
    description = "Human readable description",
    inputs = { { interface = "set_state", max_value = 65535, description = "Set value" } },
    outputs = { {
        type = "integer",
        address = myValue.address,
        mask = myValue.mask,
        shift_by = myValue.shift_by,
        max_value = 65535,
        description = "Current value",
        suffix = ""
    } }
}
```

---

## 9. JSON Control Definition Schema

Each aircraft module produces a JSON file (e.g., `A-10C.json`) describing all its controls. This is the machine-readable definition consumed by C++ code to know what controls exist, where they live in the address space, and how to send commands.

### 9.1 Top-Level Structure

```json
{
  "CONTROL_IDENTIFIER": { /* Control Object */ },
  "ANOTHER_CONTROL":    { /* Control Object */ },
  ...
}
```

The top-level is a JSON object keyed by control identifier strings.

### 9.2 Control Object

```json
{
  "identifier":    "BATTERY_POWER",
  "category":      "Electrical Power Panel",
  "description":   "Battery Power Switch",
  "control_type":  "selector",
  "inputs":  [ /* array of Input Interface Objects */ ],
  "outputs": [ /* array of Output Objects */ ]
}
```

| Field | Type | Description |
|-------|------|-------------|
| `identifier` | string | Unique control ID. Used in import commands and as the JSON key. |
| `category` | string | Panel/group name (e.g., "UFC", "Electrical Power Panel"). |
| `description` | string | Human-readable label. |
| `control_type` | string | One of: `"selector"`, `"led"`, `"display"`, `"metadata"`, `"action"`. |
| `inputs` | array | Zero or more input interface objects. |
| `outputs` | array | Zero or more output objects. |

### 9.3 Input Interface Objects

#### `set_state`
```json
{
  "interface": "set_state",
  "max_value": 1,
  "description": "Set the switch position"
}
```

#### `fixed_step`
```json
{
  "interface": "fixed_step",
  "description": "Increment/Decrement by one step (INC or DEC)"
}
```

#### `variable_step`
```json
{
  "interface": "variable_step",
  "max_value": 65535,
  "suggested_step": 3200,
  "description": "Add or subtract a value (+N or -N)"
}
```

#### `action`
```json
{
  "interface": "action",
  "argument": "TOGGLE",
  "description": "Toggle the switch"
}
```

### 9.4 Output Objects

#### Integer Output
```json
{
  "type":        "integer",
  "address":     4096,
  "mask":        32768,
  "shift_by":    15,
  "max_value":   1,
  "suffix":      "",
  "description": "Battery switch position (0=off, 1=on)"
}
```

| Field | Type | Description |
|-------|------|-------------|
| `type` | `"integer"` | This is an integer output. |
| `address` | uint16 | Address of the 16-bit word in the state buffer. |
| `mask` | uint16 | Bitmask selecting this value's bits within the word. |
| `shift_by` | uint8 | Right-shift count (equals the position of the lowest set bit in mask). |
| `max_value` | uint16 | Maximum decoded value (after masking and shifting). |
| `suffix` | string | Units suffix (e.g., `"°"`, `"kts"`, `""`) — informational only. |
| `description` | string | Human-readable description. |

#### String Output
```json
{
  "type":        "string",
  "address":     8192,
  "max_length":  24,
  "suffix":      "",
  "description": "Scratchpad display line 1"
}
```

| Field | Type | Description |
|-------|------|-------------|
| `type` | `"string"` | This is a string output. |
| `address` | uint16 | Start address in the state buffer. |
| `max_length` | uint16 | Fixed maximum byte length (padded with spaces or nulls). |
| `suffix` | string | Informational suffix. |
| `description` | string | Human-readable description. |

### 9.5 Full Control Example (Battery Power Switch)

```json
{
  "BATTERY_POWER": {
    "category": "Electrical Power Panel",
    "control_type": "selector",
    "description": "Battery Power Switch",
    "identifier": "BATTERY_POWER",
    "inputs": [
      {
        "description": "set the switch position -- 0 = off, 1 = on",
        "interface": "set_state",
        "max_value": 1
      }
    ],
    "outputs": [
      {
        "address": 4096,
        "description": "selector position",
        "mask": 32768,
        "max_value": 1,
        "shift_by": 15,
        "suffix": "",
        "type": "integer"
      }
    ]
  }
}
```

Corresponding Lua in A-10C.lua:

```lua
-- defineToggleSwitch(id, device_id, command, arg_number, category, description)
defineToggleSwitch("BATTERY_POWER", 1, 3006, 246, "Electrical Power Panel", "Battery Power")
```

What this expands to internally:
1. Allocate 1-bit integer slot at some address/mask (e.g., `address=0x1000`, `mask=0x8000`, `shift_by=15`).
2. Export hook: `batterySwitchState:setValue(dev0:get_argument_value(246) > 0.5 and 1 or 0)`
3. Input processor for `"BATTERY_POWER"`: parses value, calls `GetDevice(1):performClickableAction(3006, value)`
4. `document{}` call with the JSON fields above.

### 9.6 String Output Example (Scratchpad Display)

```json
{
  "UFC_SCRATCHPAD_STRING_1": {
    "category": "UFC",
    "control_type": "display",
    "description": "UFC Scratchpad String 1",
    "identifier": "UFC_SCRATCHPAD_STRING_1",
    "inputs": [],
    "outputs": [
      {
        "address": 5192,
        "description": "UFC Scratchpad String 1",
        "max_length": 2,
        "suffix": "",
        "type": "string"
      }
    ]
  }
}
```

---

## 10. MetadataStart and MetadataEnd Modules

These modules are always active. Their addresses are fixed.

### MetadataStart (`0x0000`)

| Identifier | Address | Type | Description |
|------------|---------|------|-------------|
| `_UPDATE_COUNTER` | `0x0000` | integer, mask=`0x00FF`, shift=0, max=255 | Frame counter (0–255, wraps). Increments every export frame. |
| `_ACFT_NAME` | `0x0002` | string, max_length=24 | Currently active aircraft name, e.g. `"A-10C"`. Empty string if no aircraft. |

### MetadataEnd (`0xFFFE`)

| Identifier | Address | Type | Description |
|------------|---------|------|-------------|
| `_METADATAEND_UPDATE_COUNTER` | `0xFFFE` | integer, mask=`0x00FF`, shift=0, max=255 | Mirrors `_UPDATE_COUNTER`. Useful for detecting frame completion. |

A consumer that reads data between matching values of `_UPDATE_COUNTER` (MetadataStart) and `_METADATAEND_UPDATE_COUNTER` (MetadataEnd) has received a complete, self-consistent cockpit state snapshot.

---

## 11. CommonData Module Address Map

Base address: `0x0400` (1024 decimal). Selected exports:

| Identifier | Address | Mask | Shift | Max | Description |
|------------|---------|------|-------|-----|-------------|
| `DCS_BIOS` | `0x0400` | — | — | 6 chars | DCS-BIOS version string |
| `MISS_TIME` | `0x040C` | `0xFFFF` | 0 | 65535 | Mission time (seconds) |
| `LAT_DEG` | `0x0410` | `0x00FF` | 0 | 90 | Latitude degrees |
| `LAT_MIN` | `0x0412` | `0x003F` | 0 | 59 | Latitude minutes |
| `LAT_SEC` | `0x0414` | `0x003F` | 0 | 59 | Latitude seconds |
| `LAT_SEC_FRAC` | `0x0422` | `0xFFFF` | 0 | 65535 | Latitude fractional seconds / 65535 |
| `LON_DEG` | `0x0416` | `0x00FF` | 0 | 180 | Longitude degrees |
| `LON_MIN` | `0x0418` | `0x003F` | 0 | 59 | Longitude minutes |
| `LON_SEC` | `0x041A` | `0x003F` | 0 | 59 | Longitude seconds |
| `LON_SEC_FRAC` | `0x0432` | `0xFFFF` | 0 | 65535 | Longitude fractional seconds / 65535 |
| `ALT_MSL_FT` | `0x0440` | `0xFFFF` | 0 | 65535 | Altitude MSL in feet |
| `ALT_AGL_FT` | `0x0442` | `0xFFFF` | 0 | 65535 | Altitude AGL in feet |
| `HDG_DEG` | `0x0446` | `0x01FF` | 0 | 360 | Magnetic heading (degrees) |
| `HDG_DEG_FRAC` | `0x0436` | `0xFE00` | 9 | 127 | Heading fractional (divide by 127) |
| `TAS_KTS` | `0x0448` | `0xFFFF` | 0 | 65535 | True airspeed (knots) |
| `IAS_KTS` | `0x044A` | `0xFFFF` | 0 | 65535 | Indicated airspeed (knots) |
| `MACH` | `0x044C` | `0xFFFF` | 0 | 65535 | Mach × 1000 |
| `AOA_DEG` | `0x044E` | `0xFFFF` | 0 | 65535 | Angle of attack (degrees × 100) |
| `VERT_VEL` | `0x0450` | `0xFFFF` | 0 | 65535 | Vertical velocity (ft/min offset by 32767) |
| `PITCH_DEG` | `0x0452` | `0xFFFF` | 0 | 65535 | Pitch angle × 100 |
| `ROLL_DEG` | `0x0454` | `0xFFFF` | 0 | 65535 | Roll angle × 100 |

> Note: exact addresses may differ slightly between DCS-BIOS forks. Always refer to the JSON definition files for the authoritative addresses for your build.

---

## 12. Known Aircraft Modules and Address Ranges

Each aircraft module occupies a unique base address. Representative examples from the DCS-Skunkworks / DCSFlightpanels forks:

| Aircraft | Module Name | Approx. Base Address |
|----------|------------|---------------------|
| A-10C / A-10C II | `A-10C` | `0x1000` |
| AV-8B Harrier | `AV8BNA` | `0x1400` |
| F-16C Viper | `F-16C_50` | `0x4400` |
| F/A-18C Hornet | `FA-18C_hornet` | `0x7400` |
| F-14A/B Tomcat | `F-14B` | `0x5400` |
| UH-1H Huey | `UH-1H` | `0x2600` |
| Ka-50 Black Shark | `Ka-50` | `0x1800` |
| Mi-8MTV2 | `Mi-8MT` | `0x2200` |
| A-4E-C (mod) | `A-4E-C` | `0x3000` |
| C-101CC/EB | `C-101CC` | `0x3400` |
| L-39C/ZA | `L-39C` | `0x3800` |
| M-2000C | `M-2000C` | `0x3C00` |
| MiG-21Bis | `MiG-21Bis` | `0x4000` |
| SA342 Gazelle | `SA342M` | `0x5000` |
| Spitfire LF Mk IX | `SpitfireLFMkIX` | `0x6000` |
| AJS-37 Viggen | `AJS37` | `0x6400` |
| JF-17 Thunder | `JF-17` | `0x6800` |
| F-15C (FC3) | CommonData only | N/A |

FC3 aircraft (Flaming Cliffs) have no clickable cockpits and cannot have aircraft-specific input controls, but they still export CommonData.

---

## 13. BIOSConfig.lua Configuration Options

This file is loaded last and overrides any global BIOS settings.

```lua
-- Example BIOSConfig.lua

-- Set the export destination (overrides default multicast)
BIOS.protocol.io_connections = {
    -- Multicast UDP export (default)
    BIOS.protocol.UDPMulticastConnection:new({
        host = "239.255.50.10",
        port = 5010,
        send = true,   -- send export data here
        recv = false,  -- don't receive commands from here
    }),
    -- Also send to a specific unicast address:
    BIOS.protocol.UDPSendOnlyConnection:new({
        host = "192.168.1.50",
        port = 5010
    }),
    -- TCP listener for bidirectional (commands + export):
    BIOS.protocol.TCPServer:new({
        host = "127.0.0.1",
        port = 7778,
    }),
}
```

Key configurable options:

| Option | Default | Description |
|--------|---------|-------------|
| Multicast export address | `239.255.50.10:5010` | Where export stream is multicast. |
| TCP port | `7778` | Port for bidirectional TCP connection. |
| Unicast export targets | None | Additional unicast export targets. |
| `BIOS.protocol.io_connections` | Multicast + TCP | Full list of I/O connections. |

---

## 14. C++ Implementation Blueprint

### 14.1 UDP Export Receiver

```cpp
class DcsBiosUdpReceiver {
public:
    void start() {
        // 1. Create UDP socket
        // 2. Set SO_REUSEADDR
        // 3. Bind to INADDR_ANY:5010
        // 4. Join multicast group 239.255.50.10 on 127.0.0.1
        // 5. Spawn receive thread: recvfrom() → feedToParser()
    }
    void feedToParser(const uint8_t* data, size_t len);
};
```

### 14.2 Protocol Parser

```cpp
class DcsBiosProtocolParser {
    enum class State { SYNC_WAIT, ADDR_LOW, ADDR_HIGH, LEN_LOW, LEN_HIGH, DATA };
    State state_ = State::SYNC_WAIT;
    uint8_t sync_count_ = 0;
    uint16_t addr_ = 0, len_ = 0;
    uint16_t bytes_remaining_ = 0;
    uint16_t data_offset_ = 0;

public:
    void processByte(uint8_t byte) {
        switch (state_) {
        case State::SYNC_WAIT:
            if (byte == 0x55) { if (++sync_count_ == 4) { onFrameSync(); state_ = State::ADDR_LOW; sync_count_ = 0; } }
            else sync_count_ = 0;
            break;
        case State::ADDR_LOW:  addr_  = byte;          state_ = State::ADDR_HIGH; break;
        case State::ADDR_HIGH: addr_ |= (byte << 8);   state_ = State::LEN_LOW;   break;
        case State::LEN_LOW:   len_   = byte;           state_ = State::LEN_HIGH;  break;
        case State::LEN_HIGH:  len_  |= (byte << 8);
                               bytes_remaining_ = len_;
                               data_offset_ = 0;
                               if (len_ == 0) { state_ = State::ADDR_LOW; break; }
                               state_ = State::DATA; break;
        case State::DATA:
            stateBuffer_[addr_ + data_offset_++] = byte;
            notifyListeners(addr_, byte);
            if (--bytes_remaining_ == 0) state_ = State::ADDR_LOW;
            break;
        }
    }

    void onFrameSync() {
        commitStringUpdates();
        fireFrameSyncCallbacks();
    }

private:
    uint8_t stateBuffer_[65536] = {};
    // ... listeners, callbacks ...
};
```

### 14.3 State Buffer

```cpp
class DcsBiosStateBuffer {
    uint8_t buffer_[65536] = {};

public:
    uint16_t getInt(uint16_t address, uint16_t mask, uint8_t shift_by) const {
        uint16_t word;
        memcpy(&word, buffer_ + address, 2);  // little-endian safe
        return (word & mask) >> shift_by;
    }

    std::string getString(uint16_t address, uint16_t max_length) const {
        return std::string(reinterpret_cast<const char*>(buffer_ + address), max_length);
    }

    void write(uint16_t address, const uint8_t* data, uint16_t length) {
        memcpy(buffer_ + address, data, length);
    }
};
```

### 14.4 Command Sender

```cpp
class DcsBiosCommandSender {
    SOCKET sock_;
    sockaddr_in dest_;

public:
    void sendCommand(const std::string& identifier, const std::string& argument) {
        std::string cmd = identifier + " " + argument + "\n";
        sendto(sock_, cmd.c_str(), cmd.size(), 0, (sockaddr*)&dest_, sizeof(dest_));
    }

    void setState(const std::string& id, int value) {
        sendCommand(id, std::to_string(value));
    }
    void fixedStep(const std::string& id, bool increment) {
        sendCommand(id, increment ? "INC" : "DEC");
    }
    void variableStep(const std::string& id, int delta) {
        sendCommand(id, (delta >= 0 ? "+" : "") + std::to_string(delta));
    }
    void action(const std::string& id, const std::string& arg = "TOGGLE") {
        sendCommand(id, arg);
    }
};
```

### 14.5 Control Registry

```cpp
struct OutputDef {
    enum class Type { Integer, String } type;
    uint16_t address;
    uint16_t mask;       // integer only
    uint8_t  shift_by;   // integer only
    uint16_t max_value;  // integer only
    uint16_t max_length; // string only
    std::string description;
    std::string suffix;
};

struct InputDef {
    enum class Interface { SetState, FixedStep, VariableStep, Action } interface;
    uint16_t max_value;
    int      suggested_step;
    std::string argument;
    std::string description;
};

struct ControlDef {
    std::string identifier;
    std::string category;
    std::string description;
    std::string control_type;
    std::vector<InputDef>  inputs;
    std::vector<OutputDef> outputs;
};

class ControlRegistry {
    std::unordered_map<std::string, ControlDef> controls_;
public:
    void loadFromJson(const std::string& jsonPath);  // parse aircraft JSON
    const ControlDef* find(const std::string& id) const;
    std::vector<std::string> allIdentifiers() const;
    std::vector<std::string> categories() const;
    std::vector<const ControlDef*> byCategory(const std::string& cat) const;
};
```

### 14.6 Class Hierarchy for Controls

```
DcsBiosControl (base)
├── DcsBiosIntegerOutput   — reads value from state buffer via address/mask/shift
├── DcsBiosStringOutput    — reads string from state buffer via address/length
├── DcsBiosSetStateInput   — sends "<id> <N>\n"
├── DcsBiosFixedStepInput  — sends "<id> INC\n" or "<id> DEC\n"
├── DcsBiosVariableStepInput — sends "<id> +N\n" or "<id> -N\n"
└── DcsBiosActionInput     — sends "<id> TOGGLE\n" or "<id> <arg>\n"
```

---

## 15. Supported Control Types (Full List)

The following control types can appear in aircraft module definitions.

| `control_type` JSON value | Description | Typical Input Interfaces | Typical Output Types |
|--------------------------|-------------|--------------------------|----------------------|
| `selector` | Toggle switch, rotary selector, multi-position switch | `set_state`, `fixed_step` | `integer` |
| `led` | Indicator light, warning light | none | `integer` (0=off, 1=on) |
| `display` | Text or numeric display (CDU, UFC, HUD data) | none | `string` or `integer` |
| `metadata` | Internal BIOS metadata | none | `string` or `integer` |
| `action` | Push button, momentary switch | `action`, `set_state` | `integer` |
| `analog_gauge` | Continuously variable instrument (servo) | `set_state` (if inputtable) | `integer` (0–65535) |
| `encoder` | Rotary encoder (continuous rotation) | `fixed_step`, `variable_step` | none or `integer` |

### Arduino Library Control Classes (C++ reference types)

| Arduino Class | Maps to | Description |
|--------------|---------|-------------|
| `DcsBios::Switch2Pos` | `selector`, 2-pos | 2-position toggle; sends `set_state 0` or `set_state 1` |
| `DcsBios::Switch3Pos` | `selector`, 3-pos | 3-position switch |
| `DcsBios::SwitchMultiPos` | `selector`, N-pos | N-position selector with configurable count |
| `DcsBios::PushButton` | `action` | Momentary push button |
| `DcsBios::ActionButton` | `action` | Action with custom argument |
| `DcsBios::RotaryEncoder` | `encoder` | Sends `fixed_step INC/DEC` or `variable_step +N/-N` |
| `DcsBios::Potentiometer` | `selector`/analog | Analog 0–65535 output, sends `set_state N` |
| `DcsBios::LED` | `led` output | Lights an LED based on integer output value |
| `DcsBios::ServoOutput` | `analog_gauge` output | Drives a servo based on integer output (0–65535) |
| `DcsBios::IntegerBuffer` | any `integer` output | Custom callback on value change |
| `DcsBios::StringBuffer` | any `string` output | Custom callback on string change |
| `DcsBios::ProtocolParser` | — | The state machine parser |
| `DcsBios::ExportStreamListener` | — | Base class for output callbacks; has `onDcsBiosWrite(addr, data)` and `onDcsBiosFrameSync()` |
| `DcsBios::PollingInput` | — | Base class for all input classes; `pollInputs()` called each loop |

---

## 16. Known Limitations and Edge Cases

**Sync sentinel guarantee:** The byte sequence `0x55 0x55 0x55 0x55` will never appear in a normal write record. If a write would produce this, DCS-BIOS splits it into two separate writes. Parsers must not assume all `0x55` sequences are sync — they must track that exactly 4 consecutive `0x55` bytes arrived outside the context of an active write.

**String update atomicity:** String values longer than 2 bytes may be partially updated within a single frame (multiple write records). Consumers must buffer string updates until the next frame sync before presenting them as a coherent value.

**FC3 aircraft:** Flaming Cliffs 3 aircraft do not expose a clickable cockpit API. DCS-BIOS can only export CommonData (position, heading, etc.) for these aircraft. No individual cockpit controls are accessible.

**Address overlap prevention:** It is the module author's responsibility to choose non-overlapping base addresses. There is no runtime enforcement within DCS-BIOS itself. Overlapping modules produce corrupted export data.

**TCP connection cost:** Each open TCP connection to port 7778 blocks DCS's simulation thread briefly to service the socket. For performance-critical applications, prefer UDP.

**Aircraft name discovery:** To find the exact string to use in `setExportModuleAircrafts`, land in the aircraft and inspect `MetadataStart/_ACFT_NAME` from the export stream. Common gotchas: the F/A-18C is `"FA-18C_hornet"`, the A-10C II is `"A-10C_2"`, the F-16C is `"F-16C_50"`.

**Argument number / device ID discovery:** These values come from the aircraft's internal Lua files (`clickabledata.lua`, `devices.lua`, `command_defs.lua`). They are not standardized across aircraft and must be extracted by examining each aircraft's module files or using DCS's built-in Lua console.

**multicast on non-loopback NICs:** The multicast group `239.255.50.10` is joined on the loopback interface. On machines with multiple NICs, ensure the loopback interface is used for the `imr_interface` in `IP_ADD_MEMBERSHIP`. Joining on the wrong NIC will result in no packets received.

**Rate limiting:** DCS-BIOS targets 30 Hz but the actual rate is governed by DCS's simulation frame rate. At low frame rates (10–15 fps), updates also arrive at 10–15 Hz.

---

*Document compiled from: DCS-BIOS Developer Guide (v0.1.0–v0.10.0), DCS-Skunkworks/dcs-bios GitHub repository, DCSFlightpanels/dcs-bios fork, dcs-bios.readthedocs.io, module-a-10c and module-f-14b source Lua files, DCS World Hoggit Wiki export documentation, and CommonData JSON definitions.*

*Last researched: April 2026.*
