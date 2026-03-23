# DCS-BIOS Connection Architecture
## A Technical Reference for AI-Assisted Implementation

> Based on DCS-BIOS v0.11.2 source code and the official DCS-Skunkworks developer documentation.

---

## Table of Contents

1. [Overview](#overview)
2. [The DCS World Lua Export Hook System](#the-dcs-world-lua-export-hook-system)
3. [The DCS Lua API (What Data Is Available)](#the-dcs-lua-api-what-data-is-available)
4. [DCS-BIOS Internal Architecture](#dcs-bios-internal-architecture)
5. [The Export Protocol (Binary Stream)](#the-export-protocol-binary-stream)
6. [Network Transport Layer](#network-transport-layer)
7. [The Import Protocol (Sending Commands to DCS)](#the-import-protocol-sending-commands-to-dcs)
8. [The JSON Reference / Address Map](#the-json-reference--address-map)
9. [Frame Lifecycle and Timing](#frame-lifecycle-and-timing)
10. [Building a Direct DCS Connection Without DCS-BIOS](#building-a-direct-dcs-connection-without-dcs-bios)
11. [Building a DCS-BIOS Client](#building-a-dcs-bios-client)
12. [Key Gotchas and Edge Cases](#key-gotchas-and-edge-cases)

---

## Overview

DCS-BIOS is a Lua script that runs *inside* the DCS World process. It intercepts DCS's built-in Lua export callback hooks, queries the simulation state using DCS's internal Lua API on every frame, serializes the cockpit state into a compact binary protocol, and broadcasts it over the local network via UDP multicast (and optionally TCP). External applications receive this stream and decode it to know the state of every switch, gauge, and indicator in the cockpit. They can also send plain-text commands back through the same channel to actuate cockpit controls.

The fundamental architecture is:

```
DCS World (Game Process)
  └─ Lua VM runs Export.lua on every frame
       └─ BIOS.lua hooks into LuaExport* callbacks
            └─ Queries DCS Lua API (GetDevice, LoGet*)
            └─ Serializes state → binary stream
            └─ Sends over UDP multicast / TCP
                 └─ Your App receives and decodes the stream
                 └─ Your App sends text commands back → DCS acts on them
```

---

## The DCS World Lua Export Hook System

### How Export.lua Works

DCS World ships with a Lua VM that executes a file called `Export.lua` on every simulation frame. This file lives in the player's Saved Games folder:

```
%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua
%USERPROFILE%\Saved Games\DCS.openbeta\Scripts\Export.lua
```

DCS World calls four well-known global Lua functions at specific points in the simulation lifecycle. If these functions are defined, DCS calls them automatically:

| Function | When Called |
|---|---|
| `LuaExportStart()` | Once when a mission begins (or DCS starts with a mission loaded) |
| `LuaExportStop()` | Once when a mission ends or DCS exits |
| `LuaExportBeforeNextFrame()` | Once per frame, **before** DCS computes the next simulation tick |
| `LuaExportAfterNextFrame()` | Once per frame, **after** DCS computes the next simulation tick |

**This is the entire integration point.** DCS World does not provide sockets, shared memory, or any other IPC mechanism. All data access must happen through the Lua API within these callbacks.

### How DCS-BIOS Hooks In

`Export.lua` contains a single line:

```lua
dofile(lfs.writedir() .. [[Scripts\DCS-BIOS\BIOS.lua]])
```

`BIOS.lua` does the following:
1. Saves references to any previously-defined `LuaExport*` functions (to support chaining with other export scripts).
2. Registers its own implementations of `LuaExportStart`, `LuaExportStop`, `LuaExportBeforeNextFrame`, and `LuaExportAfterNextFrame`.
3. At the end of each of its handlers, calls the previously-saved versions of those functions so other scripts are not broken.

This chaining pattern means multiple export scripts can coexist.

---

## The DCS Lua API (What Data Is Available)

Inside the `LuaExport*` callbacks, a set of global functions are available that query simulation state. These are provided by DCS World itself and are not part of standard Lua.

### Primary Data Sources

#### `GetDevice(device_id)` → device object
Returns a Lua object representing a cockpit device (avionics unit, panel, etc.). The returned object has methods like:
- `:get_argument_value(argument_id)` — returns the current value (0.0–1.0 or other range) of a specific argument on that device.
- `:performClickableAction(command_id, value)` — sends a command to the device (used for input).

This is the **main mechanism** DCS-BIOS uses to read cockpit state. Each aircraft module (e.g., `F-16C_50.lua`) contains hardcoded device IDs and argument IDs for every switch, gauge, and indicator in that aircraft.

#### `LoGetAircraftDrawArgumentValue(argument_id)` → number
Returns the current value of a draw argument — these are the visual animation parameters of the aircraft 3D model. Useful for gauges and indicators that are represented as 3D model transforms (needle angles, etc.).

**Important limitation:** These values are **only updated when the cockpit viewport is rendered**. If the player is in external view or HUD-only mode without a cockpit viewport assigned, these values will freeze. DCS-BIOS documentation recommends assigning a 1×1 pixel cockpit viewport in `MonitorSetup.lua` to ensure these values are always updated.

#### `LoGetSelfData()` → table
Returns a table with general information about the player's own aircraft:
- `Name` (string): Aircraft type name
- `LatLongAlt`: Latitude, longitude, altitude
- `Heading`: Magnetic heading
- `Speed`: Indicated airspeed
- `UnitId`: Unique unit identifier

This is **not** subject to draw-argument limitations and works in any view.

#### Other `LoGet*` Functions
DCS-BIOS uses a wide range of these functions, as documented in its `.luacheckrc`:

| Function | Returns |
|---|---|
| `LoGetModelTime()` | Simulation time in seconds |
| `LoGetMissionStartTime()` | Mission start time |
| `LoGetIndicatedAirSpeed()` | IAS in m/s |
| `LoGetMagneticYaw()` | Magnetic heading in radians |
| `LoGetVectorVelocity()` | Velocity vector (x, y, z) |
| `LoGetAngularVelocity()` | Angular rates (pitch, roll, yaw) |
| `LoGetFMData()` | Full flight model data table |
| `LoGetNavigationInfo()` | Navigation/waypoint info |
| `LoGetRoute()` | Mission route data |
| `LoGetPayloadInfo()` | Weapons/stores info |
| `LoGetRadarAltimeter()` | Radar altimeter value |
| `LoGetControlPanel_HSI()` | HSI control panel state |
| `LoGetMCPState()` | Mission Computer Panel state |
| `LoGetTWSInfo()` | TWS radar info |
| `LoGetBasicAtmospherePressure()` | Barometric pressure |
| `LoGetWingInfo()` | Wing formation info |
| `LoGetPilotName()` | Player's pilot name |
| `LoGetVectorWindVelocity()` | Wind vector |
| `LoGetAngleOfSideSlip()` | Beta angle |
| `LoGetObjectById(id)` | Data for any unit by ID |
| `LoGetRadioBeaconsStatus()` | Radio beacon list |
| `LoIsOwnshipExportAllowed()` | Whether export is allowed |
| `LoIsSensorExportAllowed()` | Sensor export permission |
| `LoIsObjectExportAllowed()` | Object export permission |

#### `LoSetCommand(command_id, value)`
Sends a low-level command to the simulation. Used for input in some cases.

---

## DCS-BIOS Internal Architecture

### File Structure

```
Scripts/
  Export.lua                         ← Entry point (one-liner, calls BIOS.lua)
  DCS-BIOS/
    BIOS.lua                         ← Main init: loads modules, hooks exports
    BIOSConfig.lua                   ← User-editable config (ports, IPs, rate)
    lib/
      BIOSStateMachine.lua           ← Per-frame state management
      ConnectionManager.lua          ← Manages all active connections
      Protocol.lua                   ← Address space, serialization, JSON output
      io/
        UDPServer.lua                ← UDP multicast sender/receiver
        TCPServer.lua                ← TCP server for connections
      common/
        Log.lua                      ← Logging utility
      modules/
        Module.lua                   ← Base class for all aircraft modules
        aircraft_modules/
          A-10C.lua                  ← Per-aircraft control definitions
          F-16C_50.lua
          FA-18C_hornet.lua
          ... (one file per aircraft)
        common_modules/
          CommonData.lua             ← Generic data (altitude, speed, etc.)
          MetadataStart.lua          ← Frame start marker + aircraft name
          MetadataEnd.lua            ← Frame end marker
          NS430.lua                  ← NS430 GPS (shared across aircraft)
```

### Module Architecture

Each aircraft module is a Lua file that:
1. Declares which aircraft name(s) it applies to.
2. Defines every cockpit control with its device ID, argument ID, bitmask, and bit-shift.
3. Registers both an **export function** (how to read the value) and an **input handler** (how to send commands).

Three special modules are always active regardless of aircraft:
- **MetadataStart**: Emits the `_ACFT_NAME` string at the start of every frame. This lets clients know which aircraft is currently active.
- **MetadataEnd**: Emits a marker at the end of each frame.
- **CommonData**: Exports generic data (position, heading, speed, etc.) available for any aircraft.

### BIOSStateMachine

This is the core per-frame engine. On `LuaExportAfterNextFrame`:
1. Checks which aircraft is active by reading the aircraft name.
2. Activates the correct set of modules for that aircraft.
3. Calls each active module's export function to read current cockpit state.
4. Compares new values against the previously-sent values.
5. Serializes only the **changed** values into the binary protocol.
6. Writes the frame sync sequence (0x55 0x55 0x55 0x55) to mark the start of a new frame.
7. Sends all data through the ConnectionManager to all active connections.

On `LuaExportBeforeNextFrame`, the state machine calls `receive()` to process any incoming text commands from connected clients.

---

## The Export Protocol (Binary Stream)

### Address Space Model

The entire cockpit state is modeled as a flat **16-bit address space** — essentially a 65,536-byte virtual memory map. Each piece of cockpit data is assigned a fixed address within this space.

- **Integer values** are stored as 16-bit words (2 bytes each).
- **String values** occupy a contiguous range of bytes starting at a 16-bit-aligned address.
- Multiple small integer values (e.g., individual bits for indicator lights) may be packed into the same 16-bit word using bitmasks.

### Wire Format

Every message sent by DCS-BIOS is a sequence of **write access records**, each representing a range of address-space bytes that have changed. The format of a single write access record is:

```
[start_address: uint16 LE] [data_length: uint16 LE] [data: bytes...]
```

- `start_address`: The address in the 16-bit address space where this write begins. Always even.
- `data_length`: Number of data bytes that follow. Always even.
- `data`: The raw bytes to write at that address. 16-bit integers are little-endian.

Multiple write access records are concatenated together in a single UDP datagram or TCP stream. A client must process them sequentially.

**Example**: A 4-byte write at address 0x1000:
```
10 00   04 00   AB CD EF 01
^addr   ^len    ^data
```
This writes `0xCDAB` to address 0x1000 and `0x01EF` to address 0x1002.

### Frame Synchronization Sequence

At the beginning of every update cycle, DCS-BIOS emits a special 4-byte sequence:

```
55 55 55 55
```

This is **not** a valid write access (it would mean a 0x5555-byte write to address 0x5555, which is impossible in normal operation). Clients use this sequence to synchronize to frame boundaries.

DCS-BIOS guarantees this byte sequence cannot appear in the normal data stream. If a write access would produce this sequence, it is split into two separate writes to avoid it.

**Clients should buffer string updates and only apply them when the next sync sequence arrives**, to prevent reading inconsistent intermediate states.

### Reading Integer Values

Each integer output in the address space is described by three parameters (found in the JSON reference files):

- `address`: The 16-bit word address (byte offset in the address space).
- `mask`: A 16-bit bitmask selecting which bits belong to this value.
- `shift_by` (or `shift`): How many bits to right-shift after masking.

To decode:
```python
raw_word = read_uint16_le(address_space, address)
value = (raw_word & mask) >> shift_by
```

Example: A 2-position switch packed into bits 4–5 of address 0x2400:
- `address = 0x2400`
- `mask = 0x0030`  (bits 4 and 5)
- `shift_by = 4`

```python
raw = 0x0030
value = (0x0030 & 0x0030) >> 4  # = 3
```

### Reading String Values

String outputs are described by:
- `address`: Start address (16-bit aligned).
- `max_length`: Maximum length in bytes.

To decode:
```python
value = address_space[address : address + max_length].decode('utf-8').rstrip('\x00')
```

String updates may be **partial** — only the changed characters are transmitted. The client must maintain the full 65,536-byte address space buffer and apply writes into it, then read the full string from that buffer.

---

## Network Transport Layer

### UDP Multicast (Primary, Recommended)

DCS-BIOS sends the export stream via UDP to the **IPv4 local-scope multicast address**:

- **Address**: `239.255.50.10`
- **Port**: `5010`

This multicast group is in the RFC 2365 "Administratively Scoped IPv4 Multicast Space" — it does not leave the local network.

**Receiving (client-side requirements):**
1. Create a UDP socket.
2. Set `SO_REUSEADDR` (required — multiple programs must be able to listen simultaneously).
3. Bind to `0.0.0.0:5010` (or `239.255.50.10:5010` depending on OS).
4. Join the `239.255.50.10` multicast group on the loopback or LAN interface.

**Python example:**
```python
import socket
import struct

MCAST_GRP = '239.255.50.10'
MCAST_PORT = 5010

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
sock.bind(('', MCAST_PORT))
mreq = struct.pack("4sL", socket.inet_aton(MCAST_GRP), socket.INADDR_ANY)
sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, mreq)

while True:
    data, addr = sock.recvfrom(65536)
    # parse data...
```

### TCP (Alternative)

A TCP server listens on port `7778`. Connecting to it provides:
- The full export data stream (same binary format as UDP).
- The ability to send text commands back over the same connection.

**Warning**: Each TCP connection adds a small amount of blocking work inside the DCS Lua VM per frame. Use UDP for export data where possible, and TCP only when you need bidirectional communication from a single connection.

### Unicast UDP (Custom Configuration)

If multicast is not desirable, `BIOSConfig.lua` can be edited to send to a specific unicast address instead. This is configured in the `udp_config` table.

### BIOSConfig.lua Summary

```lua
tcp_config = {
  { address = "*", port = 7778 }       -- TCP server on all interfaces, port 7778
},
udp_config = {
  {
    send_address = "239.255.50.10",    -- Multicast group to send to
    send_port = 5010,                  -- Destination port
    receive_address = "*",             -- Interface to receive commands on
    receive_port = 7778,               -- Port to receive commands on (for UDP input)
  }
},
export_rate = 30,                      -- Target updates per second (range: 1–30)
```

---

## The Import Protocol (Sending Commands to DCS)

Commands are sent **back to DCS** to actuate cockpit controls. The import protocol is intentionally **plain text** (not binary) because:
1. Handling binary in Lua is cumbersome without extra libraries.
2. A human pilot won't flip 20 switches 30 times a second, so verbosity is acceptable.

### Command Format

```
<CONTROL_IDENTIFIER> <ARGUMENT>\n
```

- One command per line.
- The identifier and argument are separated by a single space.
- The line is terminated by a Unix newline `\n`.

### Examples

```
UFC_DEPR_RET_SW 1\n          # Press a button
UFC_DEPR_RET_SW 0\n          # Release the button
MASTER_ARM_SW 1\n             # Set Master Arm to ARMED
APU_START_BTN TOGGLE\n        # Toggle a switch
COMM1_CHANNEL_SELECT +3200\n  # Rotate encoder by a relative amount
```

Valid argument formats depend on the control type:
- `0` or `1` for binary switches
- A fixed numeric value for multi-position switches
- `TOGGLE` for toggleable switches
- A signed integer (e.g., `+1`, `-1`, `+3200`) for relative rotary inputs

### Sending via UDP

Commands can be sent via UDP to port `7778` on `127.0.0.1` (or the IP of the DCS machine). The DCS-BIOS Lua code reads these in `LuaExportBeforeNextFrame`.

### Sending via TCP

Send the plain-text command line over the same TCP connection you use to receive the export stream.

---

## The JSON Reference / Address Map

When DCS-BIOS initializes (during `LuaExportStart`), it writes JSON reference files to:
```
%USERPROFILE%\Saved Games\DCS\Scripts\DCS-BIOS\doc\json\
```

One JSON file is produced per aircraft module (e.g., `F-16C_50.json`, `FA-18C_hornet.json`, `CommonData.json`).

These files are the **address map** — they tell you what address, mask, and shift to use for every named control. Without these, you cannot decode the binary stream.

### JSON Structure

Each JSON file contains a dictionary of control identifiers. Each control has:
- `category`: Human-readable panel/category name.
- `control_type`: Type (e.g., `selector`, `led`, `display`, `metadata`).
- `inputs`: Array of input interface descriptors.
- `outputs`: Array of output descriptors:
  - `type`: `"integer"` or `"string"`
  - `address`: Address in the 16-bit space.
  - `mask`: Bitmask (integer outputs only).
  - `shift_by`: Bit shift (integer outputs only).
  - `max_value`: Maximum integer value.
  - `max_length`: Maximum string length (string outputs only).
  - `suffix`: Output name suffix (for controls with multiple outputs).

### Example JSON Entry

```json
"UFC_MASTER_CAUTION_RESET_SW": {
  "category": "Up Front Controller (UFC)",
  "control_type": "selector",
  "inputs": [
    { "interface": "set_state", "max_value": 1 }
  ],
  "outputs": [
    {
      "type": "integer",
      "address": 0x740A,
      "mask": 0x0001,
      "shift_by": 0,
      "max_value": 1,
      "suffix": ""
    }
  ]
}
```

### Building an Address Lookup Table

A client should load all JSON files and build a reverse lookup: `address → [list of (control, output)]`. When a write access arrives for address `0x740A`, you look up all outputs registered at or before that address, apply the mask/shift, and emit the decoded value.

**Important**: String updates can be partial. When a write covers the middle of a string's range, you must search backwards in the address lookup until you find the string's starting address.

---

## Frame Lifecycle and Timing

DCS-BIOS targets **30 export frames per second** (configurable via `export_rate` in `BIOSConfig.lua`, range 1–30). At low DCS framerates, the export rate may be lower.

### Complete Frame Sequence (from client perspective)

```
[sync: 55 55 55 55]          ← Start of frame N
[write: addr=0x0000 ...]     ← MetadataStart data (aircraft name, etc.)
[write: addr=XXXX  ...]      ← Changed cockpit values
[write: addr=XXXX  ...]
...
[write: addr=YYYY  ...]      ← MetadataEnd data
[sync: 55 55 55 55]          ← Start of frame N+1 (also = "end of frame N")
```

The sync sequence that starts frame N+1 is the signal that frame N is complete. Clients should:
1. On receiving sync: apply any buffered string updates, then emit/process all changed values from the frame just completed.
2. During a frame: accumulate write accesses into the address-space buffer.

### First Frame (Mission Start)

On mission start, DCS-BIOS sends the **complete** cockpit state — not just changes. This ensures any client that connects mid-mission can sync to full state after receiving one complete frame.

---

## Building a Direct DCS Connection Without DCS-BIOS

If DCS-BIOS is missing data you need, you can write your own `Export.lua` (or extend the existing one). Here is the minimum viable approach.

### Approach 1: Extend DCS-BIOS

Add a new module file in `Scripts/DCS-BIOS/lib/modules/aircraft_modules/YourAircraft.lua` and register it in `BIOS.lua`. This is the recommended approach and produces data in the standard DCS-BIOS binary stream that any existing client can consume.

### Approach 2: Write a Standalone Export.lua

Create your own `Export.lua` that hooks into the DCS callbacks directly and sends data however you like. If DCS-BIOS is also installed, use the chaining pattern to avoid conflicts.

**Skeleton:**

```lua
-- Save any previously registered handlers (e.g., from DCS-BIOS)
local PrevExport = {}
PrevExport.LuaExportStart = LuaExportStart
PrevExport.LuaExportStop = LuaExportStop
PrevExport.LuaExportBeforeNextFrame = LuaExportBeforeNextFrame
PrevExport.LuaExportAfterNextFrame = LuaExportAfterNextFrame

package.path = package.path .. ";.\\LuaSocket\\?.lua"
package.cpath = package.cpath .. ";.\\LuaSocket\\?.dll"
local socket = require("socket")

local udp = socket.udp()
udp:setpeername("127.0.0.1", 9876)  -- Your app's listening port

LuaExportStart = function()
    -- Called once at mission start
    if PrevExport.LuaExportStart then PrevExport.LuaExportStart() end
end

LuaExportStop = function()
    if PrevExport.LuaExportStop then PrevExport.LuaExportStop() end
end

LuaExportBeforeNextFrame = function()
    -- Receive incoming commands here if needed
    if PrevExport.LuaExportBeforeNextFrame then PrevExport.LuaExportBeforeNextFrame() end
end

LuaExportAfterNextFrame = function()
    -- Read cockpit state and send it
    local selfData = LoGetSelfData()
    if selfData then
        -- Example: read a specific cockpit argument
        local device = GetDevice(0)  -- Device 0 is usually the main avionics
        if device then
            local val = device:get_argument_value(123)  -- arg ID varies by aircraft
            udp:send(string.format("ARG123=%.4f\n", val))
        end
        
        -- Example: send generic flight data
        local alt = selfData.LatLongAlt.Alt
        udp:send(string.format("ALT=%.1f\n", alt))
    end
    
    if PrevExport.LuaExportAfterNextFrame then PrevExport.LuaExportAfterNextFrame() end
end
```

### Finding Device and Argument IDs for a Specific Aircraft

Device IDs and argument IDs are **not documented by Eagle Dynamics**. The community has reverse-engineered them. The best sources are:

1. **DCS-BIOS aircraft module files** (e.g., `FA-18C_hornet.lua`) — these contain every known device and argument ID for supported aircraft.
2. **The DCS Mods SDK** — some aircraft ship with `devices.lua` and `clickabledata.lua` files in the aircraft folder.
3. **The `clickabledata.lua` file** inside each aircraft module directory in the DCS installation (`<DCS Install>\Mods\aircraft\<AircraftName>\Cockpit\Scripts\clickabledata.lua`) — this maps click actions to device IDs and argument IDs.

---

## Building a DCS-BIOS Client

This is the recommended approach if DCS-BIOS is already installed and running. Your app connects to the existing data stream.

### Step 1: Load the Address Map

Load the JSON files from `Scripts\DCS-BIOS\doc\json\` (or bundle them with your app). Build:
1. A control lookup by name: `{ "UFC_COMM1_CHANNEL_SELECT": { address, mask, shift_by, ... } }`
2. A reverse address lookup: `{ 0x740A: [list of controls at or containing this address] }`

### Step 2: Maintain a 65,536-Byte Buffer

```python
address_space = bytearray(65536)
```

### Step 3: Connect via UDP Multicast

See the Python example in the Network Transport Layer section above.

### Step 4: Parse Incoming Messages

```python
import struct

def parse_message(data: bytes, address_space: bytearray, emit_queue: list):
    i = 0
    while i < len(data) - 3:
        address = struct.unpack_from('<H', data, i)[0]
        count   = struct.unpack_from('<H', data, i + 2)[0]
        i += 4

        # Sync sequence: start of a new frame
        if address == 0x5555 and count == 0x5555:
            process_emit_queue(emit_queue)  # Apply buffered string updates, emit events
            continue

        # Write the data into the address space buffer
        end = i + count
        address_space[address : address + count] = data[i:end]
        i += count

        # Look up what controls are affected and queue them
        j = 0
        while j < count:
            affected_addr = address + j
            for control in reverse_lookup.get(affected_addr, []):
                if control not in emit_queue:
                    emit_queue.append(control)
            j += 2
```

### Step 5: Decode Control Values

```python
def decode_integer(control_def, address_space):
    raw = struct.unpack_from('<H', address_space, control_def['address'])[0]
    return (raw & control_def['mask']) >> control_def['shift_by']

def decode_string(control_def, address_space):
    start = control_def['address']
    length = control_def['max_length']
    return address_space[start:start+length].decode('utf-8', errors='replace').rstrip('\x00')
```

### Step 6: Send Commands (Optional)

```python
import socket

send_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

def send_command(control_id: str, value):
    msg = f"{control_id} {value}\n".encode('utf-8')
    send_sock.sendto(msg, ('127.0.0.1', 7778))
```

---

## Key Gotchas and Edge Cases

### 1. The Sync Sequence `0x55 0x55 0x55 0x55` Doubles as Frame Start AND End
The sync at the beginning of frame N+1 is the signal that frame N is finished. There is no explicit "end of frame" marker — the next sync serves that purpose.

### 2. String Partial Updates
When only part of a string changes (e.g., one character in a radio frequency display), DCS-BIOS sends only the changed bytes. You must write these partial updates into your local address-space buffer and read the full string from the buffer. **Never try to assemble strings from individual write accesses directly.**

### 3. The `0x5555` Collision Avoidance
If a legitimate write access would produce the byte sequence `55 55 55 55` at any alignment, DCS-BIOS splits it into two writes. Your parser must handle write accesses of any length; do not assume a minimum size.

### 4. Draw Arguments Require a Rendered Cockpit Viewport
`LoGetAircraftDrawArgumentValue()` only updates when the cockpit is being rendered. If the player switches to external view without a dedicated cockpit viewport in `MonitorSetup.lua`, these values freeze. This is a DCS limitation, not a DCS-BIOS bug.

### 5. UDP Socket Must Use `SO_REUSEADDR`
Without `SO_REUSEADDR`, Windows will prevent a second program from binding to the multicast port. Any client library that opens port 5010 must set this option.

### 6. On Mission Start, Full State Is Sent
The first sync sequence of a mission is preceded by the full cockpit state dump. A client that connects mid-mission will receive only deltas until it has seen one complete frame. Plan for an initialization period.

### 7. `_ACFT_NAME` Tells You the Active Aircraft
The `MetadataStart` module exports a string at a fixed address with the identifier `_ACFT_NAME`. This will be an empty string when no aircraft is active (e.g., spectator mode in multiplayer). Use this to know which JSON address map is relevant.

### 8. TCP Adds Latency to DCS Frames
Each open TCP connection performs blocking socket work inside the DCS Lua VM during `LuaExportBeforeNextFrame`. For read-only clients, use UDP multicast. Only use TCP if you need a simple single-socket bidirectional channel.

### 9. Export Rate Accuracy
`BIOSConfig.lua` sets a target rate (default 30 Hz). The actual rate is bounded by DCS's framerate. At very low framerates (below the configured export rate), you will receive fewer updates per second than configured.

### 10. Aircraft Module JSON Files Must Match DCS-BIOS Version
Addresses are assigned dynamically by DCS-BIOS at startup and can change between versions. Always load the JSON files from the installed DCS-BIOS version rather than bundling them statically, or pin to a specific version.

---

## Quick Reference

| Item | Value |
|---|---|
| UDP export address | `239.255.50.10:5010` (multicast) |
| UDP command port | `127.0.0.1:7778` |
| TCP port (bidirectional) | `7778` |
| Sync sequence | `0x55 0x55 0x55 0x55` |
| Address space size | 65,536 bytes |
| Integer word size | 16 bits, little-endian |
| String alignment | 16-bit aligned start address |
| Target export rate | 30 Hz (configurable) |
| Wire format per record | `[addr: uint16 LE][len: uint16 LE][data: bytes]` |
| Command format | `CONTROL_ID VALUE\n` (plain text) |
| JSON address map location | `<SavedGames>\DCS\Scripts\DCS-BIOS\doc\json\` |
| Aircraft name control | `_ACFT_NAME` (MetadataStart module) |
