\# DCS-BIOS Communication Mechanism Report



\## Executive Summary



\*\*DCS-BIOS does NOT connect externally to DCS World.\*\* Instead, it runs \*\*as a Lua script INSIDE DCS World itself\*\*, using DCS's built-in export hook mechanism.



\---



\## The Core Mechanism: Export Hooks



\### 1. Script Placement

The DCS-BIOS script (`BIOS.lua`) is placed in the `Saved Games` folder where DCS automatically picks it up on startup:

```

C:\\Users\\conbe\\Saved Games\\Eagle Dynamics\\DCS.openflight\\Scripts\\DCS-BIOS\\BIOS.lua

```



\### 2. Export Hook Functions (Lines 129-183 of \[`BIOS.lua`](Scripts/DCS-BIOS/BIOS.lua:129))



DCS World provides \*\*four Lua export hooks\*\* that scripts can override:



| Function | When Called | Purpose in DCS-BIOS |

|----------|-------------|---------------------|

| `LuaExportStart` | Mission start | Initialize connections, load aircraft modules |

| `LuaExportStop` | Mission end | Shutdown cleanly |

| `LuaExportBeforeNextFrame` | Before each frame | Receive input commands from network |

| `LuaExportAfterNextFrame` | After each frame | Export cockpit data to network |



\### 3. Direct DCS API Access (Lines 109-123 of \[`Module.lua`](Scripts/DCS-BIOS/lib/modules/Module.lua:109))



The script uses \*\*DCS's internal Lua API\*\* directly - no network needed for core functionality:



```lua

\-- Reading cockpit data

local value = dev0:get\_argument\_value(arg\_number)  -- Read a parameter



\-- Writing to cockpit controls  

GetDevice(device\_id):SetCommand(command, value)    -- Set a control

GetDevice(device\_id):performClickableAction(cmd, delta)  -- Trigger action

```



\### 4. Network is Secondary (Lines 106-112 of \[`BIOS.lua`](Scripts/DCS-BIOS/BIOS.lua:106))



The TCP/UDP connections are \*\*only for external programs\*\* to interface with the data already being collected internally:



```lua

for \_, udp in ipairs(BIOSConfig.udp\_config) do

&#x20;   connection\_manager:addConnection(UDPServer:new(...))

end

for \_, tcp in ipairs(BIOSConfig.tcp\_config) do

&#x20;   connection\_manager:addConnection(TCPServer:new(...))

end

```



\---



\## Why Your Connection Failed



You were trying to connect \*\*externally\*\* to DCS World using UDP or named pipes. But those mechanisms don't exist natively in DCS - they're only created by scripts like DCS-BIOS that run \*\*inside\*\* the simulator.



\---



\## Solution for Disco



To achieve what you want, your Disco project needs to:



1\. \*\*Create a Lua script\*\* placed in `Saved Games\\Eagle Dynamics\\DCS.openflight\\Scripts\\`

2\. \*\*Hook into the export functions\*\* (`LuaExportStart`, etc.)

3\. \*\*Use DCS's internal API directly\*\*:

&#x20;  - `GetDevice(device\_id)` - Get device handle

&#x20;  - `device:get\_argument\_value(arg\_number)` - Read values

&#x20;  - `device:set\_argument\_value(arg\_number, value)` - Write values  

&#x20;  - `device:performClickableAction(command, delta)` - Trigger actions

&#x20;  - `LoSetCommand(iCommand)` - Execute low-level commands

4\. \*\*Optionally expose data via network\*\* if you want external Disco processes to communicate with it



\---



\## Available DCS API Functions



The \[`DCS\_API\_defs.lua`](Scripts/DCS-BIOS/lib/meta\_files/DCS\_API\_defs.lua:1) file documents the full API:



\### Device Control

\- `GetDevice(device\_id)` - Get device by ID

\- `device:get\_argument\_value(arg\_number)` - Read parameter value

\- `device:set\_argument\_value(arg\_number, value)` - Set parameter value

\- `device:SetCommand(command\_id, value)` - Execute command

\- `device:performClickableAction(command\_id, value)` - Trigger action



\### Flight Data (LoGet\* functions)

\- `LoGetSelfData()` - Aircraft name, heading, position

\- `LoGetAltitude()`, `LoGetTrueAirSpeed()`, `LoGetMachNumber()`

\- `LoGetEngineInfo()` - RPM, temperature, fuel

\- `LoGetRadarAltimeter()`, `LoGetAngleOfAttack()`

\- And many more...



\### Direct Command Execution

\- `LoSetCommand(iCommand)` - Execute keyboard iCommands directly



\---



\## Recommendation



\*\*Don't use DCS-BIOS for Disco.\*\* Instead:



1\. Create your own Lua script that hooks into the export functions

2\. Use DCS's native API directly (no abstraction layer)

3\. This gives you access to ALL cockpit parameters and controls, not just what DCS-BIOS exposes

4\. You can still add TCP/UDP servers if you need external communication



This approach is simpler, more direct, and gives you full access to the simulator's capabilities.

