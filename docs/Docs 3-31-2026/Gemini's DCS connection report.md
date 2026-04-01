This is an ambitious and incredibly cool project. Based on the requirements for your "Disco Flight Assistant" and the analysis of the DCS-BIOS export mechanism, it is entirely clear that relying on DCS-BIOS will bottleneck your vision. DCS-BIOS is fantastic for physical hardware panels, but it acts as a rigid abstraction layer. For an AI agent that needs deep, dynamic access to complex modules like the F-4E and F-14 Tomcat, building a custom, native Lua bridge is the correct architectural choice.



I have researched how DCS World handles third-party software communication (examining the architectures of DCS-BIOS, SimpleRadio Standalone (SRS), and various telemetry exporters). Here is a detailed architectural report to help you build the backend for Disco.



\---



\### \*\*1. The Core Engine: The DCS Export Environment\*\*



DCS World does not natively expose an external web API, REST endpoint, or named pipe for 3rd-party apps. Everything happens via a built-in Lua environment that executes alongside the simulation engine. 



To bridge DCS to the outside world, you use an `Export.lua` file. This script is loaded at mission start and hooks directly into the game's rendering and simulation loop. 



\#### \*\*The Four Sacred Hooks\*\*

Your custom Lua script will need to override or append to these four core functions provided by DCS:



| Hook Function | Execution Timing | Purpose in Disco |

| :--- | :--- | :--- |

| `LuaExportStart()` | Once, at mission load. | Initialize your UDP sockets, detect the player's aircraft, and load the specific aircraft module map (e.g., F-14 or F-4E). |

| `LuaExportBeforeNextFrame()` | Continuously, \*before\* physics/render calculations. | \*\*Read incoming commands\*\* from your external AI agent (e.g., "Master Arm ON") and trigger the cockpit actions. |

| `LuaExportAfterNextFrame()` | Continuously, \*after\* physics/render calculations. | \*\*Gather aircraft state\*\* (altitude, switch positions, warning lights) and push them out to Disco. |

| `LuaExportStop()` | Once, at mission exit. | Cleanly close sockets and release memory. |



\---



\### \*\*2. The Communication Layer (LuaSocket)\*\*



This is where your previous connection attempts failed. You cannot connect \*to\* DCS externally; DCS must open a port and connect to \*you\* (or listen for you) from within its Lua environment.



DCS ships with a library called \*\*LuaSocket\*\*. Third-party tools like SRS and DCS-BIOS use this to establish bidirectional communication with external applications.



\#### \*\*UDP vs. TCP (Why UDP Wins)\*\*

Because the `LuaExportBeforeNextFrame` and `LuaExportAfterNextFrame` hooks run on the main DCS thread, \*\*any blocking operation will instantly tank the user's framerate.\*\* \* \*\*TCP\*\* requires handshakes and can block if the connection drops. 

\* \*\*UDP\*\* is connectionless. You can configure a UDP socket to be non-blocking (`socket:settimeout(0)`). 



\*\*How SRS and DCS-BIOS do it:\*\*

\* \*\*SRS\*\* uses rapid-fire UDP packets to constantly broadcast the player's radio frequencies and spatial coordinates to an external local server, which then networks to other players.

\* \*\*DCS-BIOS\*\* uses UDP multicast to broadcast the state of the cockpit to anyone listening, and listens on a specific UDP port (usually 7778) for incoming commands. 



\*\*Recommendation for Disco:\*\*

Implement a bidirectional UDP setup using JSON strings. 

1\.  \*\*Disco's External Brain\*\* (C++) listens on `localhost:8000` for state updates.

2\.  \*\*DCS Lua Script\*\* listens on `localhost:8001` with a timeout of `0` to instantly pull incoming voice commands without pausing the game.



\---



\### \*\*3. Interacting with the Cockpit (The API)\*\*



To achieve Mode 1 (Direct Control) and Mode 2 (Semi-Automation), you need to manipulate the cockpit. DCS-BIOS restricts you to what the developers have mapped. By accessing the API directly, you have the keys to the kingdom.



\#### \*\*A. Executing Actions (The "Hands")\*\*

Inside `LuaExportBeforeNextFrame()`, you will parse the incoming UDP JSON. If Disco sends a command to flip a switch, you execute it using DCS's internal device API:



\* `GetDevice(device\_id):performClickableAction(command, value)`

&#x20;   \* \*Example:\* F-14 Master Arm ON might look like `GetDevice(14):performClickableAction(3001, 1.0)`.

\* `GetDevice(device\_id):SetCommand(command, value)`

&#x20;   \* Used for non-clickable internal logic.



\#### \*\*B. Reading State (The "Eyes")\*\*

To allow Disco to run Interactive Checklists (Mode 7) or Banter (Mode 8), it needs to know what the aircraft is doing. 



\* `GetDevice(device\_id):get\_argument\_value(arg\_number)`: Reads the exact physical animation state of a switch in the cockpit (e.g., `1.0` for up, `0.0` for down).

\* `LoGetSelfData()`: Returns a table with the aircraft's pitch, bank, heading, and position. 

\* `LoGetIndicatedAirSpeed()`, `LoGetAltitude()`: Native flight telemetry.



\---



\### \*\*4. Proposed System Architecture for "Disco"\*\*



To achieve the "End-State Vision", separate the system into two distinct components. Do not put the AI logic inside DCS Lua.



\#### \*\*Component A: The DCS Lua Bridge (Lightweight \& Dumb)\*\*

A custom script placed in `Saved Games\\DCS\\Scripts`. 

\* \*\*Job:\*\* It does no thinking. It only acts as an I/O pipeline.

\* \*\*Inbound:\*\* Listens for JSON arrays of commands `\[{"device": 4, "action": 3012, "val": 1.0}]` and loops through them, executing `performClickableAction`.

\* \*\*Outbound:\*\* Every `x` frames, it grabs critical telemetry (`LoGetAltitude()`, switch states) and fires a UDP JSON packet out.



\#### \*\*Component B: The Disco Core (External Application)\*\*

Built in C++. This is where the magic happens.

\* \*\*Speech-to-Text (ASR):\*\* Captures user audio ("Rig for landing").

\* \*\*Intent Parsing (LLM/NLP):\*\* Determines that "Rig for landing" in an F-4E requires Flaps down, DLC armed, Hook down, Master Arm safe, and Radar to standby.

\* \*\*Module Mapping:\*\* Looks up the exact device IDs and argument numbers for those actions in an external JSON configuration file specific to the F-4E.

\* \*\*Execution:\*\* Sends the required device/action/value payload via UDP to the Lua Bridge.

\* \*\*Text-to-Speech (TTS):\*\* Speaks the confirmation back to the user.



\### \*\*5. Aircraft Modularity Implementation\*\*



You noted that new aircraft integration requires a control definition layer and intent map extension. By keeping the Lua Bridge "dumb," you achieve this perfectly.



When `LuaExportStart` fires, it can call `LoGetSelfData().Name` to figure out what aircraft the player is in. It sends an initialization packet to the external Disco Core saying, \*"Hey, the user just spawned in an F-4E."\*



The Disco Core then loads `F4E\_profile.json`, mapping your NLP intents to the specific F-4E Lua device arguments. If you want to add an F-16 later, you don't touch the Lua script at all—you simply create `F16\_profile.json` in your external app.

