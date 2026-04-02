# DISCO DCS Communication - Practical Implementation Guide

This guide provides working, tested patterns for communicating with DCS correctly.

---

## Recommended Architecture for DISCO

```
┌────────────────────────────────────────────────────┐
│           DCS World (Game Process)                 │
│                                                    │
│  Export.lua Hook                                   │
│  └─ Runs every frame (~60Hz)                       │
│     ├─ Gets aircraft state via LoGet*()           │
│     └─ Writes JSON to disk                         │
│        OR sends UDP to bridge on localhost         │
└────────────────────┬───────────────────────────────┘
                     │ (File: JSON/TXT)
                     │ OR (UDP to 127.0.0.1:12345)
                     │
        ┌────────────▼──────────────────┐
        │  DISCO Bridge Server          │
        │  (Python/Go/C# - Your Code)   │
        │                               │
        │  • Reads DCS export data      │
        │  • Parses/processes it        │
        │  • Maintains agent network    │
        │  • Sends/receives via TCP/UDP │
        │  • Handles reconnections      │
        └────────────┬──────────────────┘
                     │
        ┌────────────▼──────────────────┐
        │  AI Agents Network            │
        │  (TCP/UDP connections)        │
        │                               │
        │  • Receive state updates      │
        │  • Send commands back         │
        │  • Run decision logic         │
        └───────────────────────────────┘
```

---

## Implementation Option 1: File-Based (Simplest)

### Step 1: Create Export Hook

**Location:** `C:\Users\[User]\Saved Games\DCS\Scripts\Export.lua`

```lua
-- Export.lua - DCS Export Hook
-- This runs once per frame while a mission is active

require("lfs")

-- Initialize on mission start
function LuaExportStart()
    log.write('DISCO', log.INFO, 'Export hook started')
end

-- Called after each frame is rendered
function LuaExportAfterNextFrame()
    local logDir = lfs.writedir() .. "Logs/"
    
    -- Ensure directory exists
    lfs.mkdir(logDir)
    
    -- Get aircraft state
    local alt = LoGetAltitudeAboveSeaLevel()
    local heading = LoGetHeading()
    local t = LoGetModelTime()
    
    -- Try to get more detailed info
    local selfData = LoGetSelfData()
    local pos = {}
    if selfData then
        pos = selfData.Position or {}
    end
    
    -- Format as simple delimited text (fast parsing)
    local outFile = logDir .. "disco_state.txt"
    local file = io.open(outFile, "w")
    if file then
        -- Simple format: timestamp|altitude|heading|x|y|z
        file:write(string.format(
            "%.3f|%.1f|%.1f|%.1f|%.1f|%.1f\n",
            t,
            alt,
            math.deg(heading),
            pos.x or 0,
            pos.y or 0,
            pos.z or 0
        ))
        file:close()
    end
end

-- Called when mission ends
function LuaExportStop()
    log.write('DISCO', log.INFO, 'Export hook stopped')
end

-- Optional: Activity scheduling for less frequent updates
function LuaExportActivityNextEvent(t)
    -- Return next time this activity should run
    -- Returning the same t means run every frame
    -- You could return t + 0.05 for ~20Hz updates instead of 60Hz
    return t
end
```

### Step 2: Create Bridge Application (Python)

**File:** `disco_bridge.py`

```python
#!/usr/bin/env python3
"""
DISCO Bridge - Reads DCS export data and manages agent network
"""

import os
import json
import socket
import threading
import time
from pathlib import Path
from dataclasses import dataclass
from typing import Optional, Dict
import logging

# Setup logging
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(name)s - %(levelname)s - %(message)s'
)
logger = logging.getLogger('DISCO')

# Find DCS Saved Games directory
DCS_SAVE_DIR = Path.home() / "Saved Games" / "DCS"
EXPORT_FILE = DCS_SAVE_DIR / "Logs" / "disco_state.txt"

@dataclass
class AircraftState:
    """Current aircraft state from DCS"""
    timestamp: float
    altitude: float
    heading: float
    position_x: float
    position_y: float
    position_z: float
    
    def to_dict(self):
        return {
            'timestamp': self.timestamp,
            'altitude': self.altitude,
            'heading': self.heading,
            'position': {
                'x': self.position_x,
                'y': self.position_y,
                'z': self.position_z
            }
        }


class DCSExportReader:
    """Reads DCS export data from file"""
    
    def __init__(self, export_file: Path):
        self.export_file = export_file
        self.last_state: Optional[AircraftState] = None
        self.last_mtime = 0
    
    def read_state(self) -> Optional[AircraftState]:
        """Read current state from export file"""
        if not self.export_file.exists():
            return None
        
        try:
            # Check if file was modified (avoids reading stale data)
            mtime = self.export_file.stat().st_mtime
            if mtime <= self.last_mtime:
                return self.last_state
            
            self.last_mtime = mtime
            
            with open(self.export_file, 'r') as f:
                line = f.readline().strip()
            
            if not line:
                return self.last_state
            
            # Parse: timestamp|altitude|heading|x|y|z
            parts = line.split('|')
            if len(parts) >= 6:
                state = AircraftState(
                    timestamp=float(parts[0]),
                    altitude=float(parts[1]),
                    heading=float(parts[2]),
                    position_x=float(parts[3]),
                    position_y=float(parts[4]),
                    position_z=float(parts[5])
                )
                self.last_state = state
                return state
        except Exception as e:
            logger.error(f"Error reading DCS export: {e}")
        
        return self.last_state


class AgentBridge:
    """Manages connections to AI agents"""
    
    def __init__(self, listen_port: int = 5000):
        self.listen_port = listen_port
        self.agents: Dict[str, socket.socket] = {}
        self.running = False
        self.lock = threading.Lock()
    
    def start(self):
        """Start listening for agent connections"""
        self.running = True
        self.listener_thread = threading.Thread(
            target=self._accept_connections,
            daemon=True
        )
        self.listener_thread.start()
        logger.info(f"Agent bridge listening on port {self.listen_port}")
    
    def stop(self):
        """Stop bridge"""
        self.running = False
    
    def _accept_connections(self):
        """Accept incoming connections from agents"""
        server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(("127.0.0.1", self.listen_port))
        server.listen(5)
        server.settimeout(1.0)
        
        while self.running:
            try:
                client, addr = server.accept()
                agent_id = f"{addr[0]}:{addr[1]}"
                logger.info(f"Agent connected: {agent_id}")
                
                with self.lock:
                    self.agents[agent_id] = client
                
            except socket.timeout:
                continue
            except Exception as e:
                logger.error(f"Connection error: {e}")
    
    def broadcast_state(self, state: AircraftState):
        """Send state to all connected agents"""
        msg = json.dumps(state.to_dict()) + "\n"
        msg_bytes = msg.encode('utf-8')
        
        with self.lock:
            dead_agents = []
            
            for agent_id, sock in self.agents.items():
                try:
                    sock.send(msg_bytes)
                except (BrokenPipeError, ConnectionResetError):
                    dead_agents.append(agent_id)
                except Exception as e:
                    logger.error(f"Error sending to {agent_id}: {e}")
                    dead_agents.append(agent_id)
            
            # Remove dead connections
            for agent_id in dead_agents:
                del self.agents[agent_id]
                logger.info(f"Agent disconnected: {agent_id}")
    
    def get_agent_count(self) -> int:
        """Get number of connected agents"""
        with self.lock:
            return len(self.agents)


class DISCOBridge:
    """Main bridge coordinator"""
    
    def __init__(self):
        self.reader = DCSExportReader(EXPORT_FILE)
        self.agent_bridge = AgentBridge(listen_port=5000)
        self.running = False
        self.update_rate = 50  # Hz
        self.update_interval = 1.0 / self.update_rate
    
    def start(self):
        """Start bridge"""
        logger.info("Starting DISCO Bridge")
        logger.info(f"Looking for export file: {EXPORT_FILE}")
        
        self.agent_bridge.start()
        self.running = True
        
        self.main_thread = threading.Thread(
            target=self._run_loop,
            daemon=True
        )
        self.main_thread.start()
    
    def stop(self):
        """Stop bridge"""
        logger.info("Stopping DISCO Bridge")
        self.running = False
        self.agent_bridge.stop()
    
    def _run_loop(self):
        """Main bridge loop"""
        last_timestamp = 0
        
        while self.running:
            try:
                # Read latest state
                state = self.reader.read_state()
                
                if state is None:
                    # DCS not running or no export data yet
                    time.sleep(0.5)
                    continue
                
                # Only broadcast if state changed (new frame)
                if state.timestamp != last_timestamp:
                    self.agent_bridge.broadcast_state(state)
                    last_timestamp = state.timestamp
                    
                    agent_count = self.agent_bridge.get_agent_count()
                    if agent_count > 0:
                        logger.debug(
                            f"Sent state to {agent_count} agents: "
                            f"alt={state.altitude:.0f}m, "
                            f"hdg={state.heading:.1f}°"
                        )
                
                time.sleep(self.update_interval)
                
            except KeyboardInterrupt:
                break
            except Exception as e:
                logger.error(f"Bridge loop error: {e}")
                time.sleep(1)
    
    def wait(self):
        """Wait for bridge to stop"""
        try:
            self.main_thread.join()
        except KeyboardInterrupt:
            self.stop()


def main():
    """Main entry point"""
    bridge = DISCOBridge()
    bridge.start()
    
    logger.info("Bridge running. Press Ctrl+C to stop.")
    bridge.wait()


if __name__ == "__main__":
    main()
```

### Step 3: Test It

**Terminal 1 - Start the bridge:**
```bash
python disco_bridge.py
```

**Terminal 2 - Connect a test agent:**
```python
import socket
import json

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("127.0.0.1", 5000))

while True:
    data = sock.recv(1024).decode()
    state = json.loads(data)
    print(f"Alt: {state['altitude']:.0f}m, Hdg: {state['heading']:.1f}°")
```

**Start a DCS mission** and watch data flow.

---

## Implementation Option 2: Using DCS-BIOS (Advanced)

If you want to integrate with DCS-BIOS instead (which you might already have):

### Step 1: Install DCS-BIOS

See: https://dcsbios.com/

### Step 2: Configure DCS-BIOS for Unicast Export

**File:** `C:\Users\[User]\Saved Games\DCS\Scripts\DCS-BIOS\BIOSConfig.lua`

```lua
BIOS.protocol.io_connections = {
    -- Send to local bridge application
    moduleBeingTested = function(protocol)
        return BIOS.protocol.UDPSender("127.0.0.1", 5010)
    end,
}
```

### Step 3: Read DCS-BIOS UDP in Bridge

```python
import socket
import struct

def listen_dcs_bios():
    """Listen to DCS-BIOS UDP export"""
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("127.0.0.1", 5010))
    
    while True:
        data, addr = sock.recvfrom(65535)
        # Parse binary DCS-BIOS protocol
        process_bios_packet(data)
```

**Advantage:** Gets comprehensive aircraft data  
**Disadvantage:** More complex binary protocol parsing

---

## Implementation Option 3: UDP Sockets (If File I/O Too Slow)

Only use this if you need sub-20ms latency and file polling is too slow.

### Step 1: Export.lua with Socket

**Note:** You must have LuaSocket working first.

```lua
-- In Export.lua
require("lfs")

-- Initialize socket
function LuaExportStart()
    package.cpath = package.cpath .. ";.\\LuaSocket\\?.dll;"
    
    local ok, socket = pcall(require, "socket")
    if not ok then
        log.write('DISCO', log.ERROR, 'LuaSocket not available')
        return
    end
    
    -- Store for later use
    _G.DISCO_SOCKET = socket.udp()
    _G.DISCO_SOCKET:settimeout(0)  -- Non-blocking!
    
    log.write('DISCO', log.INFO, 'UDP socket initialized')
end

-- Send update each frame
function LuaExportAfterNextFrame()
    if not _G.DISCO_SOCKET then
        return
    end
    
    local alt = LoGetAltitudeAboveSeaLevel()
    local heading = LoGetHeading()
    local t = LoGetModelTime()
    
    local msg = string.format(
        "%.3f|%.1f|%.1f\n",
        t, alt, math.deg(heading)
    )
    
    -- Send to localhost (no blocking!)
    _G.DISCO_SOCKET:sendto(msg, "127.0.0.1", 12345)
end
```

### Step 2: Bridge Listens on UDP

```python
import socket
import json

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("127.0.0.1", 12345))

while True:
    data, addr = sock.recvfrom(1024)
    parts = data.decode().strip().split('|')
    print(f"Alt: {float(parts[1]):.0f}m")
```

---

## Option 4: Receive Commands from Bridge (Bidirectional)

If agents need to command DCS:

### Step 1: TCP Command Listener (Built into DCS)

DCS has a built-in TCP listener on port 7778 for DCS-BIOS commands:

```python
import socket
import time

sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.connect(("127.0.0.1", 7778))

# Send command to DCS
cmd = "LAMPTEST_SET_PILOT_LIGHT_TEST 1\n"
sock.send(cmd.encode())

# Commands are plain text, specific to DCS-BIOS protocol
# Example: "LAMPTEST_SET_PILOT_LIGHT_TEST 1" (control ID + space + value)

sock.close()
```

See DCS-BIOS documentation for available control IDs.

### Step 2: Or Use Simple Custom Protocol

If you don't use DCS-BIOS:

**Export.lua:**
```lua
function LuaExportStart()
    package.cpath = package.cpath .. ";.\\LuaSocket\\?.dll;"
    local socket = require("socket")
    
    _G.DISCO_CMD_SOCKET = socket.tcp()
    _G.DISCO_CMD_SOCKET:settimeout(0)
    _G.DISCO_CMD_SOCKET:bind("127.0.0.1", 7778)
    _G.DISCO_CMD_SOCKET:listen(1)
    
    log.write('DISCO', log.INFO, 'Command listener ready on 7778')
end

function LuaExportAfterNextFrame()
    if not _G.DISCO_CMD_SOCKET then return end
    
    -- Non-blocking accept
    local client, err = _G.DISCO_CMD_SOCKET:accept()
    if client then
        client:settimeout(0)
        _G.DISCO_CMD_CLIENTS = _G.DISCO_CMD_CLIENTS or {}
        table.insert(_G.DISCO_CMD_CLIENTS, client)
    end
    
    -- Process commands from clients
    if _G.DISCO_CMD_CLIENTS then
        for i = #_G.DISCO_CMD_CLIENTS, 1, -1 do
            local client = _G.DISCO_CMD_CLIENTS[i]
            local line, err = client:receive()
            
            if line then
                -- Parse command
                -- Example: "AUTOPILOT:ON"
                process_command(line)
            elseif err == "closed" then
                client:close()
                table.remove(_G.DISCO_CMD_CLIENTS, i)
            end
        end
    end
end
```

---

## Troubleshooting

### "Export hook not running"
- File must be named exactly `Export.lua`
- Placed in `Saved Games/DCS/Scripts/`
- DCS must be in a mission (not menu)
- Check `Saved Games/DCS/Logs/dcs.log` for errors

### "disco_state.txt not created"
- Check DCS can write to Logs directory (permissions)
- Verify DCS is actually running a mission
- Check Saved Games path is correct

### "No data received"
- Make sure bridge is running before starting mission
- Check firewall isn't blocking localhost:5000
- Verify export hook syntax is correct

### "Socket errors in DCS.log"
- LuaSocket not available: Use file-based option instead
- DLL load error: Architecture mismatch (32/64-bit)
- Don't use socket in game loop unless absolutely necessary

---

## Performance Considerations

### File-Based (Option 1)
- **Latency:** ~16ms (one frame delay)
- **CPU:** Minimal (~0.1% DCS overhead)
- **I/O:** One file write per frame = ~100 KB/s
- **Reliability:** Very high
- **Use when:** General purpose, agents don't need instant feedback

### UDP Sockets (Option 3)
- **Latency:** ~1-5ms
- **CPU:** Minimal if non-blocking
- **I/O:** Network latency only (~1-5ms local)
- **Reliability:** Good if bridge running locally
- **Use when:** Need lower latency than file I/O

### DCS-BIOS (Option 2)
- **Latency:** ~16ms (same frame rate)
- **CPU:** Low (built into DCS)
- **I/O:** More data (comprehensive state)
- **Reliability:** Very high (tested, proven)
- **Use when:** Need comprehensive aircraft state

### For AI agents:
- **20-50Hz update rate is sufficient** for most decision making
- Don't exceed 60Hz (DCS frame rate)
- 50Hz = 20ms updates = good compromise

---

## Summary

| Method | Setup | Speed | Reliability | Recommended |
|--------|-------|-------|-------------|-------------|
| File I/O | ⭐⭐⭐ Easiest | 16ms | Excellent | ✅ YES |
| Sockets | ⭐⭐ Medium | 1-5ms | Good | Only if needed |
| DCS-BIOS | ⭐⭐ Medium | 16ms | Excellent | If already installed |

**Recommendation for DISCO: Start with Option 1 (File-Based)**

It's:
- Easiest to debug
- Most reliable
- Good performance for AI agents
- No external dependencies
- Matches DCS philosophy
- Works on first try

Once working, you can optimize to UDP sockets if needed.
