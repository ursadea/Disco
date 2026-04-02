# DCS Communication Pattern Analysis & Root Cause Investigation

## Executive Summary

You are repeating the same mistake because you're **trying to make DCS itself into a network server** when it should only be a **data provider**. DCS is a game engine, not a messaging system. Every successful project (DCS-BIOS, SRS, DCS Export Core, etc.) uses the same architecture: **hook into DCS's export mechanism and send data OUTBOUND to an external server that external programs connect to**.

---

## Part A: Why We Keep Making the Same Mistakes

### Mistake #1: Misunderstanding the DCS Architecture

**What we're doing wrong:**
- Trying to load LuaSocket inside the **Export.lua context** (running INSIDE DCS)
- Expecting to create network listeners INSIDE DCS
- Treating DCS as if it can host a network service

**Why this fails:**
- DCS's Lua environment is heavily sandboxed
- The DCS Lua VM runs with restricted privileges
- The LuaSocket DLL we're trying to load may have architecture mismatches (32-bit vs 64-bit)
- Attempting to receive() on a socket INSIDE the game loop blocks the entire simulation

### Mistake #2: Incorrect LuaSocket Path Resolution

**The error you got:**
```
socket module not available: error loading module 'socket' from file 
'C:\Program Files\Eagle Dynamics\DCS World\bin-mt\lua-socket.dll': 
The specified procedure could not be found.
```

**Why this happens:**
- You're looking for `lua-socket.dll` in `bin-mt/`
- DCS-BIOS, SRS, and others use `LuaSocket/?.dll` pattern in their `package.cpath`
- You must ADD to the path, not replace it: `package.cpath = package.cpath..";.\\LuaSocket\\?.dll"`
- The relative path `.\\LuaSocket\\` is resolved relative to the SCRIPTS DIRECTORY, not the DCS binary directory

### Mistake #3: Fundamental Architectural Confusion

**What we should understand:**
- **Export.lua runs in the game loop** - it should only prepare data
- **Sending happens from OUTSIDE DCS** via UDP/TCP to the export data
- **Receiving commands** happens via a separate TCP listener on port 7778 (or via UDP)
- DCS MUST NEVER act as a server accepting connections

---

## Part B: How Successful Projects Do It

### Architecture Pattern Used by DCS-BIOS, SRS, and Others

```
┌─────────────────────────────────────────┐
│         DCS (Game Engine)               │
│  ┌─────────────────────────────────┐   │
│  │ Export.lua (Hook Function)      │   │
│  │ - Runs once per frame           │   │
│  │ - Gets aircraft state           │   │
│  │ - Formats data to binary/JSON   │   │
│  │ - Sends UDP to localhost:5010   │   │
│  └─────────────────────────────────┘   │
│              ↓ UDP                      │
└─────────────────────────────────────────┘
                  ↓ multicast 239.255.50.10:5010
         ┌────────────────────────┐
         │  External Network      │
         │  Application or Server │
         │  (runs outside DCS)    │
         │  - Listens on port     │
         │  - Receives data       │
         │  - Processes it        │
         │  - Can send commands   │
         └────────────────────────┘
                  ↓ TCP/UDP
         ┌────────────────────────┐
         │  DCS (separate thread) │
         │  Listens on 7778 (TCP) │
         │  or 12801 (UDP)        │
         │  Accepts commands      │
         └────────────────────────┘
```

### Key Principles They All Follow:

1. **DCS ALWAYS sends data outbound**
   - Via UDP multicast (239.255.50.10:5010) - DCS-BIOS
   - Via UDP unicast (chosen port) - DCS-BIOS config, SRS, custom Export.lua
   - Via TCP (port 7778) - DCS-BIOS

2. **External applications listen/receive**
   - Not DCS listening
   - External server/app handles the network complexity

3. **LuaSocket is optional for SENDING**
   - Some projects (SRS, DCS-BIOS) use it to send from DCS
   - But they bundle their OWN compatible LuaSocket
   - They place it in `Scripts/LuaSocket/` directory in user's Saved Games
   - Path is: `package.cpath = package.cpath..";.\\LuaSocket\\?.dll"`

4. **Never use socket.receive() or socket.connect() inside DCS**
   - Creates blocking calls that freeze the simulation
   - DCS Lua is not meant for blocking network I/O

---

## Part C: Detailed Technical Analysis

### How DCS-BIOS Does It (The Gold Standard)

**Installation Structure:**
```
C:\Users\[User]\Saved Games\DCS\
├── Scripts/
│   ├── DCS-BIOS/
│   │   ├── BIOS.lua
│   │   ├── lib/
│   │   │   ├── ProtocolIO.lua  (socket handling)
│   │   │   └── ...
│   │   └── ...
│   └── LuaSocket/  ← THIS IS KEY
│       ├── socket.lua
│       ├── socket/
│       │   ├── core.dll
│       │   ├── http.lua
│       │   └── ...
│       └── lua-socket.dll
└── Hooks/
    └── DCS-BIOS.lua
```

**In BIOS.lua:**
```lua
-- ADD to paths, don't replace
package.path  = package.path..";.\\LuaSocket\\?.lua"
package.cpath = package.cpath..";.\\LuaSocket\\?.dll"

-- Now require will find it
socket = require("socket")
```

**Protocol.lua pattern:**
```lua
-- Create UDP socket for sending
local socket = require("socket")
local udp = socket.udp()

-- Set it to non-blocking so it never freezes DCS
udp:settimeout(0)

-- Send data every frame (from Export.lua hook)
function send_data()
    -- Get data from DCS
    local data = prepare_export_data()
    -- Send it out
    udp:sendto(data, "239.255.50.10", 5010)
end
```

### How SRS Does It

**Key difference:** SRS is a .NET application that includes its own LuaSocket binaries

```lua
-- In DCS-SimpleRadioStandalone.lua
package.path = package.path .. ";.\\LuaSocket\\?.lua;"
package.cpath = package.cpath .. ";.\\LuaSocket\\?.dll;"

local socket = require("socket")

-- Create non-blocking UDP socket
SR.UDPSendSocket = socket.udp()
SR.UDPSendSocket:settimeout(0)

-- Send JSON encoded updates every frame
function step()
    local update = prepare_radio_update()
    socket.try(SR.UDPSendSocket:sendto(
        SR.JSON:encode(update) .. " \n", 
        "127.0.0.1", 
        SR.RADIO_SEND_TO_PORT
    ))
end
```

**Critical insight:** SRS sends to `127.0.0.1` (localhost), not multicast. The SRS SERVER application (written in C#) runs separately and listens for these UDP packets.

### How DCS Export Core Does It

**Even simpler approach:**
```
DCS Export.lua sends:
  - UDP to localhost:12801 (for commands)
  - TCP to localhost:12800 (for data)

External application:
  - Listens on 12800 and 12801
  - Sends/receives via standard sockets
  - DCS never initiates connection
```

---

## Part D: Root Cause of Your Specific Error

### The Error Message Breakdown:

```
socket module not available: error loading module 'socket' from file 
'C:\Program Files\Eagle Dynamics\DCS World\bin-mt\lua-socket.dll': 
The specified procedure could not be found.
```

**What this means:**
1. You're looking in `bin-mt/` (binary directory) - WRONG
2. You're looking for `lua-socket.dll` with a specific name - WRONG
3. The DLL cannot load - could be:
   - Architecture mismatch (32-bit vs 64-bit)
   - Missing dependencies
   - Wrong LuaSocket version for Lua 5.1

**Why DCS-BIOS/SRS work:**
- They use relative paths to user's Saved Games directory
- They bundle compatible pre-compiled binaries
- They don't rely on DCS's built-in (possibly broken) Lua binaries

---

## Part E: What You Need to Do - The Proper Solution

### 1. **Decouple Your Architecture**

Create TWO separate components:

**Component A: DCS Export Hook (Lua)**
```lua
-- Inside DCS, in Export.lua or Hooks
function LuaExportAfterNextFrame()
    -- Just format data
    local aircraftState = {
        alt = LoGetAltitudeAboveSeaLevel(),
        heading = LoGetHeading(),
        position = LoGetSelfData(),
    }
    
    -- Write to a file OR send via socket to localhost
    -- NO complex networking here
    export_data_to_file(aircraftState)  -- Simple I/O only
end
```

**Component B: External Bridge Application (Your Language)**
```
┌──────────────────────────────────┐
│  Your Application (Python/Go/C#) │
├──────────────────────────────────┤
│ 1. Listen on localhost:12345     │
│ 2. Read DCS export file/data      │
│ 3. Process it                     │
│ 4. Send to external agents       │
└──────────────────────────────────┘
```

### 2. **Use File-Based IPC First (Simple)**

Not a "hack" - it's the DCS-standard approach:

**Export.lua:**
```lua
function LuaExportAfterNextFrame()
    local data = {
        time = LoGetModelTime(),
        alt = LoGetAltitudeAboveSeaLevel(),
    }
    
    -- Write to JSON file that external app reads
    local file = io.open(lfs.writedir() .. "Logs/disco_export.json", "w")
    if file then
        file:write(json.encode(data))
        file:close()
    end
end
```

**External Bridge:**
```python
# Your bridge app (polling)
import json
import os

while True:
    try:
        with open(dcs_save_path / "Logs" / "disco_export.json") as f:
            data = json.load(f)
            # Process and send to agents
    except:
        pass
    time.sleep(0.02)  # 50Hz update rate
```

### 3. **Use UDP Socket Next (More Elegant)**

**If you must use sockets within DCS:**
- Use LuaSocket from DCS-BIOS distribution
- Bundle it with your mod
- Place in Scripts/LuaSocket/ directory
- Use non-blocking sends only

**But STRONGLY prefer option 2** (file-based) because:
- No socket library dependency
- No blocking I/O in game loop
- Simpler debugging
- Works reliably

### 4. **The Right Way: Separate Bridge Server**

```
┌─────────────────────────────────────────────┐
│  DCS Running                                │
│  ├─ Export.lua writes data to JSON file     │
│  │  every frame                             │
│  └─ Listens on TCP 7778 for commands        │
│     (handled by DCS built-in, not your code)│
└──────────────────┬──────────────────────────┘
                   │
     ┌─────────────▼──────────────┐
     │  DCS Bridge Server         │
     │  (Your Application)        │
     │  - Polls DCS export file   │
     │  - Or reads DCS-BIOS UDP   │
     │  - Processes data          │
     │  - Maintains agent network │
     │  - Sends UDP to agents     │
     │  - Receives commands       │
     └─────────┬──────────────────┘
               │
     ┌─────────▼──────────────┐
     │  AI Agents Network     │
     │  (UDP/TCP)             │
     └────────────────────────┘
```

---

## Part F: Why You Keep Making This Mistake

### The Core Misunderstanding:

You're thinking:
> "I need to communicate with DCS, so I'll put the communication code IN DCS"

Successful projects think:
> "DCS is a game engine. I'll make it PRODUCE data, not HANDLE networking"

### Analogy:
- **Wrong:** Trying to make Unreal Engine handle your network protocol
- **Right:** Making Unreal Engine export game state, letting external code handle networking

### Why every previous advice failed:
1. Tried to load a socket library inside DCS
2. Expected DCS Lua to handle network I/O
3. Didn't realize DCS-BIOS/SRS don't actually use lua-socket.dll from DCS - they use their own

---

## Part G: Step-by-Step Implementation

### Phase 1: Minimal Working Example (File-Based)

1. **Create Export.lua hook:**
```lua
-- In DCS Saved Games/Scripts/Export.lua
function LuaExportStart()
    require("lfs")
end

function LuaExportAfterNextFrame()
    local outdir = lfs.writedir() .. "Logs/"
    local file = io.open(outdir .. "disco_state.txt", "w")
    if file then
        file:write(string.format(
            "%.2f,%.0f,%.2f\n",
            LoGetModelTime(),
            LoGetAltitudeAboveSeaLevel(),
            LoGetHeading()
        ))
        file:close()
    end
end
```

2. **Create external bridge (Python):**
```python
#!/usr/bin/env python3
import os
import json
import socket
import time
from pathlib import Path

DCS_SAVE_PATH = Path.home() / "Saved Games" / "DCS"
EXPORT_FILE = DCS_SAVE_PATH / "Logs" / "disco_state.txt"

def read_dcs_state():
    try:
        with open(EXPORT_FILE, 'r') as f:
            parts = f.read().strip().split(',')
            return {
                'time': float(parts[0]),
                'altitude': float(parts[1]),
                'heading': float(parts[2])
            }
    except:
        return None

def main():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    
    while True:
        state = read_dcs_state()
        if state:
            # Forward to agents or process locally
            print(f"DCS State: {state}")
            
            # Send to agents
            sock.sendto(
                json.dumps(state).encode(),
                ("127.0.0.1", 5000)
            )
        
        time.sleep(0.02)  # 50Hz

if __name__ == "__main__":
    main()
```

### Phase 2: Direct DCS-BIOS Integration

Use DCS-BIOS's UDP multicast export directly - don't rewrite networking:

```python
#!/usr/bin/env python3
import socket
import struct

# Listen to DCS-BIOS multicast
def listen_dcs_bios():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    
    # Join multicast group
    mreq = struct.pack("4sl", socket.inet_aton("239.255.50.10"), socket.INADDR_ANY)
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, mreq)
    sock.bind(("239.255.50.10", 5010))
    
    while True:
        data, addr = sock.recvfrom(65535)
        # Process DCS-BIOS binary protocol
        process_bios_data(data)
```

### Phase 3: Your Own Lua-Based Socket (If Necessary)

Only if you truly need bidirectional communication:

```lua
-- In DCS Hooks, your custom script
local socket = require("socket")

function init()
    SOCKET = socket.tcp()
    SOCKET:settimeout(0)  -- NON-BLOCKING
    SOCKET:connect("127.0.0.1", 5000)
end

function send_update()
    local msg = string.format("%.2f|%.0f\n",
        LoGetModelTime(),
        LoGetAltitudeAboveSeaLevel()
    )
    
    if SOCKET then
        SOCKET:send(msg)  -- No receive() - async only
    end
end
```

**Remember:** Require socket in a TRY-CATCH so DCS doesn't crash if it's unavailable.

---

## Summary & Principles

### The Core Principles:

1. **DCS is data SOURCE, not a network SERVER**
2. **Move complexity OUT of DCS**
3. **Use non-blocking I/O only**
4. **Bundle your own LuaSocket if needed, don't rely on DCS's**
5. **File I/O is perfectly valid for DCS export data**
6. **Separate concerns: game state vs. networking**

### What to NOT Do:

- ❌ Try to load socket library from DCS installation directory
- ❌ Use socket.receive() or socket.connect() inside game loop
- ❌ Make DCS act as a server
- ❌ Rely on DCS-provided Lua libraries being complete
- ❌ Assume paths resolve relative to game binary

### What TO Do:

- ✅ Export data from DCS (file, UDP, or include DCS-BIOS)
- ✅ Process data in external application
- ✅ Use external app for all network complexity
- ✅ If using sockets in DCS, use pre-tested libraries (DCS-BIOS patterns)
- ✅ Keep Export.lua as simple as possible
- ✅ Test with existing DCS-BIOS setup first

---

## Architecture Recommendation for DISCO

Based on all of this, here's what you should do:

### Option A: File-Based (Recommended - Simplest)

```
DCS Export.lua
    ↓ (writes JSON every frame)
disco_state.json file
    ↓ (your bridge polls every 20ms)
Your Bridge Application (Python/Go)
    ↓ (processes state)
Agent Network (UDP/TCP)
```

**Pros:** No dependencies, reliable, debuggable, matches DCS philosophy  
**Cons:** File I/O overhead (negligible at 50Hz)

### Option B: DCS-BIOS Multicast

Integrate with DCS-BIOS's UDP export, parse their protocol

**Pros:** Decoupled, extensible  
**Cons:** Requires DCS-BIOS or compatible format

### Option C: TCP/UDP from DCS (If needed for latency)

Only if you must. Use tested patterns from SRS or DCS-BIOS. Bundle LuaSocket.

**Pros:** Lower latency, more direct  
**Cons:** More complexity, dependencies, potential blocking issues

---

## Conclusion

You've been fighting DCS's design instead of working with it. The game engine is optimized for one thing: running a simulation. It's not optimized for networking. Every successful project has recognized this and moved networking outside DCS.

Your "repeated mistake" is architectural, not implementation. The fix is to change your entire approach from "make DCS talk to the network" to "make DCS produce data, and let an external application handle networking."

This is how DCS-BIOS works, how SRS works, how every telemetry project works. Now you know why.
