# Safety Command Priority — Design Document

**Status**: Design only (no runtime implementation in Sprint 1)
**Relates to**: Voice review C-1 / C-2 — safety-critical command confirmation

---

## Problem Statement

Certain voice commands in Disco have severe, potentially irreversible consequences
when executed in flight (e.g. gear retraction at low altitude, engine shutdown,
weapons release arming).  Currently all commands are dispatched at equal priority
with no confirmation step.

The two related issues from the Voice code review:

| ID  | Summary |
|-----|---------|
| C-1 | High-risk commands must require explicit confirmation before dispatch |
| C-2 | Safety commands must pre-empt / cancel any in-progress sequence       |

---

## Proposed Architecture

### 1. Safety Category Declaration (JSON — data-driven)

Each command in `data/F4E_CommandTable.json` may carry an optional
`"safety_level"` field:

```json
{
  "id": "GEAR_UP",
  "safety_level": "confirm",   // "none" | "confirm" | "block_in_flight"
  ...
}
```

| Level              | Behaviour |
|--------------------|-----------|
| `"none"` (default) | Dispatched immediately — no change to current behaviour |
| `"confirm"`        | Voice engine issues a TTS prompt ("Confirm gear retraction?") and waits up to 5 s for "confirm" or "affirm"; dispatched only on confirmation |
| `"block_in_flight"`| Command is rejected with a TTS warning when weight-off-wheels is true; cannot be confirmed away |

### 2. Confirmation Flow

```
User: "Gear up"
  → VoiceProcessor matches intent
  → CommandDispatcher checks safety_level == "confirm"
  → TTS: "Confirm gear up?"
  → Wait up to 5 s on a dedicated confirmation gate
     ├─ User: "confirm" / "affirm"  → dispatch GEAR_UP
     ├─ User: "cancel" / "negative" → abort, TTS "Cancelled"
     └─ Timeout (5 s)               → abort, TTS "Command timed out"
```

Implementation notes:
- The confirmation gate is a `std::promise<bool>` resolved by the next
  voice recognition result on the confirmation grammar (a small, low-latency
  phrase set).
- Only one confirmation may be pending at a time; a second safety command
  while one is pending cancels the first.

### 3. Safety Command Pre-emption (C-2)

A subset of commands are designated **safety-override** commands:

```json
{ "id": "ENGINE_SHUTDOWN_L", "safety_level": "confirm", "preempts_sequences": true }
```

When a command with `"preempts_sequences": true` is matched:
1. Any currently executing `SequenceRunner` is immediately cancelled
   (`SequenceRunner::RequestCancel()`).
2. Any pending confirmation gate is cancelled.
3. The safety command itself enters the normal confirmation flow (if
   `safety_level == "confirm"`) or dispatches immediately (if `"none"`).

### 4. Interaction with ChecklistManager

Safety commands do not cancel active checklists — a checklist is operator-driven
and the operator is presumed to be aware of context.  Only automated sequences
(`data/sequences/`) are subject to pre-emption.

### 5. Out of Scope for Sprint 1

- Runtime implementation of `ConfirmationGate`
- `"block_in_flight"` weight-on-wheels telemetry integration
- JSON schema validation for `safety_level` field
- Unit tests for confirmation timeout path

These are tracked as Sprint 3 items.

---

## Threat Model Considerations

| Threat | Mitigation |
|--------|-----------|
| Accidental near-homophone triggers (e.g. "steer up" → "gear up") | `"confirm"` level adds one more recognition step; confirmation grammar is narrow |
| Microphone noise triggering "confirm" during gate wait | Gate listens on confirmation grammar only; ambient noise unlikely to match |
| Attacker injecting UDP commands directly | Out of scope — DCS loopback UDP is not authenticated; treat as local-trust boundary |

---

## References

- `data/F4E_CommandTable.json` — command table to be extended with `safety_level`
- `src/voice/` — `VoiceProcessor`, `CommandDispatcher` (future implementation targets)
- `data/sequences/` — sequence files subject to pre-emption
- Voice code review 5-15, issues C-1 and C-2
