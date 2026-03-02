# Disco Flight Assistant — DCS Interface Research
## All Available Mechanisms for Aircraft Control and Data Retrieval (Beyond DCS-BIOS)

**Version:** 1.0  
**Date:** March 2026  
**Prepared for:** Agentic AI coding assistant  
**Context:** This document was commissioned after DCS-BIOS failed to reliably export F-4E RWR indicator light states, and audio-based tone detection proved unreliable without channel isolation. The question is: what other access does DCS World provide, and which of those can give Disco the data and control it actually needs?

---

## Executive Summary

DCS World exposes **four distinct programming interfaces**, each operating in a different layer of the simulator and providing access to different classes of data. Understanding the layer model is the essential first step, because several hours of development effort can be saved by knowing upfront which interface can actually answer a given question.

The most important finding of this research: **DCS-BIOS is not the only way, and for some data it is not even the best way.** DCS-BIOS is itself built on top of a lower-level DCS cockpit API (`GetDevice` / `performClickableAction` / `get_argument_value`) that Disco can access directly. This lower-level API is **more reliable, more flexible, and not subject to DCS-BIOS's versioning and mapping problems.** For Disco's specific F-4E use case, writing a lean custom Export.lua plugin that speaks directly to this API is strongly recommended over continuing to depend on DCS-BIOS.

The second important finding: **`LoGetTWSInfo()` and related sensor export functions do NOT work for high-fidelity modules.** They return nil for the F-16, F/A-18C, and almost certainly the F-4E. They are legacy functions that only function for FC3 (Flaming Cliffs 3) aircraft. This is confirmed by multiple independent community reports from 2022 through 2023 with no resolution. Building any feature on these functions for the F-4E is not viable.

---

## Table of Contents

1. [The Four DCS Interface Layers](#1-the-four-dcs-interface-layers)
2. [Layer 1 — The Cockpit Scripting Environment (Export.lua)](#2-layer-1--the-cockpit-scripting-environment-exportlua)
3. [Layer 2 — The Cockpit Device API (GetDevice)](#3-layer-2--the-cockpit-device-api-getdevice)
4. [Layer 3 — The Mission Scripting Engine (SSE)](#4-layer-3--the-mission-scripting-engine-sse)
5. [Layer 4 — DCS-gRPC (Mission Scripting via gRPC)](#5-layer-4--dcs-grpc-mission-scripting-via-grpc)
6. [What DCS-BIOS Actually Is (and Its Fundamental Limitation)](#6-what-dcs-bios-actually-is-and-its-fundamental-limitation)
7. [Data Availability Matrix](#7-data-availability-matrix)
8. [Recommended Architecture for Disco](#8-recommended-architecture-for-disco)
9. [Implementation Plan: Custom Export.lua Plugin](#9-implementation-plan-custom-exportlua-plugin)
10. [Finding F-4E Argument Numbers](#10-finding-f-4e-argument-numbers)
11. [Limitations and Honest Caveats](#11-limitations-and-honest-caveats)

---

## 1. The Four DCS Interface Layers

DCS World is structured as a layered simulation engine. Each layer runs in a separate Lua environment with different permissions and access to different data:

```
┌─────────────────────────────────────────────────────┐
│  EXTERNAL PROCESS (Disco.exe)                       │
│  C++, connects via UDP/TCP/gRPC                     │
└────────────────┬───────────────────────────────────-┘
                 │
         ┌───────┴──────────────────────────────────────────┐
         │                                                   │
┌────────▼────────┐                               ┌─────────▼────────┐
│   EXPORT.LUA    │                               │   DCS-gRPC       │
│   LAYER         │                               │   LAYER          │
│                 │                               │                  │
│ Cockpit         │                               │ Mission          │
│ scripting env   │                               │ scripting env    │
│                 │                               │                  │
│ Has access to:  │                               │ Has access to:   │
│ - Lo*() funcs   │                               │ - World objects  │
│ - GetDevice()   │                               │ - Units, groups  │
│ - Cockpit args  │                               │ - Events stream  │
│ - Ownship data  │                               │ - Triggers       │
│                 │                               │ - NOT cockpit    │
└─────────────────┘                               └──────────────────┘
         │
┌────────▼─────────────────────────────────┐
│  DCS SIMULATION CORE (DCS.exe)           │
│  C++ simulation engine                   │
│  Aircraft flight model, physics,         │
│  radar, RWR simulation — all here        │
└──────────────────────────────────────────┘
```

**Critical architectural fact:** The Export.lua cockpit scripting environment runs inside DCS.exe and has direct access to the internal state of the simulated cockpit. The mission scripting engine and DCS-gRPC run in a separate environment that can see the world (units, positions, events) but cannot directly touch the player's cockpit controls or read their sensor displays.

This division explains why DCS-gRPC is powerful for mission-level manipulation but useless for reading the player's RWR, and why Export.lua/GetDevice is the correct layer for cockpit control and monitoring.

---

## 2. Layer 1 — The Cockpit Scripting Environment (Export.lua)

### 2.1 Overview

Located at: `%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua`

This is the primary interface for reading ownship flight data. DCS calls specific functions in this file at defined points in the simulation loop:

- `LuaExportStart()` — once before mission start
- `LuaExportBeforeNextFrame()` — before every simulation frame
- `LuaExportAfterNextFrame()` — after every simulation frame
- `LuaExportStop()` — once after mission end
- `LuaExportActivityNextEvent(t)` — on a user-defined timer schedule

Data is sent out to external applications via LuaSocket (included with DCS) over UDP or TCP.

**Multiple scripts can chain-load each other.** DCS-BIOS, Simple Radio Standalone, Tacview, and Helios all use the same Export.lua mechanism and chain-load each other to coexist. Disco's custom plugin can do the same.

### 2.2 Lo* Functions That WORK for High-Fidelity Modules

These functions are part of the cockpit scripting environment's standard export API. They work reliably for all aircraft including the F-4E:

| Function | Returns | Notes |
|---|---|---|
| `LoGetIndicatedAirSpeed()` | IAS in m/s | Reliable, multiply by 1.944 for knots |
| `LoGetTrueAirSpeed()` | TAS in m/s | Reliable |
| `LoGetMachNumber()` | Mach number | Reliable |
| `LoGetAltitudeAboveSeaLevel()` | Barometric altitude, meters | Reliable |
| `LoGetAltitudeAboveGroundLevel()` | Radar altitude, meters | Reliable |
| `LoGetVerticalVelocity()` | Vertical speed, m/s | Reliable |
| `LoGetADIPitchBankYaw()` | Three values in radians | Reliable |
| `LoGetMagneticYaw()` | Heading in radians | Reliable |
| `LoGetAccelerationUnits()` | Table `{x, y, z}` in G | Reliable |
| `LoGetSlipBallPosition()` | -1.0 to 1.0 | Reliable |
| `LoGetAngleOfAttack()` | AoA in radians | Reliable |
| `LoGetEngineInfo()` | Table: RPM, temp, fuel flow, fuel qty | Reliable |
| `LoGetPayloadInfo()` | Weapon stations table | Reliable |
| `LoGetRoute()` | Waypoint table | Reliable |
| `LoGetNavigationInfo()` | Nav mode, ACS state | Reliable |
| `LoGetPilotName()` | String | Reliable |
| `LoGetModelTime()` | Simulation time in seconds | Reliable |
| `LoGetSelfData()` | Position, velocity, orientation table | Reliable |
| `LoGetWorldObjects()` | ALL objects in world (position, type) | SP only — see note |

**LoGetWorldObjects() note:** In single-player, when `LoIsObjectExportAllowed()` returns true, this returns every object (aircraft, vehicles, ships) in the mission with their name, type, coalition, position, and heading. This is how Tacview gets its data. Disco can use this for world situational awareness independent of cockpit sensors.

### 2.3 Lo* Sensor Functions That DO NOT Work for HF Modules

This is one of the most important findings of this research. The following functions are documented as "sensor export" but return `nil` for all high-fidelity modules (confirmed broken for F-16C, F/A-18C, and by strong implication for F-4E):

| Function | Intended Purpose | Status for HF Modules |
|---|---|---|
| `LoGetTWSInfo()` | RWR emitter list with type, azimuth, signal | **Returns nil** |
| `LoGetTargetInformation()` | Radar lock target data | **Returns nil** |
| `LoGetLockedTargetInformation()` | Locked STT target | **Returns nil** |
| `LoGetSightingSystemInfo()` | Radar scan zone, TDC, mode | **Returns nil** |
| `LoGetF15_TWS_Contacts()` | TWS track contacts | **Returns empty table** |
| `LoGetWingTargets()` | Wingman targets | **Returns nil** |

Community reports from February 2022 through August 2023 (F-16C, F/A-18C) confirm `LoGetTWSInfo()` returns nil with emitters clearly visible on the RWR display and `LoIsSensorExportAllowed()` returning true. These functions appear to be legacy interfaces that only function for FC3 (Flaming Cliffs 3) aircraft with simplified sensor models. There is no indication from Eagle Dynamics that this will be fixed.

**These functions must not be used as the basis for any Disco feature.**

### 2.4 Lo* Control Functions (Limited Use)

```lua
LoSetCommand(commandNumber, value)  -- Send a command to the aircraft
```

`LoSetCommand()` sends commands from a fixed numeric table of high-level aircraft commands (e.g., command 64 = increase thrust, command 285 = change radar mode). This has two critical limitations:

1. The command list covers only abstracted game-level actions, not specific panel switches
2. For high-fidelity modules with clickable cockpits, most panel-level control requires `GetDevice()/performClickableAction()` instead

The LoSetCommand list does include some useful commands for Disco mode operation (rudder, throttle, gear, flaps, weapons release). The full command table is documented in the Hoggit DCS Export Script wiki page.

---

## 3. Layer 2 — The Cockpit Device API (GetDevice)

### 3.1 Overview — This Is the Most Important Interface for Disco

The `GetDevice()` / `get_argument_value()` / `performClickableAction()` API is the **direct internal interface to the simulated cockpit**. This is the same API that DCS-BIOS uses internally. It is not a third-party invention — it is how the clickable cockpit system works at the DCS engine level.

Available from: the `LuaExportBeforeNextFrame()` or `LuaExportAfterNextFrame()` callback in Export.lua (and also from the Witchcraft/Lua Console for development testing).

**This API can:**
- Read the current position/state of every single switch, button, dial, and lever in the cockpit
- Read the current state of every indicator light and display readout
- Set the position of any switch or button (i.e., click cockpit controls programmatically)
- Monitor for changes in any cockpit argument value

### 3.2 The GetDevice API

```lua
-- Get a cockpit device object by device ID
local dev = GetDevice(device_id)   -- device_id from the module's devices.lua

-- READ the current value of a cockpit argument (0.0 to 1.0 for most)
local value = dev:get_argument_value(argument_id)
-- argument_id from the module's clickabledata.lua or Arguments table

-- WRITE / CLICK a cockpit control
dev:performClickableAction(command_id, value)
-- command_id from clickabledata.lua

-- Alternative direct set (bypasses clickable validation in some cases)
dev:set_argument_value(argument_id, value)

-- Radio frequencies
local freq = dev:get_frequency()
dev:set_frequency(frequency_hz)
```

**Device ID 0 is special:** `GetDevice(0)` returns the main panel device, which contains the argument values for most cockpit visual indicators (lights, gauges, needle positions). Most cockpit state reads use device 0.

### 3.3 What Argument Values Look Like

Every movable or illuminated element in the cockpit has an argument number. The value ranges:
- Binary switches: 0.0 (off/down) or 1.0 (on/up)
- 3-position switches: -1.0, 0.0, 1.0
- Rotary knobs: 0.0 to 1.0 (proportion of full rotation)
- Indicator lights: 0.0 (off) or 1.0 (lit)
- Analog gauges: 0.0 to 1.0 (proportion of full deflection)

For the F-4E RWR specifically: the MISSILE LAUNCH light, ACTIVITY light, and HANDOFF light each correspond to a specific argument number. When DCS-BIOS reports that address 0x2D0C never changes, it means DCS-BIOS's mapping of those argument values to that address may be incorrect — but the underlying argument values in `GetDevice(0)` may still be changing correctly. The custom plugin approach bypasses this mapping entirely.

### 3.4 Finding F-4E Device IDs and Argument Numbers

The complete table of device IDs and argument numbers for the F-4E is defined in plain-text Lua files inside the DCS installation. These files are human-readable and can be inspected with any text editor:

```
DCS World install directory (typically C:\Program Files\Eagle Dynamics\DCS World\):
  Mods\aircraft\F-4E\Cockpit\Scripts\
    devices.lua          -- Maps device names to numeric IDs
    clickabledata.lua    -- Maps every clickable element to command + device + argument
    
  Mods\aircraft\F-4E\Cockpit\Scripts\Systems\
    (individual system files for detailed argument definitions)
```

The `clickabledata.lua` file lists every button, switch, and dial with its:
- `cockpit_device_id` — which device it belongs to
- `down` / `up` command IDs (the `performClickableAction` command number)
- `arg` — the argument number (for `get_argument_value`)
- `value_down` / `value_up` — what values to send

**For the RWR indicator lights specifically:** Search `clickabledata.lua` for `RWR`, `MISSILE`, `ACTIVITY`, or `HANDOFF`. The indicator lights may be in a separate arguments table or in a `mainpanel_init.lua` file rather than clickabledata, since lights are outputs rather than inputs.

See Section 10 for a step-by-step process to discover the correct argument numbers using the Witchcraft Lua Console.

### 3.5 The DCS Witchcraft Lua Console (Development Tool)

DCS includes an in-game Lua console (also available as the standalone "Witchcraft" tool) that allows executing arbitrary Lua code inside the running cockpit scripting environment. This is indispensable for discovering argument numbers at runtime:

```lua
-- In the Witchcraft console while in the F-4E cockpit:

-- Poll argument 0 through 999 and print values that are non-zero:
for i = 0, 999 do
    local v = GetDevice(0):get_argument_value(i)
    if v ~= 0 then
        print("arg " .. i .. " = " .. v)
    end
end

-- Then trigger a missile launch event and re-poll to find which arguments changed
-- This reveals exactly which argument corresponds to each RWR indicator light
```

This technique — snapshot all non-zero arguments, trigger an event, snapshot again, diff the results — is the definitive way to find the correct argument numbers for any cockpit element.

### 3.6 Stability and Reliability Concerns

One forum report from December 2025 documents DCS crashing when `get_argument_value()` is called from `Export.lua` for certain modules. This appears to be a timing or initialization issue — the call may need to be guarded:

```lua
-- Safe pattern for Export.lua polling:
function LuaExportAfterNextFrame()
    local dev = GetDevice(0)
    if dev ~= nil and type(dev) == "userdata" then
        local launch_light = dev:get_argument_value(LAUNCH_LIGHT_ARG)
        -- use value
    end
end
```

DCS-BIOS uses this exact approach and has solved the initialization timing issue. The Disco custom plugin should use similar defensive initialization logic.

---

## 4. Layer 3 — The Mission Scripting Engine (SSE)

### 4.1 Overview

Separate from Export.lua, DCS also runs a **Mission Scripting Environment** (SSE) that mission designers use to script AI behavior, triggers, and events. This environment runs in a separate Lua VM from the cockpit scripting environment.

The SSE provides:

| Data | Function |
|---|---|
| All unit positions | `Unit.getPosition()`, `Unit.getVelocity()` |
| Unit type/name/coalition | `Unit.getTypeName()`, `Unit.getCoalition()` |
| Unit fuel level | `Unit.getFuel()` |
| Unit sensor status | `Unit.hasSensors(SensorType.RWR)` |
| Detection queries | `Controller.isTargetDetected(target, detectionMethod)` |
| World events | `world.addEventHandler()` — birth, death, weapon, hit events |
| Group control | `Group.getController()`, waypoint commands |

**Critical limitation for Disco:** The SSE runs at the **mission level** and can query AI unit sensors and detection, but it **cannot access the player's cockpit state** or ownship sensor displays. `Controller.isTargetDetected()` works for AI units but not for the player aircraft's sensor systems.

### 4.2 What the SSE Can Give Disco (Indirectly)

While Disco cannot query "what is the F-4E's RWR showing," it CAN query "what threats are near the F-4E's position" using the SSE:

```lua
-- Get the player's aircraft object
local player = Unit.getByName("Disco's Phantom")  -- unit name from mission editor

-- Get all enemy units within 100km using LoGetWorldObjects approach
-- or enumerate groups and check their distance from the player

-- Check if a specific unit is detected by any means:
local detected, visible, lastTime, type, dist = playerController:isTargetDetected(enemyUnit)
```

This provides **mission-truth situational awareness** — what is actually near the aircraft according to the simulation, not what the aircraft's sensor display is showing. It bypasses the RWR entirely to give Disco ground truth. Combined with a database of threat types, Disco could provide threat callouts based on actual proximity and threat type even without functional RWR export.

---

## 5. Layer 4 — DCS-gRPC (Mission Scripting via gRPC)

### 5.1 Overview

DCS-gRPC is an open-source project (MIT/AGPL licensed, actively maintained) that runs a gRPC server inside DCS and exposes the mission scripting environment to external clients over TCP port 50051 using Protocol Buffers.

**Installation:** Extract the release zip to `Saved Games\DCS\`, add one line to `MissionScripting.lua` (or set `autostart = true` in a config file). Works alongside DCS-BIOS and SRS without conflict.

**Client languages:** Any language that supports gRPC — C++, C#, Python, Rust, Go, JavaScript, etc. For Disco (C++/wxWidgets), use the grpc C++ library with the provided .proto files.

### 5.2 What DCS-gRPC Provides

**World Object Streaming (very useful for Disco):**
```
Unit fields per streamed object:
  - id, name, callsign
  - type (e.g., "SA-6 Straight Flush", "F-14B", "MiG-29")
  - coalition (blue, red, neutral)
  - position (lat/lon/alt)
  - velocity (m/s, direction)
  - heading
  - player name (if human player)
  - group membership
```

**Mission Event Streaming:**
Events pushed in real-time include: unit birth/death, weapon fired/hit, player slot change, base captured, mission end, SRS connect/disconnect.

**World Queries:**
- Get all units by coalition
- Get unit by ID or name
- Check unit health/existence
- Get coalition airbase info

**Unit and Group Control:**
- Activate late-activation groups
- Set unit waypoints/tasks (AI units only)
- Destroy groups/units

**TTS Integration (useful for Disco directly):**
DCS-gRPC includes built-in TTS that can transmit to SRS (Simple Radio Standalone). Disco already has its own TTS but gRPC could provide an alternative SRS-integrated voice path.

**Eval (Lua passthrough — powerful but careful):**
With `evalEnabled = true`, gRPC exposes a method to execute arbitrary Lua code inside the DCS scripting environment and return results. This can bridge to cockpit data if needed.

### 5.3 What DCS-gRPC Cannot Provide

- Direct cockpit control of the player aircraft
- Player aircraft ownship sensor data (RWR state, radar contacts from player's perspective)
- Cockpit argument values (this is in the cockpit scripting environment, not SSE)

### 5.4 DCS-gRPC for Disco — The Right Use Cases

DCS-gRPC is the right interface for:
- Streaming all world objects to know what threats are in the area by type and position (replaces broken Lo* sensor functions)
- Receiving death/launch events for situational awareness
- Potentially replacing LoGetWorldObjects() with a structured, push-based stream rather than Export.lua polling

It is NOT the right interface for: cockpit switch control, indicator light reading, or anything that touches the player's cockpit directly.

---

## 6. What DCS-BIOS Actually Is (and Its Fundamental Limitation)

### 6.1 DCS-BIOS Under the Hood

Understanding DCS-BIOS's internal architecture is crucial to understanding both why it sometimes fails and how to replace it.

DCS-BIOS is a sophisticated **Export.lua plugin** that uses the `GetDevice()` / `get_argument_value()` / `performClickableAction()` API. Its operation is:

1. For each aircraft module, a Lua file maps human-readable control IDs (like `PLT_RWR_MISSILE_LAUNCH_LIGHT`) to specific `(device_id, argument_number)` pairs
2. On every frame, DCS-BIOS reads all registered argument values using `dev:get_argument_value(argNum)`
3. Changes are encoded into the binary DCS-BIOS protocol and broadcast via UDP
4. External tools (Disco, Helios, etc.) receive the UDP stream and decode changes

DCS-BIOS is not doing anything magical. It is a well-engineered library that automates the lookup and export of cockpit arguments.

### 6.2 Why the F-4E RWR Export Failed

The failure report shows that address 0x2D0C never changed during missile launches. The DCS-BIOS address `0x2D0C` corresponds to specific argument values in the F-4E cockpit. There are three likely explanations:

**Explanation A (Most Likely): DCS-BIOS has the wrong argument number mapped**  
The F-4E module's RWR indicator lights may use different argument numbers than DCS-BIOS expects. If the `PLT_RWR_MISSILE_LAUNCH_LIGHT` entry in the DCS-BIOS F-4E module maps to the wrong argument, the data at that address would never change even during launches.

**Explanation B: The indicator light uses a non-standard mechanism**  
Some Heatblur systems use custom Lua callbacks rather than standard argument values. In this case, the standard `get_argument_value()` call may not capture the state correctly and a different polling strategy is needed.

**Explanation C: The argument value changes on a system not polled by DCS-BIOS**  
The light state may be driven by an argument on a device other than device 0, and DCS-BIOS's F-4E module may not poll that device.

**All three explanations point to the same solution:** bypass DCS-BIOS's mapping and discover the correct argument directly using the Witchcraft console method described in Section 10. Once the correct argument number is found, it will not drift across DCS updates (module argument numbers are generally stable) and Disco's custom plugin can poll it directly.

### 6.3 DCS-BIOS Coexistence

If Disco implements a custom Export.lua plugin, it should chain-load DCS-BIOS rather than replace it, in case the user is running other DCS-BIOS dependent tools. The chain-loading pattern (already used by SRS, Tacview, etc.) is:

```lua
-- At the top of the custom Disco plugin, chain-load DCS-BIOS if present:
local dcsBiosBooted = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\DCS-BIOS\\BIOS.lua")
end)

-- Then chain-load any other plugins:
local discoPlugin = pcall(function()
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
```

This pattern ensures all Export.lua plugins can run simultaneously.

---

## 7. Data Availability Matrix

This matrix summarizes what data is available from each interface layer for Disco's F-4E use cases. Green = reliable and recommended. Yellow = works but with caveats. Red = does not work.

### 7.1 Own Aircraft Flight Data

| Data | Export.lua Lo* | GetDevice | DCS-gRPC | DCS-BIOS |
|---|---|---|---|---|
| Indicated airspeed | ✅ | ✅ (gauge arg) | ❌ | ✅ |
| True airspeed | ✅ | ✅ | ❌ | ✅ |
| Mach number | ✅ | ✅ | ❌ | ✅ |
| Barometric altitude | ✅ | ✅ (gauge arg) | ❌ | ✅ |
| Radar altitude | ✅ | ✅ | ❌ | ✅ |
| Vertical speed | ✅ | ✅ | ❌ | ✅ |
| G-force | ✅ | ✅ | ❌ | ✅ |
| Pitch / Bank / Heading | ✅ | ✅ | ❌ | ✅ |
| AoA | ✅ | ✅ | ❌ | ✅ |
| Engine RPM / temp | ✅ | ✅ | ❌ | ✅ |
| Fuel quantity | ✅ | ✅ | ❌ | ✅ |
| Weapon stations | ✅ | ✅ | ❌ | ✅ |
| Gear / flaps position | ❌ Lo* | ✅ (args) | ❌ | ✅ |

**Recommendation:** Export.lua Lo* functions cover all flight data reliably. DCS-BIOS and a custom plugin are both viable; the Lo* approach is simpler for pure data read.

### 7.2 RWR / Threat Awareness Data

| Data | Export.lua Lo* | GetDevice | DCS-gRPC | DCS-BIOS |
|---|---|---|---|---|
| RWR indicator lights (LAUNCH, ACTIVITY, HANDOFF) | ❌ LoGetTWSInfo nil | ✅ if correct arg found | ❌ | ⚠️ Broken for F-4E |
| Threat type / identification | ❌ nil | ❌ (lights only) | ❌ cockpit | ❌ |
| Threat azimuth / bearing | ❌ nil | ❌ | ❌ cockpit | ❌ |
| Threat count | ❌ nil | ❌ | ❌ cockpit | ❌ |
| Nearby threats by world type | ✅ LoGetWorldObjects | N/A | ✅ Unit stream | N/A |
| Threat proximity / distance | ✅ math + positions | N/A | ✅ + math | N/A |

**Key insight:** For the RWR indicator lights, the GetDevice approach is the only viable one, but it requires discovering the correct argument numbers first. For threat identification (what type of threat it is), neither the cockpit scripting layer nor DCS-gRPC can give this directly from the aircraft's RWR perspective — but LoGetWorldObjects/DCS-gRPC can identify threats by their unit type name from world data.

### 7.3 Cockpit Control (Sending Commands to the Aircraft)

| Cockpit Control | Export.lua Lo* | GetDevice | DCS-gRPC | DCS-BIOS |
|---|---|---|---|---|
| Throttle / rudder (abstract) | ✅ LoSetCommand | N/A | ❌ cockpit | ❌ |
| Any specific panel switch | ❌ not available | ✅ performClickableAction | ❌ cockpit | ✅ |
| RWR buttons (HANDOFF, POWER, etc.) | ❌ | ✅ | ❌ | ✅ |
| Weapon release / master arm | ✅ LoSetCommand | ✅ | ❌ | ✅ |
| Radio frequency / volume | ❌ | ✅ set_frequency | ❌ | ✅ |
| ICS intercom | ❌ | ✅ (if arg exists) | ❌ | ✅ |

**Recommendation:** For cockpit panel control, `GetDevice().performClickableAction()` is the most reliable direct path. DCS-BIOS is a clean abstraction on top of this. Disco's direct plugin approach avoids DCS-BIOS's versioning issues while providing the same capability.

### 7.4 Situational Awareness (Beyond Own Aircraft)

| Data | Export.lua Lo* | DCS-gRPC | Notes |
|---|---|---|---|
| All airborne objects (type, position) | ✅ LoGetWorldObjects | ✅ Unit stream | SP only for Lo* |
| All ground objects | ✅ | ✅ | SP only for Lo* |
| Friendly aircraft positions | ✅ | ✅ | |
| Enemy threat positions | ✅ | ✅ | |
| AWACS / GCI intercept data | ❌ | ⚠️ possible via Eval | gRPC Eval can run scripts |
| Mission events (launches, kills) | ❌ Lo* | ✅ StreamEvents | gRPC strongly preferred |
| Unit health / fuel | ❌ Lo* | ✅ | |

---

## 8. Recommended Architecture for Disco

Based on this research, the recommended architecture replaces DCS-BIOS with a two-layer custom implementation and supplements it with DCS-gRPC for world awareness.

```
┌─────────────────────────────────────────────────────────────────────┐
│  DISCO.EXE (C++ / wxWidgets)                                        │
│                                                                     │
│  ┌─────────────────┐   ┌─────────────────┐   ┌──────────────────┐  │
│  │  DiscoExportRx  │   │  DiscoGRPCClient│   │  DiscoVoice      │  │
│  │  (UDP receiver) │   │  (gRPC client)  │   │  (ASR + TTS)     │  │
│  │                 │   │                 │   │                  │  │
│  │ Receives JSON   │   │ Receives world  │   │ Voice commands   │  │
│  │ from Export.lua │   │ object stream   │   │ → cockpit clicks │  │
│  └────────┬────────┘   └────────┬────────┘   └──────────────────┘  │
│           │                     │                     │             │
│           └──────────┬──────────┘                     │             │
│                      │                                │             │
│              ┌───────▼────────┐               ┌───────▼──────┐     │
│              │  Disco State   │               │ Command Queue │     │
│              │  Engine        │◄──────────────│              │     │
│              │                │               │ Translates   │     │
│              │ - Ownship data │               │ voice cmds   │     │
│              │ - World objects│               │ → export cmds│     │
│              │ - Threat model │               └──────────────┘     │
│              └───────┬────────┘                                     │
│                      │                                              │
│              ┌───────▼────────┐                                     │
│              │  WSO Response  │                                     │
│              │  Engine (TTS)  │                                     │
│              └────────────────┘                                     │
└──────────────────────────────┬──────────────────────────────────────┘
                               │ UDP + gRPC TCP
                               │
           ┌───────────────────┴────────────────────────┐
           │  DCS.exe                                    │
           │                                             │
           │  ┌────────────────┐   ┌──────────────────┐ │
           │  │ Export.lua     │   │ DCS-gRPC Server  │ │
           │  │ (custom Disco  │   │ (rust-server)    │ │
           │  │  plugin)       │   │                  │ │
           │  │                │   │ - Unit stream    │ │
           │  │ - Lo* data     │   │ - Events stream  │ │
           │  │ - GetDevice()  │   │ - Mission data   │ │
           │  │   polling      │   │                  │ │
           │  │ - Click cmds   │   │                  │ │
           │  └────────────────┘   └──────────────────┘ │
           └─────────────────────────────────────────────┘
```

### 8.1 Data Transport: Custom JSON/UDP Protocol

Rather than DCS-BIOS's binary protocol, Disco's custom Export.lua plugin sends compact JSON over UDP to Disco.exe on a configurable port (default: 7779 to avoid conflict with DCS-BIOS on 7778).

Outbound from Disco.exe to the Export.lua plugin: simple newline-delimited text commands:
```
CLICK 3 3147 1\n        → GetDevice(3):performClickableAction(3147, 1.0)
CLICK 0 3201 -1\n       → GetDevice(0):performClickableAction(3201, -1.0)
```

Inbound to Disco.exe from Export.lua plugin:
```json
{
  "t": 12345.67,
  "ias": 185.3,
  "alt": 4572.0,
  "mach": 0.82,
  "hdg": 1.234,
  "args": {"156": 1.0, "157": 0.0, "234": 0.5, "355": 1.0},
  "world": null
}
```

The `args` field contains only arguments whose values changed since the last frame (delta-only). Disco.exe maintains the full argument state table and merges deltas.

---

## 9. Implementation Plan: Custom Export.lua Plugin

### Phase 1 — Read-Only Flight Data (No DCS-BIOS Dependency)

**Step 1.1 — Create `Saved Games\DCS\Scripts\Disco\DiscoExport.lua`**

This file implements:
- `LuaExportStart()`: Open UDP socket, connect to Disco.exe on port 7779
- `LuaExportAfterNextFrame()`: Collect Lo* data, delta-compare argument values, send JSON
- `LuaExportStop()`: Close socket

```lua
-- DiscoExport.lua skeleton
local socket = require("socket")
local host = "127.0.0.1"
local port = 7779
local udp = socket.udp()

local lastArgs = {}  -- Previous argument values for delta detection
local MONITORED_ARGS = {}  -- Populated at init from config file

function LuaExportStart()
    udp:settimeout(0)
    udp:setpeername(host, port)
    -- Load monitored argument list from DiscoArguments.lua
    local ok = pcall(function()
        dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoArguments.lua")
    end)
end

function LuaExportAfterNextFrame()
    local dev0 = GetDevice(0)
    if not dev0 or type(dev0) ~= "userdata" then return end
    
    -- Collect changed arguments
    local changedArgs = {}
    for argNum, _ in pairs(MONITORED_ARGS) do
        local val = dev0:get_argument_value(argNum)
        if val ~= lastArgs[argNum] then
            changedArgs[tostring(argNum)] = val
            lastArgs[argNum] = val
        end
    end
    
    -- Collect Lo* flight data
    local data = {
        t   = LoGetModelTime(),
        ias = LoGetIndicatedAirSpeed(),
        alt = LoGetAltitudeAboveSeaLevel(),
        agl = LoGetAltitudeAboveGroundLevel(),
        mach= LoGetMachNumber(),
        hdg = LoGetMagneticYaw(),
        vs  = LoGetVerticalVelocity(),
        aoa = LoGetAngleOfAttack(),
    }
    
    -- Add engine info
    local eng = LoGetEngineInfo()
    if eng then
        data.fuelInt = eng.fuel_internal
        data.fuelExt = eng.fuel_external
        data.rpmL    = eng.RPM.left
        data.rpmR    = eng.RPM.right
    end
    
    -- Add changed args
    if next(changedArgs) then
        data.args = changedArgs
    end
    
    -- Serialize and send
    local json = serializeToJSON(data)  -- implement simple serializer
    udp:send(json .. "\n")
end
```

**Step 1.2 — Chain-load from `Export.lua`**

Add to `Saved Games\DCS\Scripts\Export.lua`:
```lua
local discoOk = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not discoOk then
    log.write("DISCO", log.ERROR, "DiscoExport.lua failed to load")
end
```

**Step 1.3 — Test flight data in Disco.exe**

Implement a UDP receiver in `DiscoExportRx` that listens on port 7779, parses JSON, and feeds data to `DiscoStateEngine`. Verify ownship data (airspeed, altitude, heading) is updating correctly in the debug panel.

---

### Phase 2 — Cockpit Argument Discovery and RWR Monitoring

**Step 2.1 — Discover RWR argument numbers using Witchcraft**

In the F-4E cockpit with a SAM site active in the mission:

```lua
-- Run in Witchcraft console — baseline snapshot
local baseline = {}
for i = 0, 999 do
    local v = GetDevice(0):get_argument_value(i)
    if v ~= 0 then baseline[i] = v end
end

-- Now trigger a missile launch (fly into SAM engagement zone)
-- Then re-run:
local changed = {}
for i = 0, 999 do
    local v = GetDevice(0):get_argument_value(i)
    if v ~= baseline[i] then
        changed[i] = {old = baseline[i] or 0, new = v}
    end
end

-- Print changed arguments
for i, c in pairs(changed) do
    print("ARG " .. i .. ": " .. c.old .. " -> " .. c.new)
end
```

The arguments that change from 0 to 1 when the MISSILE LAUNCH light illuminates are the correct argument numbers for the launch indicator. Record these in `DiscoArguments.lua`.

Repeat for: ACTIVITY light, HANDOFF light, UNKNOWN light, each RWR panel mode button.

**Step 2.2 — Populate DiscoArguments.lua**

```lua
-- DiscoArguments.lua — F-4E RWR indicator arguments
-- Discovered via Witchcraft console methodology (Section 10)
-- Update this table after running discovery with each DCS update

MONITORED_ARGS = {
    -- RWR Indicators (argument numbers TBD via Witchcraft discovery)
    [RWR_LAUNCH_ARG]    = "rwr_launch",     -- MISSILE LAUNCH light
    [RWR_ACTIVITY_ARG]  = "rwr_activity",   -- ACTIVITY light
    [RWR_HANDOFF_ARG]   = "rwr_handoff",    -- HANDOFF mode indicator
    [RWR_UNKNOWN_ARG]   = "rwr_unknown",    -- UNKNOWN emitter indicator
    [RWR_POWER_ARG]     = "rwr_power",      -- System power indicator
    
    -- Other useful indicators
    [GEAR_ARG]          = "gear_handle",    -- Gear handle position
    [FLAP_ARG]          = "flap_handle",    -- Flap handle position
    -- Add more as needed
}
```

**Step 2.3 — Handle incoming argument deltas in Disco.exe**

When Disco.exe receives `"args": {"156": 1.0}` (for example), it looks up argument 156 in the argument map and fires the corresponding event. This replaces the entire DCS-BIOS parsing pipeline with a direct, unambiguous argument→event mapping.

```cpp
// In DiscoExportRx:
void OnArgumentChanged(int argNum, float newValue) {
    auto it = m_argMap.find(argNum);
    if (it == m_argMap.end()) return;
    
    const std::string& argName = it->second;
    
    if (argName == "rwr_launch") {
        bool isOn = (newValue > 0.5f);
        if (isOn != m_lastLaunchState) {
            m_lastLaunchState = isOn;
            if (isOn) m_wsoResponder->OnLaunchDetected();
        }
    }
    else if (argName == "rwr_activity") {
        // ... edge detect and respond
    }
    // etc.
}
```

---

### Phase 3 — Cockpit Control (Sending Commands)

**Step 3.1 — Implement command receiver in Export.lua**

The Export.lua plugin needs to listen for incoming UDP commands from Disco.exe:

```lua
-- Add to DiscoExport.lua:
local cmdSocket = socket.udp()
cmdSocket:setsockname("127.0.0.1", 7780)  -- Disco sends commands here
cmdSocket:settimeout(0)

function LuaExportBeforeNextFrame()
    -- Process incoming commands (non-blocking)
    local data, err = cmdSocket:receive()
    if data then
        local cmd, devId, cmdId, value = data:match("CLICK (%S+) (%d+) (%d+) ([%d%.%-]+)")
        if cmd == "CLICK" then
            local dev = GetDevice(tonumber(devId))
            if dev then
                dev:performClickableAction(tonumber(cmdId), tonumber(value))
            end
        end
    end
end
```

**Step 3.2 — Compile F-4E command table**

Parse `clickabledata.lua` for the F-4E to build a complete table of:
- Device ID → Device name
- Command ID → Human readable name + associated value range

Store this as a JSON or CSV file that Disco.exe loads at startup to know what commands are valid.

**Step 3.3 — Wire voice commands to cockpit clicks**

In Disco's voice command processing pipeline (Mode 5 — Direct WSO/RIO Control):

```
Voice: "Engage handoff"
→ ASR: "engage handoff"
→ Intent mapping: MAP_HANDOFF
→ Command lookup: CLICK 3 3147 1  (device 3, command 3147, value 1.0 = press handoff button)
→ UDP to Export.lua → GetDevice(3):performClickableAction(3147, 1.0)
```

---

### Phase 4 — World Situational Awareness via DCS-gRPC

**Step 4.1 — Install DCS-gRPC**

Download rust-server from GitHub, extract to `Saved Games\DCS\`. Add autostart config. Install the C++ gRPC library in Disco's CMakeLists.txt.

**Step 4.2 — Connect to unit stream**

```cpp
// Connect to gRPC server
auto channel = grpc::CreateChannel("127.0.0.1:50051", grpc::InsecureChannelCredentials());
auto stub = dcs::units::v0::UnitsService::NewStub(channel);

// Stream all units
dcs::units::v0::StreamUnitsRequest req;
req.set_poll_rate(1);  // Hz

grpc::ClientContext ctx;
auto stream = stub->StreamUnits(&ctx, req);

dcs::units::v0::StreamUnitsResponse resp;
while (stream->Read(&resp)) {
    for (const auto& unit : resp.units()) {
        m_worldModel->UpdateUnit(unit.id(), unit.type(), 
                                 unit.coalition(), unit.position());
    }
}
```

**Step 4.3 — Build threat proximity model**

Using the world unit stream and the player's own position (from Lo* functions via Export.lua), Disco can:
1. Calculate distance from player to each unit
2. Filter units by threat type (SAMs, fighters)
3. Calculate bearing from player to each threat
4. Alert Disco WSO when a new threat enters relevant range

```cpp
void DiscoThreatModel::Update(const WorldState& world, const OwnshipState& self) {
    for (const auto& [id, unit] : world.units) {
        if (unit.coalition == self.coalition) continue;  // Skip friendlies
        
        double distance = CalculateDistance(self.position, unit.position);
        double bearing  = CalculateBearing(self.position, unit.position);
        
        ThreatCategory cat = ClassifyThreat(unit.typeName);
        if (cat == ThreatCategory::NONE) continue;
        
        auto& prev = m_lastKnownThreats[id];
        if (!prev.exists || prev.category != cat) {
            // New threat or category change
            m_wsoResponder->OnNewWorldThreat(unit.typeName, bearing, distance);
        }
        prev = {true, cat, distance, bearing};
    }
}
```

This gives Disco "mission truth" threat awareness that does not depend on the F-4E's RWR system at all — it reads from the simulation's god-mode world view instead.

---

## 10. Finding F-4E Argument Numbers

This section provides the definitive process for discovering which argument numbers control the F-4E cockpit elements Disco cares about.

### 10.1 Prerequisites

- DCS World is running with the F-4E loaded in a mission
- The Witchcraft Lua console is accessible (install from DCS user files, or use the built-in DCS Lua console if available)
- A SAM site is present in the mission and can be triggered to scan/lock/launch

### 10.2 Discovery Process

#### For any indicator light (RWR LAUNCH, ACTIVITY, HANDOFF, UNKNOWN):

**Step 1 — Baseline snapshot (light is OFF)**
```lua
-- Run in Witchcraft while all RWR lights are OFF:
_DISCO_BASELINE = {}
for i = 0, 999 do
    local v = GetDevice(0):get_argument_value(i)
    if v ~= nil then _DISCO_BASELINE[i] = v end
end
print("Baseline captured: " .. #_DISCO_BASELINE .. " args")
```

**Step 2 — Trigger the event (turn the light ON)**  
Fly the F-4E into engagement range of a SAM in the mission. Wait for the MISSILE LAUNCH light to illuminate in the 3D cockpit.

**Step 3 — Delta snapshot (light is ON)**
```lua
-- Run immediately while the light is ON:
local changed = {}
for i = 0, 999 do
    local v = GetDevice(0):get_argument_value(i)
    local b = _DISCO_BASELINE[i] or 0
    if math.abs((v or 0) - b) > 0.01 then
        table.insert(changed, string.format("ARG[%d]: %.3f -> %.3f", i, b, v or 0))
    end
end
for _, s in ipairs(changed) do print(s) end
```

**Step 4 — Record the argument numbers**  
Arguments that changed from 0.0 to values near 1.0 when the light illuminated are your candidates. Record all of them.

**Step 5 — Verify by toggling**  
With the light off again, poll just the candidate argument numbers to confirm they return to 0.0. Then re-trigger and confirm they go back to 1.0.

#### For cockpit controls (buttons to press):

Reference `DCS World\Mods\aircraft\F-4E\Cockpit\Scripts\clickabledata.lua` directly. Search for the English label of the control (e.g., search "handoff" or "missile launch"). The entry will show:
- `cockpit_device_id` = device ID for `GetDevice()`
- `down` = command number for `performClickableAction()`
- `value_down` = value to send when pressing

#### Alternative — use the DCS-BIOS F-4E JSON as a reference

The installed DCS-BIOS JSON at `%USERPROFILE%\Saved Games\DCS\Scripts\DCS-BIOS\doc\json\F-4E.json` lists control IDs with their addresses. While addresses may be wrong for some RWR elements, the human-readable control names in the JSON can help identify which elements to search for in `clickabledata.lua`.

### 10.3 Alternative Tools

**fsmapper** (open source, Windows): A cockpit input mapper that includes a Lua chunk executor that can run code inside DCS's cockpit environment. Its "Observed Data Definition" feature can monitor argument values and log their changes — useful as an alternative to Witchcraft for argument discovery without needing the console.

**DCS-BIOS Control Reference Tool** (web UI, included with DCS-BIOS): Displays current argument values for registered controls in a browser. While DCS-BIOS's F-4E RWR address mappings may be wrong, the tool can still show which controls are updating in real time and their DCS-BIOS-side values.

---

## 11. Limitations and Honest Caveats

### 11.1 The Argument Stability Question

DCS aircraft module updates can change argument numbers. This is rare but it has happened. Disco's `DiscoArguments.lua` file must be re-validated after each F-4E module update. The Witchcraft discovery process should be repeated whenever argument-based features stop working after an update.

A version-check system should be implemented: store the DCS-BIOS JSON version string and the DCS module version string alongside the argument table. When versions change, log a warning prompting re-validation.

### 11.2 Heatblur Custom Mechanisms

Some Heatblur systems (F-14 JESTER AI, F-4E WSO systems) use custom Lua mechanisms that may not be directly accessible via the standard `get_argument_value()` approach. If after Witchcraft discovery the RWR light arguments still don't change, the light state may be driven by a custom Lua variable, not a standard argument. In this case, the custom Export.lua plugin can run additional Lua code to read those variables directly, but this requires more investigation into the F-4E's internal Lua scripts.

### 11.3 DCS-gRPC World Data Is SP/Server Only

The DCS-gRPC server's world object data (unit types, positions) requires either single-player or a server that has DCS-gRPC installed. In multiplayer without gRPC on the server, world awareness falls back to `LoGetWorldObjects()` from Export.lua, which also requires the server to have object export enabled. Disco should degrade gracefully when world data is unavailable.

### 11.4 The GetDevice Crash Issue

The December 2025 forum report of `get_argument_value()` causing a crash in Export.lua is concerning. Defensive coding (nil checks, pcall wrappers, deferred initialization) should be used throughout the custom plugin. Export.lua should be wrapped entirely in a pcall so a crash in the Disco plugin does not take down DCS itself.

```lua
-- Wrap entire export functions in pcall:
local _realExportAfterFrame = LuaExportAfterNextFrame
function LuaExportAfterNextFrame()
    local ok, err = pcall(_realExportAfterFrame)
    if not ok then
        log.write("DISCO", log.WARNING, "Export frame error: " .. tostring(err))
    end
end
```

### 11.5 Threat Type Identification Still Requires World Data

The custom Export.lua plugin + GetDevice approach solves the RWR **indicator light** problem (knowing when there's a launch, an activity warning, or handoff mode change). But it does not solve the **threat identification** problem — knowing whether the threat is an SA-6, SA-10, or F-15 still requires either audio analysis (with its isolation problems) or world object data (DCS-gRPC / LoGetWorldObjects).

The recommended combined architecture gives Disco both: indicator light events from the cockpit layer, and threat type identification from the world layer. Together they give a complete picture:

- **Launch light ON** (from cockpit args) + **SA-6 at 4nm bearing 270** (from world data) = "SA-6 launch, check six!"
- This is more reliable than audio analysis and more informative than cockpit lights alone.

---

## Quick Reference: The Bottom Line for Disco

| Goal | Correct Interface | DCS-BIOS Required? |
|---|---|---|
| Read airspeed, altitude, heading | Export.lua Lo* functions | No |
| Read engine state, fuel | Export.lua Lo* functions | No |
| Read RWR indicator lights | Export.lua + GetDevice(0):get_argument_value() | No (bypass DCS-BIOS) |
| Click RWR buttons / panel switches | Export.lua + GetDevice():performClickableAction() | No (bypass DCS-BIOS) |
| Identify what type of threat is nearby | DCS-gRPC unit stream OR LoGetWorldObjects() | No |
| Get world events (launches, kills) | DCS-gRPC StreamEvents | No |
| Get RWR emitter type from aircraft sensor | **Not possible for F-4E via any interface** | N/A |
| Read weapon station loadout | Export.lua LoGetPayloadInfo() | No |
| Control throttle / abstract maneuvers | Export.lua LoSetCommand() | No |
| Read cockpit text displays (DED, etc.) | Export.lua + get_argument_value() on text args | No |

---

*End of DCS Interface Research — Disco Flight Assistant v1.0*
