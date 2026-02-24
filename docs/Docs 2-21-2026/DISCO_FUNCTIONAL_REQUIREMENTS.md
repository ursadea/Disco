# Disco Voice Engine (voice_engine)

## Final Functionality & End-State Vision Document

**Version:** 1.0\
**Generated:** 2026-02-15 20:39:55 UTC\
**Purpose:** Define the intended end-state functionality of voice_engine for AI
agents and developers.

------------------------------------------------------------------------

# 1. Project Purpose

voice_engine provides immersive, natural voice interaction with DCS World
aircraft via DCS-BIOS.

The system enables: - Direct cockpit manipulation via voice - Task-level
semi-automation - Multi-crew role simulation (WSO/RIO) - Interactive
checklists - Educational guidance - Context-aware immersive banter

The AI must prioritize: - Natural language flexibility - Varied
responses - Aircraft modularity - Immersion over mechanical execution

------------------------------------------------------------------------

# 2. Core Operating Modes

## Mode 1 -- Direct Pilot Control

Direct mapping of voice commands to individual cockpit controls.

Examples: - "Master Arm On" - "Master Arm Safe" - "Radar to standby" -
"Hook down" - "Flaps half" - "Gear down" - "Arm Sparrow" - "Select
Sidewinders" - "Set radar range 50 miles"

Characteristics: - Deterministic - Immediate execution - Confirm
optionally (configurable)

------------------------------------------------------------------------

## Mode 2 -- Pilot Semi-Automation

Multi-step automation triggered by intent phrases.

Examples: - "Rig for landing" - "Configure for bomb run" - "Set up for
air-to-air" - "Cold start" - "Hot pit ready" - "Fence in" - "Fence out"

Example: Rig for landing (F-14) - Flaps down - DLC armed - Hook down (if
carrier) - Master Arm safe - Radar to standby - Exterior lights
configured

------------------------------------------------------------------------

## Mode 3 -- Information Mode (Experimental)

Pilot queries aircraft state or mission context.

Examples: - "What's our heading?" - "Fuel state?" - "Altitude?" -
"Distance to target?" - "Radar contact bearing?" - "Wind over deck?"

If unavailable via DCS-BIOS: - Respond honestly: "I don't have that
information available yet."

------------------------------------------------------------------------

## Mode 4 -- Educational Mode

Step-by-step instructional guidance.

Examples: - "How do I fire a Maverick?" - "How do I land this thing?" -
"Walk me through carrier landing." - "How do I start the engines?"

Behavior: - Structured steps - Pause after each step - Continue on
"next", "go on", "got it"

------------------------------------------------------------------------

## Mode 5 -- Direct WSO/RIO Control

Voice manipulation of backseat systems.

Examples: - "Set flare program one" - "Radar to pulse-doppler" - "Tune
TACAN 71X" - "Set radar range 100 miles" - "Switch to Phoenix"

------------------------------------------------------------------------

## Mode 6 -- WSO/RIO Task Automation

Multi-step autonomous task execution.

Examples: - "Lock that bandit" - "Engage target with Sparrow" - "Hit
that house with a Maverick" - "Designate ground target" - "Scan for
contacts"

Must: - Confirm intent - Execute sequence - Report progress - Confirm
weapon release

------------------------------------------------------------------------

## Mode 7 -- Interactive Checklists

Structured read-and-acknowledge system.

Trigger: - "Give me the landing checklist" - "Start engine checklist" -
"Before takeoff checklist"

Behavior: 1. Acknowledge 2. Read item 3. Wait for "check", "set", "done"
4. Proceed

------------------------------------------------------------------------

## Mode 8 -- Banter Mode (Overlay)

Optional immersion layer.

Characteristics: - Context-aware - Mission-relevant - Semi-humorous -
Non-intrusive

Examples: - "That was a close one." - "We're painting him good." - "That
tanker better not drift." - "I've got a bad feeling about this valley."

------------------------------------------------------------------------

# 3. Aircraft-Specific Functional Scope

# F-4E Phantom II

## Weapons Supported

-   AIM-7 Sparrow
-   AIM-9 Sidewinder
-   AGM-65 Maverick
-   Mk-82/83/84 bombs
-   CBU cluster munitions
-   Gun (internal)

### Example Direct Commands

-   "Arm Sparrow"
-   "Select Sidewinders"
-   "Set ripple quantity 4"
-   "Set interval 50 milliseconds"
-   "Gun selected"
-   "Maverick power on"
-   "Maverick uncage"

### Example Semi-Automation

"Configure for bombing" - Master Arm ON - Select bombs - Set ripple -
Set interval - Set sight mode - Radar A/G mode

------------------------------------------------------------------------

## F-4E Checklists

### Engine Start Checklist

1.  Battery -- ON
2.  Fuel pumps -- ON
3.  Throttles -- IDLE
4.  Engine start -- LEFT
5.  Monitor RPM
6.  Engine start -- RIGHT
7.  Generators -- ON

### Landing Checklist

1.  Gear -- DOWN
2.  Flaps -- DOWN
3.  Speed brake -- AS REQUIRED
4.  Master Arm -- SAFE
5.  Hook -- AS REQUIRED
6.  Fuel -- CHECK

------------------------------------------------------------------------

# F-14 Tomcat

## Weapons Supported

-   AIM-54 Phoenix
-   AIM-7 Sparrow
-   AIM-9 Sidewinder
-   Mk-series bombs
-   LANTIRN (if equipped)
-   Gun

### Example Direct Commands

-   "Select Phoenix"
-   "Arm Phoenix"
-   "Set radar TWS"
-   "Pulse Doppler search"
-   "Disco scan 40 miles"
-   "Tune TACAN 74X"
-   "Set bar scan 4"

------------------------------------------------------------------------

## F-14 Semi-Automation

"Set up for long-range intercept" - Radar TWS - 100-mile range - Phoenix
selected - IFF interrogation - AWG-9 warmed

"Configure for carrier landing" - DLC armed - Hook down - Flaps full -
Master Arm SAFE - Radar standby

------------------------------------------------------------------------

## F-14 Checklists

### Carrier Landing Checklist

1.  Hook -- DOWN
2.  DLC -- ARMED
3.  Flaps -- FULL
4.  Speed brake -- AS REQUIRED
5.  Master Arm -- SAFE
6.  Lights -- ON

### Air-to-Air Checklist

1.  Master Arm -- ON
2.  Weapon -- SELECTED
3.  Radar -- ACTIVE
4.  Countermeasures -- ARMED

------------------------------------------------------------------------

# 4. Natural Language Flexibility

Each action must support multiple phrasings.

Example: Bomb Run - "Rig for bombing" - "Configure for bomb attack" -
"Let's drop some iron" - "Time to move some mud"

Example: Air-to-Air - "Set up for dogfight" - "Prep for bandits" -
"Let's go hunting" - "Arm air-to-air"

The system must use intent recognition, not rigid phrase matching.

------------------------------------------------------------------------

# 5. AI Behavioral Principles

1.  Immersion First
2.  Varied Responses
3.  No robotic repetition
4.  Honest capability boundaries
5.  Modular per aircraft
6.  Fail gracefully

------------------------------------------------------------------------

# 6. Modular Aircraft Architecture

Each aircraft module must define: - Voice grammar set - Control
mappings - Automation routines - Checklist library - Weapon profiles -
Banter pool

New aircraft integration requires: - Control definition layer - Intent
map extension - Phrase dataset - Checklist definitions

------------------------------------------------------------------------

# 7. TTS / ASR Design Goals

-   Low latency
-   Clear military-style voice
-   Emotion modulation (calm, tense, urgent)
-   Natural prosody
-   Configurable voice profiles

Failure Handling: - If ASR confidence low → request repeat - If
ambiguous → ask clarification - Never guess critical weapon commands

------------------------------------------------------------------------

# 8. End-State Vision

The system should feel like: - A competent RIO/WSO - A responsive crew
chief - A knowledgeable instructor - A believable human presence

The user should forget they are speaking to software.

------------------------------------------------------------------------

END OF DOCUMENT
