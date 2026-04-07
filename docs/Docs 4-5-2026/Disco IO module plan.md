# Disco IO Module — Development Specification

## Document Purpose

This specification defines the architecture, phased development plan, and detailed requirements for a new Disco IO Module that replaces Disco's current direct DCS communication approach with a decoupled, standalone I/O subsystem. It is intended to drive spec-first development and serve as the authoritative reference throughout the project.

---

## Background and Motivation

Disco currently communicates with DCS (Digital Combat Simulator) by sending method calls directly to the game. These calls are structurally identical to those used by DCS-Bios, yet Disco's calls fail while DCS-Bios's succeed. After extended debugging without resolution, the decision has been made to stop attempting to make the direct approach work and instead rebuild Disco's DCS communication layer from the ground up, modeled on the proven DCS-Bios architecture.

This effort is explicitly motivated by the successful precedent set when Disco's voice engine was decoupled from the main application. That separation reduced complexity, improved reliability, and made the voice subsystem independently testable. The same benefits are expected here.

The Disco IO Module will eventually handle all communication between Disco and DCS, replacing Disco's current direct calls entirely. It will be implemented in C++, with only the minimal Lua code required to interface with DCS's own scripting environment retained as Lua.

---

## Scope

This specification covers:

- A phased plan from initial investigation through final integration
- The architecture and responsibilities of the Disco IO Module
- The communication protocol the module will use internally with Disco
- The replacement of DCS-Bios Lua components with C++ equivalents
- The replacement of the DCS-Bios Lua hook with a Disco-owned Lua hook
- Integration with Disco's installer and uninstaller

This specification does not cover:

- Changes to Disco's voice engine or any subsystem other than DCS I/O
- The full DCS-Bios protocol specification (that is referenced, not reproduced here)
- Aircraft-specific control mappings beyond what is needed for validation

---

## Definitions

| Term | Meaning |
|---|---|
| **DCS** | Digital Combat Simulator, the flight simulation game |
| **DCS-Bios** | An open-source project that provides a structured protocol for reading cockpit state and sending cockpit commands to DCS via Lua hooks and UDP networking |
| **Disco** | The application being developed; currently communicates with DCS directly |
| **Disco IO Module** | The new standalone executable being specified in this document |
| **Lua hook** | A Lua script that DCS loads at startup and runs continuously, exposing DCS internals to external code |
| **Export script** | A Lua file DCS loads via its export pipeline, used by DCS-Bios to bridge DCS internals to a UDP socket |
| **Binary frame** | The packed binary representation of cockpit state that DCS-Bios transmits over UDP |
| **Text command** | A human-readable command string (e.g., `UFC_KEY_1 TOGGLE`) sent to DCS-Bios to actuate a cockpit control |
| **Disco text protocol** | The simple text-based interface Disco will use to communicate with the Disco IO Module |

---

## Architectural Overview

The final architecture consists of three layers:

**Layer 1 — DCS and Lua (inside the game process)**
A minimal Lua hook script, owned and maintained by Disco (not DCS-Bios), runs inside DCS. It is responsible for two things: receiving binary command frames from the Disco IO Module over a local socket, and transmitting binary cockpit state frames to the Disco IO Module over a local socket. This Lua code is as thin as possible; it does no interpretation and contains no logic beyond socket I/O.

**Layer 2 — Disco IO Module (a standalone C++ executable)**
This is the new subsystem defined in this document. It runs as a separate process alongside Disco. It speaks the binary protocol with the DCS Lua hook on one side, and a simple human-readable text protocol with Disco on the other side. All encoding and decoding of binary frames happens inside this process. It is independently startable, stoppable, and testable.

**Layer 3 — Disco (the main application)**
Disco sends plain-text commands to the Disco IO Module and receives plain-text state updates from it. Disco has no knowledge of UDP, binary frames, or Lua. Its DCS integration is reduced to string I/O over a well-defined interface.

---

## Phased Development Plan

### Phase 1 — DCS-Bios Protocol Investigation and Validation CLI

**Goal:** Gain verified, working knowledge of how to communicate with DCS-Bios before writing any production code.

**Rationale:** The root cause of Disco's current failure is unknown. Before reimplementing anything, the correct protocol must be demonstrated to work end-to-end in an isolated, minimal context. This phase produces that demonstration.

#### 1.1 — Understand the DCS-Bios Communication Protocol

DCS-Bios uses two UDP channels over localhost:

- **Command channel:** The external application sends text commands to a port DCS-Bios listens on. Each command names a cockpit control and supplies a value or action. DCS-Bios's Lua code receives these commands and translates them into DCS API calls.
- **Export channel:** DCS-Bios transmits a continuous stream of binary frames over a second port. Each frame encodes a snapshot of cockpit state, addressed by 16-bit memory addresses defined in aircraft definition files.

Before writing the CLI, the following must be documented from the DCS-Bios source and observed network traffic:

- The exact port numbers used for commands and exports in the default DCS-Bios configuration
- The wire format of a command packet (encoding, termination, any framing)
- The wire format of a binary export frame (header structure, address/length/data layout, frame boundaries)
- Which aircraft definition files map human-readable control and sensor names to their binary addresses
- How DCS-Bios signals the start and end of a complete state update cycle

This knowledge must be written down as a protocol reference subsection within or alongside this document before Phase 1 is considered complete.

#### 1.2 — Build the Validation CLI

A simple command-line application is built with two capabilities:

**Send a command to DCS-Bios.** The operator specifies a control name and value on the command line. The CLI encodes this as a DCS-Bios command packet and sends it to the command channel. Success is confirmed by observing the corresponding cockpit control change in DCS.

**Receive and display state from DCS-Bios.** The CLI subscribes to the export channel, parses incoming binary frames, and prints named values (such as indicated airspeed, barometric altitude, or a specific switch position) to the terminal in human-readable form. The specific values to display are chosen to exercise both numeric sensor data and discrete switch states.

**Acceptance criteria for Phase 1:**
- The CLI successfully toggles at least one cockpit control in a running DCS instance with DCS-Bios installed
- The CLI successfully reads and displays at least two distinct cockpit state values that update in real time as the aircraft state changes
- Both capabilities work without any modification to Disco or DCS-Bios

---

### Phase 2 — Reimplement the DCS-Bios Lua Translation Layer in C++

**Goal:** Move all encoding and decoding logic out of Lua and into C++, retaining only the socket I/O in Lua.

**Rationale:** DCS-Bios's Lua code performs two translation jobs. First, it receives text commands from external applications and converts them into DCS API calls. Second, it reads cockpit state from DCS APIs and encodes that state into binary frames for transmission. Both jobs are better suited to C++ for performance, maintainability, and integration with the rest of the Disco IO Module.

#### 2.1 — Command Path (Text Command → DCS API Call)

In the current DCS-Bios architecture, a text command arrives at DCS-Bios's Lua code, which looks up the control definition and calls the appropriate DCS Lua API to actuate it.

In the new architecture:

The Disco IO Module receives a text command from Disco. It encodes this command into a binary command frame using C++ logic derived from the DCS-Bios aircraft definition files. It sends the binary frame to the Disco Lua hook running inside DCS. The Lua hook decodes only enough to identify the DCS API call to make, then makes it. The Lua hook contains no business logic; it is a thin dispatcher only.

The C++ command encoder must:
- Load aircraft control definitions from a data format compatible with or derived from DCS-Bios's existing definition files
- Map a named control and value to a binary-encoded command
- Be independently unit-testable without a running DCS instance

#### 2.2 — Export Path (DCS API State → Binary Frame → Parsed Value)

In the current DCS-Bios architecture, Lua code reads cockpit state from DCS APIs on each export cycle and encodes it into binary frames transmitted over UDP.

In the new architecture:

The Disco Lua hook reads cockpit state from DCS APIs and transmits raw or minimally-encoded state data to the Disco IO Module. The Disco IO Module receives this data and decodes it into named values using C++ logic. It then formats those values as text and sends them to Disco.

The C++ state decoder must:
- Map binary addresses and values to human-readable control and sensor names
- Handle all value types present in DCS-Bios definitions (integers, floats, strings, bitmask fields)
- Emit a stream of named value updates whenever state changes
- Be independently unit-testable with pre-recorded binary frame data

#### 2.3 — Aircraft Definition Data Format

DCS-Bios aircraft definitions are the source of truth for all control and sensor names, addresses, value ranges, and encoding rules. This phase must define how the Disco IO Module will consume these definitions. Options include:

- Parsing DCS-Bios's existing JSON definition files directly at runtime
- Compiling them into a binary format at install time for faster startup
- Generating C++ data tables from them at build time

The chosen approach must be documented and justified as part of this phase. Cross-aircraft support (multiple installed aircraft modules) must be accounted for in the design.

**Acceptance criteria for Phase 2:**
- The Disco IO Module can send a command that actuates a cockpit control, with the translation from text to binary happening entirely in C++
- The Disco IO Module can receive and decode cockpit state, with all parsing happening entirely in C++
- The Lua hook contains no encoding, decoding, or lookup logic
- All C++ translation logic is covered by unit tests that run without DCS

---

### Phase 3 — Replace the DCS-Bios Lua Hook with a Disco-Owned Hook

**Goal:** Eliminate Disco's dependency on DCS-Bios being installed. The DCS-Bios Lua hook, which lives in the DCS-Bios directory, is replaced by a Disco-owned Lua hook that lives in a Disco directory.

**Rationale:** As long as the Lua hook lives in the DCS-Bios directory, Disco depends on DCS-Bios being present and correctly configured. The goal is for Disco to own its entire communication stack. DCS-Bios can remain installed for users who use it for other purposes, but Disco must not require it.

#### 3.1 — The Disco Lua Hook

The Disco Lua hook is a new Lua file authored and maintained by the Disco project. It is placed in a Disco-owned subdirectory within the DCS scripts directory (the standard location DCS uses to load export scripts, not the DCS-Bios subdirectory).

DCS loads export scripts from a known location. The Disco installer will register the Disco Lua hook with DCS's export pipeline in a way that does not conflict with DCS-Bios if it is also installed.

The Disco Lua hook is responsible for:
- Opening and maintaining a socket connection to the Disco IO Module on startup
- On each DCS export cycle, reading cockpit state values specified by the Disco IO Module and sending them to the Disco IO Module
- Listening for binary command frames from the Disco IO Module and translating them into the minimal DCS API calls required to actuate cockpit controls
- Handling connection loss gracefully, including reconnection attempts, without crashing DCS

The Disco Lua hook must not conflict with DCS-Bios. If both are loaded, they must coexist without interfering with each other's socket connections or DCS API usage.

#### 3.2 — Hook Registration

DCS loads export scripts by reading a specific Lua file (commonly `Export.lua`) in the DCS saved games scripts directory. If this file already exists (because DCS-Bios or another tool installed it), the Disco installer must append to it rather than replace it. The uninstaller must remove only the lines the installer added.

The exact mechanism for safe append-and-remove of export script entries must be defined and implemented as part of the installer work in Phase 4, but the Lua hook itself must be designed with this constraint in mind.

**Acceptance criteria for Phase 3:**
- DCS loads the Disco Lua hook without errors on startup
- The full command and export paths from Phase 2 work end-to-end using only the Disco Lua hook, with DCS-Bios not installed
- DCS-Bios can be installed alongside Disco without either interfering with the other
- DCS does not crash or log errors related to the Disco Lua hook during normal operation or on disconnection and reconnection

---

### Phase 4 — Integrate into the Disco Installer and Uninstaller

**Goal:** The Disco IO Module and its associated Lua hook are installed and uninstalled as part of the standard Disco installation experience.

#### 4.1 — Installer Responsibilities

The Disco installer must:
- Copy the Disco IO Module executable to the appropriate Disco installation directory
- Copy the Disco Lua hook script to the DCS saved games scripts directory
- Register the Disco Lua hook with DCS's export pipeline (as described in 3.2), preserving any existing export script entries
- Create or update any configuration files required by the Disco IO Module (port numbers, log paths, etc.)
- Verify that the installation succeeded and report any failures to the user

#### 4.2 — Uninstaller Responsibilities

The Disco uninstaller must:
- Remove the Disco IO Module executable
- Remove the Disco Lua hook script from the DCS scripts directory
- Remove only the Disco-added entry from DCS's export pipeline registration file, leaving all other entries intact
- Remove configuration files created by the installer
- Leave no Disco-owned files behind in the DCS directory tree

#### 4.3 — Upgrade Behavior

When a newer version of Disco is installed over an existing version:
- The Lua hook is replaced with the new version
- The Disco IO Module executable is replaced with the new version
- Existing configuration values are preserved where compatible with the new version
- The export pipeline registration is not duplicated

**Acceptance criteria for Phase 4:**
- A clean install results in a fully functional Disco IO Module with no manual steps required from the user
- A clean uninstall removes all Disco IO Module components without breaking DCS or other installed tools
- Installing over an existing installation works correctly

---

### Phase 5 — Convert Disco to Use the Disco IO Module

**Goal:** All DCS communication in Disco is routed through the Disco IO Module. Disco's existing direct DCS calls are removed.

#### 5.1 — The Disco Text Protocol

The Disco IO Module exposes a simple, human-readable text interface to Disco. This interface is the only contract between the two processes. Both sides must conform to it, and it must be versioned so that mismatches can be detected.

**Commands (Disco → Disco IO Module):**
Each command is a single line of text terminated by a newline. A command names a cockpit control and supplies a value or action keyword. The format is identical to or closely derived from the DCS-Bios command syntax, so that DCS-Bios documentation can be used as a reference for Disco developers.

**State updates (Disco IO Module → Disco):**
Each state update is a single line of text terminated by a newline. A state update names a cockpit sensor or control and supplies its current value. Updates are emitted only when a value changes, not on every export cycle. Disco registers interest in specific values; the Disco IO Module only transmits updates for values Disco has subscribed to.

**Lifecycle messages:**
The protocol includes a small number of messages for connection management: a handshake message exchanged on connection that includes the protocol version, a ready message the Disco IO Module sends when it has established contact with DCS, and a disconnected message it sends when DCS contact is lost.

The full text protocol must be specified in a dedicated protocol reference document before Phase 5 implementation begins.

#### 5.2 — Disco-Side Changes

Disco's existing DCS communication code is removed and replaced with:
- A connection manager that starts the Disco IO Module process if it is not running, connects to its text interface, performs the handshake, and monitors the connection
- A command sender that formats and transmits commands over the text interface
- A state listener that receives state update lines and dispatches them to the appropriate Disco subsystems

No other part of Disco should need to change. The text protocol interface should be designed to make the replacement transparent to the rest of the application.

**Acceptance criteria for Phase 5:**
- All cockpit interactions that previously worked via DCS-Bios (when Disco used DCS-Bios's interface) work via the Disco IO Module
- All cockpit state values that Disco previously read work via the Disco IO Module
- No direct DCS communication code remains in Disco
- The Disco IO Module can be stopped and restarted without requiring a Disco restart; Disco reconnects automatically

---

## Cross-Cutting Requirements

### Error Handling and Resilience

- The Disco IO Module must not crash if DCS is not running. It should wait for DCS to start and connect when it does.
- The Disco IO Module must not crash if Disco disconnects. It should wait for Disco to reconnect.
- DCS crashing or being closed should be handled gracefully; the Disco IO Module remains running and reconnects when DCS is next launched.
- All error conditions must be logged with sufficient detail to diagnose protocol and connection issues.

### Logging

- The Disco IO Module must write a log file to a well-known location in the Disco installation directory.
- Log verbosity must be configurable without recompilation.
- Log entries must include timestamps and distinguish between informational events, warnings, and errors.

### Configuration

- Port numbers, socket addresses, and paths must be configurable via a configuration file, not hardcoded.
- Default values must work for a standard DCS and Disco installation without any user configuration.

### Performance

- The export path (DCS state → Disco text update) must introduce no perceptible latency compared to the current DCS-Bios approach.
- The Disco IO Module must process all export frames without dropping data under normal single-aircraft operation.

### Compatibility

- The Disco IO Module must support all aircraft modules that DCS-Bios supports, governed by the same aircraft definition files.
- Adding support for a new aircraft must not require recompilation of the Disco IO Module if the aircraft definition file format is unchanged.

---

## Open Questions

The following questions must be answered before or during the relevant phase. They are recorded here to prevent them from being overlooked.

1. Does DCS's export pipeline impose any constraints on how many export scripts can be loaded simultaneously, or on the frequency at which they may execute?

2. What is the exact behavior of DCS when the export pipeline registration file is malformed? Is there a safe way to validate it before DCS attempts to load it?

3. Are there any DCS-Bios aircraft definition files that use value formats not covered by the encoding types identified in Phase 1?

4. What happens to in-flight DCS state if the Disco Lua hook briefly loses its socket connection and reconnects? Is there a risk of stale state being replayed?

5. Should the Disco IO Module be a Windows service, a process started on demand by Disco, or a process started by the installer that persists across Disco restarts? The answer affects the installer design and the lifecycle protocol.

6. Is the text protocol interface between Disco and the Disco IO Module sufficient for all current Disco DCS features, or are there interaction patterns that require a richer interface?

---

## Delivery Order Summary

| Phase | Deliverable | Depends On |
|---|---|---|
| 1 | Protocol reference document + working validation CLI | Nothing |
| 2 | C++ encoder/decoder + thin Lua dispatcher | Phase 1 |
| 3 | Disco-owned Lua hook, DCS-Bios independence | Phase 2 |
| 4 | Installer/uninstaller integration | Phase 3 |
| 5 | Disco text protocol spec + Disco-side integration | Phase 3 |

Phases 4 and 5 may proceed in parallel once Phase 3 is complete.
